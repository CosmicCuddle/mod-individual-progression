#ifndef COSMIC_IP_EXPANSION_PURCHASE_PREPARATION_H
#define COSMIC_IP_EXPANSION_PURCHASE_PREPARATION_H

#include "IndividualProgressionAltPurchaseReadback.h"
#include "IndividualProgressionExpansionPolicy.h"
#include <utility>
#include <limits>

namespace IndividualProgressionAltPurchase
{
    // An experimental snapshot supplies the initial RAW receipt once.
    // Later rebind/worldport uses the previously validated IP cache as
    // source, never historic login bytes or a fresh unordered DB read.
    // Missing, invalid or mismatched state is never commissioned here.
    inline IndividualProgressionReceiptPolicy::Decoded DecodeMatchingReceipt(
        std::string_view sourceRaw, bool sourcePresent,
        std::string_view playerRaw, bool playerPresent)
    {
        namespace R = IndividualProgressionReceiptPolicy;
        auto decoded = R::DecodeRaw(sourceRaw,sourcePresent);
        if (decoded && (!playerPresent || sourceRaw != playerRaw))
            return {R::Status::Inconsistent,{}};
        return decoded;
    }

    // Captured from the exact live Player on its owning context, while
    // ALL conflicting writers are held. Provenance/travel come from the
    // separate authoritative durable snapshot, never inferred from quests.
    struct LiveExpansionPreimage
    {
        std::uint32_t guid;
        std::uint32_t account;
        std::uint32_t money;
        std::uint32_t rewardedMarkers;
        std::string canonicalReceipt;
    };

    // Validate purchase-owned preimage only. Purchased-marker and travel
    // values are carried forward, not used to certify a reference's history.
    inline bool MatchesExpansionPreimage(Snapshot const& durable, LiveExpansionPreimage const& live)
    {
        constexpr std::uint32_t validMarkers=(std::uint32_t(1)<<18)-1;
        return durable.guid && durable.account && durable.guid==live.guid &&
            durable.account==live.account && durable.money==live.money &&
            !(durable.rewardedMarkers&~validMarkers) &&
            !(durable.purchasedMarkers&~durable.rewardedMarkers) &&
            !(durable.purchasedMarkers&~std::uint32_t(127)) &&
            durable.rewardedMarkers==live.rewardedMarkers &&
            durable.expansionRowPresent && durable.expansionRaw==live.canonicalReceipt &&
            bool(IndividualProgressionReceiptPolicy::DecodeRaw(durable.expansionRaw,true));
    }

    struct PreparedExpansion
    {
        Quote quote;
        Snapshot before;
        Snapshot after;
        std::uint32_t purchaseEpoch;
    };

    // Construct the actual purchase plan from an issued confirmation
    // identity and a freshly verified server offer. No mutation here.
    // Caller must still match the identity to the current owner callback.
    inline std::optional<PreparedExpansion> PrepareConfirmedRelog(
        std::uint64_t operation,std::uint64_t epoch,std::uint64_t sequence,
        std::uint32_t guid,std::uint32_t account,Service service,
        std::uint8_t start,std::uint8_t target,std::uint8_t ceiling,
        std::uint32_t reference,std::uint64_t preferenceRevision,
        std::uint32_t copper,Snapshot const& before,std::uint32_t purchaseEpoch)
    {
        if (!purchaseEpoch || operation==epoch ||
            !before.expansionRowPresent ||
            !IndividualProgressionReceiptPolicy::DecodeRaw(before.expansionRaw,true))
            return std::nullopt;
        if ((service==Service::Tbc || service==Service::Wrath) && ceiling)
            return std::nullopt;
        if (service==Service::Travel && (ceiling<6 || ceiling>18))
            return std::nullopt;
        Quote q{operation,guid,account,epoch,service,start,target,ceiling,
            reference,preferenceRevision,sequence,ControlledRelogPolicyRevision,copper};
        auto after=ExpectedAfter(q,before,purchaseEpoch);
        if (!after) return std::nullopt;
        return PreparedExpansion{q,before,std::move(*after),purchaseEpoch};
    }

    // Side-effect-free preparation only. The adapter must produce fresh
    // server-side quote revisions and verify durable ownership, reservation
    // exclusion, and exact DB preimage under its writer fence. No success
    // message or payment is authorized by this result.
    inline std::optional<PreparedExpansion> PrepareExpansion(
        Quote const& shown, Quote const& fresh, Snapshot const& durable,
        LiveExpansionPreimage const& live,
        IndividualProgressionExpansionPolicy::PurchaseResult eligibility,
        std::uint32_t purchaseEpoch)
    {
        namespace E = IndividualProgressionExpansionPolicy;
        if (eligibility != E::PurchaseResult::Success ||
            !SameQuote(shown,fresh) ||
            (fresh.service != Service::Tbc && fresh.service != Service::Wrath) ||
            !purchaseEpoch || !MatchesExpansionPreimage(durable,live))
            return std::nullopt;
        auto after = ExpectedAfter(fresh,durable,purchaseEpoch);
        if (!after) return std::nullopt;
        return PreparedExpansion{fresh,durable,std::move(*after),purchaseEpoch};
    }

    // Final delivery must observe the already reconciled live state. Never
    // repair a mismatch, repeat the debit or award another stage here.
    inline bool MatchesExpansionDelivery(PreparedExpansion const& plan,
        Outcome outcome, LiveExpansionPreimage const& live,bool nativeReference=false)
    {
        auto expected=ExpectedAfter(plan.quote,plan.before,plan.purchaseEpoch);
        if (!expected || !SameSnapshot(*expected,plan.after) ||
            (!nativeReference && plan.quote.service!=Service::Tbc && plan.quote.service!=Service::Wrath) ||
            (outcome!=Outcome::VerifiedCommit && outcome!=Outcome::VerifiedNoEffect))
            return false;
        auto const& image=outcome==Outcome::VerifiedCommit?plan.after:plan.before;
        return image.expansionRowPresent && live.guid==image.guid && live.account==image.account &&
            live.money==image.money && live.rewardedMarkers==image.rewardedMarkers &&
            live.canonicalReceipt==image.expansionRaw;
    }

    // Evidence must come from the matched durable adapter, not a gossip
    // request, successful callback, timeout, or caller-invented revision.
    struct ExpansionSettlement
    {
        std::uint64_t operationId;
        std::uint32_t guid;
        std::uint32_t account;
        std::uint64_t sessionEpoch;
        std::uint64_t originalRevision;
        std::uint64_t observedRevision;
        Outcome outcome;
        bool exactJournal;
        bool currentOwnerAndWriterFence;
        bool reservationIdentityVerified;
    };

    // A non-mutating authorization to PREPARE reconciliation. It never
    // grants access, acknowledges memory recovery, or releases the lane.
    // For commits, inspect the effect under its still-held reservation
    // (+2 from pre-reservation). For rejection, require positive durable
    // no-effect settlement (+2), not absence of an effect journal alone.
    inline bool CanPrepareReconciliation(PreparedExpansion const& plan,
        ExpansionSettlement const& evidence, Snapshot const& observed,
        LiveExpansionPreimage const& live,bool nativeReference=false)
    {
        auto const expected = ExpectedAfter(plan.quote,plan.before,plan.purchaseEpoch);
        if (!expected || !SameSnapshot(*expected,plan.after) ||
            (!nativeReference && plan.quote.service != Service::Tbc && plan.quote.service != Service::Wrath) ||
            evidence.operationId != plan.quote.operationId ||
            evidence.guid != plan.quote.buyerGuid ||
            evidence.account != plan.quote.account ||
            evidence.sessionEpoch != plan.quote.sessionEpoch ||
            !evidence.originalRevision ||
            evidence.originalRevision > std::numeric_limits<std::uint64_t>::max()-2 ||
            evidence.observedRevision != evidence.originalRevision+2 ||
            !evidence.exactJournal || !evidence.currentOwnerAndWriterFence ||
            !evidence.reservationIdentityVerified)
            return false;
        if (live.guid != plan.before.guid || live.account != plan.before.account ||
            live.money != plan.before.money || live.rewardedMarkers != plan.before.rewardedMarkers ||
            live.canonicalReceipt != plan.before.expansionRaw)
            return false; // do not repair unexpected live state by overwriting it
        if (evidence.outcome == Outcome::VerifiedCommit)
            return SameSnapshot(observed,plan.after);
        if (evidence.outcome == Outcome::VerifiedNoEffect)
            return SameSnapshot(observed,plan.before);
        return false;
    }
}

#endif
