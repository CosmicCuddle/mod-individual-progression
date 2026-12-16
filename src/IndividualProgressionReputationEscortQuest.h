// REP: reviewed Totem of Kar'dash completion rewards; no quest access changes.
#pragma once
#include <cstdint>

namespace IndividualProgressionReputationEscortQuest
{
enum class Team { Alliance, Horde, Other };
struct Row
{
    std::uint32_t id, faction, giver, raceMask, next;
    std::int32_t exclusive;
    Team team;
};
constexpr Row Rows[] = {{9868,941,18063,690,10044,-9868,Team::Horde},
    {9879,978,18183,1101,0,0,Team::Alliance}};
constexpr Row const* Find(std::uint32_t id, std::uint32_t faction)
{
    for (auto const& row : Rows)
        if (row.id == id && row.faction == faction)
            return &row;
    return nullptr;
}
constexpr bool MatchesRewardSlot(Row const& row, unsigned slot, std::uint32_t faction,
    std::int32_t index, std::int32_t overrideValue)
{
    return slot < 5 && faction == (slot == 0 ? row.faction : 0u) &&
        index == (slot == 0 ? 6 : 0) && overrideValue == (slot == 0 ? 70000 : 0);
}
struct Facts
{
    std::uint32_t id, primary, destination, giver, map, raceMask;
    Team team;
    bool direct, complete, logged, definitionMatches, stage8;
};
constexpr bool Matches(Facts const& f)
{
    auto const* row = Find(f.id, f.destination);
    return row && f.primary == f.destination && f.giver == row->giver &&
        f.map == 530 && (f.raceMask & row->raceMask) && f.team == row->team &&
        f.direct && f.complete && f.logged && f.definitionMatches && f.stage8;
}
}
