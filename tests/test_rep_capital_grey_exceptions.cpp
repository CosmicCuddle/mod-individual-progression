#include "IndividualProgressionCapitalGreyExceptions.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionCapitalGreyExceptions;
int main()
{
    unsigned checks=0;
    for (auto const& r: Rows)
    {
        std::array<Reward,5> a{}; a[0]=r.reward;
        auto match=[&](auto id,auto title,auto level,auto sort,auto faction,auto rewards){ return Matches(id,title,level,sort,faction,rewards); };
        assert(match(r.id,r.title,r.level,r.sort,r.reward.faction,a)); ++checks;
        for (auto const& other: Rows)
        { assert(match(other.id,r.title,r.level,r.sort,r.reward.faction,a)==(r.id==other.id)); ++checks; }
        assert(!match(r.id,"Wrong title",r.level,r.sort,r.reward.faction,a)); ++checks;
        assert(!match(r.id,r.title,r.level+1,r.sort,r.reward.faction,a)); ++checks;
        assert(!match(r.id,r.title,r.level,r.sort+1,r.reward.faction,a)); ++checks;
        assert(!match(r.id,r.title,r.level,r.sort,911u,a)); ++checks;
        for (unsigned i=0;i<5;++i)
            for (unsigned field=0;field<3;++field)
            {
                auto b=a;
                if(field==0) ++b[i].faction;
                if(field==1) ++b[i].index;
                if(field==2) ++b[i].overrideValue;
                assert(!match(r.id,r.title,r.level,r.sort,r.reward.faction,b)); ++checks;
            }
    }
    assert(sizeof(Rows)/sizeof(Rows[0])==13); ++checks;
    std::cout<<checks<<" assertions passed\n";
}
