// Deferred test source; no native compilation authorized.
#include "../src/IndividualProgressionAltPurchaseReadback.h"
#include <cassert>
using namespace IndividualProgressionAltPurchase;
int main()
{
    Quote q{100,1,42,9,Service::Complete,0,7,7,2,3,4,5,36225000};
    Snapshot before{1,42,40000000,0,0,0,true,"0 0 0 1 0 0 0 0 "};
    auto expected = ExpectedAfter(q,before,123);
    assert(expected && expected->money == 3775000);
    assert(expected->rewardedMarkers == 127 && expected->purchasedMarkers == 127);
    assert(MatchesCommittedEffects(q,before,*expected,123));
    auto observed = *expected;
    observed.rewardedMarkers &= ~StageBit(3);
    assert(!MatchesCommittedEffects(q,before,observed,123));
    observed = *expected; observed.purchasedMarkers &= ~StageBit(7);
    assert(!MatchesCommittedEffects(q,before,observed,123));
    observed = *expected; observed.money++;
    assert(!MatchesCommittedEffects(q,before,observed,123));
    observed = *expected; observed.guid++;
    assert(!MatchesCommittedEffects(q,before,observed,123));
    observed = *expected; observed.travelOperation = 999;
    assert(!MatchesCommittedEffects(q,before,observed,123));
    q = {101,1,42,9,Service::Tbc,7,7,0,0,0,4,5,25000000};
    before.rewardedMarkers = before.purchasedMarkers = 127;
    expected = ExpectedAfter(q,before,123);
    assert(expected && expected->rewardedMarkers == 127);
    assert(expected->expansionRaw == "1 0 0 1 25000000 123 0 0 ");
    observed = *expected; observed.rewardedMarkers |= StageBit(8);
    assert(!MatchesCommittedEffects(q,before,observed,123));
    before.expansionRaw = "1 0 0 1 25000000 123 0 0 ";
    assert(!ExpectedAfter(q,before,123));
    before.expansionRowPresent = false; before.expansionRaw.clear();
    assert(!ExpectedAfter(q,before,123));
    q = {102,1,42,9,Service::Travel,7,7,0,2,3,4,5,500000};
    expected = ExpectedAfter(q,before,123);
    assert(expected && expected->travelOperation == 102 && expected->rewardedMarkers == 127);
    before.travelOperation = 999;
    assert(!ExpectedAfter(q,before,123));
}
