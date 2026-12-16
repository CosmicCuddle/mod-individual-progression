#include "IndividualProgressionReputationOutdoorPilot.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationOutdoorPilot;
int main()
{
    unsigned checks = 0, reviewed = 0;
    auto check = [&](bool got, bool expected) { ++checks; assert(got == expected); };
    for (unsigned spawn = 670400; spawn <= 670500; ++spawn) {
        unsigned expectedEntry = spawn >= 670401 && spawn <= 670418 ? 18202u :
            spawn >= 670481 && spawn <= 670484 ? 18211u :
            spawn >= 670421 && spawn <= 670439 ? 18203u :
            spawn >= 670441 && spawn <= 670478 ? 18207u : 0u;
        if (expectedEntry) ++reviewed;
        for (auto team : {Team::Alliance,Team::Horde,Team::Other})
            for (unsigned entry : {18202u,18203u,18207u,18211u,18209u,18210u})
                for (unsigned faction : {0u,978u,941u,970u,1031u}) {
                    bool expected = expectedEntry && entry == expectedEntry && team != Team::Other &&
                        faction == (team == Team::Alliance ? 978u : 941u);
                    Facts f{spawn,entry,3518,3518,faction,530,0,0,team,true,true,true,true,true,true};
                    check(Eligible(f),expected);
                    f.spawn=0; check(Eligible(f),false);
                    f.spawn=spawn; f.exactStatic=false; check(Eligible(f),false);
                    f.exactStatic=true; f.zone=f.spawnZone=3430; check(Eligible(f),false);
                    f.zone=3518; f.spawnZone=0; check(Eligible(f),false);
                    f.spawnZone=3518; f.stage8=false; check(Eligible(f),false);
                    f.stage8=true; f.nativePositiveSlot=false; check(Eligible(f),false);
                    f.nativePositiveSlot=true; f.phaseCompatible=false; check(Eligible(f),false);
                }
    }
    assert(reviewed == 79);
    std::cout << checks << " Murkblood static evidence checks passed\n";
}
