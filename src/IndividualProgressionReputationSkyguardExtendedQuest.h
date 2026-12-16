// REP: reviewed remaining NPC-backed Skyguard and Ogri'la quests.
#pragma once
#include <array>
#include <cstdint>

namespace IndividualProgressionReputationSkyguardExtendedQuest
{
using Id = std::uint32_t;
struct Row
{
    Id id, giver, sort, flags, method, special, races, classes, startItem, sourceSpell;
    Id predecessor, next, chain;
    std::int32_t exclusive;
    Id skill, skillPoints, minRepFaction;
    std::int32_t minRep;
    std::array<Id,5> factions;
    std::array<std::int32_t,5> indices;
    std::array<std::int32_t,4> targets;
    std::array<Id,4> counts;
    std::array<Id,6> items, itemCounts;
};
constexpr Row Rows[] = {
    {11006,23042,3679,136,0,1,0,0,0,0,11004,0,0,0,762,225,0,0,{1031,0,0,0,0},{4,0,0,0,0},{0,0,0,0},{0,0,0,0},{32388,0,0,0,0,0},{6,0,0,0,0,0}},
    {11008,23048,3679,4224,2,1,0,0,32406,0,11098,0,0,0,762,225,0,0,{1031,0,0,0,0},{6,0,0,0,0},{22991,0,0,0},{20,0,0,0},{0,32406,0,0,0,0},{0,1,0,0,0,0}},
    {11010,23120,3522,128,2,0,0,511,32456,40197,0,11023,11023,11010,0,0,0,0,{1031,1038,0,0,0},{7,7,0,0,0},{23118,0,0,0},{15,0,0,0},{0,32456,0,0,0,0},{0,1,0,0,0,0}},
    {11023,23120,3522,4224,2,1,0,0,32456,40197,11010,0,0,0,0,0,0,0,{1031,1038,0,0,0},{7,7,0,0,0},{23118,0,0,0},{15,0,0,0},{0,32456,0,0,0,0},{0,1,0,0,0,0}},
    {11026,23253,3522,128,2,0,0,0,32696,0,0,0,0,0,0,0,1038,9000,{1038,1031,0,0,0},{6,6,0,0,0},{23327,0,0,0},{15,0,0,0},{0,32696,0,0,0,0},{0,1,0,0,0,0}},
    {11058,23233,3522,138,2,2,0,0,0,0,11025,11010,11080,-11010,0,0,0,0,{1038,1031,0,0,0},{5,5,0,0,0},{0,0,0,0},{0,0,0,0},{0,0,0,0,0,0},{0,0,0,0,0,0}},
    {11059,23233,3522,136,2,0,0,0,0,0,11025,0,0,0,0,0,0,0,{1038,1031,0,0,0},{7,7,0,0,0},{0,0,0,0},{0,0,0,0},{32697,0,0,0,0,0},{1,0,0,0,0,0}},
    {11065,23335,3522,128,2,0,0,0,32698,0,11025,11078,11066,0,0,0,0,0,{1031,1038,0,0,0},{6,6,0,0,0},{23343,0,0,0},{5,0,0,0},{0,32698,0,0,0,0},{0,1,0,0,0,0}},
    {11066,23335,3522,4224,2,1,0,0,32698,0,11065,0,0,0,0,0,0,0,{1031,1038,0,0,0},{6,6,0,0,0},{23343,0,0,0},{5,0,0,0},{0,32698,0,0,0,0},{0,1,0,0,0,0}},
    {11074,23306,3519,136,0,1,0,0,0,0,11885,0,0,0,762,225,0,0,{1031,0,0,0,0},{6,0,0,0,0},{0,0,0,0},{0,0,0,0},{32715,32717,32716,32718,0,0},{1,1,1,1,0,0}},
    {11085,23048,3679,4226,2,3,0,0,0,0,0,0,0,0,762,225,0,0,{1031,0,0,0,0},{4,0,0,0,0},{0,0,0,0},{0,0,0,0},{0,0,0,0,0,0},{0,0,0,0,0,0}},
    {11093,23415,3679,128,2,0,0,0,32834,0,0,0,0,0,762,225,0,0,{1031,0,0,0,0},{5,0,0,0,0},{0,23438,0,0},{0,10,0,0},{32834,0,0,0,0,0},{1,0,0,0,0,0}},
    {11102,23120,3522,128,2,0,0,1024,32456,40197,0,11023,11023,11010,0,0,0,0,{1031,1038,0,0,0},{7,7,0,0,0},{23118,0,0,0},{15,0,0,0},{0,32456,0,0,0,0},{0,1,0,0,0,0}},
};
constexpr Row const* Find(Id id)
{
    for (auto const& r : Rows)
        if (r.id == id) return &r;
    return nullptr;
}
constexpr bool MatchesReward(Row const& r, unsigned slot, Id faction, std::int32_t index, std::int32_t overrideValue)
{
    return slot < 5 && faction == r.factions[slot] && index == r.indices[slot] && overrideValue == 0;
}
constexpr bool ItemOnlyUnlogged(Row const& r)
{
    if (r.method != 0 || r.special != 1 || (r.flags & 4096) || r.startItem || r.sourceSpell)
        return false;
    for (unsigned i=0; i<4; ++i)
        if (r.targets[i] || r.counts[i]) return false;
    for (auto n : r.itemCounts)
        if (n) return true;
    return false;
}
struct Facts
{
    Id id, primary, destination, giver, map, raceMask, classMask;
    bool direct, logged, itemsPresent, definitionMatches, stage8;
    std::array<Id,4> counters;
};
constexpr bool Matches(Facts const& f)
{
    auto const* r = Find(f.id);
    if (!r || f.primary != f.destination || (f.destination != 1031 && f.destination != 1038) ||
        f.giver != r->giver || f.map != 530 || !f.raceMask || !f.classMask ||
        (r->races && !(r->races & f.raceMask)) || (r->classes && !(r->classes & f.classMask)) ||
        !f.direct || !f.definitionMatches || !f.stage8 || (!f.logged && !ItemOnlyUnlogged(*r)))
        return false;
    bool faction = false;
    for (auto id : r->factions)
        if (id == f.destination) faction = true;
    if (!faction) return false;
    for (auto n : r->itemCounts)
        if (n && !f.itemsPresent) return false;
    for (unsigned i=0; i<4; ++i)
        if (f.counters[i] < r->counts[i]) return false;
    return true;
}
}
