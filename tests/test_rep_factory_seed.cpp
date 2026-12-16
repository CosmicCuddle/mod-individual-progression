#include "IndividualProgressionReputationFactorySeed.h"
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace IndividualProgressionReputationFactorySeed;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool ok) { ++checks; if (!ok) std::exit(1); };
    for (auto team : {Team::Other, Team::Alliance, Team::Horde})
    for (Id f : {1011u,942u,989u,935u,946u,947u,72u,990u,0u})
    for (unsigned level : {69u,70u,80u})
    for (bool access : {false,true})
    {
        bool faction = f == 1011 || f == 942 || f == 989 || f == 935 ||
            (f == 946 && team == Team::Alliance) || (f == 947 && team == Team::Horde);
        bool expected = faction && level >= 70 && access;
        check(Matches(team,f,level,access,true,false,false,0,9000,9000) == expected);
        check(!Matches(team,f,level,access,false,false,false,0,9000,9000));
        check(!Matches(team,f,level,access,true,true,false,0,9000,9000));
        check(!Matches(team,f,level,access,true,false,true,0,9000,9000));
        check(!Matches(team,f,level,access,true,false,false,9000,9000,9000));
        check(!Matches(team,f,level,access,true,false,false,21000,9000,9000));
        check(!Matches(team,f,level,access,true,false,false,0,8999,9000));
        check(!Matches(team,f,level,access,true,false,false,0,9001,9000));
        check(!Matches(team,f,level,access,true,false,false,0,std::numeric_limits<double>::quiet_NaN(),9000));
    }
    std::cout << checks << " factory seed checks passed\n";
}
