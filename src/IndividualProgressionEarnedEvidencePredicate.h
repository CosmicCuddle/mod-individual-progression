// CosmicCuddle: exact earned evidence SQL assertion candidate, MA2.
// Requires separately pinned DEV-04 read adapter. No runtime caller yet.
// A predicate is not a writer lock, producer certification or permission
// to debit: use only under the reviewed reservation/atomic debit boundary.
#pragma once
#include "IndividualProgressionEarnedAuthorityReadSql.h"
#include "IndividualProgressionEarnedDebitAssertion.h"

namespace IndividualProgressionEarnedAuthority::EvidencePredicate
{
    namespace R=ReadSql;
    inline std::string Hex(std::string_view bytes)
    {
        constexpr char digits[]="0123456789ABCDEF";
        std::string out;
        out.reserve(bytes.size()*2);
        for (unsigned char byte:bytes)
        {
            out+=digits[byte>>4]; out+=digits[byte&15];
        }
        return out;
    }

    // Reproduce the exact 25-column reader shape, including absence,
    // both independent revisions, revocation and binary origin/audit bytes.
    inline R::Row Encode(EvidenceRead const& row,std::size_t event)
    {
        R::Row r{};
        auto set=[&](std::size_t column,auto value){r[column]=std::to_string(value);};
        auto const& c=row.character;
        set(0,c.guid); set(1,c.account); set(2,c.markers); set(3,c.questRewards);
        if (row.natural)
        {
            auto const& n=*row.natural;
            set(4,n.guid); set(5,n.account); set(6,n.revision); set(7,n.revoked);
            if (!n.events.empty())
            {
                auto const& e=n.events[event]; auto const& o=row.origins[event];
                set(8,e.guid); set(9,e.account); set(10,e.ordinal); set(11,e.stage);
                set(12,e.kind); set(13,e.id); set(14,o.version); r[15]=Hex(o.key);
                set(16,o.observedAt);
            }
        }
        if (row.legacy)
        {
            auto const& a=*row.legacy;
            set(17,a.guid); set(18,a.account); set(19,a.ceiling); set(20,a.finalMask);
            r[21]=Hex(a.auditReference); set(22,a.revision); set(23,a.approvedAt); set(24,a.revoked);
        }
        return r;
    }

    // Exact complete current account (or single buyer) snapshot comparison
    // in ONE statement, reusing the actual reader query. All string bytes
    // are hex literals; no client or caller-supplied SQL identifiers.
    // Count + distinct GUID/ordinal + exact matches rejects missing,
    // additional, substituted or duplicated rows, including no-evidence
    // alternatives. No grant, no policy/receipt/reference-cap decisions.
    inline std::optional<std::string> Exact(U32 buyer,U32 account,U32 approvedVersion,
        std::vector<EvidenceRead> const& snapshot,bool single=false)
    {
        if (!buyer || !account || snapshot.empty() || snapshot.size()>R::MaxCharacters ||
            (single && snapshot.size()!=1)) return std::nullopt;
        U32 previous=0; bool found=false;
        std::size_t count=0;
        std::string matches;
        for (auto const& row:snapshot)
        {
            auto guid=row.character.guid;
            if (guid<=previous || (single && guid!=buyer) ||
                !ValidateEvidenceRead(row,guid,account,approvedVersion))
                return std::nullopt;
            previous=guid; found|=guid==buyer;
            // Reject duplicate version/key even in synthetic caller input.
            for (std::size_t i=0;i<row.origins.size();++i)
                for (std::size_t j=0;j<i;++j)
                    if (row.origins[i].version==row.origins[j].version &&
                        row.origins[i].key==row.origins[j].key) return std::nullopt;
            auto n=row.natural && !row.natural->events.empty()?row.natural->events.size():std::size_t(1);
            for (std::size_t i=0;i<n;++i)
            {
                auto encoded=Encode(row,i);
                if (count++) matches+=" OR ";
                matches+="(";
                for (std::size_t col=0;col<encoded.size();++col)
                {
                    if (col) matches+=" AND ";
                    auto name="ev.c"+std::to_string(col);
                    // Null-safe exact byte comparison. Reader CAST/HEX
                    // columns are canonical ASCII, not collation equality.
                    matches+=encoded[col]?"BINARY "+name+" <=> 0x"+Hex(*encoded[col]):name+" IS NULL";
                }
                matches+=")";
                // Bound query size; caller must refuse, never truncate.
                if (matches.size()>1024u*1024u) return std::nullopt;
            }
        }
        if (!found || !count || count>(single?R::MaxEvents:R::MaxRows)) return std::nullopt;
        auto size=std::to_string(count);
        std::string aliases;
        for (std::size_t col=0;col<R::ColumnCount;++col)
        {
            if (col) aliases+=",";
            aliases+="c"+std::to_string(col);
        }
        return "(SELECT COUNT(*)="+size+" AND COUNT(DISTINCT ev.c0,COALESCE(ev.c10,'0'))="+size+
            " AND COALESCE(SUM(CASE WHEN ("+matches+") THEN 1 ELSE 0 END),0)="+size+
            " FROM ("+R::Select(account,single?buyer:0)+") AS ev("+aliases+"))";
    }
    // No raw caller-supplied SQL can enter the bound assertion object.
    inline std::optional<BoundAssertion> Bind(U64 operation,U32 buyer,U32 account,U32 approvedVersion,
        std::vector<EvidenceRead> const& snapshot,bool single)
    {
        if (!operation) return std::nullopt;
        auto exact=Exact(buyer,account,approvedVersion,snapshot,single);
        if (!exact) return std::nullopt;
        return BoundAssertion(operation,buyer,account,single,std::move(*exact));
    }
}
