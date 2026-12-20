// CosmicCuddle: generation-aware read model for reviewed six-table MA2 schema.
// No SQL caller, allocator, writer, eligibility decision or certification.
#pragma once
#include "IndividualProgressionEarnedAuthority.h"
#include <map>
#include <set>
#include <utility>

namespace IndividualProgressionEarnedAuthority::Forward
{
    using Bytes=std::string;
    using Id=std::pair<U64,U64>; // durable allocation domain, occurrence sequence
    struct Scope
    {
        U8 kind=0,state=0;
        U32 id=0,account=0;
        U64 revision=0,naturalRevision=0,changedAt=0;
        std::optional<U64> domain;
        Bytes audit,reason;
    };
    struct Generation
    {
        U64 id=0;
        U32 guid=0,account=0,policy=0,baselineVersion=0;
        U8 scopeKind=2,state=0;
        U64 commissionedAt=0,revision=0;
        Bytes baseline,commissionAudit;
        std::optional<U64> suspendedAt,closedAt;
        std::optional<Bytes> suspendAudit,closeAudit;
    };
    struct Occurrence
    {
        Id id;
        U32 policy=0,eventId=0,route=0;
        U8 stage=0,kind=0,state=0;
        U64 realmRevision=0,startedAt=0,revision=0;
        Bytes requestKey,canonicalStart;
        std::optional<U64> terminalAt;
        std::optional<Bytes> completionProof,invalidateAudit;
    };
    struct Attempt
    {
        U64 id=0,generation=0;
        U32 guid=0,account=0,policy=0,eventId=0;
        Id occurrence;
        U8 stage=0,kind=0,state=0;
        U64 epoch=0,generationRevision=0,realmRevision=0,accountRevision=0,characterRevision=0,startedAt=0,revision=0;
        Bytes freshStart;
        std::optional<Bytes> creditProof,invalidateAudit;
        std::optional<U64> creditedAt,terminalAt;
    };
    struct Event
    {
        CertifiedEvent credit;
        U64 generation=0,attempt=0;
        Id occurrence;
        OriginIdentity origin;
    };
    struct Head
    {
        U64 generation=0;
        NaturalSnapshot natural; // events rebuilt from exact Event rows below
        std::optional<U64> revokedAt;
        std::optional<Bytes> revokeAudit;
        std::vector<Event> events;
    };
    struct Character
    {
        CurrentCharacter current;
        Scope scope;
        std::optional<LegacyEvidence> legacy;
        std::vector<Generation> generations;
        std::vector<Head> heads;
        std::vector<Attempt> attempts;
    };
    struct AccountRead
    {
        Scope realm,account;
        std::vector<Character> characters;
        std::vector<Occurrence> occurrences;
    };
    // Provisional operational read bounds, NOT gameplay/history limits.
    // Exceeding either refuses the entire read; rows are never discarded.
    constexpr std::size_t MaxRows=4096,MaxBytes=8*1024*1024,MaxCharacters=256;
    struct Budget
    {
        std::size_t rows=0,bytes=0;
        bool Rows(std::size_t n) { if (n>MaxRows-rows) return false; rows+=n; return true; }
        bool Blob(Bytes const& b,std::size_t max)
        { if (b.empty() || b.size()>max || b.size()>MaxBytes-bytes) return false; bytes+=b.size(); return true; }
        bool OptionalBlob(std::optional<Bytes> const& b,std::size_t max) { return !b || Blob(*b,max); }
    };
    inline bool ScopeShape(Scope const& s,U8 kind,U32 id,U32 account,Budget& b)
    {
        return s.kind==kind && s.id==id && s.account==account && s.state<=1 && s.revision && s.changedAt &&
            (kind==0 ? (s.domain && *s.domain && !s.naturalRevision) : (!s.domain && (kind==2 || !s.naturalRevision))) &&
            b.Rows(1) && b.Blob(s.audit,128) && b.Blob(s.reason,256);
    }
    inline bool Paired(std::optional<U64> const& time,std::optional<Bytes> const& audit,U64 start,Budget& b)
    { return bool(time)==bool(audit) && (!time || (*time>=start && b.Blob(*audit,128))); }
    inline bool GenerationShape(Generation const& g,U32 guid,U32 account,Budget& b)
    {
        return g.id && g.guid==guid && g.account==account && g.scopeKind==2 && g.policy && g.baselineVersion &&
            g.commissionedAt && g.revision && b.Blob(g.baseline,2048) && b.Blob(g.commissionAudit,128) &&
            Paired(g.suspendedAt,g.suspendAudit,g.commissionedAt,b) && Paired(g.closedAt,g.closeAudit,g.commissionedAt,b) &&
            ((g.state==1 && !g.suspendedAt && !g.closedAt) || (g.state==0 && g.suspendedAt && !g.closedAt) ||
             (g.state==2 && g.closedAt && (!g.suspendedAt || *g.closedAt>=*g.suspendedAt)));
    }
    inline bool OccurrenceShape(Occurrence const& o,Budget& b)
    {
        return o.id.first && o.id.second && o.policy && o.route && MappedEvent(o.stage,o.kind,o.eventId) &&
            o.realmRevision && o.startedAt && o.revision && b.Blob(o.requestKey,128) && b.Blob(o.canonicalStart,1024) &&
            b.OptionalBlob(o.completionProof,2048) && b.OptionalBlob(o.invalidateAudit,128) &&
            ((o.state==0 && !o.terminalAt && !o.completionProof && !o.invalidateAudit) ||
             (o.state==1 && o.terminalAt && *o.terminalAt>=o.startedAt && o.completionProof && !o.invalidateAudit) ||
             (o.state==2 && o.terminalAt && *o.terminalAt>=o.startedAt && !o.completionProof && o.invalidateAudit));
    }
    inline bool AttemptShape(Attempt const& a,Generation const& g,Occurrence const& o,Budget& b)
    {
        return a.id && a.guid==g.guid && a.account==g.account && a.generation==g.id && a.policy==g.policy &&
            a.policy==o.policy && a.occurrence==o.id && a.stage==o.stage && a.kind==o.kind && a.eventId==o.eventId &&
            // The reviewed allocation writer copies the exact original
            // occurrence realm revision and active generation revision.
            a.epoch && a.generationRevision && a.generationRevision<=g.revision &&
            a.realmRevision==o.realmRevision && a.accountRevision && a.characterRevision && a.revision &&
            // Both reviewed closure paths drain unresolved attempts first.
            // A completed occurrence may legitimately still have a pending
            // recipient, unlike an invalidated occurrence.
            (g.state!=2 || a.state==2 || a.state==3) &&
            (o.state!=2 || a.state==3) &&
            a.startedAt>=g.commissionedAt && a.startedAt>=o.startedAt && b.Blob(a.freshStart,2048) &&
            b.OptionalBlob(a.creditProof,2048) && b.OptionalBlob(a.invalidateAudit,128) &&
            bool(a.creditProof)==bool(a.creditedAt) && (!a.creditedAt || (*a.creditedAt>=a.startedAt && o.state==1 && o.terminalAt && *a.creditedAt>=*o.terminalAt)) &&
            ((a.state==0 && !a.creditProof && !a.terminalAt && !a.invalidateAudit) ||
             (a.state==1 && a.creditProof && !a.terminalAt && !a.invalidateAudit && o.state==1) ||
             (a.state==2 && a.creditProof && a.terminalAt && *a.terminalAt>=*a.creditedAt && !a.invalidateAudit && o.state==1) ||
             (a.state==3 && a.terminalAt && *a.terminalAt>=a.startedAt && (!a.creditedAt || *a.terminalAt>=*a.creditedAt) && a.invalidateAudit));
    }
    inline Bytes EventKey(Id id,U8 kind,U8 stage,U32 eventId)
    {
        if (!id.first || !id.second || !MappedEvent(stage,kind,eventId)) return {};
        Bytes result="IPN1";
        auto append=[&](U64 value,unsigned n){for (;n;--n) result.push_back(static_cast<char>((value>>(8*(n-1)))&255u));};
        append(id.first,8); append(id.second,8); append(kind,1); append(stage,1); append(eventId,4);
        return result;
    }
    // Structural validation of already-complete normalized rows. The SQL
    // adapter must establish completeness, NULL shape, exact bytes and read
    // consistency. This does not prove historical or fresh gameplay origin.
    // Suspended gates are retained, NOT interpreted as permission to purchase.
    inline bool Validate(AccountRead const& read,U32 buyer,U32 account,U32 approvedPolicy,U32 approvedBaseline)
    {
        Budget budget;
        if (!buyer || !account || !approvedPolicy || !approvedBaseline || read.characters.empty() ||
            read.characters.size()>MaxCharacters || !ScopeShape(read.realm,0,1,0,budget) ||
            !ScopeShape(read.account,1,account,account,budget) || !budget.Rows(read.occurrences.size())) return false;
        std::map<Id,Occurrence const*> occurrences;
        std::set<Id> referenced;
        std::set<std::pair<U64,Bytes>> requests;
        std::set<std::tuple<U64,U32,U8,U8,U32,U32,Bytes>> starts;
        for (auto const& o:read.occurrences)
            if (o.policy!=approvedPolicy || !OccurrenceShape(o,budget) || !occurrences.emplace(o.id,&o).second ||
                !requests.emplace(o.id.first,o.requestKey).second ||
                !starts.emplace(o.id.first,o.policy,o.stage,o.kind,o.eventId,o.route,o.canonicalStart).second) return false;
        U32 previous=0; bool found=false;
        std::set<U64> allAttempts,allGenerations;
        for (auto const& row:read.characters)
        {
            auto const& c=row.current;
            if (c.guid<=previous || c.account!=account || !ValidateEvidenceRead(EvidenceRead{c,std::nullopt,{},row.legacy},c.guid,account,1) ||
                !ScopeShape(row.scope,2,c.guid,account,budget) || !budget.Rows(1) ||
                !budget.Rows(row.generations.size()) || !budget.Rows(row.heads.size()) || !budget.Rows(row.attempts.size()) ||
                (row.legacy && (!budget.Rows(1) || !budget.Blob(row.legacy->auditReference,128)))) return false;
            previous=c.guid; found|=c.guid==buyer;
            std::map<U64,Generation const*> generations;
            unsigned live=0;
            for (auto const& g:row.generations)
                if (g.policy!=approvedPolicy || g.baselineVersion!=approvedBaseline || !GenerationShape(g,c.guid,account,budget) ||
                    !generations.emplace(g.id,&g).second || !allGenerations.insert(g.id).second || (g.state!=2 && ++live>1)) return false;
            if (!generations.empty() && !row.scope.naturalRevision) return false;
            std::map<U64,Attempt const*> attempts;
            std::set<Id> recipientOccurrences;
            for (auto const& a:row.attempts)
            {
                auto g=generations.find(a.generation); auto o=occurrences.find(a.occurrence);
                if (g==generations.end() || o==occurrences.end() || !AttemptShape(a,*g->second,*o->second,budget) ||
                    !attempts.emplace(a.id,&a).second || !allAttempts.insert(a.id).second || !recipientOccurrences.insert(a.occurrence).second) return false;
                referenced.insert(a.occurrence);
            }
            std::set<U64> heads,settled;
            std::set<Bytes> origins;
            for (auto const& h:row.heads)
            {
                auto g=generations.find(h.generation); auto n=h.natural;
                // Do not accept redundant or incomplete projections as raw rows.
                if (g==generations.end() || !heads.insert(h.generation).second || !n.events.empty() ||
                    !n.revision || n.revision>row.scope.naturalRevision || h.events.empty() || h.events.size()>18 ||
                    !budget.Rows(h.events.size()) || bool(h.revokedAt)!=n.revoked ||
                    !Paired(h.revokedAt,h.revokeAudit,g->second->commissionedAt,budget)) return false;
                for (auto const& e:h.events)
                {
                    auto a=attempts.find(e.attempt); auto const& v=e.credit;
                    if (a==attempts.end() || a->second->state!=2 || e.generation!=h.generation || a->second->generation!=h.generation ||
                        e.occurrence!=a->second->occurrence || v.stage!=a->second->stage || v.kind!=a->second->kind || v.id!=a->second->eventId ||
                        !settled.insert(e.attempt).second || e.origin.version!=1 || e.origin.ordinal!=v.ordinal ||
                        // The reviewed settlement writer stores credited_at
                        // as observed_at, not an independent time estimate.
                        !a->second->creditedAt || e.origin.observedAt!=*a->second->creditedAt ||
                        !budget.Blob(e.origin.key,128) || e.origin.key!=EventKey(e.occurrence,v.kind,v.stage,v.id) ||
                        !origins.insert(e.origin.key).second) return false;
                    n.events.push_back(v);
                }
                if (!EvaluateNatural(c,n)) return false;
            }
            for (auto const& a:row.attempts) if (a.state==2 && !settled.count(a.id)) return false;
        }
        return found && referenced.size()==occurrences.size();
    }
}
