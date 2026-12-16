// Deferred DB test; no native compilation or execution approved.
// Fresh disposable ip_paid_harness, all schema files and fixture rows only.
#include "alt_leased_purchase_lifecycle.h"
#include "MySQLThreading.h"
#include "QueryResult.h"
#include "Field.h"
#include <cstdio>
#include <sstream>
#include <vector>
using namespace AltSessionHarness;
static unsigned failures=0;
static void Check(bool ok,char const* message)
{
    std::printf("%s: %s\n",ok?"PASS":"FAIL",message);
    if (!ok) ++failures;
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
    auto result=CharacterDatabase.Query("SELECT IF(({}),1,0)",sql);
    return result && result->Fetch()[0].Get<uint32>()==1;
}
static bool Execute(CharacterDatabaseTransaction tx)
{
    // Waiting on a future is only allowed in this isolated executable.
    return CharacterDatabase.AsyncCommitTransactionOnce(std::move(tx)).m_future.get();
}
static uint64_t Epoch(Owner const& o)
{
    auto result=CharacterDatabase.Query(ExactEpoch(o));
    return result?result->Fetch()[0].Get<uint64>():0;
}
static void Run(unsigned i)
{
    constexpr uint32_t epoch=1800000000;
    auto guid=1210+i;
    bool tbc=i==0, travel=i==1;
    Owner owner{guid,1,StringFormat("0000000000000000000000000000010{}",i)};
    Check(Execute(Claim(owner)),"claim fixture lease");
    auto lease=Epoch(owner);
    if (!lease) { Check(false,"missing lease epoch"); return; }
    P::Quote q{210+i,guid,1,lease,tbc?P::Service::Tbc:travel?P::Service::Travel:P::Service::Complete,
        uint8_t(tbc?7:0),uint8_t(tbc?7:travel?0:7),uint8_t(tbc||travel?0:7),
        tbc?0u:1205u,tbc?0u:1u,1,1,tbc?25000000u:travel?500000u:36225000u};
    P::Snapshot before{guid,1,40000000,tbc?127u:0u,0,0,true,"0 0 0 1 0 0 0 0 "};
    auto after=P::ExpectedAfter(q,before,epoch);
    if (!after) { Check(false,"invalid fixture expected effect"); return; }
    Check(Execute(Reserve(owner,1,q,before,epoch)),"reserve without effects");
    Check(Predicate(OwnedActive(owner,2)+" AND "+H::SnapshotPredicate(before)),"reservation preimage unchanged");
    auto stale=Apply(owner,3,q,before,epoch);
    Check(!Execute(std::move(stale)),"stale effect revision refused");
    // Inject failure AFTER journal insertion for travel; commit success for
    // TBC and bundle. Simulate lost acknowledgement by discarding success
    // flag for TBC; resolution uses database evidence, not that flag.
    bool ack=Execute(Apply(owner,2,q,before,epoch,travel));
    if (!tbc) Check(ack==!travel,"expected effect ack");
    Check(Predicate(OwnedActive(owner,travel?2:3)+" AND "+H::SnapshotPredicate(travel?before:*after)),
        "effect and lease revision atomic");
    Check(Predicate(travel?"NOT ("+ExactEffect(owner,q,2)+")":ExactEffect(owner,q,2)),
        "exact effect journal or absence");
    Check(!Execute(Release(owner,travel?2:3)),"unresolved slot prevents retirement");
    auto wrong=travel?P::Outcome::VerifiedCommit:P::Outcome::VerifiedNoEffect;
    Check(!Execute(ResolveFixture(owner,2,q,before,epoch,wrong,true)),"incorrect resolution refused");
    bool refused=false;
    try { ResolveFixture(owner,2,q,before,epoch,travel?P::Outcome::VerifiedNoEffect:P::Outcome::VerifiedCommit,false); }
    catch (std::invalid_argument const&) { refused=true; }
    Check(refused,"owner-state recovery required");
    auto right=travel?P::Outcome::VerifiedNoEffect:P::Outcome::VerifiedCommit;
    Check(Execute(ResolveFixture(owner,2,q,before,epoch,right,true)),"verified fixture resolution");
    Check(Predicate(ClearOperation(owner)+" AND "+H::SnapshotPredicate(travel?before:*after)),
        "release only after exact effects");
    Check(Predicate(StringFormat("EXISTS (SELECT 1 FROM ip_alt_resolution WHERE operation_id={} AND buyer_guid={}"
        " AND outcome={} AND write_fence={} AND write_sequence=3 AND write_token=UNHEX('{}'))",
        q.operationId,q.buyerGuid,travel?2:1,lease,owner.token)),"immutable resolution identity");
    Check(!Execute(Apply(owner,2,q,before,epoch)),"late effect cannot charge after resolution");
    Check(Predicate(H::SnapshotPredicate(travel?before:*after)),"no duplicate or delayed charge");
    Check(Execute(Release(owner,travel?3:4)),"retire resolved session");
}
static void Race()
{
    constexpr uint32_t epoch=1800000000;
    Owner owner{1213,1,"00000000000000000000000000000103"};
    Check(Execute(Claim(owner)),"race lease claim");
    auto lease=Epoch(owner);
    if (!lease) { Check(false,"race missing lease"); return; }
    P::Quote q{213,1213,1,lease,P::Service::Travel,0,0,0,1205,1,1,1,500000};
    P::Snapshot before{1213,1,40000000,0,0,0,true,"0 0 0 1 0 0 0 0 "};
    auto after=P::ExpectedAfter(q,before,epoch);
    if (!after) { Check(false,"race missing expected effect"); return; }
    Check(Execute(Reserve(owner,1,q,before,epoch)),"race reserve");
    // Two workers race for the same lease revision. The loser must roll
    // back before it can change money, entitlements or operation state.
    auto effect=CharacterDatabase.AsyncCommitTransactionOnce(Apply(owner,2,q,before,epoch));
    auto reject=CharacterDatabase.AsyncCommitTransactionOnce(
        ResolveFixture(owner,2,q,before,epoch,P::Outcome::VerifiedNoEffect,true));
    bool const effectAck=effect.m_future.get(), rejectAck=reject.m_future.get();
    Check(effectAck!=rejectAck,"one concurrent effect/rejection wins");
    bool const committed=Predicate(ExactEffect(owner,q,2)+" AND "+H::SnapshotPredicate(*after));
    bool const rejected=Predicate(ClearOperation(owner)+" AND "+H::SnapshotPredicate(before)+
        " AND EXISTS (SELECT 1 FROM ip_alt_resolution WHERE operation_id=213 AND outcome=2)");
    Check(committed!=rejected,"exclusive durable race outcome");
    if (committed && !rejected)
    {
        Check(Execute(ResolveFixture(owner,2,q,before,epoch,P::Outcome::VerifiedCommit,true)),
            "resolve winning effect");
        Check(Execute(Release(owner,4)),"retire committed race lease");
    }
    else if (rejected && !committed)
        Check(Execute(Release(owner,3)),"retire rejected race lease");
}
int main(int argc,char** argv)
{
    if (argc!=2 || !SafeConnection(argv[1])) return 2;
    MySQL::Library_Init();
    CharacterDatabase.SetConnectionInfo(argv[1],2,1);
    if (CharacterDatabase.Open() || !CharacterDatabase.PrepareStatements()) return 2;
    if (!Predicate("BINARY DATABASE()=BINARY 'ip_paid_harness'"
        " AND (SELECT COUNT(*) FROM characters WHERE guid BETWEEN 1210 AND 1213 AND account=1 AND money=40000000)=4"
        " AND NOT EXISTS (SELECT 1 FROM ip_alt_operation WHERE buyer_guid BETWEEN 1210 AND 1213)"
        " AND NOT EXISTS (SELECT 1 FROM harness_alt_lease_epoch WHERE guid BETWEEN 1210 AND 1213)"))
    { CharacterDatabase.Close(); MySQL::Library_End(); return 2; }
    for (unsigned i=0;i<3;++i) Run(i);
    Race();
    CharacterDatabase.Close(); MySQL::Library_End();
    return failures?1:0;
}
