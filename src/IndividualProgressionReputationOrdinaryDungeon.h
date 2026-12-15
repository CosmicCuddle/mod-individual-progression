// CosmicCuddle: reviewed ordinary Outland dungeon reputation routes.
#pragma once
#include <cstdint>

namespace IndividualProgressionReputationOrdinaryDungeon
{
// Source classification only. Native resolver must additionally verify the
// actual spawn, positive team-eligible reward, instance, phase and IP access.
constexpr bool Matches(std::uint32_t map, std::uint32_t faction, unsigned difficulty)
{
    if (difficulty != 0) // Normal-mode pilot; heroic variants reviewed separately.
        return false;
    switch (map)
    {
        case 540: case 542: case 543: return faction == 946 || faction == 947;
        case 545: case 546: case 547: return faction == 942;
        case 552: case 553: case 554: return faction == 935;
        case 555: case 556: case 558: return faction == 1011;
        case 557: return faction == 933;
        default: return false;
    }
}
}
