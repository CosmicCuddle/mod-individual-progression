// CosmicCuddle: REP Balance & Gates. Identity only; not an eligibility decision.
#pragma once
#include <array>
#include <cstdint>

namespace IndividualProgressionReputationBadgeIdentity
{
using Id = std::uint32_t;
enum class Family { TournamentCity, WrathFaction };
struct Badge { Id item; Id spell; Id faction; Family family; };
constexpr std::array<Badge, 15> Badges{{
    {43950, 61306, 1090, Family::WrathFaction},
    {44710, 61308, 1091, Family::WrathFaction},
    {44711, 61311, 1106, Family::WrathFaction},
    {44713, 61312, 1098, Family::WrathFaction},
    {45714, 63832, 69, Family::TournamentCity},
    {45715, 63833, 930, Family::TournamentCity},
    {45716, 63834, 54, Family::TournamentCity},
    {45717, 63835, 47, Family::TournamentCity},
    {45718, 63836, 72, Family::TournamentCity},
    {45719, 63837, 76, Family::TournamentCity},
    {45720, 63838, 530, Family::TournamentCity},
    {45721, 63839, 911, Family::TournamentCity},
    {45722, 63840, 81, Family::TournamentCity},
    {45723, 63841, 68, Family::TournamentCity},
    {49702, 69757, 1119, Family::WrathFaction}
}};
constexpr Badge const* FindByItem(Id item)
{
    for (auto const& badge : Badges)
        if (badge.item == item)
            return &badge;
    return nullptr;
}
constexpr Badge const* FindBySpell(Id spell)
{
    for (auto const& badge : Badges)
        if (badge.spell == spell)
            return &badge;
    return nullptr;
}
constexpr bool MatchesDirectReward(Id item, Id spell, Id original, Id primary, Id destination,
    unsigned effectIndex, bool directSelfCast, bool incremental, bool spillover)
{
    auto const* badge = FindByItem(item);
    return badge && badge->spell == spell && badge->faction == original && original == primary &&
        primary == destination && effectIndex == 0 && directSelfCast && incremental && !spillover;
}
}
