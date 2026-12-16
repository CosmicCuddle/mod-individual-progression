#include "IndividualProgressionReputationPolicy.h"
#include <cstdlib>
#include <iostream>
using namespace IndividualProgressionReputationPolicy;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool ok) { ++checks; if (!ok) std::exit(1); };
    for (Id f : {67u,469u})
    for (unsigned stage = 0; stage <= 18; ++stage)
    for (bool verified : {false,true})
    for (bool balance : {false,true})
    for (bool grey : {false,true})
    for (Kind kind : {Kind::Quest,Kind::Spell})
    {
        Access p{true,verified,stage,Race::Other};
        Trial trial{balance,0.75};
        Reward r{f,f,kind,true,false,grey,100};
        auto eval = [&](Reward reward) { return Evaluate(p,reward,{},trial); };
        auto direct = eval(r);
        check(direct.verdict == Verdict::Allow && direct.rate == 1.0);
        for (Id city : {47u,54u,68u,69u,72u,76u,81u,530u,911u,930u})
        {
            auto leg = r; leg.destination = city; leg.spillover = true;
            check(eval(leg).verdict == Verdict::Block);
        }
        auto leg = r; leg.primary = 72; leg.spillover = true;
        check(eval(leg).verdict == Verdict::Review);
        leg = r; leg.incremental = false;
        check(eval(leg).verdict == Verdict::Review);
        leg = r; leg.kind = Kind::BotSeed;
        check(eval(leg).verdict == Verdict::Block);
        leg = r; leg.kind = Kind::Unknown;
        check(eval(leg).verdict == Verdict::Review);
        leg = r; leg.delta = -100;
        check(eval(leg).verdict == Verdict::Allow);
    }
    std::cout << checks << " Classic umbrella checks passed\n";
}
