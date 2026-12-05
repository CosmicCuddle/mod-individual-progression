#include "../../src/vanillaScripts/AqualQuintessencePolicy.h"
#include <cstdlib>
#include <iostream>
#include <numeric>
using namespace IPAqualQuintessence;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool yes) { if (!yes) std::abort(); ++checks; };
    for (bool managed : {false,true})
    for (unsigned item : {0u,17333u,22754u,99999u})
    for (bool immediate : {false,true})
    for (bool completed : {false,true})
    for (unsigned remaining = 0; remaining <= 7; ++remaining)
        check(PreservePhysicalCharge(managed,item,immediate,completed,remaining) ==
            (managed && item == 17333 && immediate && !(completed && remaining == 0)));
    // Simulated native consumption of a baseline single-use vial. The real
    // allowance policy is exercised; the inventory and cast are fixtures.
    for (unsigned n = 1; n <= MaxRaidMembers; ++n)
    {
        std::vector<CharacterId> roster(n);
        std::iota(roster.begin(), roster.end(), 1u);
        Allowances state;
        check(state.Freeze(roster));
        unsigned rune = 0;
        for (unsigned id = 1; id <= n; ++id)
        {
            unsigned vial = 1;
            unsigned initial = state.Remaining(id);
            for (unsigned j = 0; j < initial; ++j)
            {
                check(vial == 1);
                check(PreservePhysicalCharge(true,17333,true,false,state.Remaining(id)));
                check(!state.RecordSuccessfulDouse(id,rune,false));
                check(state.Remaining(id) == initial-j);
                check(state.RecordSuccessfulDouse(id,rune,true));
                if (!PreservePhysicalCharge(true,17333,true,true,state.Remaining(id)))
                    --vial;
                check(vial == (j+1 < initial ? 1u : 0u));
                check(!state.RecordSuccessfulDouse(id,rune,true));
                ++rune;
                Allowances restarted;
                check(restarted.Restore(state.Shares(),state.RuneMask()));
                check(restarted.Remaining(id)==state.Remaining(id));
            }
            check(vial == (initial ? 0u : 1u));
        }
        check(rune == 7);
        check(state.RuneMask() == 127);
    }
    std::cout << checks << " physical-charge decision and simulated vial checks passed\n";
}
