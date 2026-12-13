// Behaviour harness for vanilla Onyxia and Naxxramas entry (package R). tests/test_ip_raid_entry_behaviour.py
// extracts the real code into enums.inc, ip_functions.inc, onyxia_trigger.inc, naxx40_rune.inc and
// teleport_hook.inc. Player, Group, ChatHandler, the account checks, the instance template table and the
// paid stage are stand-ins (paid mode OFF: effective stage = rewarded stage). No server, DB or config.
//
// Expected results below are written from the documented rules, not from the extracted code:
// - conf AllowVanillaRaidAccess: "allows players, at level 80, to enter the vanilla version of Onyxia and
//   Naxxramas. Excluded accounts already get access to these raids at level 80." Default 0.
// - conf RequireNaxxStrathEntrance: when 1, the Stratholme entrance is needed before the EPL crystal (the
//   rune stone); when 0 (default) players enter "as soon as they are attuned and they have reached the
//   correct progression level".
// - upstream cc9216cd: excluded accounts bypass progression rules but still need the raid keys (Drakefire
//   Amulet, Naxxramas attunement), also in the teleport hook so summons cannot bypass them; level 80 access
//   to the vanilla versions is progression 18, an excluded account or AllowVanillaRaidAccess; levels 71-79
//   stay outside both raids; level 80 enters the WotLK versions without vanilla keys; the rune stone checks
//   each member.
// - the hook's own documented rules: 10 Heroic is the 40-player version and its key is checked only when
//   entering the map; GMs and bot accounts are not restricted; IP disabled restricts nothing.
// - ProgressionState: stage 13 opens WotLK, so a level <= 70 normal account at stage 13-17 (the Death Knight
//   start) is past the 40-player versions, while stage 18 has completed everything and may return.
// The five behaviours CS01 recorded as owner decisions pending (docs/IP_RAID_ENTRY_GM_BEHAVIOUR_TESTS.md)
// are deliberately not asserted: excluded accounts at level <= 70 at the trigger/rune stone, bot members at
// the rune stone, and the GM-command items tested in package G.
#include <cstdint>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;

#include "enums.inc"

enum Difficulty : uint8
{
    RAID_DIFFICULTY_10MAN_NORMAL = 0,
    RAID_DIFFICULTY_25MAN_NORMAL = 1,
    RAID_DIFFICULTY_10MAN_HEROIC = 2,
    RAID_DIFFICULTY_25MAN_HEROIC = 3,
};

enum Gender : uint8
{
    GENDER_MALE = 0,
    GENDER_FEMALE = 1,
};

enum QuestStatus : uint8
{
    QUEST_STATUS_NONE = 0,
    QUEST_STATUS_REWARDED = 6,
};

constexpr uint32 MAP_KALIMDOR = 1;
constexpr uint32 MAP_ONYXIAS_LAIR = 249;
constexpr uint32 MAP_OUTLAND = 530;
constexpr uint32 MAP_NAXXRAMAS = 533;
constexpr uint32 MAP_NORTHREND = 571;
constexpr uint32 MAP_ELSEWHERE = 0;

struct Unit;
struct AreaTrigger;
struct GameObject;
struct Player;

enum class Account { Normal, Excluded, Bot };

struct ObjectGuid
{
    uint32 low = 0;
    bool operator==(ObjectGuid const& other) const { return low == other.low; }
};

struct WorldSession
{
    Player* owner = nullptr;
};

struct Teleport
{
    uint32 map;
    float x, y, z, o;
};

struct Group;

struct Player
{
    uint32 guid = 1;
    std::string name = "Player";
    Account account = Account::Normal;
    bool gm = false;
    bool inWorld = true;
    uint8 level = 60;
    uint8 stage = 0;
    bool amulet = false;
    bool attuned = false;
    bool strathFlag = false;
    Difficulty raidDifficulty = RAID_DIFFICULTY_10MAN_NORMAL;
    uint32 map = MAP_ELSEWHERE;
    float position = 0.0f;
    Gender gender = GENDER_FEMALE;
    Group* group = nullptr;
    WorldSession session;
    std::vector<std::string> messages;
    std::vector<Teleport> teleports;
    std::vector<Difficulty> difficultyWrites;

    bool IsInWorld() const { return inWorld; }
    WorldSession* GetSession()
    {
        session.owner = this;
        return &session;
    }
    Group* GetGroup() const { return group; }
    uint8 GetLevel() const { return level; }
    bool IsGameMaster() const { return gm; }
    Difficulty GetDifficulty(bool isRaid) const { return isRaid ? raidDifficulty : RAID_DIFFICULTY_10MAN_NORMAL; }
    void SetRaidDifficulty(Difficulty difficulty)
    {
        raidDifficulty = difficulty;
        difficultyWrites.push_back(difficulty);
    }
    bool HasItemCount(uint32 item, uint32 count = 1, bool /*inBankAlso*/ = false) const
    {
        return count == 1 && item == ITEM_DRAKEFIRE_AMULET && amulet;
    }
    QuestStatus GetQuestStatus(uint32 quest) const
    {
        if (quest > 66000 && quest <= 66000u + stage)
            return QUEST_STATUS_REWARDED;
        if ((quest == NAXX40_ATTUNEMENT_1 && attuned) || (quest == NAXX40_ENTRANCE_FLAG && strathFlag))
            return QUEST_STATUS_REWARDED;
        return QUEST_STATUS_NONE;
    }
    bool TeleportTo(uint32 mapId, float x, float y, float z, float o, uint32 /*options*/ = 0, Unit* /*target*/ = nullptr)
    {
        teleports.push_back({mapId, x, y, z, o});
        return true;
    }
    ObjectGuid GetGUID() const { return {guid}; }
    std::string const& GetName() const { return name; }
    Gender getGender() const { return gender; }
    uint32 GetMapId() const { return map; }
    float GetDistance(Player const* other) const
    {
        float const d = position - other->position;
        return d < 0 ? -d : d;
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
    void SetRaidDifficulty(Difficulty difficulty) { difficultyWrites.push_back(difficulty); }
    GroupReference* GetFirstMember() { return references.empty() ? nullptr : &references.front(); }
};

namespace
{
template <typename T>
std::string text(T const& value)
{
    std::ostringstream out;
    if constexpr (std::is_enum_v<T>)
        out << static_cast<long long>(value);
    else if constexpr (std::is_integral_v<T>)
        out << static_cast<long long>(value);
    else
        out << value;
    return out.str();
}

void format(std::string& out, std::string_view fmt)
{
    out.append(fmt);
}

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
}  // namespace

struct ChatHandler
{
    WorldSession* session;
    explicit ChatHandler(WorldSession* s) : session(s) { }
    template <typename... Args>
    void PSendSysMessage(std::string_view fmt, Args const&... args)
    {
        std::string out;
        format(out, fmt, args...);
        session->owner->messages.push_back(out);
    }
    void SendSysMessage(std::string_view message) { session->owner->messages.emplace_back(message); }
};

struct InstanceTemplate
{
    uint32 Parent;
};

struct ObjectMgr
{
    std::map<uint32, InstanceTemplate> templates{{MAP_ONYXIAS_LAIR, {MAP_KALIMDOR}}, {MAP_NAXXRAMAS, {MAP_NORTHREND}}};
    InstanceTemplate const* GetInstanceTemplate(uint32 map) const
    {
        auto const it = templates.find(map);
        return it == templates.end() ? nullptr : &it->second;
    }
} gObjectMgr;
#define sObjectMgr (&gObjectMgr)

struct IndividualProgression
{
    bool enabled = true;
    bool AllowVanillaRaidAccess = false;
    bool requireNaxxStrath = false;
    int progressionLimit = 0;

    static IndividualProgression* instance()
    {
        static IndividualProgression ip;
        return &ip;
    }

    uint8 GetPlayerProgressionFromQuests(Player* player) const;
    bool hasPassedProgression(Player* player, ProgressionState state) const;
    bool isAttuned(Player* player);
    bool canEnterVanillaRaidAt80(Player* player);
    bool isNormalAccount(Player* player);

    // Account classification reads the auth DB in Core; the stand-ins read the case.
    bool isBotAccount(const Player* player) { return player && player->account == Account::Bot; }
    bool isExcludedAccount(Player* player) { return player && player->account == Account::Excluded; }
    // Paid mode OFF (default): the effective stage is the rewarded stage. Paid ON is package #201's coverage.
    uint8 GetEffectiveProgression(Player* player) { return GetPlayerProgressionFromQuests(player); }
};
#define sIndividualProgression IndividualProgression::instance()

#include "ip_functions.inc"

struct OnyxiaEntrance
{
#include "onyxia_trigger.inc"
};

struct Naxx40Rune
{
#include "naxx40_rune.inc"
};

#include "teleport_hook.inc"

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

enum class Kind { Normal, Excluded, Bot, Gm };
char const* const KIND_NAMES[] = {"normal", "excluded", "bot", "gm"};

struct Case
{
    Kind kind = Kind::Normal;
    uint8 level = 60;
    uint8 stage = 0;
    bool key = false;  // Drakefire Amulet for Onyxia, attunement for Naxxramas
    bool strath = false;
    Difficulty difficulty = RAID_DIFFICULTY_10MAN_HEROIC;
    bool inside = false;
    bool allowVanilla = false;
    bool requireStrath = false;
    bool enabled = true;
};

std::string describe(Case const& c, char const* where)
{
    std::ostringstream out;
    out << where << " kind=" << KIND_NAMES[static_cast<int>(c.kind)] << " level=" << int(c.level)
        << " stage=" << int(c.stage) << " key=" << c.key << " strath=" << c.strath << " diff=" << int(c.difficulty)
        << " inside=" << c.inside << " allowVanilla=" << c.allowVanilla << " requireStrath=" << c.requireStrath
        << " enabled=" << c.enabled;
    return out.str();
}

void configure(Case const& c)
{
    sIndividualProgression->enabled = c.enabled;
    sIndividualProgression->AllowVanillaRaidAccess = c.allowVanilla;
    sIndividualProgression->requireNaxxStrath = c.requireStrath;
    sIndividualProgression->progressionLimit = 0;
}

void apply(Player& p, Case const& c, uint32 raidMap, bool naxx)
{
    p.account = c.kind == Kind::Excluded ? Account::Excluded : c.kind == Kind::Bot ? Account::Bot : Account::Normal;
    p.gm = c.kind == Kind::Gm;
    p.level = c.level;
    p.stage = c.stage;
    p.amulet = !naxx && c.key;
    p.attuned = naxx && c.key;
    p.strathFlag = c.strath;
    p.raidDifficulty = c.difficulty;
    p.map = c.inside ? raidMap : MAP_ELSEWHERE;
}

// ---- documented rules -------------------------------------------------------------------------------
bool normalAccount(Kind k) { return k == Kind::Normal || k == Kind::Gm; }

bool vanillaAt80(Case const& c)  // AllowVanillaRaidAccess, excluded accounts, or progression 18
{
    return c.allowVanilla || !normalAccount(c.kind) || c.stage >= PROGRESSION_WOTLK_TIER_5;
}

bool fortyManStage(uint8 stage)  // stage 13-17 has moved on to WotLK; 18 has finished everything
{
    return stage < PROGRESSION_TBC_TIER_5 || stage >= PROGRESSION_WOTLK_TIER_5;
}

bool expectHook(Case const& c, bool naxx)
{
    if (!c.enabled || c.kind == Kind::Gm || c.kind == Kind::Bot)
        return true;
    bool const vanilla = !c.inside && c.difficulty == RAID_DIFFICULTY_10MAN_HEROIC;
    if (c.level >= 71 && c.level <= 79)
        return false;
    if (c.level == 80)
        return !vanilla || (vanillaAt80(c) && c.key);
    if (c.kind == Kind::Excluded)  // exempt from progression, not from the key
        return !vanilla || c.key;
    if (naxx)
        return c.key && fortyManStage(c.stage);
    return c.level >= 50 && c.key && fortyManStage(c.stage);
}

uint8 const LEVELS[] = {45, 49, 50, 60, 70, 71, 75, 79, 80};
uint8 const STAGES[] = {0, 1, 6, 7, 8, 12, 13, 17, 18};
Difficulty const DIFFICULTIES[] = {RAID_DIFFICULTY_10MAN_HEROIC, RAID_DIFFICULTY_10MAN_NORMAL, RAID_DIFFICULTY_25MAN_NORMAL};

template <typename F>
void each(F&& f)
{
    for (Kind kind : {Kind::Normal, Kind::Excluded, Kind::Bot, Kind::Gm})
        for (uint8 level : LEVELS)
            for (uint8 stage : STAGES)
                for (bool key : {false, true})
                    for (Difficulty difficulty : DIFFICULTIES)
                        for (bool allowVanilla : {false, true})
                        {
                            Case c;
                            c.kind = kind;
                            c.level = level;
                            c.stage = stage;
                            c.key = key;
                            c.difficulty = difficulty;
                            c.allowVanilla = allowVanilla;
                            f(c);
                        }
}

// ---- teleport hook (summons, GM teleports, area triggers and portals all pass through it) -----------
void hookCases()
{
    each([](Case c) {
        for (bool naxx : {false, true})
            for (bool strath : {false, true})
                for (bool requireStrath : {false, true})
                {
                    c.strath = strath;
                    c.requireStrath = requireStrath;
                    configure(c);
                    Player p;
                    apply(p, c, naxx ? MAP_NAXXRAMAS : MAP_ONYXIAS_LAIR, naxx);
                    bool const got = BeforeTeleport(&p, naxx ? MAP_NAXXRAMAS : MAP_ONYXIAS_LAIR);
                    check(got == expectHook(c, naxx), describe(c, naxx ? "hook naxx" : "hook onyxia"));
                    check(p.teleports.empty() && p.difficultyWrites.empty(), describe(c, "hook writes nothing"));
                }
    });

    // Already inside the raid: the key is checked only when entering the map.
    for (bool naxx : {false, true})
        for (Kind kind : {Kind::Normal, Kind::Excluded})
            for (uint8 stage : {uint8(0), uint8(17), uint8(18)})
            {
                Case c;
                c.kind = kind;
                c.level = 80;
                c.stage = stage;
                c.inside = true;
                configure(c);
                Player p;
                apply(p, c, naxx ? MAP_NAXXRAMAS : MAP_ONYXIAS_LAIR, naxx);
                check(BeforeTeleport(&p, naxx ? MAP_NAXXRAMAS : MAP_ONYXIAS_LAIR), describe(c, "hook inside map"));
            }

    // IP disabled restricts nothing.
    each([](Case c) {
        c.enabled = false;
        for (bool naxx : {false, true})
        {
            configure(c);
            Player p;
            apply(p, c, naxx ? MAP_NAXXRAMAS : MAP_ONYXIAS_LAIR, naxx);
            check(BeforeTeleport(&p, naxx ? MAP_NAXXRAMAS : MAP_ONYXIAS_LAIR), describe(c, "hook disabled"));
        }
    });

    // Level 80 refusals of the vanilla version say why.
    Case c;
    c.level = 80;
    c.stage = 17;
    c.key = true;
    configure(c);
    for (bool naxx : {false, true})
    {
        Player p;
        apply(p, c, naxx ? MAP_NAXXRAMAS : MAP_ONYXIAS_LAIR, naxx);
        check(!BeforeTeleport(&p, naxx ? MAP_NAXXRAMAS : MAP_ONYXIAS_LAIR) && p.messages.size() == 1 &&
                  p.messages[0].find("progression 18 or vanilla raid access") != std::string::npos,
              describe(c, "hook level 80 refusal message"));
    }
}

// ---- Onyxia entrance trigger -------------------------------------------------------------------------
bool triggerPlayerAllowedAtOrBelow70(Case const& c)  // normal account
{
    return c.level >= 50 && c.key && fortyManStage(c.stage);
}

void triggerCases()
{
    OnyxiaEntrance trigger;
    each([&](Case c) {
        if (c.kind == Kind::Bot)
            return;
        if (c.level <= 70 && c.kind != Kind::Normal)
            return;  // excluded accounts at <= 70: owner decision pending; GM self-check is not documented
        if (c.level < 50 && c.stage >= PROGRESSION_WOTLK_TIER_5)
            return;  // a stage 18 character below level 50 is not an ordinary state
        configure(c);
        Player p;
        apply(p, c, MAP_ONYXIAS_LAIR, false);
        Difficulty const before = p.raidDifficulty;
        bool const ret = trigger.OnTrigger(&p, nullptr);
        std::string const what = describe(c, "onyxia trigger");

        if (c.level == 80)
        {
            bool const gate = c.difficulty == RAID_DIFFICULTY_10MAN_HEROIC && c.kind != Kind::Gm;
            bool const enters = !gate || (vanillaAt80(c) && c.key);
            check(ret, what + " handled");
            check(enters == (p.teleports.size() == 1), what + " teleport");
            if (enters)
                check(p.teleports[0].map == MAP_ONYXIAS_LAIR, what + " teleport map");
            else
                check(p.messages.size() == 1, what + " refusal message");
            check(p.difficultyWrites.empty(), what + " keeps difficulty");
        }
        else if (c.level >= 71)
        {
            check(!ret && p.teleports.empty() && p.difficultyWrites.empty(), what + " 71-79 untouched");
            check(p.messages.size() == 1 && p.messages[0].find("level 80") != std::string::npos, what + " 71-79 message");
        }
        else
        {
            // <= 70: an allowed player is switched to the 40-player version; Core then teleports (hook applies).
            bool const allowed = triggerPlayerAllowedAtOrBelow70(c);
            check(!ret && p.teleports.empty(), what + " leaves teleport to Core");
            check(allowed == (p.raidDifficulty == RAID_DIFFICULTY_10MAN_HEROIC && p.difficultyWrites.size() == 1),
                  what + " vanilla difficulty");
            if (!allowed)
                check(p.raidDifficulty == before && !p.messages.empty(), what + " refusal");
        }
    });

    // Group at <= 70: the group and every member switch to the 40-player version; each member is told.
    for (uint8 memberStage : {uint8(0), uint8(7), uint8(13), uint8(18)})
        for (bool memberKey : {false, true})
            for (uint8 memberLevel : {uint8(45), uint8(60)})
                for (bool memberGm : {false, true})
                {
                    if (memberLevel < 50 && memberStage >= PROGRESSION_WOTLK_TIER_5)
                        continue;  // not an ordinary state, as above
                    Case c;
                    c.level = 60;
                    c.stage = 7;
                    c.key = true;
                    configure(c);
                    Player leader;
                    apply(leader, c, MAP_ONYXIAS_LAIR, false);
                    Player member;
                    member.guid = 2;
                    member.name = "Member";
                    member.level = memberLevel;
                    member.stage = memberStage;
                    member.amulet = memberKey;
                    member.gm = memberGm;
                    Group group;
                    group.references.resize(2);
                    group.references[0] = {&leader, &group.references[1]};
                    group.references[1] = {&member, nullptr};
                    leader.group = member.group = &group;
                    trigger.OnTrigger(&leader, nullptr);
                    bool const memberAllowed = memberGm ||
                        (memberLevel >= 50 && memberKey && fortyManStage(memberStage));
                    std::string const what = "onyxia trigger group member level=" + text(memberLevel) +
                        " stage=" + text(memberStage) + " key=" + text(memberKey) + " gm=" + text(memberGm);
                    check(group.difficultyWrites == std::vector<Difficulty>{RAID_DIFFICULTY_10MAN_HEROIC}, what + " group");
                    check(member.raidDifficulty == RAID_DIFFICULTY_10MAN_HEROIC, what + " member difficulty");
                    bool toldAllowed = false;
                    for (std::string const& m : leader.messages)
                        toldAllowed |= m.find("Member") != std::string::npos && m.find("is allowed to enter") != std::string::npos;
                    check(toldAllowed == memberAllowed, what + " allowed message");
                    check(member.teleports.empty() && leader.teleports.empty(), what + " no direct teleport");
                }
}

// ---- Naxxramas 40 rune stone ---------------------------------------------------------------------------
bool runeBracket(Case const& c) { return c.level <= 70 || (c.level == 80 && vanillaAt80(c)); }

bool runeAllowed(Case const& c)
{
    if (!runeBracket(c))
        return false;
    if (c.kind == Kind::Gm)
        return true;
    return (c.level == 80 || fortyManStage(c.stage)) && (!c.requireStrath || c.strath) && c.key;
}

void runeCases()
{
    Naxx40Rune rune;
    each([&](Case c) {
        if (c.kind == Kind::Bot || (c.level <= 70 && c.kind == Kind::Excluded))
            return;  // bots and excluded accounts at <= 70: owner decisions pending
        if (c.kind == Kind::Gm && !runeBracket(c))
            return;  // a GM outside the level bracket: not documented, see the doc
        for (bool strath : {false, true})
            for (bool requireStrath : {false, true})
            {
                c.strath = strath;
                c.requireStrath = requireStrath;
                configure(c);
                Player p;
                apply(p, c, MAP_NAXXRAMAS, true);
                Difficulty const before = p.raidDifficulty;
                bool const ret = rune.OnGossipHello(&p, nullptr);
                bool const allowed = runeAllowed(c);
                std::string const what = describe(c, "naxx rune stone");
                check(ret == allowed, what + " result");
                check(allowed == (p.teleports.size() == 1), what + " teleport");
                if (allowed)
                    check(p.teleports[0].map == MAP_NAXXRAMAS && p.raidDifficulty == RAID_DIFFICULTY_10MAN_HEROIC,
                          what + " enters the 40-player version");
                else
                    check(p.raidDifficulty == before && !p.messages.empty(), what + " refusal");
            }
    });

    // Each member is checked; allowed members within 30 yd and outside Naxxramas are brought along.
    for (uint8 level : {uint8(60), uint8(75), uint8(80)})
        for (uint8 stage : {uint8(7), uint8(13), uint8(18)})
            for (bool key : {false, true})
                for (Kind kind : {Kind::Normal, Kind::Excluded, Kind::Gm})
                    for (bool near : {false, true})
                        for (bool inside : {false, true})
                        {
                            if (kind == Kind::Excluded && level <= 70)
                                continue;
                            if (kind == Kind::Gm && level > 70)
                                continue;  // a GM member outside the level bracket: not documented, see the doc
                            Case leaderCase;
                            leaderCase.level = 60;
                            leaderCase.stage = 7;
                            leaderCase.key = true;
                            configure(leaderCase);
                            Player leader;
                            apply(leader, leaderCase, MAP_NAXXRAMAS, true);
                            Case m;
                            m.kind = kind;
                            m.level = level;
                            m.stage = stage;
                            m.key = key;
                            m.difficulty = RAID_DIFFICULTY_10MAN_NORMAL;
                            Player member;
                            apply(member, m, MAP_NAXXRAMAS, true);
                            member.guid = 2;
                            member.name = "Member";
                            member.position = near ? 25.0f : 35.0f;
                            member.map = inside ? MAP_NAXXRAMAS : MAP_ELSEWHERE;
                            Group group;
                            group.references.resize(2);
                            group.references[0] = {&leader, &group.references[1]};
                            group.references[1] = {&member, nullptr};
                            leader.group = member.group = &group;
                            check(rune.OnGossipHello(&leader, nullptr), "rune stone leader enters");
                            bool const allowed = runeAllowed(m);
                            std::string const what = describe(m, "naxx rune stone member") + " near=" + text(near) +
                                " inside=" + text(inside);
                            check(allowed == (member.raidDifficulty == RAID_DIFFICULTY_10MAN_HEROIC), what + " difficulty");
                            check((allowed && near && !inside) == (member.teleports.size() == 1), what + " brought along");
                            check(group.difficultyWrites == std::vector<Difficulty>{RAID_DIFFICULTY_10MAN_HEROIC},
                                  what + " group difficulty");
                        }
}
}  // namespace

int main()
{
    hookCases();
    triggerCases();
    runeCases();
    std::cerr << "raid entry behaviour: checks=" << checks << " failures=" << failures << '\n';
    return failures == 0 ? 0 : 1;
}
