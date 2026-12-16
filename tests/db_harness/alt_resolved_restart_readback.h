// Disposable recovery fixture only. No production ownership takeover.
#pragma once
#include "alt_leased_restart_readback.h"

namespace AltSessionHarness
{
    struct ResolvedRecord
    {
        PendingRecord purchase;
        P::Outcome outcome;
        std::uint64_t finalRevision;
        bool retired;
    };

    inline std::string ExactResolution(PendingRecord const& p,P::Outcome outcome)
    {
        bool committed=outcome==P::Outcome::VerifiedCommit;
        if (!committed && outcome!=P::Outcome::VerifiedNoEffect)
            throw std::invalid_argument("unknown resolution");
        return StringFormat("EXISTS (SELECT 1 FROM ip_alt_resolution WHERE operation_id={}"
            " AND buyer_guid={} AND outcome={} AND write_sequence={} AND write_fence={}"
            " AND write_token=UNHEX('{}'))",p.quote.operationId,p.owner.guid,
            committed?1:2,p.reservedRevision+1,p.quote.sessionEpoch,p.owner.token);
    }

    inline std::string ExactRetirement(ResolvedRecord const& r)
    {
        auto const& p=r.purchase;
        return StringFormat("EXISTS (SELECT 1 FROM harness_alt_lease_release"
            " WHERE epoch={} AND guid={} AND account_id={} AND final_revision={})",
            p.quote.sessionEpoch,p.owner.guid,p.owner.account,r.finalRevision);
    }

    // Exact operation and old epoch, not latest row for GUID. This query
    // returns no usable evidence on failure, partial state or new owner.
    inline std::optional<ResolvedRecord> ReadResolved(std::uint32_t guid,std::uint64_t operation)
    {
        if (!guid || !operation) return std::nullopt;
        auto result=CharacterDatabase.Query(
            "SELECT o.operation_id,o.buyer_guid,o.buyer_account,o.session_epoch,"
            "o.service,o.start_stage,o.target_stage,o.ceiling_stage,o.reference_guid,"
            "o.reference_revision,o.state_revision,o.policy_revision,o.charge_copper,"
            "o.before_money,o.before_rewarded_mask,o.before_purchased_mask,o.before_travel_operation,"
            "o.before_expansion_raw,o.purchase_epoch,f.reserved_revision,"
            "COALESCE(l.revision,t.final_revision),HEX(f.claim_token),r.outcome,"
            "r.write_sequence,r.write_fence,HEX(r.write_token),IF(t.epoch IS NULL,0,1)"
            " FROM ip_alt_operation o JOIN harness_alt_reserved_fence f ON f.operation_id=o.operation_id"
            " AND f.buyer_guid=o.buyer_guid AND f.account_id=o.buyer_account AND f.lease_epoch=o.session_epoch"
            " JOIN harness_alt_lease_epoch e ON e.guid=o.buyer_guid AND e.account_id=o.buyer_account"
            " AND e.epoch=o.session_epoch AND e.claim_token=f.claim_token"
            " JOIN ip_alt_resolution r ON r.operation_id=o.operation_id AND r.buyer_guid=o.buyer_guid"
            " JOIN characters c ON c.guid=o.buyer_guid AND c.account=o.buyer_account"
            " LEFT JOIN harness_alt_lease_active l ON l.guid=o.buyer_guid"
            " LEFT JOIN harness_alt_lease_release t ON t.epoch=e.epoch AND t.guid=e.guid AND t.account_id=e.account_id"
            " WHERE BINARY DATABASE()=BINARY 'ip_paid_harness' AND o.buyer_guid={} AND o.operation_id={}"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_active_operation a WHERE a.buyer_guid=o.buyer_guid)"
            " AND NOT EXISTS (SELECT 1 FROM harness_alt_lease_epoch newer WHERE newer.guid=e.guid AND newer.epoch>e.epoch)"
            " AND ((l.epoch=e.epoch AND l.account_id=e.account_id AND t.epoch IS NULL)"
            " OR (l.epoch IS NULL AND t.epoch=e.epoch))",guid,operation);
        if (!result || result->GetRowCount()!=1) return std::nullopt;
        auto* f=result->Fetch();
        auto p=DecodeRecord(f,guid);
        if (!p) return std::nullopt;
        for (unsigned i=22;i<27;++i)
            if (f[i].IsNull()) return std::nullopt;
        auto outcome=f[22].Get<uint32>();
        if (outcome!=1 && outcome!=2) return std::nullopt;
        auto revision=p->reservedRevision+(outcome==1?2:1);
        if (p->activeRevision!=revision || f[23].Get<uint64>()!=p->reservedRevision+1 ||
            f[24].Get<uint64>()!=p->quote.sessionEpoch ||
            f[25].Get<std::string>()!=p->owner.token || f[26].Get<uint32>()>1)
            return std::nullopt;
        return ResolvedRecord{*p,outcome==1?P::Outcome::VerifiedCommit:P::Outcome::VerifiedNoEffect,
            revision,f[26].Get<uint32>()==1};
    }

    inline std::string ResolvedEffects(ResolvedRecord const& r)
    {
        auto const& p=r.purchase;
        auto after=P::ExpectedAfter(p.quote,p.before,p.purchaseEpoch);
        if (!after || (r.outcome!=P::Outcome::VerifiedCommit && r.outcome!=P::Outcome::VerifiedNoEffect))
            throw std::invalid_argument("invalid resolved purchase");
        bool committed=r.outcome==P::Outcome::VerifiedCommit;
        auto evidence=committed?ExactEffect(p.owner,p.quote,p.reservedRevision)+" AND "+ExactNewProvenance(p.quote):
            StringFormat("NOT EXISTS (SELECT 1 FROM harness_alt_effect WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone WHERE operation_id={})",
                p.quote.operationId,p.quote.operationId);
        return StringFormat("NOT EXISTS (SELECT 1 FROM harness_alt_lease_epoch WHERE guid={} AND epoch>{})",
            p.owner.guid,p.quote.sessionEpoch)+" AND "+ExactReservationFence(p.owner,p.reservedRevision,p.quote)+" AND "+
            ExactResolution(p,r.outcome)+" AND "+ClearOperation(p.owner)+" AND "+evidence+
            " AND "+H::SnapshotPredicate(committed?*after:p.before);
    }

    // Positive result only. Missing/failed SELECT does not mean retired.
    inline bool ObserveResolved(ResolvedRecord const& r)
    {
        auto const& p=r.purchase;
        auto lease=r.retired?ExactRetirement(r)+StringFormat(
            " AND NOT EXISTS (SELECT 1 FROM harness_alt_lease_active WHERE guid={})",p.owner.guid):
            OwnedActive(p.owner,r.finalRevision)+" AND NOT ("+ExactRetirement(r)+")";
        auto result=CharacterDatabase.Query("SELECT IF(BINARY DATABASE()=BINARY 'ip_paid_harness' AND ({}),1,0)",
            lease+" AND "+ResolvedEffects(r));
        return result && result->GetRowCount()==1 && !result->Fetch()[0].IsNull() &&
            result->Fetch()[0].Get<uint32>()==1;
    }

    // Atomic retirement checks resolved effects again while holding lease.
    // Only after the exclusive fixture's prior process has exited.
    inline CharacterDatabaseTransaction RetireResolved(ResolvedRecord const& r)
    {
        if (r.retired) throw std::invalid_argument("already retired");
        auto const& p=r.purchase;
        if (r.finalRevision!=p.reservedRevision+(r.outcome==P::Outcome::VerifiedCommit?2:1))
            throw std::invalid_argument("invalid final revision");
        auto tx=CharacterDatabase.BeginTransaction();
        tx->Append(StringFormat("DELETE FROM harness_alt_lease_active WHERE guid={} AND account_id={}"
            " AND epoch=({}) AND revision={} AND BINARY DATABASE()=BINARY 'ip_paid_harness' AND {}",
            p.owner.guid,p.owner.account,ExactEpoch(p.owner),r.finalRevision,ClearOperation(p.owner)));
        Assert(tx,p.owner,3,"ROW_COUNT()=1");
        Assert(tx,p.owner,4,ResolvedEffects(r));
        tx->Append(StringFormat("INSERT INTO harness_alt_lease_release(epoch,guid,account_id,final_revision)"
            " VALUES ({},{},{},{})",p.quote.sessionEpoch,p.owner.guid,p.owner.account,r.finalRevision));
        Assert(tx,p.owner,5,ExactRetirement(r));
        return tx;
    }
}
