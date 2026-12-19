// CosmicCuddle: isolated read-only adapter for the MA2 candidate schema.
#pragma once
#include "IndividualProgressionEarnedAuthority.h"
#include <charconv>
#include <limits>
#include <string_view>

namespace IndividualProgressionEarnedAuthority::ReadSql
{
    constexpr std::size_t ColumnCount=25;
    constexpr std::size_t MaxCharacters=256,MaxEvents=18,MaxRows=MaxCharacters*MaxEvents;
    using Cell=std::optional<std::string>;
    using Row=std::array<Cell,ColumnCount>;

    // One statement: include every current active account character, even
    // those without either ledger. Join by GUID, not account, so old-owner
    // evidence is detected rather than silently interpreted as absent.
    inline std::string Select(U32 account,U32 onlyGuid=0)
    {
        if (!account) return {};
        std::string sql=
            "SELECT CAST(c.guid AS CHAR),CAST(c.account AS CHAR),"
            "CAST((SELECT BIT_OR(CAST(1 AS UNSIGNED) << (q.quest-66001)) FROM character_queststatus_rewarded q"
            " WHERE q.guid=c.guid AND q.active=1 AND q.quest BETWEEN 66001 AND 66018) AS CHAR),"
            "CAST((SELECT BIT_OR(CASE q.quest WHEN 8743 THEN 1 WHEN 108743 THEN 2 WHEN 108744 THEN 4 WHEN 10259 THEN 8 END)"
            " FROM character_queststatus_rewarded q WHERE q.guid=c.guid AND q.active=1"
            " AND q.quest IN (8743,108743,108744,10259)) AS CHAR),"
            "CAST(n.character_guid AS CHAR),CAST(n.account_id AS CHAR),CAST(n.revision AS CHAR),CAST(n.revoked AS CHAR),"
            "CAST(e.character_guid AS CHAR),CAST(e.account_id AS CHAR),CAST(e.ordinal AS CHAR),CAST(e.stage AS CHAR),"
            "CAST(e.event_kind AS CHAR),CAST(e.event_id AS CHAR),CAST(e.origin_version AS CHAR),CAST(HEX(e.origin_key) AS CHAR),"
            "CAST(e.observed_at AS CHAR),CAST(a.character_guid AS CHAR),CAST(a.account_id AS CHAR),CAST(a.ceiling AS CHAR),"
            "CAST(a.earned_final_mask AS CHAR),CAST(HEX(a.audit_reference) AS CHAR),CAST(a.revision AS CHAR),"
            "CAST(a.approved_at AS CHAR),CAST(a.revoked AS CHAR)"
            " FROM characters c LEFT JOIN ip_alt_natural_authority n ON n.character_guid=c.guid"
            " LEFT JOIN ip_alt_natural_event e ON e.character_guid=c.guid"
            " LEFT JOIN ip_alt_legacy_authorization a ON a.character_guid=c.guid"
            " WHERE c.deleteDate IS NULL AND c.account="+std::to_string(account);
        if (onlyGuid) sql+=" AND c.guid="+std::to_string(onlyGuid);
        sql+=" ORDER BY c.guid,e.ordinal LIMIT "+std::to_string(onlyGuid?MaxEvents+1:MaxRows+1);
        return sql;
    }

    template<class T> bool Number(Cell const& cell,T& value)
    {
        if (!cell || cell->empty() || cell->size()>20 || (cell->size()>1 && cell->front()=='0')) return false;
        U64 wide=0;
        auto const result=std::from_chars(cell->data(),cell->data()+cell->size(),wide);
        if (result.ec!=std::errc{} || result.ptr!=cell->data()+cell->size() || wide>std::numeric_limits<T>::max())
            return false;
        value=static_cast<T>(wide);
        return true;
    }
    inline bool Bytes(Cell const& cell,std::string& out)
    {
        if (!cell || cell->empty() || cell->size()>256 || cell->size()%2) return false;
        auto nibble=[](char c)->int
        { return c>='0' && c<='9'?c-'0':c>='A' && c<='F'?c-'A'+10:-1; };
        out.clear();
        for (std::size_t i=0;i<cell->size();i+=2)
        {
            int a=nibble((*cell)[i]),b=nibble((*cell)[i+1]);
            if (a<0 || b<0) return false;
            out.push_back(static_cast<char>((a<<4)|b));
        }
        return true;
    }
    inline bool Absent(Row const& row,std::size_t first,std::size_t last)
    {
        for (;first<last;++first) if (row[first]) return false;
        return true;
    }
    inline std::optional<EvidenceRead> DecodeRow(Row const& r)
    {
        EvidenceRead result;
        auto& c=result.character;
        if (!Number(r[0],c.guid) || !Number(r[1],c.account) || !Number(r[2],c.markers) ||
            !Number(r[3],c.questRewards)) return std::nullopt;
        c.active=true; // query is restricted to nondeleted current characters
        if (!Absent(r,4,8))
        {
            NaturalSnapshot n; U8 revoked=0;
            if (!Number(r[4],n.guid) || !Number(r[5],n.account) || !Number(r[6],n.revision) ||
                !Number(r[7],revoked) || revoked>1) return std::nullopt;
            n.revoked=revoked!=0;
            result.natural=n;
        }
        if (!Absent(r,8,17))
        {
            CertifiedEvent e; OriginIdentity o;
            if (!result.natural || !Number(r[8],e.guid) || !Number(r[9],e.account) ||
                !Number(r[10],e.ordinal) || !Number(r[11],e.stage) || !Number(r[12],e.kind) ||
                !Number(r[13],e.id) || !Number(r[14],o.version) || !Bytes(r[15],o.key) ||
                !Number(r[16],o.observedAt)) return std::nullopt;
            o.ordinal=e.ordinal;
            result.natural->events.push_back(e);
            result.origins.push_back(o);
        }
        if (!Absent(r,17,25))
        {
            LegacyEvidence a; U8 revoked=0;
            if (!Number(r[17],a.guid) || !Number(r[18],a.account) || !Number(r[19],a.ceiling) ||
                !Number(r[20],a.finalMask) || !Bytes(r[21],a.auditReference) || !Number(r[22],a.revision) ||
                !Number(r[23],a.approvedAt) || !Number(r[24],revoked) || revoked>1) return std::nullopt;
            a.revoked=revoked!=0;
            result.legacy=a;
        }
        return result;
    }
    inline EvidenceRead HeadOnly(EvidenceRead r)
    {
        if (r.natural) r.natural->events.clear();
        r.origins.clear();
        return r;
    }

    // Reject incomplete account reads, duplicate empty rows, torn heads,
    // conflicting origins and unapproved versions; do not silently skip a
    // damaged alternative. Buyer sentinel distinguishes no alts from failure.
    inline std::optional<std::vector<EvidenceRead>> Decode(U32 buyer,U32 account,U32 approvedVersion,
        std::vector<Row> const& rows,bool single=false)
    {
        if (!buyer || !account || rows.empty() || rows.size()>(single?MaxEvents:MaxRows)) return std::nullopt;
        std::vector<EvidenceRead> result;
        bool foundBuyer=false;
        for (auto const& r:rows)
        {
            auto row=DecodeRow(r);
            if (!row || !row->character.guid || row->character.account!=account ||
                (single && row->character.guid!=buyer)) return std::nullopt;
            if (result.empty() || result.back().character.guid!=row->character.guid)
            {
                if (result.size()>=MaxCharacters || (!result.empty() && result.back().character.guid>=row->character.guid))
                    return std::nullopt;
                foundBuyer=foundBuyer || row->character.guid==buyer;
                result.push_back(*row);
                continue;
            }
            auto& previous=result.back();
            if (!previous.natural || previous.origins.empty() || !row->natural || row->origins.size()!=1 ||
                previous.origins.size()>=MaxEvents || !SameEvidenceRead(HeadOnly(previous),HeadOnly(*row)))
                return std::nullopt;
            for (auto const& o:previous.origins)
                if (o.version==row->origins[0].version && o.key==row->origins[0].key) return std::nullopt;
            previous.natural->events.push_back(row->natural->events[0]);
            previous.origins.push_back(row->origins[0]);
        }
        if (!foundBuyer) return std::nullopt;
        for (auto const& r:result)
            if (!ValidateEvidenceRead(r,r.character.guid,account,approvedVersion)) return std::nullopt;
        return result;
    }

    // Query callable uses the existing Core ResultSet interface (e.g.
    // [](std::string const& sql){ return CharacterDatabase.Query(sql); }).
    // No caller or authority grant is installed. Consumer must own the
    // character lifecycle guard and atomically reassert exact evidence later.
    template<class Query> std::optional<std::vector<EvidenceRead>> Read(Query&& query,
        U32 buyer,U32 account,U32 approvedVersion,bool single=false)
    {
        if (!buyer || !account) return std::nullopt;
        auto rows=query(Select(account,single?buyer:0));
        if (!rows || rows->GetFieldCount()!=ColumnCount || !rows->GetRowCount() ||
            rows->GetRowCount()>(single?MaxEvents:MaxRows)) return std::nullopt;
        auto const count=rows->GetRowCount();
        std::vector<Row> data;
        data.reserve(static_cast<std::size_t>(count));
        do
        {
            if (data.size()>=count) return std::nullopt;
            auto* fields=rows->Fetch();
            if (!fields) return std::nullopt;
            Row row;
            for (std::size_t i=0;i<ColumnCount;++i)
                if (!fields[i].IsNull()) row[i]=fields[i].template Get<std::string>();
            data.push_back(row);
        } while (rows->NextRow());
        if (data.size()!=count) return std::nullopt;
        return Decode(buyer,account,approvedVersion,data,single);
    }
}
