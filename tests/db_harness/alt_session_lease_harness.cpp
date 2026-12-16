// Deferred real DB test source. Fresh disposable ip_paid_harness only.
// Apply historical fixture, alt_purchase_schema_candidate.sql and
// alt_purchase_assertions.sql, alt_purchase_fixtures.sql, alt_session_lease_schema.sql
// and alt_session_lease_fixtures.sql before running. No compile/run authorized.
#include "alt_session_purchase_reservation.h"
#include "MySQLThreading.h"
#include "QueryResult.h"
#include "Field.h"
#include <chrono>
#include <cstdio>
#include <sstream>
#include <vector>
using namespace AltSessionHarness;
static unsigned failures = 0;
static void Check(bool pass,char const* message)
{
    std::printf("%s: %s\n",pass?"PASS":"FAIL",message);
    if (!pass) ++failures;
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
    auto result = CharacterDatabase.Query("SELECT IF(({}),1,0)",sql);
    return result && result->Fetch()[0].Get<uint32>()==1;
}
static bool Execute(CharacterDatabaseTransaction tx)
{
    auto result = CharacterDatabase.AsyncCommitTransactionOnce(std::move(tx));
    // Test harness only: synchronous wait outside world/game threads.
    return result.m_future.get();
}
static std::uint64_t Epoch(Owner const& o)
{
    auto result = CharacterDatabase.Query(ExactEpoch(o));
    return result ? result->Fetch()[0].Get<uint64>() : 0;
}
int main(int argc,char** argv)
{
    if (argc!=2 || !SafeConnection(argv[1])) return 2;
    MySQL::Library_Init();
    CharacterDatabase.SetConnectionInfo(argv[1],2,1);
    if (CharacterDatabase.Open() || !CharacterDatabase.PrepareStatements()) return 2;
    // Dedicated fixture identities 1205 and 1204 are in alt_purchase_fixtures.
    // 1204 has an unresolved purchase; 1205 has no purchase or lease.
    if (!Predicate("BINARY DATABASE()=BINARY 'ip_paid_harness'"
        " AND EXISTS (SELECT 1 FROM characters WHERE guid=1205 AND account=1)"
        " AND EXISTS (SELECT 1 FROM ip_alt_active_operation WHERE buyer_guid=1204)"
        " AND EXISTS (SELECT 1 FROM characters WHERE guid=1206 AND account=1 AND money=40000000)"
        " AND NOT EXISTS (SELECT 1 FROM harness_alt_lease_epoch)"))
    { CharacterDatabase.Close(); MySQL::Library_End(); return 2; }
    Owner a{1205,1,"00000000000000000000000000000001"};
    Owner b{1205,1,"00000000000000000000000000000002"};
    Owner pending{1204,1,"00000000000000000000000000000003"};
    Owner foreign{1205,2,"00000000000000000000000000000004"};
    Check(!Execute(Claim(foreign)) && !Epoch(foreign),"wrong account refused");
    Check(!Execute(Claim(pending)) && !Epoch(pending),"unresolved slot blocks admission");
    auto first = CharacterDatabase.AsyncCommitTransactionOnce(Claim(a));
    auto second = CharacterDatabase.AsyncCommitTransactionOnce(Claim(b));
    bool const wonA = first.m_future.get(), wonB = second.m_future.get();
    Check(wonA != wonB,"exactly one competing claim acknowledged");
    auto const& winner = wonA ? a : b;
    auto const& loser = wonA ? b : a;
    auto const epoch = Epoch(winner);
    Check(epoch && Predicate(OwnedActive(winner,1)) && !Epoch(loser),"one durable owner");
    Check(!Execute(Release(winner,2)) && Predicate(OwnedActive(winner,1)),"stale revision refused");
    Check(Execute(Release(winner,1)),"valid retirement acknowledgement");
    Check(Predicate(StringFormat("EXISTS (SELECT 1 FROM harness_alt_lease_release WHERE epoch={} AND guid=1205 AND account_id=1 AND final_revision=1)",epoch)),"durable retirement record");
    Owner next{1205,1,"00000000000000000000000000000005"};
    Check(Execute(Claim(next)) && Epoch(next)>epoch && Predicate(OwnedActive(next,1)),"new durable epoch");
    Check(!Execute(Release(winner,1)) && Predicate(OwnedActive(next,1)),"old lease cannot retire new session");
    Check(Execute(Release(next,1)),"retire second session");
    Check(Predicate("NOT EXISTS (SELECT 1 FROM harness_alt_lease_active)"),"no active lease remains");
    Owner buyer{1206,1,"00000000000000000000000000000006"};
    Check(Execute(Claim(buyer)),"purchase buyer claims durable lease");
    auto const buyerEpoch=Epoch(buyer);
    P::Quote quote{206,1206,1,buyerEpoch,P::Service::Tbc,7,7,0,0,0,1,1,25000000};
    P::Snapshot before{1206,1,40000000,127,0,0,true,"0 0 0 1 0 0 0 0 "};
    if (buyerEpoch)
    {
        auto stale=quote; stale.sessionEpoch++;
        Check(!Execute(Reserve(buyer,1,stale,before,1800000000)) &&
            Predicate(OwnedActive(buyer,1)),"wrong epoch cannot reserve");
        Check(Execute(Reserve(buyer,1,quote,before,1800000000)),"reserve exact operation");
        Check(Predicate(OwnedActive(buyer,2)) &&
            Predicate(H::ReservationPredicate(quote,before,1800000000)) &&
            Predicate(H::SnapshotPredicate(before)),"reservation durable without debit or grant");
        auto overlap=quote; overlap.operationId++;
        Check(!Execute(Reserve(buyer,2,overlap,before,1800000000)) &&
            Predicate(OwnedActive(buyer,2)),"overlapping operation refused with revision unchanged");
        Check(!Execute(Release(buyer,2)) && Predicate(OwnedActive(buyer,2)),
            "unresolved reservation prevents lease retirement");
        Owner reconnect{1206,1,"00000000000000000000000000000007"};
        Check(!Execute(Claim(reconnect)) && !Epoch(reconnect),"unresolved purchase blocks reconnect");
        // Deliberately retain the reservation and lease for future recovery.
        // No synthetic resolution or deletion of a pending operation.
    } else Check(false,"buyer epoch unavailable");
    CharacterDatabase.Close(); MySQL::Library_End();
    return failures ? 1 : 0;
}
