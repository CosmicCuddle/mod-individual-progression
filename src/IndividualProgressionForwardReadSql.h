// CosmicCuddle: read-only six-table snapshot; no caller, grants or debit.
#pragma once
#include "IndividualProgressionForwardEvidence.h"
#include <algorithm>
#include <charconv>
#include <limits>
#include <string_view>

namespace IndividualProgressionEarnedAuthority::Forward::Sql
{
    using Cell=std::optional<Bytes>;
    constexpr std::size_t Fields=26,MaxTransport=22*1024*1024;
    using Row=std::array<Cell,Fields>;
    // Tags: 0 character, 1 scope, 2 legacy, 3 generation, 4 occurrence,
    // 5 recipient attempt, 6 head, 7 event. Each tag has a fixed field order.
    // NULL padding is significant; HEX for every binary field.
    struct Column { const char* expression; bool hex=false; };
    inline std::string Select(U32 account)
    {
        if (!account) return {};
        std::string sql="WITH ac AS (SELECT guid,account FROM characters WHERE deleteDate IS NULL AND account="+std::to_string(account)+") ";
        auto add=[&](unsigned tag,std::initializer_list<Column> columns,std::string const& from)
        {
            if (tag) sql+=" UNION ALL ";
            sql+="SELECT CAST("+std::to_string(tag)+" AS CHAR CHARACTER SET ascii) AS row_kind";
            unsigned i=0;
            for (auto const& col:columns)
            {
                sql+=",CAST(";
                if (col.hex) sql+="HEX(";
                sql+=col.expression;
                if (col.hex) sql+=")";
                sql+=" AS CHAR CHARACTER SET ascii) AS c"+std::to_string(i++);
            }
            for (;i<Fields-1;++i) sql+=",NULL AS c"+std::to_string(i);
            sql+=" FROM "+from;
        };
        add(0,{{"c.guid"},{"c.account"},{"(SELECT BIT_OR(CAST(1 AS UNSIGNED) << (q.quest-66001)) FROM character_queststatus_rewarded q WHERE q.guid=c.guid AND q.active=1 AND q.quest BETWEEN 66001 AND 66018)"},{"(SELECT BIT_OR(CASE q.quest WHEN 8743 THEN 1 WHEN 108743 THEN 2 WHEN 108744 THEN 4 WHEN 10259 THEN 8 END) FROM character_queststatus_rewarded q WHERE q.guid=c.guid AND q.active=1 AND q.quest IN (8743,108743,108744,10259))"}},"ac c");
        add(1,{{"t.scope_kind"},{"t.scope_id"},{"t.account_id"},{"t.state"},{"t.revision"},{"t.natural_revision"},{"t.allocation_domain"},{"t.audit_id",true},{"t.reason",true},{"t.changed_at"}},"ip_alt_trust_scope t WHERE (t.scope_kind=0 AND t.scope_id=1) OR (t.scope_kind=1 AND t.scope_id="+std::to_string(account)+") OR (t.scope_kind=2 AND EXISTS(SELECT 1 FROM ac c WHERE c.guid=t.scope_id))");
        auto owned=[](char const* table){return std::string(table)+" t JOIN ac c ON c.guid=t.character_guid";};
        add(2,{{"t.character_guid"},{"t.account_id"},{"t.ceiling"},{"t.earned_final_mask"},{"t.audit_reference",true},{"t.revision"},{"t.approved_at"},{"t.revoked"}},owned("ip_alt_legacy_authorization"));
        add(3,{{"t.generation"},{"t.character_guid"},{"t.account_id"},{"t.scope_kind"},{"t.policy_version"},{"t.baseline_version"},{"t.baseline",true},{"t.commission_audit",true},{"t.commissioned_at"},{"t.state"},{"t.revision"},{"t.suspended_at"},{"t.suspend_audit",true},{"t.closed_at"},{"t.close_audit",true}},owned("ip_alt_trust_generation"));
        add(4,{{"t.allocation_domain"},{"t.sequence_id"},{"t.request_key",true},{"t.policy_version"},{"t.stage"},{"t.event_kind"},{"t.event_id"},{"t.canonical_route"},{"t.canonical_start",true},{"t.realm_revision"},{"t.started_at"},{"t.state"},{"t.revision"},{"t.terminal_at"},{"t.completion_proof",true},{"t.invalidate_audit",true}},"ip_alt_trusted_occurrence t WHERE EXISTS(SELECT 1 FROM ip_alt_trusted_attempt a JOIN ac c ON c.guid=a.character_guid WHERE a.allocation_domain=t.allocation_domain AND a.occurrence_sequence=t.sequence_id)");
        add(5,{{"t.attempt_id"},{"t.character_guid"},{"t.account_id"},{"t.generation"},{"t.policy_version"},{"t.allocation_domain"},{"t.occurrence_sequence"},{"t.stage"},{"t.event_kind"},{"t.event_id"},{"t.preparation_epoch"},{"t.generation_revision"},{"t.realm_revision"},{"t.account_revision"},{"t.character_revision"},{"t.fresh_start",true},{"t.started_at"},{"t.state"},{"t.revision"},{"t.credit_proof",true},{"t.credited_at"},{"t.terminal_at"},{"t.invalidate_audit",true}},owned("ip_alt_trusted_attempt"));
        add(6,{{"t.character_guid"},{"t.account_id"},{"t.generation"},{"t.revision"},{"t.revoked"},{"t.revoked_at"},{"t.revoke_audit",true}},owned("ip_alt_natural_authority"));
        add(7,{{"t.character_guid"},{"t.account_id"},{"t.generation"},{"t.ordinal"},{"t.stage"},{"t.event_kind"},{"t.event_id"},{"t.origin_version"},{"t.origin_key",true},{"t.observed_at"},{"t.attempt_id"},{"t.allocation_domain"},{"t.occurrence_sequence"}},owned("ip_alt_natural_event"));
        return sql+" ORDER BY row_kind,c0,c1,c2,c3 LIMIT "+std::to_string(MaxRows+1);
    }
    struct Cursor
    {
        Row const& row; std::size_t i=1; bool ok=true;
        template<class T> void Num(T& out)
        {
            auto const& v=row[i++]; U64 n=0;
            if (!v || v->empty() || v->size()>20 || (v->size()>1 && v->front()=='0')) {ok=false;return;}
            auto p=std::from_chars(v->data(),v->data()+v->size(),n);
            if (p.ec!=std::errc{} || p.ptr!=v->data()+v->size() || n>std::numeric_limits<T>::max()) {ok=false;return;}
            out=static_cast<T>(n);
        }
        void OptNum(std::optional<U64>& out) {if (!row[i]) {++i;return;} U64 n=0;Num(n);out=n;}
        void Blob(Bytes& out)
        {
            auto const& v=row[i++];
            if (!v || v->empty() || v->size()>4096 || v->size()%2) {ok=false;return;}
            auto nib=[](char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:-1;};
            for (std::size_t j=0;j<v->size();j+=2)
            {int a=nib((*v)[j]),b=nib((*v)[j+1]);if(a<0||b<0){ok=false;return;}out.push_back(static_cast<char>(a*16+b));}
        }
        void OptBlob(std::optional<Bytes>& out) {if (!row[i]) {++i;return;} out.emplace();Blob(*out);}
        bool Done() const {if(!ok)return false;for(auto j=i;j<Fields;++j)if(row[j])return false;return true;}
    };
    struct Snapshot { AccountRead evidence; std::vector<Row> rows; };
    inline bool TransportBound(Row const& row,std::size_t& bytes)
    {
        for(auto const& cell:row) if(cell)
        { if(cell->size()>4096 || cell->size()>MaxTransport-bytes)return false; bytes+=cell->size(); }
        return true;
    }
    // Rows come from one successful, complete statement. Preserve raw bytes
    // for the consumer's exact predicate; never infer a missing gate as active.
    inline std::optional<Snapshot> Decode(U32 buyer,U32 account,U32 policy,U32 baseline,std::vector<Row> rows)
    {
        if(rows.empty()||rows.size()>MaxRows)return std::nullopt;
        AccountRead result; std::map<U32,Character> characters;
        bool realm=false,accountGate=false; std::size_t bytes=0; unsigned last=0;
        for(auto const& row:rows)
        {
            if(!TransportBound(row,bytes)||!row[0]||row[0]->size()!=1||row[0]->front()<'0'||row[0]->front()>'7')return std::nullopt;
            unsigned tag=static_cast<unsigned>(row[0]->front()-'0');if(tag<last)return std::nullopt;last=tag;
            Cursor p{row}; U32 guid=0; auto owner=[&]()->Character*{auto it=characters.find(guid);return it==characters.end()?nullptr:&it->second;};
            switch(tag)
            {
            case 0:{Character c; p.Num(c.current.guid);p.Num(c.current.account);p.Num(c.current.markers);p.Num(c.current.questRewards);c.current.active=true;
                if(!p.Done()||!characters.emplace(c.current.guid,std::move(c)).second||characters.size()>MaxCharacters)return std::nullopt;
                break;}
            case 1:{Scope s;p.Num(s.kind);p.Num(s.id);p.Num(s.account);p.Num(s.state);p.Num(s.revision);p.Num(s.naturalRevision);p.OptNum(s.domain);p.Blob(s.audit);p.Blob(s.reason);p.Num(s.changedAt);
                if(!p.Done()||!s.revision)return std::nullopt;
                if(s.kind==0){if(realm)return std::nullopt;realm=true;result.realm=std::move(s);}
                else if(s.kind==1){if(accountGate)return std::nullopt;accountGate=true;result.account=std::move(s);}
                else if(s.kind==2){guid=s.id;auto* c=owner();if(!c||c->scope.revision)return std::nullopt;
                c->scope=std::move(s);}
                else return std::nullopt;
                break;}
            case 2:{LegacyEvidence a;U8 revoked=0;p.Num(a.guid);p.Num(a.account);p.Num(a.ceiling);p.Num(a.finalMask);p.Blob(a.auditReference);p.Num(a.revision);p.Num(a.approvedAt);p.Num(revoked);a.revoked=revoked!=0;guid=a.guid;auto* c=owner();
                if(!p.Done()||revoked>1||!c||c->legacy)return std::nullopt;
                c->legacy=std::move(a);break;}
            case 3:{Generation g;p.Num(g.id);p.Num(g.guid);p.Num(g.account);p.Num(g.scopeKind);p.Num(g.policy);p.Num(g.baselineVersion);p.Blob(g.baseline);p.Blob(g.commissionAudit);p.Num(g.commissionedAt);p.Num(g.state);p.Num(g.revision);p.OptNum(g.suspendedAt);p.OptBlob(g.suspendAudit);p.OptNum(g.closedAt);p.OptBlob(g.closeAudit);guid=g.guid;auto* c=owner();
                if(!p.Done()||!c)return std::nullopt;
                c->generations.push_back(std::move(g));break;}
            case 4:{Occurrence o;p.Num(o.id.first);p.Num(o.id.second);p.Blob(o.requestKey);p.Num(o.policy);p.Num(o.stage);p.Num(o.kind);p.Num(o.eventId);p.Num(o.route);p.Blob(o.canonicalStart);p.Num(o.realmRevision);p.Num(o.startedAt);p.Num(o.state);p.Num(o.revision);p.OptNum(o.terminalAt);p.OptBlob(o.completionProof);p.OptBlob(o.invalidateAudit);
                if(!p.Done())return std::nullopt;
                result.occurrences.push_back(std::move(o));break;}
            case 5:{Attempt a;p.Num(a.id);p.Num(a.guid);p.Num(a.account);p.Num(a.generation);p.Num(a.policy);p.Num(a.occurrence.first);p.Num(a.occurrence.second);p.Num(a.stage);p.Num(a.kind);p.Num(a.eventId);p.Num(a.epoch);p.Num(a.generationRevision);p.Num(a.realmRevision);p.Num(a.accountRevision);p.Num(a.characterRevision);p.Blob(a.freshStart);p.Num(a.startedAt);p.Num(a.state);p.Num(a.revision);p.OptBlob(a.creditProof);p.OptNum(a.creditedAt);p.OptNum(a.terminalAt);p.OptBlob(a.invalidateAudit);guid=a.guid;auto* c=owner();
                if(!p.Done()||!c)return std::nullopt;
                c->attempts.push_back(std::move(a));break;}
            case 6:{Head h;U8 revoked=0;p.Num(h.natural.guid);p.Num(h.natural.account);p.Num(h.generation);p.Num(h.natural.revision);p.Num(revoked);h.natural.revoked=revoked!=0;p.OptNum(h.revokedAt);p.OptBlob(h.revokeAudit);guid=h.natural.guid;auto* c=owner();
                if(!p.Done()||revoked>1||!c)return std::nullopt;
                c->heads.push_back(std::move(h));break;}
            case 7:{Event e;p.Num(e.credit.guid);p.Num(e.credit.account);p.Num(e.generation);p.Num(e.credit.ordinal);p.Num(e.credit.stage);p.Num(e.credit.kind);p.Num(e.credit.id);p.Num(e.origin.version);p.Blob(e.origin.key);p.Num(e.origin.observedAt);p.Num(e.attempt);p.Num(e.occurrence.first);p.Num(e.occurrence.second);e.origin.ordinal=e.credit.ordinal;guid=e.credit.guid;auto* c=owner();
                if(!p.Done()||!c)return std::nullopt;
                auto h=std::find_if(c->heads.begin(),c->heads.end(),[&](Head const& x){return x.generation==e.generation;});if(h==c->heads.end())return std::nullopt;h->events.push_back(std::move(e));break;}
            }
        }
        if(!realm||!accountGate)return std::nullopt;
        for(auto& [guid,c]:characters)
        {
            std::sort(c.generations.begin(),c.generations.end(),[](auto const& a,auto const& b){return a.id<b.id;});
            std::sort(c.attempts.begin(),c.attempts.end(),[](auto const& a,auto const& b){return a.id<b.id;});
            std::sort(c.heads.begin(),c.heads.end(),[](auto const& a,auto const& b){return a.generation<b.generation;});
            for(auto& h:c.heads)std::sort(h.events.begin(),h.events.end(),[](auto const& a,auto const& b){return a.credit.ordinal<b.credit.ordinal;});
            result.characters.push_back(std::move(c));
        }
        std::sort(result.occurrences.begin(),result.occurrences.end(),[](auto const& a,auto const& b){return a.id<b.id;});
        if(!Validate(result,buyer,account,policy,baseline))return std::nullopt;
        return Snapshot{std::move(result),std::move(rows)};
    }
    template<class Query> std::optional<Snapshot> Read(Query&& query,U32 buyer,U32 account,U32 policy,U32 baseline)
    {
        if(!buyer||!account||!policy||!baseline)return std::nullopt;
        auto r=query(Select(account));
        if(!r||r->GetFieldCount()!=Fields||!r->GetRowCount()||r->GetRowCount()>MaxRows)return std::nullopt;
        auto count=r->GetRowCount();std::vector<Row> rows;rows.reserve(static_cast<std::size_t>(count));std::size_t bytes=0;
        do {if(rows.size()>=count)return std::nullopt;auto* f=r->Fetch();if(!f)return std::nullopt;Row row;
            for(std::size_t i=0;i<Fields;++i)if(!f[i].IsNull())row[i]=f[i].template Get<std::string>();
            if(!TransportBound(row,bytes))return std::nullopt;
            rows.push_back(std::move(row));}while(r->NextRow());
        if(rows.size()!=count)return std::nullopt;
        return Decode(buyer,account,policy,baseline,std::move(rows));
    }
}
