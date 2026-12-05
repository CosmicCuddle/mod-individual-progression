#include "../../src/vanillaScripts/AqualQuintessenceSave.h"
#include <cstdlib>
#include <iostream>
#include <numeric>
using namespace IPAqualQuintessence;
int main()
{
    unsigned checks=0;
    auto check=[&](bool yes){if(!yes) std::abort(); ++checks;};
    for(unsigned n=1;n<=MaxRaidMembers;++n)
    for(unsigned pattern=0;pattern<128;++pattern)
    {
        std::vector<CharacterId> roster(n);
        std::iota(roster.begin(),roster.end(),1u);
        Allowances state;
        check(state.Freeze(roster));
        for(unsigned rune=0;rune<RuneCount;++rune)
        {
            bool eternal=(pattern & (1u<<rune))!=0;
            auto before=state.Shares();
            unsigned prior=state.EternalUses();
            unsigned id=1;
            while(id<=n && !state.Remaining(id)) ++id;
            if(eternal)
            {
                check(!state.RecordEternalDouse(rune,false));
                check(state.RecordEternalDouse(rune,true));
                check(state.EternalUses()==prior+1);
                for(auto const& share:before) check(state.Remaining(share.character)==share.allowance-share.used);
            }
            else
            {
                check(id<=n);
                check(state.RecordSuccessfulDouse(id,rune,true));
                check(state.EternalUses()==prior);
            }
            check(!state.RecordEternalDouse(rune,true));
            check(!state.RecordSuccessfulDouse(1,rune,true));
            check(!PreservePhysicalCharge(true,22754,true,true,0));
            auto bytes=EncodeFrozen(state);
            check(20+7+4*((bytes.size()+2)/3)<=255);
            Allowances restored;
            std::vector<CharacterId> decoded;
            check(DecodeSave(bytes,true,decoded,restored,state.EternalUses()!=0));
            check(restored.RuneMask()==state.RuneMask() && restored.EternalUses()==state.EternalUses());
            for(auto who:roster) check(restored.Remaining(who)==state.Remaining(who));
            Allowances wrong;
            check(!DecodeSave(bytes,true,decoded,wrong,state.EternalUses()==0));
            auto corrupt=bytes;
            corrupt[3]|=0x80;
            Allowances invalid;
            check(!DecodeSave(corrupt,true,decoded,invalid,state.EternalUses()!=0));
            corrupt=bytes;
            corrupt[0]^=1;
            check(!DecodeSave(corrupt,true,decoded,invalid,state.EternalUses()!=0));
        }
        check(state.RuneMask()==127);
    }
    Allowances exhausted;
    check(exhausted.Freeze({1,2}));
    for(unsigned i=0;i<4;++i) check(exhausted.RecordSuccessfulDouse(1,i,true));
    check(!exhausted.CanDouse(1,4,true));
    check(exhausted.CanEternalDouse(4,true));
    check(exhausted.RecordEternalDouse(4,true));
    check(exhausted.Remaining(1)==0 && exhausted.Remaining(2)==3);
    std::cout<<checks<<" mixed Eternal/Aqual checks passed\n";
}
