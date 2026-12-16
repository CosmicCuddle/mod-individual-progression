#include "IndividualProgressionReputationOutdoorPilot.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationOutdoorPilot;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool actual, bool expected) { ++checks; assert(actual == expected); };
    // Independent ranges and entry selection from archived spawn records.
    for (unsigned spawn : {25081u,25082u,25083u,25084u,25085u,25086u,
        72752u,72753u,72754u,72755u,72756u,72757u,72758u,72759u,72760u,72761u,72762u,
        72763u,72764u,72765u,72766u,72767u,72768u,72769u,
        106854u,106855u,106856u,106857u,106858u,106859u,106860u,106861u,106862u,
        106863u,106864u,106865u,106866u,106867u,106868u,106869u,106870u,106871u,106872u,0u})
    {
        unsigned expectedEntry = 0, expectedZone = 0;
        if (spawn >= 25082 && spawn <= 25085) {
            expectedEntry = spawn == 25082 ? 18127 : 19402; expectedZone = 3521;
        } else if (spawn >= 72753 && spawn <= 72768) {
            expectedEntry = spawn == 72755 || spawn >= 72763 ? 18065 : 18037; expectedZone = 3518;
        } else if (spawn >= 106855 && spawn <= 106871) {
            expectedEntry = spawn == 106855 || (spawn >= 106863 && spawn <= 106865) ||
                spawn == 106867 || spawn == 106868 ? 17136 : 17137; expectedZone = 3518;
        }
        for (unsigned entry : {17136u,17137u,18037u,18065u,18127u,19402u,0u,16867u})
            for (unsigned zone : {0u,3518u,3521u,3483u,3430u,3524u})
                for (unsigned faction : {0u,970u,978u,941u,946u,947u,1031u})
                    for (auto team : {Team::Alliance,Team::Horde,Team::Other}) {
                        bool expected = expectedEntry && entry == expectedEntry && zone == expectedZone &&
                            team != Team::Other && faction == (expectedZone == 3521 ? 970u :
                                team == Team::Alliance ? 978u : 941u);
                        check(Matches(spawn,entry,zone,faction,team), expected);
                    }
    }
    std::cout << checks << " candidate checks passed\n";
}
