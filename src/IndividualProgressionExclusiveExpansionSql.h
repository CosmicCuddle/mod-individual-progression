// CosmicCuddle — purchase-scoped expansion/travel/Vanilla transaction, development only.
// Reuses the existing operation, active slot, assertion and resolution tables.
// Not a second entitlement store. No ordinary save/admission conversion.
// Requires the actual exclusive pool boundary and world-owner quiescence.
// No runtime activation until unknown-outcome quarantine/recovery is implemented.
#pragma once
#include "IndividualProgressionManagedPurchaseSql.h"
#include "IndividualProgressionExpansionPurchasePreparation.h"
#include "IndividualProgressionEarnedDebitAssertion.h"
#include <vector>

namespace IndividualProgressionExclusiveExpansion
{
    namespace P=IndividualProgressionAltPurchase;
    namespace D=IndividualProgressionManagedPurchase::Detail;
    using Acore::StringFormat;
    using Plan=P::PreparedExpansion;
    using Result=decltype(CharacterDatabase)::ExclusiveIdleResult;

    inline bool Vanilla(P::Service service)
    {
        return service==P::Service::NextTier || service==P::Service::Complete;
    }

    inline bool Valid(Plan const& p)
    {
        auto after=P::ExpectedAfter(p.quote,p.before,p.purchaseEpoch);
        bool const travel=p.quote.service==P::Service::Travel;
        bool const expansion=p.quote.service==P::Service::Tbc || p.quote.service==P::Service::Wrath;
        auto const receipt=IndividualProgressionReceiptPolicy::DecodeRaw(p.before.expansionRaw,p.before.expansionRowPresent);
        if (!receipt || (p.quote.service==P::Service::Wrath &&
            receipt.ledger.fields[IndividualProgressionReceiptPolicy::TbcFlag]==IndividualProgressionReceiptPolicy::FlagNone))
            return false;
        return ((expansion && p.quote.ceiling==0) ||
                (travel && p.quote.ceiling>=6 && p.quote.ceiling<=18) ||
                (Vanilla(p.quote.service) && p.quote.target<=7)) &&
            p.purchaseEpoch && after && P::SameSnapshot(*after,p.after) &&
            p.before.expansionRowPresent &&
            bool(IndividualProgressionReceiptPolicy::DecodeRaw(p.before.expansionRaw,true)) &&
            !(p.before.purchasedMarkers & ~uint32(127));
    }

    inline void Require(Plan const& p)
    {
        if (!Valid(p)) throw std::invalid_argument("invalid exclusive purchase plan");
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

    inline std::string LegacyAuthorizationPredicate(uint64 ownReservation=0);
    inline std::string SettledVanillaFinalProof(uint32 guid,uint32 account,uint64 ownReservation=0);

    // The debit itself must independently verify final-stage authority.
    // Keep this in the precondition/phase-60 assertion, not settlement:
    // later revocation never invalidates a purchase already committed.
    inline std::string ExpansionAtConfirmation(Plan const& p,uint64 ownReservation=0)
    {
        auto const& q=p.quote;
        if (q.service!=P::Service::Tbc && q.service!=P::Service::Wrath) return "";
        bool const wrath=q.service==P::Service::Wrath;
        auto audited=StringFormat(
            "EXISTS (SELECT 1 FROM ip_alt_legacy_authorization a JOIN characters c"
            " ON c.guid=a.character_guid AND c.account=a.account_id"
            " WHERE c.guid={} AND c.account={} AND (a.earned_final_mask & {})<>0 AND ({}))",
            q.buyerGuid,q.account,wrath?2u:1u,LegacyAuthorizationPredicate(ownReservation));
        if (wrath) return " AND "+audited;
        // A previously consumed nonrepeatable entry quest is not repaired
        // or reset by selling passage. Require no prior rewarded row.
        return StringFormat(
            " AND ({} OR {}) AND NOT EXISTS (SELECT 1 FROM character_queststatus_rewarded"
            " WHERE guid={} AND quest=10259)",
            audited,SettledVanillaFinalProof(q.buyerGuid,q.account,ownReservation),q.buyerGuid);
    }

    // Audited reference authority is required inside the debit transaction,
    // not just in a menu preview. This verifies a durable lower bound on
    // earned eligibility; the caller must still resolve the exact effective
    // stage, automatic highest/manual identity, caps and useful flightmasters.
    // Natural event authority is not yet supplied by this adapter.
    inline std::string ReferenceAtConfirmation(Plan const& p)
    {
        if (p.quote.service!=P::Service::Travel && !Vanilla(p.quote.service)) return "";
        auto const& q=p.quote;
        return StringFormat(
            " AND EXISTS (SELECT 1 FROM ip_alt_legacy_authorization a JOIN characters c"
            " ON c.guid=a.character_guid AND c.account=a.account_id"
            " WHERE c.guid={} AND c.account={} AND a.ceiling>={} AND ({}))"
            " AND EXISTS (SELECT 1 FROM ip_alt_reference WHERE buyer_guid={} AND revision={}"
            " AND ((mode=0 AND reference_guid IS NULL) OR (mode=1 AND reference_guid={})))",
            q.referenceGuid,q.account,q.ceiling,LegacyAuthorizationPredicate(),
            q.buyerGuid,q.referenceVersion,q.referenceGuid);
    }

    // A detached, exact snapshot of legacy reference candidates. No new
    // earned authority is inferred here. DEV-04 can replace the candidate
    // source when that separate contract is approved and integrated.
    struct ReferenceCandidate
    {
        uint32 guid;
        uint8 ceiling;
        uint64 revision;
        uint32 raw;
        std::optional<std::string> receipt;
        bool operator==(ReferenceCandidate const&) const=default;
    };
    struct ReferenceSelectionGuard
    {
        uint32 buyer,account;
        uint8 mode;
        uint64 preferenceRevision;
        std::vector<ReferenceCandidate> candidates;
        bool operator==(ReferenceSelectionGuard const&) const=default;
    };
    inline std::string ReferenceRawStageSql()
    {
        return "(SELECT COALESCE(MAX(q.quest-66000),0) FROM character_queststatus_rewarded q"
               " WHERE q.guid=c.guid AND q.active=1 AND q.quest BETWEEN 66001 AND 66018)";
    }
    inline std::string ReferenceCandidateSource(uint32 buyer,uint32 account)
    {
        return StringFormat(" FROM characters c JOIN ip_alt_legacy_authorization a ON a.character_guid=c.guid"
            " LEFT JOIN character_settings s ON s.guid=c.guid AND BINARY s.source=BINARY 'ip_paid_expansion'"
            " WHERE c.account={} AND c.guid<>{} AND ({})",account,buyer,LegacyAuthorizationPredicate());
    }
    inline std::optional<ReferenceSelectionGuard> CaptureReferenceSelection(Plan const& p,
        uint64 expectedAuthorityRevision,uint8 progressionLimit)
    {
        namespace R=IndividualProgressionReceiptPolicy;
        auto const& q=p.quote;
        if (!Valid(p) || (!Vanilla(q.service) && q.service!=P::Service::Travel) ||
            !expectedAuthorityRevision) return std::nullopt;
        auto preference=CharacterDatabase.Query("SELECT mode,reference_guid,revision FROM ip_alt_reference"
            " WHERE buyer_guid={}",q.buyerGuid);
        if (!preference || preference->GetRowCount()!=1) return std::nullopt;
        auto* f=preference->Fetch();
        if (f[0].IsNull() || f[2].IsNull()) return std::nullopt;
        uint8 mode=f[0].Get<uint8>();
        if (f[2].Get<uint64>()!=q.referenceVersion || q.referenceVersion==0 ||
            (mode!=0 && mode!=1) ||
            (mode==0 && !f[1].IsNull()) ||
            (mode==1 && (f[1].IsNull() || f[1].Get<uint32>()!=q.referenceGuid)))
            return std::nullopt;
        auto rows=CharacterDatabase.Query("SELECT c.guid,a.ceiling,a.revision,{},s.data{} ORDER BY c.guid LIMIT 257",
            ReferenceRawStageSql(),ReferenceCandidateSource(q.buyerGuid,q.account));
        // The online reader's sentinel occupies one of its 256 rows.
        if (!rows || rows->GetRowCount()>255) return std::nullopt;
        ReferenceSelectionGuard guard{q.buyerGuid,q.account,mode,q.referenceVersion,{}};
        uint32 chosen=0;
        uint8 highest=0;
        uint64 revision=0;
        do
        {
            auto* v=rows->Fetch();
            for (unsigned i=0;i<4;++i) if (v[i].IsNull()) return std::nullopt;
            ReferenceCandidate row{v[0].Get<uint32>(),v[1].Get<uint8>(),v[2].Get<uint64>(),
                v[3].Get<uint32>(),std::nullopt};
            if (!row.guid || row.guid==q.buyerGuid || !row.ceiling || row.ceiling>18 ||
                !row.revision || row.raw<row.ceiling || row.raw>18 ||
                (!guard.candidates.empty() && guard.candidates.back().guid>=row.guid))
                return std::nullopt;
            if (!v[4].IsNull())
            {
                row.receipt=v[4].Get<std::string>();
                if (row.receipt->size()>128) return std::nullopt;
                auto receipt=R::DecodeRaw(*row.receipt,true);
                if (receipt)
                {
                    uint8 effective=IndividualProgressionExpansionPolicy::EffectiveAccountStage(
                        static_cast<uint8>(row.raw),receipt.ledger.fields[R::WrathFlag]!=R::FlagNone);
                    uint8 eligible=std::min(row.ceiling,effective);
                    // Rows sorted by GUID: first highest wins ties.
                    if (eligible && ((mode==0 && eligible>highest) ||
                        (mode==1 && row.guid==q.referenceGuid)))
                    {
                        chosen=row.guid; highest=eligible; revision=row.revision;
                    }
                }
            }
            guard.candidates.push_back(std::move(row));
        } while (rows->NextRow());
        uint8 ceiling=q.service==P::Service::Travel?highest:std::min<uint8>(highest,7);
        if (Vanilla(q.service) && progressionLimit && progressionLimit<ceiling)
            ceiling=progressionLimit;
        if (chosen!=q.referenceGuid || revision!=expectedAuthorityRevision || ceiling!=q.ceiling)
            return std::nullopt;
        return guard;
    }

    // Compare the entire candidate input set under both exclusive SQL
    // preconditions and the transaction's phase assertions. COUNT plus
    // exact per-GUID matches detects additions/removals and changes in
    // eligibility inputs, including a newly higher automatic reference.
    // No client SQL and no new ledger; cancellation/recovery do not depend
    // on the current reference because no new debit is made there.
    inline std::string ExactReferenceSelection(Plan const& p,ReferenceSelectionGuard const* guard)
    {
        if (!guard) return ""; // legacy isolated callers; runtime supplies a guard
        auto const& q=p.quote;
        if ((!Vanilla(q.service) && q.service!=P::Service::Travel) ||
            guard->buyer!=q.buyerGuid || guard->account!=q.account ||
            guard->preferenceRevision!=q.referenceVersion || guard->mode>1 ||
            guard->candidates.empty() || guard->candidates.size()>255)
            return " AND 0";
        auto source=ReferenceCandidateSource(q.buyerGuid,q.account);
        auto predicate=StringFormat(" AND EXISTS (SELECT 1 FROM ip_alt_reference WHERE buyer_guid={}"
            " AND revision={} AND mode={} AND {}) AND (SELECT COUNT(*){})={}",
            q.buyerGuid,q.referenceVersion,static_cast<unsigned>(guard->mode),
            guard->mode==0?"reference_guid IS NULL":StringFormat("reference_guid={}",q.referenceGuid),
            source,guard->candidates.size());
        uint32 prior=0;
        bool selected=false;
        for (auto const& row:guard->candidates)
        {
            if (row.guid<=prior || row.guid==q.buyerGuid || !row.revision ||
                !row.ceiling || row.ceiling>18 || row.raw<row.ceiling || row.raw>18 ||
                (row.receipt && row.receipt->size()>128)) return " AND 0";
            prior=row.guid;
            selected|=row.guid==q.referenceGuid;
            predicate+=StringFormat(" AND EXISTS (SELECT 1{} AND c.guid={} AND a.ceiling={}"
                " AND a.revision={} AND {}={} AND {})",source,row.guid,
                static_cast<unsigned>(row.ceiling),row.revision,ReferenceRawStageSql(),row.raw,
                row.receipt?StringFormat("HEX(s.data)='{}'",D::Hex(*row.receipt)):"s.data IS NULL");
        }
        return selected?predicate:" AND 0";
    }

    // Hidden marker quests only. Never convert a quest in progress into
    // a purchased reward or alter ordinary attunement quest history.
    inline std::string NewMarkersClear(Plan const& p)
    {
        if (!Vanilla(p.quote.service)) return "";
        return StringFormat(
            " AND NOT EXISTS (SELECT 1 FROM character_queststatus WHERE guid={} AND quest BETWEEN {} AND {})",
            p.quote.buyerGuid,66001u+p.quote.start,66000u+p.quote.target);
    }

    inline std::string Fresh(Plan const& p,bool includeAssertionCheck=true)
    {
        Require(p);
        auto const& q=p.quote;
        return OwnerWithoutManagedLease(p)+" AND "+ExactSnapshot(p.before)+
            StringFormat(" AND NOT EXISTS (SELECT 1 FROM ip_alt_active_operation WHERE buyer_guid={})"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_operation WHERE operation_id={})"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_cancel WHERE operation_id={})",
            q.buyerGuid,q.operationId,q.operationId)+ReferenceAtConfirmation(p)+ExpansionAtConfirmation(p)+NewMarkersClear(p)+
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
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_cancel WHERE operation_id={})",
                q.operationId,q.operationId,q.operationId)+" AND "+D::ExactNewProvenance(q)+NewMarkersClear(p)+
            (includeAssertionCheck?StringFormat(" AND (SELECT COUNT(*) FROM ip_alt_managed_assertion"
                " WHERE operation_id={} AND phase IN (60,61,63,64) AND ok=1)=4",q.operationId):"");
    }

    inline std::string OfflineOwner(Plan const& p);

    // Phase 59 is an exclusive pre-debit reservation. Reuse the
    // immutable journal and unique active slot, not a second ledger.
    inline std::string ReservedBefore(Plan const& p,bool includeAssertionCheck=true)
    {
        Require(p);
        auto const& q=p.quote;
        return OwnerWithoutManagedLease(p)+" AND "+ExactSnapshot(p.before)+OfflineOwner(p)+
            " AND "+D::ReservationPredicate(q,p.before,p.purchaseEpoch)+
            (includeAssertionCheck?StringFormat(" AND (SELECT COUNT(*) FROM ip_alt_managed_assertion WHERE operation_id={})=1"
                " AND EXISTS (SELECT 1 FROM ip_alt_managed_assertion WHERE operation_id={} AND phase=59 AND ok=1)",
                q.operationId,q.operationId):"")+
            StringFormat(" AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_reserved_fence WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_effect WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_cancel WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_travel WHERE operation_id={})",
                q.operationId,q.operationId,q.operationId,q.operationId,q.operationId);
    }

    inline void AppendJournal(CharacterDatabaseTransaction& tx,Plan const& p)
    {
        auto const& q=p.quote;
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
    }

    // Read the current operation's assertion rows directly in INSERT SELECT.
    // MySQL disallows selecting the insertion target in a VALUES subquery.
    // The aggregate always yields one row, including for an empty set;
    // a false predicate still aborts via the existing enforced CHECK.
    inline void AssertReservationPhase(CharacterDatabaseTransaction& tx,uint64 operation,
        unsigned phase,bool requireReservation,std::string const& predicate)
    {
        tx->Append(StringFormat(
            "INSERT INTO ip_alt_managed_assertion(operation_id,phase,ok)"
            " SELECT {},{},IF(({}) AND ({}),1,0)"
            " FROM ip_alt_managed_assertion WHERE operation_id={}",
            operation,phase,predicate,requireReservation?
                "COUNT(*)=1 AND COALESCE(SUM(phase=59 AND ok=1),0)=1":"COUNT(*)=0",operation));
    }

    using EarnedAssertion=IndividualProgressionEarnedAuthority::EvidencePredicate::BoundAssertion;
    inline std::string ExactEarnedEvidence(Plan const& p,EarnedAssertion const* evidence)
    {
        if (!evidence) return ""; // existing legacy-only callers; not a natural grant
        auto const& q=p.quote;
        bool const single=q.service==P::Service::Tbc || q.service==P::Service::Wrath;
        return evidence->For(q.operationId,q.buyerGuid,q.account,single);
    }

    inline CharacterDatabaseTransaction ReserveOffline(Plan const& p,ReferenceSelectionGuard const* guard=nullptr,
        EarnedAssertion const* evidence=nullptr)
    {
        Require(p);
        auto tx=CharacterDatabase.BeginTransaction();
        AssertReservationPhase(tx,p.quote.operationId,59,false,Fresh(p,false)+OfflineOwner(p)+ExactReferenceSelection(p,guard)+ExactEarnedEvidence(p,evidence));
        AppendJournal(tx,p);
        return tx;
    }

    inline std::string ReservedAtConfirmation(Plan const& p,bool includeAssertionCheck=true)
    {
        return ReservedBefore(p,includeAssertionCheck)+ReferenceAtConfirmation(p)+
            ExpansionAtConfirmation(p,p.quote.operationId)+NewMarkersClear(p);
    }

    inline CharacterDatabaseTransaction Build(Plan const& p,bool offlineOnly=false,bool preReserved=false,
        ReferenceSelectionGuard const* guard=nullptr,EarnedAssertion const* evidence=nullptr)
    {
        Require(p);
        if (evidence && !preReserved) throw std::invalid_argument("earned evidence requires reserved purchase");
        if (preReserved && !offlineOnly) throw std::invalid_argument("reserved purchase must be offline");
        auto const& q=p.quote;
        auto tx=CharacterDatabase.BeginTransaction();
        if (preReserved)
            AssertReservationPhase(tx,q.operationId,60,true,ReservedAtConfirmation(p,false)+ExactReferenceSelection(p,guard)+ExactEarnedEvidence(p,evidence));
        else
            D::AssertInTransaction(tx,q.operationId,60,Fresh(p,false)+(offlineOnly?OfflineOwner(p):""));
        if (!preReserved) AppendJournal(tx,p);
        tx->Append(StringFormat("UPDATE characters SET money={} WHERE guid={} AND account={} AND deleteDate IS NULL AND money={}",
            p.after.money,q.buyerGuid,q.account,p.before.money));
        D::AssertInTransaction(tx,q.operationId,63,"ROW_COUNT()=1");
        if (q.service==P::Service::Travel)
            tx->Append(StringFormat("INSERT INTO ip_alt_travel(buyer_guid,operation_id,version) VALUES ({},{},1)",
                q.buyerGuid,q.operationId));
        else if (Vanilla(q.service))
        {
            for (unsigned stage=q.start+1; stage<=q.target; ++stage)
            {
                tx->Append(StringFormat("INSERT INTO character_queststatus_rewarded(guid,quest,active) VALUES ({},{},1)",
                    q.buyerGuid,66000+stage));
                tx->Append(StringFormat("INSERT INTO ip_alt_purchased_milestone(buyer_guid,stage,operation_id) VALUES ({},{},{})",
                    q.buyerGuid,stage,q.operationId));
            }
        }
        else
            tx->Append(StringFormat("UPDATE character_settings SET data=UNHEX('{}') WHERE guid={}"
                " AND BINARY source=BINARY 'ip_paid_expansion' AND HEX(data)='{}'",
                D::Hex(p.after.expansionRaw),q.buyerGuid,D::Hex(p.before.expansionRaw)));
        D::AssertInTransaction(tx,q.operationId,64,"ROW_COUNT()=1");
        D::AssertInTransaction(tx,q.operationId,61,OwnerWithoutManagedLease(p)+" AND "+
            D::ReservationPredicate(q,p.before,p.purchaseEpoch)+" AND "+ExactSnapshot(p.after)+
            " AND "+D::ExactNewProvenance(q)+NewMarkersClear(p));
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

    enum class TerminalSlot { Released, Retained };

    inline std::string ActiveSlot(Plan const& p,TerminalSlot slot)
    {
        auto const& q=p.quote;
        return slot==TerminalSlot::Retained
            ? StringFormat(" AND EXISTS (SELECT 1 FROM ip_alt_active_operation WHERE buyer_guid={} AND operation_id={})",q.buyerGuid,q.operationId)
            : StringFormat(" AND NOT EXISTS (SELECT 1 FROM ip_alt_active_operation WHERE buyer_guid={})",q.buyerGuid);
    }

    inline std::string Settled(Plan const& p,TerminalSlot slot=TerminalSlot::Released)
    {
        Require(p);
        auto const& q=p.quote;
        return OwnerWithoutManagedLease(p)+" AND "+ExactSnapshot(p.after)+" AND "+ExactJournal(p)+
            " AND "+D::ExactNewProvenance(q)+NewMarkersClear(p)+
            ActiveSlot(p,slot)+
            StringFormat(" AND EXISTS (SELECT 1 FROM ip_alt_resolution WHERE operation_id={} AND buyer_guid={} AND outcome=1"
                " AND write_sequence={} AND write_fence={} AND write_token={})"
                " AND (SELECT COUNT(*) FROM ip_alt_managed_assertion WHERE operation_id={} AND phase IN (60,61,62,63,64,65) AND ok=1)=6",
                q.operationId,q.buyerGuid,q.stateVersion,q.sessionEpoch,TokenSql(p),q.operationId);
    }

    inline std::string OfflineOwner(Plan const& p)
    {
        return StringFormat(" AND EXISTS (SELECT 1 FROM characters WHERE guid={} AND account={} AND online=0 AND deleteDate IS NULL)",
            p.quote.buyerGuid,p.quote.account);
    }

    inline void AppendSettlement(CharacterDatabaseTransaction& tx,Plan const& p,bool ownerReconciled,bool offlineOnly,
        TerminalSlot slot=TerminalSlot::Released)
    {
        Require(p);
        if (!tx || !ownerReconciled) throw std::invalid_argument("owner reconciliation required");
        auto const& q=p.quote;
        D::AssertInTransaction(tx,q.operationId,65,Effect(p,false)+(offlineOnly?OfflineOwner(p):""));
        tx->Append(StringFormat("INSERT INTO ip_alt_resolution(operation_id,buyer_guid,outcome,write_sequence,write_fence,write_token)"
            " VALUES ({},{},1,{},{},{})",q.operationId,q.buyerGuid,q.stateVersion,q.sessionEpoch,TokenSql(p)));
        if (slot==TerminalSlot::Released)
            tx->Append(StringFormat("DELETE FROM ip_alt_active_operation WHERE buyer_guid={} AND operation_id={}",
                q.buyerGuid,q.operationId));
        // Retained: ROW_COUNT checks the resolution insert; released: the
        // original exact active-slot delete. Both prove the postimage.
        D::AssertInTransaction(tx,q.operationId,62,"ROW_COUNT()=1 AND "+
            ExactSnapshot(p.after)+ActiveSlot(p,slot)+(offlineOnly?OfflineOwner(p):""));
    }

    inline CharacterDatabaseTransaction Settlement(Plan const& p,bool ownerReconciled,bool offlineOnly=false)
    {
        auto tx=CharacterDatabase.BeginTransaction();
        AppendSettlement(tx,p,ownerReconciled,offlineOnly);
        return tx;
    }

    // Recovery read: reconstruct the immutable plan of a retained exclusive
    // purchase operation without relying on previous process memory.
    // Caller must hold startup/admission and all competing character writers
    // across BOTH reads and subsequent recovery. Never interpret nullopt as
    // proof of no operation, no debit, or permission to admit a character.
    // No mutation, refund, entitlement grant, or slot release occurs here.
    enum class RecoveryKind { Expansion, Travel, Vanilla, Any };

    inline std::optional<Plan> ReadPendingJournal(uint32 guid,uint32 account,RecoveryKind kind)
    {
        if (!guid || !account) return std::nullopt;
        auto row=CharacterDatabase.Query(
            "SELECT o.operation_id,o.buyer_guid,o.buyer_account,o.session_epoch,"
            "o.service,o.start_stage,o.target_stage,o.ceiling_stage,o.reference_guid,"
            "o.reference_revision,o.state_revision,o.policy_revision,o.charge_copper,"
            "o.before_money,o.before_rewarded_mask,o.before_purchased_mask,"
            "o.before_travel_operation,o.before_expansion_raw,o.purchase_epoch"
            " FROM ip_alt_active_operation a JOIN ip_alt_operation o"
            " ON o.operation_id=a.operation_id AND o.buyer_guid=a.buyer_guid"
            " WHERE a.buyer_guid={} AND o.buyer_account={}",guid,account);
        if (!row || row->GetRowCount()!=1) return std::nullopt;
        auto* f=row->Fetch();
        for (unsigned i=0;i<19;++i)
            if (f[i].IsNull()) return std::nullopt;
        P::Quote q{f[0].Get<uint64>(),f[1].Get<uint32>(),f[2].Get<uint32>(),
            f[3].Get<uint64>(),static_cast<P::Service>(f[4].Get<uint8>()),
            f[5].Get<uint8>(),f[6].Get<uint8>(),f[7].Get<uint8>(),
            f[8].Get<uint32>(),f[9].Get<uint64>(),f[10].Get<uint64>(),
            f[11].Get<uint64>(),f[12].Get<uint32>()};
        if (q.buyerGuid!=guid || q.account!=account || !P::ValidPriceAndShape(q) ||
            (kind!=RecoveryKind::Any &&
                (kind==RecoveryKind::Travel ? q.service!=P::Service::Travel :
                    kind==RecoveryKind::Vanilla ? !Vanilla(q.service) :
                    (q.service!=P::Service::Tbc && q.service!=P::Service::Wrath))))
            return std::nullopt;
        P::Snapshot before{guid,account,f[13].Get<uint32>(),f[14].Get<uint32>(),
            f[15].Get<uint32>(),f[16].Get<uint64>(),true,f[17].Get<std::string>()};
        uint32 epoch=f[18].Get<uint32>();
        auto after=P::ExpectedAfter(q,before,epoch);
        if (!after) return std::nullopt;
        Plan plan{q,before,*after,epoch};
        if (!Valid(plan)) return std::nullopt;
        return plan;
    }

    inline std::optional<Plan> ReadPendingCommitted(uint32 guid,uint32 account,RecoveryKind kind)
    {
        auto plan=ReadPendingJournal(guid,account,kind);
        if (!plan) return std::nullopt;
        auto proof=CharacterDatabase.Query("SELECT IF(({}),1,0)",Effect(*plan));
        if (!proof || proof->GetRowCount()!=1 || proof->Fetch()[0].IsNull() ||
            proof->Fetch()[0].Get<uint32>()!=1)
            return std::nullopt;
        return plan;
    }

    // Reconstruct a reservation using only durable data. A phase-59
    // journal is not a committed effect. An absent/malformed proof
    // leaves the active slot untouched, never authorizes admission.
    inline std::optional<Plan> ReadPendingUnpaidReservation(uint32 guid,uint32 account,RecoveryKind kind)
    {
        auto plan=ReadPendingJournal(guid,account,kind);
        if (!plan) return std::nullopt;
        auto proof=CharacterDatabase.Query("SELECT IF(({}),1,0)",ReservedBefore(*plan));
        if (!proof || proof->GetRowCount()!=1 || proof->Fetch()[0].IsNull() ||
            proof->Fetch()[0].Get<uint32>()!=1)
            return std::nullopt;
        return plan;
    }

    // Read-only startup diagnostics for the existing exclusive SQL lanes.
    // Not an admission decision or authority to settle/cancel. Even a
    // classified result requires external writer exclusion and revalidation
    // in a separate, explicitly authorized recovery transaction.
    enum class OfflineRecoveryState { Unverified, UnpaidReservation, CommittedEffect };

    struct OfflineRecoveryInspection
    {
        OfflineRecoveryState state=OfflineRecoveryState::Unverified;
        std::optional<Plan> plan;
    };

    inline OfflineRecoveryInspection InspectOfflineRecovery(uint32 guid,uint32 account)
    {
        auto plan=ReadPendingJournal(guid,account,RecoveryKind::Any);
        if (!plan) return {};
        // Both mutually exclusive proofs are evaluated on the same
        // database read. Missing/error/online/changed/unknown state
        // remains Unverified, including a missing active operation.
        auto row=CharacterDatabase.Query("SELECT IF(({}),1,0),IF(({}),1,0)",
            ReservedBefore(*plan),Effect(*plan)+OfflineOwner(*plan));
        if (!row || row->GetRowCount()!=1) return {};
        auto* fields=row->Fetch();
        if (fields[0].IsNull() || fields[1].IsNull()) return {};
        auto unpaid=fields[0].Get<uint32>(), committed=fields[1].Get<uint32>();
        if (unpaid==1 && committed==0)
            return {OfflineRecoveryState::UnpaidReservation,std::move(plan)};
        if (unpaid==0 && committed==1)
            return {OfflineRecoveryState::CommittedEffect,std::move(plan)};
        return {};
    }

    inline std::optional<Plan> ReadPendingCommittedExpansion(uint32 guid,uint32 account)
    {
        return ReadPendingCommitted(guid,account,RecoveryKind::Expansion);
    }

    inline std::optional<Plan> ReadPendingCommittedTravel(uint32 guid,uint32 account)
    {
        return ReadPendingCommitted(guid,account,RecoveryKind::Travel);
    }

    inline std::optional<Plan> ReadPendingCommittedVanilla(uint32 guid,uint32 account)
    {
        return ReadPendingCommitted(guid,account,RecoveryKind::Vanilla);
    }

    // Historical settled ownership, not a current purchase postimage.
    // Spending gold, changing the reference or advancing later must not
    // revoke a settled travel entitlement. The immutable receipt and exact
    // settlement token, not the current reference, remain authoritative.
    inline uint64 ReadSettledTravelOperation(uint32 guid,uint32 account)
    {
        if (!guid || !account) return 0;
        auto row=CharacterDatabase.Query(
            "SELECT t.operation_id FROM ip_alt_travel t"
            " JOIN characters c ON c.guid=t.buyer_guid"
            " JOIN ip_alt_operation o ON o.operation_id=t.operation_id AND o.buyer_guid=t.buyer_guid AND o.buyer_account=c.account"
            " JOIN ip_alt_resolution r ON r.operation_id=o.operation_id AND r.buyer_guid=o.buyer_guid AND r.outcome=1"
            " WHERE c.guid={} AND c.account={} AND c.deleteDate IS NULL AND t.version=1"
            " AND o.service=0 AND o.charge_copper=500000 AND o.start_stage=o.target_stage AND o.before_travel_operation=0"
            " AND o.ceiling_stage BETWEEN 6 AND 18 AND o.reference_guid<>0 AND o.reference_guid<>o.buyer_guid"
            " AND o.reference_revision>0 AND o.state_revision>0 AND o.policy_revision>0 AND o.purchase_epoch>0"
            " AND r.write_sequence=o.state_revision AND r.write_fence=o.session_epoch"
            " AND r.write_token=UNHEX(CONCAT(LPAD(HEX(o.session_epoch),16,'0'),LPAD(HEX(o.operation_id),16,'0')))"
            " AND (SELECT COUNT(*) FROM ip_alt_managed_assertion a WHERE a.operation_id=o.operation_id"
            " AND a.phase IN (60,61,62,63,64,65) AND a.ok=1)=6"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_active_operation a WHERE a.operation_id=o.operation_id)"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_reserved_fence f WHERE f.operation_id=o.operation_id)"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_effect e WHERE e.operation_id=o.operation_id)"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_cancel x WHERE x.operation_id=o.operation_id)"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone m WHERE m.operation_id=o.operation_id)",
            guid,account);
        return row && row->GetRowCount()==1 && !row->Fetch()[0].IsNull()
            ? row->Fetch()[0].Get<uint64>() : 0;
    }

    // E1: valid purchased stage 7 can qualify THIS character for TBC.
    // Not a natural-earned reference ceiling. Verify historical settlement,
    // exact tariff and purchased milestone ownership; current money and
    // selected reference may legitimately change after the purchase.
    // Derived from the same fixed tariff as menu and payment preparation.
    // Stage 7 can only be the final next-tier step or a bundle ending at 7.
    inline std::string FinalVanillaTariffProof()
    {
        namespace T=IndividualProgressionAltTariff;
        std::string sql="(";
        bool first=true;
        for (uint8 start=0;start<7;++start)
            for (auto kind:{T::Kind::Next,T::Kind::Complete})
            {
                auto price=T::MakeQuote(start,7,kind);
                if (!price || price->target!=7) continue;
                if (!first) sql+=" OR ";
                first=false;
                sql+=StringFormat("(o.service={} AND o.start_stage={} AND o.charge_copper={})",
                    static_cast<unsigned>(kind==T::Kind::Next?P::Service::NextTier:P::Service::Complete),
                    static_cast<unsigned>(start),price->total);
            }
        return sql+")";
    }

    inline std::string SettledVanillaFinalProof(uint32 guid,uint32 account,uint64 ownReservation)
    {
        return StringFormat(
            "EXISTS (SELECT 1"
            " FROM ip_alt_purchased_milestone m"
            " JOIN ip_alt_operation o ON o.operation_id=m.operation_id AND o.buyer_guid=m.buyer_guid"
            " JOIN characters c ON c.guid=o.buyer_guid AND c.account=o.buyer_account"
            " JOIN ip_alt_resolution r ON r.operation_id=o.operation_id AND r.buyer_guid=o.buyer_guid AND r.outcome=1"
            " WHERE m.stage=7 AND c.guid={} AND c.account={} AND c.deleteDate IS NULL"
            " AND o.service IN (1,2) AND o.target_stage=7 AND o.start_stage<7"
            " AND EXISTS (SELECT 1 FROM character_queststatus_rewarded q WHERE q.guid=c.guid AND q.quest=66007 AND q.active=1)"
            " AND ((r.write_sequence=o.state_revision AND r.write_fence=o.session_epoch"
            " AND r.write_token=UNHEX(CONCAT(LPAD(HEX(o.session_epoch),16,'0'),LPAD(HEX(o.operation_id),16,'0')))"
            " AND (SELECT COUNT(*) FROM ip_alt_managed_assertion a WHERE a.operation_id=o.operation_id"
            " AND a.phase IN (60,61,62,63,64,65) AND a.ok=1)=6"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_reserved_fence f WHERE f.operation_id=o.operation_id)"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_effect e WHERE e.operation_id=o.operation_id))"
            // Managed settlement has a different exact positive receipt.
            // Neither raw stage7 nor a reserved/effect-only operation is proof.
            " OR (EXISTS (SELECT 1 FROM ip_alt_managed_reserved_fence f JOIN ip_alt_managed_effect e"
            " ON e.operation_id=f.operation_id AND e.buyer_guid=f.buyer_guid AND e.account_id=f.account_id"
            " AND e.lease_epoch=f.lease_epoch AND e.reserved_revision=f.reserved_revision"
            " AND e.effect_revision=f.reserved_revision+1 AND e.claim_token=f.claim_token"
            " WHERE f.operation_id=o.operation_id AND f.buyer_guid=o.buyer_guid AND f.account_id=o.buyer_account"
            " AND f.lease_epoch=o.session_epoch AND f.reserved_revision>=2"
            " AND r.write_sequence=e.effect_revision AND r.write_fence=e.lease_epoch AND r.write_token=e.claim_token)"
            " AND (SELECT COUNT(*) FROM ip_alt_managed_assertion a WHERE a.operation_id=o.operation_id"
            " AND a.phase IN (1,2,3,4,5,6,7,8,20,21,22,23) AND a.ok=1)=12"
            " AND (SELECT COUNT(*) FROM ip_alt_managed_assertion a WHERE a.operation_id=o.operation_id"
            " AND a.phase>10+o.start_stage AND a.phase<=17 AND a.ok=1)=7-o.start_stage))"
            " AND (SELECT COUNT(*) FROM ip_alt_purchased_milestone p WHERE p.operation_id=o.operation_id)=o.target_stage-o.start_stage"
            " AND (SELECT COUNT(*) FROM ip_alt_purchased_milestone p WHERE p.operation_id=o.operation_id"
            " AND p.buyer_guid=o.buyer_guid AND p.stage>o.start_stage AND p.stage<=o.target_stage)=o.target_stage-o.start_stage"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_active_operation a WHERE a.buyer_guid=c.guid AND a.operation_id<>{})"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_active_operation a WHERE a.operation_id=o.operation_id)"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_managed_cancel x WHERE x.operation_id=o.operation_id)"
            " AND o.ceiling_stage=7 AND o.operation_id>0 AND o.session_epoch>0"
            " AND o.reference_guid>0 AND o.reference_guid<>o.buyer_guid"
            " AND o.reference_revision>0 AND o.state_revision>0 AND o.policy_revision>0"
            " AND {})",guid,account,ownReservation,FinalVanillaTariffProof());
    }

    inline bool HasSettledPurchasedVanillaFinal(uint32 guid,uint32 account,uint64 ownReservation=0)
    {
        if (!guid || !account) return false;
        auto schema=CharacterDatabase.Query(
            "SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()"
            " AND TABLE_TYPE='BASE TABLE' AND ENGINE='InnoDB' AND BINARY TABLE_NAME IN ("
            "'ip_alt_operation','ip_alt_purchased_milestone','ip_alt_resolution','ip_alt_managed_assertion',"
            "'ip_alt_managed_reserved_fence','ip_alt_managed_effect','ip_alt_managed_cancel','ip_alt_active_operation')");
        if (!schema || schema->GetRowCount()!=1 || schema->Fetch()[0].IsNull() ||
            schema->Fetch()[0].Get<uint64>()!=8) return false;
        auto row=CharacterDatabase.Query("SELECT IF(({}),1,0)",SettledVanillaFinalProof(guid,account,ownReservation));
        return row && row->GetRowCount()==1 && !row->Fetch()[0].IsNull() && row->Fetch()[0].Get<uint32>()==1;
    }

    struct LegacyAuthorization
    {
        uint8 ceiling=0;
        uint8 earnedFinalMask=0;
        uint64 revision=0;
    };

    inline bool LegacyAuthorizationSchemaPresent()
    {
        auto schema=CharacterDatabase.Query(
            "SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()"
            " AND TABLE_TYPE='BASE TABLE' AND ENGINE='InnoDB' AND BINARY TABLE_NAME IN"
            " ('ip_alt_legacy_authorization','ip_alt_active_operation')");
        return schema && schema->GetRowCount()==1 && !schema->Fetch()[0].IsNull() &&
            schema->Fetch()[0].Get<uint64>()==2;
    }

    // Shared aliases: a=authorization, c=current character. Exact same
    // eligibility predicate for a single buyer or an account candidate list.
    inline std::string LegacyAuthorizationPredicate(uint64 ownReservation)
    {
        return StringFormat(
            "c.deleteDate IS NULL AND c.guid=a.character_guid AND c.account=a.account_id"
            " AND a.revoked=0 AND a.approved_at>0 AND a.revision>0"
            " AND OCTET_LENGTH(a.audit_reference) BETWEEN 1 AND 128"
            " AND a.ceiling BETWEEN 1 AND 18 AND a.earned_final_mask BETWEEN 0 AND 3"
            " AND EXISTS (SELECT 1 FROM character_queststatus_rewarded q WHERE q.guid=c.guid"
            " AND q.quest=66000+a.ceiling AND q.active=1)"
            " AND ((a.earned_final_mask & 1)=0 OR (a.ceiling>=7 AND EXISTS"
            " (SELECT 1 FROM character_queststatus_rewarded q WHERE q.guid=c.guid AND q.quest=66007 AND q.active=1)))"
            " AND ((a.earned_final_mask & 2)=0 OR (a.ceiling>=13 AND EXISTS"
            " (SELECT 1 FROM character_queststatus_rewarded q WHERE q.guid=c.guid AND q.quest=66013 AND q.active=1)))"
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_active_operation p WHERE p.buyer_guid=c.guid AND p.operation_id<>{})",ownReservation);
    }

    // Only explicit, unrevoked audit records can authorize historical
    // progress. No automatic promotion of raw markers or purchased stages.
    // The evidence writer is an owner-approved offline migration, not this
    // runtime reader. Ownership/marker checks are repeated on each read.
    inline std::optional<LegacyAuthorization> ReadLegacyAuthorization(uint32 guid,uint32 account,uint64 ownReservation=0)
    {
        if (!guid || !account) return std::nullopt;
        if (!LegacyAuthorizationSchemaPresent()) return std::nullopt;
        auto row=CharacterDatabase.Query(
            "SELECT a.ceiling,a.earned_final_mask,a.revision"
            " FROM ip_alt_legacy_authorization a"
            " JOIN characters c ON c.guid=a.character_guid AND c.account=a.account_id"
            " WHERE c.guid={} AND c.account={} AND {}",
            guid,account,LegacyAuthorizationPredicate(ownReservation));
        if (!row || row->GetRowCount()!=1) return std::nullopt;
        auto* f=row->Fetch();
        if (f[0].IsNull() || f[1].IsNull() || f[2].IsNull()) return std::nullopt;
        LegacyAuthorization proof{f[0].Get<uint8>(),f[1].Get<uint8>(),f[2].Get<uint64>()};
        if (!proof.ceiling || proof.ceiling>18 || proof.earnedFinalMask>3 || !proof.revision ||
            ((proof.earnedFinalMask&1) && proof.ceiling<7) ||
            ((proof.earnedFinalMask&2) && proof.ceiling<13)) return std::nullopt;
        return proof;
    }

    inline bool HasAuthorizedLegacyFinal(uint32 guid,uint32 account,bool wrath,uint64 ownReservation=0)
    {
        auto proof=ReadLegacyAuthorization(guid,account,ownReservation);
        return proof && (proof->earnedFinalMask & (wrath?2u:1u));
    }

    // Optional offline delivery candidate: a fully detached buyer, saved
    // preimage, and admission/writer exclusion are mandatory external
    // obligations. Neither online=0 nor a boolean proves these conditions.
    // No live call sites; no change to the approved NPC experience.
    // Debit, effects AND settlement commit together; no intermediate
    // committed active slot or stale Player postimage to reconcile.
    inline Result SubmitAndSettleOffline(Plan const& p,bool detachedAndFenced)
    {
        if (!detachedAndFenced || !Valid(p)) return Result::PreconditionRejected;
        auto tx=Build(p,true);
        AppendSettlement(tx,p,true,true);
        return CharacterDatabase.TryExclusiveIdleTransactionOnce(
            Fresh(p)+OfflineOwner(p),tx,Settled(p)+OfflineOwner(p));
    }

    // Operation-scoped SQL contract shared by the existing exclusive
    // dispatcher and the future protected writer dispatcher. No builder
    // submits SQL or establishes writer ownership. Hold is the existing
    // phase-59 journal and active slot, NOT another reservation or ledger.
    enum class OfflineStep { Hold, SettleDebit, Cancel, ReleaseHold };

    struct OfflineStepSql
    {
        OfflineStep step;
        uint32 guid;
        uint64 operation;
        std::string precondition;
        CharacterDatabaseTransaction transaction;
        std::string proof;
    };

    inline OfflineStepSql BuildOfflineHold(Plan const& p,ReferenceSelectionGuard const* guard=nullptr,
        EarnedAssertion const* evidence=nullptr)
    {
        Require(p);
        return {OfflineStep::Hold,p.quote.buyerGuid,p.quote.operationId,
            Fresh(p)+OfflineOwner(p)+ExactReferenceSelection(p,guard)+ExactEarnedEvidence(p,evidence),
            ReserveOffline(p,guard,evidence),ReservedBefore(p)};
    }

    // Phase 59 plus all six exact debit/settlement phases are required
    // on the retained lane, distinguishing it from old non-reserved effects.
    inline std::string ReservedTerminalProof(Plan const& p,TerminalSlot slot)
    {
        return Settled(p,slot)+OfflineOwner(p)+StringFormat(
            " AND (SELECT COUNT(*) FROM ip_alt_managed_assertion WHERE operation_id={})=7"
            " AND EXISTS (SELECT 1 FROM ip_alt_managed_assertion WHERE operation_id={} AND phase=59 AND ok=1)",
            p.quote.operationId,p.quote.operationId);
    }

    inline OfflineStepSql BuildOfflineDebit(Plan const& p,ReferenceSelectionGuard const* guard=nullptr,
        TerminalSlot slot=TerminalSlot::Released,EarnedAssertion const* evidence=nullptr)
    {
        Require(p);
        auto tx=Build(p,true,true,guard,evidence);
        AppendSettlement(tx,p,true,true,slot);
        return {OfflineStep::SettleDebit,p.quote.buyerGuid,p.quote.operationId,
            ReservedAtConfirmation(p)+ExactReferenceSelection(p,guard)+ExactEarnedEvidence(p,evidence),tx,
            slot==TerminalSlot::Retained?ReservedTerminalProof(p,slot):Settled(p)+OfflineOwner(p)};
    }

    // Existing development-only dispatcher. The caller still has to
    // establish detached writer coverage; this is not the new fence API.
    inline Result SubmitExclusiveOfflineStep(OfflineStepSql const& step)
    {
        if (step.step==OfflineStep::ReleaseHold) return Result::PreconditionRejected;
        return CharacterDatabase.TryExclusiveIdleTransactionOnce(
            step.precondition,step.transaction,step.proof);
    }

    // Reserve while detached, before debit. Unknown outcomes must not
    // retry or auto-charge; a committed hold prevents a fresh login.
    inline Result SubmitOfflineReservation(Plan const& p,bool detachedAndFenced,ReferenceSelectionGuard const* guard=nullptr)
    {
        if (!detachedAndFenced || !Valid(p)) return Result::PreconditionRejected;
        return SubmitExclusiveOfflineStep(BuildOfflineHold(p,guard));
    }

    inline Result SubmitReservedAndSettleOffline(Plan const& p,bool detachedAndFenced,ReferenceSelectionGuard const* guard=nullptr)
    {
        if (!detachedAndFenced || !Valid(p)) return Result::PreconditionRejected;
        return SubmitExclusiveOfflineStep(BuildOfflineDebit(p,guard));
    }

    inline std::string CancelledBeforeDebit(Plan const& p,TerminalSlot slot=TerminalSlot::Released)
    {
        Require(p);
        auto const& q=p.quote;
        return OwnerWithoutManagedLease(p)+" AND "+ExactSnapshot(p.before)+OfflineOwner(p)+" AND "+ExactJournal(p)+
            ActiveSlot(p,slot)+
            StringFormat(" AND EXISTS (SELECT 1 FROM ip_alt_resolution WHERE operation_id={} AND buyer_guid={} AND outcome=2"
                " AND write_sequence={} AND write_fence={} AND write_token={})"
                " AND (SELECT COUNT(*) FROM ip_alt_managed_assertion WHERE operation_id={})=2"
                " AND (SELECT COUNT(*) FROM ip_alt_managed_assertion WHERE operation_id={} AND phase IN (58,59) AND ok=1)=2"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone WHERE operation_id={})"
                " AND NOT EXISTS (SELECT 1 FROM ip_alt_travel WHERE operation_id={})",
                q.operationId,q.buyerGuid,q.stateVersion,q.sessionEpoch,TokenSql(p),
                q.operationId,q.operationId,q.operationId,q.operationId);
    }

    // Explicit cancellation only, never automatic retry/refund. Requires
    // unchanged preimage and absence of every debit assertion.
    inline OfflineStepSql BuildOfflineCancel(Plan const& p,TerminalSlot slot=TerminalSlot::Released)
    {
        Require(p);
        auto const& q=p.quote;
        auto tx=CharacterDatabase.BeginTransaction();
        AssertReservationPhase(tx,q.operationId,58,true,ReservedBefore(p,false));
        tx->Append(StringFormat("INSERT INTO ip_alt_resolution(operation_id,buyer_guid,outcome,write_sequence,write_fence,write_token)"
            " VALUES ({},{},2,{},{},{})",q.operationId,q.buyerGuid,q.stateVersion,q.sessionEpoch,TokenSql(p)));
        if (slot==TerminalSlot::Released)
            tx->Append(StringFormat("DELETE FROM ip_alt_active_operation WHERE buyer_guid={} AND operation_id={}",
                q.buyerGuid,q.operationId));
        return {OfflineStep::Cancel,q.buyerGuid,q.operationId,
            ReservedBefore(p),tx,CancelledBeforeDebit(p,slot)};
    }

    // This builder is ONLY for the protected successor-admission API.
    // No raw dispatcher, automatic startup release or second debit.
    enum class RetainedOutcome { Paid, Cancelled };
    inline OfflineStepSql BuildRetainedRelease(Plan const& p,RetainedOutcome outcome)
    {
        Require(p);
        auto const& q=p.quote;
        if (outcome!=RetainedOutcome::Paid && outcome!=RetainedOutcome::Cancelled)
            throw std::invalid_argument("invalid retained resolution");
        auto proof=[&](TerminalSlot slot)
        {
            return outcome==RetainedOutcome::Paid?ReservedTerminalProof(p,slot):CancelledBeforeDebit(p,slot);
        };
        auto tx=CharacterDatabase.BeginTransaction();
        tx->Append(StringFormat("DELETE FROM ip_alt_active_operation WHERE buyer_guid={} AND operation_id={}",
            q.buyerGuid,q.operationId));
        return {OfflineStep::ReleaseHold,q.buyerGuid,q.operationId,
            proof(TerminalSlot::Retained),tx,proof(TerminalSlot::Released)};
    }

    inline Result CancelOfflineReservation(Plan const& p,bool detachedAndFenced)
    {
        if (!detachedAndFenced || !Valid(p)) return Result::PreconditionRejected;
        return SubmitExclusiveOfflineStep(BuildOfflineCancel(p));
    }

    // Shared controlled-relog execution for ALL five services. The
    // caller must independently establish detached owner/writer coverage.
    // BusyBeforeReservation is the only retryable busy outcome; never
    // replay a debit or conceal a retained/uncertain reservation.
    enum class OfflineDelivery { Refused, BusyBeforeReservation, Settled, Retained, Uncertain };

    inline OfflineDelivery DeliverReservedOffline(Plan const& p,bool detachedAndFenced,ReferenceSelectionGuard const* guard=nullptr)
    {
        auto reserved=SubmitOfflineReservation(p,detachedAndFenced,guard);
        if (reserved==Result::Busy) return OfflineDelivery::BusyBeforeReservation;
        if (reserved==Result::Uncertain) return OfflineDelivery::Uncertain;
        if (reserved!=Result::VerifiedCommit) return OfflineDelivery::Refused;
        auto paid=SubmitReservedAndSettleOffline(p,detachedAndFenced,guard);
        if (paid==Result::VerifiedCommit) return OfflineDelivery::Settled;
        if (paid==Result::Uncertain) return OfflineDelivery::Uncertain;
        auto cancelled=CancelOfflineReservation(p,detachedAndFenced);
        if (cancelled==Result::VerifiedCommit) return OfflineDelivery::Refused;
        if (cancelled==Result::Uncertain) return OfflineDelivery::Uncertain;
        return OfflineDelivery::Retained;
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

    // Startup only: the caller must establish that no Player or session
    // owns this character, before network admission and map updates start.
    // Repeat the offline database predicate INSIDE settlement as well.
    // This is not permission to settle a live or detached in-memory owner.
    inline Result FinishOfflineRecovery(Plan const& p,bool noLiveOwner)
    {
        if (!noLiveOwner) return Result::PreconditionRejected;
        return CharacterDatabase.TryExclusiveIdleTransactionOnce(
            Effect(p)+OfflineOwner(p),Settlement(p,true,true),Settled(p)+OfflineOwner(p));
    }
}
