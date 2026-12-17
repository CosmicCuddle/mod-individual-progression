// CosmicCuddle — purchase-scoped expansion transaction, development only.
// Reuses the existing operation, active slot, assertion and resolution tables.
// Not a second entitlement store. No ordinary save/admission conversion.
// Requires the actual exclusive pool boundary and world-owner quiescence.
// No runtime activation until unknown-outcome quarantine/recovery is implemented.
#pragma once
#include "IndividualProgressionManagedPurchaseSql.h"
#include "IndividualProgressionExpansionPurchasePreparation.h"

namespace IndividualProgressionExclusiveExpansion
{
    namespace P=IndividualProgressionAltPurchase;
    namespace D=IndividualProgressionManagedPurchase::Detail;
    using Acore::StringFormat;
    using Plan=P::PreparedExpansion;
    using Result=decltype(CharacterDatabase)::ExclusiveIdleResult;

    inline bool Valid(Plan const& p)
    {
        auto after=P::ExpectedAfter(p.quote,p.before,p.purchaseEpoch);
        return (p.quote.service==P::Service::Tbc || p.quote.service==P::Service::Wrath) &&
            p.quote.ceiling==0 && p.purchaseEpoch && after &&
            P::SameSnapshot(*after,p.after) && p.before.expansionRowPresent &&
            !(p.before.purchasedMarkers & ~uint32(127));
    }

    inline void Require(Plan const& p)
    {
        if (!Valid(p)) throw std::invalid_argument("invalid exclusive expansion plan");
    }

    // No mixing with a durable managed owner or any unresolved purchase.
    inline std::string OwnerWithoutManagedLease(Plan const& p)
    {
        return StringFormat("EXISTS (SELECT 1 FROM characters WHERE guid={} AND account={} AND deleteDate IS NULL)"
            " AND NOT EXISTS (SELECT 1 FROM cosmic_character_owner_active WHERE guid={})",
            p.quote.buyerGuid,p.quote.account,p.quote.buyerGuid);
    }

    inline std::string ExactSnapshot(P::Snapshot const& snapshot)
    {
        return D::SnapshotPredicate(snapshot)+StringFormat(
            " AND (SELECT COUNT(*) FROM character_settings WHERE guid={} AND source='ip_paid_expansion')=1"
            " AND EXISTS (SELECT 1 FROM character_settings WHERE guid={} AND BINARY source=BINARY 'ip_paid_expansion'"
            " AND HEX(data)='{}')",snapshot.guid,snapshot.guid,D::Hex(snapshot.expansionRaw));
    }

    inline std::string Fresh(Plan const& p,bool includeAssertionCheck=true)
    {
        Require(p);
        auto const& q=p.quote;
        return OwnerWithoutManagedLease(p)+" AND "+ExactSnapshot(p.before)+
            StringFormat(" AND NOT EXISTS (SELECT 1 FROM ip_alt_active_operation WHERE buyer_guid={})"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_operation WHERE operation_id={})"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_cancel WHERE operation_id={})",
            q.buyerGuid,q.operationId,q.operationId)+
            (includeAssertionCheck?StringFormat(" AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_assertion WHERE operation_id={})",q.operationId):"");
    }

    // Exact operation and effect proof, while the durable active slot is
    // retained. An acknowledgement alone is never the result.
    inline std::string Effect(Plan const& p,bool includeAssertionCheck=true)
    {
        Require(p);
        auto const& q=p.quote;
        return OwnerWithoutManagedLease(p)+" AND "+D::ReservationPredicate(q,p.before,p.purchaseEpoch)+
            " AND "+ExactSnapshot(p.after)+
            StringFormat(" AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_reserved_fence WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_effect WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone WHERE operation_id={})",
                q.operationId,q.operationId,q.operationId)+
            (includeAssertionCheck?StringFormat(" AND (SELECT COUNT(*) FROM ip_alt_managed_assertion"
                " WHERE operation_id={} AND phase IN (60,61,63,64) AND ok=1)=4",q.operationId):"");
    }

    inline CharacterDatabaseTransaction Build(Plan const& p)
    {
        Require(p);
        auto const& q=p.quote;
        auto tx=CharacterDatabase.BeginTransaction();
        // Evaluate Fresh before inserting our own assertion row.
        D::AssertInTransaction(tx,q.operationId,60,Fresh(p,false));
        tx->Append(StringFormat("INSERT INTO ip_alt_operation(operation_id,buyer_guid,buyer_account,"
            "session_epoch,service,start_stage,target_stage,ceiling_stage,reference_guid,reference_revision,"
            "state_revision,policy_revision,charge_copper,before_money,before_rewarded_mask,before_purchased_mask,"
            "before_travel_operation,before_expansion_raw,purchase_epoch)"
            " VALUES ({},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},UNHEX('{}'),{})",
            q.operationId,q.buyerGuid,q.account,q.sessionEpoch,static_cast<unsigned>(q.service),
            static_cast<unsigned>(q.start),static_cast<unsigned>(q.target),static_cast<unsigned>(q.ceiling),
            q.referenceGuid,q.referenceVersion,q.stateVersion,q.policyVersion,q.copper,
            p.before.money,p.before.rewardedMarkers,p.before.purchasedMarkers,p.before.travelOperation,
            D::Hex(p.before.expansionRaw),p.purchaseEpoch));
        tx->Append(StringFormat("INSERT INTO ip_alt_active_operation(buyer_guid,operation_id) VALUES ({},{})",
            q.buyerGuid,q.operationId));
        tx->Append(StringFormat("UPDATE characters SET money={} WHERE guid={} AND account={} AND deleteDate IS NULL AND money={}",
            p.after.money,q.buyerGuid,q.account,p.before.money));
        D::AssertInTransaction(tx,q.operationId,63,"ROW_COUNT()=1");
        tx->Append(StringFormat("UPDATE character_settings SET data=UNHEX('{}') WHERE guid={}"
            " AND BINARY source=BINARY 'ip_paid_expansion' AND HEX(data)='{}'",
            D::Hex(p.after.expansionRaw),q.buyerGuid,D::Hex(p.before.expansionRaw)));
        D::AssertInTransaction(tx,q.operationId,64,"ROW_COUNT()=1");
        D::AssertInTransaction(tx,q.operationId,61,OwnerWithoutManagedLease(p)+" AND "+
            D::ReservationPredicate(q,p.before,p.purchaseEpoch)+" AND "+ExactSnapshot(p.after));
        return tx;
    }

    // Exact immutable operation identity for this path: both unsigned
    // numeric components, encoded as 16 bytes, never a client string.
    inline std::string TokenSql(Plan const& p)
    {
        return StringFormat("UNHEX(CONCAT(LPAD(HEX({}),16,'0'),LPAD(HEX({}),16,'0')))",
            p.quote.sessionEpoch,p.quote.operationId);
    }

    inline std::string ExactJournal(Plan const& p)
    {
        auto const& q=p.quote;
        auto const& b=p.before;
        return StringFormat("EXISTS (SELECT 1 FROM ip_alt_operation WHERE operation_id={} AND buyer_guid={} AND buyer_account={}"
            " AND session_epoch={} AND service={} AND start_stage={} AND target_stage={} AND ceiling_stage={}"
            " AND reference_guid={} AND reference_revision={} AND state_revision={} AND policy_revision={}"
            " AND charge_copper={} AND before_money={} AND before_rewarded_mask={} AND before_purchased_mask={}"
            " AND before_travel_operation={} AND HEX(before_expansion_raw)='{}' AND purchase_epoch={})",
            q.operationId,q.buyerGuid,q.account,q.sessionEpoch,static_cast<unsigned>(q.service),
            static_cast<unsigned>(q.start),static_cast<unsigned>(q.target),static_cast<unsigned>(q.ceiling),
            q.referenceGuid,q.referenceVersion,q.stateVersion,q.policyVersion,q.copper,b.money,b.rewardedMarkers,
            b.purchasedMarkers,b.travelOperation,D::Hex(b.expansionRaw),p.purchaseEpoch);
    }

    inline std::string Settled(Plan const& p)
    {
        Require(p);
        auto const& q=p.quote;
        return OwnerWithoutManagedLease(p)+" AND "+ExactSnapshot(p.after)+" AND "+ExactJournal(p)+
            StringFormat(" AND NOT EXISTS (SELECT 1 FROM ip_alt_active_operation WHERE buyer_guid={})"
                " AND EXISTS (SELECT 1 FROM ip_alt_resolution WHERE operation_id={} AND buyer_guid={} AND outcome=1"
                " AND write_sequence={} AND write_fence={} AND write_token={})"
                " AND (SELECT COUNT(*) FROM ip_alt_managed_assertion WHERE operation_id={} AND phase IN (60,61,62,63,64,65) AND ok=1)=6",
                q.buyerGuid,q.operationId,q.buyerGuid,q.stateVersion,q.sessionEpoch,TokenSql(p),q.operationId);
    }

    inline CharacterDatabaseTransaction Settlement(Plan const& p,bool ownerReconciled)
    {
        Require(p);
        if (!ownerReconciled) throw std::invalid_argument("owner reconciliation required");
        auto const& q=p.quote;
        auto tx=CharacterDatabase.BeginTransaction();
        D::AssertInTransaction(tx,q.operationId,65,Effect(p,false));
        tx->Append(StringFormat("INSERT INTO ip_alt_resolution(operation_id,buyer_guid,outcome,write_sequence,write_fence,write_token)"
            " VALUES ({},{},1,{},{},{})",q.operationId,q.buyerGuid,q.stateVersion,q.sessionEpoch,TokenSql(p)));
        tx->Append(StringFormat("DELETE FROM ip_alt_active_operation WHERE buyer_guid={} AND operation_id={}",
            q.buyerGuid,q.operationId));
        D::AssertInTransaction(tx,q.operationId,62,"ROW_COUNT()=1 AND "+
            ExactSnapshot(p.after));
        return tx;
    }

    // Only Busy or PreconditionRejected is a pre-submission refusal.
    // Uncertain retains the caller's quarantine; no retry/refund/fallback.
    inline Result Submit(Plan const& p)
    {
        return CharacterDatabase.TryExclusiveIdleTransactionOnce(Fresh(p),Build(p),Effect(p));
    }

    inline Result Finish(Plan const& p,bool ownerReconciled)
    {
        return CharacterDatabase.TryExclusiveIdleTransactionOnce(Effect(p),Settlement(p,ownerReconciled),Settled(p));
    }
}
