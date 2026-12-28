// CosmicCuddle — shared Core ownership purchase SQL candidate.
// Adapted from the verified disposable transaction protocol, without its
// fixture-only SQL guards or failure injection. No runtime caller or
// updater migration yet. External exact owner/quote/preimage and ALL
// conflicting writer coverage remain mandatory. Never submit via legacy pool.
#pragma once
#include "ManagedCharacterAdmissionSql.h"
#include "ManagedCharacterCoordinator.h"
#include "IndividualProgressionAltPurchaseReadback.h"
#include <limits>
#include <memory>
#include <stdexcept>

namespace IndividualProgressionExclusiveExpansion { struct ReferenceSelectionGuard; }

namespace IndividualProgressionManagedPurchase
{
    namespace P=IndividualProgressionAltPurchase;
    namespace W=Acore::CharacterWriteOrdering;
    using Acore::StringFormat;
    namespace Detail
    {
    using Owner=W::DurableClaimKey;
    inline bool Valid(Owner const& o) { return W::ManagedCharacterAdmissionSql::Valid(o); }
    inline std::string ExactEpoch(Owner const& o)
    {
        if (!Valid(o)) throw std::invalid_argument("invalid managed owner");
        return StringFormat("SELECT epoch FROM cosmic_character_owner_epoch WHERE guid={} AND account_id={} AND claim_token=UNHEX('{}')",
            o.guid,o.account,o.token);
    }
    inline std::string OwnedActive(Owner const& o,uint64_t revision)
    {
        return StringFormat("EXISTS (SELECT 1 FROM cosmic_character_owner_active WHERE guid={} AND account_id={} AND epoch=({}) AND revision={})",
            o.guid,o.account,ExactEpoch(o),revision);
    }
    inline std::string ClearOperation(Owner const& o)
    {
        return StringFormat("NOT EXISTS (SELECT 1 FROM ip_alt_active_operation WHERE buyer_guid={})",o.guid);
    }
    // Shared native owner scope is explicit and never inferred from
    // fixture status or a module's successful payment callback. Check
    // both unresolved payment forms and any outstanding SemiHC penalty.
    inline std::string SharedGuard(Owner const& o,bool nativeShared)
    {
        if (!nativeShared) return {};
        if (!Valid(o)) throw std::invalid_argument("invalid shared purchase owner");
        return " AND "+W::ManagedCharacterAdmissionSql::ClearSharedChallengeHold(o.guid)+
            StringFormat(" AND EXISTS (SELECT 1 FROM characters WHERE guid={} AND account={} AND deleteDate IS NULL)"
                " AND NOT EXISTS (SELECT 1 FROM naxx_challenge_semi_pending WHERE guid={})"
                " AND NOT EXISTS (SELECT 1 FROM naxx_challenge_semi_pending_item WHERE guid={})",o.guid,o.account,o.guid,o.guid);
    }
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
            "INSERT INTO ip_alt_managed_assertion(operation_id,phase,ok)"
            " VALUES ({},{},IF(({}),1,0))",
            op,phase,predicate));
    }

    inline auto BuildPurchase(P::Quote q, P::Snapshot before,
        std::uint32_t epoch)
    {
        auto expected = P::ExpectedAfter(q,before,epoch);
        if (!expected || !epoch)
            throw std::invalid_argument("invalid managed purchase plan");

        return [q,before,after=*expected,epoch](CharacterDatabaseTransaction& trans)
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
            // No success message, resolution write or slot release here.
            // A callback alone is not proof. Reconcile exact journal, effects
            // and owner-thread state before releasing a durable reservation.
        };
    }
    inline std::string ExactReservationFence(Owner const& o, std::uint64_t reservedRevision,
        P::Quote const& q)
    {
        if (!Valid(o) || reservedRevision < 2 || q.buyerGuid != o.guid ||
            q.account != o.account || !q.sessionEpoch)
            throw std::invalid_argument("invalid reservation fence");
        return StringFormat("EXISTS (SELECT 1 FROM ip_alt_managed_reserved_fence WHERE operation_id={}"
            " AND buyer_guid={} AND account_id={} AND lease_epoch={} AND reserved_revision={}"
            " AND claim_token=UNHEX('{}'))",
            q.operationId,o.guid,o.account,q.sessionEpoch,reservedRevision,o.token);
    }

    inline std::string NoReservation(P::Quote const& q)
    {
        return StringFormat("NOT EXISTS (SELECT 1 FROM ip_alt_operation WHERE operation_id={})"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_reserved_fence WHERE operation_id={})",
            q.operationId,q.operationId);
    }

    inline std::string ExactCancellationJournal(Owner const& o, std::uint64_t revision,
        std::uint64_t operation, std::uint64_t lease, P::Snapshot const& before)
    {
        auto receipt=before.expansionRowPresent ? StringFormat("HEX(before_expansion_raw)='{}'",Hex(before.expansionRaw)):
            std::string("before_expansion_raw IS NULL");
        return StringFormat("EXISTS (SELECT 1 FROM ip_alt_managed_cancel WHERE operation_id={}"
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
            " AND "+SnapshotPredicate(before)+" AND "+
            ExactCancellationJournal(o,revision,q.operationId,q.sessionEpoch,before);
    }

    // Absence is only a candidate. Advance the exact original lease revision
    // atomically with the cancellation record, excluding any late reservation.
    inline CharacterDatabaseTransaction CancelUnreserved(Owner const& o, std::uint64_t revision,
        P::Quote const& q, P::Snapshot const& before, std::uint32_t epoch,bool nativeShared=false)
    {
        if (!Valid(o) || !revision || revision>std::numeric_limits<std::uint64_t>::max()-4 ||
            !q.sessionEpoch || q.buyerGuid!=o.guid || q.account!=o.account || !P::ExpectedAfter(q,before,epoch))
            throw std::invalid_argument("invalid cancellation");
        auto tx=CharacterDatabase.BeginTransaction();
        tx->Append(StringFormat("UPDATE cosmic_character_owner_active SET revision=revision+1"
            " WHERE guid={} AND account_id={}"
            " AND epoch={} AND epoch=({}) AND revision={}",
            o.guid,o.account,q.sessionEpoch,ExactEpoch(o),revision));
        AssertInTransaction(tx,q.operationId,40,"ROW_COUNT()=1");
        AssertInTransaction(tx,q.operationId,41,OwnedActive(o,revision+1)+" AND "+ClearOperation(o)+
            " AND "+NoReservation(q)+" AND "+SnapshotPredicate(before)+SharedGuard(o,nativeShared));
        auto raw=before.expansionRowPresent?StringFormat("UNHEX('{}')",Hex(before.expansionRaw)):std::string("NULL");
        tx->Append(StringFormat("INSERT INTO ip_alt_managed_cancel(operation_id,buyer_guid,account_id,"
            "lease_epoch,original_revision,cancelled_revision,claim_token,before_money,before_rewarded_mask,"
            "before_purchased_mask,before_travel_operation,before_expansion_raw)"
            " VALUES ({},{},{},{},{},{},UNHEX('{}'),{},{},{},{},{})",
            q.operationId,o.guid,o.account,q.sessionEpoch,revision,revision+1,o.token,before.money,
            before.rewardedMarkers,before.purchasedMarkers,before.travelOperation,raw));
        AssertInTransaction(tx,q.operationId,42,ExactCancelledReservation(o,revision,q,before)+SharedGuard(o,nativeShared));
        return tx;
    }

    // Only after external fresh eligibility/quote validation and draining prior
    // writers. This is a candidate builder, not the production eligibility owner.
    inline CharacterDatabaseTransaction Reserve(Owner const& o, std::uint64_t revision,
        P::Quote const& q, P::Snapshot const& before, std::uint32_t epoch,
        bool sharedAdmissionFixture=false,bool nativeShared=false,std::string const& nativeDebitGuard={})
    {
        if (nativeShared==nativeDebitGuard.empty())
            throw std::invalid_argument("native purchase requires exact debit guard");
        if (sharedAdmissionFixture && nativeShared)
            throw std::invalid_argument("fixture and native owner scope are distinct");
        if (!Valid(o) || !revision || revision > std::numeric_limits<std::uint64_t>::max()-4 ||
            !epoch || q.buyerGuid != o.guid || q.account != o.account ||
            !P::ExpectedAfter(q,before,epoch))
            throw std::invalid_argument("invalid managed purchase reservation");
        auto tx = CharacterDatabase.BeginTransaction();
        // Acquire the lease row and change the revision before any snapshot
        // assertion. Check the actual affected row, not another writer's state.
        tx->Append(StringFormat("UPDATE cosmic_character_owner_active SET revision=revision+1"
            " WHERE guid={} AND account_id={} AND epoch={} AND epoch=({}) AND revision={}",
            o.guid,o.account,q.sessionEpoch,ExactEpoch(o),revision));
        AssertInTransaction(tx,q.operationId,3,"ROW_COUNT()=1");
        // Explicit isolated fixture only. The existing owner CAS already
        // holds the common row; check Challenge before any purchase journal.
        // Missing schema fails the shared candidate, never a silent bypass.
        auto const sharedGuard=sharedAdmissionFixture ?
            StringFormat(" AND NOT EXISTS (SELECT 1 FROM naxx_challenge_payment_attempt WHERE open_guid={})",o.guid) :
            std::string{};
        AssertInTransaction(tx,q.operationId,4,OwnedActive(o,revision+1) +
            " AND " + ClearOperation(o) + sharedGuard + SharedGuard(o,nativeShared) + " AND " + SnapshotPredicate(before) + nativeDebitGuard +
            StringFormat(" AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_cancel WHERE operation_id={})",q.operationId));

        auto raw = before.expansionRowPresent ?
            StringFormat("UNHEX('{}')",Hex(before.expansionRaw)) : std::string("NULL");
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
        tx->Append(StringFormat("INSERT INTO ip_alt_managed_reserved_fence(operation_id,buyer_guid,"
            "account_id,lease_epoch,reserved_revision,claim_token) VALUES ({},{},{},{},{},UNHEX('{}'))",
            q.operationId,o.guid,o.account,q.sessionEpoch,revision+1,o.token));
        AssertInTransaction(tx,q.operationId,5,ReservationPredicate(q,before,epoch)+
            " AND "+ExactReservationFence(o,revision+1,q)+SharedGuard(o,nativeShared));
        return tx;
    }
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
        tx->Append(StringFormat("UPDATE cosmic_character_owner_active SET revision=revision+1"
            " WHERE guid={} AND account_id={} AND epoch={} AND epoch=({}) AND revision={}",
            o.guid,o.account,q.sessionEpoch,ExactEpoch(o),revision));
        AssertInTransaction(tx,q.operationId,phase,"ROW_COUNT()=1");
    }

    inline std::string ExactEffect(Owner const& o, P::Quote const& q, std::uint64_t reservedRevision)
    {
        if (!ValidLeaseQuote(o,reservedRevision,q))
            throw std::invalid_argument("invalid effect journal identity");
        return StringFormat("EXISTS (SELECT 1 FROM ip_alt_managed_effect WHERE operation_id={}"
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
        P::Quote const& q, P::Snapshot const& before, std::uint32_t epoch,bool nativeShared=false,
        std::string const& nativeDebitGuard={})
    {
        if (nativeShared==nativeDebitGuard.empty())
            throw std::invalid_argument("native purchase requires exact debit guard");
        if (!ValidLeaseQuote(o,reservedRevision,q) || reservedRevision < 2 || !epoch || !P::ExpectedAfter(q,before,epoch))
            throw std::invalid_argument("invalid leased purchase");
        auto tx = CharacterDatabase.BeginTransaction();
        AdvanceExact(tx,o,q,reservedRevision,6);
        AssertInTransaction(tx,q.operationId,7,
            OwnedActive(o,reservedRevision+1)+" AND "+ReservationPredicate(q,before,epoch)+
            " AND "+ExactReservationFence(o,reservedRevision,q)+SharedGuard(o,nativeShared)+nativeDebitGuard);
        BuildPurchase(q,before,epoch)(tx);
        AssertInTransaction(tx,q.operationId,8,ExactNewProvenance(q)+SharedGuard(o,nativeShared));
        tx->Append(StringFormat("INSERT INTO ip_alt_managed_effect(operation_id,buyer_guid,account_id,"
            "lease_epoch,reserved_revision,effect_revision,claim_token)"
            " VALUES ({},{},{},{},{},{},UNHEX('{}'))",
            q.operationId,o.guid,o.account,q.sessionEpoch,reservedRevision,reservedRevision+1,o.token));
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
            " AND "+SnapshotPredicate(before)+" AND "+
            StringFormat("EXISTS (SELECT 1 FROM ip_alt_resolution WHERE operation_id={} AND buyer_guid={}"
                " AND outcome=2 AND write_sequence={} AND write_fence={} AND write_token=UNHEX('{}'))"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_effect WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone WHERE operation_id={})",
                q.operationId,o.guid,reservedRevision+1,q.sessionEpoch,o.token,q.operationId,q.operationId);
    }

    inline CharacterDatabaseTransaction FenceRejected(Owner const& o, std::uint64_t reservedRevision,
        P::Quote const& q, P::Snapshot const& before, std::uint32_t epoch,bool nativeShared=false)
    {
        if (!ValidLeaseQuote(o,reservedRevision,q) || reservedRevision<2 || !epoch || !P::ExpectedAfter(q,before,epoch))
            throw std::invalid_argument("invalid rejection fence");
        auto tx=CharacterDatabase.BeginTransaction();
        AdvanceExact(tx,o,q,reservedRevision,30);
        AssertInTransaction(tx,q.operationId,31,
            OwnedActive(o,reservedRevision+1)+" AND "+ReservationPredicate(q,before,epoch)+
            " AND "+ExactReservationFence(o,reservedRevision,q)+" AND "+SnapshotPredicate(before)+SharedGuard(o,nativeShared)+
            StringFormat(" AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_effect WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone WHERE operation_id={})",q.operationId,q.operationId));
        tx->Append(StringFormat("INSERT INTO ip_alt_resolution(operation_id,buyer_guid,outcome,"
            "write_sequence,write_fence,write_token) VALUES ({},{},2,{},{},UNHEX('{}'))",
            q.operationId,o.guid,reservedRevision+1,q.sessionEpoch,o.token));
        AssertInTransaction(tx,q.operationId,32,ExactFencedRejection(o,reservedRevision,q,before)+SharedGuard(o,nativeShared));
        return tx;
    }

    // Exclusive disposable fixture only. The no-op UPDATE locks the exact
    // lease row; do not use its affected-row count as evidence. Validate
    // the current lease and immutable rejection before deleting exact slot.
    // No additional revision change: the rejection was already fenced.
    inline CharacterDatabaseTransaction ReleaseRejected(Owner const& o, std::uint64_t reservedRevision,
        P::Quote const& q, P::Snapshot const& before, bool ownerReconciled,bool nativeShared=false)
    {
        if (!ValidLeaseQuote(o,reservedRevision,q) || reservedRevision<2 || !ownerReconciled)
            throw std::invalid_argument("incomplete rejection recovery");
        auto tx=CharacterDatabase.BeginTransaction();
        tx->Append(StringFormat("UPDATE cosmic_character_owner_active SET revision=revision"
            " WHERE guid={} AND account_id={}"
            " AND epoch={} AND epoch=({}) AND revision={}",
            o.guid,o.account,q.sessionEpoch,ExactEpoch(o),reservedRevision+1));
        AssertInTransaction(tx,q.operationId,33,ExactFencedRejection(o,reservedRevision,q,before)+SharedGuard(o,nativeShared));
        tx->Append(StringFormat("DELETE FROM ip_alt_active_operation WHERE buyer_guid={} AND operation_id={}",o.guid,q.operationId));
        AssertInTransaction(tx,q.operationId,34,"ROW_COUNT()=1");
        AssertInTransaction(tx,q.operationId,35,ClearOperation(o)+SharedGuard(o,nativeShared));
        return tx;
    }

    // Commit settlement only after exact owner reconciliation. A rejected
    // purchase must use the separate positive rejection fence and release.
    inline CharacterDatabaseTransaction SettleCommitted(Owner const& o,uint64_t reservedRevision,
        P::Quote const& q,P::Snapshot const& before,uint32_t epoch,bool ownerReconciled,bool nativeShared=false)
    {
        auto after=P::ExpectedAfter(q,before,epoch);
        if (!after || !ownerReconciled || !ValidLeaseQuote(o,reservedRevision,q) || reservedRevision<2)
            throw std::invalid_argument("incomplete committed reconciliation");
        auto tx=CharacterDatabase.BeginTransaction();
        AdvanceExact(tx,o,q,reservedRevision+1,20);
        AssertInTransaction(tx,q.operationId,21,ReservationPredicate(q,before,epoch)+" AND "+
            OwnedActive(o,reservedRevision+2)+" AND "+ExactReservationFence(o,reservedRevision,q)+" AND "+
            ExactEffect(o,q,reservedRevision)+" AND "+ExactNewProvenance(q)+" AND "+SnapshotPredicate(*after)+SharedGuard(o,nativeShared));
        tx->Append(StringFormat("INSERT INTO ip_alt_resolution(operation_id,buyer_guid,outcome,write_sequence,write_fence,write_token)"
            " VALUES ({},{},1,{},{},UNHEX('{}'))",q.operationId,o.guid,reservedRevision+1,q.sessionEpoch,o.token));
        tx->Append(StringFormat("DELETE FROM ip_alt_active_operation WHERE buyer_guid={} AND operation_id={}",o.guid,q.operationId));
        AssertInTransaction(tx,q.operationId,22,"ROW_COUNT()=1");
        AssertInTransaction(tx,q.operationId,23,ClearOperation(o)+SharedGuard(o,nativeShared));
        return tx;
    }

    } // Detail

    // Keep original durable revision and immutable plan for all phases.
    struct Plan
    {
        W::DurableCharacterFence fence;
        P::Quote quote;
        P::Snapshot before;
        uint32_t purchaseEpoch;
        bool nativeSharedOwner=false; // isolated typed candidate; not runtime activation
        // Original reviewed reference-selection evidence (never client SQL).
        // Fixed native adapter independently re-reads and compares it.
        std::shared_ptr<IndividualProgressionExclusiveExpansion::ReferenceSelectionGuard const> referenceSelection{};
        uint64_t referenceAuthorityRevision=0;
        uint8_t referenceProgressionLimit=0;
    };

    inline bool Valid(Plan const& p)
    {
        return W::ManagedCharacterAdmissionSql::Valid(p.fence) &&
            p.fence.revision<=std::numeric_limits<uint64_t>::max()-4 &&
            p.quote.buyerGuid==p.fence.key.guid && p.quote.account==p.fence.key.account &&
            p.quote.sessionEpoch==p.fence.epoch && p.purchaseEpoch &&
            p.before.guid==p.quote.buyerGuid && p.before.account==p.quote.account &&
            bool(P::ExpectedAfter(p.quote,p.before,p.purchaseEpoch));
    }

    inline void Require(Plan const& p)
    {
        if (!Valid(p)) throw std::invalid_argument("invalid managed purchase plan");
    }
    inline CharacterDatabaseTransaction Reserve(Plan const& p)
    {
        Require(p); return Detail::Reserve(p.fence.key,p.fence.revision,p.quote,p.before,p.purchaseEpoch,false,p.nativeSharedOwner);
    }
    inline CharacterDatabaseTransaction Apply(Plan const& p)
    {
        Require(p); return Detail::Apply(p.fence.key,p.fence.revision+1,p.quote,p.before,p.purchaseEpoch,p.nativeSharedOwner);
    }
    inline CharacterDatabaseTransaction CancelUnreserved(Plan const& p)
    {
        Require(p); return Detail::CancelUnreserved(p.fence.key,p.fence.revision,p.quote,p.before,p.purchaseEpoch,p.nativeSharedOwner);
    }
    inline CharacterDatabaseTransaction FenceRejected(Plan const& p)
    {
        Require(p); return Detail::FenceRejected(p.fence.key,p.fence.revision+1,p.quote,p.before,p.purchaseEpoch,p.nativeSharedOwner);
    }
    inline CharacterDatabaseTransaction Settle(Plan const& p,P::Outcome outcome,bool ownerReconciled)
    {
        Require(p);
        if (!ownerReconciled) throw std::invalid_argument("owner reconciliation required");
        if (outcome==P::Outcome::VerifiedCommit)
            return Detail::SettleCommitted(p.fence.key,p.fence.revision+1,p.quote,p.before,p.purchaseEpoch,true,p.nativeSharedOwner);
        if (outcome==P::Outcome::VerifiedNoEffect)
            return Detail::ReleaseRejected(p.fence.key,p.fence.revision+1,p.quote,p.before,true,p.nativeSharedOwner);
        throw std::invalid_argument("unknown settlement");
    }

    // No caller in the production module. Explicit fixture entry point,
    // not a replacement for existing managed or offline purchase paths.
    inline CharacterDatabaseTransaction ReserveSharedAdmissionFixture(Plan const& p)
    {
        Require(p);
        if (p.nativeSharedOwner) throw std::invalid_argument("native plan is not a shared admission fixture");
        return Detail::Reserve(p.fence.key,p.fence.revision,p.quote,p.before,p.purchaseEpoch,true);
    }

    inline std::string Reserved(Plan const& p)
    {
        Require(p);
        return Detail::OwnedActive(p.fence.key,p.fence.revision+1)+" AND "+
            Detail::ExactReservationFence(p.fence.key,p.fence.revision+1,p.quote)+" AND "+
            Detail::ReservationPredicate(p.quote,p.before,p.purchaseEpoch)+" AND "+Detail::SnapshotPredicate(p.before)+Detail::SharedGuard(p.fence.key,p.nativeSharedOwner);
    }
    inline std::string Committed(Plan const& p)
    {
        Require(p);
        auto after=P::ExpectedAfter(p.quote,p.before,p.purchaseEpoch);
        return Detail::OwnedActive(p.fence.key,p.fence.revision+2)+" AND "+
            Detail::ExactReservationFence(p.fence.key,p.fence.revision+1,p.quote)+" AND "+
            Detail::ReservationPredicate(p.quote,p.before,p.purchaseEpoch)+" AND "+
            Detail::ExactEffect(p.fence.key,p.quote,p.fence.revision+1)+" AND "+
            Detail::ExactNewProvenance(p.quote)+" AND "+Detail::SnapshotPredicate(*after)+Detail::SharedGuard(p.fence.key,p.nativeSharedOwner);
    }
    inline std::string Rejected(Plan const& p)
    {
        Require(p); return Detail::ExactFencedRejection(p.fence.key,p.fence.revision+1,p.quote,p.before)+Detail::SharedGuard(p.fence.key,p.nativeSharedOwner);
    }
    inline std::string Cancelled(Plan const& p)
    {
        Require(p); return Detail::ExactCancelledReservation(p.fence.key,p.fence.revision,p.quote,p.before)+Detail::SharedGuard(p.fence.key,p.nativeSharedOwner);
    }
    inline std::string Settled(Plan const& p,P::Outcome outcome)
    {
        Require(p);
        bool committed=outcome==P::Outcome::VerifiedCommit;
        if (!committed && outcome!=P::Outcome::VerifiedNoEffect) throw std::invalid_argument("unknown settlement");
        auto after=P::ExpectedAfter(p.quote,p.before,p.purchaseEpoch);
        auto const& o=p.fence.key;
        auto const& q=p.quote;
        return Detail::OwnedActive(o,p.fence.revision+(committed?3:2))+" AND "+Detail::ClearOperation(o)+
            " AND "+Detail::ExactReservationFence(o,p.fence.revision+1,q)+" AND "+
            Detail::SnapshotPredicate(committed?*after:p.before)+" AND "+
            (committed?Detail::ExactEffect(o,q,p.fence.revision+1)+" AND "+Detail::ExactNewProvenance(q):
                StringFormat("NOT EXISTS (SELECT 1 FROM ip_alt_managed_effect WHERE operation_id={}) AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone WHERE operation_id={})",q.operationId,q.operationId))+
            " AND "+StringFormat("EXISTS (SELECT 1 FROM ip_alt_resolution WHERE operation_id={} AND buyer_guid={} AND outcome={} AND write_sequence={} AND write_fence={} AND write_token=UNHEX('{}'))",
                q.operationId,o.guid,committed?1:2,p.fence.revision+2,q.sessionEpoch,o.token)+Detail::SharedGuard(o,p.nativeSharedOwner);
    }
    // Bind immutable values, not a Player or WorldSession pointer. Core
    // retains this plan across world ticks; eligibility and owner-state
    // reconciliation are external, exact owner-context responsibilities.
    inline W::ManagedCharacterCoordinator::PurchaseSql CoordinatorSql(Plan const& p)
    {
        Require(p);
        return {p.fence,p.quote.operationId,
            [p]{return Reserve(p);},
            [p]{return Apply(p);},
            [p]{return FenceRejected(p);},
            [p](W::MutationOutcome outcome)
            {
                if (outcome==W::MutationOutcome::VerifiedCommit) return Settle(p,P::Outcome::VerifiedCommit,true);
                if (outcome==W::MutationOutcome::VerifiedNoEffect) return Settle(p,P::Outcome::VerifiedNoEffect,true);
                throw std::invalid_argument("invalid managed outcome");
            },
            Reserved(p),Committed(p),
            Reserved(p)+" AND "+StringFormat(
                "NOT EXISTS (SELECT 1 FROM ip_alt_managed_effect WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone WHERE operation_id={})",
                p.quote.operationId,p.quote.operationId),
            Rejected(p),Settled(p,P::Outcome::VerifiedCommit),Settled(p,P::Outcome::VerifiedNoEffect)};
    }

}
