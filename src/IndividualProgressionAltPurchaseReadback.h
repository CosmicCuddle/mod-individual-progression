#ifndef COSMIC_IP_ALT_PURCHASE_READBACK_H
#define COSMIC_IP_ALT_PURCHASE_READBACK_H

#include "IndividualProgressionAltPurchaseContract.h"
#include "IndividualProgressionReceiptPolicy.h"
#include <optional>
#include <string>

namespace IndividualProgressionAltPurchase
{
    // Snapshot taken only under the ordered admission fence. The real
    // adapter must independently establish row uniqueness and ownership,
    // exact write-log/journal identity, active quest state and provenance.
    // No DB calls, no writes, no caller-supplied "commit succeeded" shortcut.
    struct Snapshot
    {
        std::uint32_t guid = 0;
        std::uint32_t account = 0;
        std::uint32_t money = 0;
        std::uint32_t rewardedMarkers = 0; // bit (stage-1), stages 1..18
        std::uint32_t purchasedMarkers = 0; // independently recorded provenance
        std::uint64_t travelOperation = 0; // 0 = unowned
        bool expansionRowPresent = false;
        std::string expansionRaw;
    };

    constexpr std::uint32_t StageBit(std::uint8_t stage)
    {
        return stage >= 1 && stage <= 18 ? (std::uint32_t(1) << (stage - 1)) : 0;
    }

    constexpr std::uint8_t HighestStage(std::uint32_t markers)
    {
        for (std::uint8_t i = 18; i > 0; --i)
            if (markers & StageBit(i))
                return i;
        return 0;
    }

    inline bool SameSnapshot(Snapshot const& a, Snapshot const& b)
    {
        return a.guid == b.guid && a.account == b.account && a.money == b.money &&
            a.rewardedMarkers == b.rewardedMarkers &&
            a.purchasedMarkers == b.purchasedMarkers &&
            a.travelOperation == b.travelOperation &&
            a.expansionRowPresent == b.expansionRowPresent &&
            a.expansionRaw == b.expansionRaw;
    }

    // Construct the expected purchase-owned delta, without modifying live
    // objects or repairing historical missing markers. Reject malformed
    // preconditions; no new receipt commissioning in this helper.
    inline std::optional<Snapshot> ExpectedAfter(Quote const& q, Snapshot const& before,
        std::uint32_t purchaseEpoch)
    {
        namespace R = IndividualProgressionReceiptPolicy;
        constexpr std::uint32_t validMarkers = (std::uint32_t(1) << 18) - 1;
        if (!ValidPriceAndShape(q) || before.guid != q.buyerGuid ||
            before.account != q.account || before.money < q.copper ||
            (before.rewardedMarkers & ~validMarkers) ||
            (before.purchasedMarkers & ~before.rewardedMarkers) ||
            HighestStage(before.rewardedMarkers) != q.start ||
            (!before.expansionRowPresent && !before.expansionRaw.empty()))
            return std::nullopt;

        Snapshot expected = before;
        expected.money -= q.copper;
        switch (q.service)
        {
            case Service::Travel:
                if (before.travelOperation) return std::nullopt;
                expected.travelOperation = q.operationId;
                break;
            case Service::NextTier:
            case Service::Complete:
                for (auto stage = q.start + 1; stage <= q.target; ++stage)
                {
                    auto bit = StageBit(static_cast<std::uint8_t>(stage));
                    expected.rewardedMarkers |= bit;
                    expected.purchasedMarkers |= bit;
                }
                break;
            case Service::Tbc:
            case Service::Wrath:
            {
                auto decoded = R::DecodeRaw(before.expansionRaw, before.expansionRowPresent);
                if (!decoded || !R::RecordPurchase(decoded.ledger,
                    q.service == Service::Tbc ? R::Era::Tbc : R::Era::Wrath,
                    q.copper, purchaseEpoch))
                    return std::nullopt;
                expected.expansionRaw = R::Serialize(decoded.ledger);
                break;
            }
            default:
                return std::nullopt;
        }
        return expected;
    }

    // Exact purchase-owned effect match only. NOT an authorization to
    // grant: journal/fence/quest status/other writer and memory proof must
    // still be checked. A later ordinary save is not this snapshot.
    inline bool MatchesCommittedEffects(Quote const& q, Snapshot const& before,
        Snapshot const& observed, std::uint32_t purchaseEpoch)
    {
        auto expected = ExpectedAfter(q, before, purchaseEpoch);
        return expected && SameSnapshot(*expected, observed);
    }
}

#endif
