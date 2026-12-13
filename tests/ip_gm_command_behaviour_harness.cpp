// Behaviour harness for the `.ip` GM commands (package G). tests/test_ip_gm_command_behaviour.py extracts
// the real handler bodies (commands.inc), the real stage/account helpers (ip_functions.inc) and the enums;
// the real GM access policy and expansion policy headers are included. ChatHandler, WorldSession,
// PlayerIdentifier, Player, Group, the module log, the account checks and the IP side effects are
// stand-ins that record what the handlers ask for. No server, DB or config.
//
// Expected results are written from the documents, not from the extracted code:
// - docs/IP_GM_SELF_AUDIT_CS01_2026-11-01.md: "`.ip get` must be available to any player to view their own
//   progression. Only a GM may inspect another player's progression"; a player's selected target is ignored,
//   a different explicit name is refused and the own name accepted; GM and console use the named/selected
//   route, and console without a target refuses; the raw line "Progression Level for X = raw" is unchanged,
//   and with paid ON for a normal account an extra "Earned progression stage: X | Current access stage: Y"
//   line shows (unpaid 13 = earned 13 / current 12). `.ip set` keeps its stage write, achievement rollback and
//   phasing; with paid ON it warns and logs only when a normal account newly gains TBC or Wrath, never for a
//   repeated set, an already-owned era or a bot; no purchase flag is written. GM tele requires raw < 13;
//   bots and excluded accounts keep the old behaviour.
// - docs/IP_GM_COMPOSED_REVIEW_2026-11-01.md: set/tele respect a supplied identifier before the selected
//   target or self; unavailable, offline or unloaded targets fail before any stage, achievement or teleport
//   write; setbot, setrep and attune refuse a console session or absent/unloaded player first.
// - ProgressionState and ProgressionAchievements: lowering a stage takes back the boss achievement of each
//   stage undone, so it can be earned again.
// - conf EnableSetRepCommand (default 0), LimitedSetRepCommand (default 1: the player must already be
//   neutral/friendly/honored "depending on the faction", see cs_individualProgression.cpp for the list;
//   Aldor, Scryers and Brood of Nozdormu need Honored even when disabled), sharedFactionIdsRegex (the valid
//   ids) and the F14 stage floor (default OFF; ON, a verified RandomBot keeps an earned TBC stage).
// Owner decisions pending, not asserted (docs/IP_RAID_ENTRY_GM_BEHAVIOUR_TESTS.md): `.ip tele` at level 80
// and its silent hook refusal, `.ip setbot` on excluded accounts, and `setrep`'s security level.
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;

template <typename T>
using Optional = std::optional<T>;

#include "enums.inc"

#include "IndividualProgressionExpansionPolicy.h"
#include "IndividualProgressionGmCommandAccessPolicy.h"

enum AccountTypes : uint8
{
    SEC_PLAYER = 0,
    SEC_MODERATOR = 1,
    SEC_GAMEMASTER = 2,
    SEC_ADMINISTRATOR = 3,
};

enum Difficulty : uint8
{
    RAID_DIFFICULTY_10MAN_NORMAL = 0,
    RAID_DIFFICULTY_10MAN_HEROIC = 2,
};

enum QuestStatus : uint8
{
    QUEST_STATUS_NONE = 0,
    QUEST_STATUS_REWARDED = 6,
};

enum ReputationRank : uint8
{
    REP_HATED = 0,
    REP_HOSTILE = 1,
    REP_UNFRIENDLY = 2,
    REP_NEUTRAL = 3,
    REP_FRIENDLY = 4,
    REP_HONORED = 5,
    REP_REVERED = 6,
    REP_EXALTED = 7,
};

enum TeamId : uint8
{
    TEAM_ALLIANCE = 0,
    TEAM_HORDE = 1,
    TEAM_NEUTRAL = 2,
};

namespace
{
template <typename T>
std::string text(T const& value)
{
    std::ostringstream out;
    if constexpr (std::is_enum_v<T> || std::is_integral_v<T>)
        out << static_cast<long long>(value);
    else
        out << value;
    return out.str();
}

void format(std::string& out, std::string_view fmt) { out.append(fmt); }

template <typename First, typename... Rest>
void format(std::string& out, std::string_view fmt, First const& first, Rest const&... rest)
{
    auto const at = fmt.find("{}");
    if (at == std::string_view::npos)
    {
        out.append(fmt);
        return;
    }
    out.append(fmt.substr(0, at));
    out += text(first);
    format(out, fmt.substr(at + 2), rest...);
}

std::vector<std::string> logLines;
}  // namespace

#define LOG_INFO(category, ...)                       \
    do                                                \
    {                                                 \
        std::string line = std::string(category) + ": "; \
        format(line, __VA_ARGS__);                    \
        logLines.push_back(line);                     \
    } while (0)

struct Player;
struct Group;
struct ChatHandler;

struct ObjectGuid
{
    using LowType = uint32;
    uint32 low = 0;
    LowType GetCounter() const { return low; }
    bool operator==(ObjectGuid const& other) const { return low == other.low; }
};

struct WorldSession
{
    Player* player = nullptr;
    AccountTypes security = SEC_PLAYER;
    uint32 accountId = 0;
    std::vector<std::string> messages;
    Player* GetPlayer() const { return player; }
    AccountTypes GetSecurity() const { return security; }
    uint32 GetAccountId() const { return accountId; }
};

enum class Account { Normal, Excluded, Bot };

struct Teleport
{
    uint32 map;
    float x, y, z, o;
};

struct Player
{
    uint32 guid = 1;
    std::string name = "Player";
    Account account = Account::Normal;
    bool inWorld = true;
    uint8 level = 60;
    uint8 stage = 0;
    bool amulet = false;
    bool attuned = false;
    bool paidTbc = false;
    bool paidWrath = false;
    bool verifiedRandomBot = false;
    uint32 area = 1519;
    TeamId team = TEAM_ALLIANCE;
    std::map<uint32, ReputationRank> reputation;
    std::set<uint32> achievements;
    Group* group = nullptr;
    WorldSession* session = nullptr;
    Difficulty raidDifficulty = RAID_DIFFICULTY_10MAN_NORMAL;
    std::vector<Teleport> teleports;
    std::vector<Difficulty> difficultyWrites;

    bool IsInWorld() const { return inWorld; }
    WorldSession* GetSession() { return session; }
    std::string const& GetName() const { return name; }
    ObjectGuid GetGUID() const { return {guid}; }
    Group* GetGroup() const { return group; }
    uint8 GetLevel() const { return level; }
    uint32 GetAreaId() const { return area; }
    TeamId GetTeamId(bool /*original*/ = false) const { return team; }
    bool HasAchieved(uint32 id) const { return achievements.count(id) != 0; }
    bool HasItemCount(uint32 item, uint32 count = 1, bool /*inBankAlso*/ = false) const
    {
        return count == 1 && item == ITEM_DRAKEFIRE_AMULET && amulet;
    }
    QuestStatus GetQuestStatus(uint32 quest) const
    {
        if (quest > 66000 && quest <= 66000u + stage)
            return QUEST_STATUS_REWARDED;
        if (quest == NAXX40_ATTUNEMENT_2 && attuned)
            return QUEST_STATUS_REWARDED;
        return QUEST_STATUS_NONE;
    }
    ReputationRank GetReputationRank(uint32 faction) const
    {
        auto const it = reputation.find(faction);
        return it == reputation.end() ? REP_HATED : it->second;
    }
    void SetRaidDifficulty(Difficulty difficulty)
    {
        raidDifficulty = difficulty;
        difficultyWrites.push_back(difficulty);
    }
    bool TeleportTo(uint32 map, float x, float y, float z, float o, uint32 /*options*/ = 0, void* /*target*/ = nullptr)
    {
        teleports.push_back({map, x, y, z, o});
        return true;
    }
};

struct GroupReference
{
    Player* source = nullptr;
    GroupReference* following = nullptr;
    Player* GetSource() { return source; }
    GroupReference* next() { return following; }
};

struct Group
{
    std::vector<GroupReference> references;
    std::vector<Difficulty> difficultyWrites;
    GroupReference* GetFirstMember() { return references.empty() ? nullptr : &references.front(); }
    void SetRaidDifficulty(Difficulty difficulty) { difficultyWrites.push_back(difficulty); }
};

struct ChatHandler
{
    WorldSession* session = nullptr;
    Player* selected = nullptr;
    std::vector<std::string> consoleMessages;

    explicit ChatHandler(WorldSession* s) : session(s) { }
    WorldSession* GetSession() { return session; }
    std::vector<std::string>& sink() { return session ? session->messages : consoleMessages; }
    void SendSysMessage(std::string_view message) { sink().emplace_back(message); }
    template <typename... Args>
    void PSendSysMessage(std::string_view fmt, Args const&... args)
    {
        std::string out;
        format(out, fmt, args...);
        sink().push_back(out);
    }
};

struct PlayerIdentifier
{
    std::string name;
    Player* connected = nullptr;

    std::string const& GetName() const { return name; }
    Player* GetConnectedPlayer() const { return connected; }

    // Core: the selected player, else the session's own player; none from the console without a target.
    static Optional<PlayerIdentifier> FromTargetOrSelf(ChatHandler* handler)
    {
        if (handler->selected)
            return PlayerIdentifier{handler->selected->name, handler->selected};
        if (handler->session && handler->session->player)
            return PlayerIdentifier{handler->session->player->name, handler->session->player};
        return std::nullopt;
    }
};

struct StageWrite
{
    uint32 guid;
    uint8 stage;
};

struct IndividualProgression
{
    using Era = IndividualProgressionExpansionPolicy::Era;

    bool enabled = true;
    int progressionLimit = 0;
    bool paidOn = false;
    bool floorOn = false;
    bool EnableSetRepCommand = false;
    bool LimitedSetRepCommand = true;
    std::string sharedFactionIdsRegex;

    std::vector<StageWrite> stageWrites;
    std::vector<std::pair<uint32, uint32>> phasing, achievementRemovals, reputationShares;
    std::vector<uint32> adjustments;
    std::vector<std::pair<uint32, std::string>> attunements;
    uint32 reputationAccount = 0;

    static IndividualProgression* instance()
    {
        static IndividualProgression ip;
        return &ip;
    }

    uint8 GetPlayerProgressionFromQuests(Player* player) const;
    bool isAttuned(Player* player);
    bool isNormalAccount(Player* player);

    bool isBotAccount(const Player* player) { return player && player->account == Account::Bot; }
    bool isExcludedAccount(Player* player) { return player && player->account == Account::Excluded; }

    // Documented paid rules (the predicates themselves are package #201's coverage): TBC is owned from
    // stage 8 or when paid, Wrath when paid or from stage 14; an unpaid 13 counts as 12. Normal accounts only.
    bool IsPaidExpansionActive() const { return paidOn; }
    uint8 GetEffectiveProgression(Player* p)
    {
        uint8 const raw = GetPlayerProgressionFromQuests(p);
        return paidOn && isNormalAccount(p) && raw == 13 && !p->paidWrath ? 12 : raw;
    }
    bool HasExpansionEntitlement(Player* p, Era era)
    {
        uint8 const raw = GetPlayerProgressionFromQuests(p);
        if (!paidOn || !isNormalAccount(p))
            return true;
        return era == Era::Tbc ? (raw >= 8 || p->paidTbc) : (raw >= 14 || p->paidWrath);
    }
    // Documented F14 floor (default OFF): ON, a verified RandomBot with an earned TBC stage is not lowered below 8.
    bool BlocksF14VerifiedStageFloorDowngrade(Player* p, uint8 requested)
    {
        return floorOn && p->verifiedRandomBot && GetPlayerProgressionFromQuests(p) >= 8 && requested < 8;
    }

    void ForceUpdateProgressionState(Player* p, ProgressionState state)
    {
        stageWrites.push_back({p->guid, static_cast<uint8>(state)});
        p->stage = static_cast<uint8>(state);
    }
    void checkIPPhasing(Player* p, uint32 area) { phasing.emplace_back(p->guid, area); }
    void CheckAdjustments(Player* p) { adjustments.push_back(p->guid); }
    void RemovePlayerAchievement(ObjectGuid::LowType guid, uint32 achievement) { achievementRemovals.emplace_back(guid, achievement); }
    void UpdateGroupAttunement(Player* p, std::string location) { attunements.emplace_back(p->guid, location); }
    void UpdateAccountReputation(uint32 faction, uint32 account, Player* /*player*/)
    {
        reputationShares.emplace_back(faction, account);
    }
};
#define sIndividualProgression IndividualProgression::instance()

#include "ip_functions.inc"

struct Commands
{
#include "commands.inc"
};

namespace
{
int checks = 0;
int failures = 0;

void check(bool ok, std::string const& what)
{
    ++checks;
    if (!ok && ++failures <= 40)
        std::cerr << "FAIL " << what << '\n';
}

IndividualProgression& ip() { return *sIndividualProgression; }

void reset()
{
    IndividualProgression& s = ip();
    s = IndividualProgression();
    logLines.clear();
}

bool hasMessage(std::vector<std::string> const& messages, std::string const& part)
{
    return std::any_of(messages.begin(), messages.end(), [&](std::string const& m) { return m.find(part) != std::string::npos; });
}

bool nothingWritten()
{
    IndividualProgression& s = ip();
    return s.stageWrites.empty() && s.phasing.empty() && s.achievementRemovals.empty() && s.adjustments.empty() &&
        s.attunements.empty() && s.reputationShares.empty();
}

std::string cyan(std::string const& v) { return "|cff00ffff" + v + "|r"; }

// A connected character with its own session.
struct Character
{
    WorldSession session;
    Player player;
    Character(uint32 guid, std::string name, AccountTypes security = SEC_PLAYER)
    {
        player.guid = guid;
        player.name = std::move(name);
        session.security = security;
        session.accountId = 100 + guid;
        session.player = &player;
        player.session = &session;
    }
    Character(Character const&) = delete;
    Character& operator=(Character const&) = delete;
};

Optional<PlayerIdentifier> named(Player& p) { return PlayerIdentifier{p.name, &p}; }
Optional<PlayerIdentifier> offline(std::string const& name) { return PlayerIdentifier{name, nullptr}; }

// ---- .ip get ------------------------------------------------------------------------------------------
void getCases()
{
    for (bool paid : {false, true})
    {
        reset();
        ip().paidOn = paid;
        Character a(1, "Alice");
        Character b(2, "Bob");
        a.player.stage = 13;
        b.player.stage = 7;

        // A player reads their own progression; a selected other player is ignored.
        for (Player* selection : {static_cast<Player*>(nullptr), &b.player})
        {
            a.session.messages.clear();
            ChatHandler h(&a.session);
            h.selected = selection;
            check(Commands::HandleGetIndividualProgressionCommand(&h, std::nullopt), "get self");
            check(hasMessage(a.session.messages, "Progression Level for " + cyan("Alice") + " = " + cyan("13")) &&
                      !hasMessage(a.session.messages, "Bob"), "get self reads only self");
            // Paid ON shows earned 13 / current 12 for an unpaid 13; OFF keeps the single raw line.
            check(a.session.messages.size() == (paid ? 2u : 1u), "get line count paid=" + text(paid));
            if (paid)
                check(a.session.messages[1] == "Earned progression stage: 13 | Current access stage: 12", "get paid access line");
        }
        // A different explicit name is refused; the own name is accepted.
        a.session.messages.clear();
        ChatHandler h(&a.session);
        check(!Commands::HandleGetIndividualProgressionCommand(&h, named(b.player)), "get other name refused");
        check(a.session.messages == std::vector<std::string>{"You can only view your own progression."} &&
                  !hasMessage(a.session.messages, "Bob"), "get other name tells nothing");
        a.session.messages.clear();
        check(Commands::HandleGetIndividualProgressionCommand(&h, named(a.player)), "get own name");
        check(hasMessage(a.session.messages, cyan("Alice")), "get own name reads self");
        a.player.paidWrath = true;
        a.session.messages.clear();
        Commands::HandleGetIndividualProgressionCommand(&h, std::nullopt);
        if (paid)
            check(a.session.messages.size() == 2 && a.session.messages[1] == "Earned progression stage: 13 | Current access stage: 13",
                  "get paid 13 shows current 13");
        a.player.paidWrath = false;

        // A GM views another player by name or selection; the console by name; console without target refuses.
        Character gm(3, "Gamemaster", SEC_GAMEMASTER);
        ChatHandler g(&gm.session);
        g.selected = &b.player;
        check(Commands::HandleGetIndividualProgressionCommand(&g, std::nullopt) &&
                  hasMessage(gm.session.messages, "Progression Level for " + cyan("Bob") + " = " + cyan("7")), "get gm selection");
        gm.session.messages.clear();
        g.selected = nullptr;
        check(Commands::HandleGetIndividualProgressionCommand(&g, named(a.player)) && hasMessage(gm.session.messages, cyan("Alice")),
              "get gm name");
        ChatHandler console(nullptr);
        check(Commands::HandleGetIndividualProgressionCommand(&console, named(b.player)) &&
                  hasMessage(console.consoleMessages, cyan("Bob")), "get console name");
        console.consoleMessages.clear();
        check(!Commands::HandleGetIndividualProgressionCommand(&console, std::nullopt) && !console.consoleMessages.empty(),
              "get console without target refused");
        // An offline or loading character is refused.
        console.consoleMessages.clear();
        check(!Commands::HandleGetIndividualProgressionCommand(&console, offline("Carol")), "get offline refused");
        b.player.inWorld = false;
        check(!Commands::HandleGetIndividualProgressionCommand(&console, named(b.player)), "get loading refused");
        b.player.inWorld = true;
        // A bot target never shows the paid access line.
        b.player.account = Account::Bot;
        console.consoleMessages.clear();
        Commands::HandleGetIndividualProgressionCommand(&console, named(b.player));
        check(console.consoleMessages.size() == 1, "get bot single line");
        check(nothingWritten(), "get writes nothing");
    }
}

// ---- .ip set ------------------------------------------------------------------------------------------
std::map<uint8, uint32> const STAGE_ACHIEVEMENT = {
    {PROGRESSION_MOLTEN_CORE, RAGNAROS_KILL}, {PROGRESSION_ONYXIA, ONYXIA_KILL},
    {PROGRESSION_BLACKWING_LAIR, NEFARIAN_KILL}, {PROGRESSION_AQ, C_THUN_KILL},
    {PROGRESSION_TBC_TIER_1, MALCHEZAAR_KILL}, {PROGRESSION_TBC_TIER_2, KAEL_THAS_KILL},
    {PROGRESSION_TBC_TIER_4, ILLIDAN_KILL}, {PROGRESSION_TBC_TIER_5, KIL_JAEDEN_KILL},
    {PROGRESSION_WOTLK_TIER_1, KEL_THUZAD_KILL}, {PROGRESSION_WOTLK_TIER_3, ANUB_ARAK_KILL},
    {PROGRESSION_WOTLK_TIER_4, LICH_KING_KILL}, {PROGRESSION_WOTLK_TIER_5, HALION_KILL},
};

void setCases()
{
    // Invalid stages are refused with no write.
    for (uint32 bad : {11u, 19u, 255u, 1000u})
    {
        reset();
        Character t(2, "Target");
        t.player.stage = 5;
        ChatHandler console(nullptr);
        check(!Commands::HandleSetIndividualProgressionCommand(&console, named(t.player), bad) &&
                  console.consoleMessages == std::vector<std::string>{"Invalid Progression Level."} && nothingWritten(),
              "set invalid stage " + text(bad));
    }

    // Every valid transition writes exactly the requested stage, re-phases, and takes back the achievements of
    // the stages undone (only those the character has).
    for (uint8 from = 0; from <= 18; ++from)
        for (uint8 to = 0; to <= 18; ++to)
        {
            if (to == 11 || from == 11)
                continue;
            for (bool hasAll : {false, true})
            {
                reset();
                Character t(2, "Target");
                t.player.stage = from;
                t.player.area = 3456;
                if (hasAll)
                    for (auto const& entry : STAGE_ACHIEVEMENT)
                        t.player.achievements.insert(entry.second);
                ChatHandler console(nullptr);
                std::string const what = "set " + text(from) + "->" + text(to) + " hasAll=" + text(hasAll);
                check(Commands::HandleSetIndividualProgressionCommand(&console, named(t.player), to), what + " ok");
                check(ip().stageWrites.size() == 1 && ip().stageWrites[0].guid == 2 && ip().stageWrites[0].stage == to,
                      what + " stage write");
                check(ip().phasing == std::vector<std::pair<uint32, uint32>>{{2u, 3456u}}, what + " phasing");
                std::set<uint32> expected;
                if (hasAll && to < from)
                    for (auto const& entry : STAGE_ACHIEVEMENT)
                        if (entry.first > to && entry.first <= from)
                            expected.insert(entry.second);
                std::set<uint32> removed;
                for (auto const& r : ip().achievementRemovals)
                    check(r.first == 2 && removed.insert(r.second).second, what + " removal once for target");
                check(removed == expected, what + " achievements taken back");
                check(console.consoleMessages.back() ==
                          "Updated Progression Level for " + cyan("Target") + " = " + cyan(text(to)), what + " message");
                check(logLines.empty(), what + " no paid log with paid OFF");
            }
        }

    // A supplied identifier wins over the selected target; missing, offline and loading targets write nothing.
    {
        reset();
        Character gm(1, "Gamemaster", SEC_GAMEMASTER);
        Character selected(2, "Selected");
        Character namedTarget(3, "Named");
        ChatHandler h(&gm.session);
        h.selected = &selected.player;
        check(Commands::HandleSetIndividualProgressionCommand(&h, named(namedTarget.player), 4) &&
                  ip().stageWrites.size() == 1 && ip().stageWrites[0].guid == 3, "set name over selection");
        reset();
        check(Commands::HandleSetIndividualProgressionCommand(&h, std::nullopt, 4) && ip().stageWrites.size() == 1 &&
                  ip().stageWrites[0].guid == 2, "set selection without name");
        reset();
        ChatHandler console(nullptr);
        check(!Commands::HandleSetIndividualProgressionCommand(&console, std::nullopt, 4) && nothingWritten(),
              "set console without target");
        check(!Commands::HandleSetIndividualProgressionCommand(&console, offline("Away"), 4) && nothingWritten() &&
                  hasMessage(console.consoleMessages, cyan("Away")), "set offline target");
        selected.player.inWorld = false;
        check(!Commands::HandleSetIndividualProgressionCommand(&console, named(selected.player), 4) && nothingWritten(),
              "set loading target");
    }

    // F14 stage floor ON: refused before any achievement clean-up or write; OFF (default) nothing is refused.
    for (bool floor : {false, true})
        for (bool verified : {false, true})
            for (uint8 from : {uint8(7), uint8(8), uint8(13)})
                for (uint8 to : {uint8(0), uint8(7), uint8(8), uint8(12)})
                {
                    reset();
                    ip().floorOn = floor;
                    Character t(2, "Bot");
                    t.player.account = Account::Bot;
                    t.player.verifiedRandomBot = verified;
                    t.player.stage = from;
                    for (auto const& entry : STAGE_ACHIEVEMENT)
                        t.player.achievements.insert(entry.second);
                    ChatHandler console(nullptr);
                    bool const blocked = floor && verified && from >= 8 && to < 8;
                    std::string const what = "set floor=" + text(floor) + " verified=" + text(verified) + " " +
                        text(from) + "->" + text(to);
                    check(Commands::HandleSetIndividualProgressionCommand(&console, named(t.player), to) == !blocked, what);
                    if (blocked)
                        check(nothingWritten() && t.player.stage == from && hasMessage(console.consoleMessages, "Refused"),
                              what + " nothing half-applied");
                    else
                        check(ip().stageWrites.size() == 1 && t.player.stage == to, what + " written");
                }

    // Paid ON: a warning and an audit log only when a normal account newly gains TBC or Wrath; no paid flag.
    struct PaidCase
    {
        uint8 from, to;
        bool paidWrath;
        Account account;
        bool warns;
    };
    PaidCase const paid[] = {
        {7, 8, false, Account::Normal, true},      // set 8 after 7: TBC newly opened
        {13, 14, false, Account::Normal, true},    // set 14 after unpaid 13: Wrath newly opened
        {7, 14, false, Account::Normal, true},     // both eras
        {8, 8, false, Account::Normal, false},     // repeated set
        {9, 12, false, Account::Normal, false},    // TBC already owned
        {13, 14, true, Account::Normal, false},    // Wrath already paid
        {8, 7, false, Account::Normal, false},     // revoked, not granted
        {7, 14, false, Account::Bot, false},       // bot account
        {7, 14, false, Account::Excluded, false},  // excluded account
    };
    for (PaidCase const& c : paid)
        for (bool paidOn : {false, true})
        {
            reset();
            ip().paidOn = paidOn;
            Character gm(1, "Gamemaster", SEC_GAMEMASTER);
            Character t(2, "Target");
            t.player.stage = c.from;
            t.player.paidWrath = c.paidWrath;
            t.player.account = c.account;
            ChatHandler h(&gm.session);
            bool const warns = paidOn && c.warns;
            std::string const what = "set paid=" + text(paidOn) + " " + text(c.from) + "->" + text(c.to);
            check(Commands::HandleSetIndividualProgressionCommand(&h, named(t.player), c.to), what);
            check(hasMessage(gm.session.messages, "WARNING: GM progression override granted expansion access without payment") == warns,
                  what + " warning");
            check((logLines.size() == 1) == warns, what + " audit log");
            if (warns)
                check(logLines[0].find("issuer=Gamemaster account=101 target_guid=2 raw=" + text(c.from) + "=>" + text(c.to)) !=
                          std::string::npos && logLines[0].find("paid_marker_unchanged=1") != std::string::npos,
                      what + " audit content");
            check(t.player.paidTbc == false && t.player.paidWrath == c.paidWrath, what + " no paid flag written");
            check(ip().stageWrites.size() == 1, what + " override still applies");
        }
    {
        // The console is named as the issuer.
        reset();
        ip().paidOn = true;
        Character t(2, "Target");
        t.player.stage = 7;
        ChatHandler console(nullptr);
        Commands::HandleSetIndividualProgressionCommand(&console, named(t.player), 8);
        check(logLines.size() == 1 && logLines[0].find("issuer=console account=0") != std::string::npos, "set console audit issuer");
    }
}

// ---- .ip setbot ----------------------------------------------------------------------------------------
void setbotCases()
{
    reset();
    ChatHandler console(nullptr);
    check(!Commands::HandleSetBotIndividualProgressionCommand(&console) && nothingWritten(), "setbot console refused");

    Character leader(1, "Leader", SEC_GAMEMASTER);
    leader.player.stage = 9;
    leader.player.area = 3703;
    ChatHandler h(&leader.session);
    check(!Commands::HandleSetBotIndividualProgressionCommand(&h) && nothingWritten() &&
              hasMessage(leader.session.messages, "group"), "setbot without group refused");
    leader.player.inWorld = false;
    check(!Commands::HandleSetBotIndividualProgressionCommand(&h) && nothingWritten(), "setbot unloaded player refused");
    leader.player.inWorld = true;

    for (bool floor : {false, true})
    {
        reset();
        ip().floorOn = floor;
        Character human(2, "Human");
        human.player.stage = 3;
        Character bot(3, "Bot");
        bot.player.account = Account::Bot;
        bot.player.stage = 0;
        Character floorBot(4, "FloorBot");
        floorBot.player.account = Account::Bot;
        floorBot.player.verifiedRandomBot = true;
        floorBot.player.stage = 9;
        Group group;
        group.references.resize(4);
        Player* members[] = {&leader.player, &human.player, &bot.player, &floorBot.player};
        for (size_t i = 0; i < 4; ++i)
        {
            group.references[i] = {members[i], i + 1 < 4 ? &group.references[i + 1] : nullptr};
            members[i]->group = &group;
        }
        leader.player.stage = 7;  // below the verified RandomBot's earned TBC stage 9
        leader.session.messages.clear();
        check(Commands::HandleSetBotIndividualProgressionCommand(&h), "setbot floor=" + text(floor));
        uint8 const stage = leader.player.stage;
        // Bots take the issuer's earned stage; normal accounts (the issuer, other humans) are untouched.
        check(bot.player.stage == stage && human.player.stage == 3 && leader.player.stage == stage, "setbot bot synced");
        check(std::count(ip().adjustments.begin(), ip().adjustments.end(), 3u) == 1 &&
                  std::count(ip().phasing.begin(), ip().phasing.end(), std::pair<uint32, uint32>{3u, 3703u}) == 1,
              "setbot bot adjusted and phased");
        bool const skipped = floor;  // floor ON, verified RandomBot at 9, issuer at 7
        check((floorBot.player.stage == 9) == skipped, "setbot floor bot floor=" + text(floor));
        check(hasMessage(leader.session.messages, "Updated Progression Level for all RND bots = " + cyan(text(stage))),
              "setbot message");
        check(hasMessage(leader.session.messages, "Skipped 1 verified RandomBot") == skipped, "setbot skip report");
        for (StageWrite const& w : ip().stageWrites)
            check(w.guid == 3 || w.guid == 4, "setbot writes only bots");
    }
}

// ---- .ip tele -------------------------------------------------------------------------------------------
void teleCases()
{
    for (std::string const location : {"naxx", "naxx40", "onyxia", "onyxia40"})
    {
        bool const naxx = location.rfind("naxx", 0) == 0;
        for (Account account : {Account::Normal, Account::Excluded})
            for (uint8 level : {uint8(30), uint8(60), uint8(70), uint8(71), uint8(79)})
                for (uint8 stage : {uint8(0), uint8(7), uint8(12), uint8(13), uint8(17), uint8(18)})
                    for (bool key : {false, true})
                        for (bool grouped : {false, true})
                        {
                            reset();
                            Character gm(1, "Gamemaster", SEC_GAMEMASTER);
                            Character t(2, "Target");
                            t.player.account = account;
                            t.player.level = level;
                            t.player.stage = stage;
                            t.player.amulet = !naxx && key;
                            t.player.attuned = naxx && key;
                            Group group;
                            if (grouped)
                            {
                                group.references.push_back({&t.player, nullptr});
                                t.player.group = &group;
                            }
                            ChatHandler h(&gm.session);
                            bool const eligible = level <= 70 && (stage < 13 || account == Account::Excluded);
                            bool const enters = eligible && key;
                            std::string const what = "tele " + location + " account=" + text(int(account)) + " level=" +
                                text(level) + " stage=" + text(stage) + " key=" + text(key) + " grouped=" + text(grouped);
                            check(Commands::HandleTeleIndividualProgressionCommand(&h, named(t.player), location) == enters, what);
                            check(t.player.teleports.size() == (enters ? 1u : 0u), what + " teleport");
                            if (enters)
                            {
                                Teleport const& tp = t.player.teleports[0];
                                check(naxx ? (tp.map == 533 && tp.x == 3005.51f && tp.y == -3434.64f && tp.z == 304.195f && tp.o == 6.2831f)
                                           : (tp.map == 249 && tp.x == 29.1607f && tp.y == -71.3372f && tp.z == -8.18032f && tp.o == 4.58f),
                                      what + " destination");
                                check(grouped ? (group.difficultyWrites == std::vector<Difficulty>{RAID_DIFFICULTY_10MAN_HEROIC} && t.player.difficultyWrites.empty())
                                              : (t.player.difficultyWrites == std::vector<Difficulty>{RAID_DIFFICULTY_10MAN_HEROIC}),
                                      what + " 40-player difficulty");
                            }
                            else
                                check(t.player.difficultyWrites.empty() && group.difficultyWrites.empty() &&
                                          gm.session.messages.size() == 1, what + " refusal");
                        }
    }
    reset();
    Character gm(1, "Gamemaster", SEC_GAMEMASTER);
    ChatHandler h(&gm.session);
    Character t(2, "Target");
    t.player.amulet = true;
    check(!Commands::HandleTeleIndividualProgressionCommand(&h, named(t.player), "karazhan") && t.player.teleports.empty() &&
              hasMessage(gm.session.messages, "is not a valid teleport location"), "tele invalid location");
    ChatHandler console(nullptr);
    check(!Commands::HandleTeleIndividualProgressionCommand(&console, std::nullopt, "onyxia") && !console.consoleMessages.empty(),
          "tele console without target");
    check(!Commands::HandleTeleIndividualProgressionCommand(&console, offline("Away"), "onyxia"), "tele offline");
    t.player.inWorld = false;
    check(!Commands::HandleTeleIndividualProgressionCommand(&console, named(t.player), "onyxia") && t.player.teleports.empty(),
          "tele loading");
}

// ---- .ip attune -----------------------------------------------------------------------------------------
void attuneCases()
{
    reset();
    ChatHandler console(nullptr);
    check(!Commands::HandleAttuneIndividualProgressionCommand(&console, "onyxia") && nothingWritten(), "attune console");
    Character gm(1, "Gamemaster", SEC_GAMEMASTER);
    ChatHandler h(&gm.session);
    check(!Commands::HandleAttuneIndividualProgressionCommand(&h, "") && nothingWritten(), "attune empty");
    check(!Commands::HandleAttuneIndividualProgressionCommand(&h, "naxx") && nothingWritten() &&
              hasMessage(gm.session.messages, "is not a valid attunement"), "attune invalid");
    gm.player.inWorld = false;
    check(!Commands::HandleAttuneIndividualProgressionCommand(&h, "bt") && nothingWritten(), "attune unloaded");
    gm.player.inWorld = true;
    for (std::string const location : {"onyxia40", "onyxia", "bt", "blacktemple"})
    {
        reset();
        check(Commands::HandleAttuneIndividualProgressionCommand(&h, location) &&
                  ip().attunements == std::vector<std::pair<uint32, std::string>>{{1u, location}}, "attune " + location);
    }
}

// ---- .ip setrep -----------------------------------------------------------------------------------------
struct Faction
{
    uint32 id;
    ReputationRank needed;  // under LimitedSetRepCommand
    int team;               // -1 shared, else TeamId
};

// The lists of cs_individualProgression.cpp, to which the LimitedSetRepCommand comment points.
std::vector<Faction> factions()
{
    std::vector<Faction> out;
    auto add = [&](std::initializer_list<uint32> ids, ReputationRank rank, int team) {
        for (uint32 id : ids)
            out.push_back({id, rank, team});
    };
    add({910, 932, 933, 934, 989, 1011, 1073, 1090, 1098}, REP_HONORED, -1);
    add({59, 529, 609, 935, 942, 967, 990, 1012, 1031, 1091, 1119}, REP_FRIENDLY, -1);
    add({270, 349, 576, 749, 909, 970, 1015, 1038, 1077, 1156}, REP_NEUTRAL, -1);
    add({946, 978, 1037, 1094}, REP_HONORED, TEAM_ALLIANCE);
    add({509, 589, 730, 890}, REP_NEUTRAL, TEAM_ALLIANCE);
    add({941, 947, 1052, 1124}, REP_HONORED, TEAM_HORDE);
    add({510, 729, 889, 922}, REP_NEUTRAL, TEAM_HORDE);
    return out;
}

bool alwaysHonored(uint32 id) { return id == 910 || id == 932 || id == 934; }

// The valid ids named by the sharedFactionIdsRegex comment.
std::set<uint32> const CONF_IDS = {59, 270, 349, 509, 510, 529, 576, 589, 609, 729, 730, 749, 889, 890, 909, 910,
    922, 932, 933, 934, 935, 941, 942, 946, 947, 967, 970, 978, 989, 990, 1011, 1012, 1015, 1031, 1038, 1077,
    1037, 1052, 1073, 1090, 1091, 1094, 1098, 1119, 1124, 1156};

void setrepCases()
{
    reset();
    ChatHandler console(nullptr);
    check(!Commands::HandleSetRepIndividualProgressionCommand(&console) && nothingWritten(), "setrep console");

    Character a(1, "Alice", SEC_GAMEMASTER);
    ChatHandler h(&a.session);
    Group group;
    group.references.push_back({&a.player, nullptr});

    // Disabled (default) refuses before anything else; no group refuses before any reputation call.
    a.player.group = &group;
    check(!Commands::HandleSetRepIndividualProgressionCommand(&h) && nothingWritten() &&
              hasMessage(a.session.messages, "currently disabled"), "setrep disabled");
    ip().EnableSetRepCommand = true;
    a.player.group = nullptr;
    check(!Commands::HandleSetRepIndividualProgressionCommand(&h) && nothingWritten(), "setrep without group");
    a.player.group = &group;
    a.player.inWorld = false;
    check(!Commands::HandleSetRepIndividualProgressionCommand(&h) && nothingWritten(), "setrep unloaded");
    a.player.inWorld = true;

    std::set<uint32> everyId;
    for (TeamId team : {TEAM_ALLIANCE, TEAM_HORDE})
        for (bool limited : {false, true})
            for (int offset : {-1, 0, 2})  // each faction one rank below, at, or above its required rank
            {
                reset();
                ip().EnableSetRepCommand = true;
                ip().LimitedSetRepCommand = limited;
                ip().sharedFactionIdsRegex = "[0-9]+";
                a.player.team = team;
                a.player.reputation.clear();
                for (Faction const& f : factions())
                    a.player.reputation[f.id] = static_cast<ReputationRank>(int(f.needed) + offset);
                check(Commands::HandleSetRepIndividualProgressionCommand(&h), "setrep runs");
                std::set<uint32> expected;
                for (Faction const& f : factions())
                {
                    if (f.team >= 0 && f.team != team)
                        continue;
                    bool const meets = a.player.GetReputationRank(f.id) >= f.needed;
                    bool const honored = a.player.GetReputationRank(f.id) >= REP_HONORED;
                    if ((limited && !meets) || (alwaysHonored(f.id) && !honored))
                        continue;
                    expected.insert(f.id);
                }
                std::set<uint32> got;
                for (auto const& share : ip().reputationShares)
                    check(share.second == 101 && got.insert(share.first).second, "setrep once, own account");
                std::string const what = "setrep team=" + text(int(team)) + " limited=" + text(limited) + " offset=" + text(offset);
                check(got == expected, what);
                everyId.insert(got.begin(), got.end());
            }
    check(everyId == CONF_IDS, "setrep covers exactly the documented faction ids");

    // Only ids matching sharedFactionIdsRegex are shared.
    reset();
    ip().EnableSetRepCommand = true;
    ip().LimitedSetRepCommand = false;
    ip().sharedFactionIdsRegex = "(529|609|946)";
    a.player.team = TEAM_ALLIANCE;
    for (Faction const& f : factions())
        a.player.reputation[f.id] = REP_EXALTED;
    Commands::HandleSetRepIndividualProgressionCommand(&h);
    std::set<uint32> got;
    for (auto const& share : ip().reputationShares)
        got.insert(share.first);
    check(got == std::set<uint32>{529, 609, 946}, "setrep regex filter");
    reset();
    ip().EnableSetRepCommand = true;
    ip().sharedFactionIdsRegex = "";
    Commands::HandleSetRepIndividualProgressionCommand(&h);
    check(ip().reputationShares.empty(), "setrep empty regex shares nothing");
}
}  // namespace

int main()
{
    getCases();
    setCases();
    setbotCases();
    teleCases();
    attuneCases();
    setrepCases();
    std::cerr << "gm command behaviour: checks=" << checks << " failures=" << failures << '\n';
    return failures == 0 ? 0 : 1;
}
