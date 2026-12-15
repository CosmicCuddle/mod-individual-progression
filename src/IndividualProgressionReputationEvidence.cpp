// CosmicCuddle: exact direct-instance reputation source evidence.
// Unregistered draft. Requires the Core reward context including InstanceId.
#include "IndividualProgressionReputation.h"
#include "IndividualProgressionReputationOrdinaryDungeon.h"
#include "IndividualProgressionReputationBlackMorass.h"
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
}
