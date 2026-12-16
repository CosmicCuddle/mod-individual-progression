#include "IndividualProgressionReputationPolicy.h"
#include <cstdlib>
#include <iostream>
using namespace IndividualProgressionReputationPolicy;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool ok) { ++checks; if (!ok) std::exit(1); };
    Evidence proof;
    proof.bound = proof.eligible = true;
    proof.era = Era::Tbc;
    proof.route = Route::Ordinary;
    proof.minimum = 8;
    for (Id f : {1011u,942u,989u,935u,946u,947u,72u,21u,46u,990u,911u,1090u,67u,99999u})
    for (unsigned stage : {0u,7u,8u,12u,13u,18u,19u})
    for (bool verified : {false,true})
    for (bool balance : {false,true})
    {
        Access p{true,verified,stage,Race::Other};
        Trial trial{balance,0.75};
        bool const known = f == 1011 || f == 942 || f == 989 || f == 935 || f == 946 || f == 947;
        Reward r{f,f,Kind::BotSeed,false,false,false,9000};
        auto eval = [&](Reward reward, Evidence e) { return Evaluate(p,reward,e,trial); };
        auto const result = eval(r,proof);
        bool const expected = known && verified && stage >= 8 && stage <= 18;
        check(result.verdict == (expected ? Verdict::Allow : Verdict::Block));
        check(result.rate == (expected ? 1.0 : 0.0));
        check(eval(r,{}).verdict == Verdict::Block);
        auto wrong = proof; wrong.bound = false;
        check(eval(r,wrong).verdict == Verdict::Block);
        wrong = proof; wrong.eligible = false;
        check(eval(r,wrong).verdict == Verdict::Block);
        wrong = proof; wrong.era = Era::Wrath;
        check(eval(r,wrong).verdict == Verdict::Block);
        wrong = proof; wrong.route = Route::PreRaid;
        check(eval(r,wrong).verdict == Verdict::Block);
        wrong = proof; wrong.minimum = 0;
        check(eval(r,wrong).verdict == Verdict::Block);
        r.incremental = true; check(eval(r,proof).verdict == Verdict::Block);
        r.incremental = false; r.spillover = true; check(eval(r,proof).verdict == Verdict::Block);
        r.spillover = false; r.primary = f + 1; check(eval(r,proof).verdict == Verdict::Block);
        r.primary = f; r.delta = -50; check(eval(r,{}).verdict == Verdict::Allow);
        r.delta = 9000; p.enabled = false;
        check(eval(r,{}).verdict == Verdict::Allow);
    }
    Access p{true,true,7,Race::Other};
    Evidence vanilla; vanilla.bound = vanilla.eligible = true; vanilla.era = Era::Vanilla;
    Trial trial{true,0.75};
    check(Evaluate(p,{72,72,Kind::Quest,true,false,true,100},vanilla,trial).rate == 0.5);
    check(Evaluate(p,{72,72,Kind::Quest,true,false,false,100},{},trial).rate == 0.75);
    check(Evaluate(p,{72,72,Kind::Creature,true,false,false,100},{},trial).rate == 0.75);
    check(Evaluate(p,{72,72,Kind::Spell,true,false,false,100},{},trial).rate == 1.0);
    check(Evaluate(p,{21,21,Kind::Quest,true,false,false,-100},{},trial).rate == 1.0);
    check(Evaluate(p,{72,47,Kind::Quest,true,true,false,100},vanilla,trial).verdict == Verdict::Block);
    std::cout << checks << " factory-policy checks passed\n";
}
