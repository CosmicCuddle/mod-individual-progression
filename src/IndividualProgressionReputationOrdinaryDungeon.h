// CosmicCuddle: reviewed ordinary TBC dungeon reputation routes.
#pragma once
#include <cstdint>

namespace IndividualProgressionReputationOrdinaryDungeon
{
// Source classification only; native instance/spawn/reward checks remain mandatory.
constexpr bool Matches(std::uint32_t map, std::uint32_t faction, unsigned difficulty)
{
    if (difficulty > 1)
        return false;
    switch (map)
    {
        case 540: case 542: case 543: return faction == 946 || faction == 947;
        case 545: case 546: case 547: return faction == 942;
        case 552: case 553: case 554: return faction == 935;
        case 555: case 556: case 558: return faction == 1011;
        case 557: return faction == 933;
        case 560: return faction == 989; // Old Hillsbrad; Black Morass remains separate.
        default: return false;
    }
}
constexpr std::uint32_t ParentMap(std::uint32_t map) { return map == 560 ? 1u : 530u; }
// For normal/heroic nonraid instances, compare the active template, not merely
// the base spawn entry. Invalid configured variants are left for review.
constexpr bool MatchesTemplate(unsigned difficulty, std::uint32_t base,
    std::uint32_t heroic, bool heroicExists, std::uint32_t actual)
{
    if (!base || !actual || difficulty > 1)
        return false;
    if (difficulty == 0 || !heroic)
        return actual == base;
    return heroicExists && actual == heroic;
}
}
