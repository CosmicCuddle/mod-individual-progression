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
    for (auto const& row : AdditionalStaticRanges)
        for (unsigned spawn = row.first; spawn <= row.last; ++spawn) {
            assert(seen.insert(spawn).second);
            unsigned zone = 3518, alliance = 978, horde = 941;
            switch (row.entry) {
                case 16878: case 19413: zone = 3483; alliance = 946; horde = 947; break;
                case 19519: zone = 3521; alliance = horde = 970; break;
                case 18204: alliance = 0; break;
                case 18202: case 18211: case 18238: case 18658: break;
                default: assert(false);
            }
            for (auto team : {Team::Alliance, Team::Horde, Team::Other})
                for (unsigned faction : {0u,941u,942u,946u,947u,970u,978u,1031u}) {
                    bool const expected = team != Team::Other && faction != 0 && faction == (team == Team::Horde ? horde : alliance);
                    Facts f{spawn,row.entry,zone,zone,faction,530,0,0,team,true,true,true,true,true,true};
                    check(Eligible(f),expected);
                    f.spawn = 0; check(Eligible(f),false);
                    f.spawn = spawn; f.entry = 21651; check(Eligible(f),false);
                    f.entry = row.entry; f.zone = 3430; check(Eligible(f),false);
                    f.zone = zone; f.spawnZone = 0; check(Eligible(f),false);
                    f.spawnZone = zone; f.stage8 = false; check(Eligible(f),false);
                    f.stage8 = true; f.nativePositiveSlot = false; check(Eligible(f),false);
                    f.nativePositiveSlot = true; f.phaseCompatible = false; check(Eligible(f),false);
                }
        }
    assert(seen.size() == 80);
    check(Matches(84445,18204,3518,978,Team::Alliance),false);
    check(Matches(84445,18204,3518,941,Team::Alliance),false);
    check(Matches(84445,18204,3518,941,Team::Horde),true);
    for (unsigned spawn : {58277u,58278u,670419u,670420u,670480u,670485u})
        for (unsigned entry : {16878u,18202u,18211u})
            check(Matches(spawn,entry,entry == 16878 ? 3483u : 3518u,entry == 16878 ? 946u : 978u,Team::Alliance),false);
    std::cout << checks << " additional static checks passed\n";
}
