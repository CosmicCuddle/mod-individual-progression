#include "IndividualProgressionReputationEscortQuest.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationEscortQuest;
int main()
{
    unsigned checks = 0;
    for (auto const& row : Rows)
    {
        for (unsigned f = 0; f < 4096; ++f)
        {
            Facts facts{f&1 ? row.id : 1u, f&2 ? row.faction : 72u,
                f&4 ? row.faction : 72u, f&8 ? row.giver : 1u, f&16 ? 530u : 0u,
                f&32 ? row.raceMask : 0u, f&64 ? row.team : Team::Other,
                bool(f&128),bool(f&256),bool(f&512),bool(f&1024),bool(f&2048)};
            assert(Matches(facts) == (f == 4095)); ++checks;
        }
        for (unsigned slot = 0; slot < 6; ++slot)
            for (unsigned f = 0; f < 8; ++f)
            {
                auto faction = slot == 0 ? row.faction : 0u;
                int index = slot == 0 ? 6 : 0;
                int value = slot == 0 ? 70000 : 0;
                assert(MatchesRewardSlot(row,slot,f&1 ? faction : faction+1,
                    f&2 ? index : index+1,f&4 ? value : value+1) == (slot<5 && f==7)); ++checks;
            }
        assert(Find(row.id,row.faction)==&row); ++checks;
        assert(!Find(row.id,72)); ++checks;
    }
    std::cout << checks << " assertions passed\n";
}
