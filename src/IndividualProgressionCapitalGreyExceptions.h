// CosmicCuddle: approved 13 live-verified quest exceptions; capital-only trial.
#pragma once
#include <array>
#include <cstdint>
#include <string_view>
namespace IndividualProgressionCapitalGreyExceptions
{
struct Reward { std::uint32_t faction; std::int32_t index, overrideValue; };
struct Row { std::uint32_t id; std::string_view title; std::int32_t level, sort; Reward reward; };
inline constexpr Row Rows[] = {
    {512, "Noble Deaths", 36, 36, {72, 5, 0}},
    {708, "The Black Box", 40, 3, {47, 4, 0}},
    {3790, "Assisting Arch Druid Staghelm", 50, 1537, {69, 1, 0}},
    {5066, "A Call to Arms: The Plaguelands!", 50, 1519, {72, 1, 0}},
    {91000, "A Rite of Passage", 39, -1011, {81, 0, 1000}},
    {91001, "Preparations for the Rite", 41, -1011, {81, 0, 2500}},
    {91002, "Shu'halo of Old", 41, -1011, {81, 0, 1000}},
    {91003, "Beyond the Plains", 41, -1011, {81, 0, 2500}},
    {91004, "A Necessary Cull", 42, -1011, {81, 0, 2500}},
    {91005, "The Burden of Our Ancestors", 41, -1011, {81, 0, 2500}},
    {91006, "Blessings of Tradition", 43, -1011, {81, 0, 2500}},
    {91007, "The Path of the Earth Mother", 43, -1011, {81, 0, 2500}},
    {91008, "A Rite Fulfilled", 43, -1011, {81, 0, 2500}},
};
constexpr bool Matches(std::uint32_t id, std::string_view title, std::int32_t level,
    std::int32_t sort, std::uint32_t destination, std::array<Reward, 5> const& rewards)
{
    for (auto const& row : Rows)
    {
        if (row.id != id || row.title != title || row.level != level || row.sort != sort || row.reward.faction != destination)
            continue;
        if (rewards[0].faction != row.reward.faction || rewards[0].index != row.reward.index || rewards[0].overrideValue != row.reward.overrideValue)
            return false;
        for (std::size_t i = 1; i < rewards.size(); ++i)
            if (rewards[i].faction || rewards[i].index || rewards[i].overrideValue) return false;
        return true;
    }
    return false;
}
}
