#include "IndividualProgressionReputationOutdoorPilot.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationOutdoorPilot;
int main()
{
    unsigned checks=0;
    for (auto const& row : Rows)
        for (auto team : {Team::Alliance, Team::Horde, Team::Other})
            for (unsigned mask=0; mask<64; ++mask)
                for (unsigned mode=0; mode<7; ++mode) {
                    Facts f{row.spawn,row.entry,row.zone,row.zone,
                        row.zone == 3521 ? 970u : team == Team::Alliance ? 978u : 941u,
                        530,0,0,team,bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8),bool(mask&16),bool(mask&32)};
                    switch(mode) {
                        case 1: f.zone=0; break;
                        case 2: f.spawnZone=3430; break;
                        case 3: f.map=571; break;
                        case 4: f.instance=1; break;
                        case 5: f.difficulty=1; break;
                        case 6: f.faction=1031; break;
                    }
                    assert(Eligible(f)==(mask==63 && mode==0 && team!=Team::Other));
                    ++checks;
                }
    std::cout << checks << " outdoor evidence checks passed\n";
}
