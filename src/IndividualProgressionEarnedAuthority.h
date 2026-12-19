// CosmicCuddle: isolated earned-evidence policy. No database or gameplay caller.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace IndividualProgressionEarnedAuthority
{
    using U8=std::uint8_t;
    using U32=std::uint32_t;
    using U64=std::uint64_t;
    constexpr U32 StageBit(U8 stage)
    {
        return stage>=1 && stage<=18 ? U32(1)<<(stage-1) : 0;
    }
    constexpr std::array<U32,19> Boss{{0,11502,301000,11583,0,0,15727,351019,0,
        15690,19622,0,22917,25315,15990,33288,34564,36597,39863}};
    constexpr U32 QuestBit(U32 id)
    {
        switch (id)
        {
            case 8743: return 1;
            case 108743: return 2;
            case 108744: return 4;
            case 10259: return 8;
            default: return 0;
        }
    }
    constexpr bool QuestForStage(U8 stage,U32 id)
    {
        return (stage==4 && (id==8743 || id==108743)) ||
            (stage==5 && id==108744) || (stage==8 && id==10259);
    }
    constexpr bool MappedEvent(U8 stage,U8 kind,U32 id)
    {
        return StageBit(stage) && id &&
            (kind==0 ? Boss[stage]==id : kind==1 && QuestForStage(stage,id));
    }

    // This gate only improves the existing DIAGNOSTIC kill observation.
    // Passing it does not prove natural origin (e.g. GM-assisted combat).
    struct BossCredit
    {
        bool rewardAllowed=false, attributed=false;
        bool killerLootEligible=false, recipientLootEligible=false;
    };
    constexpr bool MayObserveBoss(U8 stage,U32 id,BossCredit const& credit)
    {
        return MappedEvent(stage,0,id) && credit.rewardAllowed && credit.attributed &&
            credit.killerLootEligible && credit.recipientLootEligible;
    }

    struct EarnedAuthority
    {
        U32 guid=0,account=0;
        U8 earnedCeiling=0,earnedFinalMask=0;
        U64 revision=0;
    };
    struct CurrentCharacter
    {
        U32 guid=0,account=0,markers=0,questRewards=0;
        bool active=false;
    };
    // Input contract for a future separately certified natural ledger.
    // NEVER construct this from diagnostic settings/observations, raw markers,
    // purchased milestones, GM grants, imports or client declarations.
    struct CertifiedEvent
    {
        U32 guid=0,account=0;
        U8 stage=0,kind=0;
        U32 id=0;
        U64 ordinal=0;
    };
    struct NaturalSnapshot
    {
        U32 guid=0,account=0;
        U64 revision=0;
        bool revoked=false;
        std::vector<CertifiedEvent> events;
    };

    // Event ordinals are contiguous; authority revision is independent and
    // must advance on all authority state changes. No certification writer yet.
    // Valid empty/revoked ledgers have no authority, unlike an unavailable read.
    // Revoked history is still structurally checked; current marker/source
    // proof is required only for evidence that can contribute authority.
    inline std::optional<EarnedAuthority> EvaluateNatural(CurrentCharacter const& c,
        NaturalSnapshot const& s)
    {
        if (!c.active || !c.guid || !c.account || c.guid!=s.guid || c.account!=s.account ||
            c.markers>262143 || c.questRewards>15 || (s.revoked && !s.revision) ||
            s.events.size()>18 || s.revision<s.events.size())
            return std::nullopt;
        U32 bosses=0,quests=0,seenQuestIds=0;
        U64 ordinal=0;
        for (auto const& e:s.events)
        {
            if (e.guid!=c.guid || e.account!=c.account || e.ordinal!=++ordinal ||
                !MappedEvent(e.stage,e.kind,e.id) || (!s.revoked && !(c.markers&StageBit(e.stage))))
                return std::nullopt;
            if (e.kind==0)
            {
                if (bosses&StageBit(e.stage)) return std::nullopt;
                bosses|=StageBit(e.stage);
            }
            else
            {
                auto bit=QuestBit(e.id);
                if ((!s.revoked && !(c.questRewards&bit)) || (seenQuestIds&bit)) return std::nullopt;
                seenQuestIds|=bit;
                // Entry quest 10259 follows an entitlement, including E1.
                // Do not let that quest alone manufacture an earned ceiling.
                if (e.stage!=8) quests|=StageBit(e.stage);
            }
        }
        if (s.revoked) return EarnedAuthority{c.guid,c.account,0,0,s.revision};
        U8 ceiling=0;
        for (U8 stage=18;stage>0;--stage)
            if ((bosses|quests)&StageBit(stage)) { ceiling=stage; break; }
        U8 finals=static_cast<U8>(((bosses&StageBit(7))?1u:0u)|((bosses&StageBit(13))?2u:0u));
        return EarnedAuthority{c.guid,c.account,ceiling,finals,s.revision};
    }

    // One row from a successful, complete, GUID-ordered same-account read.
    // The database adapter must prove completeness and distinguish absence
    // of a natural ledger from a failed read. No legacy/receipt merging here.
    struct NaturalAccountRow
    {
        CurrentCharacter character;
        NaturalSnapshot natural;
    };

    // Project every alternative, including verified zero-evidence rows.
    // Do not select a reference or apply access/tariff caps here; DEV-01 owns
    // those consumers. Malformed/foreign/duplicate input fails the entire
    // candidate read, rather than silently selecting from a partial account.
    inline std::optional<std::vector<EarnedAuthority>> ProjectNaturalAccount(
        U32 buyer,U32 account,std::vector<NaturalAccountRow> const& rows)
    {
        if (!buyer || !account || rows.empty() || rows.size()>256)
            return std::nullopt;
        U32 previous=0;
        bool foundBuyer=false;
        std::vector<EarnedAuthority> result;
        result.reserve(rows.size()-1);
        for (auto const& row:rows)
        {
            auto const& c=row.character;
            if (c.account!=account || c.guid<=previous)
                return std::nullopt;
            previous=c.guid;
            auto proof=EvaluateNatural(c,row.natural);
            if (!proof) return std::nullopt;
            if (c.guid==buyer) foundBuyer=true;
            else result.push_back(*proof);
        }
        if (!foundBuyer) return std::nullopt;
        return result;
    }

    // Read-only candidate adapter input. A missing outer optional denotes an
    // unavailable/incomplete read; absent individual ledger rows are distinct.
    // Origin versions must be explicitly approved by the future producer contract.
    struct OriginIdentity
    {
        U64 ordinal=0;
        U32 version=0;
        std::string key;
        U64 observedAt=0;
    };
    struct LegacyEvidence
    {
        U32 guid=0,account=0;
        U8 ceiling=0,finalMask=0;
        std::string auditReference;
        U64 revision=0,approvedAt=0;
        bool revoked=false;
    };
    struct EvidenceRead
    {
        CurrentCharacter character;
        std::optional<NaturalSnapshot> natural;
        std::vector<OriginIdentity> origins;
        std::optional<LegacyEvidence> legacy;
    };

    // No database caller or certification is implied. A future adapter must
    // capture all fields in a single consistent read under the agreed owner
    // guard. Keep both ledgers independently; no MAX/hash or historical import.
    inline std::optional<EvidenceRead> ValidateEvidenceRead(
        std::optional<EvidenceRead> const& read,U32 guid,U32 account,U32 approvedOriginVersion)
    {
        if (!read || !guid || !account) return std::nullopt;
        auto const& c=read->character;
        if (!c.active || c.guid!=guid || c.account!=account ||
            c.markers>262143 || c.questRewards>15) return std::nullopt;
        if (read->natural)
        {
            auto const& n=*read->natural;
            if (!n.revision || !EvaluateNatural(c,n) || n.events.size()!=read->origins.size())
                return std::nullopt;
            for (std::size_t i=0;i<read->origins.size();++i)
            {
                auto const& o=read->origins[i];
                if (o.ordinal!=n.events[i].ordinal || !approvedOriginVersion ||
                    o.version!=approvedOriginVersion || o.key.empty() || o.key.size()>128 || !o.observedAt)
                    return std::nullopt;
                // The standalone projection must enforce the same origin
                // uniqueness as the SQL decoder and exact debit assertion,
                // including retained revoked history.
                for (std::size_t j=0;j<i;++j)
                    if (read->origins[j].version==o.version && read->origins[j].key==o.key)
                        return std::nullopt;
            }
        }
        else if (!read->origins.empty()) return std::nullopt;
        if (read->legacy)
        {
            auto const& a=*read->legacy;
            if (a.guid!=guid || a.account!=account || !a.revision || !a.approvedAt ||
                a.auditReference.empty() || a.auditReference.size()>128 ||
                !StageBit(a.ceiling) || a.finalMask>3 ||
                ((a.finalMask&1) && a.ceiling<7) || ((a.finalMask&2) && a.ceiling<13))
                return std::nullopt;
            if (!a.revoked && (!(c.markers&StageBit(a.ceiling)) ||
                ((a.finalMask&1) && !(c.markers&StageBit(7))) ||
                ((a.finalMask&2) && !(c.markers&StageBit(13))))) return std::nullopt;
        }
        return read;
    }

    // Source-specific projection. Keep the original EvidenceRead for exact
    // revalidation; neither source substitutes for, repairs or revives the
    // other. A whole-character integrity incident requires both sources to
    // be reviewed/revoked by the owning lifecycle service.
    struct EvidenceSources
    {
        std::optional<EarnedAuthority> natural,legacy;
    };
    inline std::optional<EvidenceSources> ProjectEvidenceSources(
        std::optional<EvidenceRead> const& read,U32 guid,U32 account,U32 approvedOriginVersion)
    {
        if (!ValidateEvidenceRead(read,guid,account,approvedOriginVersion)) return std::nullopt;
        EvidenceSources sources;
        if (read->natural) sources.natural=EvaluateNatural(read->character,*read->natural);
        if (read->legacy)
        {
            auto const& a=*read->legacy;
            sources.legacy=EarnedAuthority{guid,account,a.revoked?U8(0):a.ceiling,
                a.revoked?U8(0):a.finalMask,a.revision};
        }
        return sources;
    }

    // Exact evidence equality only. The caller still needs the current
    // reservation/receipt/access checks and an atomic SQL assertion. Never
    // substitute this detached comparison for the database debit predicate.
    inline bool SameEvidenceRead(EvidenceRead const& a,EvidenceRead const& b)
    {
        auto character=[](CurrentCharacter const& c)
        { return std::tie(c.guid,c.account,c.markers,c.questRewards,c.active); };
        if (character(a.character)!=character(b.character) ||
            bool(a.natural)!=bool(b.natural) || bool(a.legacy)!=bool(b.legacy) ||
            a.origins.size()!=b.origins.size()) return false;
        if (a.natural)
        {
            auto const& x=*a.natural; auto const& y=*b.natural;
            if (std::tie(x.guid,x.account,x.revision,x.revoked)!=std::tie(y.guid,y.account,y.revision,y.revoked) ||
                x.events.size()!=y.events.size()) return false;
            auto event=[](CertifiedEvent const& e)
            { return std::tie(e.guid,e.account,e.stage,e.kind,e.id,e.ordinal); };
            for (std::size_t i=0;i<x.events.size();++i)
                if (event(x.events[i])!=event(y.events[i])) return false;
        }
        auto origin=[](OriginIdentity const& o)
        { return std::tie(o.ordinal,o.version,o.key,o.observedAt); };
        for (std::size_t i=0;i<a.origins.size();++i)
            if (origin(a.origins[i])!=origin(b.origins[i])) return false;
        auto legacy=[](LegacyEvidence const& e)
        { return std::tie(e.guid,e.account,e.ceiling,e.finalMask,e.auditReference,e.revision,e.approvedAt,e.revoked); };
        return !a.legacy || legacy(*a.legacy)==legacy(*b.legacy);
    }
}
