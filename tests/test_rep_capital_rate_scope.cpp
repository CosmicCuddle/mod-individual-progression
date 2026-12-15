#include "IndividualProgressionReputationPolicy.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionReputationPolicy;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool value) { ++checks; assert(value); };
    // Explicit independent city list: neither faction umbrella is a city.
    constexpr std::array<Id, 10> cities{47,54,68,69,72,76,81,530,911,930};
    for (Id faction = 1; faction <= 1200; ++faction)
        check(City(faction) == Contains(cities, faction));
    for (auto faction : cities) {
        bool original = Contains(OriginalCities, faction);
        Access p{true,true,18,Race::Other};
        Evidence e{true,true,false,false,original ? Era::Vanilla : Era::Tbc,Route::Ordinary,0,0};
        for (auto kind : {Kind::Quest,Kind::Creature,Kind::Spell})
            for (bool grey : {false,true}) {
                Reward r{faction,faction,kind,true,false,grey,100};
                auto off = Evaluate(p,r,e,{false,0.75});
                auto on = Evaluate(p,r,e,{true,0.75});
                check(off.verdict == Verdict::Allow && off.rate == 1.0);
                double rate = kind == Kind::Spell ? 1.0 :
                    kind == Kind::Quest && grey && original ? 0.50 : 0.75;
                check(on.verdict == Verdict::Allow && on.rate == rate);
            }
    }
    unsigned allowed = 0, gated = 0;
    // Every currently known non-city faction, plus unclassified/special IDs.
    // Preserve all allowed amounts and ensure trial settings never alter gates.
    for (Id faction = 1; faction <= 1200; ++faction) {
        if (Contains(cities,faction)) continue;
        for (unsigned stage : {0u,7u,8u,10u,12u,13u,15u,16u,18u})
            for (auto kind : {Kind::Quest,Kind::Creature,Kind::Spell,Kind::AccountSharing})
                for (bool grey : {false,true})
                    for (auto route : {Route::Ordinary,Route::PreRaid,Route::Hyjal,Route::BlackTemple,Route::IslandSunwell,Route::Tournament,Route::Icc,Route::ExplicitException}) {
                        Access p{true,true,stage,Race::Other};
                        Evidence e{true,true,false,true,Contains(Wrath,faction) ? Era::Wrath : Contains(Tbc,faction) ? Era::Tbc : Era::Vanilla,route,0,13};
                        Reward r{faction,faction,kind,true,false,grey,100};
                        auto off = Evaluate(p,r,e,{false,0.75});
                        auto on = Evaluate(p,r,e,{true,0.75});
                        check(off.verdict == on.verdict && off.rate == on.rate);
                        if (on.verdict == Verdict::Allow) { ++allowed; check(on.rate == 1.0); }
                        else { ++gated; check(on.rate == 0.0); }
                    }
    }
    check(allowed > 0 && gated > 0);
    // Explicit representative ordinary, raid and umbrella routes.
    for (auto faction : {67u,469u,529u,609u,941u,942u,970u,978u,1031u,1090u,1156u}) {
        Evidence e{true,true,false,false,Contains(Wrath,faction) ? Era::Wrath : Contains(Tbc,faction) ? Era::Tbc : Era::Vanilla,faction == 1156 ? Route::Icc : Route::Ordinary,0,0};
        Reward r{faction,faction,Kind::Quest,true,false,false,100};
        auto d = Evaluate({true,true,18,Race::Other},r,e,{true,0.75});
        check(d.verdict == Verdict::Allow && d.rate == 1.0);
    }
    std::cout << checks << " capital-rate scope assertions passed; " << allowed << " allowed and " << gated << " gated/review non-city cases\n";
}
