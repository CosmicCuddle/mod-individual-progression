// CosmicCuddle: supplemental exact persisted confirmation inputs.
// Read-only candidate; not a new entitlement reader, runtime caller or
// proof of live character/world/config state. No replacement capture after logout.
#pragma once
#include "IndividualProgressionForwardAssertionSql.h"
#include <memory>

namespace IndividualProgressionForwardOffer
{
    using U32=std::uint32_t;
    // Provisional safety limits, not gameplay/history policy. Never truncate.
    constexpr std::size_t MaxRows=4096,MaxJson=256*1024;
    inline std::string Select(U32 buyer,U32 account)
    {
        if (!buyer || !account) return {};
        auto const b=std::to_string(buyer),a=std::to_string(account);
        std::string sql="WITH ac AS (SELECT guid,account,race,class,level FROM characters WHERE account="+a+
            " AND deleteDate IS NULL), inputs AS (";
        auto add=[&](unsigned tag,std::string const& cells,std::string const& from)
        {
            if (tag) sql+=" UNION ALL ";
            sql+="SELECT CAST(HEX(CAST(JSON_ARRAY("+std::to_string(tag)+","+cells+
                ") AS BINARY)) AS CHAR CHARACTER SET ascii) AS token FROM "+from;
        };
        add(0,"c.guid,c.account,c.race,c.class,c.level","ac c");
        // Include absent, noncanonical and case-variant receipt rows exactly.
        add(1,"s.guid,HEX(s.source),HEX(s.data)","character_settings s JOIN ac c ON s.guid=c.guid WHERE s.source='ip_paid_expansion'");
        add(2,"p.buyer_guid,p.mode,p.reference_guid,p.revision","ip_alt_reference p JOIN ac c ON p.buyer_guid=c.guid");
        std::string tracked="(q.quest BETWEEN 66001 AND 66018 OR q.quest IN (8743,108743,108744,10259))";
        add(3,"q.guid,q.quest,q.active","character_queststatus_rewarded q JOIN ac c ON q.guid=c.guid WHERE "+tracked);
        add(4,"q.guid,q.quest,q.status,q.explored,q.timer,q.mobcount1,q.mobcount2,q.mobcount3,q.mobcount4,"
            "q.itemcount1,q.itemcount2,q.itemcount3,q.itemcount4,q.itemcount5,q.itemcount6,q.playercount",
            "character_queststatus q JOIN ac c ON q.guid=c.guid WHERE "+tracked);
        return sql+") SELECT token FROM inputs WHERE EXISTS (SELECT 1 FROM ac WHERE guid="+b+
            ") ORDER BY token LIMIT "+std::to_string(MaxRows+1);
    }

    class Inputs final
    {
        U32 _buyer,_account;
        std::vector<std::string> _tokens;
        Inputs(U32 buyer,U32 account,std::vector<std::string> tokens)
            : _buyer(buyer),_account(account),_tokens(std::move(tokens)) {}
    public:
        template<class Query> static std::optional<Inputs> Capture(Query&& query,U32 buyer,U32 account)
        {
            if (!buyer || !account) return std::nullopt;
            auto r=query(Select(buyer,account));
            if (!r || r->GetFieldCount()!=1 || !r->GetRowCount() || r->GetRowCount()>MaxRows) return std::nullopt;
            auto count=r->GetRowCount();
            std::vector<std::string> tokens;
            std::size_t bytes=2;
            do
            {
                auto* f=r->Fetch();
                if (!f || f[0].IsNull() || tokens.size()>=count) return std::nullopt;
                auto value=f[0].template Get<std::string>();
                if (value.empty() || value.size()%2 || value.find_first_not_of("0123456789ABCDEF")!=std::string::npos ||
                    value.size()+5>MaxJson-bytes || (!tokens.empty() && tokens.back()>=value)) return std::nullopt;
                bytes+=value.size()+5;
                tokens.push_back(std::move(value));
            } while(r->NextRow());
            if(tokens.size()!=count) return std::nullopt;
            return Inputs(buyer,account,std::move(tokens));
        }

        [[nodiscard]] std::optional<std::string> Exact(U32 buyer,U32 account) const
        {
            if (buyer!=_buyer || account!=_account || _tokens.empty()) return std::nullopt;
            std::string json="[";
            for (auto const& token:_tokens)
            {
                if (json.size()>1) json+=',';
                json+="[\""+token+"\"]";
            }
            json+=']';
            if (json.size()>MaxJson) return std::nullopt;
            constexpr char hex[]="0123456789ABCDEF";
            std::string literal="X'";
            for (unsigned char c:json) {literal+=hex[c>>4];literal+=hex[c&15];}
            literal+='\'';
            return "(WITH actual AS ("+Select(buyer,account)+
                "), expected AS (SELECT j.cells FROM JSON_TABLE(CONVERT("+literal+
                " USING ascii),'$[*]' COLUMNS(cells JSON PATH '$' ERROR ON EMPTY ERROR ON ERROR)) j)"
                " SELECT (SELECT COUNT(*) FROM actual)="+std::to_string(_tokens.size())+
                " AND (SELECT COUNT(*) FROM expected)="+std::to_string(_tokens.size())+
                " AND NOT EXISTS (SELECT 1 FROM expected e WHERE NOT EXISTS (SELECT 1 FROM actual a WHERE"
                " CAST(JSON_ARRAY(a.token) AS BINARY)=CAST(e.cells AS BINARY))))=1";
        }
    };
}

namespace IndividualProgressionEarnedAuthority::EvidencePredicate
{
    inline std::optional<BoundAssertion> BindForwardOffer(std::uint64_t operation,std::uint32_t buyer,
        std::uint32_t account,std::uint32_t policy,std::uint32_t baseline,
        Forward::Sql::Snapshot const& snapshot,IndividualProgressionForwardOffer::Inputs const& inputs,bool single)
    {
        if (!operation || !buyer || !account || !policy || !baseline) return std::nullopt;
        auto forward=IndividualProgressionForwardAssertion::Build(buyer,account,policy,baseline,snapshot);
        auto offer=inputs.Exact(buyer,account);
        if (!forward || !offer) return std::nullopt;
        return BoundAssertion(operation,buyer,account,single,"("+*forward+") AND ("+*offer+")");
    }
}

namespace IndividualProgressionForwardOffer
{
    namespace E=IndividualProgressionEarnedAuthority::EvidencePredicate;
    namespace S=IndividualProgressionEarnedAuthority::Forward::Sql;
    // Verify the exact combined preimage in a single readback statement.
    // The final reservation and debit also repeat this same immutable guard.
    template<class Query> bool Matches(Query&& query,E::BoundAssertion const& evidence,
        std::uint64_t operation,U32 buyer,U32 account,bool single)
    {
        auto row=query("SELECT IF((1"+evidence.For(operation,buyer,account,single)+"),1,0)");
        return row && row->GetRowCount()==1 && row->GetFieldCount()==1 &&
            row->Fetch() && !row->Fetch()[0].IsNull() &&
            row->Fetch()[0].template Get<U32>()==1;
    }

    // One immutable server-side display snapshot, not a payment operation.
    // An operation identity exists only after the original gossip token is consumed.
    class Display final
    {
        U32 _buyer,_account,_policy,_baseline;
        bool _single;
        S::Snapshot _snapshot;
        Inputs _inputs;
        Display(U32 buyer,U32 account,U32 policy,U32 baseline,bool single,S::Snapshot snapshot,Inputs inputs)
            : _buyer(buyer),_account(account),_policy(policy),_baseline(baseline),_single(single),
              _snapshot(std::move(snapshot)),_inputs(std::move(inputs)) {}
    public:
        template<class Query> static std::shared_ptr<Display const> Capture(Query&& query,
            U32 buyer,U32 account,U32 policy,U32 baseline,bool single)
        {
            auto snapshot=S::Read(query,buyer,account,policy,baseline);
            if (!snapshot) return {};
            auto inputs=Inputs::Capture(query,buyer,account);
            if (!inputs) return {};
            auto result=std::shared_ptr<Display const>(new Display(buyer,account,policy,baseline,single,
                std::move(*snapshot),std::move(*inputs)));
            return result->Current(query,buyer,account,single)?result:nullptr;
        }

        template<class Query> bool Current(Query&& query,U32 buyer,U32 account,bool single) const
        {
            if (buyer!=_buyer || account!=_account || single!=_single) return false;
            auto forward=IndividualProgressionForwardAssertion::Build(buyer,account,_policy,_baseline,_snapshot);
            auto offer=_inputs.Exact(buyer,account);
            if (!forward || !offer) return false;
            auto row=query("SELECT IF((("+*forward+") AND ("+*offer+")),1,0)");
            return row && row->GetRowCount()==1 && row->GetFieldCount()==1 && row->Fetch() &&
                !row->Fetch()[0].IsNull() && row->Fetch()[0].template Get<U32>()==1;
        }

        template<class Query> std::optional<E::BoundAssertion> Bind(Query&& query,
            std::uint64_t operation,U32 buyer,U32 account,bool single) const
        {
            if (!operation || buyer!=_buyer || account!=_account || single!=_single) return std::nullopt;
            auto bound=E::BindForwardOffer(operation,buyer,account,_policy,_baseline,_snapshot,_inputs,single);
            if (!bound || !Matches(query,*bound,operation,buyer,account,single)) return std::nullopt;
            return bound;
        }
    };

    template<class Query> std::optional<E::BoundAssertion> CaptureBound(Query&& query,
        std::uint64_t operation,U32 buyer,U32 account,U32 policy,U32 baseline,bool single)
    {
        if (!operation || !buyer || !account || !policy || !baseline) return std::nullopt;
        auto snapshot=S::Read(query,buyer,account,policy,baseline);
        if (!snapshot) return std::nullopt;
        auto inputs=Inputs::Capture(query,buyer,account);
        if (!inputs) return std::nullopt;
        auto bound=E::BindForwardOffer(operation,buyer,account,policy,baseline,*snapshot,*inputs,single);
        if (!bound || !Matches(query,*bound,operation,buyer,account,single)) return std::nullopt;
        return bound;
    }
}
