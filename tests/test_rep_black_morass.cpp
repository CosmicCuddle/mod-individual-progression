#include "IndividualProgressionReputationBlackMorass.h"
#include "IndividualProgressionReputationPolicy.h"
#include <cstdlib>
#include <iostream>
using namespace IndividualProgressionReputationPolicy;
namespace Morass = IndividualProgressionReputationBlackMorass;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool ok) { ++checks; if (!ok) std::exit(1); };
    struct Pair { Id base; Id heroic; bool heroicOnly; };
    constexpr Pair reviewed[] = {
        {21104,22170,false},{21148,22171,false},{17839,20744,false},
        {21140,22172,false},{17879,20738,false},{17880,20745,false},
        {17881,20737,false},{17835,20740,false},{21697,21712,true},{21698,22167,true}
    };
    for (auto const& p : reviewed)
    for (unsigned diff : {0u,1u,2u,255u})
    for (Id map : {269u,560u,530u})
    for (Id faction : {989u,942u,1090u})
    for (Id summoner : {17838u,0u,15608u})
    for (Id spawn : {0u,123u})
    for (Id phase : {0u,1u,2u,3u})
    for (Id active : {p.base,p.heroic,0u,21818u})
    {
        bool expected = map == 269 && faction == 989 && summoner == 17838 && spawn == 0 &&
            (phase & 1) && (diff == 0 ? !p.heroicOnly && active == p.base : diff == 1 && active == p.heroic);
        check(Morass::Matches(map,faction,diff,spawn,p.base,active,summoner,phase,1) == expected);
    }
    for (Id base : {21818u,17892u,18994u,18995u,21137u,21136u,21138u,21139u,0u})
    for (unsigned diff : {0u,1u})
        check(!Morass::Matches(269,989,diff,0,base,base,17838,1,1));
    for (auto const& p : reviewed)
    for (unsigned diff : {0u,1u})
    for (unsigned stage = 0; stage <= 19; ++stage)
    for (bool verified : {false,true})
    {
        Access access{true,verified,stage,Race::Other};
        Evidence proof;
        proof.bound = proof.eligible = Morass::Matches(269,989,diff,0,p.base,diff ? p.heroic : p.base,17838,1,1);
        proof.era = Era::Tbc;
        proof.route = Route::Ordinary;
        proof.minimum = 8;
        Reward r{989,989,Kind::Creature,true,false,false,50};
        auto result = Evaluate(access,r,proof,{true,0.75});
        bool expected = verified && stage >= 8 && stage <= 18 && (diff == 1 || !p.heroicOnly);
        check(result.verdict == (expected ? Verdict::Allow : Verdict::Block));
        check(result.rate == (expected ? 1.0 : 0.0));
        r.delta = -50;
        check(Evaluate(access,r,{}, {true,0.75}).verdict == Verdict::Allow);
    }
    std::cout << checks << " Black Morass checks passed\n";
}
