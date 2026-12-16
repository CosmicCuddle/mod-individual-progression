#include "IndividualProgressionReputationNormalMurkblood.h"
#include <cassert>
#include <iostream>
using namespace MurkbloodReputation;
using namespace IndividualProgressionReputationNormalMurkblood;
int main()
{
    unsigned checks = 0;
    struct Wave { unsigned captive, spawn, quest, wave, duration, mask; };
    constexpr Wave waves[] = {{18210,65108,9868,0,25000,11}, {18210,65108,9868,6,25000,5},
        {18209,84459,9879,0,50000,14}, {18209,84459,9879,9,25000,9}};
    constexpr unsigned entries[] = {18202,18203,18207,18211};
    for (auto const& w : waves)
        for (unsigned i = 0; i < 4; ++i)
        {
            Encounter e{7,8,w.spawn,w.captive,w.quest,w.wave,530};
            Origin o = Capture(e,entries[i],entries[i],w.duration,3518,7,0,true,true,true);
            bool valid = (w.mask & (1u<<i)) != 0;
            for (unsigned f=0; f<256; ++f)
            {
                auto copy = ForNativeKill(o, f&1, f&2 ? entries[i] : 21838,
                    f&4 ? entries[i] : 21838, f&8 ? 530 : 1, f&16 ? 0 : 1,
                    f&32 ? w.captive : 1, f&64 ? 7 : 9);
                bool expected = valid && (f&127)==127;
                assert(bool(copy.entry)==expected); ++checks;
                assert(SameObservation(copy,expected ? o : Origin{})); ++checks;
            }
            float base = i==2 ? 2.f : 10.f;
            for (auto team : {Team::Alliance,Team::Horde,Team::Other})
                for (unsigned destination : {978u,941u,72u})
                    for (unsigned f=0; f<1024; ++f)
                    {
                        NativeRow r{978,941,7,7,base,base,false,false,true};
                        Facts facts{entries[i], f&1 ? entries[i] : 21838, f&2 ? 530u : 1u,
                            f&4 ? 0u : 1u, f&8 ? 0u : 1u, w.captive,
                            f&16 ? destination : 72u, destination, f&32 ? 0u : 1u,team,
                            bool(f&64),bool(f&128),bool(f&256),bool(f&512)};
                        bool expected = valid && f==1023 && ((team==Team::Alliance && destination==978) ||
                            (team==Team::Horde && destination==941));
                        assert(Matches(facts,o,r)==expected); ++checks;
                    }
            NativeRow r{978,941,7,7,base,base,false,false,true};
            assert(MatchesRow(entries[i],r)); ++checks;
            NativeRow bad=r;
#define REJECT_ROW(field,val) bad=r; bad.field=val; assert(!MatchesRow(entries[i],bad)); ++checks
            REJECT_ROW(faction1,941); REJECT_ROW(faction2,978); REJECT_ROW(cap1,6); REJECT_ROW(cap2,6);
            REJECT_ROW(value1,1); REJECT_ROW(value2,1); REJECT_ROW(award1,true); REJECT_ROW(award2,true); REJECT_ROW(teamDependent,false);
#undef REJECT_ROW
        }
    Origin o = Capture({7,8,65108,18210,9868,0,530},18202,18202,25000,3518,7,0,true,true,true);
    auto b=o;
#define DIFFERENT(field,val) b=o; b.field=val; assert(!SameObservation(o,b)); assert(!SameObservation(b,o)); checks+=2
    DIFFERENT(encounter.captiveGuid,0); DIFFERENT(encounter.starterGuid,0); DIFFERENT(encounter.captiveSpawn,0);
    DIFFERENT(encounter.captive,0); DIFFERENT(encounter.quest,0); DIFFERENT(encounter.wave,6); DIFFERENT(encounter.map,0);
    DIFFERENT(entry,0); DIFFERENT(duration,0); DIFFERENT(birthZone,0);
#undef DIFFERENT
    std::cout << checks << " assertions passed\n";
}
