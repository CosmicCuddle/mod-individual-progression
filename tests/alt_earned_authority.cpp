#include "../src/IndividualProgressionEarnedAuthority.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionEarnedAuthority;

int main()
{
    // Positive eligible solo/group diagnostic credit; not certification.
    BossCredit credit{true,true,true,true};
    assert(MayObserveBoss(7,351019,credit));
    assert(MayObserveBoss(13,25315,credit));
    assert(!MayObserveBoss(7,15990,credit));
    assert(!MayObserveBoss(11,23863,credit));
    for (unsigned i=0;i<4;++i)
    {
        auto bad=credit;
        if (i==0) bad.rewardAllowed=false;
        if (i==1) bad.attributed=false;
        if (i==2) bad.killerLootEligible=false;
        if (i==3) bad.recipientLootEligible=false;
        assert(!MayObserveBoss(7,351019,bad));
    }
    CurrentCharacter c{10,42,262143,15,true};
    NaturalSnapshot empty{10,42,0,false,{}};
    auto proof=EvaluateNatural(c,empty);
    // Even all raw markers (paid, GM-set, imported or unverified) cannot
    // establish any earned history without independently certified events.
    assert(proof && proof->earnedCeiling==0 && proof->earnedFinalMask==0);
    NaturalSnapshot kt{10,42,1,false,{{10,42,7,0,351019,1}}};
    proof=EvaluateNatural(c,kt);
    assert(proof && proof->earnedCeiling==7 && proof->earnedFinalMask==1 && proof->revision==1);
    NaturalSnapshot kj{10,42,1,false,{{10,42,13,0,25315,1}}};
    proof=EvaluateNatural(c,kj);
    assert(proof && proof->earnedCeiling==13 && proof->earnedFinalMask==2);
    auto both=kt;
    both.revision=2;
    both.events.push_back({10,42,13,0,25315,2});
    proof=EvaluateNatural(c,both);
    assert(proof && proof->earnedCeiling==13 && proof->earnedFinalMask==3);
    NaturalSnapshot quest{10,42,1,false,{{10,42,4,1,8743,1}}};
    proof=EvaluateNatural(c,quest);
    assert(proof && proof->earnedCeiling==4 && proof->earnedFinalMask==0);
    NaturalSnapshot entry{10,42,1,false,{{10,42,8,1,10259,1}}};
    proof=EvaluateNatural(c,entry);
    assert(proof && proof->earnedCeiling==0 && proof->earnedFinalMask==0);
    auto wrong=c; wrong.account=43; assert(!EvaluateNatural(wrong,kt));
    wrong=c; wrong.guid=11; assert(!EvaluateNatural(wrong,kt));
    wrong=c; wrong.active=false; assert(!EvaluateNatural(wrong,kt));
    wrong=c; wrong.markers&=~StageBit(7); assert(!EvaluateNatural(wrong,kt));
    wrong=c; wrong.questRewards=0; assert(!EvaluateNatural(wrong,quest));
    wrong=c; wrong.markers=262144; assert(!EvaluateNatural(wrong,kt));
    auto bad=kt; bad.revoked=true; assert(!EvaluateNatural(c,bad));
    bad=kt; bad.revision=2; assert(!EvaluateNatural(c,bad));
    bad=kt; bad.events[0].account=99; assert(!EvaluateNatural(c,bad));
    bad=kt; bad.events[0].guid=99; assert(!EvaluateNatural(c,bad));
    bad=kt; bad.events[0].id=15990; assert(!EvaluateNatural(c,bad));
    bad=kt; bad.events[0].kind=2; assert(!EvaluateNatural(c,bad));
    bad=kt; bad.events[0].revision=0; assert(!EvaluateNatural(c,bad));
    bad=kt; bad.revision=2; bad.events.push_back({10,42,7,0,351019,2});
    assert(!EvaluateNatural(c,bad));
    bad=both; bad.events[0].revision=2; assert(!EvaluateNatural(c,bad));
    // Account projection: same account, exact character identity, buyer
    // sentinel, no silent substitution of an unrelated or incomplete row.
    NaturalAccountRow buyer{c,empty};
    NaturalAccountRow earned{{11,42,StageBit(7),0,true},
        {11,42,1,false,{{11,42,7,0,351019,1}}}};
    NaturalAccountRow paidOnly{{12,42,127,0,true},{12,42,0,false,{}}};
    std::vector<NaturalAccountRow> accountRows{buyer,earned,paidOnly};
    auto accountProof=ProjectNaturalAccount(10,42,accountRows);
    assert(accountProof && accountProof->size()==2);
    assert((*accountProof)[0].guid==11 && (*accountProof)[0].earnedCeiling==7 &&
        (*accountProof)[0].earnedFinalMask==1 && (*accountProof)[0].revision==1);
    assert((*accountProof)[1].guid==12 && (*accountProof)[1].earnedCeiling==0 &&
        (*accountProof)[1].earnedFinalMask==0 && (*accountProof)[1].revision==0);
    assert(ProjectNaturalAccount(10,42,{buyer})->empty());
    assert(!ProjectNaturalAccount(10,42,{earned,paidOnly}));
    assert(!ProjectNaturalAccount(10,42,{buyer,paidOnly,earned}));
    assert(!ProjectNaturalAccount(10,42,{buyer,earned,earned}));
    assert(!ProjectNaturalAccount(10,42,{}));
    assert(!ProjectNaturalAccount(0,42,accountRows));
    assert(!ProjectNaturalAccount(10,0,accountRows));
    auto corrupt=accountRows;
    corrupt[1].character.account=43;
    assert(!ProjectNaturalAccount(10,42,corrupt));
    corrupt=accountRows; corrupt[1].natural.account=43;
    assert(!ProjectNaturalAccount(10,42,corrupt));
    corrupt=accountRows; corrupt[1].natural.revoked=true;
    assert(!ProjectNaturalAccount(10,42,corrupt));
    corrupt=accountRows; corrupt[1].character.active=false;
    assert(!ProjectNaturalAccount(10,42,corrupt));
    corrupt=accountRows; corrupt[1].natural.events[0].guid=12;
    assert(!ProjectNaturalAccount(10,42,corrupt));
    assert(!ProjectNaturalAccount(10,42,std::vector<NaturalAccountRow>(257,buyer)));
    std::cout << "earned authority policy, diagnostic attribution and account projection: PASS\n";
}
