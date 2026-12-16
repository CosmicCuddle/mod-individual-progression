#ifndef COSMIC_IP_EXPANSION_PURCHASE_PREPARATION_H
#define COSMIC_IP_EXPANSION_PURCHASE_PREPARATION_H

#include "IndividualProgressionAltPurchaseReadback.h"
#include "IndividualProgressionExpansionPolicy.h"
#include <utility>

namespace IndividualProgressionAltPurchase
{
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

    struct PreparedExpansion
    {
        Quote quote;
        Snapshot before;
        Snapshot after;
        std::uint32_t purchaseEpoch;
    };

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
            !purchaseEpoch || live.guid != durable.guid ||
            live.account != durable.account || live.money != durable.money ||
            live.rewardedMarkers != durable.rewardedMarkers ||
            !durable.expansionRowPresent || live.canonicalReceipt != durable.expansionRaw)
            return std::nullopt;
        auto after = ExpectedAfter(fresh,durable,purchaseEpoch);
        if (!after) return std::nullopt;
        return PreparedExpansion{fresh,durable,std::move(*after),purchaseEpoch};
    }
}

#endif
