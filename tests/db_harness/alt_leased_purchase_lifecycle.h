// DISPOSABLE ONLY. Same-lease reservation, effects, journal and recovery.
// Assumes exclusive harness ownership and no unkeyed writers. No live Player
// or production proof. The caller must never treat a boolean ack as truth.
#pragma once
#include "alt_session_purchase_reservation.h"
#include <limits>

namespace AltSessionHarness
{
    inline bool ValidLeaseQuote(Owner const& o, std::uint64_t revision, P::Quote const& q)
    {
        return Valid(o) && revision && revision <= std::numeric_limits<std::uint64_t>::max()-3 &&
            q.buyerGuid == o.guid && q.account == o.account && q.sessionEpoch &&
            P::ValidPriceAndShape(q);
    }

    inline void AdvanceExact(CharacterDatabaseTransaction& tx, Owner const& o,
        P::Quote const& q, std::uint64_t revision, unsigned phase)
    {
        if (!ValidLeaseQuote(o,revision,q))
            throw std::invalid_argument("invalid effect lease");
        tx->Append(StringFormat("UPDATE harness_alt_lease_active SET revision=revision+1"
            " WHERE BINARY DATABASE()=BINARY 'ip_paid_harness'"
            " AND guid={} AND account_id={} AND epoch={} AND epoch=({}) AND revision={}",
            o.guid,o.account,q.sessionEpoch,ExactEpoch(o),revision));
        H::AssertInTransaction(tx,q.operationId,phase,"ROW_COUNT()=1");
    }

    inline std::string ExactEffect(Owner const& o, P::Quote const& q, std::uint64_t reservedRevision)
    {
        if (!ValidLeaseQuote(o,reservedRevision,q))
            throw std::invalid_argument("invalid effect journal identity");
        return StringFormat("EXISTS (SELECT 1 FROM harness_alt_effect WHERE operation_id={}"
            " AND buyer_guid={} AND account_id={} AND lease_epoch={} AND reserved_revision={}"
            " AND effect_revision={} AND claim_token=UNHEX('{}'))",
            q.operationId,o.guid,o.account,q.sessionEpoch,reservedRevision,reservedRevision+1,o.token);
    }

    inline std::string ExactNewProvenance(P::Quote const& q)
    {
        if (q.service == P::Service::NextTier || q.service == P::Service::Complete)
            return StringFormat("(SELECT COUNT(*) FROM ip_alt_purchased_milestone WHERE buyer_guid={}"
                " AND operation_id={} AND stage>{} AND stage<={})={} AND"
                " (SELECT COUNT(*) FROM ip_alt_purchased_milestone WHERE operation_id={})={}",
                q.buyerGuid,q.operationId,static_cast<unsigned>(q.start),static_cast<unsigned>(q.target),
                static_cast<unsigned>(q.target-q.start),q.operationId,static_cast<unsigned>(q.target-q.start));
        return StringFormat("NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone WHERE operation_id={})",
            q.operationId);
    }

    // One atomic transaction: advance exact reserved lease revision, existing
    // pre/post checks + charge + effects, then immutable effect journal.
    // Never call through the historical keyed dispatcher as well; this
    // fixture uses the lease row itself as its single writer lock.
    inline CharacterDatabaseTransaction Apply(Owner const& o, std::uint64_t reservedRevision,
        P::Quote const& q, P::Snapshot const& before, std::uint32_t epoch,
        bool injectFailure = false)
    {
        if (!ValidLeaseQuote(o,reservedRevision,q) || reservedRevision < 2 || !epoch || !P::ExpectedAfter(q,before,epoch))
            throw std::invalid_argument("invalid leased purchase");
        auto tx = CharacterDatabase.BeginTransaction();
        AdvanceExact(tx,o,q,reservedRevision,6);
        H::AssertInTransaction(tx,q.operationId,7,
            OwnedActive(o,reservedRevision+1)+" AND "+H::ReservationPredicate(q,before,epoch)+
            " AND "+ExactReservationFence(o,reservedRevision,q));
        H::BuildPurchase(q,before,epoch)(tx);
        H::AssertInTransaction(tx,q.operationId,8,ExactNewProvenance(q));
        tx->Append(StringFormat("INSERT INTO harness_alt_effect(operation_id,buyer_guid,account_id,"
            "lease_epoch,reserved_revision,effect_revision,claim_token)"
            " VALUES ({},{},{},{},{},{},UNHEX('{}'))",
            q.operationId,o.guid,o.account,q.sessionEpoch,reservedRevision,reservedRevision+1,o.token));
        if (injectFailure)
            tx->Append(StringFormat("INSERT INTO harness_fail(guid) VALUES ({})",o.guid));
        return tx;
    }

    // A rejected effect needs positive durable fencing BEFORE any owner
    // reconciliation. Keep the active slot, so normal writers remain
    // excluded even after the original effect revision is invalidated.
    inline std::string ExactFencedRejection(Owner const& o, std::uint64_t reservedRevision,
        P::Quote const& q, P::Snapshot const& before)
    {
        return OwnedActive(o,reservedRevision+1)+" AND "+ExactReservationFence(o,reservedRevision,q)+
            StringFormat(" AND EXISTS (SELECT 1 FROM ip_alt_active_operation WHERE buyer_guid={} AND operation_id={})",o.guid,q.operationId)+
            " AND "+H::SnapshotPredicate(before)+" AND "+
            StringFormat("EXISTS (SELECT 1 FROM ip_alt_resolution WHERE operation_id={} AND buyer_guid={}"
                " AND outcome=2 AND write_sequence={} AND write_fence={} AND write_token=UNHEX('{}'))"
                " AND NOT EXISTS (SELECT 1 FROM harness_alt_effect WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone WHERE operation_id={})",
                q.operationId,o.guid,reservedRevision+1,q.sessionEpoch,o.token,q.operationId,q.operationId);
    }

    inline CharacterDatabaseTransaction FenceRejectedFixture(Owner const& o, std::uint64_t reservedRevision,
        P::Quote const& q, P::Snapshot const& before, std::uint32_t epoch)
    {
        if (!ValidLeaseQuote(o,reservedRevision,q) || reservedRevision<2 || !epoch || !P::ExpectedAfter(q,before,epoch))
            throw std::invalid_argument("invalid rejection fence");
        auto tx=CharacterDatabase.BeginTransaction();
        AdvanceExact(tx,o,q,reservedRevision,30);
        H::AssertInTransaction(tx,q.operationId,31,
            OwnedActive(o,reservedRevision+1)+" AND "+H::ReservationPredicate(q,before,epoch)+
            " AND "+ExactReservationFence(o,reservedRevision,q)+" AND "+H::SnapshotPredicate(before)+
            StringFormat(" AND NOT EXISTS (SELECT 1 FROM harness_alt_effect WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone WHERE operation_id={})",q.operationId,q.operationId));
        tx->Append(StringFormat("INSERT INTO ip_alt_resolution(operation_id,buyer_guid,outcome,"
            "write_sequence,write_fence,write_token) VALUES ({},{},2,{},{},UNHEX('{}'))",
            q.operationId,o.guid,reservedRevision+1,q.sessionEpoch,o.token));
        H::AssertInTransaction(tx,q.operationId,32,ExactFencedRejection(o,reservedRevision,q,before));
        return tx;
    }

    // Exclusive disposable fixture only. The no-op UPDATE locks the exact
    // lease row; do not use its affected-row count as evidence. Validate
    // the current lease and immutable rejection before deleting exact slot.
    // No additional revision change: the rejection was already fenced.
    inline CharacterDatabaseTransaction ReleaseRejectedFixture(Owner const& o, std::uint64_t reservedRevision,
        P::Quote const& q, P::Snapshot const& before, bool fixtureMemoryRecovered)
    {
        if (!ValidLeaseQuote(o,reservedRevision,q) || reservedRevision<2 || !fixtureMemoryRecovered)
            throw std::invalid_argument("incomplete rejection recovery");
        auto tx=CharacterDatabase.BeginTransaction();
        tx->Append(StringFormat("UPDATE harness_alt_lease_active SET revision=revision"
            " WHERE BINARY DATABASE()=BINARY 'ip_paid_harness' AND guid={} AND account_id={}"
            " AND epoch={} AND epoch=({}) AND revision={}",
            o.guid,o.account,q.sessionEpoch,ExactEpoch(o),reservedRevision+1));
        H::AssertInTransaction(tx,q.operationId,33,ExactFencedRejection(o,reservedRevision,q,before));
        tx->Append(StringFormat("DELETE FROM ip_alt_active_operation WHERE buyer_guid={} AND operation_id={}",o.guid,q.operationId));
        H::AssertInTransaction(tx,q.operationId,34,"ROW_COUNT()=1");
        H::AssertInTransaction(tx,q.operationId,35,ClearOperation(o));
        return tx;
    }

    // Fixture-only finalization after simulated owner-state reconciliation.
    // Committed proof requires exact journal + expected postimage.
    // No-effect proof locks and advances the ORIGINAL reserved revision:
    // any older queued effect now fails its CAS; journal absence alone never
    // suffices. Both paths keep the active slot until the resolution and
    // exact slot deletion commit together. Inconsistent data rolls back.
    inline CharacterDatabaseTransaction ResolveFixture(Owner const& o,
        std::uint64_t reservedRevision, P::Quote const& q, P::Snapshot const& before,
        std::uint32_t epoch, P::Outcome outcome, bool fixtureMemoryRecovered)
    {
        auto after = P::ExpectedAfter(q,before,epoch);
        if (!ValidLeaseQuote(o,reservedRevision,q) || reservedRevision < 2 || !epoch || !after || !fixtureMemoryRecovered ||
            (outcome != P::Outcome::VerifiedCommit && outcome != P::Outcome::VerifiedNoEffect))
            throw std::invalid_argument("incomplete fixture recovery");
        bool const committed = outcome == P::Outcome::VerifiedCommit;
        auto const current = reservedRevision + (committed ? 1 : 0);
        auto tx = CharacterDatabase.BeginTransaction();
        AdvanceExact(tx,o,q,current,20);
        auto proof = committed ? ExactEffect(o,q,reservedRevision)+" AND "+ExactNewProvenance(q) :
            StringFormat("NOT EXISTS (SELECT 1 FROM harness_alt_effect WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone WHERE operation_id={})",
                q.operationId,q.operationId);
        H::AssertInTransaction(tx,q.operationId,21,
            H::ReservationPredicate(q,before,epoch)+" AND "+OwnedActive(o,current+1)+" AND "+
            proof+" AND "+ExactReservationFence(o,reservedRevision,q)+" AND "+H::SnapshotPredicate(committed ? *after : before));
        // Fixture write_fence is lease epoch; write_sequence for rejected
        // records is the recovery revision, NOT a fabricated effect revision.
        tx->Append(StringFormat("INSERT INTO ip_alt_resolution(operation_id,buyer_guid,outcome,"
            "write_sequence,write_fence,write_token) VALUES ({},{},{},{},{},UNHEX('{}'))",
            q.operationId,o.guid,committed?1:2,committed?current:current+1,q.sessionEpoch,o.token));
        tx->Append(StringFormat("DELETE FROM ip_alt_active_operation WHERE buyer_guid={} AND operation_id={}",
            o.guid,q.operationId));
        H::AssertInTransaction(tx,q.operationId,22,"ROW_COUNT()=1");
        H::AssertInTransaction(tx,q.operationId,23,ClearOperation(o));
        return tx;
    }
}
