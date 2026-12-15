// CosmicCuddle: reviewed normal Hellfire Peninsula kill quest identities.
#pragma once
#include <array>
#include <cstdint>

namespace IndividualProgressionReputationOrdinaryQuest
{
using Id = std::uint32_t;
struct Row
{
    Id id, faction, raceMask, level, minLevel;
    std::array<std::int32_t, 4> targets;
    std::array<Id, 4> counts;
};
constexpr std::array<Row, 3> Rows{{
    {9385,946,1101,63,60,{16934,0,0,0},{10,0,0,0}},
    {10050,946,1101,61,58,{16904,16905,16906,0},{12,10,5,0}},
    {10220,947,690,61,58,{16904,16906,16905,0},{12,8,6,0}}
}};
constexpr Row const* Find(Id id, Id faction)
{
    for (auto const& row : Rows)
        if (row.id == id && row.faction == faction)
            return &row;
    return nullptr;
}
constexpr bool MatchesRecipient(Row const& row, Id map, Id zone, Id level, Id raceMask,
    Id teamFaction, bool completed, bool logged, std::array<Id,4> const& counters)
{
    if (map != 530 || zone != 3483 || level < row.minLevel || !(raceMask & row.raceMask) ||
        teamFaction != row.faction || !completed || !logged)
        return false;
    for (unsigned i = 0; i < row.counts.size(); ++i)
        if (counters[i] < row.counts[i])
            return false;
    return true;
}
}
