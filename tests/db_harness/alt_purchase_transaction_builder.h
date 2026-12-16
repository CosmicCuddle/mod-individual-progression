// DISPOSABLE HARNESS ONLY. Never include in a worldserver/module build.
// Caller must use the historical keyed dispatcher on an exclusively owned
// throwaway DB, with the separately persisted operation + active reservation.
// No production session admission or writer coverage is provided here.
#pragma once

#include "keyed_dispatcher_prototype.h"
#include "IndividualProgressionAltPurchaseReadback.h"
#include <stdexcept>
#include <string>

namespace AltPurchaseHarness
{
    namespace P = IndividualProgressionAltPurchase;
    using Acore::StringFormat;

    // Numeric fields and hexadecimal bytes only; no interpolation of
    // external text into SQL. A NULL database value is not an empty receipt.
    inline std::string Hex(std::string const& data)
    {
        static constexpr char digits[] = "0123456789ABCDEF";
        std::string result;
        for (unsigned char c : data)
        {
            result += digits[c >> 4];
            result += digits[c & 15];
        }
        return result;
    }

    inline std::string SnapshotPredicate(P::Snapshot const& s)
    {
        auto const receipt = s.expansionRowPresent
            ? StringFormat("(SELECT COUNT(*) FROM character_settings WHERE guid={} AND source='ip_paid_expansion' AND HEX(data)='{}')=1",
                s.guid, Hex(s.expansionRaw))
            : StringFormat("(SELECT COUNT(*) FROM character_settings WHERE guid={} AND source='ip_paid_expansion')=0", s.guid);
        auto const travel = s.travelOperation
            ? StringFormat("(SELECT COUNT(*) FROM ip_alt_travel WHERE buyer_guid={} AND operation_id={} AND version=1)=1", s.guid, s.travelOperation)
            : StringFormat("(SELECT COUNT(*) FROM ip_alt_travel WHERE buyer_guid={})=0", s.guid);
        return StringFormat(
            "(SELECT COUNT(*) FROM characters WHERE guid={} AND account={} AND money={})=1"
            " AND (SELECT COALESCE(BIT_OR(CAST(1 AS UNSIGNED) << (quest-66001)),0)"
            " FROM character_queststatus_rewarded WHERE guid={} AND quest BETWEEN 66001 AND 66018)={}"
            " AND NOT EXISTS (SELECT 1 FROM character_queststatus_rewarded WHERE guid={} AND quest BETWEEN 66001 AND 66018 AND active<>1)"
            " AND (SELECT COALESCE(BIT_OR(CAST(1 AS UNSIGNED) << (stage-1)),0)"
            " FROM ip_alt_purchased_milestone WHERE buyer_guid={})={}"
            " AND {} AND {}",
            s.guid, s.account, s.money, s.guid, s.rewardedMarkers, s.guid,
            s.guid, s.purchasedMarkers, receipt, travel);
    }

    inline std::string ReservationPredicate(P::Quote const& q, P::Snapshot const& before, std::uint32_t epoch)
    {
        auto const receipt = before.expansionRowPresent
            ? StringFormat("HEX(o.before_expansion_raw)='{}'", Hex(before.expansionRaw))
            : std::string("o.before_expansion_raw IS NULL");
        return StringFormat(
            "EXISTS (SELECT 1 FROM ip_alt_operation o JOIN ip_alt_active_operation a"
            " ON a.buyer_guid=o.buyer_guid AND a.operation_id=o.operation_id"
            " WHERE o.operation_id={} AND o.buyer_guid={} AND o.buyer_account={}"
            " AND o.session_epoch={} AND o.service={} AND o.start_stage={} AND o.target_stage={}"
            " AND o.ceiling_stage={} AND o.reference_guid={} AND o.reference_revision={}"
            " AND o.state_revision={} AND o.policy_revision={} AND o.charge_copper={}"
            " AND o.before_money={} AND o.before_rewarded_mask={} AND o.before_purchased_mask={}"
            " AND o.before_travel_operation={} AND o.purchase_epoch={} AND {})"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_resolution WHERE operation_id={})",
            q.operationId,q.buyerGuid,q.account,q.sessionEpoch,static_cast<unsigned>(q.service),
            static_cast<unsigned>(q.start),static_cast<unsigned>(q.target),static_cast<unsigned>(q.ceiling),
            q.referenceGuid,q.referenceVersion,q.stateVersion,q.policyVersion,q.copper,
            before.money,before.rewardedMarkers,before.purchasedMarkers,before.travelOperation,epoch,receipt,q.operationId);
    }

    inline void AssertInTransaction(CharacterDatabaseTransaction& trans,
        std::uint64_t op, unsigned phase, std::string const& predicate)
    {
        // CHECK failure aborts the real Core transaction; never silently
        // accept a zero-row conditional UPDATE as successful payment.
        trans->Append(StringFormat(
            "INSERT INTO harness_alt_assertion(operation_id,phase,ok)"
            " VALUES ({},{},IF(BINARY DATABASE()=BINARY 'ip_paid_harness' AND ({}),1,0))",
            op,phase,predicate));
    }

    inline KeyedProto::Builder BuildPurchase(P::Quote q, P::Snapshot before,
        std::uint32_t epoch, bool injectTailFailure = false)
    {
        auto expected = P::ExpectedAfter(q,before,epoch);
        if (!expected || !epoch)
            throw std::invalid_argument("invalid disposable purchase plan");

        return [q,before,after=*expected,epoch,injectTailFailure](CharacterDatabaseTransaction& trans)
        {
            // Prototype writes its CAS marker and journal in this same
            // transaction. The fixture pre-reservation is separate.
            AssertInTransaction(trans,q.operationId,1,
                ReservationPredicate(q,before,epoch) + " AND " + SnapshotPredicate(before));

            auto* gold = CharacterDatabase.GetPreparedStatement(CHAR_UDP_CHAR_MONEY);
            gold->SetData(0,after.money);
            gold->SetData(1,q.buyerGuid);
            trans->Append(gold);

            if (q.service == P::Service::Travel)
                trans->Append(StringFormat(
                    "INSERT INTO ip_alt_travel(buyer_guid,operation_id,version) VALUES ({},{},1)",
                    q.buyerGuid,q.operationId));
            else if (q.service == P::Service::NextTier || q.service == P::Service::Complete)
            {
                for (unsigned stage = q.start+1; stage <= q.target; ++stage)
                {
                    // No quest reward callbacks or generic progression reset;
                    // fixture forbids an existing active quest for each grant.
                    AssertInTransaction(trans,q.operationId,10+stage,StringFormat(
                        "NOT EXISTS (SELECT 1 FROM character_queststatus WHERE guid={} AND quest={})",
                        q.buyerGuid,66000+stage));
                    trans->Append(StringFormat(
                        "INSERT INTO character_queststatus_rewarded(guid,quest,active) VALUES ({},{},1)",
                        q.buyerGuid,66000+stage));
                    trans->Append(StringFormat(
                        "INSERT INTO ip_alt_purchased_milestone(buyer_guid,stage,operation_id) VALUES ({},{},{})",
                        q.buyerGuid,stage,q.operationId));
                }
            }
            else
            {
                auto* receipt = CharacterDatabase.GetPreparedStatement(CHAR_REP_CHAR_SETTINGS);
                receipt->SetData(0,q.buyerGuid);
                receipt->SetData(1,"ip_paid_expansion");
                receipt->SetData(2,after.expansionRaw);
                trans->Append(receipt);
            }
            AssertInTransaction(trans,q.operationId,2,SnapshotPredicate(after));
            if (injectTailFailure)
                trans->Append(StringFormat("INSERT INTO harness_fail(guid) VALUES ({})",q.buyerGuid));
            // No success message, resolution write or slot release here.
            // A callback alone is not proof. Reconcile exact journal, effects
            // and owner-thread state before releasing a durable reservation.
        };
    }
}
