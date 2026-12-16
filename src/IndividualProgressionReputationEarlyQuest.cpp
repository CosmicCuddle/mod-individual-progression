// CosmicCuddle: early own-city quest source evidence pilot, deliberately unregistered.
// Reviewed exact IDs from owner-supplied world export; remaining sources unresolved.
#include "IndividualProgressionReputation.h"
#include "IndividualProgressionReputationOrdinaryQuest.h"
#include "IndividualProgressionReputationEscortQuest.h"
#include "IndividualProgressionReputationSkyguardQuest.h"
#include "IndividualProgressionReputationSkyguardExtendedQuest.h"
#include "IndividualProgressionReputationNetherwingQuest.h"
#include "IndividualProgressionReputationRegionalQuest.h"
#include "IndividualProgressionReputationConsortiumQuest.h"
#include "IndividualProgression.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "QuestDef.h"
#include <array>
#include <algorithm>
#include <iterator>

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
    uint32 minLevel;
    uint32 classMask;
    std::array<uint32, 6> items;
    std::array<uint32, 6> itemCounts;
    std::array<int32, 4> targets;
    std::array<uint32, 4> targetCounts;
};
constexpr std::array<StarterQuest, 30> StarterQuests{{
    {8325, 911, RACE_BLOODELF, 512, 3431, 1, 5, 0, 1, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {15274,0,0,0}, {8,0,0,0}},
    {8326, 911, RACE_BLOODELF, 512, 3431, 3, 5, 8325, 1, 0, {20797,0,0,0,0,0}, {8,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {8327, 911, RACE_BLOODELF, 512, 3431, 3, 1, 8326, 1, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {8330, 911, RACE_BLOODELF, 512, 3431, 4, 5, 0, 2, 0, {20470,20471,20472,0,0,0}, {1,1,1,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {8334, 911, RACE_BLOODELF, 512, 3431, 4, 5, 8327, 1, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {15271,15294,0,0}, {7,7,0,0}},
    {8335, 911, RACE_BLOODELF, 512, 3431, 5, 6, 8334, 1, 0, {0,0,20799,0,0,0}, {0,0,1,0,0,0}, {15273,15298,0,0}, {8,2,0,0}},
    {8336, 911, RACE_BLOODELF, 512, 3431, 4, 5, 0, 2, 0, {20482,0,0,0,0,0}, {6,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {8338, 911, RACE_BLOODELF, 512, 3431, 4, 5, 0, 1, 0, {20483,0,0,0,0,0}, {1,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {8345, 911, RACE_BLOODELF, 512, 3431, 4, 5, 0, 2, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {-180516,0,0,0}, {1,0,0,0}},
    {8347, 911, RACE_BLOODELF, 512, 3431, 5, 1, 8335, 4, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {9279, 930, RACE_DRAENEI, 1024, 3526, 1, 3, 0, 1, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {9280, 930, RACE_DRAENEI, 1024, 3526, 1, 5, 9279, 1, 0, {22889,0,0,0,0,0}, {8,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {9283, 930, RACE_DRAENEI, 1024, 3526, 2, 6, 9409, 1, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {16483,0,0,0}, {1,0,0,0}},
    {9293, 930, RACE_DRAENEI, 1101, 3526, 2, 5, 10302, 1, 0, {22934,0,0,0,0,0}, {10,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {9303, 930, RACE_DRAENEI, 1101, 3526, 4, 6, 0, 2, 0, {0,0,22962,0,0,0}, {0,0,1,0,0,0}, {16534,0,0,0}, {6,0,0,0}},
    {9305, 930, RACE_DRAENEI, 1101, 3526, 4, 5, 0, 2, 0, {22978,0,0,0,0,0}, {4,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {9309, 930, RACE_DRAENEI, 1101, 3526, 5, 2, 9303, 2, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {9311, 930, RACE_DRAENEI, 1101, 3526, 5, 7, 10303, 2, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {16522,0,0,0}, {1,0,0,0}},
    {9312, 930, RACE_DRAENEI, 1101, 3526, 5, 2, 9311, 3, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {9371, 930, RACE_DRAENEI, 1101, 3526, 2, 2, 9409, 1, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {9409, 930, RACE_DRAENEI, 0, 3526, 2, 2, 9280, 1, 0, {23568,0,0,0,0,0}, {1,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {10068, 911, RACE_BLOODELF, 512, 3431, 2, 1, 8328, 2, 128, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {10069, 911, RACE_BLOODELF, 512, 3431, 2, 1, 9676, 2, 2, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {10070, 911, RACE_BLOODELF, 512, 3431, 2, 1, 9393, 2, 4, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {10071, 911, RACE_BLOODELF, 512, 3431, 2, 1, 9392, 2, 8, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {10072, 911, RACE_BLOODELF, 512, 3431, 2, 1, 8564, 2, 16, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {10073, 911, RACE_BLOODELF, 512, 3431, 2, 1, 8563, 2, 256, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    {10302, 930, RACE_DRAENEI, 1101, 3526, 2, 5, 0, 1, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {16516,0,0,0}, {8,0,0,0}},
    {10303, 930, RACE_DRAENEI, 1101, 3526, 4, 5, 9309, 1, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {16521,0,0,0}, {10,0,0,0}},
    {10304, 930, RACE_DRAENEI, 0, 3526, 4, 3, 9294, 1, 0, {0,0,0,0,0,0}, {0,0,0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
}};
static_assert(QUEST_ITEM_OBJECTIVES_COUNT == 6 && QUEST_OBJECTIVES_COUNT == 4, "REP quest objective layout changed");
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
        quest->GetAllowableRaces() != rule->raceMask || quest->GetRequiredClasses() != rule->classMask ||
        quest->GetMinLevel() != rule->minLevel || recipient->GetLevel() < rule->minLevel ||
        (rule->classMask && !(recipient->getClassMask() & rule->classMask)) ||
        quest->GetPrevQuestId() != int32(rule->predecessor) || quest->IsRepeatable() ||
        quest->RewardFactionId[0] != rule->faction ||
        quest->RewardFactionValueId[0] != rule->rewardIndex ||
        quest->RewardFactionValueIdOverride[0] != 0 ||
        !std::equal(rule->items.begin(), rule->items.end(), std::begin(quest->RequiredItemId)) ||
        !std::equal(rule->itemCounts.begin(), rule->itemCounts.end(), std::begin(quest->RequiredItemCount)) ||
        !std::equal(rule->targets.begin(), rule->targets.end(), std::begin(quest->RequiredNpcOrGo)) ||
        !std::equal(rule->targetCounts.begin(), rule->targetCounts.end(), std::begin(quest->RequiredNpcOrGoCount)) ||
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

std::optional<SourceEvidence> ResolveOrdinaryOutlandQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    namespace Reviewed = IndividualProgressionReputationOrdinaryQuest;
    if (!recipient || !recipient->IsInWorld() || !recipient->GetSession() ||
        !incremental || spillover || origin.Kind != ReputationRewardKind::Quest ||
        origin.OriginalFaction != primary || primary != destination)
        return std::nullopt;
    auto const* row = Reviewed::Find(origin.SourceId, destination);
    if (!row)
        return std::nullopt;

    Quest const* quest = sObjectMgr->GetQuestTemplate(row->id);
    if (!quest || quest->GetQuestId() != row->id || quest->GetZoneOrSort() != int32(row->zone) ||
        !Reviewed::MatchesQuestMode(*row, quest->GetQuestMethod(), quest->IsRepeatable(),
            quest->IsDaily() || quest->IsWeekly() || quest->IsMonthly() || quest->IsSeasonal()) || quest->GetFlags() != 136 ||
        quest->GetQuestLevel() != int32(row->level) || quest->GetMinLevel() != row->minLevel ||
        quest->GetMaxLevel() != 0 || quest->GetAllowableRaces() != row->raceMask ||
        quest->GetRequiredClasses() || quest->GetPrevQuestId() != int32(row->predecessor) || quest->GetExclusiveGroup() ||
        quest->GetBreadcrumbForQuestId() || quest->GetRequiredSkill() ||
        !Reviewed::MatchesRepRequirements(*row, quest->GetRequiredMinRepFaction(), quest->GetRequiredMinRepValue(),
            quest->GetRequiredMaxRepFaction(), quest->GetRequiredMaxRepValue()) ||
        quest->GetRepObjectiveFaction() || quest->GetRepObjectiveFaction2() ||
        quest->GetPlayersSlain() || quest->GetTimeAllowed() || quest->GetSrcItemId() ||
        quest->GetSrcSpell())
        return std::nullopt;
    static_assert(QUEST_REPUTATIONS_COUNT == 5, "REP quest reward slot layout changed");
    for (unsigned i = 0; i < QUEST_REPUTATIONS_COUNT; ++i)
        if (!Reviewed::MatchesRewardSlot(*row, i, quest->RewardFactionId[i],
            quest->RewardFactionValueId[i], quest->RewardFactionValueIdOverride[i]))
            return std::nullopt;
    if (!std::equal(row->targets.begin(), row->targets.end(), std::begin(quest->RequiredNpcOrGo)) ||
        !std::equal(row->counts.begin(), row->counts.end(), std::begin(quest->RequiredNpcOrGoCount)))
        return std::nullopt;
    static_assert(QUEST_ITEM_OBJECTIVES_COUNT == 6, "REP quest item layout changed");
    for (unsigned i = 0; i < QUEST_ITEM_OBJECTIVES_COUNT; ++i)
        if (!Reviewed::MatchesItemSlot(*row, i, quest->RequiredItemId[i], quest->RequiredItemCount[i]))
            return std::nullopt;

    uint16 const slot = recipient->FindQuestSlot(row->id);
    bool const logged = slot < MAX_QUEST_LOG_SIZE && recipient->GetQuestSlotQuestId(slot) == row->id;
    if (!logged && !row->repeatable)
        return std::nullopt;
    std::array<Reviewed::Id, 4> counters{};
    if (logged)
        for (uint8 i = 0; i < counters.size(); ++i)
            counters[i] = recipient->GetQuestSlotCounter(slot, i);
    auto const team = recipient->GetTeamId(true);
    uint32 const teamFaction = team == TEAM_ALLIANCE ? 946u : (team == TEAM_HORDE ? 947u : 0u);
    bool const predecessorRewarded = row->predecessor && recipient->GetQuestRewardStatus(row->predecessor);
    if (!Reviewed::MatchesPredecessor(*row, quest->GetPrevQuestId(), predecessorRewarded))
        return std::nullopt;
    bool const completed = Reviewed::CompletedAtTurnIn(*row,
        recipient->GetQuestStatus(row->id) == QUEST_STATUS_COMPLETE,
        origin.QuestRequiredItemsPresent, origin.QuestTurnInCreatureEntry);
    if (!Reviewed::MatchesRecipient(*row, recipient->GetMapId(), recipient->GetZoneId(),
        recipient->GetLevel(), recipient->getRaceMask(), teamFaction,
        completed, logged, counters, origin.QuestRequiredItemsPresent,
        origin.QuestTurnInCreatureEntry, predecessorRewarded))
        return std::nullopt;

    // Core's normal turn-in checks remain authoritative. This only classifies
    // the reputation source; effective stage and entitlement are checked separately.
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

std::optional<SourceEvidence> ResolveMurkbloodEscortQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    namespace Escort = IndividualProgressionReputationEscortQuest;
    if (!recipient || !recipient->IsInWorld() || !recipient->GetSession() ||
        origin.Kind != ReputationRewardKind::Quest || origin.OriginalFaction != primary ||
        primary != destination || !incremental || spillover)
        return std::nullopt;

    auto const* row = Escort::Find(origin.SourceId, destination);
    if (!row)
        return std::nullopt;
    Quest const* quest = sObjectMgr->GetQuestTemplate(row->id);
    if (!quest || quest->GetQuestId() != row->id || quest->GetQuestMethod() != 2 ||
        quest->GetZoneOrSort() != 3518 || quest->GetQuestLevel() != 67 ||
        quest->GetMinLevel() != 64 || quest->GetMaxLevel() || quest->GetFlags() != 130 ||
        !quest->HasSpecialFlag(QUEST_SPECIAL_FLAGS_EXPLORATION_OR_EVENT) ||
        quest->IsRepeatable() || quest->IsDaily() || quest->IsWeekly() ||
        quest->IsMonthly() || quest->IsSeasonal() || quest->GetAllowableRaces() != row->raceMask ||
        quest->GetRequiredClasses() || quest->GetPrevQuestId() ||
        quest->GetNextQuestId() != row->next || quest->GetExclusiveGroup() != row->exclusive ||
        quest->GetBreadcrumbForQuestId() || quest->GetRequiredSkill() ||
        quest->GetRequiredMinRepFaction() || quest->GetRequiredMaxRepFaction() ||
        quest->GetRepObjectiveFaction() || quest->GetRepObjectiveFaction2() ||
        quest->GetPlayersSlain() || quest->GetTimeAllowed() || quest->GetSrcItemId() || quest->GetSrcSpell())
        return std::nullopt;

    static_assert(QUEST_REPUTATIONS_COUNT == 5, "REP quest reward slot layout changed");
    for (unsigned i = 0; i < QUEST_REPUTATIONS_COUNT; ++i)
        if (!Escort::MatchesRewardSlot(*row, i, quest->RewardFactionId[i],
            quest->RewardFactionValueId[i], quest->RewardFactionValueIdOverride[i]))
            return std::nullopt;
    for (unsigned i = 0; i < QUEST_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredNpcOrGo[i] || quest->RequiredNpcOrGoCount[i])
            return std::nullopt;
    for (unsigned i = 0; i < QUEST_ITEM_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredItemId[i] || quest->RequiredItemCount[i])
            return std::nullopt;

    uint16 const slot = recipient->FindQuestSlot(row->id);
    bool const logged = slot < MAX_QUEST_LOG_SIZE && recipient->GetQuestSlotQuestId(slot) == row->id;
    auto const originalTeam = recipient->GetTeamId(true);
    auto const team = originalTeam == TEAM_ALLIANCE ? Escort::Team::Alliance :
        originalTeam == TEAM_HORDE ? Escort::Team::Horde : Escort::Team::Other;
    Escort::Facts facts{origin.SourceId, primary, destination, origin.QuestTurnInCreatureEntry,
        recipient->GetMapId(), recipient->getRaceMask(), team, incremental && !spillover,
        recipient->GetQuestStatus(row->id) == QUEST_STATUS_COMPLETE, logged, true,
        sIndividualProgression->hasPassedProgression(recipient, PROGRESSION_PRE_TBC)};
    // Native event completion and quest turn-in remain authoritative. Do not
    // require this recipient to have started the escort, or complete it again.
    if (!Escort::Matches(facts))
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

std::optional<SourceEvidence> ResolveSkyguardQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    namespace Skyguard = IndividualProgressionReputationSkyguardQuest;
    if (!recipient || !recipient->IsInWorld() || !recipient->GetSession() ||
        origin.Kind != ReputationRewardKind::Quest || origin.OriginalFaction != primary ||
        primary != 1031 || destination != 1031 || !incremental || spillover)
        return std::nullopt;

    auto const* row = Skyguard::Find(origin.SourceId);
    if (!row)
        return std::nullopt;
    Quest const* quest = sObjectMgr->GetQuestTemplate(row->id);
    if (!quest || quest->GetQuestId() != row->id || quest->GetQuestMethod() != 2 ||
        quest->GetZoneOrSort() != int32(row->sort) || quest->GetQuestLevel() != 70 ||
        quest->GetMinLevel() != 70 || quest->GetMaxLevel() || quest->GetFlags() != row->flags ||
        quest->IsRepeatable() || quest->IsDaily() || quest->IsWeekly() ||
        quest->IsMonthly() || quest->IsSeasonal() ||
        quest->HasSpecialFlag(QUEST_SPECIAL_FLAGS_EXPLORATION_OR_EVENT) ||
        quest->GetAllowableRaces() != row->races || quest->GetRequiredClasses() ||
        quest->GetPrevQuestId() != int32(row->predecessor) || quest->GetNextQuestId() != row->next ||
        quest->GetNextQuestInChain() != row->chain || quest->GetExclusiveGroup() ||
        quest->GetBreadcrumbForQuestId() || quest->GetRequiredSkill() != row->skill ||
        quest->GetRequiredSkillValue() != row->skillPoints || quest->GetSrcItemId() != row->startItem ||
        quest->GetSrcSpell() || quest->GetRequiredMinRepFaction() || quest->GetRequiredMaxRepFaction() ||
        quest->GetRepObjectiveFaction() || quest->GetRepObjectiveFaction2() ||
        quest->GetPlayersSlain() || quest->GetTimeAllowed())
        return std::nullopt;

    static_assert(QUEST_REPUTATIONS_COUNT == 5 && QUEST_OBJECTIVES_COUNT == 4 &&
        QUEST_ITEM_OBJECTIVES_COUNT == 6, "REP quest layout changed");
    for (unsigned i = 0; i < QUEST_REPUTATIONS_COUNT; ++i)
        if (!Skyguard::MatchesReward(*row, i, quest->RewardFactionId[i],
            quest->RewardFactionValueId[i], quest->RewardFactionValueIdOverride[i]))
            return std::nullopt;
    for (unsigned i = 0; i < QUEST_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredNpcOrGo[i] != row->targets[i] ||
            quest->RequiredNpcOrGoCount[i] != row->counts[i])
            return std::nullopt;
    for (unsigned i = 0; i < QUEST_ITEM_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredItemId[i] != row->items[i] ||
            quest->RequiredItemCount[i] != row->itemCounts[i])
            return std::nullopt;

    uint16 const slot = recipient->FindQuestSlot(row->id);
    bool const logged = slot < MAX_QUEST_LOG_SIZE && recipient->GetQuestSlotQuestId(slot) == row->id;
    std::array<Skyguard::Id,4> counters{};
    if (logged)
        for (uint8 i = 0; i < counters.size(); ++i)
            counters[i] = recipient->GetQuestSlotCounter(slot, i);
    // Core captures the actual involved NPC and logged COMPLETE before item
    // consumption. Do not reimpose a predecessor or riding requirement on a
    // completed quest, or require the recipient to have summoned its targets.
    Skyguard::Facts facts{origin.SourceId, primary, destination, origin.QuestTurnInCreatureEntry,
        recipient->GetMapId(), recipient->getRaceMask(), incremental && !spillover,
        logged, origin.QuestRequiredItemsPresent, true,
        sIndividualProgression->hasPassedProgression(recipient, PROGRESSION_PRE_TBC), counters};
    if (!Skyguard::Matches(facts))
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

std::optional<SourceEvidence> ResolveSkyguardExtendedQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    namespace Extended = IndividualProgressionReputationSkyguardExtendedQuest;
    if (!recipient || !recipient->IsInWorld() || !recipient->GetSession() ||
        origin.Kind != ReputationRewardKind::Quest || origin.OriginalFaction != primary ||
        primary != destination || (destination != 1031 && destination != 1038) ||
        !incremental || spillover)
        return std::nullopt;

    auto const* row = Extended::Find(origin.SourceId);
    if (!row)
        return std::nullopt;
    Quest const* quest = sObjectMgr->GetQuestTemplate(row->id);
    if (!quest || quest->GetQuestId() != row->id || quest->GetQuestMethod() != row->method ||
        quest->GetZoneOrSort() != int32(row->sort) || quest->GetQuestLevel() != 70 ||
        quest->GetMinLevel() != 70 || quest->GetMaxLevel() || quest->GetFlags() != row->flags ||
        quest->IsRepeatable() != bool(row->special & 1) || quest->IsDaily() != bool(row->flags & 4096) ||
        quest->IsWeekly() || quest->IsMonthly() || quest->IsSeasonal() ||
        quest->HasSpecialFlag(QUEST_SPECIAL_FLAGS_EXPLORATION_OR_EVENT) != bool(row->special & 2) ||
        quest->GetAllowableRaces() != row->races || quest->GetRequiredClasses() != row->classes ||
        quest->GetPrevQuestId() != int32(row->predecessor) || quest->GetNextQuestId() != row->next ||
        quest->GetNextQuestInChain() != row->chain || quest->GetExclusiveGroup() != row->exclusive ||
        quest->GetBreadcrumbForQuestId() || quest->GetRequiredSkill() != row->skill ||
        quest->GetRequiredSkillValue() != row->skillPoints || quest->GetSrcItemId() != row->startItem ||
        quest->GetSrcSpell() != row->sourceSpell || quest->GetRequiredMinRepFaction() != row->minRepFaction ||
        quest->GetRequiredMinRepValue() != row->minRep || quest->GetRequiredMaxRepFaction() ||
        quest->GetRequiredMaxRepValue() || quest->GetRepObjectiveFaction() ||
        quest->GetRepObjectiveFaction2() || quest->GetPlayersSlain() || quest->GetTimeAllowed())
        return std::nullopt;

    static_assert(QUEST_REPUTATIONS_COUNT == 5 && QUEST_OBJECTIVES_COUNT == 4 &&
        QUEST_ITEM_OBJECTIVES_COUNT == 6, "REP quest layout changed");
    for (unsigned i = 0; i < QUEST_REPUTATIONS_COUNT; ++i)
        if (!Extended::MatchesReward(*row, i, quest->RewardFactionId[i],
            quest->RewardFactionValueId[i], quest->RewardFactionValueIdOverride[i]))
            return std::nullopt;
    for (unsigned i = 0; i < QUEST_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredNpcOrGo[i] != row->targets[i] ||
            quest->RequiredNpcOrGoCount[i] != row->counts[i])
            return std::nullopt;
    for (unsigned i = 0; i < QUEST_ITEM_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredItemId[i] != row->items[i] ||
            quest->RequiredItemCount[i] != row->itemCounts[i])
            return std::nullopt;

    uint16 const slot = recipient->FindQuestSlot(row->id);
    bool const logged = slot < MAX_QUEST_LOG_SIZE && recipient->GetQuestSlotQuestId(slot) == row->id;
    std::array<Extended::Id,4> counters{};
    if (logged)
        for (uint8 i = 0; i < counters.size(); ++i)
            counters[i] = recipient->GetQuestSlotCounter(slot, i);
    // The existing Core snapshot certifies the actual involved NPC before
    // consumption, including native-eligible unlogged repeatable item hand-ins.
    // Logged event/daily quests need that same native COMPLETE evidence.
    // Resolve each native reward slot independently; do not synthesize a second gain.
    Extended::Facts facts{origin.SourceId, primary, destination, origin.QuestTurnInCreatureEntry,
        recipient->GetMapId(), recipient->getRaceMask(), recipient->getClassMask(), incremental && !spillover,
        logged, origin.QuestRequiredItemsPresent, true,
        sIndividualProgression->hasPassedProgression(recipient, PROGRESSION_PRE_TBC), counters};
    if (!Extended::Matches(facts))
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

std::optional<SourceEvidence> ResolveNetherwingQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    namespace Netherwing = IndividualProgressionReputationNetherwingQuest;
    if (!recipient || !recipient->IsInWorld() || !recipient->GetSession() ||
        origin.Kind != ReputationRewardKind::Quest || origin.OriginalFaction != primary ||
        primary != destination || destination != 1015 ||
        !incremental || spillover)
        return std::nullopt;

    auto const* row = Netherwing::Find(origin.SourceId);
    if (!row)
        return std::nullopt;
    Quest const* quest = sObjectMgr->GetQuestTemplate(row->id);
    if (!quest || quest->GetQuestId() != row->id || quest->GetQuestMethod() != row->method ||
        quest->GetZoneOrSort() != 3520 || quest->GetQuestLevel() != 70 ||
        quest->GetMinLevel() != 70 || quest->GetMaxLevel() || quest->GetFlags() != row->flags ||
        quest->IsRepeatable() != bool(row->special & 1) || quest->IsDaily() != bool(row->flags & 4096) ||
        quest->IsWeekly() || quest->IsMonthly() || quest->IsSeasonal() ||
        quest->HasSpecialFlag(QUEST_SPECIAL_FLAGS_EXPLORATION_OR_EVENT) != bool(row->special & 2) ||
        quest->GetAllowableRaces() != row->races || quest->GetRequiredClasses() ||
        quest->GetPrevQuestId() != row->predecessor || quest->GetNextQuestId() ||
        quest->GetNextQuestInChain() != row->chain || quest->GetExclusiveGroup() != row->exclusive ||
        quest->GetBreadcrumbForQuestId() || quest->GetRequiredSkill() != row->skill ||
        quest->GetRequiredSkillValue() != row->skillPoints || quest->GetSrcItemId() != row->startItem ||
        quest->GetSrcSpell() || quest->GetRequiredMinRepFaction() != row->minRepFaction ||
        quest->GetRequiredMinRepValue() != row->minRep || quest->GetRequiredMaxRepFaction() ||
        quest->GetRequiredMaxRepValue() || quest->GetRepObjectiveFaction() ||
        quest->GetRepObjectiveFaction2() || quest->GetPlayersSlain() || quest->GetTimeAllowed())
        return std::nullopt;

    static_assert(QUEST_REPUTATIONS_COUNT == 5 && QUEST_OBJECTIVES_COUNT == 4 &&
        QUEST_ITEM_OBJECTIVES_COUNT == 6, "REP quest layout changed");
    for (unsigned i = 0; i < QUEST_REPUTATIONS_COUNT; ++i)
        if (!Netherwing::MatchesReward(*row, i, quest->RewardFactionId[i],
            quest->RewardFactionValueId[i], quest->RewardFactionValueIdOverride[i]))
            return std::nullopt;
    for (unsigned i = 0; i < QUEST_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredNpcOrGo[i] != row->targets[i] ||
            quest->RequiredNpcOrGoCount[i] != row->counts[i])
            return std::nullopt;
    for (unsigned i = 0; i < QUEST_ITEM_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredItemId[i] != row->items[i] ||
            quest->RequiredItemCount[i] != row->itemCounts[i])
            return std::nullopt;

    uint16 const slot = recipient->FindQuestSlot(row->id);
    bool const logged = slot < MAX_QUEST_LOG_SIZE && recipient->GetQuestSlotQuestId(slot) == row->id;
    std::array<Netherwing::Id,4> counters{};
    if (logged)
        for (uint8 i = 0; i < counters.size(); ++i)
            counters[i] = recipient->GetQuestSlotCounter(slot, i);
    // The existing Core snapshot certifies the actual involved NPC before
    // consumption, including native-eligible unlogged repeatable item hand-ins.
    // Logged event/daily quests need that same native COMPLETE evidence.
    // Native racing, riding, reputation and profession requirements remain
    // authoritative. The initial reputation override is fingerprinted, not rewritten.
    Netherwing::Facts facts{origin.SourceId, primary, destination, origin.QuestTurnInCreatureEntry,
        recipient->GetMapId(), recipient->getRaceMask(), incremental && !spillover,
        logged, origin.QuestRequiredItemsPresent, true,
        sIndividualProgression->hasPassedProgression(recipient, PROGRESSION_PRE_TBC), counters};
    if (!Netherwing::Matches(facts))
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

std::optional<SourceEvidence> ResolveRegionalQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    namespace Regional = IndividualProgressionReputationRegionalQuest;
    if (!recipient || !recipient->IsInWorld() || !recipient->GetSession() ||
        origin.Kind != ReputationRewardKind::Quest || origin.OriginalFaction != primary ||
        primary != destination || (destination != 922 && destination != 970 && destination != 911) ||
        !incremental || spillover)
        return std::nullopt;

    auto const* row = Regional::Find(origin.SourceId);
    if (!row)
        return std::nullopt;
    Quest const* quest = sObjectMgr->GetQuestTemplate(row->id);
    if (!quest || quest->GetQuestId() != row->id || quest->GetQuestMethod() != row->method ||
        quest->GetZoneOrSort() != int32(row->sort) || quest->GetQuestLevel() != row->level ||
        quest->GetMinLevel() != row->minLevel || quest->GetMaxLevel() || quest->GetFlags() != row->flags ||
        quest->IsRepeatable() != bool(row->special & 1) || quest->IsDaily() != bool(row->flags & 4096) ||
        quest->IsWeekly() || quest->IsMonthly() || quest->IsSeasonal() ||
        quest->HasSpecialFlag(QUEST_SPECIAL_FLAGS_EXPLORATION_OR_EVENT) != bool(row->special & 2) ||
        quest->GetAllowableRaces() != row->races || quest->GetRequiredClasses() ||
        quest->GetPrevQuestId() != row->predecessor || quest->GetNextQuestId() != row->next ||
        quest->GetNextQuestInChain() != row->chain || quest->GetExclusiveGroup() ||
        quest->GetBreadcrumbForQuestId() || quest->GetRequiredSkill() ||
        quest->GetRequiredSkillValue() || quest->GetSrcItemId() != row->startItem ||
        quest->GetSrcSpell() || quest->GetRequiredMinRepFaction() != row->minRepFaction ||
        quest->GetRequiredMinRepValue() != row->minRep || quest->GetRequiredMaxRepFaction() != row->maxRepFaction ||
        quest->GetRequiredMaxRepValue() != row->maxRep || quest->GetRepObjectiveFaction() ||
        quest->GetRepObjectiveFaction2() || quest->GetPlayersSlain() || quest->GetTimeAllowed())
        return std::nullopt;

    static_assert(QUEST_REPUTATIONS_COUNT == 5 && QUEST_OBJECTIVES_COUNT == 4 &&
        QUEST_ITEM_OBJECTIVES_COUNT == 6, "REP quest layout changed");
    for (unsigned i = 0; i < QUEST_REPUTATIONS_COUNT; ++i)
        if (!Regional::MatchesReward(*row, i, quest->RewardFactionId[i],
            quest->RewardFactionValueId[i], quest->RewardFactionValueIdOverride[i]))
            return std::nullopt;
    for (unsigned i = 0; i < QUEST_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredNpcOrGo[i] != row->targets[i] ||
            quest->RequiredNpcOrGoCount[i] != row->counts[i])
            return std::nullopt;
    for (unsigned i = 0; i < QUEST_ITEM_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredItemId[i] != row->items[i] ||
            quest->RequiredItemCount[i] != row->itemCounts[i])
            return std::nullopt;

    uint16 const slot = recipient->FindQuestSlot(row->id);
    bool const logged = slot < MAX_QUEST_LOG_SIZE && recipient->GetQuestSlotQuestId(slot) == row->id;
    std::array<Regional::Id,4> counters{};
    if (logged)
        for (uint8 i = 0; i < counters.size(); ++i)
            counters[i] = recipient->GetQuestSlotCounter(slot, i);
    // The existing Core snapshot certifies the actual involved NPC before
    // consumption, including native-eligible unlogged repeatable item hand-ins.
    // Logged event/daily quests need that same native COMPLETE evidence.
    // Native quest acceptance and prerequisite checks remain authoritative.
    // Each direct reward leg is matched independently. This resolver grants
    // ordinary stage-eight TBC evidence, not an early-race exception.
    Regional::Facts facts{origin.SourceId, primary, destination, origin.QuestTurnInCreatureEntry,
        recipient->GetMapId(), recipient->getRaceMask(), incremental && !spillover,
        logged, origin.QuestRequiredItemsPresent, true,
        sIndividualProgression->hasPassedProgression(recipient, PROGRESSION_PRE_TBC), counters};
    if (!Regional::Matches(facts))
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

std::optional<SourceEvidence> ResolveConsortiumQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    namespace Consortium = IndividualProgressionReputationConsortiumQuest;
    if (!recipient || !recipient->IsInWorld() || !recipient->GetSession() ||
        origin.Kind != ReputationRewardKind::Quest || origin.OriginalFaction != primary ||
        primary != destination || destination != 933 ||
        !incremental || spillover)
        return std::nullopt;

    auto const* row = Consortium::Find(origin.SourceId);
    if (!row)
        return std::nullopt;
    Quest const* quest = sObjectMgr->GetQuestTemplate(row->id);
    if (!quest || quest->GetQuestId() != row->id || quest->GetQuestMethod() != row->method ||
        quest->GetZoneOrSort() != row->sort || quest->GetQuestLevel() != row->level ||
        quest->GetMinLevel() != row->minLevel || quest->GetMaxLevel() || quest->GetFlags() != row->flags ||
        quest->IsRepeatable() != bool(row->special & 1) || quest->IsDaily() != bool(row->flags & 4096) ||
        quest->IsWeekly() || quest->IsMonthly() || quest->IsSeasonal() ||
        quest->HasSpecialFlag(QUEST_SPECIAL_FLAGS_EXPLORATION_OR_EVENT) != bool(row->special & 2) ||
        quest->GetAllowableRaces() != row->races || quest->GetRequiredClasses() ||
        quest->GetPrevQuestId() != row->predecessor || quest->GetNextQuestId() != row->next ||
        quest->GetNextQuestInChain() != row->chain || quest->GetExclusiveGroup() != row->exclusive ||
        quest->GetBreadcrumbForQuestId() || quest->GetRequiredSkill() != row->skill ||
        quest->GetRequiredSkillValue() != row->skillPoints || quest->GetSrcItemId() != row->startItem ||
        quest->GetSrcSpell() != row->sourceSpell || quest->GetRequiredMinRepFaction() != row->minRepFaction ||
        quest->GetRequiredMinRepValue() != row->minRep || quest->GetRequiredMaxRepFaction() != row->maxRepFaction ||
        quest->GetRequiredMaxRepValue() != row->maxRep || quest->GetRepObjectiveFaction() ||
        quest->GetRepObjectiveFaction2() || quest->GetPlayersSlain() || quest->GetTimeAllowed())
        return std::nullopt;

    static_assert(QUEST_REPUTATIONS_COUNT == 5 && QUEST_OBJECTIVES_COUNT == 4 &&
        QUEST_ITEM_OBJECTIVES_COUNT == 6, "REP quest layout changed");
    for (unsigned i = 0; i < QUEST_REPUTATIONS_COUNT; ++i)
        if (!Consortium::MatchesReward(*row, i, quest->RewardFactionId[i],
            quest->RewardFactionValueId[i], quest->RewardFactionValueIdOverride[i]))
            return std::nullopt;
    for (unsigned i = 0; i < QUEST_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredNpcOrGo[i] != row->targets[i] ||
            quest->RequiredNpcOrGoCount[i] != row->counts[i])
            return std::nullopt;
    for (unsigned i = 0; i < QUEST_ITEM_OBJECTIVES_COUNT; ++i)
        if (quest->RequiredItemId[i] != row->items[i] ||
            quest->RequiredItemCount[i] != row->itemCounts[i])
            return std::nullopt;

    uint16 const slot = recipient->FindQuestSlot(row->id);
    bool const logged = slot < MAX_QUEST_LOG_SIZE && recipient->GetQuestSlotQuestId(slot) == row->id;
    std::array<Consortium::Id,4> counters{};
    if (logged)
        for (uint8 i = 0; i < counters.size(); ++i)
            counters[i] = recipient->GetQuestSlotCounter(slot, i);
    // The existing Core snapshot certifies the actual involved NPC before
    // consumption, including native-eligible unlogged repeatable item hand-ins.
    // Logged event/daily quests need that same native COMPLETE evidence.
    // Native quest acceptance and prerequisite checks remain authoritative.
    // Preserve native profession, reputation and scripted-event requirements.
    // This batch covers ordinary stage-eight TBC sources, not dungeon dailies.
    Consortium::Facts facts{origin.SourceId, primary, destination, origin.QuestTurnInCreatureEntry,
        recipient->GetMapId(), recipient->getRaceMask(), incremental && !spillover,
        logged, origin.QuestRequiredItemsPresent, true,
        sIndividualProgression->hasPassedProgression(recipient, PROGRESSION_PRE_TBC), counters};
    if (!Consortium::Matches(facts))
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
