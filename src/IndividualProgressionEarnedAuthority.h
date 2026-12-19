// CosmicCuddle: isolated earned-evidence policy. No database or gameplay caller.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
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
        U64 revision=0;
    };
    struct NaturalSnapshot
    {
        U32 guid=0,account=0;
        U64 revision=0;
        bool revoked=false;
        std::vector<CertifiedEvent> events;
    };

    // Candidate append-only revision contract: one revision per distinct
    // canonical event, ordered 1..head. No DB adapter or certification yet.
    // A valid empty ledger has no authority, unlike an unavailable read.
    inline std::optional<EarnedAuthority> EvaluateNatural(CurrentCharacter const& c,
        NaturalSnapshot const& s)
    {
        if (!c.active || !c.guid || !c.account || c.guid!=s.guid || c.account!=s.account ||
            c.markers>262143 || c.questRewards>15 || s.revoked ||
            s.events.size()>18 || s.revision!=s.events.size())
            return std::nullopt;
        U32 bosses=0,quests=0,seenQuestIds=0;
        U64 revision=0;
        for (auto const& e:s.events)
        {
            if (e.guid!=c.guid || e.account!=c.account || e.revision!=++revision ||
                !MappedEvent(e.stage,e.kind,e.id) || !(c.markers&StageBit(e.stage)))
                return std::nullopt;
            if (e.kind==0)
            {
                if (bosses&StageBit(e.stage)) return std::nullopt;
                bosses|=StageBit(e.stage);
            }
            else
            {
                auto bit=QuestBit(e.id);
                if (!(c.questRewards&bit) || (seenQuestIds&bit)) return std::nullopt;
                seenQuestIds|=bit;
                // Entry quest 10259 follows an entitlement, including E1.
                // Do not let that quest alone manufacture an earned ceiling.
                if (e.stage!=8) quests|=StageBit(e.stage);
            }
        }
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
}
