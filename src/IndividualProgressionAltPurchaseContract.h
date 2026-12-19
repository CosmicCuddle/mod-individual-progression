#ifndef COSMIC_IP_ALT_PURCHASE_CONTRACT_H
#define COSMIC_IP_ALT_PURCHASE_CONTRACT_H

#include "IndividualProgressionAltTariffPolicy.h"
#include "IndividualProgressionAltTravelPolicy.h"

#include <cstdint>

namespace IndividualProgressionAltPurchase
{
    enum class Service : std::uint8_t { Travel, NextTier, Complete, Tbc, Wrath };
    enum class State : std::uint8_t { Empty, Pending, Uncertain, Committed, Rejected };

    // Controlled-relog policy contract revision. Bump on a changed
    // tariff/shape/eligibility contract; dynamic eligibility and config
    // still require exact revalidation, not merely a matching revision.
    inline constexpr std::uint64_t ControlledRelogPolicyRevision=1;

    // Server-generated snapshot only. Managed lane uses its durable
    // lease/write revisions. Controlled-relog lane uses a server-issued
    // attachment epoch and nonreused confirmed offer sequence identifying
    // the captured exact preimage, not a global character DB row version.
    // Neither substitutes for the exact preimage or writer exclusion.
    struct Quote
    {
        std::uint64_t operationId;
        std::uint32_t buyerGuid;
        std::uint32_t account;
        std::uint64_t sessionEpoch;
        Service service;
        std::uint8_t start;
        std::uint8_t target; // raw stage, unchanged for travel and expansion
        std::uint8_t ceiling;
        std::uint32_t referenceGuid;
        std::uint64_t referenceVersion;
        std::uint64_t stateVersion;
        std::uint64_t policyVersion;
        std::uint32_t copper;
    };

    constexpr bool SameQuote(Quote const& a, Quote const& b)
    {
        return a.operationId == b.operationId && a.buyerGuid == b.buyerGuid &&
            a.account == b.account && a.sessionEpoch == b.sessionEpoch &&
            a.service == b.service && a.start == b.start && a.target == b.target &&
            a.ceiling == b.ceiling && a.referenceGuid == b.referenceGuid &&
            a.referenceVersion == b.referenceVersion && a.stateVersion == b.stateVersion &&
            a.policyVersion == b.policyVersion && a.copper == b.copper;
    }

    constexpr bool ValidPriceAndShape(Quote const& q)
    {
        namespace T = IndividualProgressionAltTariff;
        if (!q.operationId || !q.buyerGuid || !q.account || !q.sessionEpoch ||
            !q.stateVersion || !q.policyVersion || !q.copper || q.start > 18)
            return false;

        switch (q.service)
        {
            case Service::Travel:
                return q.target == q.start && q.referenceGuid &&
                    q.referenceGuid != q.buyerGuid && q.referenceVersion &&
                    q.copper == IndividualProgressionAltTravel::CostCopper;
            case Service::NextTier:
            case Service::Complete:
            {
                if (!q.referenceGuid || q.referenceGuid == q.buyerGuid || !q.referenceVersion)
                    return false;
                auto const tariff = T::MakeQuote(q.start, q.ceiling,
                    q.service == Service::NextTier ? T::Kind::Next : T::Kind::Complete);
                return tariff && tariff->target == q.target && tariff->total == q.copper;
            }
            // Expansions never depend on another character or write stage 8/14.
            case Service::Tbc:
                return q.start == 7 && q.target == 7 && !q.referenceGuid &&
                    !q.referenceVersion && q.copper == T::TbcCopper;
            case Service::Wrath:
                return q.start == 13 && q.target == 13 && !q.referenceGuid &&
                    !q.referenceVersion && q.copper == T::WrathCopper;
        }
        return false;
    }

    struct Operation
    {
        State state = State::Empty;
        Quote quote{};
    };

    // The authoritative transaction owner must call under a per-character
    // reservation/ordering fence. Neither this type nor a process-local
    // mutex is durable, and no restart is allowed to synthesize Empty
    // without loading/reconciling the durable operation record.
    constexpr bool Reserve(Operation& slot, Quote const& shown, Quote const& fresh,
        bool eligibleNow, bool durableSlotClear, std::uint32_t money)
    {
        if (slot.state != State::Empty || !durableSlotClear || !eligibleNow ||
            !SameQuote(shown, fresh) || !ValidPriceAndShape(fresh) || money < fresh.copper)
            return false;
        slot = {State::Pending, fresh};
        return true;
    }

    // Proof is supplied by the future ordered persistence adapter. A
    // successful async callback alone cannot assert any of these fields.
    enum class Outcome : std::uint8_t { Unknown, VerifiedCommit, VerifiedNoEffect };
    struct Proof
    {
        std::uint64_t operationId;
        std::uint32_t buyerGuid;
        Outcome outcome;
        bool orderingAndAdmissionFenced;
        bool durableOperationMatched;
        bool moneyVerified;
        bool receiptVerified;
        bool progressionAndProvenanceVerified;
        bool memoryReconciled;
    };

    constexpr bool Resolve(Operation& slot, Proof const& proof)
    {
        if ((slot.state != State::Pending && slot.state != State::Uncertain) ||
            proof.operationId != slot.quote.operationId ||
            proof.buyerGuid != slot.quote.buyerGuid)
            return false;

        if (!proof.orderingAndAdmissionFenced || !proof.durableOperationMatched ||
            !proof.moneyVerified || !proof.receiptVerified ||
            !proof.progressionAndProvenanceVerified || !proof.memoryReconciled)
        {
            slot.state = State::Uncertain;
            return false;
        }

        if (proof.outcome == Outcome::VerifiedCommit)
            slot.state = State::Committed;
        else if (proof.outcome == Outcome::VerifiedNoEffect)
            slot.state = State::Rejected;
        else
        {
            slot.state = State::Uncertain;
            return false;
        }
        return true;
    }

    constexpr bool MayReportSuccess(Operation const& slot)
    {
        return slot.state == State::Committed;
    }
}

#endif
