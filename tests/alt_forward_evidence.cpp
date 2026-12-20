#include "../src/IndividualProgressionForwardEvidence.h"
#include <cassert>
#include <iostream>
using namespace IndividualProgressionEarnedAuthority;
using namespace IndividualProgressionEarnedAuthority::Forward;

static Scope Gate(U8 kind,U32 id,U32 account)
{
    Scope s; s.kind=kind; s.id=id; s.account=account; s.state=1; s.revision=5; s.changedAt=10;
    s.audit="audit"; s.reason="reviewed"; if (!kind) s.domain=7; if (kind==2) s.naturalRevision=8;
    return s;
}
static Generation Gen(U64 id,U32 guid)
{
    Generation g; g.id=id; g.guid=guid; g.account=42; g.policy=g.baselineVersion=1;
    g.state=1; g.revision=1; g.commissionedAt=10; g.baseline="baseline"; g.commissionAudit="review";
    return g;
}
static Occurrence BossOccurrence()
{
    Occurrence o; o.id={7,9}; o.policy=1; o.eventId=351019; o.route=9; o.stage=7; o.kind=0;
    o.state=1; o.realmRevision=5; o.startedAt=11; o.revision=2; o.requestKey="request";
    o.canonicalStart="start"; o.terminalAt=12; o.completionProof="completion"; return o;
}
static Attempt Credit(U64 id,U32 guid,U64 generation)
{
    Attempt a; a.id=id; a.generation=generation; a.guid=guid; a.account=42; a.policy=1; a.eventId=351019;
    a.occurrence={7,9}; a.stage=7; a.kind=0; a.state=2; a.epoch=11; a.generationRevision=1;
    a.realmRevision=a.accountRevision=a.characterRevision=5; a.startedAt=11; a.revision=3; a.freshStart="fresh";
    a.creditProof="credit"; a.creditedAt=12; a.terminalAt=13; return a;
}
static Character Recipient(U32 guid,U64 generation,U64 attempt)
{
    Character c; c.current={guid,42,StageBit(7),0,true}; c.scope=Gate(2,guid,42);
    c.generations.push_back(Gen(generation,guid)); c.attempts.push_back(Credit(attempt,guid,generation));
    Head h; h.generation=generation; h.natural={guid,42,2,false,{}};
    h.events.push_back({{guid,42,7,0,351019,1},generation,attempt,{7,9},{1,1,EventKey({7,9},0,7,351019),12}});
    c.heads.push_back(h); return c;
}
int main()
{
    AccountRead read{Gate(0,1,0),Gate(1,42,42),{Recipient(10,1,100),Recipient(11,2,101)},{BossOccurrence()}};
    auto valid=[](AccountRead const& r){return Validate(r,10,42,1,1);};
    assert(valid(read));
    assert(read.characters[0].heads[0].events[0].origin.key==read.characters[1].heads[0].events[0].origin.key);
    assert(EventKey({7,9},0,7,351019).size()==26);
    auto r=read; r.characters[0].generations[0].state=2; r.characters[0].generations[0].closedAt=15;
    r.characters[0].generations[0].closeAudit="close"; r.characters[0].generations.push_back(Gen(3,10));
    r.characters[0].generations[1].commissionedAt=16;
    r.characters[0].heads[0].natural.revoked=true; r.characters[0].heads[0].revokedAt=15;
    r.characters[0].heads[0].revokeAudit="revoke"; r.characters[0].current.markers=0;
    assert(valid(r)); // retained revoked history, new empty generation, unrelated valid reference
    auto revoked=r; r.characters[0].heads[0].events[0].origin.key[0]='X'; assert(!valid(r));
    r=revoked; r.characters[0].heads[0].natural.revoked=false; assert(!valid(r));
    r=read; r.characters[1].heads.clear(); assert(!valid(r)); // orphan settled attempt
    r=read; r.characters[1].attempts[0].state=1; r.characters[1].attempts[0].terminalAt.reset(); assert(!valid(r));
    r.characters[1].heads.clear(); assert(valid(r)); // pending recipient does not grant anything
    r=read; r.characters[0].scope.account=43; assert(!valid(r));
    r=read; r.realm.domain.reset(); assert(!valid(r));
    r=read; r.characters[0].generations.push_back(Gen(4,10)); assert(!valid(r));
    r=read; r.characters[1].attempts[0].id=100; assert(!valid(r));
    r=read; r.characters[1].heads[0].events[0].credit.ordinal=2; assert(!valid(r));
    r=read; r.characters[1].heads[0].events[0].occurrence={8,9}; assert(!valid(r));
    r=read; r.occurrences[0].completionProof.reset(); assert(!valid(r));
    r=read; r.occurrences[0].canonicalStart=std::string(1025,'x'); assert(!valid(r));
    r=read; r.characters.erase(r.characters.begin()); assert(!valid(r));
    r=read; r.realm.state=0; assert(valid(r)); // retained suspension is not permission
    // Cross-table invariants of the reviewed allocation and settlement
    // writers, not proof of actual gameplay or permission to purchase.
    r=read; ++r.characters[0].attempts[0].realmRevision; assert(!valid(r));
    r=read; ++r.characters[0].attempts[0].generationRevision; assert(!valid(r));
    r=read; ++r.characters[0].heads[0].events[0].origin.observedAt; assert(!valid(r));
    r=read; r.characters[0].heads[0].events[0].origin.observedAt=0; assert(!valid(r));
    r=read; r.characters[1].heads.clear();
    auto& pending=r.characters[1].attempts[0];
    pending.state=0; pending.revision=1; pending.creditProof.reset();
    pending.creditedAt.reset(); pending.terminalAt.reset();
    assert(valid(r)); // completed encounter, still unresolved recipient
    auto closed=r; closed.characters[1].generations[0].state=2;
    closed.characters[1].generations[0].closedAt=15;
    closed.characters[1].generations[0].closeAudit="closed";
    assert(!valid(closed)); // a closed generation cannot have unresolved attempts
    closed.characters[1].attempts[0].state=3;
    closed.characters[1].attempts[0].revision=2;
    closed.characters[1].attempts[0].terminalAt=14;
    closed.characters[1].attempts[0].invalidateAudit="resolved";
    assert(valid(closed));
    auto aborted=r;
    aborted.characters.erase(aborted.characters.begin()+1);
    aborted.characters[0]=r.characters[1];
    // Keep an explicit buyer sentinel, without another attempt or head.
    Character buyer; buyer.current={10,42,0,0,true}; buyer.scope=Gate(2,10,42);
    aborted.characters.insert(aborted.characters.begin(),buyer);
    auto& o=aborted.occurrences[0]; o.state=2; o.completionProof.reset(); o.invalidateAudit="reset";
    assert(!valid(aborted)); // an invalidated occurrence cannot retain a started attempt
    auto& a=aborted.characters[1].attempts[0];
    a.state=3; a.revision=2; a.terminalAt=12; a.invalidateAudit="reset";
    assert(valid(aborted)); // complete ordinary abort, no authority created
    assert(!Validate(read,10,42,2,1));
    std::cout << "forward generation and linked occurrence read model: PASS\n";
}
