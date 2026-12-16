// REP: reviewed single-faction nonrepeatable Skyguard quest sources.
#pragma once
#include <array>
#include <cstdint>

namespace IndividualProgressionReputationSkyguardQuest
{
using Id = std::uint32_t;
struct Row
{
    Id id, giver, sort, flags, races, startItem, predecessor, next, chain, skill, skillPoints;
    std::int32_t rewardIndex;
    std::array<std::int32_t,4> targets;
    std::array<Id,4> counts;
    std::array<Id,6> items, itemCounts;
};
constexpr Row Rows[] = {
    {11004,23042,3679,136,0,0,0,0,0,762,225,5,{0,0,0,0},{0,0,0,0},{32388,0,0,0,0,0},{6,0,0,0,0,0}},
    {11005,23038,3679,136,0,0,11004,0,0,0,0,5,{23066,23067,23068,0},{1,1,1,0},{0,0,0,0,0,0},{0,0,0,0,0,0}},
    {11021,23038,3679,128,0,32523,0,0,11024,762,225,3,{0,0,0,0},{0,0,0,0},{32523,0,0,0,0,0},{1,0,0,0,0,0}},
    {11024,22292,3703,128,0,32564,11021,0,11028,762,225,3,{0,0,0,0},{0,0,0,0},{32564,0,0,0,0,0},{1,0,0,0,0,0}},
    {11028,23038,3679,136,0,0,11024,0,0,762,225,3,{0,0,0,0},{0,0,0,0},{0,0,0,0,0,0},{0,0,0,0,0,0}},
    {11029,23306,3679,128,0,32741,11056,0,11885,762,225,4,{0,0,0,0},{0,0,0,0},{32742,32741,0,0,0,0},{1,1,0,0,0,0}},
    {11056,23306,3679,136,0,0,11028,0,11029,762,225,3,{0,0,0,0},{0,0,0,0},{32687,0,0,0,0,0},{1,0,0,0,0,0}},
    {11062,23334,3522,136,0,0,11030,0,0,0,0,1,{0,0,0,0},{0,0,0,0},{0,0,0,0,0,0},{0,0,0,0,0,0}},
    {11073,23038,3679,136,0,0,11885,0,0,0,0,8,{21838,0,0,0},{1,0,0,0},{0,0,0,0,0,0},{0,0,0,0,0,0}},
    {11078,23334,3522,136,0,0,11010,0,0,0,0,7,{0,0,0,0},{0,0,0,0},{32732,0,0,0,0,0},{1,0,0,0,0,0}},
    {11096,23449,3703,136,0,0,0,11098,11098,762,225,5,{23450,0,0,0},{20,0,0,0},{0,0,0,0,0,0},{0,0,0,0,0,0}},
    {11098,23048,3679,128,1791,32848,11096,0,0,762,225,1,{0,0,0,0},{0,0,0,0},{32848,0,0,0,0,0},{1,0,0,0,0,0}},
    {11119,23473,3522,136,0,0,0,0,0,0,0,1,{0,0,0,0},{0,0,0,0},{0,0,0,0,0,0},{0,0,0,0,0,0}},
    {11885,23306,3679,136,0,0,11029,0,0,762,225,6,{23161,23165,23163,23162},{1,1,1,1},{0,0,0,0,0,0},{0,0,0,0,0,0}},
};
constexpr Row const* Find(Id id)
{
    for (auto const& r : Rows)
        if (r.id == id) return &r;
    return nullptr;
}
constexpr bool MatchesReward(Row const& r, unsigned slot, Id faction, std::int32_t index, std::int32_t overrideValue)
{
    return slot < 5 && faction == (slot == 0 ? 1031u : 0u) &&
        index == (slot == 0 ? r.rewardIndex : 0) && overrideValue == 0;
}
struct Facts
{
    Id id, primary, destination, giver, map, raceMask;
    bool direct, logged, itemsPresent, definitionMatches, stage8;
    std::array<Id,4> counters;
};
constexpr bool Matches(Facts const& f)
{
    auto const* r = Find(f.id);
    if (!r || f.primary != 1031 || f.destination != 1031 || f.giver != r->giver ||
        f.map != 530 || !f.raceMask || (r->races && !(r->races & f.raceMask)) ||
        !f.direct || !f.logged || !f.definitionMatches || !f.stage8)
        return false;
    for (auto n : r->itemCounts)
        if (n && !f.itemsPresent) return false;
    for (unsigned i=0; i<r->counts.size(); ++i)
        if (f.counters[i] < r->counts[i]) return false;
    return true;
}
}
