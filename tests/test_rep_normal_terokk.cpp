#include "IndividualProgressionReputationNormalTerokk.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationNormalTerokk;
using namespace TerokkReputation;
int main()
{
    unsigned checks = 0;
    for (unsigned f = 0; f < 65536; ++f)
    {
        Facts facts{f&1 ? 21838u : 23163u, f&2 ? 21838u : 23163u,
            f&4 ? 530u : 0u, f&8 ? 0u : 1u, f&16 ? 0u : 1u,
            f&32 ? 1031u : 72u, f&64 ? 1031u : 72u, f&128 ? 0u : 1u,
            bool(f&256), bool(f&512), bool(f&1024), bool(f&2048), bool(f&4096)};
        auto altar = ObserveAltar(7,9,185928,530,3519,true,f&8192);
        altar.offeringPresent = f&16384;
        auto cast = ObserveCast(41004,15014,530,0,7,true,true,altar);
        auto scheduled = ObserveSchedule(cast,7,530,15014,4,10,21838,600000,1,true,true);
        auto spawn = ObserveSpawn(scheduled,7,7,530,21838,f&32768 ? 3519 : 3520,0,true,true);
        bool expected = (f&49151) == 49151;
        assert(Matches(facts,spawn) == expected); ++checks;
    }
    Facts f{21838,21838,530,0,0,1031,1031,0,true,true,true,true,true};
    auto altar = ObserveAltar(7,9,185928,530,3519,true,true);
    auto cast = ObserveCast(41004,15014,530,0,7,true,true,altar);
    auto scheduled = ObserveSchedule(cast,7,530,15014,4,10,21838,600000,1,true,true);
    auto spawn = ObserveSpawn(scheduled,7,7,530,21838,3519,0,true,true);
    assert(Matches(f,spawn)); ++checks;
#define REJECT_FIELD(field, val) { auto bad = spawn; bad.field = val; assert(!Matches(f,bad)); ++checks; }
    REJECT_FIELD(scheduled.cast.caster, 0); REJECT_FIELD(scheduled.cast.spell, 41003);
    REJECT_FIELD(scheduled.cast.event, 1); REJECT_FIELD(scheduled.cast.map, 0);
    REJECT_FIELD(scheduled.cast.effect, 1); REJECT_FIELD(scheduled.delay, 0);
    REJECT_FIELD(scheduled.duration, 0); REJECT_FIELD(scheduled.entry, 0);
    REJECT_FIELD(scheduled.cast.altar.caster, 8); REJECT_FIELD(scheduled.cast.altar.altarGuid, 0);
    REJECT_FIELD(scheduled.cast.altar.entry, 185913); REJECT_FIELD(scheduled.cast.altar.map, 0);
    REJECT_FIELD(scheduled.cast.altar.zone, 0); REJECT_FIELD(scheduled.cast.altar.selectedNativeMenu, false);
#undef REJECT_FIELD
    assert(!Matches(f,{})); ++checks;
    std::cout << checks << " assertions passed\n";
}
