#include "IndividualProgressionReputationSkyguardQuest.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationSkyguardQuest;
int main()
{
    unsigned checks = 0;
    for (auto const& r : Rows)
    {
        bool hasItems = false;
        for (auto n : r.itemCounts) hasItems |= n != 0;
        for (unsigned f=0; f<2048; ++f)
        {
            Facts facts{f&1 ? r.id : 1u, f&2 ? 1031u : 72u, f&4 ? 1031u : 72u,
                f&8 ? r.giver : 1u, f&16 ? 530u : 0u, f&32 ? 1u : 0u,
                bool(f&64),bool(f&128),bool(f&256),bool(f&512),bool(f&1024),r.counts};
            assert(Matches(facts) == ((f&1791)==1791 && (!hasItems || bool(f&256)))); ++checks;
        }
        Facts facts{r.id,1031,1031,r.giver,530,1,true,true,true,true,true,r.counts};
        for (unsigned i=0; i<4; ++i)
            if (r.counts[i]) { auto bad=facts; --bad.counters[i]; assert(!Matches(bad)); ++checks; }
        for (unsigned i=0;i<6;++i)
            for (unsigned f=0;f<8;++f)
            {
                Id faction=i==0?1031:0; int index=i==0?r.rewardIndex:0;
                assert(MatchesReward(r,i,f&1?faction:faction+1,f&2?index:index+1,f&4?0:1)==(i<5&&f==7)); ++checks;
            }
        assert(Find(r.id)==&r); ++checks;
    }
    std::cout << checks << " assertions passed\n";
}
