#include "../../src/vanillaScripts/AqualQuintessencePolicy.h"
#include <cstdlib>
#include <iostream>
#include <numeric>
using namespace IPAqualQuintessence;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool v) { if (!v) std::abort(); ++checks; };
    for (unsigned n = 1; n <= MaxRaidMembers; ++n)
    {
        std::vector<CharacterId> roster(n);
        std::iota(roster.begin(), roster.end(), 1u);
        std::reverse(roster.begin(), roster.end());
        Allowances state;
        check(state.Freeze(roster));
        check(!state.Freeze({1}));
        check(state.Remaining(n + 1) == 0);
        unsigned rune = 0;
        for (unsigned id = 1; id <= n; ++id)
        {
            unsigned expected = 7 / n + (id <= 7 % n);
            check(state.Remaining(id) == expected);
            check(!state.RecordSuccessfulDouse(id, rune, false));
            for (unsigned j = 0; j < expected; ++j)
            {
                check(state.CanDouse(id, rune, true));
                check(state.RecordSuccessfulDouse(id, rune, true));
                check(!state.RecordSuccessfulDouse(id, rune, true));
                ++rune;
                Allowances restarted;
                check(restarted.Restore(state.Shares(), state.RuneMask()));
                check(restarted.Remaining(id) == state.Remaining(id));
                check(!restarted.Freeze({id}));
                check(!restarted.RecordSuccessfulDouse(id, rune - 1, true));
            }
            check(state.Remaining(id) == 0);
            check(!state.RecordSuccessfulDouse(id, rune, true));
        }
        check(rune == 7);
        check(state.RuneMask() == 127);
        check(!state.RecordSuccessfulDouse(1, 7, true));
        Allowances bad;
        check(!bad.Restore(state.Shares(), 0));
        auto corrupt = state.Shares();
        ++corrupt[0].allowance;
        check(!bad.Restore(corrupt, 127));
        corrupt = state.Shares();
        ++corrupt[0].used;
        check(!bad.Restore(corrupt, 127));
        check(!bad.Frozen());
    }
    Allowances a;
    check(!a.Freeze({}));
    check(!a.Freeze({0,1}));
    check(!a.Freeze(std::vector<CharacterId>(41,1)));
    check(a.Freeze({2,1,2}));
    check(a.Remaining(1) == 4 && a.Remaining(2) == 3);
    std::cout << checks << " checks passed\n";
}
