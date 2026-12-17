// Disposable recovery only: never infer production ownership from this.
#pragma once
#include "alt_leased_restart_readback.h"

namespace AltSessionHarness
{
    struct CancelledRecord
    {
        Owner owner;
        P::Snapshot before;
        uint64_t operation;
        uint64_t lease;
        uint64_t originalRevision;
        bool retired;
    };

    inline std::string CancelledEffects(CancelledRecord const& r)
    {
        P::Quote identity{};
        identity.operationId=r.operation;
        return ExactCancellationJournal(r.owner,r.originalRevision,r.operation,r.lease,r.before)+
            " AND "+ClearOperation(r.owner)+" AND "+NoReservation(identity)+" AND "+H::SnapshotPredicate(r.before)+
            StringFormat(" AND NOT EXISTS (SELECT 1 FROM harness_alt_lease_epoch WHERE guid={} AND epoch>{})",r.owner.guid,r.lease);
    }

    inline std::string CancelledRetirement(CancelledRecord const& r)
    {
        return StringFormat("EXISTS (SELECT 1 FROM harness_alt_lease_release WHERE epoch={} AND guid={}"
            " AND account_id={} AND final_revision={})",r.lease,r.owner.guid,r.owner.account,r.originalRevision+1);
    }

    inline bool ObserveCancelled(CancelledRecord const& r)
    {
        if (!Valid(r.owner) || !r.operation || !r.lease || !r.originalRevision ||
            r.originalRevision==std::numeric_limits<uint64_t>::max() ||
            r.before.guid!=r.owner.guid || r.before.account!=r.owner.account) return false;
        auto lease=r.retired?CancelledRetirement(r)+StringFormat(
            " AND NOT EXISTS (SELECT 1 FROM harness_alt_lease_active WHERE guid={})",r.owner.guid):
            OwnedActive(r.owner,r.originalRevision+1)+" AND NOT ("+CancelledRetirement(r)+")";
        auto result=CharacterDatabase.Query("SELECT IF(BINARY DATABASE()=BINARY 'ip_paid_harness' AND ({}),1,0)",
            lease+" AND "+CancelledEffects(r));
        return result && result->GetRowCount()==1 && !result->Fetch()[0].IsNull() && result->Fetch()[0].Get<uint32>()==1;
    }

    inline std::optional<CancelledRecord> ReadCancelled(std::uint32_t guid,std::uint64_t operation)
    {
        if (!guid || !operation) return std::nullopt;
        auto result=CharacterDatabase.Query(
            "SELECT j.buyer_guid,j.account_id,HEX(j.claim_token),j.operation_id,j.lease_epoch,"
            "j.original_revision,j.cancelled_revision,j.before_money,j.before_rewarded_mask,j.before_purchased_mask,"
            "j.before_travel_operation,j.before_expansion_raw,IF(t.epoch IS NULL,0,1)"
            " FROM harness_alt_reservation_cancel j JOIN harness_alt_lease_epoch e"
            " ON e.guid=j.buyer_guid AND e.account_id=j.account_id AND e.epoch=j.lease_epoch AND e.claim_token=j.claim_token"
            " JOIN characters c ON c.guid=j.buyer_guid AND c.account=j.account_id"
            " LEFT JOIN harness_alt_lease_active l ON l.guid=e.guid"
            " LEFT JOIN harness_alt_lease_release t ON t.epoch=e.epoch AND t.guid=e.guid AND t.account_id=e.account_id"
            " WHERE BINARY DATABASE()=BINARY 'ip_paid_harness' AND j.buyer_guid={} AND j.operation_id={}"
            " AND ((l.epoch=e.epoch AND l.account_id=e.account_id AND l.revision=j.cancelled_revision AND t.epoch IS NULL)"
            " OR (l.epoch IS NULL AND t.epoch=e.epoch AND t.final_revision=j.cancelled_revision))"
            " AND NOT EXISTS (SELECT 1 FROM harness_alt_lease_epoch newer WHERE newer.guid=e.guid AND newer.epoch>e.epoch)",guid,operation);
        if (!result || result->GetRowCount()!=1) return std::nullopt;
        auto* f=result->Fetch();
        for (unsigned i=0;i<13;++i) if (i!=11 && f[i].IsNull()) return std::nullopt;
        Owner owner{f[0].Get<uint32>(),f[1].Get<uint32>(),f[2].Get<std::string>()};
        auto rev=f[5].Get<uint64>();
        if (owner.guid!=guid || f[3].Get<uint64>()!=operation || !rev || rev==std::numeric_limits<uint64_t>::max() ||
            f[6].Get<uint64>()!=rev+1 || f[12].Get<uint32>()>1) return std::nullopt;
        CancelledRecord r{owner,{owner.guid,owner.account,f[7].Get<uint32>(),f[8].Get<uint32>(),f[9].Get<uint32>(),
            f[10].Get<uint64>(),!f[11].IsNull(),f[11].IsNull()?std::string():f[11].Get<std::string>()},
            operation,f[4].Get<uint64>(),rev,f[12].Get<uint32>()==1};
        return ObserveCancelled(r)?std::optional<CancelledRecord>(r):std::nullopt;
    }

    // Recheck cancellation evidence in the same transaction as retirement.
    // Only after exclusive fixture ownership and external drain proof.
    inline CharacterDatabaseTransaction RetireCancelled(CancelledRecord const& r,bool fixtureDrained)
    {
        if (!fixtureDrained || r.retired || !Valid(r.owner) || !r.originalRevision ||
            r.originalRevision==std::numeric_limits<uint64_t>::max())
            throw std::invalid_argument("invalid cancelled retirement");
        auto tx=CharacterDatabase.BeginTransaction();
        tx->Append(StringFormat("DELETE FROM harness_alt_lease_active WHERE guid={} AND account_id={}"
            " AND epoch=({}) AND revision={} AND BINARY DATABASE()=BINARY 'ip_paid_harness' AND {}",
            r.owner.guid,r.owner.account,ExactEpoch(r.owner),r.originalRevision+1,ClearOperation(r.owner)));
        Assert(tx,r.owner,3,"ROW_COUNT()=1");
        Assert(tx,r.owner,4,CancelledEffects(r));
        tx->Append(StringFormat("INSERT INTO harness_alt_lease_release(epoch,guid,account_id,final_revision)"
            " VALUES ({},{},{},{})",r.lease,r.owner.guid,r.owner.account,r.originalRevision+1));
        Assert(tx,r.owner,5,CancelledRetirement(r));
        return tx;
    }
}
