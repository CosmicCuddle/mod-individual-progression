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
    for (auto const& row : Quest::ChainRows)
    {
        check(Quest::Find(row.id,row.faction) == &row);
        check(Quest::Find(row.predecessor,row.faction) != nullptr);
        check(!row.item && row.turnInCreature && row.predecessor);
        for (auto prev : {static_cast<std::int32_t>(row.predecessor), -static_cast<std::int32_t>(row.predecessor), 0, 1})
        for (bool rewarded : {false,true})
            check(Quest::MatchesPredecessor(row,prev,rewarded) == (prev == static_cast<std::int32_t>(row.predecessor) && rewarded));
        for (Id map : {530u,0u})
        for (Id zone : {row.zone,0u})
        for (Id level : {row.minLevel-1,row.minLevel,80u})
        for (Id race : {1u,2u,0u})
        for (Id team : {946u,947u,0u})
        for (bool complete : {false,true})
        for (bool logged : {false,true})
        for (bool rewarded : {false,true})
        for (Id giver : {row.turnInCreature,0u,16850u})
        {
            bool expected = map == 530 && zone == row.zone && level >= row.minLevel && race != 0 &&
                (!row.raceMask || (race & row.raceMask)) && (team == 946 || team == 947) &&
                (row.faction != 946 || team == 946) && complete && logged && rewarded && giver == row.turnInCreature;
            check(Quest::MatchesRecipient(row,map,zone,level,race,team,complete,logged,row.counts,false,giver,rewarded) == expected);
        }
        for (unsigned i = 0; i < row.counts.size(); ++i)
        {
            if (!row.counts[i]) continue;
            auto incomplete = row.counts; --incomplete[i];
            check(!Quest::MatchesRecipient(row,530,row.zone,80,row.raceMask ? row.raceMask : 1u,946,true,true,incomplete,false,row.turnInCreature,true));
        }
        for (unsigned stage = 0; stage <= 19; ++stage)
        for (bool verified : {false,true})
        for (bool rewarded : {false,true})
        {
            Access a{true,verified,stage,Race::Other};
            Evidence e;
            e.bound = e.eligible = Quest::MatchesRecipient(row,530,row.zone,80,row.raceMask ? row.raceMask : 1u,946,true,true,row.counts,false,row.turnInCreature,rewarded);
            e.era = Era::Tbc; e.route = Route::Ordinary; e.minimum = 8;
            Reward r{row.faction,row.faction,Kind::Quest,true,false,false,250};
            auto result = Evaluate(a,r,e,{true,0.75});
            bool expected = verified && rewarded && stage >= 8 && stage <= 18;
            check(result.verdict == (expected ? Verdict::Allow : Verdict::Block));
            check(result.rate == (expected ? 1.0 : 0.0));
        }
    }
    // Item quests must rely on the genuine pre-consumption snapshot, not post-removal status.
    for (auto const& row : Quest::ItemRows)
    for (bool live : {false,true})
    for (bool present : {false,true})
    for (Id giver : {row.turnInCreature,0u,16850u})
        check(Quest::CompletedAtTurnIn(row,live,present,giver) == (present && giver == row.turnInCreature));
    for (auto const& row : Quest::Rows)
    for (bool live : {false,true})
    for (bool present : {false,true})
    {
        check(Quest::CompletedAtTurnIn(row,live,present,0) == live);
        check(Quest::MatchesPredecessor(row,0,false));
        check(!Quest::MatchesPredecessor(row,1,true));
    }
    std::cout << checks << " chain and turn-in status checks passed\n";
}
