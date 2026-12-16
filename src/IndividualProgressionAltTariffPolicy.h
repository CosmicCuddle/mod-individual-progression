#ifndef COSMIC_IP_ALT_TARIFF_POLICY_H
#define COSMIC_IP_ALT_TARIFF_POLICY_H

#include <array>
#include <cstdint>
#include <optional>

namespace IndividualProgressionAltTariff
{
    inline constexpr std::array<std::uint32_t, 7> StepCopper{{
        1500000, 2000000, 2500000, 3000000, 5000000, 7500000, 10000000
    }};
    constexpr std::uint32_t TbcCopper = 25000000;
    constexpr std::uint32_t WrathCopper = 75000000;
    enum class Kind : std::uint8_t { Next, Complete };
    struct Quote
    {
        std::uint8_t start;
        std::uint8_t target;
        std::uint32_t subtotal;
        std::uint32_t surcharge;
        std::uint32_t total;
    };

    // Pure tariff only. ceiling must be validated by the authoritative IP
    // reference, provenance, realm/service cap and transition policy.
    constexpr std::optional<Quote> MakeQuote(std::uint8_t start,
        std::uint8_t ceiling, Kind kind)
    {
        if (start >= 7 || ceiling > 7 || ceiling <= start)
            return std::nullopt;
        if (kind != Kind::Next && kind != Kind::Complete)
            return std::nullopt;
        auto const target = kind == Kind::Next ?
            static_cast<std::uint8_t>(start + 1) : ceiling;
        if (kind == Kind::Complete && target - start < 2)
            return std::nullopt;
        std::uint64_t subtotal = 0;
        for (auto stage = start; stage < target; ++stage)
            subtotal += StepCopper[stage];
        auto const surcharge = kind == Kind::Complete ? (subtotal * 15 + 99) / 100 : 0;
        // Fixed approved tariff; maximum 36,225,000 copper fits signed 32-bit.
        return Quote{start, target, static_cast<std::uint32_t>(subtotal),
            static_cast<std::uint32_t>(surcharge), static_cast<std::uint32_t>(subtotal + surcharge)};
    }
}

#endif
