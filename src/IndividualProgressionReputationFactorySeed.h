// CosmicCuddle: narrow factory reputation identity and access predicate.
#pragma once
#include <cstdint>

namespace IndividualProgressionReputationFactorySeed
{
using Id = std::uint32_t;
enum class Team { Other, Alliance, Horde };
constexpr bool Matches(Team team, Id faction, unsigned level, bool stage8Access,
    bool exactContext, bool incremental, bool spillover, double current, double target,
    double honored)
{
    if (!stage8Access || !exactContext || level < 70 || incremental || spillover ||
        !(current < honored) || target != honored)
        return false;
    switch (faction)
    {
        case 1011: case 942: case 989: case 935: return true;
        case 946: return team == Team::Alliance;
        case 947: return team == Team::Horde;
        default: return false;
    }
}
}
