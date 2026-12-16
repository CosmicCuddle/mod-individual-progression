#include "IndividualProgressionReputationOutdoorPilot.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace IndividualProgressionReputationOutdoorPilot;
int main()
{
    unsigned checks = 0;
    std::set<unsigned> seen;
    auto check = [&](bool got, bool want) { ++checks; assert(got == want); };
    // Archive-derived identities, not the production catalogue itself.
    constexpr Range reviewed[] = {
        {671001,671012,21644,3519}, {671013,671032,21649,3519},
        {671033,671051,21650,3519}, {75613,75639,21652,3519},
        {671082,671129,21728,3519}, {671192,671221,21804,3519},
        {671222,671260,21911,3519}, {76677,76697,21912,3519},
        {76774,76794,21985,3519}, {671261,671264,23029,3519},
        {671265,671282,23051,3519}
    };
    for (auto const& row : reviewed)
        for (unsigned spawn = row.first; spawn <= row.last; ++spawn) {
            assert(seen.insert(spawn).second);
            for (auto team : {Team::Alliance,Team::Horde,Team::Other})
                for (unsigned faction : {0u,941u,942u,946u,947u,970u,978u,1031u}) {
                    bool const expected = team != Team::Other && faction == 1031;
                    Facts f{spawn,row.entry,3519,3519,faction,530,0,0,team,true,true,true,true,true,true};
                    check(Eligible(f),expected);
                    f.spawn=0; check(Eligible(f),false);
                    f.spawn=spawn; f.entry=21651; check(Eligible(f),false);
                    f.entry=row.entry; f.zone=3430; check(Eligible(f),false);
                    f.zone=3519; f.spawnZone=0; check(Eligible(f),false);
                    f.spawnZone=3519; f.stage8=false; check(Eligible(f),false);
                    f.stage8=true; f.nativePositiveSlot=false; check(Eligible(f),false);
                    f.nativePositiveSlot=true; f.phaseCompatible=false; check(Eligible(f),false);
                    f.phaseCompatible=true; f.exactStatic=false; check(Eligible(f),false);
                }
        }
    assert(seen.size()==259);
    for (unsigned spawn=671001; spawn<=671282; ++spawn)
        for (unsigned entry : {21651u,21763u,21787u,23066u,23067u,23068u})
            check(Matches(spawn,entry,3519,1031,Team::Alliance),false);
    std::cout << checks << " ordinary Skyguard checks passed\n";
}
