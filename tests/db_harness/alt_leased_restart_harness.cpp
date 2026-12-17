// Deferred two-process fixture; no native build or DB execution approved.
// Run seed / resolve-only / retire-only / resume as separate processes,
// or seed / recover for the original two-process scenario.
// Previous seed must have exited and no other process may own the fixtures.
// This tests durable readback, not a real crash, network loss or live takeover.
#include "alt_resolved_restart_readback.h"
#include "alt_cancelled_restart_readback.h"
#include "MySQLThreading.h"
#include <cstdio>
#include <sstream>
#include <vector>

using namespace AltSessionHarness;
static unsigned failures=0;
static bool Check(bool ok,char const* text)
{
    std::printf("%s: %s\n",ok?"PASS":"FAIL",text);
    if (!ok) ++failures;
    return ok;
}
static bool SafeConnection(std::string const& connection)
{
    std::istringstream in(connection);
    std::vector<std::string> fields;
    std::string field;
    while (std::getline(in,field,';')) fields.push_back(field);
    return fields.size()==5 && fields[0]=="127.0.0.1" &&
        fields[2]=="harness" && fields[4]=="ip_paid_harness";
}
static bool Predicate(std::string const& sql)
{
    auto r=CharacterDatabase.Query("SELECT IF(({}),1,0)",sql);
    return r && r->Fetch()[0].Get<uint32>()==1;
}
static bool Execute(CharacterDatabaseTransaction tx)
{
    // Blocking future only in the disposable executable.
    return CharacterDatabase.AsyncCommitTransactionOnce(std::move(tx)).m_future.get();
}
static void Seed(std::uint32_t guid,bool commit)
{
    constexpr uint32_t epoch=1800000000;
    Owner owner{guid,1,commit?"00000000000000000000000000000114":guid==1216?"00000000000000000000000000000116":"00000000000000000000000000000115"};
    if (!Check(Execute(Claim(owner)),"seed lease claim")) return;
    auto r=CharacterDatabase.Query(ExactEpoch(owner));
    auto lease=r?r->Fetch()[0].Get<uint64>():0;
    if (!Check(lease!=0,"seed durable epoch")) return;
    P::Quote q{guid-1000u,guid,1,lease,P::Service::Travel,0,0,0,1205,1,1,1,500000};
    P::Snapshot before{guid,1,40000000,0,0,0,true,"0 0 0 1 0 0 0 0 "};
    if (!Check(Execute(Reserve(owner,1,q,before,epoch)),"seed durable reservation")) return;
    if (commit)
    {
        // Discard acknowledgement; confirm only via durable observation.
        (void)Execute(Apply(owner,2,q,before,epoch));
    }
    if (guid==1216)
    {
        if (!Check(Execute(FenceRejectedFixture(owner,2,q,before,epoch)),"seed fenced rejection with retained active slot")) return;
        auto fenced=ReadFencedRejection(guid);
        Check(fenced && !ReadPending(guid) && !ReadResolved(guid,q.operationId),
            "retained rejection is neither pending effect nor released resolution");
        return;
    }
    auto pending=ReadPending(guid);
    Check(pending && pending->reservedRevision==2 &&
        ObservePending(*pending)==(commit?P::Outcome::VerifiedCommit:P::Outcome::VerifiedNoEffect),
        "seed leaves expected unresolved durable outcome");
    // Deliberately do not resolve or retire. No in-memory record survives
    // process exit. The next invocation must recover from database records.
}
static void Recover(std::uint32_t guid,bool commit,bool stopAfterResolution)
{
    auto pending=guid==1216?ReadFencedRejection(guid):ReadPending(guid);
    if (!Check(bool(pending),"read immutable pending operation after seed exit")) return;
    auto const& p=*pending;
    auto outcome=guid==1216?P::Outcome::VerifiedNoEffect:ObservePending(p);
    if (!Check(outcome==(commit?P::Outcome::VerifiedCommit:P::Outcome::VerifiedNoEffect),
        "readback identifies committed or never-submitted effect")) return;
    auto altered=p;
    altered.reservedRevision++;
    Check(ObservePending(altered)==P::Outcome::Unknown,"altered original fence fails closed");

    // Simulated memory proof: no online character exists in this fixture.
    // Production must independently prove old owner gone and reconcile
    // the actual Player state; this executable cannot establish that.
    auto after=P::ExpectedAfter(p.quote,p.before,p.purchaseEpoch);
    if (!after) { Check(false,"missing expected effects"); return; }
    if (guid==1216)
    {
        Check(!ReadResolved(guid,p.quote.operationId) && !Execute(Release(p.owner,p.activeRevision)),
            "retained rejection refuses retirement before slot release");
        Check(!Execute(Apply(p.owner,p.reservedRevision,p.quote,p.before,p.purchaseEpoch)),
            "old debit remains fenced after process exit");
        bool refused=false;
        try { (void)ReleaseRejectedFixture(p.owner,p.reservedRevision,p.quote,p.before,false); }
        catch (std::invalid_argument const&) { refused=true; }
        Check(refused,"retained slot requires recovery proof before release");
        if (!Check(Execute(ReleaseRejectedFixture(p.owner,p.reservedRevision,p.quote,p.before,true)),
            "recover fenced rejection and release exact retained slot")) return;
    }
    else if (!Check(Execute(ResolveFixture(p.owner,p.reservedRevision,p.quote,p.before,
        p.purchaseEpoch,outcome,true)),"resolve under exact persisted fence")) return;
    auto resolved=ReadResolved(guid,p.quote.operationId);
    if (!Check(resolved && !resolved->retired && ObserveResolved(*resolved),
        "positive resolved evidence after resolution")) return;
    Check(Predicate(H::SnapshotPredicate(commit?*after:p.before)),"correct money and ownership after recovery");
    Check(!Execute(Apply(p.owner,p.reservedRevision,p.quote,p.before,p.purchaseEpoch)),
        "delayed old effect cannot apply after recovery");
    if (stopAfterResolution) return;
    auto finalRevision=resolved->finalRevision;
    Check(Execute(RetireResolved(*resolved)),"retire recovered old session");
    auto retired=ReadResolved(guid,p.quote.operationId);
    if (!Check(retired && retired->retired && ObserveResolved(*retired),"positive retirement evidence")) return;
    Owner next{guid,1,commit?"00000000000000000000000000000214":guid==1216?"00000000000000000000000000000216":"00000000000000000000000000000215"};
    if (!Check(Execute(Claim(next)),"fresh session admitted")) return;
    auto r=CharacterDatabase.Query(ExactEpoch(next));
    Check(r && r->Fetch()[0].Get<uint64>()>p.quote.sessionEpoch,"new epoch never reuses old epoch");
    Check(!Execute(Release(p.owner,finalRevision)) && Predicate(OwnedActive(next,1)),
        "old session cannot retire replacement");
    Check(Execute(Release(next,1)),"retire replacement fixture session");
}
static void ResumeRetirement(std::uint32_t guid,bool commit,bool stopAfterRetirement)
{
    auto operation=guid-1000u;
    auto resolved=ReadResolved(guid,operation);
    if (!Check(resolved && ObserveResolved(*resolved) &&
        resolved->outcome==(commit?P::Outcome::VerifiedCommit:P::Outcome::VerifiedNoEffect),
        "restore resolved evidence after process exit")) return;
    auto p=resolved->purchase;
    auto altered=*resolved;
    altered.finalRevision++;
    Check(!ObserveResolved(altered),"altered retirement revision refused");
    if (!resolved->retired)
    {
        // Ignore ack; only durable release record proves retirement.
        (void)Execute(RetireResolved(*resolved));
        resolved=ReadResolved(guid,operation);
        if (!Check(resolved && resolved->retired && ObserveResolved(*resolved),
            "verify retirement from DB, not acknowledgement")) return;
    }
    if (stopAfterRetirement) return;
    Owner next{guid,1,commit?"00000000000000000000000000000214":guid==1216?"00000000000000000000000000000216":"00000000000000000000000000000215"};
    (void)Execute(Claim(next));
    if (!Check(Predicate(OwnedActive(next,1)),"fresh claim positively verified")) return;
    Check(!ReadResolved(guid,operation),"old resolved evidence unavailable under new owner");
    Check(!Execute(Release(p.owner,resolved->finalRevision)) && Predicate(OwnedActive(next,1)),
        "stale retirement cannot delete new owner");
    Check(!Execute(Apply(p.owner,p.reservedRevision,p.quote,p.before,p.purchaseEpoch)),
        "stale effect cannot charge replacement");
    Check(Execute(Release(next,1)),"retire replacement fixture session");
}
static void CancelledRestart(std::string const& mode)
{
    constexpr uint32_t guid=1217, epoch=1800000000;
    constexpr uint64_t operation=217;
    Owner owner{guid,1,"00000000000000000000000000000117"};
    if (mode=="seed")
    {
        if (!Check(Execute(Claim(owner)),"seed cancellation lease")) return;
        auto row=CharacterDatabase.Query(ExactEpoch(owner));
        auto lease=row?row->Fetch()[0].Get<uint64>():0;
        if (!Check(lease!=0,"seed cancellation epoch")) return;
        P::Quote q{operation,guid,1,lease,P::Service::Travel,0,0,0,1205,1,1,1,500000};
        P::Snapshot before{guid,1,40000000,0,0,0,true,"0 0 0 1 0 0 0 0 "};
        if (!Check(Execute(CancelUnreservedFixture(owner,1,q,before,epoch)),"seed durable cancellation")) return;
        auto record=ReadCancelled(guid,operation);
        Check(record && !record->retired && P::SameSnapshot(record->before,before),"cancelled preimage stored independently of process");
        return;
    }
    auto record=ReadCancelled(guid,operation);
    if (!Check(bool(record),"recover exact cancellation after process exit")) return;
    auto r=*record;
    P::Quote q{operation,guid,1,r.lease,P::Service::Travel,0,0,0,1205,1,1,1,500000};
    auto altered=r; ++altered.before.money;
    Check(!ObserveCancelled(altered),"altered cancelled preimage rejected");
    Check(!Execute(Reserve(r.owner,r.originalRevision,q,r.before,epoch)) &&
        !Execute(Reserve(r.owner,r.originalRevision+1,q,r.before,epoch)),
        "cancelled reservation cannot replay after restart");
    if (mode=="resolve-only") return;
    if (!r.retired)
    {
        bool refused=false;
        try { (void)RetireCancelled(r,false); } catch (std::invalid_argument const&) { refused=true; }
        Check(refused,"cancelled retirement requires external drain proof");
        Check(!Execute(RetireCancelled(altered,true)),"wrong cancellation preimage cannot retire owner");
        (void)Execute(RetireCancelled(r,true));
        record=ReadCancelled(guid,operation);
        if (!Check(record && record->retired,"positive cancelled retirement evidence")) return;
        r=*record;
    }
    if (mode=="retire-only") return;
    Owner next{guid,1,"00000000000000000000000000000217"};
    if (!Check(Execute(Claim(next)),"new owner admitted after cancellation retirement")) return;
    Check(!ReadCancelled(guid,operation),"old cancellation evidence cannot authorize new owner");
    auto row=CharacterDatabase.Query(ExactEpoch(next));
    auto newEpoch=row?row->Fetch()[0].Get<uint64>():0;
    q.sessionEpoch=newEpoch;
    Check(newEpoch>r.lease && !Execute(Reserve(next,1,q,r.before,epoch)) &&
        Predicate(OwnedActive(next,1)+" AND "+H::SnapshotPredicate(r.before)),
        "cancelled operation ID blocked even under new session");
    Check(!Execute(Release(r.owner,r.originalRevision+1)) && Execute(Release(next,1)),
        "old cancellation cannot retire successor");
}

int main(int argc,char** argv)
{
    if (argc!=3 || !SafeConnection(argv[1])) return 2;
    std::string mode=argv[2];
    if (mode!="seed" && mode!="recover" && mode!="resolve-only" && mode!="retire-only" && mode!="resume") return 2;
    MySQL::Library_Init();
    CharacterDatabase.SetConnectionInfo(argv[1],2,1);
    if (CharacterDatabase.Open() || !CharacterDatabase.PrepareStatements()) return 2;
    bool safe=Predicate("BINARY DATABASE()=BINARY 'ip_paid_harness'"
        " AND (SELECT COUNT(*) FROM characters WHERE guid IN (1214,1215,1216,1217) AND account=1)=4");
    if (safe && mode=="seed")
        safe=Predicate("NOT EXISTS (SELECT 1 FROM harness_alt_lease_epoch WHERE guid IN (1214,1215,1216,1217))"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_operation WHERE buyer_guid IN (1214,1215,1216,1217))"
            " AND (SELECT COUNT(*) FROM characters WHERE guid IN (1214,1215,1216,1217) AND money=40000000)=4");
    if (safe && (mode=="recover" || mode=="resolve-only"))
        safe=Predicate("(SELECT COUNT(*) FROM ip_alt_active_operation WHERE buyer_guid IN (1214,1215,1216))=3");
    if (safe)
    {
        if (mode=="seed") { Seed(1214,true); Seed(1215,false); Seed(1216,false); }
        else if (mode=="recover" || mode=="resolve-only")
        { Recover(1214,true,mode=="resolve-only"); Recover(1215,false,mode=="resolve-only"); Recover(1216,false,mode=="resolve-only"); }
        else { ResumeRetirement(1214,true,mode=="retire-only"); ResumeRetirement(1215,false,mode=="retire-only"); ResumeRetirement(1216,false,mode=="retire-only"); }
    }
    if (safe) CancelledRestart(mode);
    CharacterDatabase.Close(); MySQL::Library_End();
    return !safe?2:failures?1:0;
}
