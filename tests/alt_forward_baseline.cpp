#include "../src/IndividualProgressionForwardBaseline.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionForwardBaseline;

// Exact independent fixture encoder following the pinned commissioning
// byte layout; the production candidate writer is tested by DEV-01.
static std::string Fixture(Baseline const& b)
{
    std::string out="IPB1";
    auto put=[&](U32 n,unsigned count)
    { for (;count;--count) out.push_back(static_cast<char>((n>>(8*(count-1)))&255u)); };
    put(b.guid,4); put(b.account,4); put(b.money,4);
    put(b.race,1); put(b.playerClass,1); put(b.level,1);
    for (auto state:b.rewards) put(state,1);
    put(static_cast<U32>(b.receipt.size()),2); out+=b.receipt; put(0,1);
    return out;
}
int main()
{
    Baseline b;
    b.guid=0x01020304; b.account=0x10203040; b.money=0xffffffff;
    b.race=1; b.playerClass=8; b.level=60;
    b.rewards[0]=2; b.rewards[6]=2; b.rewards[18]=1;
    b.receipt="1 0 1 1 12345 123 0 0 ";
    auto bytes=Fixture(b);
    auto decoded=Decode(bytes,1,b.guid,b.account);
    assert(decoded && decoded->guid==b.guid && decoded->account==b.account && decoded->money==b.money);
    assert(decoded->race==1 && decoded->playerClass==8 && decoded->level==60);
    assert(decoded->rewards==b.rewards && decoded->receipt==b.receipt);
    assert(Fixture(*decoded)==bytes);
    assert(!NoPriorTrackedReward(*decoded,8743));
    assert(NoPriorTrackedReward(*decoded,108743));
    assert(NoPriorTrackedReward(*decoded,108744));
    assert(!NoPriorTrackedReward(*decoded,66007) && !NoPriorTrackedReward(*decoded,999999));
    assert(!Decode(bytes,2,b.guid,b.account));
    assert(!Decode(bytes,1,b.guid+1,b.account));
    assert(!Decode(bytes,1,b.guid,b.account+1));
    for (std::size_t size=0;size<bytes.size();++size)
        assert(!Decode(std::string_view(bytes).substr(0,size),1,b.guid,b.account));
    auto bad=bytes; bad.push_back(0); assert(!Decode(bad,1,b.guid,b.account));
    bad=bytes; bad[3]='2'; assert(!Decode(bad,1,b.guid,b.account));
    bad=bytes; bad.back()=1; assert(!Decode(bad,1,b.guid,b.account));
    bad=bytes; bad[19]=3; assert(!Decode(bad,1,b.guid,b.account));
    bad=bytes; bad[16]=0; assert(!Decode(bad,1,b.guid,b.account));
    bad=bytes; bad[41]=1; assert(!Decode(bad,1,b.guid,b.account));
    for (auto receipt:{"", "0 0 0 1 0 0 0 0", "0 0 0 2 0 0 0 0 ", "1 0 0 1 0 0 0 0 ", "00 0 0 1 0 0 0 0 "})
    {
        auto wrong=b; wrong.receipt=receipt;
        assert(!Decode(Fixture(wrong),1,b.guid,b.account));
    }
    auto changed=b; changed.rewards[20]=2;
    decoded=Decode(Fixture(changed),1,b.guid,b.account);
    assert(decoded && !NoPriorTrackedReward(*decoded,108744));
    std::cout << "IPB1 exact historical baseline decoder: PASS\n";
}
