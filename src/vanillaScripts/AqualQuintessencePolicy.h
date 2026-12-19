#pragma once

#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <utility>
#include <vector>

namespace IPAqualQuintessence
{
    // Seven unique runes; this policy contains no game-object or session pointers.
    constexpr unsigned RuneCount = 7;
    constexpr unsigned MaxRaidMembers = 40;
    using CharacterId = std::uint32_t;

    // A managed, immediate Aqual cast preserves the original vial unless
    // this cast successfully spent the player's final logical allowance.
    // Eternal and unmanaged casts retain their normal physical semantics.
    constexpr bool PreservePhysicalCharge(bool managed, std::uint32_t item,
        bool immediate, bool completed, unsigned remaining)
    {
        return managed && item == 17333 && immediate && (!completed || remaining != 0);
    }

    struct Share
    {
        CharacterId character = 0;
        unsigned allowance = 0;
        unsigned used = 0;
    };

    class Allowances
    {
    public:
        // The caller supplies authenticated real-player identities from the
        // persisted raid roster, NOT owners of the item or the current group alone.
        // Once frozen, leaving/rejoining and additional items cannot change shares.
        bool Freeze(std::vector<CharacterId> roster)
        {
            if (_frozen || roster.empty() || roster.size() > MaxRaidMembers ||
                std::find(roster.begin(), roster.end(), 0) != roster.end())
                return false;
            std::sort(roster.begin(), roster.end());
            roster.erase(std::unique(roster.begin(), roster.end()), roster.end());
            for (std::size_t i = 0; i < roster.size(); ++i)
                _shares.push_back({roster[i], static_cast<unsigned>(RuneCount / roster.size() +
                    (i < RuneCount % roster.size())), 0});
            _frozen = true;
            return true;
        }

        bool Frozen() const { return _frozen; }
        unsigned RuneMask() const { return _runes; }
        unsigned EternalUses() const { return _eternalUses; }

        bool CanEternalDouse(unsigned rune, bool ownsItem) const
        {
            return _frozen && ownsItem && rune < RuneCount && !(_runes & (1u << rune));
        }

        bool RecordEternalDouse(unsigned rune, bool ownsItem)
        {
            if (!CanEternalDouse(rune, ownsItem))
                return false;
            ++_eternalUses;
            _runes |= 1u << rune;
            return true;
        }
        std::vector<Share> const& Shares() const { return _shares; }

        unsigned Remaining(CharacterId id) const
        {
            for (Share const& share : _shares)
                if (share.character == id)
                    return share.allowance - share.used;
            return 0;
        }

        bool CanDouse(CharacterId id, unsigned rune, bool ownsItem) const
        {
            return _frozen && ownsItem && rune < RuneCount &&
                !(_runes & (1u << rune)) && Remaining(id) != 0;
        }

        // Call only at the successful, serialized rune transition, never on
        // a cast attempt. Persistence belongs to the instance's existing save.
        bool RecordSuccessfulDouse(CharacterId id, unsigned rune, bool ownsItem)
        {
            if (!CanDouse(id, rune, ownsItem))
                return false;
            for (Share& share : _shares)
                if (share.character == id)
                {
                    ++share.used;
                    _runes |= 1u << rune;
                    return true;
                }
            return false;
        }

        // Restore into a fresh instance only. Validate identity, allocations,
        // use counts and rune completion together; no partial restore.
        bool Restore(std::vector<Share> const& saved, unsigned mask, unsigned eternalUses = 0)
        {
            if (_frozen || saved.empty() || saved.size() > MaxRaidMembers ||
                mask >= (1u << RuneCount))
                return false;
            std::vector<CharacterId> roster;
            for (Share const& share : saved)
                roster.push_back(share.character);
            Allowances candidate;
            if (!candidate.Freeze(roster) || candidate._shares.size() != saved.size())
                return false;
            unsigned used = 0;
            for (std::size_t i = 0; i < saved.size(); ++i)
            {
                Share const& share = saved[i];
                Share& expected = candidate._shares[i];
                if (share.character != expected.character || share.allowance != expected.allowance ||
                    share.used > share.allowance)
                    return false;
                expected.used = share.used;
                used += share.used;
            }
            unsigned doused = 0;
            for (unsigned i = 0; i < RuneCount; ++i)
                doused += (mask >> i) & 1u;
            if (eternalUses > RuneCount || used + eternalUses != doused)
                return false;
            candidate._runes = mask;
            candidate._eternalUses = eternalUses;
            *this = std::move(candidate);
            return true;
        }

    private:
        bool _frozen = false;
        unsigned _runes = 0;
        unsigned _eternalUses = 0;
        std::vector<Share> _shares;
    };
}
