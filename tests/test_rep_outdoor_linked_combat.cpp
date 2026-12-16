#include "IndividualProgressionReputationOutdoorPilot.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationOutdoorPilot;
int main()
{
    unsigned checks = 0, reviewed = 0;
    auto check = [&](bool got, bool want) { ++checks; assert(got == want); };
    // Enumerate from the independently reviewed archive intervals, including gaps.
    for (unsigned spawn = 63950; spawn <= 71566; ++spawn) {
        unsigned entry = 0;
        if (spawn >= 63950 && spawn <= 63969) entry = 18086;
        if (spawn >= 63997 && spawn <= 64047) entry = 18089;
        if (spawn >= 64262 && spawn <= 64300) entry = 18122;
        if (spawn >= 64301 && spawn <= 64368) entry = 18123;
        if (spawn >= 71083 && spawn <= 71104) entry = 19946;
        if (spawn >= 71536 && spawn <= 71566) entry = 20088;
        if (entry) ++reviewed;
        for (auto team : {Team::Alliance, Team::Horde, Team::Other})
            for (unsigned candidate : {18086u,18089u,18122u,18123u,19946u,20088u}) {
                bool expected = entry == candidate && team != Team::Other;
                check(Matches(spawn,candidate,3521,942,team),expected);
                if (!entry) continue;
                Facts f{spawn,candidate,3521,3521,942,530,0,0,team,true,true,true,true,true,true};
                check(Eligible(f),expected);
                f.spawn = 0; check(Eligible(f),false);
                f.spawn = spawn; f.faction = 970; check(Eligible(f),false);
                f.faction = 942; f.stage8 = false; check(Eligible(f),false);
                f.stage8 = true; f.nativePositiveSlot = false; check(Eligible(f),false);
                f.nativePositiveSlot = true; f.exactStatic = false; check(Eligible(f),false);
                f.exactStatic = true; f.phaseCompatible = false; check(Eligible(f),false);
                f.phaseCompatible = true; f.spawnZone = 0; check(Eligible(f),false);
                f.spawnZone = 3521; f.zone = 3430; check(Eligible(f),false);
            }
    }
    for (auto team : {Team::Alliance, Team::Horde, Team::Other}) {
        check(Matches(140716,18123,3521,942,team),team != Team::Other);
        check(Matches(140715,18123,3521,942,team),false);
        check(Matches(140717,18123,3521,942,team),false);
    }
    assert(reviewed + 1 == 232);
    std::cout << checks << " linked-combat checks passed\n";
}
