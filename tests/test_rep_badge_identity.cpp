#include "IndividualProgressionReputationBadgeIdentity.h"
#include <cstdlib>
#include <iostream>
using namespace IndividualProgressionReputationBadgeIdentity;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool ok) { ++checks; if (!ok) std::exit(1); };
    unsigned cities = 0, wrath = 0;
    for (auto const& b : Badges)
    {
        cities += b.family == Family::TournamentCity;
        wrath += b.family == Family::WrathFaction;
        check(FindByItem(b.item) == &b);
        check(FindBySpell(b.spell) == &b);
        check(MatchesDirectReward(b.item,b.spell,b.faction,b.faction,b.faction,0,true,true,false));
        check(!MatchesDirectReward(0,b.spell,b.faction,b.faction,b.faction,0,true,true,false));
        check(!MatchesDirectReward(b.item,b.spell,0,b.faction,b.faction,0,true,true,false));
        check(!MatchesDirectReward(b.item,b.spell,b.faction,0,b.faction,0,true,true,false));
        check(!MatchesDirectReward(b.item,b.spell,b.faction,b.faction,0,0,true,true,false));
        check(!MatchesDirectReward(b.item,b.spell,b.faction,b.faction,b.faction,1,true,true,false));
        check(!MatchesDirectReward(b.item,b.spell,b.faction,b.faction,b.faction,255,true,true,false));
        check(!MatchesDirectReward(b.item,b.spell,b.faction,b.faction,b.faction,0,false,true,false));
        check(!MatchesDirectReward(b.item,b.spell,b.faction,b.faction,b.faction,0,true,false,false));
        check(!MatchesDirectReward(b.item,b.spell,b.faction,b.faction,b.faction,0,true,true,true));
        for (auto const& other : Badges)
        {
            if (&other == &b) continue;
            check(b.item != other.item && b.spell != other.spell && b.faction != other.faction);
            check(!MatchesDirectReward(b.item,other.spell,b.faction,b.faction,b.faction,0,true,true,false));
        }
    }
    check(cities == 10 && wrath == 5);
    check(!FindByItem(0) && !FindBySpell(0));
    std::cout << checks << " identity checks passed\n";
}
