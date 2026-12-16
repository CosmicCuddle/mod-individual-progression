#include "IndividualProgressionReputationOrdinaryDungeon.h"
#include "IndividualProgressionReputationPolicy.h"
#include <cstdlib>
#include <iostream>
using namespace IndividualProgressionReputationPolicy;
namespace Dungeon = IndividualProgressionReputationOrdinaryDungeon;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool ok) { ++checks; if (!ok) std::exit(1); };
    struct Pair { Id map; Id faction; };
    constexpr Pair reviewed[] = {
        {540,946},{540,947},{542,946},{542,947},{543,946},{543,947},
        {545,942},{546,942},{547,942},{552,935},{553,935},{554,935},
        {555,1011},{556,1011},{557,933},{558,1011},{560,989}
    };
    for (Id map = 530; map <= 565; ++map)
    for (Id faction : {47u,72u,911u,930u,933u,935u,942u,946u,947u,989u,990u,1011u,1012u,1077u,1090u,1156u,0u})
    for (unsigned difficulty : {0u,1u,2u,3u,255u})
    {
        bool expected = false;
        for (auto const& pair : reviewed)
            expected |= pair.map == map && pair.faction == faction && difficulty <= 1;
        check(Dungeon::Matches(map,faction,difficulty) == expected);
    }
    for (auto const& pair : reviewed)
    for (unsigned stage = 0; stage <= 19; ++stage)
    for (bool verified : {false,true})
    for (bool balance : {false,true})
    {
        Access access{true,verified,stage,Race::Other};
        Evidence proof;
        proof.bound = proof.eligible = Dungeon::Matches(pair.map,pair.faction,0);
        proof.era = Era::Tbc;
        proof.route = Route::Ordinary;
        proof.minimum = 8;
        Reward r{pair.faction,pair.faction,Kind::Creature,true,false,false,100};
        auto result = Evaluate(access,r,proof,{balance,0.75});
        bool eligible = verified && stage >= 8 && stage <= 18;
        check(result.verdict == (eligible ? Verdict::Allow : Verdict::Block));
        check(result.rate == (eligible ? 1.0 : 0.0));
        check(Evaluate(access,r,{}, {balance,0.75}).verdict == Verdict::Block);
        r.delta = -100;
        check(Evaluate(access,r,{}, {balance,0.75}).verdict == Verdict::Allow);
    }
    for (auto const& pair : reviewed)
        check(Dungeon::ParentMap(pair.map) == (pair.map == 560 ? 1u : 530u));
    check(!Dungeon::Matches(269,989,0));
    check(!Dungeon::Matches(269,989,1));
    for (unsigned diff : {0u,1u,2u,255u})
    for (Id base : {0u,100u})
    for (Id heroic : {0u,200u})
    for (bool exists : {false,true})
    for (Id actual : {0u,100u,200u,300u})
    {
        bool expected = base != 0 && actual != 0 && diff <= 1 &&
            (diff == 0 || heroic == 0 ? actual == base : exists && actual == heroic);
        check(Dungeon::MatchesTemplate(diff,base,heroic,exists,actual) == expected);
    }
    std::cout << checks << " ordinary dungeon checks passed\n";
}
