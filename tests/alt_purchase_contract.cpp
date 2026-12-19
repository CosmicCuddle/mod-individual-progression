// Source-only cases; no compilation authorized.
#include "../src/IndividualProgressionAltPurchaseContract.h"
using namespace IndividualProgressionAltPurchase;
constexpr Quote Q{100,1,42,9,Service::Complete,0,7,7,2,3,4,5,36225000};
constexpr bool Cases()
{
    Operation s;
    Quote stale = Q;
    stale.referenceVersion++;
    if (Reserve(s,Q,stale,true,true,40000000)) return false;
    if (Reserve(s,Q,Q,true,false,40000000)) return false;
    if (Reserve(s,Q,Q,false,true,40000000)) return false;
    if (Reserve(s,Q,Q,true,true,36224999)) return false;
    if (!Reserve(s,Q,Q,true,true,36225000)) return false;
    if (MayReportSuccess(s)) return false;
    if (Reserve(s,Q,Q,true,true,40000000)) return false;
    Proof wrong{100,2,Outcome::VerifiedCommit,true,true,true,true,true,true};
    if (Resolve(s,wrong) || s.state != State::Pending) return false;
    Proof partial{100,1,Outcome::VerifiedCommit,true,true,true,true,false,true};
    if (Resolve(s,partial) || s.state != State::Uncertain) return false;
    if (Reserve(s,Q,Q,true,true,40000000)) return false;
    Proof unknown{100,1,Outcome::Unknown,true,true,true,true,true,true};
    if (Resolve(s,unknown) || MayReportSuccess(s)) return false;
    Proof complete{100,1,Outcome::VerifiedCommit,true,true,true,true,true,true};
    if (!Resolve(s,complete) || !MayReportSuccess(s)) return false;
    if (Resolve(s,complete)) return false;
    Operation failed;
    if (!Reserve(failed,Q,Q,true,true,40000000)) return false;
    complete.outcome = Outcome::VerifiedNoEffect;
    return Resolve(failed,complete) && failed.state == State::Rejected && !MayReportSuccess(failed);
}
static_assert(Cases());
static_assert(ValidPriceAndShape(Q));
static_assert(ValidPriceAndShape({101,1,42,9,Service::Tbc,7,7,0,0,0,4,5,25000000}));
static_assert(!ValidPriceAndShape({101,1,42,9,Service::Tbc,7,8,0,0,0,4,5,25000000}));
static_assert(!ValidPriceAndShape({101,1,42,9,Service::Tbc,7,7,0,2,3,4,5,25000000}));
static_assert(ValidPriceAndShape({102,1,42,9,Service::Wrath,13,13,0,0,0,4,5,75000000}));
static_assert(!ValidPriceAndShape({101,1,42,9,Service::Tbc,7,7,0,0,0,4,5,10000000}));
static_assert(!ValidPriceAndShape({102,1,42,9,Service::Wrath,13,13,0,0,0,4,5,30000000}));
static_assert(!ValidPriceAndShape({101,1,42,9,Service::Tbc,7,7,0,0,0,4,5,0}));
static_assert(!ValidPriceAndShape({102,1,42,9,Service::Wrath,13,13,0,0,0,4,5,74999999}));
static_assert(!ValidPriceAndShape({102,1,42,9,Service::Wrath,13,14,0,0,0,4,5,75000000}));
static_assert(ValidPriceAndShape({103,1,42,9,Service::Travel,7,7,0,2,3,4,5,500000}));
#include "../src/IndividualProgressionAltObservation.h"
#include "../src/IndividualProgressionExpansionPurchasePreparation.h"
#include <cassert>
int main()
{
    namespace O=IndividualProgressionAltObservation;
    // Final result delivery checks the exact already reconciled Player.
    Quote expansion{101,1,42,9,Service::Tbc,7,7,0,0,0,4,5,25000000};
    Snapshot before{1,42,30000000,StageBit(7),0,0,true,"0 0 0 1 0 0 0 0 "};
    auto candidate=PrepareConfirmedRelog(101,9,4,1,42,Service::Tbc,7,7,0,0,0,25000000,before,123);
    assert(candidate && candidate->quote.policyVersion==ControlledRelogPolicyRevision &&
        candidate->quote.stateVersion==4 && candidate->after.money==5000000 &&
        candidate->after.rewardedMarkers==before.rewardedMarkers);
    assert(!PrepareConfirmedRelog(101,9,4,1,43,Service::Tbc,7,7,0,0,0,25000000,before,123));
    assert(!PrepareConfirmedRelog(101,9,4,1,42,Service::Tbc,7,8,0,0,0,25000000,before,123));
    assert(!PrepareConfirmedRelog(101,101,4,1,42,Service::Tbc,7,7,0,0,0,25000000,before,123));
    assert(!PrepareConfirmedRelog(101,9,0,1,42,Service::Tbc,7,7,0,0,0,25000000,before,123));
    assert(!PrepareConfirmedRelog(101,9,4,1,42,Service::Tbc,7,7,0,0,0,24999999,before,123));
    Snapshot alt{1,42,70000000,0,0,0,true,"0 0 0 1 0 0 0 0 "};
    auto next=PrepareConfirmedRelog(102,9,5,1,42,Service::NextTier,0,1,7,2,3,1500000,alt,123);
    assert(next && next->after.money==68500000 && next->after.purchasedMarkers==StageBit(1));
    auto bundle=PrepareConfirmedRelog(103,9,6,1,42,Service::Complete,0,7,7,2,3,36225000,alt,123);
    assert(bundle && bundle->after.money==33775000 && bundle->after.purchasedMarkers==127);
    auto travel=PrepareConfirmedRelog(104,9,7,1,42,Service::Travel,0,0,6,2,3,500000,alt,123);
    assert(travel && travel->after.travelOperation==104 && travel->after.money==69500000);
    assert(!PrepareConfirmedRelog(104,9,7,1,42,Service::Travel,0,0,5,2,3,500000,alt,123));
    Snapshot late{1,42,100000000,StageBit(13),0,0,true,"1 0 0 1 25000000 123 0 0 "};
    auto wrath=PrepareConfirmedRelog(105,9,8,1,42,Service::Wrath,13,13,0,0,0,75000000,late,124);
    assert(wrath && wrath->after.money==25000000 && wrath->after.rewardedMarkers==late.rewardedMarkers);
    auto after=ExpectedAfter(expansion,before,123);
    assert(after);
    PreparedExpansion plan{expansion,before,*after,123};
    LiveExpansionPreimage live{1,42,after->money,after->rewardedMarkers,after->expansionRaw};
    assert(MatchesExpansionDelivery(plan,Outcome::VerifiedCommit,live));
    assert(!MatchesExpansionDelivery(plan,Outcome::VerifiedNoEffect,live));
    assert(!MatchesExpansionDelivery(plan,Outcome::Unknown,live));
    ++live.money;
    assert(!MatchesExpansionDelivery(plan,Outcome::VerifiedCommit,live));
    --live.money;
    live.rewardedMarkers|=StageBit(8);
    assert(!MatchesExpansionDelivery(plan,Outcome::VerifiedCommit,live));
    live={1,42,before.money,before.rewardedMarkers,before.expansionRaw};
    assert(MatchesExpansionDelivery(plan,Outcome::VerifiedNoEffect,live));
    assert(!MatchesExpansionDelivery(plan,Outcome::VerifiedCommit,live));
    assert(MatchesExpansionPreimage(before,live));
    auto bad=before;
    bad.account=43;
    assert(!MatchesExpansionPreimage(bad,live));
    bad=before; bad.purchasedMarkers=StageBit(6);
    assert(!MatchesExpansionPreimage(bad,live));
    bad=before; bad.expansionRowPresent=false;
    assert(!MatchesExpansionPreimage(bad,live));
    bad=before; bad.expansionRaw="0 0 0 0 0 0 0 0 ";
    auto invalidLive=live; invalidLive.canonicalReceipt=bad.expansionRaw;
    assert(!MatchesExpansionPreimage(bad,invalidLive));
    bad=before; ++bad.money;
    assert(!MatchesExpansionPreimage(bad,live));
    auto row=[](unsigned account,unsigned stage,unsigned id)
    {
        std::string s="1 "+std::to_string(account)+" ";
        for (unsigned i=1;i<=18;++i) s+=std::to_string(i==stage?id:0)+" ";
        return s;
    };
    auto boss=row(42,7,351019);
    auto quest=row(42,4,8743);
    assert(O::Ceiling({true,true,boss},{true,true,quest},42,72,1)==7);
    assert(!O::Ceiling({true,false,boss},{},42,64,0));
    assert(!O::Ceiling({true,true,boss},{},99,64,0));
    assert(!O::Ceiling({true,true,boss},{},42,0,0));
    assert(!O::Ceiling({},{true,true,quest},42,8,0));
    assert(!O::Ceiling({true,true,row(42,7,15990)},{},42,64,0));
    assert(!O::Ceiling({true,true,row(42,11,23863)},{},42,1024,0));
    assert(!O::Ceiling({true,true,boss+"0 "},{},42,64,0));
    assert(!O::Ceiling({false,true,{}},{},42,64,0));
    assert(O::Ceiling({},{},42,262143,15)==0);
}
