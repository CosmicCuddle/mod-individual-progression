#include "../src/IndividualProgressionNQuestieProtocol.h"
#include <cassert>
#include <iostream>
using namespace IPNQuestie;
int main()
{
    unsigned checks=0;
    auto check=[&](bool ok){assert(ok);++checks;};
    std::string const token="0123456789abcdef01234567";
    std::string const head="NQIP1\tQ\t"+token+"\t";
    check(Reserved("NQIP1")); check(Reserved(head+"1"));
    check(!Reserved("NQIP10\tQ"));check(!Reserved("other"));
    for(auto bad : {"","0","01","-1","+1","1.0","2147483648","9999999999","1\t2"," 1"})
        check(!ParseRequest(head+bad));
    check(!ParseRequest("NQIP1\tR\t"+token+"\t1"));
    check(!ParseRequest("NQIP1\tQ\txyz\t1"));
    check(!ParseRequest("NQIP1\tQ\t"+std::string(24,'A')+"\t1"));
    check(!ParseRequest(head+std::string(80,'1')));
    auto q=ParseRequest(head+"2147483647");check(q && q->number==MaxRequest);
    q=ParseRequest(head+"1");check(q && q->token==token && q->number==1);
    check(BuildReply(*q,"Test",{0,0,0,true})=="NQIP1\tR\t"+token+"\t1\tTest\t0\t0\t0\t1");
    check(BuildReply(*q,"Test",{13,12,7,false})=="NQIP1\tR\t"+token+"\t1\tTest\t13\t12\t7\t0");
    for(State bad : {State{-1,0,0,true},State{19,0,0,true},State{2,3,0,true},
        State{2,-1,0,true},State{2,2,-1,true},State{2,2,19,true}})
        check(!BuildReply(*q,"Test",bad));
    check(!BuildReply(*q,"Bad\tName",{0,0,0,true}));
    check(!BuildReply(*q,"",{0,0,0,true}));
    check(!BuildReply(*q,std::string(49,'x'),{0,0,0,true}));
    check(!BuildReply(Request{token,0},"Test",{0,0,0,true}));
    check(BuildHint(token,"Test")=="NQIP1\tH\t"+token+"\tTest");
    check(!BuildHint("invalid","Test"));
    check(!BuildHint(token,"Bad\tName"));
    check(!ParseRequest(*BuildHint(token,"Test")));
    check(SameState({0,0,0,true},{0,0,0,true}));
    check(!SameState({0,0,0,true},{1,0,0,true}));
    check(!SameState({13,12,0,true},{13,13,0,true}));
    check(!SameState({13,12,0,true},{13,12,7,true}));
    check(!SameState({13,12,0,true},{13,12,0,false}));
    auto q2=ParseRequest("NQIP1\tQ2\t"+token+"\t1");
    check(q2 && q2->rewards && q2->number==1);
    check(!q->rewards);
    auto q3=ParseRequest("NQIP1\tQ3\t"+token+"\t1");
    check(q3 && q3->compound && q3->rewards && q3->number==1);
    check(!q2->compound && !q->compound);
    check(!ParseRequest("NQIP1\tQ4\t"+token+"\t1"));
    check(!ParseRequest("NQIP1\tQ3\t"+token+"\t1\t7202"));
    check(!ParseRequest("NQIP1\tQ3\t"+token+"\t01"));
    for (std::uint32_t mask : {0u,16u,1u<<18,1u<<19,(1u<<18)|(1u<<19),MaxCompoundMask})
        check(BuildReply(*q3,"Test",{5,5,0,true,mask})=="NQIP1\tR3\t"+token+"\t1\tTest\t5\t5\t0\t1\t"+std::to_string(mask));
    check(!BuildReply(*q3,"Test",{5,5,0,true,MaxCompoundMask+1}));
    check(!BuildReply(*q2,"Test",{5,5,0,true,1u<<18}));
    check(!BuildReply(Request{token,1,false,true},"Test",{5,5,0,true,0}));
    check(!SameState({5,5,0,true,16},{5,5,0,true,16|(1u<<18)}));
    check(!SameState({5,5,0,true,16},{5,5,0,true,16|(1u<<19)}));
    check(!ParseRequest("NQIP1\tQ2\t"+token+"\t01"));
    check(!ParseRequest("NQIP1\tQ2\t"+token+"\t1\t66003"));
    check(BuildReply(*q2,"Test",{6,6,0,true,36})=="NQIP1\tR2\t"+token+"\t1\tTest\t6\t6\t0\t1\t36");
    check(BuildReply(*q2,"Test",{0,0,0,true,0})=="NQIP1\tR2\t"+token+"\t1\tTest\t0\t0\t0\t1\t0");
    check(BuildReply(*q2,"Test",{18,18,0,true,MaxRewardMask}).has_value());
    check(!BuildReply(*q2,"Test",{18,18,0,true,MaxRewardMask+1}));
    check(BuildReply(*q,"Test",{6,6,0,true,36})=="NQIP1\tR\t"+token+"\t1\tTest\t6\t6\t0\t1");
    check(!SameState({6,6,0,true,32},{6,6,0,true,36}));
    check(SameState({6,6,0,true,36},{6,6,0,true,36}));
    RateGate gate;
    check(!gate.Allow(0,100));check(gate.Allow(1,100));check(!gate.Allow(1,101));
    check(!gate.Allow(1,99));check(gate.Allow(1,102));check(gate.Allow(2,102));
    gate.Forget(1);check(gate.Allow(1,102));check(!gate.Allow(1,103));
    RateGate bounded;
    for(std::uint64_t i=1;i<=16384;++i) assert(bounded.Allow(i,100));
    check(!bounded.Allow(16385,101));check(bounded.Allow(16385,220));
    std::cout<<"IP_NQUESTIE_PROTOCOL_PASS checks="<<checks<<" capacity=16384\n";
}
