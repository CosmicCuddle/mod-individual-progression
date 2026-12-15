// CosmicCuddle: early own-city quest source evidence pilot, deliberately unregistered.
// Reviewed exact IDs from owner-supplied world export; remaining sources unresolved.
#include "IndividualProgressionReputation.h"
#include "IndividualProgression.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "QuestDef.h"
#include <array>

namespace IndividualProgressionReputation
{
namespace
{
struct StarterQuest
{
    uint32 id;
    uint32 faction;
    uint32 race;
    uint32 raceMask;
    int32 sort;
    int32 level;
    int32 rewardIndex;
    uint32 predecessor;
};
constexpr std::array<StarterQuest, 5> StarterQuests{{
    {8325, 911, RACE_BLOODELF, 512, 3431, 1, 5, 0},
    {8326, 911, RACE_BLOODELF, 512, 3431, 3, 5, 8325},
    {8327, 911, RACE_BLOODELF, 512, 3431, 3, 1, 8326},
    {9279, 930, RACE_DRAENEI, 1024, 3526, 1, 3, 0},
    {9280, 930, RACE_DRAENEI, 1024, 3526, 1, 5, 9279}
}};
}
std::optional<SourceEvidence> ResolveEarlyOwnCityQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    if (!recipient || !recipient->IsInWorld() || !recipient->GetSession() ||
        !incremental || spillover || origin.Kind != ReputationRewardKind::Quest ||
        !origin.SourceId || origin.OriginalFaction != primary || primary != destination)
        return std::nullopt;

    // Existing race creation policy permits the racial choice when its unlock
    // threshold is zero. Nonzero/account-specific authorization must be proven
    // separately; do not query account maxima on the reward hot path.
    if (sIndividualProgression->tbcRacesProgressionLevel != 0)
        return std::nullopt;
    StarterQuest const* rule = nullptr;
    for (auto const& row : StarterQuests)
        if (row.id == origin.SourceId && row.faction == destination)
        {
            rule = &row;
            break;
        }
    if (!rule || recipient->getRace() != rule->race ||
        recipient->GetMapId() != 530)
        return std::nullopt;

    // Quest-specific starting areas, not all of map 530 (includes Outland).
    uint32 const zone = recipient->GetZoneId();
    uint32 const area = recipient->GetAreaId();
    if (rule->race == RACE_BLOODELF)
    {
        if (zone != 3430 && zone != 3431 && area != 3431)
            return std::nullopt;
    }
    else if (zone != 3524 && zone != 3526 && area != 3526)
        return std::nullopt;

    Quest const* quest = sObjectMgr->GetQuestTemplate(rule->id);
    if (!quest || quest->GetQuestId() != rule->id ||
        quest->GetZoneOrSort() != rule->sort || quest->GetQuestLevel() != rule->level ||
        quest->GetAllowableRaces() != rule->raceMask || quest->GetRequiredClasses() != 0 ||
        quest->GetMinLevel() != 1 || quest->IsRepeatable() ||
        quest->RewardFactionId[0] != rule->faction ||
        quest->RewardFactionValueId[0] != rule->rewardIndex ||
        quest->RewardFactionValueIdOverride[0] != 0 ||
        recipient->GetQuestStatus(rule->id) != QUEST_STATUS_COMPLETE ||
        (rule->predecessor && recipient->GetQuestStatus(rule->predecessor) != QUEST_STATUS_REWARDED))
        return std::nullopt;

    // Core's normal quest turn-in remains responsible for objective checks.
    // This resolver does not grant quest access or complete any quest.
    SourceEvidence proof;
    proof.recipient = recipient;
    proof.origin = origin;
    proof.primary = primary;
    proof.destination = destination;
    proof.incremental = incremental;
    proof.spillover = spillover;
    proof.facts.bound = true;
    proof.facts.eligible = true;
    proof.facts.earlyRaceAuthorized = true;
    proof.facts.era = Policy::Era::Tbc;
    proof.facts.route = Policy::Route::EarlyOwnCity;
    return proof;
}
}
