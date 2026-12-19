#pragma once

#include "AqualQuintessencePolicy.h"

namespace IPAqualQuintessence
{
    // AQ2 payload: four little-endian bytes of usage state, followed by
    // one roster-size byte and sorted 32-bit character IDs. Allowances are derived from the roster.
    // Bits 0..6 = rune mask; bits 7..27 = seven 3-bit usage counts.
    // At most seven participants have nonzero shares. AQ2 bits 28..31 are zero.
    // AQ3 uses bits 28..30 for uncharged Eternal douses; bit 31 stays zero.
    // Base64 of 165 bytes is 220 bytes; the MC boss prefix (20 bytes) and
    // AQ2 mode/token framing (7 bytes) fit the existing 255-byte TINYTEXT.
    using SaveBytes = std::vector<std::uint8_t>;
    constexpr std::size_t MaxSavePayload = 5 + 4 * MaxRaidMembers;
    constexpr std::size_t MaxEncodedSave = 20 + 7 + 4 * ((MaxSavePayload + 2) / 3);
    static_assert(MaxEncodedSave <= 255, "Molten Core instance save exceeds TINYTEXT");

    inline void AppendWord(SaveBytes& bytes, std::uint32_t word)
    {
        for (unsigned shift = 0; shift < 32; shift += 8)
            bytes.push_back(static_cast<std::uint8_t>(word >> shift));
    }

    inline std::uint32_t ReadWord(SaveBytes const& bytes, std::size_t offset)
    {
        std::uint32_t word = 0;
        for (unsigned i = 0; i < 4; ++i)
            word |= std::uint32_t(bytes[offset + i]) << (8 * i);
        return word;
    }

    inline SaveBytes EncodeObserved(std::vector<CharacterId> roster)
    {
        if (roster.size() > MaxRaidMembers)
            return {};
        std::sort(roster.begin(), roster.end());
        if (std::find(roster.begin(), roster.end(), 0) != roster.end() ||
            std::adjacent_find(roster.begin(), roster.end()) != roster.end())
            return {};
        SaveBytes bytes;
        AppendWord(bytes, 0);
        bytes.push_back(static_cast<std::uint8_t>(roster.size()));
        for (auto id : roster)
            AppendWord(bytes, id);
        return bytes;
    }

    inline SaveBytes EncodeFrozen(Allowances const& state)
    {
        if (!state.Frozen())
            return {};
        std::uint32_t packed = state.RuneMask() | (std::uint32_t(state.EternalUses()) << 28);
        auto const& shares = state.Shares();
        for (std::size_t i = 0; i < shares.size() && i < RuneCount; ++i)
            packed |= std::uint32_t(shares[i].used) << (RuneCount + 3 * i);
        SaveBytes bytes;
        AppendWord(bytes, packed);
        bytes.push_back(static_cast<std::uint8_t>(shares.size()));
        for (auto const& share : shares)
            AppendWord(bytes, share.character);
        return bytes;
    }

    inline bool DecodeSave(SaveBytes const& bytes, bool frozen,
        std::vector<CharacterId>& roster, Allowances& state, bool aq3 = false)
    {
        if (state.Frozen() || bytes.size() < 5 || bytes.size() > MaxSavePayload ||
            bytes[4] > MaxRaidMembers || bytes.size() != 5 + 4 * std::size_t(bytes[4]))
            return false;
        std::uint32_t packed = ReadWord(bytes, 0);
        std::vector<CharacterId> decoded;
        for (std::size_t offset = 5; offset < bytes.size(); offset += 4)
        {
            auto id = ReadWord(bytes, offset);
            if (!id || (!decoded.empty() && id <= decoded.back()))
                return false;
            decoded.push_back(id);
        }
        if (!frozen)
        {
            if (packed || aq3)
                return false;
            roster = std::move(decoded);
            return true;
        }
        unsigned eternalUses = 0;
        if (aq3)
        {
            if (packed & 0x80000000u)
                return false;
            eternalUses = (packed >> 28) & 7u;
            if (!eternalUses)
                return false;
            packed &= 0x0fffffffu;
        }
        Allowances expected;
        if (!expected.Freeze(decoded))
            return false;
        auto shares = expected.Shares();
        unsigned const count = static_cast<unsigned>(std::min<std::size_t>(shares.size(), RuneCount));
        if (packed >> (RuneCount + 3 * count))
            return false;
        for (unsigned i = 0; i < count; ++i)
            shares[i].used = (packed >> (RuneCount + 3 * i)) & 7u;
        if (!state.Restore(shares, packed & 127u, eternalUses))
            return false;
        roster = std::move(decoded);
        return true;
    }
}
