// CosmicCuddle: candidate exact forward-evidence preimage assertion.
// Read-only; this is not entitlement projection or a purchase caller.
#pragma once
#include "IndividualProgressionForwardReadSql.h"
#include "IndividualProgressionEarnedDebitAssertion.h"
#include <set>

namespace IndividualProgressionForwardAssertion
{
    namespace F=IndividualProgressionEarnedAuthority::Forward;
    namespace S=F::Sql;
    // Provisional bounded SQL payload, not a gameplay or history limit.
    // Refuse oversize snapshots; never truncate or substitute a digest.
    constexpr std::size_t MaxExpectedJson=1024*1024;

    inline std::optional<std::string> Build(IndividualProgressionEarnedAuthority::U32 buyer,IndividualProgressionEarnedAuthority::U32 account,IndividualProgressionEarnedAuthority::U32 policy,
        IndividualProgressionEarnedAuthority::U32 baseline,S::Snapshot const& snapshot)
    {
        // Verify the original exact transport again; never recapture live data.
        if (!S::Decode(buyer,account,policy,baseline,snapshot.rows))
            return std::nullopt;
        std::set<S::Row> unique;
        std::string json="[";
        for (auto const& row:snapshot.rows)
        {
            if (!unique.insert(row).second) return std::nullopt;
            if (json.size()>1) json+=',';
            json+='[';
            bool first=true;
            for (auto const& cell:row)
            {
                if (!first) json+=',';
                first=false;
                if (!cell) json+="null";
                else
                {
                    // Reader transports only ASCII decimal or uppercase HEX.
                    if (cell->empty() || cell->find_first_not_of("0123456789ABCDEF")!=std::string::npos)
                        return std::nullopt;
                    json+='"'; json+=*cell; json+='"';
                }
                if (json.size()>MaxExpectedJson) return std::nullopt;
            }
            json+=']';
        }
        json+=']';
        if (json.size()>MaxExpectedJson) return std::nullopt;
        constexpr char hex[]="0123456789ABCDEF";
        std::string literal="X'";
        literal.reserve(2*json.size()+3);
        for (unsigned char c:json) {literal+=hex[c>>4];literal+=hex[c&15];}
        literal+='\'';
        std::string array="JSON_ARRAY(a.row_kind";
        for (std::size_t i=0;i<S::Fields-1;++i) array+=",a.c"+std::to_string(i);
        array+=")";
        // Exact set equality: validated expected rows are unique, each must
        // occur in current rows, and the counts must agree. The reader's
        // LIMIT includes the overflow sentinel, so additional rows refuse.
        // Both JSON arrays are rendered within the same server, preserving
        // string/NULL identity, ordering within each row and all exact bytes.
        return "(WITH actual AS ("+S::Select(account)+
            "), expected AS (SELECT j.cells FROM JSON_TABLE(CONVERT("+literal+
            " USING ascii),'$[*]' COLUMNS(cells JSON PATH '$' ERROR ON EMPTY ERROR ON ERROR)) j)"
            // A pending terminal settlement can already have a committed
            // event/marker. Exact evidence equality alone is insufficient.
            // Block forward purchase evidence for the original account (or
            // current owner of the affected GUID) until audited resolution.
            // Do not erase/revoke any earned evidence or block other accounts.
            // Missing intent schema fails closed; only the forward candidate
            // uses this predicate, never the ordinary gameplay reader.
            " SELECT NOT EXISTS (SELECT 1 FROM ip_alt_settlement_intent i"
            " LEFT JOIN characters c ON c.guid=i.character_guid"
            " WHERE i.state=0 AND (i.account_id="+std::to_string(account)+
            " OR c.account="+std::to_string(account)+"))"
            // Unresolved pre-allocation intent also blocks both the original
            // account and any current account owning the affected GUID.
            " AND NOT EXISTS (SELECT 1 FROM ip_alt_allocation_intent i"
            " LEFT JOIN characters c ON c.guid=i.character_guid"
            " WHERE i.state=0 AND (i.account_id="+std::to_string(account)+
            " OR c.account="+std::to_string(account)+"))"
            " AND (SELECT COUNT(*) FROM actual)="+std::to_string(snapshot.rows.size())+
            " AND (SELECT COUNT(*) FROM expected)="+std::to_string(snapshot.rows.size())+
            " AND NOT EXISTS (SELECT 1 FROM expected e WHERE NOT EXISTS (SELECT 1 FROM actual a WHERE CAST("+
            array+" AS BINARY)=CAST(e.cells AS BINARY))) )=1";
    }
}

namespace IndividualProgressionEarnedAuthority::EvidencePredicate
{
    inline std::optional<BoundAssertion> BindForward(std::uint64_t operation,std::uint32_t buyer,
        std::uint32_t account,std::uint32_t policy,std::uint32_t baseline,
        Forward::Sql::Snapshot const& snapshot,bool single)
    {
        if (!operation || !buyer || !account || !policy || !baseline) return std::nullopt;
        auto predicate=IndividualProgressionForwardAssertion::Build(buyer,account,policy,baseline,snapshot);
        if (!predicate) return std::nullopt;
        return BoundAssertion(operation,buyer,account,single,std::move(*predicate));
    }
}
