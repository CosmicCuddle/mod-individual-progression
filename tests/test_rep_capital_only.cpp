#include "IndividualProgressionCapitalReputationPolicy.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionCapitalReputationPolicy;
int main()
{
    unsigned checks = 0;
    for (Id dest = 1; dest <= 1200; ++dest)
        for (unsigned f = 0; f < 128; ++f)
            for (auto kind : {Kind::Unknown, Kind::Quest, Kind::Creature, Kind::Spell})
                for (float amount : {-100.f, 0.f, 100.f})
                {
                    bool const city = dest == 47 || dest == 54 || dest == 68 || dest == 69 || dest == 72 || dest == 76 || dest == 81 || dest == 530 || dest == 911 || dest == 930;
                    Reward r{f&1 ? dest : 67u, dest, kind, bool(f&2), bool(f&4), bool(f&8), bool(f&16), bool(f&32), amount, f&64 ? 200.f : -200.f};
                    for (auto t : {Trial{false,0.75f}, Trial{true,0.75f}, Trial{true,0.25f}})
                    {
                        auto d = Evaluate(r,t);
                        bool const positive = r.incremental ? amount > 0 : amount > r.current;
                        bool const expectedAllow = !(city && r.enabled && positive && r.spillover);
                        assert(d.allow == expectedAllow); ++checks;
                        float expected = amount;
                        if (city && r.enabled && positive && !r.spillover && r.incremental && r.primary == dest && t.balance)
                        {
                            if (kind == Kind::Creature) expected = amount*0.75f;
                            if (kind == Kind::Quest) expected = amount*((dest != 911 && dest != 930 && r.grey && r.reviewedVanilla) ? 0.5f : t.questRate);
                        }
                        assert(d.amount == expected); ++checks;
                    }
                }
    std::cout << checks << " assertions passed\n";
}
