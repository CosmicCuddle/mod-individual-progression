// Behaviour harness for the paid expansion gate with the flag OFF and ON, forced progression
// updates, group invite/accept and bot progression sync. tests/test_ip_paid_expansion_behaviour.py
// extracts the real code (progression_enum.inc, core.inc, expansion.inc, player_hooks.inc); the real
// policy headers are included. Player, Group, quest templates, the account checks, GrantAttunements
// and the login-verified identity lookup are stand-ins. No server, DB or config.
//
// Expected results come from the conf comments and docs/IP_PAID_EXPANSION_ENTITLEMENT_2026-11-01.md:
// - OFF (default): the effective stage is the rewarded stage and nothing is gated.
// - ON, normal account: an unpaid stage 13 counts as 12; Wrath is owned when paid, at 14+, or by a
//   start privilege of 13+; TBC is owned at 8+, when paid, or by a start privilege of 8+. Automatic
//   grants into an era not owned are refused whole. Bot and excluded accounts are never gated.
// - ForceUpdateProgressionState is a privileged override: never gated by the paid feature and, as
//   recorded for the historical login fallback, not limited by ProgressionLimit.
// - EnforceGroupRules = 1: invite, accept and bot-sync eras compare effective stages.
//   Stage writes (accept sync with enforcement OFF, bot sync) keep raw stage values.
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <map>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;
using int32 = std::int32_t;
using uint64 = std::uint64_t;

#include "progression_enum.inc"

#include "IndividualProgressionExpansionPolicy.h"
#include "IndividualProgressionF14LoginPolicy.h"
#include "IndividualProgressionF14StageFloorPolicy.h"
#include "IndividualProgressionGroupPolicy.h"

constexpr uint8 RACE_HUMAN = 1;
constexpr uint8 RACE_BLOODELF = 10;
constexpr uint8 RACE_DRAENEI = 11;
constexpr uint8 CLASS_WARRIOR = 1;
constexpr uint8 CLASS_DEATH_KNIGHT = 6;

#define LOG_INFO(...) ((void)0)

enum QuestStatus : uint8
{
    QUEST_STATUS_NONE = 0,
    QUEST_STATUS_COMPLETE = 1,
    QUEST_STATUS_INCOMPLETE = 3,
    QUEST_STATUS_REWARDED = 6,
};

struct ObjectGuid
{
    uint32 low = 0;
    uint32 GetCounter() const { return low; }
    explicit operator bool() const { return low != 0; }
};

struct Quest
{
    uint32 id = 0;
    uint32 GetQuestId() const { return id; }
};

struct ObjectMgr
{
    std::map<uint32, Quest> templates;
    Quest const* GetQuestTemplate(uint32 id) const
    {
        auto const it = templates.find(id);
        return it == templates.end() ? nullptr : &it->second;
    }
} gObjectMgr;

#define sObjectMgr (&gObjectMgr)

struct WorldSession
{
    bool headless = false;
    bool IsHeadless() const { return headless; }
};

struct Group;

struct Player
{
    uint32 guid = 0;
    std::string name;
    uint8 race = RACE_HUMAN;
    uint8 cls = CLASS_WARRIOR;
    uint8 level = 80;
    bool inWorld = true;
    bool hasSession = true;
    WorldSession session;
    bool botAccount = false;
    bool normalAccount = true;
    Group* group = nullptr;
    std::map<uint32, QuestStatus> quests;

    uint8 getRace() const { return race; }
    uint8 getClass() const { return cls; }
    uint8 GetLevel() const { return level; }
    bool IsInWorld() const { return inWorld; }
    WorldSession* GetSession() { return hasSession ? &session : nullptr; }
    ObjectGuid GetGUID() const { return {guid}; }
    Group* GetGroup() const { return group; }

    QuestStatus GetQuestStatus(uint32 id) const
    {
        auto const it = quests.find(id);
        return it == quests.end() ? QUEST_STATUS_NONE : it->second;
    }
    void AddQuest(Quest const* quest, void*) { quests[quest->GetQuestId()] = QUEST_STATUS_INCOMPLETE; }
    void CompleteQuest(uint32 id) { quests[id] = QUEST_STATUS_COMPLETE; }
    void RewardQuest(Quest const* quest, uint32, Player*, bool, bool) { quests[quest->GetQuestId()] = QUEST_STATUS_REWARDED; }
    void RemoveRewardedQuest(uint32 id)
    {
        if (GetQuestStatus(id) == QUEST_STATUS_REWARDED)
            quests.erase(id);
    }
};

struct MemberSlot
{
    ObjectGuid guid;
};

struct GroupReference
{
    Player* source = nullptr;
    GroupReference* following = nullptr;
    Player* GetSource() { return source; }
    GroupReference* next() { return following; }
};

// Members are stored slots; only online members have a reference, as in Core.
struct Group
{
    ObjectGuid leader;
    std::vector<MemberSlot> slots;
    std::vector<GroupReference> references;
    ObjectGuid GetLeaderGUID() const { return leader; }
    std::vector<MemberSlot> const& GetMemberSlots() const { return slots; }
    GroupReference* GetFirstMember() { return references.empty() ? nullptr : &references.front(); }
};

namespace
{
std::unordered_map<uint32, Player*> world;
}

namespace ObjectAccessor
{
Player* FindConnectedPlayer(ObjectGuid guid)
{
    auto const it = world.find(guid.low);
    return it == world.end() ? nullptr : it->second;
}
Player* FindPlayerByLowGUID(uint32 low) { return FindConnectedPlayer({low}); }
Player* FindPlayer(ObjectGuid guid)
{
    Player* player = FindConnectedPlayer(guid);
    return player && player->IsInWorld() ? player : nullptr;
}
Player* FindPlayerByName(std::string const& name, bool)
{
    for (auto const& entry : world)
        if (entry.second->name == name)
            return entry.second;
    return nullptr;
}
}  // namespace ObjectAccessor

struct IndividualProgression
{
    bool enabled = true;
    bool enforceGroupRules = false;
    int progressionLimit = 0;
    int startingProgression = 0;
    int tbcRacesStartingProgression = 0;
    int deathKnightStartingProgression = 0;
    bool paidExpansionEnabled = false;
    bool f14ProtectVerifiedRandomBotGroupFloor = false;
    bool f14ProtectVerifiedRandomBotStageFloor = false;

    mutable std::shared_mutex _paidExpansionLock;
    std::unordered_map<uint32, uint8> _paidExpansionFlags;
    std::shared_mutex _f14GroupCacheLock;
    std::unordered_map<uint32, bool> _f14VerifiedRandomBotGroupCache;

    // Instrumentation of the stand-ins.
    std::unordered_set<uint32> verifiedIdentity;
    std::vector<std::pair<uint32, uint8>> attunements;

    static IndividualProgression* instance();

    bool isBotAccount(Player const* player) const { return player->botAccount; }
    bool isNormalAccount(Player const* player) const { return player->normalAccount; }
    bool HasF14VerifiedRandomBotIdentity(Player const* player) const { return verifiedIdentity.count(player->guid) != 0; }
    // Stand-in: records the call. The real function only adds missing attunement items/quests.
    void GrantAttunements(Player* player, ProgressionState state) { attunements.emplace_back(player->guid, uint8(state)); }

    uint8 GetPlayerProgressionFromQuests(Player* player) const;
    bool hasPassedProgression(Player* player, ProgressionState state) const;
    bool isBeforeProgression(Player* player, ProgressionState state);
    void UpdateProgressionState(Player* player, ProgressionState newState) const;
    void ForceUpdateProgressionState(Player* player, ProgressionState newState);
    bool BlocksF14VerifiedStageFloorDowngrade(Player* player, uint8 requestedStage);
    bool ShouldSkipF14VerifiedRandomBotGroupDowngrade(Player* player, uint8 targetStage);
    void SyncBotsProgressionToLeader(Group* group);

    bool IsPaidExpansionActive() const;
    uint8 GetConfiguredStartStage(Player* player) const;
    IndividualProgressionExpansionPolicy::CharacterFacts GetExpansionFacts(Player* player);
    uint8 GetEffectiveProgression(Player* player);
    bool IsAutomaticGrantAllowed(Player* player, uint8 targetStage);
    bool HasExpansionEntitlement(Player* player, IndividualProgressionExpansionPolicy::Era era);

    void Reset()
    {
        enabled = true;
        enforceGroupRules = false;
        progressionLimit = startingProgression = tbcRacesStartingProgression = deathKnightStartingProgression = 0;
        paidExpansionEnabled = false;
        f14ProtectVerifiedRandomBotGroupFloor = f14ProtectVerifiedRandomBotStageFloor = false;
        _paidExpansionFlags.clear();
        _f14VerifiedRandomBotGroupCache.clear();
        verifiedIdentity.clear();
        attunements.clear();
    }
} gIP;

IndividualProgression* IndividualProgression::instance() { return &gIP; }

#define sIndividualProgression IndividualProgression::instance()

#include "core.inc"

using namespace IndividualProgressionExpansionPolicy;

#include "expansion.inc"

struct Script
{
#include "player_hooks.inc"
};

namespace
{
unsigned checks = 0;
unsigned failures = 0;

void Check(bool condition, std::string const& what)
{
    ++checks;
    if (condition)
        return;
    ++failures;
    if (failures <= 30)
        std::cerr << "FAIL: " << what << '\n';
}

std::string Describe(Player const& p, uint8 stage)
{
    return " guid=" + std::to_string(p.guid) + " race=" + std::to_string(p.race) + " class=" + std::to_string(p.cls) +
           " normal=" + std::to_string(p.normalAccount) + " stage=" + std::to_string(stage) +
           " paidFlag=" + std::to_string(gIP.paidExpansionEnabled) + " limit=" + std::to_string(gIP.progressionLimit) +
           " enforce=" + std::to_string(gIP.enforceGroupRules);
}

// ----- Stand-in data ------------------------------------------------------------------------------

void LoadTemplates()
{
    gObjectMgr.templates.clear();
    for (uint32 stage = 0; stage <= 18; ++stage)
        gObjectMgr.templates[66000 + stage] = Quest{66000 + stage};
}

// Rewarded progression markers 1..stage, as a character that earned each stage in turn.
void SetStage(Player& p, uint8 stage)
{
    for (uint32 i = 1; i <= 18; ++i)
        p.quests.erase(66000 + i);
    for (uint32 i = 1; i <= stage; ++i)
        p.quests[66000 + i] = QUEST_STATUS_REWARDED;
}

uint8 Stage(Player const& p)
{
    uint8 stage = 0;
    for (uint32 i = 1; i <= 18; ++i)
        if (p.GetQuestStatus(66000 + i) == QUEST_STATUS_REWARDED)
            stage = uint8(i);
    return stage;
}

bool MarkersExactly(Player const& p, uint8 stage)
{
    for (uint32 i = 1; i <= 18; ++i)
        if ((p.GetQuestStatus(66000 + i) == QUEST_STATUS_REWARDED) != (i <= stage))
            return false;
    return true;
}

constexpr uint8 PaidTbc = 0x1;
constexpr uint8 PaidWrath = 0x2;

// Stand-in for LoadPaidExpansionEntitlement: the cache the real reads consult.
void SetPaid(Player const& p, uint8 bits)
{
    if (bits)
        gIP._paidExpansionFlags[p.guid] = bits;
    else
        gIP._paidExpansionFlags.erase(p.guid);
}

uint8 Paid(Player const& p)
{
    auto const it = gIP._paidExpansionFlags.find(p.guid);
    return it == gIP._paidExpansionFlags.end() ? 0 : it->second;
}

// ----- Documented rules (the oracle) --------------------------------------------------------------

bool FeatureOn() { return gIP.enabled && gIP.paidExpansionEnabled; }

// "characters whose configured start stage (DeathKnightStartingProgression,
// tbcRacesStartingProgression, StartingProgression) already reaches the era"
int StartPrivilege(Player const& p)
{
    int start = gIP.startingProgression;
    if (p.race == RACE_BLOODELF || p.race == RACE_DRAENEI)
        start = std::max(start, gIP.tbcRacesStartingProgression);
    if (p.cls == CLASS_DEATH_KNIGHT)
        start = std::max(start, gIP.deathKnightStartingProgression);
    return start;
}

bool Gated(Player const& p) { return FeatureOn() && p.normalAccount; }
bool OwnsTbc(Player const& p, uint8 raw) { return !Gated(p) || raw >= 8 || (Paid(p) & PaidTbc) || StartPrivilege(p) >= 8; }
bool OwnsWrath(Player const& p, uint8 raw) { return !Gated(p) || raw >= 14 || (Paid(p) & PaidWrath) || StartPrivilege(p) >= 13; }

// "Unpaid: treated as 12 for every access check ... Paid: unchanged 13"; 14+ keeps Wrath.
uint8 DocEffective(Player const& p, uint8 raw) { return raw == 13 && !OwnsWrath(p, raw) ? 12 : raw; }

// "UpdateProgressionState refuses a grant whose target lies in an era the character does not own."
bool DocGrantAllowed(Player const& p, uint8 raw, uint8 target)
{
    if (target >= 14 && !OwnsWrath(p, raw))
        return false;
    if (target >= 8 && !OwnsTbc(p, raw))
        return false;
    return true;
}

enum class Band
{
    Vanilla,
    Tbc,
    Wrath
};

Band BandOf(uint8 stage) { return stage <= 7 ? Band::Vanilla : stage <= 12 ? Band::Tbc : Band::Wrath; }
bool TbcRace(uint8 race) { return race == RACE_BLOODELF || race == RACE_DRAENEI; }

// EnforceGroupRules = 1: only the same phase may group; TBC races never in a Vanilla group; a stage
// above a nonzero limit is invalid for grouping.
bool DocMayGroup(uint8 a, uint8 raceA, uint8 b, uint8 raceB)
{
    int const limit = gIP.progressionLimit;
    if (limit && (a > limit || b > limit))
        return false;
    if (BandOf(a) != BandOf(b))
        return false;
    return !(BandOf(a) == Band::Vanilla && (TbcRace(raceA) || TbcRace(raceB)));
}

// ----- Fixtures -----------------------------------------------------------------------------------

struct Profile
{
    char const* label;
    bool normal;
    uint8 race;
    uint8 cls;
};

constexpr Profile Profiles[] = {
    {"human", true, RACE_HUMAN, CLASS_WARRIOR},
    {"blood elf", true, RACE_BLOODELF, CLASS_WARRIOR},
    {"death knight", true, RACE_HUMAN, CLASS_DEATH_KNIGHT},
    {"bot or excluded", false, RACE_HUMAN, CLASS_WARRIOR},
};

Player Make(uint32 guid, Profile const& profile, uint8 stage)
{
    Player p;
    p.guid = guid;
    p.name = "p" + std::to_string(guid);
    p.normalAccount = profile.normal;
    p.botAccount = !profile.normal;
    p.race = profile.race;
    p.cls = profile.cls;
    SetStage(p, stage);
    return p;
}

void Configure(bool paidFlag, int limit, bool startPrivileges)
{
    gIP.Reset();
    gIP.paidExpansionEnabled = paidFlag;
    gIP.progressionLimit = limit;
    if (startPrivileges)
    {
        gIP.tbcRacesStartingProgression = 8;
        gIP.deathKnightStartingProgression = 13;
    }
}

// ----- 1. Stage reads and automatic grants, flag OFF and ON -----------------------------------

void CheckStageReadsAndGrants()
{
    unsigned refusedOn = 0;
    unsigned cappedOn = 0;
    for (bool paidFlag : {false, true})
        for (int limit : {0, 12, 13, 18})
            for (bool startPrivileges : {false, true})
                for (Profile const& profile : Profiles)
                    for (uint8 bits : {uint8(0), PaidTbc, uint8(PaidTbc | PaidWrath)})
                        for (uint8 raw = 0; raw <= 18; ++raw)
                        {
                            Configure(paidFlag, limit, startPrivileges);
                            Player p = Make(10, profile, raw);
                            SetPaid(p, bits);
                            std::string const where = std::string(profile.label) + Describe(p, raw) +
                                                      " bits=" + std::to_string(bits);

                            Check(gIP.IsPaidExpansionActive() == paidFlag, "feature active follows the flag" + where);
                            uint8 const effective = gIP.GetEffectiveProgression(&p);
                            uint8 const expected = DocEffective(p, raw);
                            Check(effective == expected, "effective stage" + where);
                            if (!paidFlag)
                                Check(effective == raw, "flag OFF: effective stage is the rewarded stage" + where);
                            if (effective != raw)
                                ++cappedOn;

                            for (uint8 s = 1; s <= 18; ++s)
                            {
                                bool const passed = gIP.hasPassedProgression(&p, ProgressionState(s));
                                Check(passed == ((!limit || s <= limit) && expected >= s),
                                      "hasPassedProgression " + std::to_string(s) + where);
                                Check(gIP.isBeforeProgression(&p, ProgressionState(s)) == (expected < s),
                                      "isBeforeProgression " + std::to_string(s) + where);
                            }

                            for (uint8 target = 0; target <= 18; ++target)
                            {
                                bool const allowed = gIP.IsAutomaticGrantAllowed(&p, target);
                                Check(allowed == DocGrantAllowed(p, raw, target),
                                      "automatic grant " + std::to_string(target) + where);
                                if (!paidFlag)
                                    Check(allowed, "flag OFF: every automatic grant allowed" + where);

                                Player q = p;
                                world = {{q.guid, &q}};
                                gIP.UpdateProgressionState(&q, ProgressionState(target));
                                bool const raises = target && (!limit || target <= limit) && target > raw;
                                bool const grants = raises && DocGrantAllowed(p, raw, target);
                                if (raises && !grants)
                                    ++refusedOn;
                                Check(Stage(q) == (grants ? target : raw),
                                      "UpdateProgressionState " + std::to_string(target) + where);
                                Check(MarkersExactly(q, Stage(q)), "update leaves contiguous markers" + where);
                                Check(Paid(q) == bits, "update never writes a purchase" + where);
                            }
                        }
    Check(refusedOn > 0 && cappedOn > 0, "the ON matrix reaches refusals and the 13 -> 12 cap");

    // Named cases from the document.
    auto run = [](char const* what, bool paidFlag, Profile const& profile, uint8 raw, uint8 bits, auto&& body)
    {
        Configure(paidFlag, 0, true);
        Player p = Make(20, profile, raw);
        SetPaid(p, bits);
        world = {{p.guid, &p}};
        body(p, std::string(what) + Describe(p, raw));
    };
    Profile const& human = Profiles[0];
    Profile const& dk = Profiles[2];
    Profile const& bot = Profiles[3];
    run("unpaid Kil'jaeden", true, human, 13, 0, [](Player& p, std::string const& w)
        {
            Check(gIP.GetEffectiveProgression(&p) == 12 && !gIP.hasPassedProgression(&p, PROGRESSION_TBC_TIER_5),
                  "unpaid 13 has no Northrend access" + w);
            gIP.UpdateProgressionState(&p, PROGRESSION_WOTLK_TIER_1);
            Check(Stage(p) == 13, "unpaid 13 cannot earn 14" + w);
        });
    run("paid Wrath", true, human, 13, PaidTbc | PaidWrath, [](Player& p, std::string const& w)
        {
            Check(gIP.hasPassedProgression(&p, PROGRESSION_TBC_TIER_5), "paid 13 opens Northrend" + w);
            gIP.UpdateProgressionState(&p, PROGRESSION_WOTLK_TIER_1);
            Check(Stage(p) == 14, "paid 13 earns 14" + w);
        });
    run("unpaid Into the Breach", true, human, 7, 0, [](Player& p, std::string const& w)
        {
            gIP.UpdateProgressionState(&p, PROGRESSION_PRE_TBC);
            Check(Stage(p) == 7, "unpaid stage 7 is refused stage 8" + w);
        });
    run("paid Into the Breach", true, human, 7, PaidTbc, [](Player& p, std::string const& w)
        {
            Check(Stage(p) == 7 && !gIP.hasPassedProgression(&p, PROGRESSION_PRE_TBC), "TBC purchase keeps stage 7" + w);
            gIP.UpdateProgressionState(&p, PROGRESSION_PRE_TBC);
            Check(Stage(p) == 8, "paid stage 7 is granted stage 8 by the quest" + w);
        });
    run("within TBC", true, human, 12, PaidTbc, [](Player& p, std::string const& w)
        {
            gIP.UpdateProgressionState(&p, PROGRESSION_TBC_TIER_5);
            Check(Stage(p) == 13, "Kil'jaeden to 13 is earned without a Wrath purchase" + w);
        });
    run("Wrath completed", true, human, 15, 0, [](Player& p, std::string const& w)
        {
            Check(gIP.GetEffectiveProgression(&p) == 15, "14+ is never revoked" + w);
        });
    run("death knight start", true, dk, 13, 0, [](Player& p, std::string const& w)
        {
            Check(gIP.GetEffectiveProgression(&p) == 13, "a DK start privilege of 13 owns Wrath" + w);
        });
    run("bot", true, bot, 13, 0, [](Player& p, std::string const& w)
        {
            Check(gIP.GetEffectiveProgression(&p) == 13, "bot or excluded accounts are not gated" + w);
            gIP.UpdateProgressionState(&p, PROGRESSION_WOTLK_TIER_1);
            Check(Stage(p) == 14, "bot or excluded accounts earn 14" + w);
        });
    run("flag OFF ignores stored purchases", false, human, 13, 0, [](Player& p, std::string const& w)
        {
            Check(gIP.hasPassedProgression(&p, PROGRESSION_TBC_TIER_5), "flag OFF: raw 13 opens Northrend" + w);
            gIP.UpdateProgressionState(&p, PROGRESSION_WOTLK_TIER_1);
            Check(Stage(p) == 14, "flag OFF: raw 13 earns 14" + w);
        });

    // IP disabled: the paid flag cannot be active, and access checks report not passed.
    Configure(true, 0, false);
    gIP.enabled = false;
    Player off = Make(30, human, 13);
    world = {{off.guid, &off}};
    Check(!gIP.IsPaidExpansionActive(), "IP disabled: paid feature inactive");
    Check(gIP.GetEffectiveProgression(&off) == 13, "IP disabled: effective stage is the rewarded stage");
    Check(!gIP.hasPassedProgression(&off, PROGRESSION_MOLTEN_CORE), "IP disabled: hasPassedProgression false");
    gIP.UpdateProgressionState(&off, PROGRESSION_WOTLK_TIER_1);
    Check(Stage(off) == 13, "IP disabled: no automatic grant");

    // Not in world: nothing passes and nothing is granted.
    Configure(false, 0, false);
    Player away = Make(31, human, 5);
    away.inWorld = false;
    Check(!gIP.hasPassedProgression(&away, PROGRESSION_MOLTEN_CORE) &&
              !gIP.isBeforeProgression(&away, PROGRESSION_MOLTEN_CORE),
          "not in world: neither passed nor before");
    gIP.UpdateProgressionState(&away, PROGRESSION_AQ);
    Check(Stage(away) == 5, "not in world: no automatic grant");
}

// ----- 2. Forced progression update -----------------------------------------------------------

void CheckForcedUpdate()
{
    for (bool paidFlag : {false, true})
        for (int limit : {0, 8, 12})
            for (Profile const& profile : Profiles)
                for (uint8 bits : {uint8(0), PaidTbc, uint8(PaidTbc | PaidWrath)})
                    for (uint8 from = 0; from <= 18; ++from)
                        for (uint8 to = 0; to <= 18; ++to)
                        {
                            Configure(paidFlag, limit, false);
                            Player p = Make(40, profile, from);
                            SetPaid(p, bits);
                            world = {{p.guid, &p}};
                            std::string const where = std::string(profile.label) + Describe(p, from) +
                                                      " to=" + std::to_string(to) + " bits=" + std::to_string(bits);
                            gIP.ForceUpdateProgressionState(&p, ProgressionState(to));
                            Check(Stage(p) == to, "forced update sets exactly the requested stage" + where);
                            Check(MarkersExactly(p, to), "forced update leaves markers 1..stage only" + where);
                            Check(gIP.attunements.size() == 1 && gIP.attunements[0] == std::make_pair(p.guid, to),
                                  "forced update grants attunements for the new stage once" + where);
                            Check(Paid(p) == bits, "forced update never writes a purchase" + where);
                        }

    Profile const& human = Profiles[0];
    Configure(true, 0, false);
    Player away = Make(41, human, 9);
    away.inWorld = false;
    gIP.ForceUpdateProgressionState(&away, PROGRESSION_WOTLK_TIER_5);
    Check(Stage(away) == 9 && gIP.attunements.empty(), "forced update: not in world is a no-op");
    gIP.ForceUpdateProgressionState(nullptr, PROGRESSION_WOTLK_TIER_5);
    Check(gIP.attunements.empty(), "forced update: no player is a no-op");

    // F14 stage floor, default OFF: even a verified headless Blood Elf RandomBot is lowered as asked.
    Profile const botProfile{"verified BE RandomBot", false, RACE_BLOODELF, CLASS_WARRIOR};
    for (bool floor : {false, true})
        for (uint8 from : {uint8(0), uint8(7), uint8(8), uint8(13)})
            for (uint8 to : {uint8(0), uint8(7), uint8(8), uint8(12)})
            {
                Configure(false, 0, false);
                gIP.f14ProtectVerifiedRandomBotStageFloor = floor;
                Player bot = Make(42, botProfile, from);
                bot.session.headless = true;
                gIP.verifiedIdentity.insert(bot.guid);
                gIP.ForceUpdateProgressionState(&bot, ProgressionState(to));
                // Conf: refuses a reset below an earned 8+ for a verified headless BE/Draenei
                // RandomBot and keeps the current stage; never lowers a higher stage otherwise.
                bool const refused = floor && from >= 8 && to < 8;
                Check(Stage(bot) == (refused ? from : to) && gIP.attunements.size() == (refused ? 0u : 1u),
                      "forced update and F14 stage floor floor=" + std::to_string(floor) + Describe(bot, from) +
                          " to=" + std::to_string(to));
            }
}

// ----- 3. Group invite and accept -------------------------------------------------------------

struct Party
{
    Player leader, member, joiner;
    Group group;

    void Wire(bool memberOnline)
    {
        group = {};
        group.leader = leader.GetGUID();
        group.slots = {{leader.GetGUID()}, {member.GetGUID()}};
        leader.group = &group;
        member.group = &group;
        world = {{leader.guid, &leader}, {joiner.guid, &joiner}};
        if (memberOnline)
            world[member.guid] = &member;
    }
};

struct Character
{
    uint8 stage;
    uint8 bits;
    uint8 race;
};

void CheckGrouping()
{
    Script script;
    Profile const& human = Profiles[0];
    Profile const& bot = Profiles[3];
    std::vector<Character> const characters = {
        {0, 0, RACE_HUMAN},  {7, 0, RACE_HUMAN}, {8, PaidTbc, RACE_BLOODELF}, {12, PaidTbc, RACE_HUMAN},
        {13, PaidTbc, RACE_HUMAN}, {13, PaidTbc | PaidWrath, RACE_HUMAN}, {14, PaidTbc, RACE_DRAENEI},
    };

    unsigned capChangedOutcome = 0;
    for (bool paidFlag : {false, true})
        for (bool enforce : {false, true})
            for (int limit : {0, 13})
                for (Character const& a : characters)
                    for (Character const& b : characters)
                        for (bool memberOnline : {false, true})
                        {
                            Configure(paidFlag, limit, false);
                            gIP.enforceGroupRules = enforce;
                            Party party;
                            party.leader = Make(1, human, a.stage);
                            party.leader.race = a.race;
                            party.member = Make(2, human, a.stage);
                            party.member.race = a.race;
                            party.joiner = Make(3, human, b.stage);
                            party.joiner.race = b.race;
                            SetPaid(party.leader, a.bits);
                            SetPaid(party.member, a.bits);
                            SetPaid(party.joiner, b.bits);
                            party.Wire(memberOnline);
                            std::string const where = Describe(party.leader, a.stage) + " joiner" +
                                                      Describe(party.joiner, b.stage) +
                                                      " memberOnline=" + std::to_string(memberOnline);

                            uint8 const leaderEra = DocEffective(party.leader, a.stage);
                            uint8 const joinerEra = DocEffective(party.joiner, b.stage);
                            bool const same = DocMayGroup(leaderEra, a.race, joinerEra, b.race);
                            if (enforce && paidFlag && same != DocMayGroup(a.stage, a.race, b.stage, b.race))
                                ++capChangedOutcome;

                            std::string name = party.joiner.name;
                            bool const invited = script.OnPlayerCanGroupInvite(&party.leader, name);
                            Check(invited == (!enforce || (same && memberOnline)), "invite" + where);

                            bool const accepted = script.OnPlayerCanGroupAccept(&party.joiner, &party.group);
                            Check(accepted == (!enforce || (same && memberOnline)), "accept" + where);
                            // Human joiners are never written; with enforcement ON no one is.
                            Check(Stage(party.joiner) == b.stage && gIP.attunements.empty(), "accept writes no human" + where);
                        }
    Check(capChangedOutcome > 0, "the grouping matrix reaches a case decided by the 13 -> 12 cap");

    // Bot joiner with enforcement OFF: syncs to the leader's raw stage, even an unpaid 13 with the
    // flag ON ("Stage writes (OFF accept sync, bot sync) keep raw stage values").
    for (bool paidFlag : {false, true})
        for (uint8 leaderStage : {uint8(0), uint8(7), uint8(12), uint8(13), uint8(15)})
            for (uint8 botStage : {uint8(0), uint8(8), uint8(13)})
            {
                Configure(paidFlag, 0, false);
                Party party;
                party.leader = Make(1, human, leaderStage);
                party.member = Make(2, human, leaderStage);
                party.joiner = Make(3, bot, botStage);
                party.Wire(true);
                std::string const where = Describe(party.leader, leaderStage) + " bot" + Describe(party.joiner, botStage);
                Check(script.OnPlayerCanGroupAccept(&party.joiner, &party.group), "bot accept OFF" + where);
                Check(Stage(party.joiner) == leaderStage, "bot accept OFF syncs to the raw leader stage" + where);
                Check(gIP.attunements.size() == (botStage != leaderStage ? 1u : 0u), "bot accept OFF writes once on change" + where);
            }

    // Bot joiner with enforcement ON: compared by effective stage, never written.
    Configure(true, 0, false);
    gIP.enforceGroupRules = true;
    {
        Party party;
        party.leader = Make(1, human, 13);  // unpaid: effective 12
        party.member = Make(2, human, 12);
        party.joiner = Make(3, bot, 12);
        SetPaid(party.member, PaidTbc);
        party.Wire(true);
        Check(script.OnPlayerCanGroupAccept(&party.joiner, &party.group) && Stage(party.joiner) == 12 &&
                  gIP.attunements.empty(),
              "ON: a TBC bot joins an unpaid 13 leader without a write");
        party.joiner = Make(3, bot, 13);
        Check(!script.OnPlayerCanGroupAccept(&party.joiner, &party.group) && Stage(party.joiner) == 13,
              "ON: a Wrath bot cannot join an unpaid 13 leader");
    }

    // Offline leader: OFF keeps membership with no sync; ON refuses.
    for (bool enforce : {false, true})
    {
        Configure(true, 0, false);
        gIP.enforceGroupRules = enforce;
        Party party;
        party.leader = Make(1, human, 13);
        party.member = Make(2, human, 13);
        party.joiner = Make(3, bot, 0);
        party.Wire(true);
        party.leader.inWorld = false;
        Check(script.OnPlayerCanGroupAccept(&party.joiner, &party.group) == !enforce && Stage(party.joiner) == 0,
              "offline leader enforce=" + std::to_string(enforce));
    }

    // IP disabled: invite and accept allowed, no write.
    Configure(true, 0, false);
    gIP.enabled = false;
    gIP.enforceGroupRules = true;
    {
        Party party;
        party.leader = Make(1, human, 13);
        party.member = Make(2, human, 0);
        party.joiner = Make(3, bot, 0);
        party.Wire(false);
        std::string name = party.joiner.name;
        Check(script.OnPlayerCanGroupInvite(&party.leader, name), "IP disabled: invite allowed");
        Check(script.OnPlayerCanGroupAccept(&party.joiner, &party.group) && Stage(party.joiner) == 0,
              "IP disabled: accept allowed, no write");
    }

    // Enforcement ON: an invitee who is offline or unknown is refused.
    Configure(false, 0, false);
    gIP.enforceGroupRules = true;
    {
        Party party;
        party.leader = Make(1, human, 8);
        party.member = Make(2, human, 8);
        party.joiner = Make(3, human, 8);
        party.Wire(true);
        party.joiner.inWorld = false;
        std::string name = party.joiner.name;
        Check(!script.OnPlayerCanGroupInvite(&party.leader, name), "ON: offline invitee refused");
        std::string unknown = "nobody";
        Check(!script.OnPlayerCanGroupInvite(&party.leader, unknown), "ON: unknown invitee refused");
    }
}

// ----- 4. Bot progression sync to the leader ------------------------------------------------------

void CheckSync()
{
    Profile const& human = Profiles[0];
    Profile const& bot = Profiles[3];
    unsigned capChangedSync = 0;
    for (bool paidFlag : {false, true})
        for (bool enforce : {false, true})
            for (int limit : {0, 12, 13})
                for (uint8 leaderStage : {uint8(0), uint8(7), uint8(8), uint8(12), uint8(13), uint8(14)})
                    for (uint8 leaderBits : {uint8(0), uint8(PaidTbc | PaidWrath)})
                        for (uint8 botStage : {uint8(0), uint8(7), uint8(8), uint8(12), uint8(13), uint8(15)})
                            for (uint8 botRace : {RACE_HUMAN, RACE_BLOODELF})
                            {
                                Configure(paidFlag, limit, false);
                                gIP.enforceGroupRules = enforce;
                                Player leader = Make(1, human, leaderStage);
                                Player humanMember = Make(2, human, 3);
                                Player botMember = Make(3, bot, botStage);
                                botMember.race = botRace;
                                SetPaid(leader, leaderBits);
                                Group group;
                                group.leader = leader.GetGUID();
                                group.slots = {{leader.GetGUID()}, {humanMember.GetGUID()}, {botMember.GetGUID()}};
                                group.references = {{&leader}, {&humanMember}, {&botMember}};
                                group.references[0].following = &group.references[1];
                                group.references[1].following = &group.references[2];
                                world = {{1, &leader}, {2, &humanMember}, {3, &botMember}};
                                std::string const where = Describe(leader, leaderStage) + " leaderBits=" +
                                                          std::to_string(leaderBits) + " bot" +
                                                          Describe(botMember, botStage);

                                gIP.SyncBotsProgressionToLeader(&group);

                                uint8 expected = botStage;
                                if (!enforce)
                                {
                                    // Historical OFF sync: raw leader stage, a stage-0 leader is skipped.
                                    if (leaderStage)
                                        expected = leaderStage;
                                }
                                else
                                {
                                    uint8 const era = DocEffective(leader, leaderStage);
                                    if (era != leaderStage &&
                                        DocMayGroup(era, RACE_HUMAN, botStage, botRace) !=
                                            DocMayGroup(leaderStage, RACE_HUMAN, botStage, botRace))
                                        ++capChangedSync;
                                    if ((!limit || era <= limit) && DocMayGroup(era, RACE_HUMAN, botStage, botRace))
                                        expected = era;
                                }
                                Check(Stage(botMember) == expected, "bot sync" + where);
                                Check(Stage(humanMember) == 3 && Stage(leader) == leaderStage, "sync writes no human" + where);
                                Check(gIP.attunements.size() == (enforce ? (expected != botStage ? 1u : 0u)
                                                                         : (leaderStage ? 1u : 0u)),
                                      "sync write count" + where);
                                Check(Paid(botMember) == 0, "sync never writes a purchase" + where);
                            }
    Check(capChangedSync > 0, "the sync matrix reaches a case decided by the 13 -> 12 cap");

    // Named: enforcement OFF writes the raw 13 of an unpaid leader with the flag ON.
    Configure(true, 0, false);
    {
        Player leader = Make(1, human, 13);
        Player botMember = Make(3, bot, 8);
        Group group;
        group.leader = leader.GetGUID();
        group.references = {{&leader}, {&botMember}};
        group.references[0].following = &group.references[1];
        world = {{1, &leader}, {3, &botMember}};
        gIP.SyncBotsProgressionToLeader(&group);
        Check(Stage(botMember) == 13, "OFF sync keeps the raw stage of an unpaid 13 leader");
        // Enforcement ON: the same leader counts as TBC, so a TBC bot is raised to 12, not 13.
        gIP.enforceGroupRules = true;
        SetStage(botMember, 8);
        gIP.SyncBotsProgressionToLeader(&group);
        Check(Stage(botMember) == 12, "ON sync uses the effective stage of an unpaid 13 leader");
    }

    // No sync: IP disabled, no group, no or offline leader, or a bot/excluded leader.
    for (int which = 0; which < 5; ++which)
    {
        Configure(false, 0, false);
        Player leader = Make(1, which == 4 ? bot : human, 13);
        Player botMember = Make(3, bot, 8);
        Group group;
        group.leader = which == 2 ? ObjectGuid{} : leader.GetGUID();
        group.references = {{&leader}, {&botMember}};
        group.references[0].following = &group.references[1];
        world = {{1, &leader}, {3, &botMember}};
        if (which == 0)
            gIP.enabled = false;
        if (which == 3)
            leader.inWorld = false;
        gIP.SyncBotsProgressionToLeader(which == 1 ? nullptr : &group);
        Check(Stage(botMember) == 8 && gIP.attunements.empty(), "no sync case " + std::to_string(which));
    }
}
}  // namespace

int main()
{
    LoadTemplates();
    CheckStageReadsAndGrants();
    CheckForcedUpdate();
    CheckGrouping();
    CheckSync();
    std::cerr << "checks=" << checks << " failures=" << failures << '\n';
    return failures ? 1 : 0;
}
