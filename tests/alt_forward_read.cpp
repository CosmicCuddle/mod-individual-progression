#include "../src/IndividualProgressionForwardReadSql.h"
#include <cassert>
#include <iostream>
#include <memory>
using namespace IndividualProgressionEarnedAuthority;
using namespace IndividualProgressionEarnedAuthority::Forward;
using namespace IndividualProgressionEarnedAuthority::Forward::Sql;
static Row R(std::initializer_list<const char*> fields)
{
    Row row{};std::size_t i=0;for(auto v:fields){assert(i<Fields);if(v)row[i]=v;++i;}return row;
}
struct Field { Cell v; bool IsNull()const{return !v;} template<class T>T Get()const{return *v;} };
struct Result
{
    std::vector<Row> rows;std::size_t index=0,count=0;std::array<Field,Fields> fields;
    std::size_t GetFieldCount()const{return Fields;}std::size_t GetRowCount()const{return count;}
    Field* Fetch(){if(index>=rows.size())return nullptr;for(std::size_t i=0;i<Fields;++i)fields[i].v=rows[index][i];return fields.data();}
    bool NextRow(){return ++index<rows.size();}
};
int main()
{
    std::vector<Row> rows{
        R({"0","10","42","64","0"}),R({"0","11","42","64","0"}),
        R({"1","0","1","0","1","5","0","7","61","62","10"}),
        R({"1","1","42","42","1","5","0",nullptr,"61","62","10"}),
        R({"1","2","10","42","1","5","8",nullptr,"61","62","10"}),
        R({"1","2","11","42","1","5","8",nullptr,"61","62","10"}),
        R({"2","11","42","7","1","0061","20","10","0"}),
        R({"3","1","10","42","2","1","1","00FF","61","10","1","1",nullptr,nullptr,nullptr,nullptr}),
        R({"3","2","11","42","2","1","1","62","61","10","1","1",nullptr,nullptr,nullptr,nullptr}),
        R({"4","7","9","61","1","7","0","351019","9","62","5","11","1","2","12","63",nullptr}),
        R({"5","100","10","42","1","1","7","9","7","0","351019","11","1","5","5","5","61","11","2","3","62","12","13",nullptr}),
        R({"5","101","11","42","2","1","7","9","7","0","351019","11","1","5","5","5","61","11","1","2","62","12",nullptr,nullptr}),
        R({"6","10","42","1","2","0",nullptr,nullptr}),
        R({"7","10","42","1","1","7","0","351019","1","49504E3100000000000000070000000000000009000700055B2B","12","100","7","9"})};
    auto read=Decode(10,42,1,1,rows);assert(read&&read->rows==rows);
    assert(read->evidence.characters[0].generations[0].baseline==std::string("\0\xFF",2));
    assert(read->evidence.characters[1].legacy->auditReference==std::string("\0a",2));
    assert(read->evidence.characters[1].heads.empty());
    auto bad=rows;bad.erase(bad.begin()+4);assert(!Decode(10,42,1,1,bad));
    bad=rows;bad[7][3]="43";assert(!Decode(10,42,1,1,bad));
    bad=rows;bad[7][7]="0G";assert(!Decode(10,42,1,1,bad));
    bad=rows;bad[7][25]="1";assert(!Decode(10,42,1,1,bad));
    bad=rows;bad[12][5]="2";assert(!Decode(10,42,1,1,bad));
    bad=rows;bad.pop_back();assert(!Decode(10,42,1,1,bad));
    bad=rows;bad[13][9]="00";assert(!Decode(10,42,1,1,bad));
    bad=rows;bad[0][1]="4294967296";assert(!Decode(10,42,1,1,bad));
    bad=rows;bad[10][21]="11";assert(!Decode(10,42,1,1,bad));
    bad=rows;bad[4][5]="0";bad.insert(bad.begin()+5,rows[4]);assert(!Decode(10,42,1,1,bad));
    bad=rows;auto duplicate=rows[9];duplicate[2]="10";bad.insert(bad.begin()+10,duplicate);assert(!Decode(10,42,1,1,bad));
    auto sql=Select(42);assert(sql.find("WITH ac AS") == 0 && sql.find("LIMIT 4097")!=std::string::npos && sql.find("JOIN ac c ON c.guid=t.character_guid")!=std::string::npos);
    assert(Select(0).empty());
    unsigned calls=0;auto query=[&](std::string const& s){assert(s==sql);++calls;auto r=std::make_unique<Result>();r->rows=rows;r->count=rows.size();return r;};
    assert(Read(query,10,42,1,1)&&calls==1);
    auto shortRead=[&](std::string const&){auto r=std::make_unique<Result>();r->rows=rows;r->count=rows.size()+1;return r;};
    assert(!Read(shortRead,10,42,1,1));
    std::cout<<"forward read transport and normalized decode: PASS\n";
}
