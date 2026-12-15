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
    constexpr Range reviewed[] = {
        {671052,671081,21651,3519}, {671135,671151,21763,3519},
        {671152,671191,21787,3519}, {27475,27475,23066,3519},
        {75590,75590,23067,3519}, {28405,28405,23068,3519}
    };
    for (auto const& row : reviewed)
        for (unsigned spawn = row.first; spawn <= row.last; ++spawn) {
            assert(seen.insert(spawn).second);
            for (auto team : {Team::Alliance,Team::Horde,Team::Other})
                for (unsigned faction : {0u,941u,942u,946u,947u,970u,978u,1031u})
                    for (bool credit : {false,true}) {
                        bool const expected = credit && team != Team::Other && faction == 1031;
                        Facts f{spawn,row.entry,3519,3519,faction,530,0,0,team,true,true,true,true,true,true,credit};
                        check(Matches(spawn,row.entry,3519,faction,team),false);
                        check(Eligible(f),expected);
                        f.spawn=0; check(Eligible(f),false);
                        f.spawn=spawn; f.entry=21644; check(Eligible(f),false);
                        f.entry=row.entry; f.zone=3430; check(Eligible(f),false);
                        f.zone=3519; f.spawnZone=0; check(Eligible(f),false);
                        f.spawnZone=3519; f.stage8=false; check(Eligible(f),false);
                        f.stage8=true; f.nativePositiveSlot=false; check(Eligible(f),false);
                        f.nativePositiveSlot=true; f.phaseCompatible=false; check(Eligible(f),false);
                        f.phaseCompatible=true; f.exactStatic=false; check(Eligible(f),false);
                        f.exactStatic=true; f.direct=false; check(Eligible(f),false);
                        f.direct=true; f.map=571; check(Eligible(f),false);
                        f.map=530; f.instance=1; check(Eligible(f),false);
                        f.instance=0; f.difficulty=1; check(Eligible(f),false);
                    }
        }
    assert(seen.size()==90);
    // Ordinary native eligibility is unchanged regardless of the new marker.
    for (bool credit : {false,true}) {
        Facts f{671001,21644,3519,3519,1031,530,0,0,Team::Alliance,true,true,true,true,true,true,credit};
        check(Eligible(f),true);
    }
    std::cout << checks << " specialised Skyguard checks passed\n";
}
