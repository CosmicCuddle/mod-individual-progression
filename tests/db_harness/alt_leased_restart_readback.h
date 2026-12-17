// Disposable recovery reader. Does not acquire or transfer production
// ownership. Only the isolated harness, after its previous process exited,
// may consume this evidence. No live database access or Player mutations.
#pragma once
#include "alt_leased_purchase_lifecycle.h"
#include "QueryResult.h"
#include "Field.h"
#include <optional>

namespace AltSessionHarness
{
    struct PendingRecord
    {
        Owner owner;
        P::Quote quote{};
        P::Snapshot before;
        std::uint64_t reservedRevision = 0;
        std::uint64_t activeRevision = 0;
        std::uint32_t purchaseEpoch = 0;
    };

    // Shared decoder for exact immutable operation records. Current revision
    // interpretation belongs to the pending or resolved reader, not decoding.
    inline std::optional<PendingRecord> DecodeRecord(Field* f,std::uint32_t guid)
    {

        for (unsigned i=0;i<22;++i)
            if (i!=17 && f[i].IsNull()) return std::nullopt;
        auto service=f[4].Get<uint32>();
        auto start=f[5].Get<uint32>(),target=f[6].Get<uint32>(),ceiling=f[7].Get<uint32>();
        if (service>4 || start>18 || target>18 || ceiling>18) return std::nullopt;
        PendingRecord p;
        p.owner={f[1].Get<uint32>(),f[2].Get<uint32>(),f[21].Get<std::string>()};
        p.quote={f[0].Get<uint64>(),p.owner.guid,p.owner.account,f[3].Get<uint64>(),
            static_cast<P::Service>(service),static_cast<uint8_t>(start),
            static_cast<uint8_t>(target),static_cast<uint8_t>(ceiling),
            f[8].Get<uint32>(),f[9].Get<uint64>(),f[10].Get<uint64>(),f[11].Get<uint64>(),f[12].Get<uint32>()};
        p.before={p.owner.guid,p.owner.account,f[13].Get<uint32>(),f[14].Get<uint32>(),
            f[15].Get<uint32>(),f[16].Get<uint64>(),!f[17].IsNull(),
            f[17].IsNull()?std::string():f[17].Get<std::string>()};
        p.purchaseEpoch=f[18].Get<uint32>();
        p.reservedRevision=f[19].Get<uint64>();
        p.activeRevision=f[20].Get<uint64>();
        if (p.owner.guid!=guid || !p.purchaseEpoch || p.reservedRevision<2 ||
            !ValidLeaseQuote(p.owner,p.reservedRevision,p.quote) ||
            !P::ExpectedAfter(p.quote,p.before,p.purchaseEpoch))
            return std::nullopt;
        return p;
    }
    // Restore exact original quote and preimage from immutable records,
    // not from a newly calculated price, mutable revision or live cache.
    inline std::optional<PendingRecord> ReadPending(std::uint32_t guid, bool fencedRejection=false)
    {
        if (!guid) return std::nullopt;
        auto result = CharacterDatabase.Query(
            "SELECT o.operation_id,o.buyer_guid,o.buyer_account,o.session_epoch,"
            "o.service,o.start_stage,o.target_stage,o.ceiling_stage,o.reference_guid,"
            "o.reference_revision,o.state_revision,o.policy_revision,o.charge_copper,"
            "o.before_money,o.before_rewarded_mask,o.before_purchased_mask,o.before_travel_operation,"
            "o.before_expansion_raw,o.purchase_epoch,f.reserved_revision,l.revision,HEX(f.claim_token)"
            " FROM ip_alt_active_operation a JOIN ip_alt_operation o"
            " ON o.operation_id=a.operation_id AND o.buyer_guid=a.buyer_guid"
            " JOIN harness_alt_reserved_fence f ON f.operation_id=o.operation_id"
            " AND f.buyer_guid=o.buyer_guid AND f.account_id=o.buyer_account AND f.lease_epoch=o.session_epoch"
            " JOIN harness_alt_lease_active l ON l.guid=o.buyer_guid AND l.account_id=o.buyer_account"
            " AND l.epoch=o.session_epoch"
            " JOIN harness_alt_lease_epoch e ON e.guid=l.guid AND e.account_id=l.account_id"
            " AND e.epoch=l.epoch AND e.claim_token=f.claim_token"
            " JOIN characters c ON c.guid=o.buyer_guid AND c.account=o.buyer_account"
            " WHERE BINARY DATABASE()=BINARY 'ip_paid_harness' AND a.buyer_guid={}"
            " AND (({}=0 AND NOT EXISTS (SELECT 1 FROM ip_alt_resolution r WHERE r.operation_id=o.operation_id))"
            " OR ({}=1 AND EXISTS (SELECT 1 FROM ip_alt_resolution r WHERE r.operation_id=o.operation_id"
            " AND r.buyer_guid=o.buyer_guid AND r.outcome=2 AND r.write_sequence=f.reserved_revision+1"
            " AND r.write_fence=o.session_epoch AND r.write_token=f.claim_token)))",guid,
            fencedRejection?1:0,fencedRejection?1:0);
        if (!result || result->GetRowCount()!=1) return std::nullopt;
        auto p=DecodeRecord(result->Fetch(),guid);
        if (!p || (fencedRejection ? p->activeRevision!=p->reservedRevision+1 :
            (p->activeRevision!=p->reservedRevision && p->activeRevision!=p->reservedRevision+1)))
            return std::nullopt;
        return p;
    }

    // Reconstruct the exact fenced rejection with its active slot still
    // present. A resolved journal alone does not prove slot release.
    inline std::optional<PendingRecord> ReadFencedRejection(std::uint32_t guid)
    {
        auto p=ReadPending(guid,true);
        if (!p) return std::nullopt;
        auto result=CharacterDatabase.Query("SELECT IF(BINARY DATABASE()=BINARY 'ip_paid_harness' AND ({}),1,0)",
            ExactFencedRejection(p->owner,p->reservedRevision,p->quote,p->before));
        if (!result || result->GetRowCount()!=1 || result->Fetch()[0].IsNull() || result->Fetch()[0].Get<uint32>()!=1)
            return std::nullopt;
        return p;
    }

    // A positive read is a candidate only. ResolveFixture repeats all
    // predicates within the transaction under its exact lease revision.
    // Query failure/missing/inconsistent evidence cannot authorize release.
    inline P::Outcome ObservePending(PendingRecord const& p)
    {
        auto after=P::ExpectedAfter(p.quote,p.before,p.purchaseEpoch);
        if (!after || p.reservedRevision<2 ||
            !ValidLeaseQuote(p.owner,p.reservedRevision,p.quote))
            return P::Outcome::Unknown;
        auto shared=H::ReservationPredicate(p.quote,p.before,p.purchaseEpoch)+" AND "+
            ExactReservationFence(p.owner,p.reservedRevision,p.quote)+" AND ";
        auto committed=shared+OwnedActive(p.owner,p.reservedRevision+1)+" AND "+
            ExactEffect(p.owner,p.quote,p.reservedRevision)+" AND "+
            ExactNewProvenance(p.quote)+" AND "+H::SnapshotPredicate(*after);
        auto rejected=shared+OwnedActive(p.owner,p.reservedRevision)+" AND "+
            StringFormat("NOT EXISTS (SELECT 1 FROM harness_alt_effect WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone WHERE operation_id={})",
                p.quote.operationId,p.quote.operationId)+" AND "+H::SnapshotPredicate(p.before);
        auto result=CharacterDatabase.Query(
            "SELECT IF(BINARY DATABASE()=BINARY 'ip_paid_harness' AND ({}),1,0),"
            "IF(BINARY DATABASE()=BINARY 'ip_paid_harness' AND ({}),1,0)",committed,rejected);
        if (!result || result->GetRowCount()!=1) return P::Outcome::Unknown;
        auto* f=result->Fetch();
        if (f[0].IsNull() || f[1].IsNull()) return P::Outcome::Unknown;
        bool c=f[0].Get<uint32>()==1, r=f[1].Get<uint32>()==1;
        if (c==r) return P::Outcome::Unknown;
        return c?P::Outcome::VerifiedCommit:P::Outcome::VerifiedNoEffect;
    }
}
