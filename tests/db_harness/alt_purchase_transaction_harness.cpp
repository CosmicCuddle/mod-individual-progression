// Deferred disposable integration harness. No native compilation/run approved.
#include "alt_purchase_transaction_builder.h"
#include "MySQLThreading.h"
#include <cstdio>
#include <sstream>
#include <vector>

using namespace KeyedProto;
namespace P = IndividualProgressionAltPurchase;
namespace H = AltPurchaseHarness;

static unsigned failed = 0;
static void Check(bool ok, char const* what)
{
    std::printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++failed;
}
static bool Predicate(std::string const& predicate)
{
    QueryResult r = CharacterDatabase.Query("SELECT IF(({}),1,0)", predicate);
    return r && r->Fetch()[0].Get<uint32>() == 1;
}
static bool DisposableConnection(std::string const& connection)
{
    std::istringstream in(connection);
    std::vector<std::string> fields;
    std::string field;
    while (std::getline(in,field,';')) fields.push_back(field);
    return fields.size() == 5 && fields[0] == "127.0.0.1" &&
        fields[2] == "harness" && fields[4] == "ip_paid_harness";
}
static void Run(P::Quote q, P::Snapshot before, bool tail, bool stale, bool lose)
{
    Hooks hooks;
    if (lose) hooks.loseAck = [](uint32_t, uint64_t) { return true; };
    Dispatcher d({},hooks);
    auto lease = d.BeginSession(q.buyerGuid);
    Check(lease == q.sessionEpoch,"matching fixture session lease");
    if (lease != q.sessionEpoch) return;
    constexpr uint32_t epoch = 1800000000;
    auto expected = P::ExpectedAfter(q,before,epoch);
    Check(bool(expected),"expected effect built");
    if (!expected) return;
    Outcome outcome = Outcome::Unresolved;
    bool done = false;
    auto purchaseId = std::to_string(q.operationId);
    Check(d.SubmitPurchase(q.buyerGuid,lease,purchaseId,H::BuildPurchase(q,before,epoch,tail),
        [&](Outcome o){ outcome=o; done=true; }) == Admit::Queued,"purchase queued");
    auto deadline = Clock::now() + std::chrono::seconds(20);
    while (!d.Idle() && Clock::now() < deadline)
    {
        d.Process();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    Check(done && d.Idle(),"settled dispatcher");
    if (!done || !d.Idle()) { d.Shutdown(1500); return; }
    bool const success = !tail && !stale;
    Check(outcome == (success ? Outcome::Committed : Outcome::NotCommitted),"exact dispatcher outcome");
    if (stale) before.money++;
    Check(Predicate(H::SnapshotPredicate(success ? *expected : before)),"complete effects or exact preimage");
    auto const journal = Acore::StringFormat(
        "(SELECT COUNT(*) FROM harness_purchase_journal j JOIN harness_write_log l"
        " ON l.guid=j.guid AND l.seq=j.seq AND l.fence=j.fence AND l.op=j.op"
        " WHERE j.purchase_id='{}' AND j.guid={})={}",purchaseId,q.buyerGuid,success?1:0);
    Check(Predicate(journal),"matching operation journal/log");
    Check(Predicate(Acore::StringFormat(
        "(SELECT COUNT(*) FROM harness_alt_assertion WHERE operation_id={}){}0",
        q.operationId,success?">":"=")),"assertion rows commit or roll back");
    Check(Predicate(Acore::StringFormat(
        "(SELECT COUNT(*) FROM ip_alt_active_operation WHERE buyer_guid={} AND operation_id={})=1",
        q.buyerGuid,q.operationId)),"unresolved slot retained for reconciliation");
    d.EndSession(q.buyerGuid,lease);
}
int main(int argc, char** argv)
{
    if (argc != 2 || !DisposableConnection(argv[1]))
    {
        std::fprintf(stderr,"Refuse non-local/non-harness database connection. Fresh disposable DB only.\n");
        return 2;
    }
    MySQL::Library_Init();
    CharacterDatabase.SetConnectionInfo(argv[1],2,1);
    if (CharacterDatabase.Open() || !CharacterDatabase.PrepareStatements()) return 2;
    if (!Predicate("BINARY DATABASE()=BINARY 'ip_paid_harness' AND EXISTS "
        "(SELECT 1 FROM harness_alt_assertion WHERE operation_id=200 AND phase=0 AND ok=1)"))
    {
        CharacterDatabase.Close(); MySQL::Library_End(); return 2;
    }
    for (uint32_t i=0; i<4; ++i)
    {
        bool tbc = i==3;
        P::Quote q{201+i,1201+i,1,1,tbc?P::Service::Tbc:P::Service::Complete,
            uint8_t(tbc?7:0),7,uint8_t(tbc?0:7),tbc?0u:1205u,tbc?0u:1u,1,1,
            tbc?25000000u:36225000u};
        P::Snapshot s{1201+i,1,40000000,tbc?127u:0u,0,0,true,"0 0 0 1 0 0 0 0 "};
        Run(q,s,i==1,i==2,i==3);
    }
    CharacterDatabase.Close(); MySQL::Library_End();
    return failed?1:0;
}
