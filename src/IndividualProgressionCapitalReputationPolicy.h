// CosmicCuddle: isolated capital-city trial; no expansion access policy.
#pragma once
#include <array>
#include <cstdint>
namespace IndividualProgressionCapitalReputationPolicy
{
using Id = std::uint32_t;
constexpr std::array<Id, 8> OriginalCities{47,54,68,69,72,76,81,530};
constexpr bool OriginalCity(Id f)
{
    for (auto id : OriginalCities)
        if (id == f) return true;
    return false;
}
constexpr bool City(Id f) { return OriginalCity(f) || f == 911 || f == 930; }
enum class Kind { Unknown, Quest, Creature, Spell };
struct Trial { bool balance = true; float questRate = 0.75f; };
struct Reward
{
    Id primary, destination;
    Kind kind;
    bool enabled, incremental, spillover, grey, reviewedVanilla;
    float amount, current;
};
struct Decision { bool allow; float amount; };
constexpr Decision Evaluate(Reward const& r, Trial t)
{
    if (!r.enabled || !City(r.destination)) return {true, r.amount};
    // Absolute derived targets are gains only if they exceed current standing.
    bool const positive = r.incremental ? r.amount > 0 : r.amount > r.current;
    if (!positive) return {true, r.amount};
    if (r.spillover) return {false, r.amount};
    if (!t.balance || !r.incremental || r.primary != r.destination) return {true, r.amount};
    if (r.kind == Kind::Creature) return {true, r.amount * 0.75f};
    if (r.kind == Kind::Quest)
    {
        // Unknown grey origins remain ordinary for this draft, pending review.
        float const rate = r.grey && r.reviewedVanilla && OriginalCity(r.destination) ? 0.50f : t.questRate;
        return {true, r.amount * rate};
    }
    return {true, r.amount};
}
}
