#include "IndividualProgressionReputationOrdinaryQuest.h"
#include "IndividualProgressionReputationPolicy.h"
#include "ReputationQuestItemEvidence.h"
#include <cstdlib>
#include <iostream>
namespace Quest = IndividualProgressionReputationOrdinaryQuest;
using namespace IndividualProgressionReputationPolicy;
int main()
{
    unsigned checks = 0;
    auto check = [&](bool ok) { ++checks; if (!ok) std::exit(1); };
    for (bool logged : {false,true})
    for (bool none : {false,true})
    for (bool zero : {false,true})
    for (bool repeat : {false,true})
    for (bool periodic : {false,true})
    for (bool itemOnly : {false,true})
        check(ReputationQuestItemEvidence::IsUnloggedRepeatableCandidate(logged,none,zero,repeat,periodic,itemOnly) ==
            (!logged && none && zero && repeat && !periodic && itemOnly));
    // Independent fixture for the new exact reward definitions.
    for (Id id : {9739u,9742u,9743u,9744u})
    {
        auto const* row = Quest::Find(id,970);
        check(row && row->rewardOverride == 75000);
        check(Quest::MatchesRewardSlot(*row,0,970,5,75000));
        check(!Quest::MatchesRewardSlot(*row,0,970,5,0));
    }
    check(Quest::RepeatableRows.size() == 16);
    for (auto const& row : Quest::RepeatableRows)
    {
        check(Quest::Find(row.id,row.faction) == &row);
        check(row.item && row.turnInCreature && row.itemCount);
        for (unsigned slot = 0; slot < 5; ++slot)
        {
            Id faction = slot == 0 ? row.faction : 0u;
            int index = slot == 0 ? 5 : 0;
            int overrideValue = slot == 0 && row.faction == 970 ? 75000 : 0;
            check(Quest::MatchesRewardSlot(row,slot,faction,index,overrideValue));
            check(!Quest::MatchesRewardSlot(row,slot,faction+1,index,overrideValue));
            check(!Quest::MatchesRewardSlot(row,slot,faction,index+1,overrideValue));
            check(!Quest::MatchesRewardSlot(row,slot,faction,index,overrideValue+1));
        }
        check(!Quest::MatchesRewardSlot(row,5,0,0,0));
        for (unsigned method : {0u,1u,2u})
        for (bool repeat : {false,true})
        for (bool periodic : {false,true})
            check(Quest::MatchesQuestMode(row,method,repeat,periodic) ==
                (method == (row.repeatable ? 0u : 2u) && repeat == row.repeatable && !periodic));
        check(Quest::MatchesRepRequirements(row,row.minRepFaction,row.minRep,row.maxRepFaction,row.maxRep));
        check(!Quest::MatchesRepRequirements(row,row.minRepFaction,row.minRep+1,row.maxRepFaction,row.maxRep));
        check(!Quest::MatchesRepRequirements(row,row.minRepFaction,row.minRep,row.maxRepFaction,row.maxRep+1));
        check(!Quest::MatchesRepRequirements(row,row.minRepFaction+1,row.minRep,row.maxRepFaction,row.maxRep));
        check(!Quest::MatchesRepRequirements(row,row.minRepFaction,row.minRep,row.maxRepFaction+1,row.maxRep));
        for (bool liveComplete : {false,true})
        for (bool present : {false,true})
        for (bool logged : {false,true})
        for (bool predecessor : {false,true})
        for (Id giver : {row.turnInCreature,0u,16850u})
        for (Id map : {530u,0u})
        for (Id zone : {row.zone,0u})
        for (unsigned stage : {0u,7u,8u,12u,13u,18u,19u})
        for (bool verified : {false,true})
        {
            bool completed = Quest::CompletedAtTurnIn(row,liveComplete,present,giver);
            bool eligible = Quest::MatchesRecipient(row,map,zone,80,1,946,completed,logged,{},present,giver,predecessor);
            bool expected = present && giver == row.turnInCreature && (logged || row.repeatable) &&
                (!row.predecessor || predecessor) && map == 530 && zone == row.zone;
            check(eligible == expected);
            Access a{true,verified,stage,Race::Other};
            Evidence e;
            e.bound = e.eligible = eligible;
            e.era = Era::Tbc; e.route = Route::Ordinary; e.minimum = 8;
            Reward r{row.faction,row.faction,Kind::Quest,true,false,false,250};
            auto result = Evaluate(a,r,e,{true,0.75});
            bool allowed = expected && verified && stage >= 8 && stage <= 18;
            check(result.verdict == (allowed ? Verdict::Allow : Verdict::Block));
            check(result.rate == (allowed ? 1.0 : 0.0));
        }
    }
    std::cout << checks << " repeatable quest checks passed\n";
}
