// CosmicCuddle: reviewed normal Skull Pile source, not a new encounter gate.
#pragma once
#include "CreatureSummonReputationOrigin.h"

namespace IndividualProgressionReputationNormalSkyguard
{
struct Facts
{
    std::uint32_t source, victim, map, instance, difficulty, victimZone, primary, destination;
    std::uint64_t spawn;
    bool direct, located, nativeKill, stage8, nativeRow;
};

constexpr bool Matches(Facts const& f, CreatureSummonReputation::Origin const& o)
{
    if (!f.direct || !f.located || !f.nativeKill || !f.stage8 || !f.nativeRow ||
        f.instance || f.difficulty ||
        f.primary != 1031 || f.destination != 1031)
        return false;
    // The actual summon birth zone is verified by ForNativeKill; current
    // victim zone is diagnostic only, as for Terokk and Murkblood.
    auto const captured = CreatureSummonReputation::ForNativeKill(o, f.nativeKill,
        f.source, f.victim, f.map, f.spawn);
    if (!captured.spell)
        return false;
    auto const& altar = captured.skullPile;
    // Native normal cast succeeded. Reagent deltas and quest status at selection
    // are observations, not extra prerequisites for native group recipients.
    return altar.selectedNativeMenu && altar.Matches(captured.spell) &&
        altar.entry == 185913 && altar.map == 530 && altar.zone == 3519 && altar.altarGuid &&
        CreatureSummonReputation::SkullPileSpell(altar.action) == captured.spell;
}
}
