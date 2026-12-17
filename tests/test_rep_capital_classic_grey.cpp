#include "IndividualProgressionCapitalClassicGrey.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionCapitalClassicGrey;
int main()
{
    unsigned checks = 0;
    for (auto const& row : Rows)
    {
        assert(Find(row.id,row.faction)==&row); ++checks;
        for (auto const& other : Rows)
        {
            assert((&row==&other)==(row.id==other.id && row.faction==other.faction)); ++checks;
        }
        for (unsigned bits=0; bits<16; ++bits)
        {
            assert(Matches(&row,bits&1?row.titleHash:row.titleHash+1,bits&2?row.slot:row.slot+1,
                bits&4?row.index:row.index+1,bits&8?0:100)==(bits==15)); ++checks;
        }
    }
    assert(sizeof(Rows)/sizeof(Rows[0])==282); ++checks;
    assert(TitleHash("Sharptalon's Claw")==0x748236c9u); ++checks;
    assert(TitleHash("SHARPTALON'S CLAW")==0x748236c9u); ++checks;
    assert(!Find(455,54) && !Find(455,69) && !Find(512,72) && !Find(91000,81)); ++checks;
    assert(!Matches(nullptr,0,0,0,0)); ++checks;
    std::cout << checks << " assertions passed\n";
}
