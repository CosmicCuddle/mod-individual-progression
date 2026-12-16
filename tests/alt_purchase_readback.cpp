// Deferred test source; no native compilation authorized.
#include "../src/IndividualProgressionExpansionPurchasePreparation.h"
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

    using R=IndividualProgressionExpansionPolicy::PurchaseResult;
    Quote tbc{200,1,42,9,Service::Tbc,7,7,0,0,0,4,5,25000000};
    Snapshot db{1,42,40000000,127,0,0,true,"0 0 0 1 0 0 0 0 "};
    LiveExpansionPreimage live{1,42,40000000,127,db.expansionRaw};
    auto plan=PrepareExpansion(tbc,tbc,db,live,R::Success,123);
    assert(plan && plan->after.money==15000000 && plan->after.rewardedMarkers==127);
    assert(plan->after.expansionRaw=="1 0 0 1 25000000 123 0 0 ");
    assert(SameSnapshot(plan->before,db) && SameQuote(plan->quote,tbc));
    assert(!PrepareExpansion(tbc,tbc,db,live,R::BlockedByProgressionLimit,123));
    auto bad=tbc; ++bad.stateVersion;
    assert(!PrepareExpansion(tbc,bad,db,live,R::Success,123));
    bad=tbc; --bad.copper;
    assert(!PrepareExpansion(bad,bad,db,live,R::Success,123));
    auto changed=live; ++changed.money;
    assert(!PrepareExpansion(tbc,tbc,db,changed,R::Success,123));
    changed=live; ++changed.account;
    assert(!PrepareExpansion(tbc,tbc,db,changed,R::Success,123));
    changed=live; changed.rewardedMarkers^=StageBit(2);
    assert(!PrepareExpansion(tbc,tbc,db,changed,R::Success,123));
    changed=live; changed.canonicalReceipt="0 0 1 1 0 0 0 0 ";
    assert(!PrepareExpansion(tbc,tbc,db,changed,R::Success,123));
    assert(!PrepareExpansion(tbc,tbc,db,live,R::Success,0));
    assert(!PrepareExpansion(q,q,db,live,R::Success,123));
    Quote wrath{201,1,42,9,Service::Wrath,13,13,0,0,0,4,5,75000000};
    Snapshot wrathDb{1,42,80000000,8191,0,0,true,"1 0 0 1 25000000 123 0 0 "};
    LiveExpansionPreimage wrathLive{1,42,80000000,8191,wrathDb.expansionRaw};
    auto w=PrepareExpansion(wrath,wrath,wrathDb,wrathLive,R::Success,456);
    assert(w && w->after.money==5000000 && w->after.rewardedMarkers==8191 &&
        w->after.expansionRaw=="1 1 0 1 25000000 123 75000000 456 ");

    ExpansionSettlement proof{200,1,42,9,4,6,Outcome::VerifiedCommit,true,true,true};
    assert(CanPrepareReconciliation(*plan,proof,plan->after,live));
    auto partial=proof; partial.exactJournal=false;
    assert(!CanPrepareReconciliation(*plan,partial,plan->after,live));
    partial=proof; ++partial.sessionEpoch;
    assert(!CanPrepareReconciliation(*plan,partial,plan->after,live));
    partial=proof; ++partial.observedRevision;
    assert(!CanPrepareReconciliation(*plan,partial,plan->after,live));
    partial=proof; partial.currentOwnerAndWriterFence=false;
    assert(!CanPrepareReconciliation(*plan,partial,plan->after,live));
    assert(!CanPrepareReconciliation(*plan,proof,plan->before,live));
    auto changedPlan=*plan; ++changedPlan.after.money;
    assert(!CanPrepareReconciliation(changedPlan,proof,changedPlan.after,live));
    changed=live; changed.money=plan->after.money;
    changed.canonicalReceipt=plan->after.expansionRaw;
    assert(!CanPrepareReconciliation(*plan,proof,plan->after,changed)); // no repeat application
    namespace Ledger=IndividualProgressionReceiptPolicy;
    auto initial=DecodeMatchingReceipt(plan->before.expansionRaw,true,plan->before.expansionRaw,true);
    assert(initial && Ledger::Serialize(initial.ledger)==plan->before.expansionRaw);
    assert(!DecodeMatchingReceipt({},false,plan->before.expansionRaw,true));
    assert(!DecodeMatchingReceipt("0 0 0",true,plan->before.expansionRaw,true));
    assert(!DecodeMatchingReceipt(plan->before.expansionRaw,true,{},false));
    assert(!DecodeMatchingReceipt(plan->before.expansionRaw,true,plan->after.expansionRaw,true));
    auto later=DecodeMatchingReceipt(plan->after.expansionRaw,true,plan->after.expansionRaw,true);
    assert(later && Ledger::HasPaidReceipt(later.ledger,Ledger::Era::Tbc));
    proof.outcome=Outcome::Unknown;
    assert(!CanPrepareReconciliation(*plan,proof,plan->before,live));
    proof.outcome=Outcome::VerifiedNoEffect;
    assert(CanPrepareReconciliation(*plan,proof,plan->before,live));
    assert(!CanPrepareReconciliation(*plan,proof,plan->after,live));
}
