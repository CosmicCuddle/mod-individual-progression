#include "IndividualProgressionReputationOutdoorPilot.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationOutdoorPilot;
int main()
{
    unsigned checks = 0, identified = 0;
    for (unsigned spawn = 60089; spawn <= 69294; ++spawn) {
        unsigned entry = 0;
        if (spawn >= 60090 && spawn <= 60109) entry = 17136;
        if (spawn >= 60110 && spawn <= 60128) entry = 17137;
        if (spawn >= 63744 && spawn <= 63768) entry = 18037;
        if (spawn >= 63885 && spawn <= 63909) entry = 18065;
        if (spawn >= 64432 && spawn <= 64440) entry = 18127;
        if (spawn >= 69272 && spawn <= 69293) entry = 19402;
        unsigned zone = entry == 18127 || entry == 19402 ? 3521u : 3518u;
        if (entry) ++identified;
        for (auto team : {Team::Alliance,Team::Horde,Team::Other})
            for (unsigned candidate : {17136u,17137u,18037u,18065u,18127u,19402u,21651u}) {
                unsigned faction = zone == 3521 ? 970u : team == Team::Alliance ? 978u : 941u;
                bool const expected = entry != 0 && candidate == entry && team != Team::Other;
                assert(Matches(spawn,candidate,zone,faction,team) == expected);
                ++checks;
                if (!entry) continue;
                for (unsigned mode = 0; mode < 9; ++mode) {
                    Facts f{spawn,candidate,zone,zone,faction,530,0,0,team,true,true,true,true,true,true};
                    switch (mode) {
                        case 1: f.zone = 0; break;
                        case 2: f.spawnZone = 0; break;
                        case 3: f.zone = f.spawnZone = 3430; break;
                        case 4: f.stage8 = false; break;
                        case 5: f.nativePositiveSlot = false; break;
                        case 6: f.phaseCompatible = false; break;
                        case 7: f.exactStatic = false; break;
                        case 8: f.faction = 1031; break;
                    }
                    assert(Eligible(f) == (expected && mode == 0));
                    ++checks;
                }
            }
    }
    assert(identified == 120);
    std::cout << checks << " expansion checks passed\n";
}
