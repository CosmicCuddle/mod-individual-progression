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
static_assert(!ValidPriceAndShape({102,1,42,9,Service::Wrath,13,14,0,0,0,4,5,75000000}));
static_assert(ValidPriceAndShape({103,1,42,9,Service::Travel,7,7,0,2,3,4,5,500000}));
int main() {}
