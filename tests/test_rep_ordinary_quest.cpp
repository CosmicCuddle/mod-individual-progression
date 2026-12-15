#include "IndividualProgressionReputationOrdinaryQuest.h"
#include "IndividualProgressionReputationPolicy.h"
#include <cstdlib>
#include <iostream>
namespace Quest = IndividualProgressionReputationOrdinaryQuest;
using namespace IndividualProgressionReputationPolicy;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool ok) { ++checks; if (!ok) std::exit(1); };
    for (auto const& row : Quest::Rows)
    {
        check(Quest::Find(row.id,row.faction) == &row);
        check(!Quest::Find(row.id, row.faction == 946 ? 947 : 946));
        for (Id map : {530u,0u,571u})
        for (Id zone : {row.zone,3430u,3524u,0u})
        for (Id level : {row.minLevel-1,row.minLevel,80u})
        for (Id race : {1u,2u,0u})
        for (Id team : {946u,947u,0u})
        for (bool complete : {false,true})
        for (bool logged : {false,true})
        {
            bool expected = map == 530 && zone == row.zone && level >= row.minLevel && race != 0 &&
                (!row.raceMask || (race & row.raceMask)) && (team == 946 || team == 947) &&
                ((row.faction != 946 && row.faction != 947) || team == row.faction) && complete && logged;
            check(Quest::MatchesRecipient(row,map,zone,level,race,team,complete,logged,row.counts) == expected);
        }
        Id const validRace = row.raceMask ? row.raceMask : 1u;
        Id const validTeam = row.faction == 947 ? 947u : 946u;
        check(Quest::MatchesRecipient(row,530,row.zone,80,validRace,validTeam,true,true,row.counts));
        for (unsigned i = 0; i < row.counts.size(); ++i)
        {
            if (!row.counts[i]) continue;
            auto incomplete = row.counts; --incomplete[i];
            check(!Quest::MatchesRecipient(row,530,row.zone,80,validRace,validTeam,true,true,incomplete));
        }
        check(!Quest::MatchesRecipient(row,530,row.zone,80,validRace,validTeam,true,true,{}));
        for (unsigned stage=0; stage<=19; ++stage)
        for (bool verified : {false,true})
        for (bool balance : {false,true})
        {
            Access a{true,verified,stage,Race::Other};
            Evidence e;
            e.bound = e.eligible = true;
            e.era = Era::Tbc; e.route = Route::Ordinary; e.minimum = 8;
            Reward r{row.faction,row.faction,Kind::Quest,true,false,false,250};
            auto result = Evaluate(a,r,e,{balance,0.75});
            bool expected = verified && stage >= 8 && stage <= 18;
            check(result.verdict == (expected ? Verdict::Allow : Verdict::Block));
            check(result.rate == (expected ? 1.0 : 0.0));
            check(Evaluate(a,r,{}, {balance,0.75}).verdict == Verdict::Block);
        }
    }
    check(Quest::Rows.size() == 13);
    check(!Quest::Find(10422,933));
    check(!Quest::Find(10482,946));
    check(!Quest::Find(0,946));
    std::cout << checks << " ordinary quest checks passed\n";
}
