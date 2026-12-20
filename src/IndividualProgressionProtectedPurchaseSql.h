// CosmicCuddle: protected dispatcher for the combined Core/IP candidate.
#pragma once
#include "IndividualProgressionExclusiveExpansionSql.h"
#include "CharacterWriteFence.h"

namespace IndividualProgressionProtectedPurchase
{
    namespace X=IndividualProgressionExclusiveExpansion;
    namespace F=Acore::CharacterWriteOrdering::Fence;
    using Result=decltype(CharacterDatabase)::PurchaseStepResult;
    using Delivery=X::OfflineDelivery;

    // Only immutable, server-built SQL may enter this lane. The caller
    // must have verified final save, detachment and owner identity.
    // Begin additionally requires the actual retired Core load epoch.
    // Never call the old exclusive dispatcher as a fallback.
    inline Delivery Deliver(X::Plan const& plan,X::ReferenceSelectionGuard const* guard=nullptr,
        X::EarnedAssertion const* evidence=nullptr)
    {
        if (!X::Valid(plan)) return Delivery::Refused;
        auto const guid=plan.quote.buyerGuid;
        auto const op=plan.quote.operationId;
        if (CharacterDatabase.BeginCharacterPurchaseProtection(guid,op)!=F::BeginResult::Protected)
            return Delivery::Retained; // no assumption about another protected owner
        auto finish=[&](Delivery desired)
        {
            auto end=CharacterDatabase.EndCharacterPurchaseProtection(guid,op);
            if (end==F::EndResult::Ended) return desired;
            return end==F::EndResult::UncertainOutcome?Delivery::Uncertain:Delivery::Retained;
        };
        auto submit=[&](X::OfflineStepSql const& step,F::Step kind,F::StepAuthorization* refusal=nullptr)
        {
            return CharacterDatabase.TryAuthorizedPurchaseStepOnce(guid,op,kind,
                step.precondition,step.transaction,step.proof,refusal,plan.quote.account);
        };
        try
        {
            auto held=submit(X::BuildOfflineHold(plan,guard,evidence),F::Step::Hold);
            if (held==Result::Uncertain) return Delivery::Uncertain;
            if (held!=Result::VerifiedCommit)
                return finish(held==Result::Busy?Delivery::BusyBeforeReservation:Delivery::Refused);
            F::StepAuthorization refusal=F::StepAuthorization::Authorized;
            auto paid=submit(X::BuildOfflineDebit(plan,guard,X::TerminalSlot::Retained,evidence),
                F::Step::SettleDebit,&refusal);
            if (paid==Result::VerifiedCommit) return finish(Delivery::Settled);
            if (paid==Result::Uncertain || refusal==F::StepAuthorization::Uncertain)
                return Delivery::Uncertain;
            if (paid==Result::NotAuthorized && refusal!=F::StepAuthorization::Tainted &&
                refusal!=F::StepAuthorization::Quarantined)
                return Delivery::Retained;
            // A verified hold, but no submitted/uncertain debit. Cancel
            // with exact unchanged preimage; a tainted or quarantined
            // buyer keeps the durable slot until safe successor release.
            auto cancelled=submit(X::BuildOfflineCancel(plan,X::TerminalSlot::Retained),F::Step::Cancel);
            if (cancelled==Result::VerifiedCommit) return finish(Delivery::Refused);
            return cancelled==Result::Uncertain?Delivery::Uncertain:Delivery::Retained;
        }
        catch (...)
        {
            // No cleanup or repeated payment on an exception: preserve
            // existing process and durable protection for reconciliation.
            return Delivery::Uncertain;
        }
    }

    // Durable evidence only. None of these classifications establishes
    // prior-process writer coverage or authorizes recovery mutation.
    enum class RecoveryState { Unverified, UnpaidReservation, CommittedEffect, PaidRetained, CancelledRetained };
    struct RecoveryInspection
    {
        RecoveryState state=RecoveryState::Unverified;
        std::optional<X::Plan> plan;
    };

    inline RecoveryInspection InspectRetained(uint32 guid,uint32 account)
    {
        auto plan=X::ReadPendingJournal(guid,account,X::RecoveryKind::Any);
        if (!plan) return {};
        // Evaluate all competing proofs on one read; reject ambiguous,
        // changed, online, malformed and incomplete durable records.
        auto row=CharacterDatabase.Query("SELECT IF(({}),1,0),IF(({}),1,0),IF(({}),1,0),IF(({}),1,0)",
            X::ReservedBefore(*plan),X::Effect(*plan)+X::OfflineOwner(*plan),
            X::ReservedTerminalProof(*plan,X::TerminalSlot::Retained),
            X::CancelledBeforeDebit(*plan,X::TerminalSlot::Retained));
        if (!row || row->GetRowCount()!=1) return {};
        auto* f=row->Fetch();
        unsigned count=0;
        RecoveryState state=RecoveryState::Unverified;
        constexpr RecoveryState states[]={RecoveryState::UnpaidReservation,RecoveryState::CommittedEffect,
            RecoveryState::PaidRetained,RecoveryState::CancelledRetained};
        for (unsigned i=0;i<4;++i)
        {
            if (f[i].IsNull()) return {};
            auto value=f[i].Get<uint32>();
            if (value>1) return {};
            if (value==1) { ++count; state=states[i]; }
        }
        if (count!=1) return {};
        return {state,std::move(plan)};
    }

    // Plan construction ONLY, for an explicitly authorized stopped-realm
    // maintenance operation. No live caller, no automatic restart release.
    // The executor must independently establish exclusive access to the
    // database, no server/session/module/external writers and a backup.
    // It must repeat the exact precondition and prove the postcondition,
    // and must never retry an uncertain result.
    struct StoppedRealmDisposition
    {
        RecoveryState state;
        std::string precondition;
        CharacterDatabaseTransaction transaction;
        std::string proof;
    };

    inline std::optional<StoppedRealmDisposition> BuildStoppedRealmDisposition(
        uint32 guid,uint32 account,uint64 operation,RecoveryState expected)
    {
        if (!guid || !account || !operation || expected==RecoveryState::Unverified)
            return std::nullopt;
        auto inspection=InspectRetained(guid,account);
        if (!inspection.plan || inspection.state!=expected ||
            inspection.plan->quote.operationId!=operation)
            return std::nullopt;
        auto const& p=*inspection.plan;
        switch (expected)
        {
            case RecoveryState::UnpaidReservation:
            {
                // Cancel only an exact unpaid preimage; never debit it.
                auto step=X::BuildOfflineCancel(p,X::TerminalSlot::Released);
                return StoppedRealmDisposition{expected,std::move(step.precondition),
                    std::move(step.transaction),std::move(step.proof)};
            }
            case RecoveryState::CommittedEffect:
                // The money and effect already committed. Only finalize
                // the existing resolution and retire its exact hold.
                return StoppedRealmDisposition{expected,X::Effect(p)+X::OfflineOwner(p),
                    X::Settlement(p,true,true),X::Settled(p)+X::OfflineOwner(p)};
            case RecoveryState::PaidRetained:
            case RecoveryState::CancelledRetained:
            {
                auto step=X::BuildRetainedRelease(p,expected==RecoveryState::PaidRetained?
                    X::RetainedOutcome::Paid:X::RetainedOutcome::Cancelled);
                return StoppedRealmDisposition{expected,std::move(step.precondition),
                    std::move(step.transaction),std::move(step.proof)};
            }
            case RecoveryState::Unverified: break;
        }
        return std::nullopt;
    }

    // Only same-process pending successor releases may enter. Reconstruct
    // the exact journal and classify its terminal proof, then repeat the
    // chosen proof under the pool's exclusive publication gate. A missing
    // or ambiguous result is never interpreted as absence of a hold.
    inline Result AdmitRetainedSuccessor(uint32 guid,uint32 account,F::Admission& admission)
    {
        admission={};
        auto op=CharacterDatabase.PendingCharacterHoldRelease(guid);
        if (!op) return Result::NotAuthorized;
        auto inspected=InspectRetained(guid,account);
        if (!inspected.plan || inspected.plan->quote.operationId!=*op ||
            (inspected.state!=RecoveryState::PaidRetained && inspected.state!=RecoveryState::CancelledRetained))
            return Result::PreconditionRejected;
        auto step=X::BuildRetainedRelease(*inspected.plan,
            inspected.state==RecoveryState::PaidRetained?X::RetainedOutcome::Paid:X::RetainedOutcome::Cancelled);
        auto result=CharacterDatabase.TryAdmitSuccessorAfterReleaseOnce(guid,*op,
            step.precondition,step.transaction,step.proof,admission);
        if (result==Result::VerifiedCommit && (!admission.Allowed() ||
            admission.result!=F::AdmitResult::SuccessorAdmitted))
            return Result::Uncertain;
        return result;
    }
}
