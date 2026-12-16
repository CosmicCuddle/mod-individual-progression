// CosmicCuddle: native IP reputation adapter. Deliberately unregistered.
#include "IndividualProgressionReputation.h"
#include "IndividualProgressionReputationFactorySeed.h"
#include "IndividualProgression.h"
#include "Player.h"
#include <algorithm>
#include <cmath>
#include <mutex>

namespace IndividualProgressionReputation
{
namespace
{
std::mutex trialMutex;
Policy::Trial configuredTrial{true, 0.75};

Policy::Kind ConvertKind(ReputationRewardKind kind)
{
    switch (kind)
    {
        case ReputationRewardKind::Quest: return Policy::Kind::Quest;
        case ReputationRewardKind::Creature: return Policy::Kind::Creature;
        case ReputationRewardKind::Spell: return Policy::Kind::Spell;
        case ReputationRewardKind::AccountSharing: return Policy::Kind::AccountSharing;
        case ReputationRewardKind::BotSeed: return Policy::Kind::BotSeed;
        case ReputationRewardKind::Administrative: return Policy::Kind::Administrative;
        default: return Policy::Kind::Unknown;
    }
}
bool SameOrigin(ReputationRewardContext const& a, ReputationRewardContext const& b)
{
    return a.Kind == b.Kind && a.SourceId == b.SourceId && a.OriginalFaction == b.OriginalFaction &&
        a.MapId == b.MapId && a.SpawnId == b.SpawnId && a.Difficulty == b.Difficulty &&
        a.HasCreatureLocation == b.HasCreatureLocation && a.GreyQuest == b.GreyQuest &&
        a.InstanceId == b.InstanceId && a.SpellEffectIndex == b.SpellEffectIndex &&
        a.CastItemEntry == b.CastItemEntry && a.DirectSelfCast == b.DirectSelfCast &&
        a.CreatureBaseEntry == b.CreatureBaseEntry && a.SummonerCreatureEntry == b.SummonerCreatureEntry &&
        a.CreaturePhaseMask == b.CreaturePhaseMask &&
        a.QuestTurnInCreatureEntry == b.QuestTurnInCreatureEntry &&
        a.QuestRequiredItemsPresent == b.QuestRequiredItemsPresent &&
        a.CreatureZoneId == b.CreatureZoneId &&
        a.NativeCreatureKillCredit == b.NativeCreatureKillCredit &&
        CreatureSummonReputation::SameObservation(a.SummonOrigin, b.SummonOrigin) &&
        TerokkReputation::SameObservation(a.TerokkEvent, b.TerokkEvent) &&
        MurkbloodReputation::SameObservation(a.MurkbloodOrigin, b.MurkbloodOrigin);
}
Policy::Access ReadAccess(Player* player)
{
    Policy::Access p;
    p.enabled = sIndividualProgression->enabled;
    if (!p.enabled || !player || !player->IsInWorld())
        return p;
    int const limit = sIndividualProgression->progressionLimit;
    unsigned const stage = sIndividualProgression->GetEffectiveProgression(player);
    if (limit < 0 || limit > 18 || stage > 18)
        return p;
    p.verified = true;
    p.stage = limit ? std::min(stage, static_cast<unsigned>(limit)) : stage;
    if (player->getRace() == RACE_BLOODELF)
        p.race = Policy::Race::BloodElf;
    else if (player->getRace() == RACE_DRAENEI)
        p.race = Policy::Race::Draenei;
    return p;
}

std::optional<SourceEvidence> ResolveFactorySeed(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover, float amount)
{
    namespace Seed = IndividualProgressionReputationFactorySeed;
    if (!recipient || !recipient->IsInWorld() || !recipient->GetSession() ||
        origin.Kind != ReputationRewardKind::BotSeed)
        return std::nullopt;
    auto const team = recipient->GetTeamId(); // same team selection as factory
    auto const seedTeam = team == TEAM_ALLIANCE ? Seed::Team::Alliance :
        (team == TEAM_HORDE ? Seed::Team::Horde : Seed::Team::Other);
    bool const exact = SameOrigin(origin, ReputationRewardContext{ReputationRewardKind::BotSeed, 0, destination}) &&
        primary == destination;
    auto const honored = ReputationMgr::ReputationRankToStanding(static_cast<ReputationRank>(REP_HONORED - 1)) + 1;
    auto const access = ReadAccess(recipient);
    bool const stage8 = access.enabled && access.verified && access.stage >= 8 &&
        sIndividualProgression->hasPassedProgression(recipient, PROGRESSION_PRE_TBC);
    if (!Seed::Matches(seedTeam, destination, recipient->GetLevel(), stage8, exact,
        incremental, spillover, recipient->GetReputationMgr().GetReputation(destination), amount, honored))
        return std::nullopt;
    SourceEvidence proof;
    proof.recipient = recipient;
    proof.origin = origin;
    proof.primary = primary;
    proof.destination = destination;
    proof.incremental = incremental;
    proof.spillover = spillover;
    proof.facts.bound = true;
    proof.facts.eligible = true;
    proof.facts.era = Policy::Era::Tbc;
    proof.facts.route = Policy::Route::Ordinary;
    proof.facts.minimum = 8;
    return proof;
}
}

bool ConfigureTrial(bool balance, double cityQuestRate)
{
    bool const valid = std::isfinite(cityQuestRate) && cityQuestRate >= 0.0 && cityQuestRate <= 1.0;
    std::lock_guard<std::mutex> guard(trialMutex);
    configuredTrial = {balance, valid ? cityQuestRate : 0.75};
    return valid;
}

Policy::Trial ReadTrial()
{
    std::lock_guard<std::mutex> guard(trialMutex);
    return configuredTrial;
}

Result EvaluateConfiguredReward(Player* recipient, ReputationRewardContext const& origin,
    uint32 primary, uint32 destination, bool incremental, bool spillover, float amount,
    SourceEvidence const* evidence)
{
    return EvaluateReward(recipient, origin, primary, destination, incremental, spillover,
        amount, evidence, ReadTrial());
}

Result EvaluateReward(Player* recipient, ReputationRewardContext const& origin,
    uint32 primary, uint32 destination, bool incremental, bool spillover, float amount,
    SourceEvidence const* evidence, Policy::Trial trial)
{
    using Policy::Verdict;
    if (!sIndividualProgression->enabled)
        return {Verdict::Allow, amount};
    if (!recipient || !primary || !destination || !std::isfinite(amount))
        return {Verdict::Review, 0.0f};
    double const delta = incremental ? static_cast<double>(amount) :
        static_cast<double>(amount) - recipient->GetReputationMgr().GetReputation(destination);
    if (delta <= 0.0)
        return {Verdict::Allow, amount}; // independent losses; Core veto precedes derived legs
    // Resolve only explicitly supported source paths.
    // Do not replace an explicitly supplied but mismatched proof.
    std::optional<SourceEvidence> resolved;
    if (origin.Kind == ReputationRewardKind::BotSeed)
    {
        // Factory identity is checked locally; external proof cannot widen it.
        resolved = ResolveFactorySeed(recipient, origin, primary, destination, incremental, spillover, amount);
        evidence = resolved ? &*resolved : nullptr;
    }
    else if (!evidence)
    {
        resolved = ResolveDirectInstanceKill(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveDirectOutdoorKill(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveNormalSkyguardKill(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveNormalTerokkKill(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveNormalMurkbloodKill(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveEarlyOwnCityQuest(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveClothDonation(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveVanillaCityQuest(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveSkyguardQuest(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveSkyguardExtendedQuest(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveNetherwingQuest(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveRegionalQuest(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveConsortiumQuest(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveMurkbloodEscortQuest(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveOrdinaryOutlandQuest(recipient, origin, primary, destination, incremental, spillover);
        if (resolved)
            evidence = &*resolved;
    }
    Policy::Evidence facts;
    bool const identified = origin.SourceId != 0 ||
        origin.Kind == ReputationRewardKind::BotSeed ||
        origin.Kind == ReputationRewardKind::AccountSharing ||
        origin.Kind == ReputationRewardKind::Administrative;
    if (identified && evidence && evidence->recipient == recipient &&
        evidence->primary == primary && evidence->destination == destination &&
        evidence->incremental == incremental && evidence->spillover == spillover &&
        SameOrigin(evidence->origin, origin))
        facts = evidence->facts;
    // Existing sharing/admin calls lack source provenance; leave for specific
    // owner-approved resolver policy. A nonzero source ID is not eligibility.
    if (origin.Kind == ReputationRewardKind::AccountSharing || origin.Kind == ReputationRewardKind::Administrative)
        facts = {};
    Policy::Reward const reward{primary, destination, ConvertKind(origin.Kind),
        incremental, spillover, origin.GreyQuest, delta};
    auto const decision = Policy::Evaluate(ReadAccess(recipient), reward, facts, trial);
    if (decision.verdict != Verdict::Allow)
        return {decision.verdict, 0.0f};
    return {Verdict::Allow, static_cast<float>(amount * decision.rate)};
}
}
