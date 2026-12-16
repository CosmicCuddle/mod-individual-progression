#include "IndividualProgressionReputationNetherwingQuest.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationNetherwingQuest;
int main()
{
    unsigned checks=0;
    for (auto const& r : Rows)
    {
        bool items=false;
        for (auto n:r.itemCounts) items |= n!=0;
        bool const unlogged=r.id==11050;
        assert(ItemOnlyUnlogged(r)==unlogged); ++checks;
        for (unsigned f=0; f<4096; ++f)
        {
            Facts facts{f&1?r.id:10871u,f&2?1015u:72u,f&4?1015u:72u,f&8?r.giver:0u,
                f&16?530u:0u,f&32?1u:0u,bool(f&64),bool(f&128),bool(f&256),bool(f&512),bool(f&1024),r.counts};
            if (!(f&2048)) facts.counters.fill(0);
            bool counters=true;
            for (auto n:r.counts) if (n && !(f&2048)) counters=false;
            bool expected=(f&1663)==1663 && (unlogged || bool(f&128)) && (!items || bool(f&256)) && counters;
            assert(Matches(facts)==expected); ++checks;
        }
        for (unsigned slot=0;slot<6;++slot)
            for (unsigned f=0;f<8;++f)
            {
                auto faction=slot==0?1015u:0u;
                auto index=slot==0?r.index:0;
                auto over=slot==0?r.overrideValue:0;
                assert(MatchesReward(r,slot,f&1?faction:faction+1,f&2?index:index+1,f&4?over:over+1)==(slot<5&&f==7)); ++checks;
            }
        if (r.races)
        {
            Facts wrongRace{r.id,1015,1015,r.giver,530,2048,true,true,true,true,true,r.counts};
            assert(!Matches(wrongRace)); ++checks;
        }
        for (auto const& other:Rows)
        {
            assert((&r==&other)==(r.id==other.id)); ++checks;
        }
    }
    assert(sizeof(Rows)/sizeof(Rows[0])==36); ++checks;
    assert(!Find(10871)); ++checks;
    assert(!Find(11107)); ++checks;
    assert(Find(10870)->overrideValue==4200000); ++checks;
    assert(Find(11055)->special==33); ++checks;
    std::cout<<checks<<" assertions passed\n";
}
