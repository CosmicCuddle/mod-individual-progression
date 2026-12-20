// CosmicCuddle: isolated reviewed clean-start commissioning candidate.
// Not a live administrative command or an authority grant.
// Exact versioned baseline; future acquisition proof remains independent.
#pragma once
#include "AltProgressionTrustedSaveSql.h"
#include "IndividualProgressionReceiptPolicy.h"
#include <array>

namespace IndividualProgressionForwardCommission
{
    namespace T=Acore::AltProgressionTrustedSave;
    using T::U8; using T::U32; using T::U64;
    using T::Number; using T::Binary;

    inline constexpr std::array<U32,22> TrackedRewards{
        66001,66002,66003,66004,66005,66006,66007,66008,66009,
        66010,66011,66012,66013,66014,66015,66016,66017,66018,
        8743,108743,108744,10259};
    struct Baseline
    {
        U32 guid=0,account=0,money=0;
        U8 race=0,playerClass=0,level=0;
        // 0 absent, 1 inactive rewarded row, 2 active rewarded row.
        std::array<U8,TrackedRewards.size()> rewards{};
        std::string receipt;
    };
    // V1 clean-start representation: IPB1, guid/account/money big endian
    // u32, race/class/level bytes, 22 ordered reward states, u16 receipt
    // length then exact canonical receipt bytes, trailing 0 for no tracked
    // active quest rows. No hash, truncation, or inferred natural credit.
    // Inventory/objective acquisition must still be proven by the producer.
    inline std::optional<std::string> Encode(Baseline const& b)
    {
        if (!b.guid || !b.account || !b.race || !b.playerClass || !b.level ||
            b.receipt.empty() || b.receipt.size()>128 ||
            !IndividualProgressionReceiptPolicy::DecodeRaw(b.receipt,true)) return std::nullopt;
        std::string out="IPB1";
        auto put=[&](U64 n,unsigned count)
        {
            for (;count;--count)
                out.push_back(static_cast<char>((n>>(8*(count-1)))&255u));
        };
        put(b.guid,4); put(b.account,4); put(b.money,4);
        put(b.race,1); put(b.playerClass,1); put(b.level,1);
        for (auto state:b.rewards)
        {
            if (state>2) return std::nullopt;
            put(state,1);
        }
        put(b.receipt.size(),2); out+=b.receipt; put(0,1);
        return out;
    }

    inline std::string ExactBaseline(Baseline const& b)
    {
        if (!Encode(b)) return "0";
        auto guid=Number(b.guid);
        std::string predicate="EXISTS (SELECT 1 FROM characters WHERE guid="+guid+
            " AND account="+Number(b.account)+" AND deleteDate IS NULL AND online=0 AND race="+
            Number(b.race)+" AND class="+Number(b.playerClass)+" AND level="+Number(b.level)+
            " AND money="+Number(b.money)+")"+
            " AND (SELECT COUNT(*) FROM character_settings WHERE guid="+guid+
            " AND source='ip_paid_expansion')=1"+
            " AND EXISTS (SELECT 1 FROM character_settings WHERE guid="+guid+
            " AND BINARY source=BINARY 'ip_paid_expansion' AND BINARY data="+Binary(b.receipt)+")";
        std::string tracked;
        for (std::size_t i=0;i<TrackedRewards.size();++i)
        {
            auto quest=Number(TrackedRewards[i]);
            if (!tracked.empty()) tracked+=",";
            tracked+=quest;
            auto where="guid="+guid+" AND quest="+quest;
            if (b.rewards[i])
                predicate+=" AND EXISTS (SELECT 1 FROM character_queststatus_rewarded WHERE "+where+
                    " AND active="+Number(b.rewards[i]-1)+")";
            else
                predicate+=" AND NOT EXISTS (SELECT 1 FROM character_queststatus_rewarded WHERE "+where+")";
        }
        // This first reviewed path accepts only no tracked objective rows.
        // Do not clear or alter existing quests to manufacture eligibility.
        predicate+=" AND NOT EXISTS (SELECT 1 FROM character_queststatus WHERE guid="+guid+
            " AND quest IN ("+tracked+"))";
        return predicate;
    }

    struct Commission
    {
        T::ScopeSnapshot realm,account,character;
        Baseline baseline;
        U64 at=0;
        std::string audit;
    };
    // An explicit audited commission on a detached, suspended character.
    // Exact realm/account/character gates, no unresolved attempt or open
    // generation. The new generation remains unusable because its scope
    // stays suspended. A separate reviewed resumption is mandatory.
    // External writer exclusion, operator authority, validated receipt/
    // progression consistency and real acquisition proof remain caller gates.
    inline std::optional<T::SettlementPlan> BuildCommission(Commission const& x)
    {
        auto const& r=x.realm; auto const& a=x.account; auto const& c=x.character;
        auto bytes=Encode(x.baseline);
        if (!bytes || !T::Valid(r) || !T::Valid(a) || !T::Valid(c) ||
            r.kind!=0 || r.state!=1 || a.kind!=1 || a.state!=1 ||
            c.kind!=2 || c.state!=0 || a.id!=c.account ||
            c.id!=x.baseline.guid || c.account!=x.baseline.account ||
            c.naturalRevision==std::numeric_limits<U64>::max() ||
            x.at<r.changedAt || x.at<a.changedAt || x.at<c.changedAt ||
            x.audit.empty() || x.audit.size()>128) return std::nullopt;
        auto after=c; ++after.naturalRevision;
        auto who="character_guid="+Number(c.id);
        auto ready="NOT EXISTS (SELECT 1 FROM ip_alt_trust_generation WHERE "+who+
            " AND (state IN (0,1) OR account_id<>"+Number(c.account)+
            " OR BINARY commission_audit="+Binary(x.audit)+"))"+
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_trusted_attempt WHERE "+who+" AND state IN (0,1))";
        auto intents=T::NoPendingTrustIntents(c.id,c.account);
        auto common=T::ScopeExists(r)+" AND "+T::ScopeExists(a)+" AND "+ExactBaseline(x.baseline)+" AND "+intents;
        auto pre=common+" AND "+T::ScopeExists(c)+" AND "+ready;
        auto advance="UPDATE ip_alt_trust_scope SET natural_revision="+Number(after.naturalRevision)+
            " WHERE "+T::ExactScope(c)+" AND "+ExactBaseline(x.baseline)+" AND "+ready+" AND "+intents;
        // MySQL forbids subqueries on the UPDATE target table (1093).
        // Realm/account scope checks remain in the outer precondition and
        // mandatory checked INSERT below; a stale gate forces rollback.
        auto guarded=common+" AND "+T::ScopeExists(after)+" AND "+ready;
        // Invalid policy version forces a rollback if the preceding CAS
        // or any exact baseline check failed in the same transaction.
        auto insert="INSERT INTO ip_alt_trust_generation"
            "(character_guid,account_id,policy_version,baseline_version,baseline,commission_audit,"
            "commissioned_at,state,revision) SELECT "+Number(c.id)+","+Number(c.account)+
            ",CASE WHEN ("+guarded+") THEN 1 ELSE 0 END,1,"+Binary(*bytes)+","+Binary(x.audit)+
            ","+Number(x.at)+",1,1";
        auto match=who+" AND account_id="+Number(c.account)+" AND policy_version=1 AND baseline_version=1"+
            " AND BINARY baseline="+Binary(*bytes)+" AND BINARY commission_audit="+Binary(x.audit)+
            " AND commissioned_at="+Number(x.at)+" AND state=1 AND revision=1 AND generation>0"+
            " AND suspended_at IS NULL AND suspend_audit IS NULL AND closed_at IS NULL AND close_audit IS NULL";
        auto post=common+" AND "+T::ScopeExists(after)+
            " AND (SELECT COUNT(*) FROM ip_alt_trust_generation WHERE "+match+")=1"+
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_natural_authority h JOIN ip_alt_trust_generation g"
            " ON h.character_guid=g.character_guid AND h.generation=g.generation"
            " WHERE g.character_guid="+Number(c.id)+" AND g.state=1)"+
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_trusted_attempt WHERE "+who+" AND state IN (0,1))";
        return T::SettlementPlan{pre,post,{advance,insert}};
    }
}
