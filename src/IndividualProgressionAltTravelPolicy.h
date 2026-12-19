#ifndef COSMIC_IP_ALT_TRAVEL_POLICY_H
#define COSMIC_IP_ALT_TRAVEL_POLICY_H

#include <array>
#include <cstdint>

namespace IndividualProgressionAltTravel
{
    constexpr std::uint32_t CostCopper = 500000;
    struct FlightMaster
    {
        std::uint32_t entry;
        std::uint32_t taxiNode;
        std::uint8_t normalStage;
    };

    inline constexpr std::array<FlightMaster, 5> FlightMasters{{
        {10583, 79, 6},
        {16227, 80, 6},
        {22931, 166, 8},
        {37888, 383, 8},
        {37915, 384, 8}
    }};

    constexpr bool AllowedEntry(std::uint32_t entry)
    {
        for (auto const& flight : FlightMasters)
            if (flight.entry == entry)
                return true;
        return false;
    }

    // Core LoadCreatures copies template ScriptID into spawn ScriptId
    // when no per-spawn override exists. A nonzero inherited value is
    // therefore normal; only a different effective script is a blocker.
    constexpr bool UsesExpectedSpawnScript(std::uint32_t templateScript,
        std::uint32_t loadedSpawnScript)
    {
        return templateScript && (!loadedSpawnScript || loadedSpawnScript==templateScript);
    }

    // All facts must come from the authoritative, fresh character/receipt
    // and actual creature/faction checks, not from client gossip arguments.
    enum class Ownership : std::uint8_t { Unknown, Unowned, Pending, Confirmed };
    struct Visibility
    {
        std::uint32_t entry;
        std::uint32_t viewerGuid;
        std::uint32_t receiptGuid;
        Ownership ownership;
        bool featureReadsEnabled;
        bool normalHuman;
        bool progressionIsOnlyBlocker;
        bool factionCompatible;
    };

    // Only an extra permission at the existing progression-denial branch.
    // A false result means "retain normal visibility", not "hide NPC".
    // Never use this helper to bypass general creature interaction conditions.
    constexpr bool MayUnphase(Visibility const& facts)
    {
        return facts.featureReadsEnabled && facts.normalHuman &&
            facts.viewerGuid != 0 && facts.viewerGuid == facts.receiptGuid &&
            facts.ownership == Ownership::Confirmed &&
            facts.progressionIsOnlyBlocker && facts.factionCompatible &&
            AllowedEntry(facts.entry);
    }

    struct Reference
    {
        std::uint32_t buyerGuid;
        std::uint32_t referenceGuid;
        std::uint32_t buyerAccount;
        std::uint32_t referenceAccount;
        std::uint8_t verifiedStage; // verified qualifying history, not raw quest alone
        bool verifiedEligibleHuman;
    };

    constexpr bool QualifiedReference(Reference const& ref)
    {
        return ref.buyerGuid && ref.referenceGuid && ref.buyerGuid != ref.referenceGuid &&
            ref.buyerAccount && ref.buyerAccount == ref.referenceAccount &&
            ref.verifiedEligibleHuman && ref.verifiedStage >= 6 && ref.verifiedStage <= 18;
    }

    // "Useful" comes from a fresh server-side evaluation of at least one
    // allowlisted, faction-compatible NPC denied solely by progression.
    // Do not substitute the reference catch-up list (which stops at raw 7).
    constexpr bool MayOffer(bool salesEnabled, bool normalHumanBuyer,
        bool purchaseOperationClear, Ownership ownership, Reference const& ref,
        bool useful)
    {
        return salesEnabled && normalHumanBuyer && purchaseOperationClear &&
            ownership == Ownership::Unowned && useful && QualifiedReference(ref);
    }
}

#endif
