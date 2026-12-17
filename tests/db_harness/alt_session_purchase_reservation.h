// Disposable DB only. Bridge fixture leases to immutable purchase reservation.
#pragma once
#include "alt_session_lease_transactions.h"
#include "alt_purchase_transaction_builder.h"
#include <limits>

namespace AltSessionHarness
{
    namespace P = IndividualProgressionAltPurchase;
    namespace H = AltPurchaseHarness;

    inline std::string ExactReservationFence(Owner const& o, std::uint64_t reservedRevision,
        P::Quote const& q)
    {
        if (!Valid(o) || reservedRevision < 2 || q.buyerGuid != o.guid ||
            q.account != o.account || !q.sessionEpoch)
            throw std::invalid_argument("invalid reservation fence");
        return StringFormat("EXISTS (SELECT 1 FROM harness_alt_reserved_fence WHERE operation_id={}"
            " AND buyer_guid={} AND account_id={} AND lease_epoch={} AND reserved_revision={}"
            " AND claim_token=UNHEX('{}'))",
            q.operationId,o.guid,o.account,q.sessionEpoch,reservedRevision,o.token);
    }

    inline std::string NoReservation(P::Quote const& q)
    {
        return StringFormat("NOT EXISTS (SELECT 1 FROM ip_alt_operation WHERE operation_id={})"
            " AND NOT EXISTS (SELECT 1 FROM harness_alt_reserved_fence WHERE operation_id={})",
            q.operationId,q.operationId);
    }

    inline std::string ExactCancellationJournal(Owner const& o, std::uint64_t revision,
        std::uint64_t operation, std::uint64_t lease, P::Snapshot const& before)
    {
        auto receipt=before.expansionRowPresent ? StringFormat("HEX(before_expansion_raw)='{}'",H::Hex(before.expansionRaw)):
            std::string("before_expansion_raw IS NULL");
        return StringFormat("EXISTS (SELECT 1 FROM harness_alt_reservation_cancel WHERE operation_id={}"
            " AND buyer_guid={} AND account_id={} AND lease_epoch={} AND original_revision={}"
            " AND cancelled_revision={} AND claim_token=UNHEX('{}') AND before_money={}"
            " AND before_rewarded_mask={} AND before_purchased_mask={} AND before_travel_operation={} AND {})",
            operation,o.guid,o.account,lease,revision,revision+1,o.token,before.money,
            before.rewardedMarkers,before.purchasedMarkers,before.travelOperation,receipt);
    }

    inline std::string ExactCancelledReservation(Owner const& o, std::uint64_t revision,
        P::Quote const& q, P::Snapshot const& before)
    {
        return OwnedActive(o,revision+1)+" AND "+ClearOperation(o)+" AND "+NoReservation(q)+
            " AND "+H::SnapshotPredicate(before)+" AND "+
            ExactCancellationJournal(o,revision,q.operationId,q.sessionEpoch,before);
    }

    // Absence is only a candidate. Advance the exact original lease revision
    // atomically with the cancellation record, excluding any late reservation.
    inline CharacterDatabaseTransaction CancelUnreservedFixture(Owner const& o, std::uint64_t revision,
        P::Quote const& q, P::Snapshot const& before, std::uint32_t epoch)
    {
        if (!Valid(o) || !revision || revision>std::numeric_limits<std::uint64_t>::max()-4 ||
            !q.sessionEpoch || q.buyerGuid!=o.guid || q.account!=o.account || !P::ExpectedAfter(q,before,epoch))
            throw std::invalid_argument("invalid cancellation");
        auto tx=CharacterDatabase.BeginTransaction();
        tx->Append(StringFormat("UPDATE harness_alt_lease_active SET revision=revision+1"
            " WHERE BINARY DATABASE()=BINARY 'ip_paid_harness' AND guid={} AND account_id={}"
            " AND epoch={} AND epoch=({}) AND revision={}",
            o.guid,o.account,q.sessionEpoch,ExactEpoch(o),revision));
        H::AssertInTransaction(tx,q.operationId,40,"ROW_COUNT()=1");
        H::AssertInTransaction(tx,q.operationId,41,OwnedActive(o,revision+1)+" AND "+ClearOperation(o)+
            " AND "+NoReservation(q)+" AND "+H::SnapshotPredicate(before));
        auto raw=before.expansionRowPresent?StringFormat("UNHEX('{}')",H::Hex(before.expansionRaw)):std::string("NULL");
        tx->Append(StringFormat("INSERT INTO harness_alt_reservation_cancel(operation_id,buyer_guid,account_id,"
            "lease_epoch,original_revision,cancelled_revision,claim_token,before_money,before_rewarded_mask,"
            "before_purchased_mask,before_travel_operation,before_expansion_raw)"
            " VALUES ({},{},{},{},{},{},UNHEX('{}'),{},{},{},{},{})",
            q.operationId,o.guid,o.account,q.sessionEpoch,revision,revision+1,o.token,before.money,
            before.rewardedMarkers,before.purchasedMarkers,before.travelOperation,raw));
        H::AssertInTransaction(tx,q.operationId,42,ExactCancelledReservation(o,revision,q,before));
        return tx;
    }

    // Only after external fresh eligibility/quote validation and draining prior
    // writers. This is a fixture builder, not the production eligibility owner.
    inline CharacterDatabaseTransaction Reserve(Owner const& o, std::uint64_t revision,
        P::Quote const& q, P::Snapshot const& before, std::uint32_t epoch)
    {
        if (!Valid(o) || !revision || revision > std::numeric_limits<std::uint64_t>::max()-4 ||
            !epoch || q.buyerGuid != o.guid || q.account != o.account ||
            !P::ExpectedAfter(q,before,epoch))
            throw std::invalid_argument("invalid fixture purchase reservation");
        auto tx = CharacterDatabase.BeginTransaction();
        // Acquire the lease row and change the revision before any snapshot
        // assertion. Check the actual affected row, not another writer's state.
        tx->Append(StringFormat("UPDATE harness_alt_lease_active SET revision=revision+1"
            " WHERE guid={} AND account_id={} AND epoch={} AND epoch=({}) AND revision={}",
            o.guid,o.account,q.sessionEpoch,ExactEpoch(o),revision));
        H::AssertInTransaction(tx,q.operationId,3,"ROW_COUNT()=1");
        H::AssertInTransaction(tx,q.operationId,4,OwnedActive(o,revision+1) +
            " AND " + ClearOperation(o) + " AND " + H::SnapshotPredicate(before) +
            StringFormat(" AND NOT EXISTS (SELECT 1 FROM harness_alt_reservation_cancel WHERE operation_id={})",q.operationId));

        auto raw = before.expansionRowPresent ?
            StringFormat("UNHEX('{}')",H::Hex(before.expansionRaw)) : std::string("NULL");
        tx->Append(StringFormat("INSERT INTO ip_alt_operation(operation_id,buyer_guid,buyer_account,"
            "session_epoch,service,start_stage,target_stage,ceiling_stage,reference_guid,reference_revision,"
            "state_revision,policy_revision,charge_copper,before_money,before_rewarded_mask,before_purchased_mask,"
            "before_travel_operation,before_expansion_raw,purchase_epoch)"
            " VALUES ({},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{})",
            q.operationId,q.buyerGuid,q.account,q.sessionEpoch,static_cast<unsigned>(q.service),
            static_cast<unsigned>(q.start),static_cast<unsigned>(q.target),static_cast<unsigned>(q.ceiling),
            q.referenceGuid,q.referenceVersion,q.stateVersion,q.policyVersion,q.copper,before.money,
            before.rewardedMarkers,before.purchasedMarkers,before.travelOperation,raw,epoch));
        tx->Append(StringFormat("INSERT INTO ip_alt_active_operation(buyer_guid,operation_id) VALUES ({},{})",
            q.buyerGuid,q.operationId));
        tx->Append(StringFormat("INSERT INTO harness_alt_reserved_fence(operation_id,buyer_guid,"
            "account_id,lease_epoch,reserved_revision,claim_token) VALUES ({},{},{},{},{},UNHEX('{}'))",
            q.operationId,o.guid,o.account,q.sessionEpoch,revision+1,o.token));
        H::AssertInTransaction(tx,q.operationId,5,H::ReservationPredicate(q,before,epoch)+
            " AND "+ExactReservationFence(o,revision+1,q));
        return tx;
    }
}
