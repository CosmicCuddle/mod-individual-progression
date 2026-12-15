// CosmicCuddle: reviewed cloth donation source definitions, unregistered draft.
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
struct ClothCity
{
    uint32 faction;
    int32 zone;
    uint32 map;
    uint32 races;
    std::array<uint32, 5> quests;
    std::array<int32, 5> overrides;
};
constexpr std::array<ClothCity, 10> Cities{{
    {47, 1537, 0, 1101, {7802,7803,7804,7805,7806}, {15000,15000,15000,15000,5000}},
    {54, 1537, 0, 1101, {7807,7808,7809,7811,7812}, {15000,15000,15000,0,0}},
    {68, 1497, 0, 690, {7813,7814,7817,7818,7819}, {0,0,0,0,0}},
    {69, 1657, 1, 1101, {10352,10354,7799,7800,7801}, {0,0,15000,15000,5000}},
    {72, 1519, 0, 1101, {7791,7793,7794,7795,7796}, {15000,15000,15000,15000,5000}},
    {76, 1637, 1, 690, {7826,7827,7831,7824,7832}, {15000,0,0,15000,0}},
    {81, 1638, 1, 690, {7820,7821,7822,7823,7825}, {0,0,0,15000,5000}},
    {530, 1637, 1, 690, {7833,7834,7835,7836,7837}, {0,0,0,0,0}},
    {911, 3487, 530, 690, {10359,10360,10361,10362,10363}, {0,0,0,0,0}},
    {930, 3557, 530, 1101, {7792,7798,10356,10357,10358}, {15000,15000,0,0,0}},
}};
constexpr std::array<uint32, 5> Items{2592,4306,4338,14047,14047};
constexpr std::array<uint32, 5> MinimumLevels{12,26,40,50,50};
constexpr std::array<uint32, 5> Counts{60,60,60,60,20};
constexpr std::array<int32, 5> RewardIndexes{6,6,6,6,3};
}

std::optional<SourceEvidence> ResolveClothDonation(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    if (!recipient || !recipient->IsInWorld() || !incremental || spillover ||
        origin.Kind != ReputationRewardKind::Quest || !origin.SourceId ||
        origin.OriginalFaction != primary || primary != destination)
        return std::nullopt;

    ClothCity const* city = nullptr;
    std::size_t index = 0;
    for (auto const& row : Cities)
        if (row.faction == destination)
            for (std::size_t i = 0; i < row.quests.size(); ++i)
                if (row.quests[i] == origin.SourceId)
                {
                    city = &row;
                    index = i;
                }

    if (!city || recipient->GetMapId() != city->map ||
        recipient->GetZoneId() != uint32(city->zone) ||
        !(recipient->getRaceMask() & city->races) ||
        recipient->GetLevel() < MinimumLevels[index])
        return std::nullopt;

    Quest const* quest = sObjectMgr->GetQuestTemplate(origin.SourceId);
    bool const repeat = index == 4;
    uint32 const predecessor = repeat ? city->quests[3] : 0;
    if (!quest || quest->GetQuestId() != origin.SourceId ||
        quest->GetQuestMethod() != 0 || quest->GetQuestLevel() != 60 ||
        quest->GetZoneOrSort() != city->zone ||
        quest->GetAllowableRaces() != city->races ||
        quest->GetRequiredClasses() != 0 ||
        quest->GetMinLevel() != MinimumLevels[index] ||
        quest->GetPrevQuestId() != int32(predecessor) ||
        quest->IsRepeatable() != repeat ||
        quest->RequiredItemId[0] != Items[index] ||
        quest->RequiredItemCount[0] != Counts[index] ||
        quest->RewardFactionId[0] != destination ||
        quest->RewardFactionValueId[0] != RewardIndexes[index] ||
        quest->RewardFactionValueIdOverride[0] != city->overrides[index] ||
        (predecessor && recipient->GetQuestStatus(predecessor) != QUEST_STATUS_REWARDED))
        return std::nullopt;

    for (std::size_t i = 1; i < QUEST_ITEM_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredItemId[i] || quest->RequiredItemCount[i])
            return std::nullopt;
    for (std::size_t i = 0; i < QUEST_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredNpcOrGo[i] || quest->RequiredNpcOrGoCount[i])
            return std::nullopt;
    for (std::size_t i = 1; i < QUEST_REPUTATIONS_COUNT; ++i)
        if (quest->RewardFactionId[i] || quest->RewardFactionValueId[i] ||
            quest->RewardFactionValueIdOverride[i])
            return std::nullopt;

    // Method-0 donations need not be in COMPLETE status. Core has already
    // consumed the items by RewardReputation; do not recheck inventory here.
    // The source proof does not replace Core's normal turn-in prerequisites.
    SourceEvidence proof;
    proof.recipient = recipient;
    proof.origin = origin;
    proof.primary = primary;
    proof.destination = destination;
    proof.incremental = incremental;
    proof.spillover = spillover;
    proof.facts.bound = true;
    proof.facts.eligible = true;
    bool const expansionCity = destination == 911 || destination == 930;
    proof.facts.era = expansionCity ? Policy::Era::Tbc : Policy::Era::Vanilla;
    proof.facts.route = Policy::Route::Ordinary;
    bool const ownRace = (destination == 911 && recipient->getRace() == RACE_BLOODELF) ||
                         (destination == 930 && recipient->getRace() == RACE_DRAENEI);
    if (expansionCity && ownRace && recipient->GetSession() &&
        sIndividualProgression->tbcRacesProgressionLevel == 0)
    {
        proof.facts.earlyRaceAuthorized = true;
        proof.facts.route = Policy::Route::EarlyOwnCity;
    }
    return proof;
}
}
