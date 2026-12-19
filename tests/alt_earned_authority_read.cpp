#include "../src/IndividualProgressionEarnedAuthorityReadSql.h"
#include <cassert>
#include <iostream>
#include <memory>
using namespace IndividualProgressionEarnedAuthority;
using namespace IndividualProgressionEarnedAuthority::ReadSql;

static Row Empty(U32 guid,U32 account=42,U32 markers=0,U32 rewards=0)
{
    Row r;
    r[0]=std::to_string(guid); r[1]=std::to_string(account);
    r[2]=std::to_string(markers); r[3]=std::to_string(rewards);
    return r;
}
static Row Earned(U64 ordinal=1)
{
    Row r=Empty(11,42,StageBit(7)|StageBit(13),0);
    r[4]="11"; r[5]="42"; r[6]="9"; r[7]="0";
    r[8]="11"; r[9]="42"; r[10]=std::to_string(ordinal);
    r[11]=ordinal==1?"7":"13"; r[12]="0"; r[13]=ordinal==1?"351019":"25315";
    r[14]="1"; r[15]=ordinal==1?"0041FF":"0042FF"; r[16]="123";
    r[17]="11"; r[18]="42"; r[19]="7"; r[20]="1";
    r[21]="0061"; r[22]="20"; r[23]="100"; r[24]="0";
    return r;
}
struct MockField
{
    Cell value;
    bool IsNull() const { return !value; }
    template<class T> T Get() const { return *value; }
};
struct MockResult
{
    std::vector<Row> data;
    std::size_t count=0,index=0,columns=ColumnCount;
    std::array<MockField,ColumnCount> fields;
    std::size_t GetFieldCount() const { return columns; }
    std::size_t GetRowCount() const { return count; }
    MockField* Fetch()
    {
        if (index>=data.size()) return nullptr;
        for (std::size_t i=0;i<ColumnCount;++i) fields[i].value=data[index][i];
        return fields.data();
    }
    bool NextRow() { return ++index<data.size(); }
};
int main()
{
    auto buyer=Empty(10),first=Earned(),second=Earned(2),paid=Empty(12,42,127);
    std::vector<Row> rows{buyer,first,second,paid};
    auto read=Decode(10,42,1,rows);
    assert(read && read->size()==3 && !(*read)[0].natural && !(*read)[2].legacy);
    auto const& proof=(*read)[1];
    assert(proof.natural && proof.natural->revision==9 && proof.natural->events.size()==2);
    assert(proof.origins[0].key==std::string("\0A\xFF",3) && proof.legacy->auditReference==std::string("\0a",2));
    auto earned=EvaluateNatural(proof.character,*proof.natural);
    assert(earned && earned->earnedCeiling==13 && earned->earnedFinalMask==3);
    assert(Decode(10,42,0,{buyer}));
    assert(Decode(11,42,1,{first,second},true));
    assert(!Decode(11,42,1,{buyer,first},true));
    assert(!Decode(10,42,1,{}));
    assert(!Decode(10,42,1,{first,second}));
    assert(!Decode(10,42,0,rows));
    assert(!Decode(10,42,1,{buyer,buyer}));
    assert(!Decode(10,42,1,{buyer,second,first}));
    assert(!Decode(10,42,1,{buyer,paid,first}));
    for (unsigned column:{1u,5u,9u,18u})
    {
        auto bad=first; bad[column]="43";
        assert(!Decode(10,42,1,{buyer,bad}));
    }
    for (unsigned column:{7u,24u})
    {
        auto bad=first; bad[column]="2";
        assert(!Decode(10,42,1,{buyer,bad}));
    }
    auto bad=first; bad[6]="18446744073709551616"; assert(!Decode(10,42,1,{buyer,bad}));
    bad=first; bad[14]="4294967296"; assert(!Decode(10,42,1,{buyer,bad}));
    bad=first; bad[11]="263"; assert(!Decode(10,42,1,{buyer,bad}));
    bad=first; bad[15]="00GG"; assert(!Decode(10,42,1,{buyer,bad}));
    bad=first; bad[15]=std::string(258,'A'); assert(!Decode(10,42,1,{buyer,bad}));
    bad=first; bad[4].reset(); assert(!Decode(10,42,1,{buyer,bad}));
    bad=first; for (unsigned i=4;i<8;++i) bad[i].reset(); assert(!Decode(10,42,1,{buyer,bad}));
    bad=second; bad[6]="10"; assert(!Decode(10,42,1,{buyer,first,bad}));
    bad=second; bad[22]="21"; assert(!Decode(10,42,1,{buyer,first,bad}));
    bad=second; bad[15]=first[15]; assert(!Decode(10,42,1,{buyer,first,bad}));
    bad=second; for (unsigned i=8;i<17;++i) bad[i].reset(); assert(!Decode(10,42,1,{buyer,first,bad}));
    std::vector<Row> oversized;
    for (U32 i=1;i<=257;++i) oversized.push_back(Empty(i));
    assert(!Decode(10,42,1,oversized));
    unsigned calls=0;
    auto query=[&](std::string const& sql)
    {
        ++calls;
        assert(sql.find("WHERE c.deleteDate IS NULL AND c.account=42 ORDER BY c.guid,e.ordinal LIMIT 4609")!=std::string::npos);
        auto r=std::make_unique<MockResult>(); r->data=rows; r->count=rows.size(); return r;
    };
    assert(Read(query,10,42,1) && calls==1);
    auto missing=[](std::string const&){return std::unique_ptr<MockResult>{};};
    assert(!Read(missing,10,42,1));
    auto truncated=[&](std::string const&)
    {auto r=std::make_unique<MockResult>(); r->data=rows; r->count=rows.size()+1; return r;};
    assert(!Read(truncated,10,42,1));
    assert(Select(42,11).find(" AND c.guid=11 ORDER BY c.guid,e.ordinal LIMIT 19")!=std::string::npos);
    assert(Select(0).empty());
    std::cout << "MA2 read adapter and exact row reconstruction: PASS\n";
}
