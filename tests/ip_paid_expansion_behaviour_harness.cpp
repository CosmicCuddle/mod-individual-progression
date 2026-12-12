// Behaviour harness for the paid-expansion layer as it affects ordinary gameplay: the default
// OFF flag, forced progression updates, group invitation and acceptance, and bot progression
// sync. tests/test_ip_paid_expansion_behaviour.py extracts the real code from
// src/IndividualProgression.cpp (core_functions.inc), src/IndividualProgressionExpansion.cpp
// (expansion_functions.inc), src/IndividualProgressionPlayer.cpp (group_hooks.inc) and the
// ProgressionState enum from src/IndividualProgression.h (progression_state.inc); the real
// policy headers are included. Player, Group, the account checks, quest templates, attunement
// grants and the character database are stand-ins. No server, DB or config.
//
// Expected results come from an independent model written from the configuration comments in
// conf/individualProgression.conf.dist, never from the code under test.
#include <cstdint>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;
using int32 = std::int32_t;
using uint64 = std::uint64_t;

#include "progression_state.inc"

enum QuestStatus : uint8
{
    QUEST_STATUS_NONE = 0,
    QUEST_STATUS_REWARDED = 6
};

constexpr uint8 RACE_HUMAN = 1;
constexpr uint8 RACE_BLOODELF = 10;
constexpr uint8 RACE_DRAENEI = 11;
constexpr uint8 CLASS_WARRIOR = 1;
constexpr uint8 CLASS_DEATH_KNIGHT = 6;

#include "IndividualProgressionExpansionPolicy.h"
#include "IndividualProgressionReceiptPolicy.h"
#include "IndividualProgressionGroupPolicy.h"
#include "IndividualProgressionF14LoginPolicy.h"
#include "IndividualProgressionF14StageFloorPolicy.h"

namespace
{
unsigned logInfoCalls = 0;
}
#define LOG_INFO(...) (++logInfoCalls)

struct ObjectGuid
{
    uint64 low = 0;
    uint64 GetCounter() const { return low; }
    explicit operator bool() const { return low != 0; }
};

struct WorldSession
{
    bool headless = false;
    uint32 account = 0;
    bool IsHeadless() const { return headless; }
    uint32 GetAccountId() const { return account; }
};

struct Quest
{
    uint32 id = 0;
};

struct Group;

struct Player
{
    uint64 guid = 0;
    std::string name;
    uint8 race = RACE_HUMAN;
    uint8 cls = CLASS_WARRIOR;
    uint8 level = 60;
    bool inWorld = true;
    bool hasSession = true;
    WorldSession session;
    bool bot = false;
    bool excluded = false;
    bool f14Identity = false;
    std::set<uint32> rewarded;
    Group* group = nullptr;

    uint8 getRace() const { return race; }
    uint8 getClass() const { return cls; }
    uint8 GetLevel() const { return level; }
    bool IsInWorld() const { return inWorld; }
    WorldSession* GetSession() { return hasSession ? &session : nullptr; }
    ObjectGuid GetGUID() const { return {guid}; }
    Group* GetGroup() const { return group; }
    QuestStatus GetQuestStatus(uint32 quest) const
    {
        return rewarded.count(quest) ? QUEST_STATUS_REWARDED : QUEST_STATUS_NONE;
    }
    void RemoveRewardedQuest(uint32 quest) { rewarded.erase(quest); }
    void AddQuest(Quest const*, void*) {}
    void CompleteQuest(uint32) {}
    void RewardQuest(Quest const* quest, uint32, Player*, bool, bool) { rewarded.insert(quest->id); }
};

struct MemberSlot
{
    ObjectGuid guid;
};

struct GroupReference
{
    Player* source = nullptr;
    GroupReference* following = nullptr;
    GroupReference* next() { return following; }
    Player* GetSource() { return source; }
};

struct Group
{
    ObjectGuid leader;
    std::vector<MemberSlot> slots;
    std::vector<GroupReference> refs;
    ObjectGuid GetLeaderGUID() const { return leader; }
    std::vector<MemberSlot> const& GetMemberSlots() const { return slots; }
    GroupReference* GetFirstMember() { return refs.empty() ? nullptr : &refs.front(); }
};

namespace
{
// Connected players by GUID. A player absent from this map is offline.
std::unordered_map<uint64, Player*> connected;
}

namespace ObjectAccessor
{
Player* FindConnectedPlayer(ObjectGuid guid)
{
    auto const it = connected.find(guid.low);
    return it == connected.end() ? nullptr : it->second;
}
Player* FindPlayer(ObjectGuid guid)
{
    Player* player = FindConnectedPlayer(guid);
    return player && player->IsInWorld() ? player : nullptr;
}
Player* FindPlayerByLowGUID(uint64 low) { return FindConnectedPlayer({low}); }
Player* FindPlayerByName(std::string const& name, bool /*checkInWorld*/)
{
    for (auto const& [guid, player] : connected)
        if (player->name == name)
            return player;
    return nullptr;
}
}  // namespace ObjectAccessor

struct ObjectMgr
{
    std::map<uint32, Quest> quests;
    std::set<uint32> missing;
    // data/sql/world/base/player_progression.sql defines the hidden progression quests
    // 66001..66018 only; there is no quest 66000.
    Quest const* GetQuestTemplate(uint32 id)
    {
        if (id < 66001 || id > 66018 || missing.count(id))
            return nullptr;
        Quest& quest = quests[id];
        quest.id = id;
        return &quest;
    }
} gObjectMgr;
#define sObjectMgr (&gObjectMgr)

struct Field
{
    template <class T>
    T Get() const
    {
        return T{};
    }
    bool IsNull() const { return true; }
};

struct ResultSet
{
    Field* Fetch() { return nullptr; }
    bool NextRow() { return false; }
};
using QueryResult = std::shared_ptr<ResultSet>;

struct CharacterDatabaseStandIn
{
    unsigned queries = 0;
    template <class... Args>
    QueryResult Query(char const*, Args&&...)
    {
        ++queries;
        return nullptr;
    }
} CharacterDatabase;

struct IndividualProgression
{
    bool enabled = true;
    bool enforceGroupRules = false;
    bool AutoAttune = false;
    int progressionLimit = 0;
    int startingProgression = 0;
    int tbcRacesStartingProgression = 0;
    int deathKnightStartingProgression = 0;
    bool paidExpansionEnabled = false;
    bool f14ProtectVerifiedRandomBotGroupFloor = false;
    bool f14ProtectVerifiedRandomBotStageFloor = false;

    std::unordered_map<uint32, uint8> _paidExpansionFlags;
    std::shared_mutex _paidExpansionLock;
    std::unordered_map<uint32, bool> _f14VerifiedRandomBotGroupCache;
    std::shared_mutex _f14GroupCacheLock;

    // Stand-in state.
    std::vector<std::pair<uint64, uint8>> attunementGrants;
    std::map<uint32, uint8> accountStages;
    unsigned accountReads = 0;

    // Real code (extracted).
    uint8 GetPlayerProgressionFromQuests(Player* player) const;
    bool hasPassedProgression(Player* player, ProgressionState state) const;
    static bool isBeforeProgression(Player* player, ProgressionState state);
    void UpdateProgressionState(Player* player, ProgressionState newState) const;
    static void ForceUpdateProgressionState(Player* player, ProgressionState newState);
    bool isNormalAccount(Player* player);
    bool BlocksF14VerifiedStageFloorDowngrade(Player* player, uint8 requestedStage);
    bool ShouldSkipF14VerifiedRandomBotGroupDowngrade(Player* player, uint8 targetStage);
    void SyncBotsProgressionToLeader(Group* group);
    bool IsPaidExpansionActive() const;
    uint8 GetConfiguredStartStage(Player* player) const;
    IndividualProgressionExpansionPolicy::CharacterFacts GetExpansionFacts(Player* player);
    uint8 GetEffectiveProgression(Player* player);
    bool IsAutomaticGrantAllowed(Player* player, uint8 targetStage);
    bool HasExpansionEntitlement(Player* player, IndividualProgressionExpansionPolicy::Era era);
    static uint8 GetAccountEffectiveProgression(uint32 accountId);

    // Stand-ins.
    bool isExcludedAccount(Player* player) { return player->excluded; }
    bool isBotAccount(Player const* player) { return player->bot; }
    bool HasF14VerifiedRandomBotIdentity(Player const* player) { return player->f14Identity; }
    void GrantAttunements(Player* player, ProgressionState state)
    {
        attunementGrants.emplace_back(player->guid, uint8(state));
    }
    static uint8 GetAccountProgression(uint32 accountId);

    void Reset()
    {
        enabled = true;
        enforceGroupRules = false;
        AutoAttune = false;
        progressionLimit = 0;
        startingProgression = tbcRacesStartingProgression = deathKnightStartingProgression = 0;
        paidExpansionEnabled = false;
        f14ProtectVerifiedRandomBotGroupFloor = f14ProtectVerifiedRandomBotStageFloor = false;
        _paidExpansionFlags.clear();
        _f14VerifiedRandomBotGroupCache.clear();
        attunementGrants.clear();
        accountStages.clear();
        accountReads = 0;
    }
} gIP;

#define sIndividualProgression (&gIP)

uint8 IndividualProgression::GetAccountProgression(uint32 accountId)
{
    ++gIP.accountReads;
    return gIP.accountStages[accountId];
}

#include "core_functions.inc"
#include "expansion_functions.inc"

struct Hooks
{
#include "group_hooks.inc"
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
    if (failures <= 25)
        std::cerr << "FAIL: " << what << '\n';
}

std::string Describe(Player const& p)
{
    std::string s = "guid=" + std::to_string(p.guid) + " race=" + std::to_string(p.race) +
        " cls=" + std::to_string(p.cls) + " bot=" + std::to_string(p.bot) + " excluded=" +
        std::to_string(p.excluded) + " stage=";
    uint8 stage = 0;
    for (uint8 i = 1; i <= 18; ++i)
        if (p.rewarded.count(66000 + i))
            stage = i;
    return s + std::to_string(stage);
}

// ---------------------------------------------------------------------------------------------
// Independent model, written from conf/individualProgression.conf.dist.
// ---------------------------------------------------------------------------------------------
constexpr uint8 BitTbc = 0x1;
constexpr uint8 BitWrath = 0x2;

// "Progression stands for what has been completed": the highest rewarded hidden quest 66000+N.
uint8 ModelRaw(Player const& p)
{
    if (!p.inWorld)
        return 0;
    uint8 stage = 0;
    for (uint8 i = 1; i <= 18; ++i)
        if (p.rewarded.count(66000 + i))
            stage = i;
    return stage;
}

bool ModelNormal(Player const& p)
{
    return !p.bot && !p.excluded;
}

bool ModelFeatureOn()
{
    return gIP.enabled && gIP.paidExpansionEnabled;
}

// "Death Knight / TBC-race / server start stages ... keep their access".
uint8 ModelStartStage(Player const& p)
{
    int start = gIP.startingProgression;
    if ((p.race == RACE_BLOODELF || p.race == RACE_DRAENEI) && gIP.tbcRacesStartingProgression > start)
        start = gIP.tbcRacesStartingProgression;
    if (p.cls == CLASS_DEATH_KNIGHT && gIP.deathKnightStartingProgression > start)
        start = gIP.deathKnightStartingProgression;
    return start < 0 ? 0 : start > 18 ? 18 : uint8(start);
}

uint8 ModelBits(Player const& p)
{
    auto const it = gIP._paidExpansionFlags.find(uint32(p.guid));
    return it == gIP._paidExpansionFlags.end() ? 0 : it->second;
}

bool ModelGated(Player const& p)
{
    return ModelFeatureOn() && ModelNormal(p);
}

bool ModelOwnsTbc(Player const& p)
{
    return !ModelGated(p) || ModelRaw(p) >= 8 || (ModelBits(p) & BitTbc) || ModelStartStage(p) >= 8;
}

bool ModelOwnsWrath(Player const& p)
{
    return !ModelGated(p) || (ModelBits(p) & BitWrath) || ModelRaw(p) >= 14 || ModelStartStage(p) >= 13;
}

// "earned raw stage 13 is effective stage 12 before purchase and 13 after purchase";
// "0 = OFF (default). Established progression is unchanged."
uint8 ModelEffective(Player const& p)
{
    uint8 const raw = ModelRaw(p);
    if (ModelGated(p) && raw >= 13 && !ModelOwnsWrath(p))
        return 12;
    return raw;
}

// "The next expansion opens after buying it": automatic progression into an unbought era is refused.
bool ModelAutomaticGrant(Player const& p, uint8 target)
{
    if (!ModelGated(p))
        return true;
    if (target >= 14 && !ModelOwnsWrath(p))
        return false;
    if (target >= 8 && !ModelOwnsTbc(p))
        return false;
    return true;
}

// Group rules (EnforceGroupRules): same expansion band, TBC races never in a Vanilla group,
// unknown or over-cap stages never group.
int ModelBand(uint8 stage)
{
    return stage < 8 ? 0 : stage < 13 ? 1 : stage <= 18 ? 2 : -1;
}

bool ModelMayGroup(uint8 a, uint8 raceA, uint8 b, uint8 raceB, int limit)
{
    if (a > 18 || b > 18 || limit < 0 || limit > 18)
        return false;
    if (limit && (a > limit || b > limit))
        return false;
    if (ModelBand(a) != ModelBand(b))
        return false;
    bool const expansionRace = raceA == RACE_BLOODELF || raceA == RACE_DRAENEI || raceB == RACE_BLOODELF ||
        raceB == RACE_DRAENEI;
    return !(ModelBand(a) == 0 && expansionRace);
}

std::set<uint32> StageQuests(uint8 stage, std::set<uint32> const& missing = {})
{
    std::set<uint32> quests;
    for (uint8 i = 1; i <= stage; ++i)
        if (!missing.count(66000 + i))
            quests.insert(66000 + i);
    return quests;
}

constexpr uint32 UnrelatedQuest = 12345;

void SetStage(Player& p, uint8 stage)
{
    p.rewarded = StageQuests(stage);
    p.rewarded.insert(UnrelatedQuest);
}

std::set<uint32> ExpectedRewarded(uint8 stage, std::set<uint32> const& missing = {})
{
    std::set<uint32> quests = StageQuests(stage, missing);
    quests.insert(UnrelatedQuest);
    return quests;
}

void Connect(std::vector<Player*> const& players)
{
    connected.clear();
    for (Player* p : players)
        connected[p->guid] = p;
}

struct Kind
{
    bool bot;
    bool excluded;
    char const* name;
};
constexpr Kind Kinds[] = {{false, false, "normal"}, {true, false, "bot"}, {false, true, "excluded"}};

// ---------------------------------------------------------------------------------------------
// 1. Stage reads and automatic progression, flag OFF (default) and ON.
// ---------------------------------------------------------------------------------------------
void StageReadsAndAutomaticProgression()
{
    struct Switch
    {
        bool enabled;
        bool paid;
    };
    // OFF by default; paid ON while IP itself is disabled is still OFF; then ON.
    Switch const switches[] = {{true, false}, {false, true}, {false, false}, {true, true}};
    int const limits[] = {0, 7, 12, 13, 18};
    uint8 const races[] = {RACE_HUMAN, RACE_BLOODELF, RACE_DRAENEI};
    uint8 const classes[] = {CLASS_WARRIOR, CLASS_DEATH_KNIGHT};
    struct Starts
    {
        int server, tbcRace, dk;
    };
    Starts const starts[] = {{0, 0, 0}, {0, 8, 13}, {13, 0, 0}};

    for (Switch const sw : switches)
    for (int const limit : limits)
    for (Starts const st : starts)
    for (Kind const kind : Kinds)
    for (uint8 const race : races)
    for (uint8 const cls : classes)
    for (uint8 bits = 0; bits < 4; ++bits)
    for (uint8 raw = 0; raw <= 18; ++raw)
    for (bool const inWorld : {true, false})
    {
        gIP.Reset();
        gIP.enabled = sw.enabled;
        gIP.paidExpansionEnabled = sw.paid;
        gIP.progressionLimit = limit;
        gIP.startingProgression = st.server;
        gIP.tbcRacesStartingProgression = st.tbcRace;
        gIP.deathKnightStartingProgression = st.dk;

        Player p;
        p.guid = 7;
        p.race = race;
        p.cls = cls;
        p.bot = kind.bot;
        p.excluded = kind.excluded;
        p.inWorld = inWorld;
        SetStage(p, raw);
        gIP._paidExpansionFlags[uint32(p.guid)] = bits;
        std::string const who = Describe(p) + " limit=" + std::to_string(limit) + " enabled=" +
            std::to_string(sw.enabled) + " paid=" + std::to_string(sw.paid) + " bits=" + std::to_string(bits) +
            " inWorld=" + std::to_string(inWorld);

        bool const featureOn = ModelFeatureOn();
        Check(gIP.IsPaidExpansionActive() == featureOn, "feature active " + who);

        uint8 const effective = ModelEffective(p);
        Check(gIP.GetEffectiveProgression(&p) == effective, "effective stage " + who);
        if (!featureOn)
            Check(gIP.GetEffectiveProgression(&p) == ModelRaw(p), "OFF effective equals raw " + who);

        for (uint8 s = 1; s <= 18; ++s)
        {
            bool const passed = sw.enabled && inWorld && !(limit && s > limit) && effective >= s;
            Check(gIP.hasPassedProgression(&p, ProgressionState(s)) == passed,
                "hasPassedProgression " + std::to_string(s) + " " + who);
            bool const before = inWorld && effective < s;
            Check(IndividualProgression::isBeforeProgression(&p, ProgressionState(s)) == before,
                "isBeforeProgression " + std::to_string(s) + " " + who);
        }

        bool const tbc = gIP.HasExpansionEntitlement(&p, IndividualProgressionExpansionPolicy::Era::Tbc);
        bool const wrath = gIP.HasExpansionEntitlement(&p, IndividualProgressionExpansionPolicy::Era::Wrath);
        Check(tbc == ModelOwnsTbc(p), "TBC entitlement " + who);
        Check(wrath == ModelOwnsWrath(p), "Wrath entitlement " + who);
        if (!featureOn)
            Check(tbc && wrath, "OFF owns both eras " + who);

        for (uint8 target = 0; target <= 18; ++target)
        {
            bool const allowed = target < 8 || ModelAutomaticGrant(p, target);
            Check(gIP.IsAutomaticGrantAllowed(&p, target) == allowed,
                "automatic grant " + std::to_string(target) + " " + who);

            Player copy = p;
            gIP.attunementGrants.clear();
            gIP.UpdateProgressionState(&copy, ProgressionState(target));
            bool const raises = sw.enabled && inWorld && target && !(limit && target > limit) && allowed &&
                target > ModelRaw(p);
            std::set<uint32> const expected = raises ? ExpectedRewarded(target) : p.rewarded;
            Check(copy.rewarded == expected, "UpdateProgressionState " + std::to_string(target) + " " + who);
            Check(gIP.attunementGrants.empty(), "UpdateProgressionState grants no attunement " + who);
        }
    }

    // Account-wide unlock reads (Outland/Northrend unlocks): OFF is the plain account maximum with
    // no extra database read; ON performs its own read.
    for (Switch const sw : switches)
    for (uint8 stage = 0; stage <= 18; ++stage)
    {
        gIP.Reset();
        gIP.enabled = sw.enabled;
        gIP.paidExpansionEnabled = sw.paid;
        gIP.accountStages[42] = stage;
        CharacterDatabase.queries = 0;
        uint8 const value = IndividualProgression::GetAccountEffectiveProgression(42);
        std::string const who = "account stage=" + std::to_string(stage) + " enabled=" + std::to_string(sw.enabled) +
            " paid=" + std::to_string(sw.paid);
        if (ModelFeatureOn())
            Check(CharacterDatabase.queries == 1 && gIP.accountReads == 0, "ON account read is its own " + who);
        else
            Check(value == stage && gIP.accountReads == 1 && CharacterDatabase.queries == 0,
                "OFF account read unchanged " + who);
    }
}

// ---------------------------------------------------------------------------------------------
// 2. Forced progression update (GM command, group sync): exact stage, both directions.
// ---------------------------------------------------------------------------------------------
void ForcedProgressionUpdate()
{
    std::set<uint32> const missingSets[] = {{}, {66009}};
    for (bool const paid : {false, true})
    for (bool const enabled : {true, false})
    for (Kind const kind : Kinds)
    for (uint8 bits = 0; bits < 4; bits += 3)
    for (std::set<uint32> const& missing : missingSets)
    for (bool const inWorld : {true, false})
    for (uint8 raw = 0; raw <= 18; ++raw)
    for (uint8 target = 0; target <= 18; ++target)
    {
        gIP.Reset();
        gIP.enabled = enabled;
        gIP.paidExpansionEnabled = paid;
        gObjectMgr.missing = missing;
        Player p;
        p.guid = 9;
        p.bot = kind.bot;
        p.excluded = kind.excluded;
        p.inWorld = inWorld;
        SetStage(p, raw);
        gIP._paidExpansionFlags[uint32(p.guid)] = bits;
        std::string const who = Describe(p) + " target=" + std::to_string(target) + " paid=" + std::to_string(paid) +
            " enabled=" + std::to_string(enabled) + " missing=" + std::to_string(missing.size()) +
            " inWorld=" + std::to_string(inWorld);
        std::set<uint32> const before = p.rewarded;

        IndividualProgression::ForceUpdateProgressionState(&p, ProgressionState(target));

        if (!inWorld)
        {
            Check(p.rewarded == before && gIP.attunementGrants.empty(), "offline force is a no-op " + who);
            continue;
        }
        // The forced write sets the exact stage, up or down, whatever the paid flags say;
        // it is not an automatic grant. A missing quest template is skipped.
        Check(p.rewarded == ExpectedRewarded(target, missing), "forced stage " + who);
        Check(gIP.attunementGrants.size() == 1 && gIP.attunementGrants[0].second == target,
            "forced update asks for attunements once " + who);
    }
    gObjectMgr.missing.clear();

    // F14 stage floor (default OFF): only a login-verified Blood Elf/Draenei headless RandomBot with
    // an earned TBC/Wrath stage refuses a write into Vanilla, and only when the option is on.
    for (bool const option : {false, true})
    for (bool const bot : {false, true})
    for (uint8 const race : {RACE_HUMAN, RACE_BLOODELF, RACE_DRAENEI})
    for (bool const headless : {false, true})
    for (bool const identity : {false, true})
    for (uint8 raw = 0; raw <= 18; ++raw)
    for (uint8 target = 0; target <= 18; ++target)
    {
        gIP.Reset();
        gIP.f14ProtectVerifiedRandomBotStageFloor = option;
        Player p;
        p.guid = 11;
        p.race = race;
        p.bot = bot;
        p.session.headless = headless;
        p.f14Identity = identity;
        SetStage(p, raw);
        logInfoCalls = 0;
        std::string const who = Describe(p) + " target=" + std::to_string(target) + " option=" +
            std::to_string(option) + " headless=" + std::to_string(headless) + " identity=" + std::to_string(identity);

        IndividualProgression::ForceUpdateProgressionState(&p, ProgressionState(target));

        bool const refused = option && bot && race != RACE_HUMAN && headless && identity && raw >= 8 && target < 8;
        if (refused)
            Check(p.rewarded == ExpectedRewarded(raw) && gIP.attunementGrants.empty() && logInfoCalls == 1,
                "F14 floor refuses the downgrade " + who);
        else
            Check(p.rewarded == ExpectedRewarded(target) && gIP.attunementGrants.size() == 1 && logInfoCalls == 0,
                "forced update proceeds " + who);
    }
}

// ---------------------------------------------------------------------------------------------
// Player variants used by the group tests.
// ---------------------------------------------------------------------------------------------
struct Variant
{
    uint8 stage;
    uint8 race;
    Kind kind;
    uint8 bits;
};

std::vector<Variant> GroupVariants()
{
    std::vector<Variant> variants;
    for (uint8 const stage : {0, 7, 8, 12, 13, 14, 18})
    for (uint8 const race : {RACE_HUMAN, RACE_BLOODELF})
    for (Kind const kind : {Kinds[0], Kinds[1]})
    for (uint8 const bits : {0, 3})
        variants.push_back({stage, race, kind, bits});
    return variants;
}

void Apply(Player& p, uint64 guid, Variant const& v)
{
    p = Player();
    p.guid = guid;
    p.name = "p" + std::to_string(guid);
    p.race = v.race;
    p.bot = v.kind.bot;
    p.excluded = v.kind.excluded;
    SetStage(p, v.stage);
    gIP._paidExpansionFlags[uint32(guid)] = v.bits;
}

void BuildGroup(Group& g, Player* leader, std::vector<Player*> const& members)
{
    g = Group();
    g.leader = leader->GetGUID();
    for (Player* m : members)
        g.slots.push_back({m->GetGUID()});
    // The member list walked by SyncBotsProgressionToLeader holds only online members.
    for (Player* m : members)
        if (connected.count(m->guid))
            g.refs.push_back({m, nullptr});
    for (std::size_t i = 0; i + 1 < g.refs.size(); ++i)
        g.refs[i].following = &g.refs[i + 1];
    for (Player* m : members)
        m->group = &g;
}

// ---------------------------------------------------------------------------------------------
// 3. Group invitation.
// ---------------------------------------------------------------------------------------------
void GroupInvitation()
{
    Hooks hooks;
    std::vector<Variant> const variants = GroupVariants();
    std::vector<Variant> members;
    for (std::size_t i = 0; i < variants.size(); i += 5)
        members.push_back(variants[i]);

    struct Setting
    {
        bool enabled, enforce, paid;
        int limit;
    };
    std::vector<Setting> settings;
    for (bool const enabled : {true, false})
    for (bool const enforce : {false, true})
    for (bool const paid : {false, true})
    for (int const limit : {0, 12, 13})
        settings.push_back({enabled, enforce, paid, limit});

    for (Setting const s : settings)
    for (Variant const& vi : variants)
    for (Variant const& vt : variants)
    {
        for (int memberCase = -2; memberCase < int(members.size()); ++memberCase)
        {
            // -2: inviter has no group; -1: one offline member; >=0: one online member.
            gIP.Reset();
            gIP.enabled = s.enabled;
            gIP.enforceGroupRules = s.enforce;
            gIP.paidExpansionEnabled = s.paid;
            gIP.progressionLimit = s.limit;
            Player inviter, invitee, member;
            Apply(inviter, 1, vi);
            Apply(invitee, 2, vt);
            Group g;
            if (memberCase >= 0)
            {
                Apply(member, 3, members[std::size_t(memberCase)]);
                Connect({&inviter, &invitee, &member});
                BuildGroup(g, &inviter, {&inviter, &member});
            }
            else if (memberCase == -1)
            {
                Apply(member, 3, members[0]);
                Connect({&inviter, &invitee});
                BuildGroup(g, &inviter, {&inviter, &member});
            }
            else
                Connect({&inviter, &invitee});

            std::string name = invitee.name;
            bool const result = hooks.OnPlayerCanGroupInvite(&inviter, name);

            bool expected = true;
            if (s.enabled && s.enforce)
            {
                int const limit = s.limit;
                uint8 const target = ModelEffective(invitee);
                expected = ModelMayGroup(ModelEffective(inviter), inviter.race, target, invitee.race, limit);
                if (memberCase == -1)
                    expected = false;
                if (memberCase >= 0)
                    expected = expected &&
                        ModelMayGroup(ModelEffective(inviter), inviter.race, target, invitee.race, limit) &&
                        ModelMayGroup(ModelEffective(member), member.race, target, invitee.race, limit);
            }
            std::string const who = "inviter " + Describe(inviter) + " invitee " + Describe(invitee) + " memberCase=" +
                std::to_string(memberCase) + " enabled=" + std::to_string(s.enabled) + " enforce=" +
                std::to_string(s.enforce) + " paid=" + std::to_string(s.paid) + " limit=" + std::to_string(s.limit);
            Check(result == expected, "invite " + who);
            Check(inviter.rewarded == ExpectedRewarded(vi.stage) && invitee.rewarded == ExpectedRewarded(vt.stage),
                "invite never writes a stage " + who);
        }

        // An invitee that cannot be found, or is not in the world, is refused only under enforcement.
        for (bool const inWorldButMissing : {false, true})
        {
            gIP.Reset();
            gIP.enabled = s.enabled;
            gIP.enforceGroupRules = s.enforce;
            gIP.paidExpansionEnabled = s.paid;
            gIP.progressionLimit = s.limit;
            Player inviter, invitee;
            Apply(inviter, 1, vi);
            Apply(invitee, 2, vt);
            invitee.inWorld = false;
            Connect(inWorldButMissing ? std::vector<Player*>{&inviter} : std::vector<Player*>{&inviter, &invitee});
            std::string name = invitee.name;
            Check(hooks.OnPlayerCanGroupInvite(&inviter, name) == !(s.enabled && s.enforce),
                "unknown invitee refused only under enforcement");
        }
    }

    // An inviter that is not in the world is always refused.
    gIP.Reset();
    Player inviter;
    Apply(inviter, 1, variants[0]);
    inviter.inWorld = false;
    Connect({&inviter});
    std::string name = "nobody";
    Check(!hooks.OnPlayerCanGroupInvite(&inviter, name), "inviter outside the world refused");
}

// ---------------------------------------------------------------------------------------------
// 4. Group acceptance.
// ---------------------------------------------------------------------------------------------
void GroupAcceptance()
{
    Hooks hooks;
    std::vector<Variant> const variants = GroupVariants();
    for (bool const enabled : {true, false})
    for (bool const enforce : {false, true})
    for (bool const paid : {false, true})
    for (int const limit : {0, 12})
    for (Variant const& vj : variants)
    for (Variant const& vl : variants)
    for (int memberCase = -1; memberCase < 3; ++memberCase)
    {
        // -1: leader offline; 0: leader only; 1: plus an online member equal to the leader;
        // 2: plus an offline member.
        gIP.Reset();
        gIP.enabled = enabled;
        gIP.enforceGroupRules = enforce;
        gIP.paidExpansionEnabled = paid;
        gIP.progressionLimit = limit;
        Player joiner, leader, member;
        Apply(joiner, 1, vj);
        Apply(leader, 2, vl);
        Apply(member, 3, vl);
        Group g;
        if (memberCase == -1)
        {
            Connect({&joiner});
            BuildGroup(g, &leader, {&leader});
        }
        else if (memberCase == 0)
        {
            Connect({&joiner, &leader});
            BuildGroup(g, &leader, {&leader});
        }
        else if (memberCase == 1)
        {
            Connect({&joiner, &leader, &member});
            BuildGroup(g, &leader, {&leader, &member});
        }
        else
        {
            Connect({&joiner, &leader});
            BuildGroup(g, &leader, {&leader, &member});
        }
        joiner.group = nullptr;
        uint8 const joinerRaw = ModelRaw(joiner);
        uint8 const leaderRaw = ModelRaw(leader);
        uint8 const joinerEffective = ModelEffective(joiner);
        uint8 const leaderEffective = ModelEffective(leader);

        bool const result = hooks.OnPlayerCanGroupAccept(&joiner, &g);

        std::string const who = "joiner " + Describe(joiner) + " leader " + Describe(leader) + " memberCase=" +
            std::to_string(memberCase) + " enabled=" + std::to_string(enabled) + " enforce=" + std::to_string(enforce) +
            " paid=" + std::to_string(paid) + " limit=" + std::to_string(limit);

        bool expected = true;
        uint8 joinerAfter = joinerRaw;
        if (enabled && memberCase == -1)
            expected = !enforce;
        else if (enabled && enforce)
        {
            expected = ModelMayGroup(joinerEffective, joiner.race, leaderEffective, leader.race, limit);
            if (memberCase == 2)
                expected = false;  // an offline member cannot be verified
        }
        else if (enabled && !ModelNormal(joiner) && joinerRaw != leaderRaw)
            joinerAfter = leaderRaw;  // OFF: bots and excluded accounts follow the leader's raw stage

        Check(result == expected, "accept " + who);
        Check(joiner.rewarded == ExpectedRewarded(joinerAfter), "accept stage write " + who);
        Check(leader.rewarded == ExpectedRewarded(vl.stage), "accept never writes the leader " + who);
    }
}

// ---------------------------------------------------------------------------------------------
// 5. Bot progression sync after a member joins (GroupScript::OnAddMember).
// ---------------------------------------------------------------------------------------------
void ProgressionSync()
{
    Hooks hooks;
    std::vector<Variant> const variants = GroupVariants();
    std::vector<Variant> leaders;
    for (Variant const& v : variants)
        if (!v.kind.bot)
            leaders.push_back(v);
    leaders.push_back({13, RACE_HUMAN, Kinds[1], 0});  // a bot leader is never followed
    leaders.push_back({13, RACE_HUMAN, Kinds[2], 0});  // nor an excluded one

    std::vector<Variant> memberPool;
    for (uint8 const stage : {0, 7, 8, 12, 13, 18})
    for (uint8 const race : {RACE_HUMAN, RACE_BLOODELF})
    for (Kind const kind : Kinds)
        memberPool.push_back({stage, race, kind, 0});

    for (bool const enabled : {true, false})
    for (bool const enforce : {false, true})
    for (bool const paid : {false, true})
    for (int const limit : {0, 12, 13, -1})
    for (Variant const& vl : leaders)
    for (std::size_t a = 0; a < memberPool.size(); ++a)
    for (bool const offlineMember : {false, true})
    {
        std::size_t const b = (a * 7 + 3) % memberPool.size();
        gIP.Reset();
        gIP.enabled = enabled;
        gIP.enforceGroupRules = enforce;
        gIP.paidExpansionEnabled = paid;
        gIP.progressionLimit = limit;
        Player leader, m1, m2, m3;
        Apply(leader, 1, vl);
        Apply(m1, 2, memberPool[a]);
        Apply(m2, 3, memberPool[b]);
        Apply(m3, 4, memberPool[(a + 5) % memberPool.size()]);
        if (offlineMember)
            Connect({&leader, &m1, &m2});
        else
            Connect({&leader, &m1, &m2, &m3});
        Group g;
        BuildGroup(g, &leader, {&leader, &m1, &m2, &m3});

        uint8 const leaderRaw = ModelRaw(leader);
        uint8 const leaderEffective = ModelEffective(leader);
        std::map<uint64, uint8> rawBefore;
        for (Player* p : {&leader, &m1, &m2, &m3})
            rawBefore[p->guid] = ModelRaw(*p);

        hooks.OnAddMember(&g, m1.GetGUID());

        std::string const base = "leader " + Describe(leader) + " enabled=" + std::to_string(enabled) +
            " enforce=" + std::to_string(enforce) + " paid=" + std::to_string(paid) + " limit=" + std::to_string(limit);

        // Model.
        bool const leaderUsable = enabled && ModelNormal(leader);
        uint8 const ref = enforce ? leaderEffective : leaderRaw;
        bool active = leaderUsable && !(ref == 0 && !enforce);
        if (enforce && (limit < 0 || limit > 18 || ref > 18 || (limit && ref > limit)))
            active = false;

        unsigned expectedGrants = 0;
        for (Player* p : {&leader, &m1, &m2, &m3})
        {
            uint8 after = rawBefore[p->guid];
            bool const online = connected.count(p->guid) != 0;
            if (active && online && p != &leader && !ModelNormal(*p))
            {
                bool write = true;
                if (enforce)
                    write = ModelMayGroup(ref, leader.race, rawBefore[p->guid], p->race, limit) &&
                        rawBefore[p->guid] != ref;
                if (write)
                {
                    after = ref;
                    ++expectedGrants;
                }
            }
            Check(p->rewarded == ExpectedRewarded(after), "sync result for " + Describe(*p) + " " + base);
        }
        Check(gIP.attunementGrants.size() == expectedGrants, "sync forced-update count " + base);
    }

    // A member that cannot be found is ignored.
    gIP.Reset();
    Player leader, bot;
    Apply(leader, 1, {13, RACE_HUMAN, Kinds[0], 0});
    Apply(bot, 2, {8, RACE_HUMAN, Kinds[1], 0});
    Connect({&leader});
    Group g;
    BuildGroup(g, &leader, {&leader, &bot});
    hooks.OnAddMember(&g, bot.GetGUID());
    Check(bot.rewarded == ExpectedRewarded(8) && gIP.attunementGrants.empty(), "unknown added member ignored");

    // F14 group floor (default OFF, enforcement OFF only): a login-verified Blood Elf/Draenei headless
    // RandomBot with an earned TBC stage is not synced down into Vanilla; everything else syncs.
    for (bool const option : {false, true})
    for (bool const verified : {false, true})
    for (bool const headless : {false, true})
    for (uint8 const race : {RACE_HUMAN, RACE_DRAENEI})
    for (uint8 const botStage : {0, 7, 8, 13})
    for (uint8 const leaderStage : {1, 7, 8, 13})
    for (bool const enforce : {false, true})
    {
        gIP.Reset();
        gIP.f14ProtectVerifiedRandomBotGroupFloor = option;
        gIP.enforceGroupRules = enforce;
        Player lead, b;
        Apply(lead, 1, {leaderStage, RACE_HUMAN, Kinds[0], 0});
        Apply(b, 2, {botStage, race, Kinds[1], 0});
        b.session.headless = headless;
        if (verified)
            gIP._f14VerifiedRandomBotGroupCache[2] = true;
        Connect({&lead, &b});
        Group grp;
        BuildGroup(grp, &lead, {&lead, &b});
        hooks.OnAddMember(&grp, b.GetGUID());
        bool const floor = option && verified && headless && race != RACE_HUMAN && !enforce && botStage >= 8 &&
            leaderStage < 8;
        uint8 expected = botStage;
        if (!floor)
        {
            if (!enforce)
                expected = leaderStage;
            else if (ModelMayGroup(leaderStage, RACE_HUMAN, botStage, race, 0))
                expected = leaderStage;
        }
        Check(b.rewarded == ExpectedRewarded(expected),
            "F14 group floor bot " + Describe(b) + " leader=" + std::to_string(leaderStage) + " option=" +
                std::to_string(option) + " verified=" + std::to_string(verified) + " headless=" +
                std::to_string(headless) + " enforce=" + std::to_string(enforce));
    }
}
}  // namespace

int main()
{
    StageReadsAndAutomaticProgression();
    ForcedProgressionUpdate();
    GroupInvitation();
    GroupAcceptance();
    ProgressionSync();
    std::cout << "checks=" << checks << " failures=" << failures << '\n';
    return failures == 0 ? 0 : 1;
}
