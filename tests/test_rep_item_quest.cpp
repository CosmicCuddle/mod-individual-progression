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
    for (auto const& row : Quest::ItemRows)
    {
        check(Quest::Find(row.id,row.faction) == &row);
        check(row.item && row.itemCount && row.turnInCreature);
        for (unsigned slot = 0; slot < 6; ++slot)
        {
            Id item = slot == 0 ? row.item : slot == 1 ? row.secondItem : 0u;
            Id count = slot == 0 ? row.itemCount : slot == 1 ? row.secondItemCount : 0u;
            check(Quest::MatchesItemSlot(row,slot,item,count));
            check(!Quest::MatchesItemSlot(row,slot,item+1,count));
            check(!Quest::MatchesItemSlot(row,slot,item,count+1));
            if (item)
            {
                check(!Quest::MatchesItemSlot(row,slot,0,0));
                check(!Quest::MatchesItemSlot(row,slot,item,count-1));
            }
        }
        check(!Quest::MatchesItemSlot(row,6,0,0));
        for (Id map : {530u,0u})
        for (Id zone : {row.zone,0u})
        for (Id level : {row.minLevel-1,row.minLevel,80u})
        for (Id race : {1u,2u,0u})
        for (Id team : {946u,947u,0u})
        for (bool complete : {false,true})
        for (bool logged : {false,true})
        for (bool present : {false,true})
        for (Id giver : {row.turnInCreature,0u,16850u})
        {
            bool expected = map == 530 && zone == row.zone && level >= row.minLevel && race != 0 &&
                (!row.raceMask || (race & row.raceMask)) && (team == 946 || team == 947) &&
                ((row.faction != 946 && row.faction != 947) || team == row.faction) && complete && logged && present && giver == row.turnInCreature;
            check(Quest::MatchesRecipient(row,map,zone,level,race,team,complete,logged,{},present,giver) == expected);
        }
        for (unsigned stage = 0; stage <= 19; ++stage)
        for (bool verified : {false,true})
        for (bool present : {false,true})
        {
            Access a{true,verified,stage,Race::Other};
            Evidence e;
            e.bound = e.eligible = Quest::MatchesRecipient(row,530,row.zone,80,row.raceMask ? row.raceMask : 1u,
                row.faction == 947 ? 947u : 946u,true,true,{},present,row.turnInCreature);
            e.era = Era::Tbc; e.route = Route::Ordinary; e.minimum = 8;
            Reward r{row.faction,row.faction,Kind::Quest,true,false,false,250};
            auto result = Evaluate(a,r,e,{true,0.75});
            bool expected = verified && present && stage >= 8 && stage <= 18;
            check(result.verdict == (expected ? Verdict::Allow : Verdict::Block));
            check(result.rate == (expected ? 1.0 : 0.0));
        }
    }
    check(Quest::Rows.size() == 13 && Quest::ItemRows.size() == 9);
    std::cout << checks << " item quest checks passed\n";
}
