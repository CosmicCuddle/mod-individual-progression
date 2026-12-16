#include "IndividualProgressionReputationRegionalQuest.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationRegionalQuest;
int main()
{
    unsigned checks=0, tranquil=0, spore=0, dual=0;
    for (auto const& r:Rows)
    {
        tranquil += r.faction==922;
        spore += r.faction==970;
        bool const city=r.id==9130 || r.id==9133 || r.id==9134 || r.id==9174;
        dual += city;
        bool const unlogged=r.id==9217 || r.id==9219 || r.id==9714 || r.id==9742 || r.id==9744 || r.id==9807 || r.id==9809;
        assert(ItemOnlyUnlogged(r)==unlogged); ++checks;
        bool items=false;
        for (auto n:r.itemCounts) items |= n!=0;
        for (auto dest:{922u,970u,911u,72u,0u})
            for (unsigned f=0; f<4096; ++f)
            {
                Facts facts{f&1?r.id:9168u,f&2?dest:47u,dest,f&4?r.giver:0u,
                    f&8?530u:0u,f&16?(r.races?r.races:1u):0u,bool(f&32),bool(f&64),
                    bool(f&128),bool(f&256),bool(f&512),r.counts};
                if (!(f&1024)) facts.counters.fill(0);
                if (f&2048) facts.raceMask=2048;
                bool counters=true;
                for (auto n:r.counts) if (n && !(f&1024)) counters=false;
                bool race=(f&2048)?!r.races:bool(f&16);
                bool expected=(f&815)==815 && race && (dest==r.faction || (city && dest==911)) &&
                    (unlogged || bool(f&64)) && (!items || bool(f&128)) && counters;
                assert(Matches(facts)==expected); ++checks;
            }
        for (unsigned slot=0;slot<6;++slot)
            for (unsigned f=0; f<8; ++f)
            {
                auto faction=slot<2?r.factions[slot]:0u;
                auto index=slot<2?r.indices[slot]:0;
                auto over=slot<2?r.overrides[slot]:0;
                assert(MatchesReward(r,slot,f&1?faction:faction+1,f&2?index:index+1,f&4?over:over+1)==(slot<5&&f==7)); ++checks;
            }
        for (auto const& other:Rows) { assert((&r==&other)==(r.id==other.id)); ++checks; }
    }
    assert(tranquil==45 && spore==16 && dual==4); ++checks;
    assert(!Find(9168)); ++checks;
    assert(Find(9199)->overrides[0]==100000 && Find(9199)->indices[0]==0); ++checks;
    assert(!ItemOnlyUnlogged(*Find(9727))); ++checks;
    std::cout<<checks<<" assertions passed\n";
}
