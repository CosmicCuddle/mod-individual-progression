// CosmicCuddle: native IP reputation adapter. Deliberately unregistered.
#include "IndividualProgressionReputation.h"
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
        a.CastItemEntry == b.CastItemEntry && a.DirectSelfCast == b.DirectSelfCast;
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
    if (!evidence)
    {
        resolved = ResolveDirectInstanceKill(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveEarlyOwnCityQuest(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveClothDonation(recipient, origin, primary, destination, incremental, spillover);
        if (!resolved)
            resolved = ResolveVanillaCityQuest(recipient, origin, primary, destination, incremental, spillover);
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
