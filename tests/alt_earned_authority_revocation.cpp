#include "../src/IndividualProgressionEarnedAuthority.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionEarnedAuthority;

int main()
{
    CurrentCharacter c{10,42,StageBit(7)|StageBit(13),0,true};
    NaturalSnapshot natural{10,42,9,false,{{10,42,13,0,25315,1}}};
    EvidenceRead original{c,natural,{{1,1,"encounter-a",123}},
        LegacyEvidence{10,42,7,1,"audit-a",20,100,false}};
    auto both=ProjectEvidenceSources(original,10,42,1);
    assert(both && both->natural->earnedCeiling==13 && both->natural->earnedFinalMask==2);
    assert(both->legacy->earnedCeiling==7 && both->legacy->earnedFinalMask==1);
    auto revoked=original;
    revoked.natural->revoked=true;
    revoked.natural->revision++;
    revoked.character.markers=StageBit(7); // revoked natural source no longer has current marker
    auto read=ValidateEvidenceRead(revoked,10,42,1);
    assert(read && read->natural->revoked && read->natural->events.size()==1 && read->origins.size()==1);
    auto sources=ProjectEvidenceSources(revoked,10,42,1);
    assert(sources && sources->natural->earnedCeiling==0 && sources->natural->earnedFinalMask==0 && sources->natural->revision==10);
    assert(sources->legacy->earnedCeiling==7 && sources->legacy->revision==20);
    assert(!SameEvidenceRead(original,revoked));
    auto legacyRevoked=original;
    legacyRevoked.legacy->revoked=true;
    legacyRevoked.legacy->revision++;
    legacyRevoked.character.markers=StageBit(13);
    sources=ProjectEvidenceSources(legacyRevoked,10,42,1);
    assert(sources && sources->natural->earnedCeiling==13 && sources->legacy->earnedCeiling==0 && sources->legacy->earnedFinalMask==0 && sources->legacy->revision==21);
    auto allRevoked=revoked;
    allRevoked.legacy->revoked=true;
    allRevoked.legacy->revision++;
    allRevoked.character.markers=0;
    sources=ProjectEvidenceSources(allRevoked,10,42,1);
    assert(sources && sources->natural->earnedCeiling==0 && sources->legacy->earnedCeiling==0);
    EvidenceRead absent{c,std::nullopt,{},std::nullopt};
    sources=ProjectEvidenceSources(absent,10,42,1);
    assert(sources && !sources->natural && !sources->legacy);
    auto invalid=revoked; invalid.natural->events[0].id=15990;
    assert(!ProjectEvidenceSources(invalid,10,42,1));
    invalid=revoked; invalid.natural->events[0].account=43;
    assert(!ProjectEvidenceSources(invalid,10,42,1));
    invalid=revoked; invalid.origins[0].key.clear();
    assert(!ProjectEvidenceSources(invalid,10,42,1));
    invalid=revoked; invalid.natural->events[0].ordinal=2;
    assert(!ProjectEvidenceSources(invalid,10,42,1));
    invalid=revoked; invalid.natural->revision=0;
    assert(!ProjectEvidenceSources(invalid,10,42,1));
    invalid=revoked; invalid.character.markers=0;
    assert(!ProjectEvidenceSources(invalid,10,42,1)); // unrevoked legacy lacks current evidence
    assert(!ProjectEvidenceSources(std::nullopt,10,42,1));
    // Distinct milestones cannot reuse one event-specific origin key,
    // even when bypassing the SQL decoder through the typed policy API.
    auto repeated=original;
    repeated.natural->events.push_back({10,42,7,0,351019,2});
    repeated.origins.push_back({2,1,"encounter-a",124});
    assert(!ValidateEvidenceRead(repeated,10,42,1));
    assert(!ProjectEvidenceSources(repeated,10,42,1));
    repeated.natural->revoked=true;
    assert(!ValidateEvidenceRead(repeated,10,42,1));
    assert(!ProjectEvidenceSources(repeated,10,42,1));
    repeated.origins[1].key="encounter-b";
    auto retained=ProjectEvidenceSources(repeated,10,42,1);
    assert(retained && retained->natural->earnedCeiling==0 && retained->legacy->earnedCeiling==7);
    repeated.natural->revoked=false;
    retained=ProjectEvidenceSources(repeated,10,42,1);
    assert(retained && retained->natural->earnedFinalMask==3);
    CurrentCharacter q{10,42,0,0,true};
    NaturalSnapshot removedQuest{10,42,2,true,{{10,42,4,1,8743,1}}};
    auto zero=EvaluateNatural(q,removedQuest);
    assert(zero && zero->earnedCeiling==0 && zero->revision==2);
    removedQuest.revoked=false;
    assert(!EvaluateNatural(q,removedQuest));
    NaturalAccountRow buyer{c,{10,42,0,false,{}}};
    NaturalAccountRow eligible{{11,42,StageBit(7),0,true},{11,42,1,false,{{11,42,7,0,351019,1}}}};
    NaturalAccountRow other{revoked.character,*revoked.natural};
    other.character.guid=12; other.natural.guid=12; other.natural.events[0].guid=12;
    auto account=ProjectNaturalAccount(10,42,{buyer,eligible,other});
    assert(account && account->size()==2 && (*account)[0].earnedCeiling==7 && (*account)[1].earnedCeiling==0);
    account=ProjectNaturalAccount(10,42,{buyer,other});
    assert(account && account->size()==1 && (*account)[0].earnedCeiling==0);
    account=ProjectNaturalAccount(12,42,{buyer,eligible,other});
    assert(account && account->size()==2 && (*account)[1].earnedCeiling==7);
    other.natural.account=43;
    assert(!ProjectNaturalAccount(10,42,{buyer,eligible,other}));
    std::cout << "source-specific revocation and independent authority: PASS\n";
}
