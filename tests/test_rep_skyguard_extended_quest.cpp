#include "IndividualProgressionReputationSkyguardExtendedQuest.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationSkyguardExtendedQuest;
int main()
{
    unsigned checks=0;
    for (auto const& r : Rows)
    {
        bool items=false, skyguard=false, ogrila=false;
        for (auto n:r.itemCounts) items |= n!=0;
        for (auto id:r.factions) { skyguard |= id==1031; ogrila |= id==1038; }
        bool const unlogged=r.id==11006 || r.id==11074 || r.id==11027 || r.id==11060;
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
                bool expected=(f&1663)==1663 && ((skyguard && dest==1031) || (ogrila && dest==1038)) &&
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
    // The reviewed one-time turn-in accepts native item/NPC evidence without a log.
    auto const* darkrune=Find(11060);
    assert(darkrune && ItemOnlyUnlogged(*darkrune)); ++checks;
    Facts oneTime{11060,1038,1038,23300,530,1,1,true,false,true,true,true,{}};
    assert(Matches(oneTime)); ++checks;
    oneTime.itemsPresent=false;
    assert(!Matches(oneTime)); ++checks;
    oneTime.itemsPresent=true;
    oneTime.giver=0;
    assert(!Matches(oneTime)); ++checks;
    oneTime.giver=23300;
    oneTime.stage8=false;
    assert(!Matches(oneTime)); ++checks;
    oneTime.stage8=true;
    oneTime.logged=true;
    assert(Matches(oneTime)); ++checks;
    // Ensure all intended definitions are present exactly once.
    for (unsigned id : {11009u,11025u,11027u,11030u,11051u,11060u,11061u,11079u,11080u,11091u})
    {
        unsigned count=0;
        for (auto const& r:Rows) if (r.id==id) ++count;
        assert(count==1); ++checks;
    }
    std::cout<<checks<<" assertions passed\n";
}
