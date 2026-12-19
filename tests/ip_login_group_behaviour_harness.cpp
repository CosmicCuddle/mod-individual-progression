// Behaviour harness for the bot/excluded login stage write, the F14 login identity refresh and
// OnPlayerCanGroupAccept. tests/test_ip_login_group_behaviour.py extracts the real code from
// src/IndividualProgressionPlayer.cpp and src/IndividualProgression.cpp (player_hooks.inc,
// skip_downgrade.inc); the real policy headers are included. Player, Group, the account checks,
// the identity cache writer and RandomPlayerbotMgr are stand-ins. No server, DB or config.
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using uint8 = std::uint8_t;
using uint32 = std::uint32_t;
using int32 = std::int32_t;
using uint64 = std::uint64_t;

enum ProgressionState : uint8
{
};

constexpr uint8 RACE_HUMAN = 1;
constexpr uint8 RACE_BLOODELF = 10;
constexpr uint8 RACE_DRAENEI = 11;
constexpr uint8 CLASS_WARRIOR = 1;
constexpr uint8 CLASS_ROGUE = 4;

#include "IndividualProgressionF14LoginPolicy.h"
#include "IndividualProgressionGroupPolicy.h"

struct ObjectGuid
{
    uint64 low = 0;
    uint64 GetCounter() const { return low; }
};

struct WorldSession
{
    bool headless = false;
    bool IsHeadless() const { return headless; }
};

struct Player
{
    uint64 guid = 0;
    uint8 race = RACE_HUMAN;
    uint8 cls = CLASS_WARRIOR;
    uint8 level = 1;
    bool inWorld = true;
    bool hasSession = true;
    WorldSession session;
    bool botAccount = false;
    bool normalAccount = true;
    uint8 stage = 0;
    int effective = -1;  // -1: same as stage

    uint8 getRace() const { return race; }
    uint8 getClass() const { return cls; }
    uint8 GetLevel() const { return level; }
    bool IsInWorld() const { return inWorld; }
    WorldSession* GetSession() { return hasSession ? &session : nullptr; }
    ObjectGuid GetGUID() const { return {guid}; }
    bool HasItemCount(uint32, uint32) const { return true; }
    void AddItem(uint32, uint32) {}
};

struct MemberSlot
{
    ObjectGuid guid;
};

struct Group
{
    ObjectGuid leader;
    std::vector<MemberSlot> slots;
    ObjectGuid GetLeaderGUID() const { return leader; }
    std::vector<MemberSlot> const& GetMemberSlots() const { return slots; }
};

namespace
{
std::unordered_map<uint64, Player*> world;
}

namespace ObjectAccessor
{
Player* FindPlayerByLowGUID(uint64 low)
{
    auto const it = world.find(low);
    return it == world.end() ? nullptr : it->second;
}
Player* FindConnectedPlayer(ObjectGuid guid) { return FindPlayerByLowGUID(guid.low); }
}  // namespace ObjectAccessor

struct RandomPlayerbotMgr
{
    std::unordered_set<uint64> randomBots;
    bool IsRandomBot(uint64 low) const { return randomBots.count(low) != 0; }
} sRandomPlayerbotMgr;

struct IndividualProgression
{
    struct F14ActorPublicationLoginLease
    {
        bool publicationWasEnabled = false;
        uint64 generation = 0;
    };

    bool enabled = true;
    bool enforceGroupRules = false;
    int progressionLimit = 0;
    bool f14PreserveVerifiedRandomBotStageOnLogin = false;
    bool f14ForceVerifiedRandomBotTbcFloorOnLogin = false;
    bool f14ProtectVerifiedRandomBotGroupFloor = false;
    bool f14ExperimentalRndbotPlayerVisibility = false;
    bool f14ExperimentalAttackLifecycleRegistry = false;
    bool f14RandomBotSocialIsolation = false;
    bool f14ProtectVerifiedRandomBotStageFloor = false;

    std::shared_mutex _f14GroupCacheLock;
    std::unordered_map<uint32, bool> _f14VerifiedRandomBotGroupCache;
    std::vector<std::pair<uint64, uint8>> writes;
    unsigned forgets = 0;
    unsigned remembers = 0;

    bool isBotAccount(Player const* player) const { return player->botAccount; }
    bool isNormalAccount(Player const* player) const { return player->normalAccount; }
    void UpdateRNDbotSpells(Player*) {}
    uint8 GetPlayerProgressionFromQuests(Player const* player) const { return player->stage; }
    uint8 GetEffectiveProgression(Player const* player) const
    {
        return player->effective < 0 ? player->stage : uint8(player->effective);
    }
    void ForceUpdateProgressionState(Player* player, ProgressionState state)
    {
        writes.emplace_back(player->guid, uint8(state));
        player->stage = uint8(state);
    }
    F14ActorPublicationLoginLease CaptureF14ActorPublicationLoginLease() { return {}; }
    // Stand-in for the cache writer: evict, then mark verified, as the real writer does.
    void RememberF14VerifiedRandomBotGroupIdentity(Player* player, bool verified, F14ActorPublicationLoginLease)
    {
        RememberF14VerifiedRandomBotGroupIdentity(player, verified);
    }
    void RememberF14VerifiedRandomBotGroupIdentity(Player* player, bool verified)
    {
        ++remembers;
        std::unique_lock<std::shared_mutex> lock(_f14GroupCacheLock);
        _f14VerifiedRandomBotGroupCache.erase(uint32(player->GetGUID().GetCounter()));
        if (verified)
            _f14VerifiedRandomBotGroupCache[uint32(player->GetGUID().GetCounter())] = true;
    }
    void ForgetF14VerifiedRandomBotGroupIdentity(Player* player)
    {
        ++forgets;
        RememberF14VerifiedRandomBotGroupIdentity(player, false);
    }
    void Reset()
    {
        enabled = true;
        enforceGroupRules = false;
        progressionLimit = 0;
        f14PreserveVerifiedRandomBotStageOnLogin = f14ForceVerifiedRandomBotTbcFloorOnLogin = false;
        f14ProtectVerifiedRandomBotGroupFloor = f14ExperimentalRndbotPlayerVisibility = false;
        f14ExperimentalAttackLifecycleRegistry = f14RandomBotSocialIsolation = false;
        f14ProtectVerifiedRandomBotStageFloor = false;
        _f14VerifiedRandomBotGroupCache.clear();
        writes.clear();
        forgets = remembers = 0;
    }
    bool Verified(Player const& player) { return _f14VerifiedRandomBotGroupCache.count(uint32(player.guid)) != 0; }
    bool ShouldSkipF14VerifiedRandomBotGroupDowngrade(Player* player, uint8 targetStage);
} gIP;

#define sIndividualProgression (&gIP)

#include "skip_downgrade.inc"

struct Script
{
#include "player_hooks.inc"
};

namespace
{
unsigned checks = 0;
unsigned failures = 0;

void Check(bool condition, char const* what, Player const& player)
{
    ++checks;
    if (condition)
        return;
    ++failures;
    if (failures <= 20)
        std::cerr << "FAIL: " << what << " race=" << int(player.race) << " level=" << int(player.level)
                  << " stage=" << int(player.stage) << " bot=" << player.botAccount << '\n';
}

constexpr bool PlayerbotsAvailable = COSMIC_IP_F14_PLAYERBOTS_AVAILABLE;
#if defined(COSMIC_F14_VISIBILITY_REFRESH_HOOK_VERSION) && COSMIC_F14_VISIBILITY_REFRESH_HOOK_VERSION >= 1
constexpr bool RefreshHook = true;
#else
constexpr bool RefreshHook = false;
#endif

// Documented login rules (conf/individualProgression.conf.dist and the F19 notes):
// - bot or excluded account, no preservation: write 0 at level <= 60, 8 at 61-70, 13 at 71+;
// - PreserveVerifiedRandomBotStageOnLogin: keep a saved 8-18 for a headless BE/Draenei RNDbot,
//   never below that level stage and never above a nonzero ProgressionLimit;
// - ForceVerifiedRandomBotTbcFloorOnLogin (needs the refresh hook): a headless BE/Draenei RNDbot
//   on a bot account starts at 8, or 13 at 71+, never lowering a higher stage; a nonzero limit
//   below the required stage blocks it.
uint8 LevelStage(uint8 level) { return level <= 60 ? 0 : level <= 70 ? 8 : 13; }

struct Expectation
{
    uint8 stage;
    bool writes;
};

Expectation Expected(Player const& p, uint8 saved, bool randomBot, int limit)
{
    bool const tbcRace = p.race == RACE_BLOODELF || p.race == RACE_DRAENEI;
    bool const verifiedHeadless = tbcRace && p.hasSession && p.session.headless && randomBot;
    uint8 const levelStage = LevelStage(p.level);
    if (PlayerbotsAvailable && RefreshHook && gIP.f14ForceVerifiedRandomBotTbcFloorOnLogin && p.botAccount &&
        verifiedHeadless)
    {
        uint8 const required = std::max<uint8>(8, levelStage);
        uint8 const desired = std::max(saved, required);
        if (saved <= 18 && (limit == 0 || desired <= limit))
            return {desired, saved < desired};
    }
    if (PlayerbotsAvailable && gIP.f14PreserveVerifiedRandomBotStageOnLogin && verifiedHeadless && saved >= 8 &&
        saved <= 18 && saved >= levelStage && (limit <= 0 || saved <= limit))
        return {saved, false};
    return {levelStage, true};
}

void CheckLoginStageWrites()
{
    Script script;
    unsigned preserved = 0, floored = 0;
    for (int flags = 0; flags < 4; ++flags)
        for (bool botAccount : {false, true})
            for (uint8 race : {RACE_HUMAN, RACE_BLOODELF, RACE_DRAENEI})
                for (bool headless : {false, true})
                    for (bool randomBot : {false, true})
                        for (uint8 level : {1, 58, 60, 61, 70, 71, 80})
                            for (uint8 saved : {0, 7, 8, 12, 13, 18})
                                for (int limit : {0, 8, 12, 18})
                                {
                                    gIP.Reset();
                                    gIP.f14PreserveVerifiedRandomBotStageOnLogin = flags & 1;
                                    gIP.f14ForceVerifiedRandomBotTbcFloorOnLogin = flags & 2;
                                    gIP.progressionLimit = limit;
                                    Player p;
                                    p.guid = 7;
                                    p.botAccount = botAccount;
                                    p.normalAccount = false;  // bot or excluded account
                                    p.race = race;
                                    p.session.headless = headless;
                                    p.level = level;
                                    p.stage = saved;
                                    sRandomPlayerbotMgr.randomBots = randomBot ? std::unordered_set<uint64>{7}
                                                                               : std::unordered_set<uint64>{};
                                    Expectation const expected = Expected(p, saved, randomBot, limit);
                                    script.Login(&p);
                                    Check(p.stage == expected.stage, "login stage", p);
                                    Check(gIP.writes.size() == (expected.writes ? 1u : 0u), "login write count", p);
                                    Check(p.stage >= LevelStage(level), "login left a stage below the level floor", p);
                                    if (!expected.writes)
                                        ++preserved;
                                    else if (expected.stage != LevelStage(level))
                                        ++floored;
                                }
    // The matrix must reach every path that the build enables.
    Player none;
    Check(PlayerbotsAvailable ? preserved > 0 : preserved == 0, "preserve path reached", none);
    Check(PlayerbotsAvailable && RefreshHook ? floored > 0 : floored == 0, "floor path reached", none);
    std::cout << "login preserved=" << preserved << " floored=" << floored << '\n';

    // A normal account never takes the bot/excluded write.
    gIP.Reset();
    Player human;
    human.guid = 8;
    human.level = 80;
    human.stage = 3;
    script.Login(&human);
    Check(gIP.writes.empty() && human.stage == 3, "normal account untouched by the bot write", human);
}

void CheckLoginIdentity()
{
    Script script;
    Player bot;
    bot.guid = 9;
    bot.botAccount = true;
    bot.normalAccount = false;
    bot.race = RACE_BLOODELF;
    bot.session.headless = true;
    bot.level = 70;
    bot.stage = 8;
    sRandomPlayerbotMgr.randomBots = {9};

    // Identity is forgotten before every login, even when IP is disabled or the player is not in world.
    for (bool ipEnabled : {false, true})
        for (bool inWorld : {false, true})
        {
            if (ipEnabled && inWorld)
                continue;
            gIP.Reset();
            gIP.f14ProtectVerifiedRandomBotGroupFloor = true;
            gIP._f14VerifiedRandomBotGroupCache[9] = true;
            gIP.enabled = ipEnabled;
            bot.inWorld = inWorld;
            bot.stage = 8;
            script.Login(&bot);
            Check(gIP.forgets == 1 && !gIP.Verified(bot) && gIP.writes.empty(), "early login exit forgets identity",
                  bot);
        }
    bot.inWorld = true;

    // Remembered only for a headless BE/Draenei on a bot account, when an F14 option asks for it.
    for (bool groupFloor : {false, true})
        for (bool botAccount : {false, true})
            for (uint8 race : {RACE_HUMAN, RACE_DRAENEI})
                for (bool headless : {false, true})
                    for (bool randomBot : {false, true})
                    {
                        gIP.Reset();
                        gIP.f14ProtectVerifiedRandomBotGroupFloor = groupFloor;
                        bot.botAccount = botAccount;
                        bot.race = race;
                        bot.session.headless = headless;
                        bot.stage = 8;
                        sRandomPlayerbotMgr.randomBots = randomBot ? std::unordered_set<uint64>{9}
                                                                   : std::unordered_set<uint64>{};
                        script.Login(&bot);
                        bool const expected = PlayerbotsAvailable && groupFloor && botAccount && race == RACE_DRAENEI &&
                                              headless && randomBot;
                        Check(gIP.Verified(bot) == expected, "login identity", bot);
                        Check(gIP.forgets == 1, "login forgets first", bot);
                        script.OnPlayerLogout(&bot);
                        Check(!gIP.Verified(bot), "logout forgets identity", bot);
                    }
}

void CheckGroupAccept()
{
    Script script;
    Player leader, joiner, member;
    leader.guid = 1;
    joiner.guid = 2;
    member.guid = 3;
    Group group;
    group.leader = {1};
    group.slots = {{{1}}, {{3}}};
    auto reset = [&]()
    {
        world = {{1, &leader}, {2, &joiner}, {3, &member}};
        leader = {};
        leader.guid = 1;
        joiner = {};
        joiner.guid = 2;
        member = {};
        member.guid = 3;
        gIP.Reset();
    };

    // Basic refusals and disabled IP.
    reset();
    Check(!script.OnPlayerCanGroupAccept(nullptr, &group), "null player refused", joiner);
    Check(!script.OnPlayerCanGroupAccept(&joiner, nullptr), "null group refused", joiner);
    joiner.inWorld = false;
    Check(!script.OnPlayerCanGroupAccept(&joiner, &group), "joiner not in world refused", joiner);
    reset();
    gIP.enabled = false;
    joiner.normalAccount = false;
    leader.stage = 5;
    Check(script.OnPlayerCanGroupAccept(&joiner, &group) && gIP.writes.empty(), "IP disabled: accept, no write",
          joiner);

    // C3: an offline leader has no verified stage. OFF keeps membership without a sync; ON refuses.
    for (bool enforce : {false, true})
        for (bool leaderInWorld : {false, true})
            for (bool leaderPresent : {false, true})
            {
                if (leaderInWorld && leaderPresent)
                    continue;
                reset();
                gIP.enforceGroupRules = enforce;
                joiner.normalAccount = false;
                joiner.stage = 8;
                leader.inWorld = leaderInWorld;
                if (!leaderPresent)
                    world.erase(1);
                Check(script.OnPlayerCanGroupAccept(&joiner, &group) == !enforce && gIP.writes.empty() &&
                          joiner.stage == 8,
                      "C3 offline leader", joiner);
            }

    // Enforcement ON: same expansion by effective stage, offline members refused, never a write.
    for (uint8 joinerRace : {RACE_HUMAN, RACE_BLOODELF})
        for (uint8 joinerStage : {0, 7, 8, 12, 13})
            for (uint8 leaderStage : {0, 8, 13})
                for (bool memberOnline : {false, true})
                {
                    reset();
                    gIP.enforceGroupRules = true;
                    joiner.race = joinerRace;
                    joiner.stage = joinerStage;
                    joiner.normalAccount = false;
                    leader.stage = leaderStage;
                    member.stage = leaderStage;
                    if (!memberOnline)
                        world.erase(3);
                    bool const sameEra =
                        IndividualProgressionGroupPolicy::GetExpansion(joinerStage) ==
                            IndividualProgressionGroupPolicy::GetExpansion(leaderStage) &&
                        !(joinerRace == RACE_BLOODELF && joinerStage < 8);
                    Check(script.OnPlayerCanGroupAccept(&joiner, &group) == (sameEra && memberOnline) &&
                              gIP.writes.empty(),
                          "enforcement ON grouping", joiner);
                }
    reset();
    gIP.enforceGroupRules = true;
    joiner.stage = 13;  // raw Wrath, effective TBC before a paid expansion
    joiner.effective = 12;
    leader.stage = 8;
    member.stage = 8;
    Check(script.OnPlayerCanGroupAccept(&joiner, &group), "enforcement ON compares effective stages", joiner);

    // Enforcement OFF (default): bots and excluded accounts sync to the leader's exact stage, humans
    // do not. The F14 floor (default OFF) only refuses a downgrade of a login-verified headless
    // BE/Draenei RNDbot with an earned 8+ below 8.
    for (bool groupFloor : {false, true})
        for (bool normal : {false, true})
            for (uint8 race : {RACE_HUMAN, RACE_BLOODELF})
                for (bool verified : {false, true})
                    for (uint8 joinerStage : {0, 8, 13})
                        for (uint8 leaderStage : {0, 7, 8, 13})
                        {
                            reset();
                            gIP.f14ProtectVerifiedRandomBotGroupFloor = groupFloor;
                            joiner.normalAccount = normal;
                            joiner.botAccount = !normal;
                            joiner.race = race;
                            joiner.session.headless = !normal;
                            joiner.level = 70;
                            joiner.stage = joinerStage;
                            leader.stage = leaderStage;
                            if (verified)
                                gIP._f14VerifiedRandomBotGroupCache[2] = true;
                            bool const accepted = script.OnPlayerCanGroupAccept(&joiner, &group);
                            bool const floorHolds = groupFloor && !normal && race == RACE_BLOODELF && verified &&
                                                    joinerStage >= 8 && leaderStage < 8;
                            uint8 const expected = normal || floorHolds ? joinerStage : leaderStage;
                            Check(accepted, "enforcement OFF always accepts", joiner);
                            Check(joiner.stage == expected, "enforcement OFF stage sync", joiner);
                            Check(gIP.writes.size() == (expected != joinerStage ? 1u : 0u), "OFF write count", joiner);
                        }
}

// The identity written at login is what the group floor reads, and logout or an unverified relogin
// removes it.
void CheckIdentityRefreshAcrossLogins()
{
    Script script;
    Player leader, bot;
    Group group;
    group.leader = {1};
    group.slots = {{{1}}};
    auto setup = [&](bool randomBot)
    {
        leader = {};
        leader.guid = 1;
        leader.stage = 0;
        bot = {};
        bot.guid = 5;
        bot.botAccount = true;
        bot.normalAccount = false;
        bot.race = RACE_DRAENEI;
        bot.session.headless = true;
        bot.level = 70;
        bot.stage = 8;
        world = {{1, &leader}, {5, &bot}};
        sRandomPlayerbotMgr.randomBots = randomBot ? std::unordered_set<uint64>{5} : std::unordered_set<uint64>{};
    };
    gIP.Reset();
    gIP.f14ProtectVerifiedRandomBotGroupFloor = true;
    setup(true);
    script.Login(&bot);
    script.OnPlayerCanGroupAccept(&bot, &group);
    Check(bot.stage == (PlayerbotsAvailable ? 8 : 0), "verified login protects the group floor", bot);
    script.OnPlayerLogout(&bot);
    bot.stage = 8;
    script.OnPlayerCanGroupAccept(&bot, &group);
    Check(bot.stage == 0, "after logout the group sync downgrades", bot);
    setup(false);
    script.Login(&bot);
    script.OnPlayerCanGroupAccept(&bot, &group);
    Check(bot.stage == 0, "unverified relogin gets no floor", bot);
}
}  // namespace

int main()
{
    CheckLoginStageWrites();
    CheckLoginIdentity();
    CheckGroupAccept();
    CheckIdentityRefreshAcrossLogins();
    std::cerr << "checks=" << checks << " failures=" << failures << '\n';
    return failures ? 1 : 0;
}
