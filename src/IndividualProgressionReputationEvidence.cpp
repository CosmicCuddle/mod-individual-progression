// CosmicCuddle: exact direct-instance reputation source evidence.
// Unregistered draft. Requires the Core reward context including InstanceId.
#include "IndividualProgressionReputation.h"
#include "IndividualProgressionReputationOrdinaryDungeon.h"
#include "IndividualProgressionReputationBlackMorass.h"
#include "IndividualProgressionReputationOutdoorPilot.h"
#include "IndividualProgressionReputationNormalSkyguard.h"
#include "IndividualProgressionReputationNormalTerokk.h"
#include "IndividualProgressionReputationNormalMurkblood.h"
#include "IndividualProgression.h"
#include "CreatureData.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "Player.h"
#include <limits>

namespace IndividualProgressionReputation
{
std::optional<SourceEvidence> ResolveDirectInstanceKill(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    bool const blackMorass = origin.MapId == 269 && destination == 989;
    if (!recipient || !recipient->IsInWorld() || !incremental || spillover ||
        origin.Kind != ReputationRewardKind::Creature || !origin.SourceId ||
        (!origin.SpawnId && !blackMorass) || !origin.HasCreatureLocation || !origin.InstanceId ||
        origin.OriginalFaction != primary || primary != destination)
        return std::nullopt;

    Policy::Era era = Policy::Era::Tbc;
    Policy::Route route = Policy::Route::Unknown;
    unsigned minimum = 0;
    switch (destination)
    {
        case 990: // Scale of the Sands: Hyjal
            if (origin.MapId != 534 ||
                recipient->GetQuestStatus(VIALS_OF_ETERNITY) != QUEST_STATUS_REWARDED)
                return std::nullopt;
            route = Policy::Route::Hyjal;
            minimum = 10;
            break;
        case 1012: // Ashtongue Deathsworn: Black Temple
            if (origin.MapId != 564 ||
                (!recipient->HasItemCount(ITEM_MEDALLION_OF_KARABOR) &&
                 !recipient->HasItemCount(ITEM_BLESSED_MEDALLION_OF_KARABOR)))
                return std::nullopt;
            route = Policy::Route::BlackTemple;
            minimum = 10;
            break;
        case 1077: // Shattered Sun Offensive: Magisters' Terrace
            if (origin.MapId != 585)
                return std::nullopt;
            route = Policy::Route::IslandSunwell;
            minimum = 12;
            break;
        case 1156: // Ashen Verdict: ICC
            if (origin.MapId != 631)
                return std::nullopt;
            era = Policy::Era::Wrath;
            route = Policy::Route::Icc;
            minimum = 16;
            break;
        default:
            if (!blackMorass && !IndividualProgressionReputationOrdinaryDungeon::Matches(origin.MapId, destination, origin.Difficulty))
                return std::nullopt;
            route = Policy::Route::Ordinary;
            minimum = 8;
            break;
    }

    Map const* map = recipient->FindMap();
    if (!map || map->GetId() != origin.MapId ||
        map->GetInstanceId() != origin.InstanceId ||
        uint8(map->GetDifficulty()) != origin.Difficulty)
        return std::nullopt;

    // Ordinary routes must retain the reviewed parent and nonraid instance type.
    if (route == Policy::Route::Ordinary)
    {
        auto const* instance = sObjectMgr->GetInstanceTemplate(origin.MapId);
        if (!instance || instance->Parent != (blackMorass ? 1u : IndividualProgressionReputationOrdinaryDungeon::ParentMap(origin.MapId)) || !map->IsNonRaidDungeon())
            return std::nullopt;
    }

    if (blackMorass)
    {
        // The native reward context binds a real summoned victim to its rift,
        // actual base/active entries, instance and phase; never infer from map alone.
        if (!IndividualProgressionReputationBlackMorass::Matches(origin.MapId, destination,
            origin.Difficulty, origin.SpawnId, origin.CreatureBaseEntry, origin.SourceId,
            origin.SummonerCreatureEntry, origin.CreaturePhaseMask, recipient->GetPhaseMask()))
            return std::nullopt;
        auto const* base = sObjectMgr->GetCreatureTemplate(origin.CreatureBaseEntry);
        if (!base)
            return std::nullopt;
        uint32 const heroic = base->DifficultyEntry[0];
        bool const heroicExists = heroic && sObjectMgr->GetCreatureTemplate(heroic);
        if (!IndividualProgressionReputationOrdinaryDungeon::MatchesTemplate(
            origin.Difficulty, origin.CreatureBaseEntry, heroic, heroicExists, origin.SourceId))
            return std::nullopt;
    }
    else
    {
        // Live in-memory DB data, not a caller's claim or an export-only map guess.
        // Require a single exact static spawn; ordinary heroics verify active templates.
        using SpawnId = ObjectGuid::LowType;
        if (origin.SpawnId > std::numeric_limits<SpawnId>::max() || origin.Difficulty >= 8)
            return std::nullopt;
        auto const* spawn = sObjectMgr->GetCreatureData(static_cast<SpawnId>(origin.SpawnId));
        if (!spawn || !spawn->dbData || spawn->spawnId != origin.SpawnId ||
            !spawn->id || spawn->id2 || spawn->id3 ||
            spawn->mapid != origin.MapId ||
            !(spawn->spawnMask & (1u << origin.Difficulty)) ||
            !(spawn->phaseMask & recipient->GetPhaseMask()))
            return std::nullopt;

        if (route == Policy::Route::Ordinary)
        {
            auto const* base = sObjectMgr->GetCreatureTemplate(spawn->id);
            if (!base)
                return std::nullopt;
            uint32 const heroic = base->DifficultyEntry[0];
            bool const heroicExists = heroic && sObjectMgr->GetCreatureTemplate(heroic);
            if (!IndividualProgressionReputationOrdinaryDungeon::MatchesTemplate(
                origin.Difficulty, spawn->id, heroic, heroicExists, origin.SourceId))
                return std::nullopt;
        }
        else if (spawn->id != origin.SourceId)
            return std::nullopt; // Existing specialised routes unchanged.
    }

    auto const* rep = sObjectMgr->GetReputationOnKilEntry(origin.SourceId);
    if (!rep)
        return std::nullopt;
    auto const team = recipient->GetTeamId(true);
    bool const slot1 = rep->RepFaction1 == destination && rep->RepValue1 > 0 &&
        (!rep->TeamDependent || team == TEAM_ALLIANCE);
    bool const slot2 = rep->RepFaction2 == destination && rep->RepValue2 > 0 &&
        (!rep->TeamDependent || team == TEAM_HORDE);
    if (!slot1 && !slot2)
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
    proof.facts.era = era;
    proof.facts.route = route;
    proof.facts.minimum = minimum;
    // EvaluateReward independently reads effective recipient stage/cap.
    // No new access privilege, no quest completion, no reputation write here.
    return proof;
}

std::optional<SourceEvidence> ResolveDirectOutdoorKill(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    namespace Outdoor = IndividualProgressionReputationOutdoorPilot;
    if (!recipient || !recipient->IsInWorld() || !incremental || spillover ||
        origin.Kind != ReputationRewardKind::Creature || origin.MapId != 530 ||
        origin.InstanceId || origin.Difficulty || !origin.HasCreatureLocation ||
        !origin.SpawnId || !origin.CreatureZoneId || !origin.SourceId ||
        origin.CreatureBaseEntry != origin.SourceId || origin.SummonerCreatureEntry ||
        origin.OriginalFaction != primary || primary != destination)
        return std::nullopt;

    auto const originalTeam = recipient->GetTeamId(true);
    auto const team = originalTeam == TEAM_ALLIANCE ? Outdoor::Team::Alliance :
        originalTeam == TEAM_HORDE ? Outdoor::Team::Horde : Outdoor::Team::Other;
    // Reject unreviewed identities before looking up terrain or live spawn data.
    if (origin.SpawnId > std::numeric_limits<ObjectGuid::LowType>::max() ||
        !Outdoor::MatchesWithNativeCredit(origin.SpawnId, origin.SourceId, origin.CreatureZoneId,
            destination, team, origin.NativeCreatureKillCredit))
        return std::nullopt;

    Map const* map = recipient->FindMap();
    if (!map || !map->IsWorldMap() || map->GetId() != origin.MapId ||
        map->GetInstanceId() != origin.InstanceId ||
        uint8(map->GetDifficulty()) != origin.Difficulty)
        return std::nullopt;

    auto const* spawn = sObjectMgr->GetCreatureData(static_cast<ObjectGuid::LowType>(origin.SpawnId));
    if (!spawn || !spawn->dbData || spawn->spawnId != origin.SpawnId ||
        spawn->id != origin.SourceId || spawn->id2 || spawn->id3 ||
        spawn->mapid != origin.MapId || spawn->spawnMask != 1 ||
        spawn->phaseMask != 1 || spawn->ScriptId || spawn->poolId ||
        origin.CreaturePhaseMask != 1 ||
        !recipient->InSamePhase(origin.CreaturePhaseMask))
        return std::nullopt;

    auto const* rep = sObjectMgr->GetReputationOnKilEntry(origin.SourceId);
    if (!rep)
        return std::nullopt;
    bool const positiveSlot = (rep->RepFaction1 == destination && rep->RepValue1 > 0 &&
        (!rep->TeamDependent || originalTeam == TEAM_ALLIANCE)) ||
        (rep->RepFaction2 == destination && rep->RepValue2 > 0 &&
        (!rep->TeamDependent || originalTeam == TEAM_HORDE));
    auto const spawnZone = map->GetZoneId(spawn->phaseMask, spawn->posX, spawn->posY, spawn->posZ);
    bool const stage8 = sIndividualProgression->hasPassedProgression(recipient, PROGRESSION_PRE_TBC);
    Outdoor::Facts facts{static_cast<uint32>(origin.SpawnId), origin.SourceId, origin.CreatureZoneId,
        spawnZone, destination, origin.MapId, origin.InstanceId, origin.Difficulty,
        team, true, true, true, true, positiveSlot, stage8, origin.NativeCreatureKillCredit};
    if (!Outdoor::Eligible(facts))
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

std::optional<SourceEvidence> ResolveNormalSkyguardKill(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    namespace Normal = IndividualProgressionReputationNormalSkyguard;
    if (!recipient || !recipient->IsInWorld() || origin.Kind != ReputationRewardKind::Creature ||
        !origin.SummonOrigin.spell || primary != 1031 || destination != 1031 ||
        origin.OriginalFaction != primary || !incremental || spillover)
        return std::nullopt;

    auto const* rep = sObjectMgr->GetReputationOnKilEntry(origin.SourceId);
    bool const nativeRow = rep && rep->RepFaction1 == 1031 && rep->RepFaction2 == 0 &&
        rep->RepValue1 == 100.0f && rep->RepValue2 == 0.0f &&
        rep->ReputationMaxCap1 == REP_EXALTED && rep->ReputationMaxCap2 == 0 &&
        !rep->IsTeamAward1 && !rep->IsTeamAward2 && !rep->TeamDependent;
    bool const stage8 = sIndividualProgression->hasPassedProgression(recipient, PROGRESSION_PRE_TBC);
    Normal::Facts facts{origin.SourceId, origin.CreatureBaseEntry, origin.MapId,
        origin.InstanceId, origin.Difficulty, origin.CreatureZoneId, primary, destination,
        origin.SpawnId, incremental && !spillover, origin.HasCreatureLocation,
        origin.NativeCreatureKillCredit, stage8, nativeRow};
    // The native KillRewarder has already selected the recipient (including
    // corpse-distance credit). Do not impose an additional recipient phase,
    // quest, level or reagent requirement.
    if (!Normal::Matches(facts, origin.SummonOrigin))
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

std::optional<SourceEvidence> ResolveNormalTerokkKill(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    namespace Normal = IndividualProgressionReputationNormalTerokk;
    if (!recipient || !recipient->IsInWorld() || origin.Kind != ReputationRewardKind::Creature ||
        !origin.TerokkEvent.scheduled.cast.caster || primary != 1031 || destination != 1031 ||
        origin.OriginalFaction != primary || !incremental || spillover)
        return std::nullopt;

    auto const* rep = sObjectMgr->GetReputationOnKilEntry(origin.SourceId);
    bool const nativeRow = rep && rep->RepFaction1 == 1031 && rep->RepFaction2 == 0 &&
        rep->RepValue1 == 500.0f && rep->RepValue2 == 0.0f &&
        rep->ReputationMaxCap1 == REP_EXALTED && rep->ReputationMaxCap2 == 0 &&
        !rep->IsTeamAward1 && !rep->IsTeamAward2 && !rep->TeamDependent;
    bool const stage8 = sIndividualProgression->hasPassedProgression(recipient, PROGRESSION_PRE_TBC);
    Normal::Facts facts{origin.SourceId, origin.CreatureBaseEntry, origin.MapId,
        origin.InstanceId, origin.Difficulty, primary, destination, origin.SpawnId,
        incremental && !spillover, origin.HasCreatureLocation, origin.NativeCreatureKillCredit,
        stage8, nativeRow};
    // The native kill recipient, including corpse credit, is authoritative.
    // Birth evidence remains valid if the victim moves across a zone boundary.
    if (!Normal::Matches(facts, origin.TerokkEvent))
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

std::optional<SourceEvidence> ResolveNormalMurkbloodKill(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    namespace Normal = IndividualProgressionReputationNormalMurkblood;
    if (!recipient || !recipient->IsInWorld() || origin.Kind != ReputationRewardKind::Creature ||
        !origin.MurkbloodOrigin.entry || origin.OriginalFaction != primary ||
        !incremental || spillover || primary != destination ||
        (destination != 978 && destination != 941))
        return std::nullopt;

    auto const* rep = sObjectMgr->GetReputationOnKilEntry(origin.SourceId);
    if (!rep)
        return std::nullopt;
    auto const originalTeam = recipient->GetTeamId(true);
    auto const team = originalTeam == TEAM_ALLIANCE ? Normal::Team::Alliance :
        originalTeam == TEAM_HORDE ? Normal::Team::Horde : Normal::Team::Other;
    Normal::NativeRow row{rep->RepFaction1, rep->RepFaction2,
        rep->ReputationMaxCap1, rep->ReputationMaxCap2, rep->RepValue1, rep->RepValue2,
        rep->IsTeamAward1, rep->IsTeamAward2, rep->TeamDependent};
    bool const stage8 = sIndividualProgression->hasPassedProgression(recipient, PROGRESSION_PRE_TBC);
    Normal::Facts facts{origin.SourceId, origin.CreatureBaseEntry, origin.MapId,
        origin.InstanceId, origin.Difficulty, origin.SummonerCreatureEntry, primary, destination,
        origin.SpawnId, team, incremental && !spillover, origin.HasCreatureLocation,
        origin.NativeCreatureKillCredit, stage8};
    if (!Normal::Matches(facts, origin.MurkbloodOrigin, row))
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
