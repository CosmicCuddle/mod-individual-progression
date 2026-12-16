#include "IndividualProgressionReputationSummonPilot.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationSummonPilot;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool actual, bool expected) { ++checks; assert(actual == expected); };
    constexpr std::uint32_t entries[] = {23163,23165,23161,23162,21838,23205,0};
    constexpr std::uint32_t spells[] = {40632,40640,40642,40644,41004,40635,0};
    for (unsigned i=0; i<7; ++i)
        for (unsigned j=0; j<7; ++j)
            for (unsigned mask=0; mask<2048; ++mask) {
                Facts f{entries[i],entries[i],spells[j],0,28,64,185913,32620,10,
                    530,0,0,3519,3519,1031,1031,0,
                    bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8),bool(mask&16),
                    bool(mask&32),bool(mask&64),bool(mask&128),bool(mask&256),bool(mask&512),bool(mask&1024)};
                check(Eligible(f),i<4 && i==j && mask==2047);
            }
    for (unsigned i=0; i<4; ++i) {
        Facts f{entries[i],entries[i],spells[i],0,28,64,185913,32620,10,
            530,0,0,3519,3519,1031,1031,0,
            true,true,true,true,true,true,true,true,true,true,true};
        check(Eligible(f),true);
        auto reject = [&](auto member, auto wrong) { auto copy=f; copy.*member=wrong; check(Eligible(copy),false); };
        reject(&Facts::baseEntry,21838u); reject(&Facts::effectIndex,1u);
        reject(&Facts::effectOpcode,61u); reject(&Facts::properties,0u);
        reject(&Facts::gameobject,185928u); reject(&Facts::reagent,32720u);
        reject(&Facts::reagentCount,9u); reject(&Facts::reagentCount,11u);
        reject(&Facts::map,571u); reject(&Facts::instance,1u); reject(&Facts::difficulty,1u);
        reject(&Facts::birthZone,0u); reject(&Facts::victimZone,0u);
        reject(&Facts::birthZone,3518u); reject(&Facts::victimZone,3518u);
        reject(&Facts::primary,942u); reject(&Facts::destination,942u);
        reject(&Facts::spawn,std::uint64_t{1});
        // A known trigger is not itself a successful native summon effect.
        reject(&Facts::spell,DirectSkyguard[i].trigger);
    }
    Facts event{21838,21838,41004,0,61,0,185928,32720,1,
        530,0,0,3519,3519,1031,1031,0,
        true,true,true,true,true,true,true,true,true,true,true};
    check(Eligible(event),false);
    std::cout << checks << " direct summon evidence checks passed\n";
}
