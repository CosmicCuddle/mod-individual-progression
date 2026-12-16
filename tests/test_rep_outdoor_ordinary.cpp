#include "IndividualProgressionReputationOutdoorPilot.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace IndividualProgressionReputationOutdoorPilot;
int main()
{
    unsigned checks = 0;
    std::set<unsigned> seen;
    auto check = [&](bool actual, bool expected) { ++checks; assert(actual == expected); };
    for (auto const& row : OrdinaryRanges)
        for (unsigned spawn = row.first; spawn <= row.last; ++spawn) {
            assert(seen.insert(spawn).second);
            for (auto team : {Team::Alliance, Team::Horde, Team::Other})
                for (unsigned faction : {0u, 941u, 942u, 946u, 947u, 970u, 978u, 1031u}) {
                    unsigned expected = row.entry == 19414 ? (team == Team::Alliance ? 946u : 947u) :
                        row.entry == 18088 ? 942u : row.zone == 3521 ? 970u :
                        (team == Team::Alliance ? 978u : 941u);
                    bool allow = team != Team::Other && faction == expected;
                    Facts f{spawn,row.entry,row.zone,row.zone,faction,530,0,0,team,true,true,true,true,true,true};
                    check(Eligible(f),allow);
                    f.zone = f.spawnZone = 3430; check(Eligible(f),false);
                    f.zone = row.zone; f.spawnZone = 0; check(Eligible(f),false);
                    f.spawnZone = row.zone; f.entry = 18203; check(Eligible(f),false);
                    f.entry = row.entry; f.stage8 = false; check(Eligible(f),false);
                }
        }
    assert(seen.size() == 281);
    // Static village identities are now reviewed separately. Summoned attackers remain excluded.
    for (unsigned entry : {18203u,18207u})
        check(Matches(0,entry,3518,978,Team::Alliance),false);
    std::cout << checks << " ordinary outdoor checks passed\n";
}
