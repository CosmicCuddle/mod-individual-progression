// CosmicCuddle: REP Balance & Gates. Standalone source-evidence model.
// Not connected to the native resolver. All facts must be captured at the
// original successful summon and native kill dispatch before registration.
#pragma once
#include <cstdint>

namespace IndividualProgressionReputationSummonPilot
{
struct Route
{
    std::uint32_t entry, spell, trigger, gameobject, reagent, reagentCount;
};
inline constexpr Route DirectSkyguard[] = {
    {23163, 40632, 40635, 185913, 32620, 10},
    {23165, 40640, 40641, 185913, 32620, 10},
    {23161, 40642, 40643, 185913, 32620, 10},
    {23162, 40644, 40645, 185913, 32620, 10},
};
// Terokk is an event-script summon, not a direct spell-effect summon.
// Record its reviewed identity separately; do not admit it through this model.
inline constexpr Route Terokk{21838, 41004, 41003, 185928, 32720, 1};
inline constexpr std::uint32_t TerokkEvent = 15014;

struct Facts
{
    std::uint32_t entry, baseEntry, spell, effectIndex, effectOpcode, properties;
    std::uint32_t gameobject, reagent, reagentCount;
    std::uint32_t map, instance, difficulty, birthZone, victimZone, primary, destination;
    std::uint64_t spawn;
    bool direct, worldMap, phaseCompatible, stage8, recipientEligible;
    bool nativeKillCredit, temporarySummon, sameSummonLifetime;
    // These are independently established facts, NOT inferred from the IDs.
    bool successfulNativeSummonEffect, verifiedNativeEncounterAccess;
    bool nativeReputationRowMatches;
};
constexpr bool Eligible(Facts const& f)
{
    if (!f.direct || !f.worldMap || !f.phaseCompatible || !f.stage8 ||
        !f.recipientEligible || !f.nativeKillCredit || !f.temporarySummon ||
        !f.sameSummonLifetime || !f.successfulNativeSummonEffect ||
        !f.verifiedNativeEncounterAccess || !f.nativeReputationRowMatches ||
        f.map != 530 || f.instance || f.difficulty || f.birthZone != 3519 ||
        f.victimZone != 3519 || f.spawn || f.baseEntry != f.entry ||
        f.primary != 1031 || f.destination != 1031 || f.effectIndex != 0 ||
        f.effectOpcode != 28 || f.properties != 64)
        return false;
    for (auto const& route : DirectSkyguard)
        if (f.entry == route.entry && f.spell == route.spell &&
            f.gameobject == route.gameobject && f.reagent == route.reagent &&
            f.reagentCount == route.reagentCount)
            return true;
    return false;
}
}
