// CosmicCuddle: reviewed ordinary Outland kill quest identities.
#pragma once
#include <array>
#include <cstdint>

namespace IndividualProgressionReputationOrdinaryQuest
{
using Id = std::uint32_t;
struct Row
{
    Id id, faction, zone, raceMask, level, minLevel;
    std::array<std::int32_t, 4> targets;
    std::array<Id, 4> counts;
    Id item = 0, itemCount = 0, turnInCreature = 0;
    Id secondItem = 0, secondItemCount = 0;
    Id predecessor = 0;
    bool repeatable = false;
    Id minRepFaction = 0, maxRepFaction = 0;
    std::int32_t minRep = 0, maxRep = 0;
    std::int32_t rewardOverride = 0;
};
constexpr std::array<Row, 13> Rows{{
    {9385,946,3483,1101,63,60,{16934,0,0,0},{10,0,0,0}},
    {9747,942,3521,0,62,60,{18080,18077,18079,20115},{1,6,8,6}},
    {9895,942,3521,0,62,60,{18281,0,0,0},{1,0,0,0}},
    {9900,933,3518,0,67,65,{18298,0,0,0},{1,0,0,0}},
    {9925,933,3518,0,66,64,{17981,0,0,0},{8,0,0,0}},
    {10050,946,3483,1101,61,58,{16904,16905,16906,0},{12,10,5,0}},
    {10159,942,3483,0,63,61,{19349,19350,0,0},{8,8,0,0}},
    {10220,947,3483,690,61,58,{16904,16906,16905,0},{12,8,6,0}},
    {10315,933,3523,0,70,68,{20248,0,0,0},{15,0,0,0}},
    {10336,933,3523,0,70,68,{20141,20394,0,0},{10,5,0,0}},
    {10770,942,3522,0,67,65,{21021,0,0,0},{8,0,0,0}},
    {10878,1011,3519,0,63,62,{21661,21902,21907,0},{8,4,2,0}},
    {10920,935,3519,0,65,63,{18467,0,0,0},{20,0,0,0}}
}};
// Separate item-source pilot, using pre-consumption evidence from Core.
constexpr std::array<Row, 9> ItemRows{{
    {9345,947,3483,690,61,58,{0,0,0,0},{0,0,0,0},23205,12,16858},
    {10055,946,3483,1101,61,58,{0,0,0,0},{0,0,0,0},25912,8,21209,25911,8},
    {10058,946,3483,1101,61,58,{0,0,0,0},{0,0,0,0},25938,1,16825},
    {10086,947,3483,690,61,58,{0,0,0,0},{0,0,0,0},25912,8,21283,25911,8},
    {10348,933,3523,0,69,67,{0,0,0,0},{0,0,0,0},29474,15,20810},
    {10847,1011,3519,0,62,62,{0,0,0,0},{0,0,0,0},25638,1,22292,25642,1},
    {10265,933,3523,0,69,67,{0,0,0,0},{0,0,0,0},28829,1,19880},
    {10290,933,3523,0,70,68,{0,0,0,0},{0,0,0,0},29163,4,20067},
    {10450,947,3483,690,60,58,{0,0,0,0},{0,0,0,0},30327,12,21256}
}};
// Reviewed direct follow-ups to the existing kill quest catalogue.
constexpr std::array<Row, 4> ChainRows{{
    {9894,942,3521,0,62,60,{18282,0,0,0},{1,0,0,0},0,0,18070,0,0,9747},
    {10057,946,3483,1101,61,58,{16977,16978,0,0},{1,1,0,0},0,0,16827,0,0,10050},
    {10096,942,3521,0,62,60,{18137,18136,0,0},{10,10,0,0},0,0,17909,0,0,9747},
    {10921,935,3519,0,65,63,{20682,0,0,0},{1,0,0,0},0,0,22462,0,0,10920}
}};
// Reviewed introductory and repeatable item turn-ins.
constexpr std::array<Row, 16> RepeatableRows{{
    {9893,933,3518,0,67,64,{0,0,0,0},{0,0,0,0},25433,10,18265,0,0,0,false,933,0,3000,0},
    {9892,933,3518,0,67,64,{0,0,0,0},{0,0,0,0},25433,10,18265,0,0,9893,true,933,0,3000,0},
    {9914,933,3518,0,66,64,{0,0,0,0},{0,0,0,0},25463,3,18333,0,0,0,false,0,933,0,2999},
    {9915,933,3518,0,66,64,{0,0,0,0},{0,0,0,0},25463,3,18333,0,0,9914,true,0,933,0,2999},
    {10262,933,3523,0,68,67,{0,0,0,0},{0,0,0,0},29209,10,19880,0,0,10265,false,0,0,0,0},
    {10308,933,3523,0,68,67,{0,0,0,0},{0,0,0,0},29209,10,19880,0,0,10262,true,933,0,3000,0},
    {9802,942,3521,0,63,60,{0,0,0,0},{0,0,0,0},24401,10,17909,0,0,0,false,0,942,0,8999},
    {9784,942,3521,0,64,60,{0,0,0,0},{0,0,0,0},24401,10,17909,0,0,9802,true,0,942,0,8999},
    {9882,933,3518,0,66,64,{0,0,0,0},{0,0,0,0},25416,10,18265,0,0,0,false,0,933,0,3000},
    {9883,933,3518,0,66,64,{0,0,0,0},{0,0,0,0},25416,10,18265,0,0,9882,true,0,933,0,3000},
    {10917,1011,3519,0,65,62,{0,0,0,0},{0,0,0,0},25719,30,22429,0,0,0,false,0,1011,0,8999},
    {10918,1011,3519,0,65,62,{0,0,0,0},{0,0,0,0},25719,30,22429,0,0,10917,true,0,1011,0,8999},
    {9739,970,3521,0,63,61,{0,0,0,0},{0,0,0,0},24290,10,17923,0,0,0,false,0,970,0,3000,75000},
    {9742,970,3521,0,63,61,{0,0,0,0},{0,0,0,0},24290,10,17923,0,0,9739,true,0,970,0,3000,75000},
    {9743,970,3521,0,64,61,{0,0,0,0},{0,0,0,0},24291,6,17923,0,0,0,false,0,970,0,3000,75000},
    {9744,970,3521,0,64,61,{0,0,0,0},{0,0,0,0},24291,6,17923,0,0,9743,true,0,970,0,3000,75000}
}};
// Preserve the native amount, including reviewed custom override values.
constexpr bool MatchesRewardSlot(Row const& row, unsigned slot, Id faction,
    std::int32_t index, std::int32_t overrideValue)
{
    return slot < 5 && faction == (slot == 0 ? row.faction : 0u) &&
        index == (slot == 0 ? 5 : 0) && overrideValue == (slot == 0 ? row.rewardOverride : 0);
}
constexpr bool MatchesQuestMode(Row const& row, unsigned method, bool repeatable, bool reset)
{
    return method == (row.repeatable ? 0u : 2u) && repeatable == row.repeatable && !reset;
}
constexpr bool MatchesRepRequirements(Row const& row, Id minFaction, std::int32_t minRep,
    Id maxFaction, std::int32_t maxRep)
{
    return row.minRepFaction == minFaction && row.minRep == minRep &&
        row.maxRepFaction == maxFaction && row.maxRep == maxRep;
}
// The Core snapshot requires valid NPC interaction, item possession and either
// logged COMPLETE or a native-eligible unlogged item-only repeatable turn-in.
// Item removal can change the live status to INCOMPLETE before reputation is awarded.
constexpr bool CompletedAtTurnIn(Row const& row, bool liveComplete, bool itemsPresent, Id giver)
{
    return row.item ? itemsPresent && row.turnInCreature && giver == row.turnInCreature : liveComplete;
}
constexpr bool MatchesPredecessor(Row const& row, std::int32_t livePredecessor, bool rewarded)
{
    return livePredecessor == static_cast<std::int32_t>(row.predecessor) && (!row.predecessor || rewarded);
}
// Match every native item slot, including unused slots, against the reviewed row.
constexpr bool MatchesItemSlot(Row const& row, unsigned slot, Id item, Id count)
{
    if (slot >= 6)
        return false;
    return item == (slot == 0 ? row.item : slot == 1 ? row.secondItem : 0u) &&
        count == (slot == 0 ? row.itemCount : slot == 1 ? row.secondItemCount : 0u);
}
constexpr Row const* Find(Id id, Id faction)
{
    for (auto const& row : Rows)
        if (row.id == id && row.faction == faction)
            return &row;
    for (auto const& row : ItemRows)
        if (row.id == id && row.faction == faction)
            return &row;
    for (auto const& row : ChainRows)
        if (row.id == id && row.faction == faction)
            return &row;
    for (auto const& row : RepeatableRows)
        if (row.id == id && row.faction == faction)
            return &row;
    return nullptr;
}
constexpr bool MatchesRecipient(Row const& row, Id map, Id zone, Id level, Id raceMask,
    Id teamFaction, bool completed, bool logged, std::array<Id,4> const& counters,
    bool itemsPresent = false, Id turnInCreature = 0, bool predecessorRewarded = false)
{
    if (map != 530 || zone != row.zone || level < row.minLevel || !raceMask ||
        (row.raceMask && !(raceMask & row.raceMask)) ||
        (teamFaction != 946 && teamFaction != 947) ||
        ((row.faction == 946 || row.faction == 947) && teamFaction != row.faction) || !completed || (!logged && !row.repeatable))
        return false;
    if ((row.turnInCreature && turnInCreature != row.turnInCreature) ||
        (row.item && !itemsPresent) || (row.predecessor && !predecessorRewarded))
        return false;
    for (unsigned i = 0; i < row.counts.size(); ++i)
        if (counters[i] < row.counts[i])
            return false;
    return true;
}
}
