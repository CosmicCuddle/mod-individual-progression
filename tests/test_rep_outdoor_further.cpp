#include "IndividualProgressionReputationOutdoorPilot.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace IndividualProgressionReputationOutdoorPilot;
int main()
{
    unsigned checks=0;
    std::set<unsigned> seen;
    auto check = [&](bool got, bool want) { ++checks; assert(got == want); };
    for (auto const& row : FurtherOrdinaryRanges)
        for (unsigned spawn=row.first; spawn<=row.last; ++spawn) {
            assert(seen.insert(spawn).second);
            unsigned zone = 3518;
            unsigned alliance = 978, horde = 941;
            switch (row.entry) {
                case 16867: case 16870: case 19411: case 19422: zone=3483; alliance=946; horde=947; break;
                case 18087: zone=3521; alliance=horde=942; break;
                case 18282: case 19734: zone=3521; alliance=horde=970; break;
                case 17135: case 17146: case 18260: case 18413: break;
                default: assert(false);
            }
            for (auto team : {Team::Alliance, Team::Horde, Team::Other})
                for (unsigned faction : {0u,941u,942u,946u,947u,970u,978u,1031u}) {
                    bool const expected=team!=Team::Other && faction==(team==Team::Horde?horde:alliance);
                    Facts f{spawn,row.entry,zone,zone,faction,530,0,0,team,true,true,true,true,true,true};
                    check(Eligible(f),expected);
                    f.spawn=0; check(Eligible(f),false);
                    f.spawn=spawn; f.entry=21651; check(Eligible(f),false);
                    f.entry=row.entry; f.zone=3430; check(Eligible(f),false);
                    f.zone=zone; f.spawnZone=0; check(Eligible(f),false);
                    f.spawnZone=zone; f.stage8=false; check(Eligible(f),false);
                    f.stage8=true; f.nativePositiveSlot=false; check(Eligible(f),false);
                    f.nativePositiveSlot=true; f.phaseCompatible=false; check(Eligible(f),false);
                }
        }
    assert(seen.size()==178);
    std::cout << checks << " further outdoor checks passed\n";
}
