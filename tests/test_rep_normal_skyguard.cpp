#include "IndividualProgressionReputationNormalSkyguard.h"
#include <cassert>
#include <iostream>
using namespace CreatureSummonReputation;
using namespace IndividualProgressionReputationNormalSkyguard;
int main()
{
    constexpr unsigned spells[] = {40632, 40642, 40640, 40644};
    constexpr unsigned entries[] = {23163, 23161, 23165, 23162};
    unsigned checks = 0;
    for (unsigned i = 0; i < 4; ++i)
    {
        for (unsigned flags = 0; flags < 65536; ++flags)
        {
            Facts f{entries[i], entries[i], 530, 0, 0, 3519, 1031, 1031, 0,
                bool(flags & 1), bool(flags & 2), bool(flags & 4), bool(flags & 8), bool(flags & 16)};
            if (!(flags & 32)) f.spawn = 1;
            if (!(flags & 64)) f.instance = 1;
            if (!(flags & 128)) f.difficulty = 1;
            if (!(flags & 256)) f.victimZone = 1;
            if (!(flags & 512)) f.primary = 72;
            if (!(flags & 1024)) f.destination = 72;
            Origin o = Capture(spells[i], entries[i], 64, 530, 3519, 0, true, true, true);
            o.skullPile = ObserveSkullPile(spells[i], 185913, 530, 3519, 1,
                static_cast<std::uint8_t>(i + 1), true, flags & 2048, flags & 4096, flags & 8192);
            if (flags & 16384) { o.reagents.Begin(); o.reagents.Record(32620, 10, 20, 10); }
            if (!(flags & 32768)) o.skullPile.action = 0;
            bool expected = (flags & 42751) == 42751;
            assert(Matches(f, o) == expected); ++checks;
        }
        Facts f{entries[i], entries[i], 530, 0, 0, 3519, 1031, 1031, 0, true, true, true, true, true};
        Origin o = Capture(spells[i], entries[i], 64, 530, 3519, 0, true, true, true);
        o.skullPile = ObserveSkullPile(spells[i], 185913, 530, 3519, 1,
            static_cast<std::uint8_t>(i + 1), true, false, false, true);
        assert(Matches(f, o)); ++checks;
        auto boundary = f; boundary.victimZone = 3520; assert(Matches(boundary, o)); ++checks;
        boundary.victimZone = 0; assert(Matches(boundary, o)); ++checks;
        auto wrongBirth = o; wrongBirth.zone = 3520; assert(!Matches(f, wrongBirth)); ++checks;
        auto bad = o; bad.spell = 41004; assert(!Matches(f, bad)); ++checks;
        bad = o; bad.skullPile.entry = 185928; assert(!Matches(f, bad)); ++checks;
        bad = o; bad.skullPile.altarGuid = 0; assert(!Matches(f, bad)); ++checks;
        bad = o; bad.skullPile.zone = 1; assert(!Matches(f, bad)); ++checks;
        bad = o; bad.skullPile.map = 1; assert(!Matches(f, bad)); ++checks;
        bad = o; bad.skullPile.spell = 41004; assert(!Matches(f, bad)); ++checks;
        auto changed = f; changed.source = 21838; assert(!Matches(changed, o)); ++checks;
        changed = f; changed.victim = 21838; assert(!Matches(changed, o)); ++checks;
        changed = f; changed.map = 1; assert(!Matches(changed, o)); ++checks;
    }
    std::cout << checks << " assertions passed\n";
}
