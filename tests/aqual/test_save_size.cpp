#include "../../src/vanillaScripts/AqualQuintessenceSave.h"
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace IPAqualQuintessence;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool yes) { if (!yes) std::abort(); ++checks; };
    std::size_t maximum = 0;
    auto sizeCheck = [&](SaveBytes const& bytes) {
        auto size = 20 + 7 + 4 * ((bytes.size() + 2) / 3);
        maximum = std::max(maximum, size);
        check(size <= 255);
    };
    for (unsigned n = 0; n <= MaxRaidMembers; ++n)
    {
        std::vector<CharacterId> roster;
        for (unsigned i = 0; i < n; ++i)
            roster.push_back(std::numeric_limits<CharacterId>::max() - i);
        auto observed = EncodeObserved(roster);
        sizeCheck(observed);
        Allowances fresh;
        std::vector<CharacterId> read;
        check(DecodeSave(observed, false, read, fresh));
        std::sort(roster.begin(), roster.end());
        check(read == roster && !fresh.Frozen());
        for (std::size_t i = 0; i < observed.size(); ++i)
        {
            SaveBytes truncated(observed.begin(), observed.begin() + i);
            Allowances empty;
            std::vector<CharacterId> untouched{123};
            check(!DecodeSave(truncated,false,untouched,empty));
            check(untouched == std::vector<CharacterId>{123} && !empty.Frozen());
        }
        if (!n)
            continue;
        Allowances state;
        check(state.Freeze(roster));
        unsigned rune = 0;
        for (auto id : roster)
        {
            auto remaining = state.Remaining(id);
            for (unsigned j = 0; j < remaining; ++j)
            {
                check(state.RecordSuccessfulDouse(id,rune++,true));
                auto bytes = EncodeFrozen(state);
                sizeCheck(bytes);
                Allowances restored;
                std::vector<CharacterId> decoded;
                check(DecodeSave(bytes,true,decoded,restored));
                check(decoded == roster && restored.RuneMask() == state.RuneMask());
                for (auto who : roster)
                    check(restored.Remaining(who) == state.Remaining(who));
                check(!DecodeSave(bytes,true,decoded,restored));
                auto corrupt = bytes;
                corrupt[3] |= 0x80;
                Allowances invalid;
                check(!DecodeSave(corrupt,true,decoded,invalid));
                corrupt = bytes;
                corrupt[0] ^= 1;
                check(!DecodeSave(corrupt,true,decoded,invalid));
                corrupt = bytes;
                std::fill(corrupt.begin()+5,corrupt.begin()+9,0);
                check(!DecodeSave(corrupt,true,decoded,invalid));
                check(!invalid.Frozen());
                corrupt = bytes;
                --corrupt[4];
                check(!DecodeSave(corrupt,true,decoded,invalid));
            }
        }
        check(rune == 7 && state.RuneMask() == 127);
    }
    check(EncodeObserved({1,1}).empty());
    check(EncodeObserved({0}).empty());
    check(EncodeObserved(std::vector<CharacterId>(41,1)).empty());
    check(EncodeFrozen(Allowances{}).empty());
    check(maximum == 247);
    std::cout << checks << " checks passed; max encoded instance length " << maximum << " bytes\n";
}
