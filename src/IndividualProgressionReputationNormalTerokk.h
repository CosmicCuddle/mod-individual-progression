// REP: reviewed normal Ancient Skull Pile path, not a new encounter gate.
#pragma once
#include "TerokkReputationEvent.h"

namespace IndividualProgressionReputationNormalTerokk
{
struct Facts
{
    std::uint32_t source, victim, map, instance, difficulty, primary, destination;
    std::uint64_t spawn;
    bool direct, located, nativeKill, stage8, nativeRow;
};

constexpr bool Matches(Facts const& f, TerokkReputation::SpawnEvent const& o)
{
    if (!f.direct || !f.located || !f.nativeKill || !f.stage8 || !f.nativeRow ||
        f.instance || f.difficulty || f.primary != 1031 || f.destination != 1031 ||
        o.birthZone != 3519)
        return false;
    // The native transport checked the actual victim's summoner GUID. This
    // second check verifies the copied structure, not a new player lookup.
    auto const& cast = o.scheduled.cast;
    auto const captured = TerokkReputation::ForNativeKill(o, f.nativeKill,
        f.source, f.victim, f.map, f.spawn, cast.caster);
    if (!captured.scheduled.cast.caster)
        return false;
    // Native normal cast/cost handling and native group credit remain authoritative.
    // Offering possession is observational, not an additional eligibility condition.
    return cast.altar.selectedNativeMenu && TerokkReputation::MatchesAltar(cast.altar, cast.caster, cast.map);
}
}
