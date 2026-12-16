#include "IndividualProgressionReputationConsortiumQuest.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationConsortiumQuest;
int main()
{
    unsigned checks=0, repeatables=0;
    for (auto const& r : Rows)
    {
        bool items=false;
        for (auto n:r.itemCounts) items |= n!=0;
        bool const unlogged=r.id==9883 || r.id==9892 || r.id==9915 || r.id==10308 || r.id==10972 || r.id==10975 || r.id==10981;
        repeatables+=unlogged;
        assert(ItemOnlyUnlogged(r)==unlogged); ++checks;
        for (unsigned f=0; f<4096; ++f)
        {
            Facts facts{f&1?r.id:9285u,f&2?933u:72u,f&4?933u:72u,f&8?r.giver:0u,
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
                auto faction=slot==0?933u:0u;
                auto index=slot==0?r.index:0;
                assert(MatchesReward(r,slot,f&1?faction:faction+1,f&2?index:index+1,f&4?0:1)==(slot<5&&f==7)); ++checks;
            }
        for (auto const& other:Rows) { assert((&r==&other)==(r.id==other.id)); ++checks; }
    }
    assert(sizeof(Rows)/sizeof(Rows[0])==57 && repeatables==7); ++checks;
    assert(Find(10899)->sort==-181 && Find(10899)->skill==171); ++checks;
    assert(Find(10353)->sourceSpell==35381); ++checks;
    assert(Find(10981)->maxRep==42000 && Find(10981)->minRep==21000); ++checks;
    assert(!Find(9285) && !Find(10216) && !Find(11354)); ++checks;
    std::cout<<checks<<" assertions passed\n";
}
