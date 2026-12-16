// REP: reviewed custom escort ambush kill path, not a new escort gate.
#pragma once
#include "MurkbloodReputationOrigin.h"

namespace IndividualProgressionReputationNormalMurkblood
{
enum class Team { Alliance, Horde, Other };
struct NativeRow
{
    std::uint32_t faction1, faction2, cap1, cap2;
    float value1, value2;
    bool award1, award2, teamDependent;
};
constexpr unsigned Base(std::uint32_t entry)
{
    return entry == 18207 ? 2 : (entry == 18202 || entry == 18203 || entry == 18211 ? 10 : 0);
}
constexpr bool MatchesRow(std::uint32_t entry, NativeRow const& r)
{
    auto const base = Base(entry);
    return base && r.faction1 == 978 && r.faction2 == 941 && r.cap1 == 7 && r.cap2 == 7 &&
        r.value1 == base && r.value2 == base && !r.award1 && !r.award2 && r.teamDependent;
}
struct Facts
{
    std::uint32_t source, victim, map, instance, difficulty, summonerEntry, primary, destination;
    std::uint64_t spawn;
    Team team;
    bool direct, located, nativeKill, stage8;
};
constexpr bool Matches(Facts const& f, MurkbloodReputation::Origin const& o, NativeRow const& r)
{
    if (!f.direct || !f.located || !f.nativeKill || !f.stage8 || f.instance || f.difficulty ||
        f.primary != f.destination ||
        !((f.team == Team::Alliance && f.destination == 978) || (f.team == Team::Horde && f.destination == 941)) ||
        !MatchesRow(f.source, r))
        return false;
    // Native transport bound the actual summoner GUID. No live captive or
    // quest-starter lookup, recipient quest/phase, or current victim zone gate.
    return MurkbloodReputation::ForNativeKill(o, f.nativeKill, f.source, f.victim,
        f.map, f.spawn, f.summonerEntry, o.encounter.captiveGuid).entry != 0;
}
}
