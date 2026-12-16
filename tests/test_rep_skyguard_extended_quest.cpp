#include "IndividualProgressionReputationSkyguardExtendedQuest.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationSkyguardExtendedQuest;
int main()
{
    unsigned checks=0;
    for (auto const& r : Rows)
    {
        bool items=false, dual=false;
        for (auto n:r.itemCounts) items |= n!=0;
        for (auto id:r.factions) dual |= id==1038;
        bool const unlogged=r.id==11006 || r.id==11074;
        assert(ItemOnlyUnlogged(r)==unlogged); ++checks;
        for (auto dest:{1031u,1038u,72u})
            for (unsigned f=0; f<4096; ++f)
            {
                Facts facts{f&1?r.id:11072u,f&2?dest:72u,dest,f&4?r.giver:1u,
                    f&8?530u:0u,f&16?1u:0u,f&32?(r.classes?r.classes:1u):0u,
                    bool(f&64),bool(f&128),bool(f&256),bool(f&512),bool(f&1024),r.counts};
                if (!(f&2048)) facts.counters.fill(0);
                bool counters=true;
                for (auto n:r.counts) if (n && !(f&2048)) counters=false;
                bool expected=(f&1663)==1663 && (dest==1031 || (dual && dest==1038)) &&
                    (unlogged || bool(f&128)) && (!items || bool(f&256)) && counters;
                assert(Matches(facts)==expected); ++checks;
            }
        for (unsigned slot=0;slot<6;++slot)
            for (unsigned f=0;f<8;++f)
            {
                auto faction=slot<5?r.factions[slot]:0u;
                auto index=slot<5?r.indices[slot]:0;
                assert(MatchesReward(r,slot,f&1?faction:faction+1,f&2?index:index+1,f&4?0:1)==(slot<5&&f==7)); ++checks;
            }
    }
    assert(!Find(11072)); ++checks;
    std::cout<<checks<<" assertions passed\n";
}
