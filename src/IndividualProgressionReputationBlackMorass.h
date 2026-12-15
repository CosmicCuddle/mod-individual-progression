// CosmicCuddle: reviewed Black Morass summoned reputation sources.
#pragma once
#include <cstdint>

namespace IndividualProgressionReputationBlackMorass
{
// Exact reviewed source families; alternate bosses are heroic-only.
constexpr bool Matches(std::uint32_t map, std::uint32_t faction, unsigned difficulty,
    std::uint64_t spawn, std::uint32_t base, std::uint32_t active,
    std::uint32_t summoner, std::uint32_t sourcePhase, std::uint32_t recipientPhase)
{
    if (map != 269 || faction != 989 || difficulty > 1 || spawn || summoner != 17838 ||
        !(sourcePhase & recipientPhase))
        return false;
    std::uint32_t heroic = 0;
    switch (base)
    {
        case 21104: heroic = 22170; break;
        case 21148: heroic = 22171; break;
        case 17839: heroic = 20744; break;
        case 21140: heroic = 22172; break;
        case 17879: heroic = 20738; break;
        case 17880: heroic = 20745; break;
        case 17881: heroic = 20737; break;
        case 17835: heroic = 20740; break;
        case 21697: if (difficulty != 1) return false; heroic = 21712; break;
        case 21698: if (difficulty != 1) return false; heroic = 22167; break;
        default: return false;
    }
    return active == (difficulty == 0 ? base : heroic);
}
}
