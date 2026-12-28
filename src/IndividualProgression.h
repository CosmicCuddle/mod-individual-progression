#ifndef AZEROTHCORE_INDIVIDUALPROGRESSION_H
#define AZEROTHCORE_INDIVIDUALPROGRESSION_H

#include "ScriptMgr.h"
#include "Player.h"
#include "Config.h"
#include "Chat.h"
#include "ScriptedCreature.h"
#include "GameObjectAI.h"
#include "MapMgr.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Group.h"
#include "Pet.h"
#include "DBCEnums.h"
#include "QuestDef.h"
#include "GameObject.h"
#include "AreaDefines.h"
#include "IWorld.h"
#include "IndividualProgressionExpansionPolicy.h"
#include "IndividualProgressionReceiptPolicy.h"
#include "IndividualProgressionExpansionPurchasePreparation.h"

namespace Acore::CharacterWriteOrdering
{
    class SessionLeases;
    class ManagedCharacterCoordinator;
    struct DurableCharacterFence;
}
#if defined(COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION) && COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION >= 4 && __has_include("ManagedCharacterCoordinator.h") && defined(COSMIC_MANAGED_SESSION_ATTACHMENT_API_VERSION) && COSMIC_MANAGED_SESSION_ATTACHMENT_API_VERSION >= 1
#define COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION 1
#endif

// Lets dependent modules (e.g. Character Services) detect the paid expansion
// API at compile time and keep building against an IP without it.
#define COSMIC_IP_PAID_EXPANSION_API_VERSION 1
#include <atomic>
#include <memory>

namespace IndividualProgressionForwardOffer { class Display; }
namespace IndividualProgressionManagedPurchase { struct Plan; }
#include <mutex>
#include <regex>
#include <shared_mutex>
#include <unordered_map>

typedef std::unordered_map<uint32, uint32> questXpMapType;

enum ProgressionBossIDs
{
    RAGNAROS             = 11502,
    ONYXIA               = 10184,
    ONYXIA_40            = 301000,
    NEFARIAN             = 11583,
    CTHUN                = 15727,
    KELTHUZAD            = 15990,
    KELTHUZAD_40         = 351019,
    MALCHEZAAR           = 15690,
    KAELTHAS             = 19622,
    ILLIDAN              = 22917,
    ZULJIN               = 23863,
    KILJAEDEN            = 25315,
    YOGGSARON            = 33288,
    ANUBARAK             = 34564,
    LICH_KING            = 36597,
    HALION               = 39863,
    RHAHK_ZOR            = 644,
    SNEED                = 643,
    GILNID               = 1763
};

enum BuffSpells
{
    HP_AURA_SPELL        = 89501,
    ABSORB_SPELL         = 89505,
    RANGED_HASTE_SPELL   = 89507,
    SPELL_RUNE_TAP       = 48982,
    SPELL_LIFE_STEAL     = 20004,
    SPELL_CANNIBALISE    = 20578,
    IPP_PHASE            = 89509,
    IPP_PHASE_II         = 89511,
    IPP_PHASE_III        = 89513,
    IPP_PHASE_IV         = 89515,
    IPP_PHASE_V          = 89517,
    IPP_PHASE_VI         = 89519	
};

enum ProgressionQuestIDs
{
    QUEST_TROLL_NECKLACE      = 2881,
    QUEST_MORROWGRAIN         = 3803,
    QUEST_DEADWOOD            = 6221,
    QUEST_WINTERFALL          = 6241,
    QUEST_THE_ANCIENT_LEAF    = 7632,
    MIGHT_OF_KALIMDOR         = 8742,
    BANG_A_GONG               = 8743,
    INTO_THE_BREACH           = 10259,
    VIALS_OF_ETERNITY         = 10445,
    TRIAL_MAGTHERIDON         = 10888,
    CUDGEL_OF_KARDESH         = 10901,
    BATTLE_UNDERCITY_HORDE    = 13267,
    BATTLE_UNDERCITY_ALLIANCE = 13377,
    SIMPLY_BANG_A_GONG        = 108743,
    CHAOS_AND_DESTRUCTION     = 108744
};

enum WarEffortQuestIDs
{
    // alliance
    QUEST_COPPER_BARS_A           = 8492,
    QUEST_IRON_BARS               = 8494,
    QUEST_THORIUM_BARS            = 8499,
    QUEST_STRANGLEKELP            = 8503,
    QUEST_PURPLE_LOTUS_A          = 8505,
    QUEST_ARTHAS_TEARS            = 8509,
    QUEST_LIGHT_LEATHER           = 8511,
    QUEST_MEDIUM_LEATHER          = 8513,
    QUEST_THICK_LEATHER_A         = 8515,
    QUEST_LINEN_BANDAGES          = 8517,
    QUEST_SILK_BANDAGES           = 8520,
    QUEST_RUNECLOTH_BANDAGES_A    = 8522,
    QUEST_RAINBOW_FIN             = 8524,
    QUEST_ROAST_RAPTOR            = 8526,
    QUEST_SPOTTED_YELLOWTAIL_A    = 8528,
    // horde
    QUEST_COPPER_BARS_H           = 8532,
    QUEST_TIN_BARS                = 8542,
    QUEST_MITHRIL_BARS            = 8545,
	QUEST_PEACEBLOOM              = 8549,
    QUEST_FIREBLOOM               = 8580,
    QUEST_PURPLE_LOTUS_H          = 8582,
    QUEST_HEAVY_LEATHER           = 8588,
    QUEST_THICK_LEATHER_H         = 8590,
    QUEST_RUGGED_LEATHER          = 8600,
    QUEST_WOOL_BANDAGES           = 8604,
    QUEST_MAGEWEAVE_BANDAGES      = 8607,
    QUEST_RUNECLOTH_BANDAGES_H    = 8609,
    QUEST_LEAN_WOLF_STEAK         = 8611,
    QUEST_SPOTTED_YELLOWTAIL_H    = 8613,
    QUEST_BAKED_SALMON            = 8615
};

enum ProgressionAchievements
{
    KEL_THUZAD_40_KILL   = 533,
    KEL_THUZAD_KILL      = 575, // WotLK
    ONYXIA_KILL          = 684,
    NEFARIAN_KILL        = 685,
    RAGNAROS_KILL        = 686,
    C_THUN_KILL          = 687,
    MALCHEZAAR_KILL      = 690,
    ZUL_JIN_KILL         = 691,
    KAEL_THAS_KILL       = 696,
    ILLIDAN_KILL         = 697,
    KIL_JAEDEN_KILL      = 698,
    ANUB_ARAK_KILL       = 3916,
    LICH_KING_KILL       = 4597,
    HALION_KILL          = 4815
};

enum ProgressionAreas
{
    AREA_THE_DARK_PORTAL                 = 72,
    AREA_RUINS_OF_LORDAERON_B            = 153,
    AREA_DREADMAUL_ROCK                  = 249,
    AREA_RUINS_OF_THAURISSAN             = 250,
    AREA_BLACKROCK_MOUNTAIN              = 254,
    AREA_SERADANE                        = 356,
    AREA_BOUGH_SHADOW                    = 438,
    AREA_GROVE_OF_THE_ANCIENTS           = 448,
    AREA_WILDBEND_RIVER                  = 454,
    AREA_TWILIGHT_GROVE                  = 856,
    AREA_PURGATION_ISLE                  = 896,
    AREA_GADGETZAN                       = 976,
    AREA_DREAM_BOUGH                     = 1111,
    AREA_JADEMIR_LAKE                    = 1112,
    AREA_THE_SHATTERED_STRAND            = 1228,
    AREA_SOUTHRIDGE_BEACH                = 1231,
    AREA_HALDARR_ENCAMPMENT              = 1236,
    AREA_DREADMAUL_HOLD                  = 1437,
    AREA_DREADMAUL_POST                  = 1439,
    AREA_SERPENTS_COIL                   = 1440,
    AREA_VALLEY_OF_HEROES                = 1611,
    AREA_IRONTREE_WOOD                   = 1767,
    AREA_BROKEN_PILLAR                   = 1938,
    AREA_ABYSSAL_SANDS                   = 1939,
    AREA_TWILIGHT_VALE                   = 2077,
    AREA_FROSTSABER_ROCK                 = 2241,
    AREA_TIMBERMAW_POST                  = 2243,
    AREA_MAZTHORIL                       = 2245,
    AREA_ICE_THISTLE_HILLS               = 2247,
    AREA_THE_MARRIS_STEAD                = 2260,
    AREA_CORINS_CROSSING                 = 2264,
    AREA_LIGHTS_HOPE                     = 2268,
    AREA_FOREST_SONG                     = 2358,
    AREA_DRACO_DAR                       = 2421,
    AREA_RISE_OF_THE_DEFILER             = 2517,
    AREA_PESTILENT_SCAR                  = 2622,
    AREA_SCARAB_WALL                     = 2737,
    AREA_SCARAB_DAIS                     = 2741,
    AREA_HIVE_ASHI                       = 2742,
    AREA_HIVE_ZORA                       = 2743,
    AREA_HIVE_REGAL                      = 2744,
    AREA_VEILED_SEA                      = 3479,
	AREA_AMMEN_VALE                      = 3526,
    AREA_THRONE_OF_KILJAEDEN             = 3547,
    AREA_TERRACE_OF_LIGHT                = 3897,
    AREA_ARGENT_SUNREAVER_PAVILION       = 4666,
    AREA_ARGENT_SILVER_COVENANT_PAVILION = 4667,
    AREA_ARGENT_PAVILION                 = 4674
};

enum DungeonKeys
{
    ITEM_DRAKEFIRE_AMULET                = 16309,
    ITEM_TEMPEST_KEY                     = 31704,
    ITEM_MEDALLION_OF_KARABOR            = 32649,
    ITEM_BLESSED_MEDALLION_OF_KARABOR    = 32757
};

enum ShatteredSunOffensive
{
    FACTION_SHATTERED_SUN                = 1077,
    AREA_SILVERMOONS_PRIDE               = 4083,
    AREA_SHATTERED_SUN_STAGING           = 4085,
    AREA_SUNS_REACH_SANCTUM              = 4086,
    AREA_SUNS_REACH_HARBOR               = 4087,
    AREA_SUNS_REACH_ARMORY               = 4088,
    AREA_DAWNSTAR_VILLAGE                = 4089,
    AREA_THE_DAWNING_SQUARE              = 4090,
    AREA_SUNWELL_PLATEAU_B               = 4094,
    QUEST_SANCTUM_WARDS                  = 11496,
    QUEST_MANA_CELLS                     = 11513,
    QUEST_DISCOVERING_ROOTS              = 11520,
    QUEST_ERRATIC_BEHAVIOR               = 11524,
    QUEST_MISSING_MAGISTRIX              = 11526,
    QUEST_DISTRACTION_DEAD_SCAR          = 11532,
    QUEST_MAKING_READY                   = 11535,
    QUEST_BATTLE_FOR_ARMORY              = 11538,
    QUEST_TAKING_THE_HARBOR              = 11539,
    QUEST_INTERCEPT_REINFORCEMENTS       = 11542,
    QUEST_ATAMAL_ARMAMENTS               = 11544,
    QUEST_CHARITABLE_DONATION            = 11545,
    SONG_OF_VICTORY                      = 46302
};

enum ProgressionState : uint8         // Progression stands for what has been completed
{
    PROGRESSION_START           = 0,
    PROGRESSION_MOLTEN_CORE     = 1,
    PROGRESSION_ONYXIA          = 2,  // BWL available
    PROGRESSION_BLACKWING_LAIR  = 3,  // ZG, AQ War effort, AQ quest line
    PROGRESSION_PRE_AQ          = 4,  // AQ gates open, raids available, AQ outdoors war
    PROGRESSION_AQ_WAR          = 5,  // AQ gates open, raids, Field Duty quests and all Cenarion Hold npcs available
    PROGRESSION_AQ              = 6,  // Naxx40 and Scourge Invasion
    PROGRESSION_NAXX40          = 7,  // Into the Breach
    PROGRESSION_PRE_TBC         = 8,  // Karazhan, Gruul's Lair, Magtheridon's Lair
    PROGRESSION_TBC_TIER_1      = 9,  // Serpentshrine Cavern, Tempest Keep
    PROGRESSION_TBC_TIER_2      = 10, // Hyjal Summit and Black Temple
//  PROGRESSION_TBC_TIER_3      = 11, // Zul'Aman
    PROGRESSION_TBC_TIER_4      = 12, // Sunwell Plateau
    PROGRESSION_TBC_TIER_5      = 13, // WotLK Naxx, EoE, OS
    PROGRESSION_WOTLK_TIER_1    = 14, // Ulduar
    PROGRESSION_WOTLK_TIER_2    = 15, // TotC
    PROGRESSION_WOTLK_TIER_3    = 16, // ICC
    PROGRESSION_WOTLK_TIER_4    = 17, // Ruby Sanctum
    PROGRESSION_WOTLK_TIER_5    = 18
};

enum RandomDungeonIds : uint16
{
    // Values from LFGDungeons.dbc
    RDF_CLASSIC                       = 258,
    RDF_THE_BURNING_CRUSADE           = 259,
    RDF_THE_BURNING_CRUSADE_HEROIC    = 260,
    RDF_WRATH_OF_THE_LICH_KING        = 261,
    RDF_WRATH_OF_THE_LICH_KING_HEROIC = 262
};

struct IppPvPTitles
{
    uint32 RequiredKills;
    uint32 TitleId;
};

struct IppPvPTitleData
{
    uint32 TitleId[2];
};

struct IppPvPAchievementData
{
    uint32 AchievementId[2];
};

enum IppRanks
{                             //    A                           H
    RANK_ONE            = 0,  // Private                 &    Scout
    RANK_TWO            = 1,  // Corporal                &    Grunt
    RANK_THREE          = 2,  // Sergeant                &    Sergeant
    RANK_FOUR           = 3,  // Master Sergeant         &    Senior Sergeant
    RANK_FIVE           = 4,  // Sergeant Major          &    First Sergeant
    RANK_SIX            = 5,  // Knight                  &    Stone Guard
    RANK_SEVEN          = 6,  // Knight Lieutenant       &    Blood Guard
    RANK_EIGHT          = 7,  // Knight Captain          &    Legionnaire
    RANK_NINE           = 8,  // Knight Champion         &    Centurion
    RANK_TEN            = 9,  // Lieutenant Commander    &    Champion
    RANK_ELEVEN         = 10, // Commander               &    Lieutenant General
    RANK_TWELVE         = 11, // Marshal                 &    General
    RANK_THIRTEEN       = 12, // Field Marshal           &    Warlord
    RANK_FOURTEEN       = 13  // Grand Marshal           &    High Warlord
};

// Number of Vanilla PvP ranks, and the size of the TitleData table below.
constexpr uint8 IPP_PVP_RANK_COUNT = 14;

// Hidden quests IPP_PVP_QUEST_BASE + rank + 1 (66101 - 66114) record which ranks a player has
// reached, so the `conditions` table can gate ranked PvP gear without a script.
constexpr uint32 IPP_PVP_QUEST_BASE = 66100;

enum PvPAchievements
{
    // Alliance
    ACHIEVEMENT_PRIVATE                  = 442,
    ACHIEVEMENT_CORPORAL                 = 470,
    ACHIEVEMENT_SERGEANT                 = 471,
    ACHIEVEMENT_MASTER_SERGEANT          = 441,
    ACHIEVEMENT_SERGEANT_MAJOR           = 440,
    ACHIEVEMENT_KNIGHT                   = 439,
    ACHIEVEMENT_KNIGHT_LIEUTENANT        = 472,
    ACHIEVEMENT_KNIGHT_CAPTAIN           = 438,
    ACHIEVEMENT_KNIGHT_CHAMPION          = 437,
    ACHIEVEMENT_LIEUTENANT_COMMANDER     = 436,
    ACHIEVEMENT_COMMANDER                = 435,
    ACHIEVEMENT_MARSHAL                  = 473,
    ACHIEVEMENT_FIELD_MARSHAL            = 434,
    ACHIEVEMENT_GRAND_MARSHAL            = 433,

    // Horde
    ACHIEVEMENT_SCOUT                    = 454,
    ACHIEVEMENT_GRUNT                    = 468,
    ACHIEVEMENT_SERGEANT_H               = 453,
    ACHIEVEMENT_SENIOR_SERGEANT          = 450,
    ACHIEVEMENT_FIRST_SERGEANT           = 452,
    ACHIEVEMENT_STONE_GUARD              = 451,
    ACHIEVEMENT_BLOOD_GUARD              = 449,
    ACHIEVEMENT_LEGIONNAIRE              = 469,
    ACHIEVEMENT_CENTURION                = 448,
    ACHIEVEMENT_CHAMPION                 = 447,
    ACHIEVEMENT_LIEUTENANT_GENERAL       = 444,
    ACHIEVEMENT_GENERAL                  = 446,
    ACHIEVEMENT_WARLORD                  = 445,
    ACHIEVEMENT_HIGH_WARLORD             = 443
};

enum IppTitles
{
    // Alliance
    PRIVATE                  = 1,
    CORPORAL                 = 2,
    SERGEANT                 = 3,
    MASTER_SERGEANT          = 4,
    SERGEANT_MAJOR           = 5,
    KNIGHT                   = 6,
    KNIGHT_LIEUTENANT        = 7,
    KNIGHT_CAPTAIN           = 8,
    KNIGHT_CHAMPION          = 9,
    LIEUTENANT_COMMANDER     = 10,
    COMMANDER                = 11,
    MARSHAL                  = 12,
    FIELD_MARSHAL            = 13,
    GRAND_MARSHAL            = 14,

    // Horde
    SCOUT                    = 15,
    GRUNT                    = 16,
    SERGEANT_H               = 17,
    SENIOR_SERGEANT          = 18,
    FIRST_SERGEANT           = 19,
    STONE_GUARD              = 20,
    BLOOD_GUARD              = 21,
    LEGIONNAIRE              = 22,
    CENTURION                = 23,
    CHAMPION                 = 24,
    LIEUTENANT_GENERAL       = 25,
    GENERAL                  = 26,
    WARLORD                  = 27,
    HIGH_WARLORD             = 28
};

IppPvPTitleData const TitleData[IPP_PVP_RANK_COUNT] =
{
    { PRIVATE,              SCOUT              },
    { CORPORAL,             GRUNT              },
    { SERGEANT,             SERGEANT_H         },
    { MASTER_SERGEANT,      SENIOR_SERGEANT    },
    { SERGEANT_MAJOR,       FIRST_SERGEANT     },
    { KNIGHT,               STONE_GUARD        },
    { KNIGHT_LIEUTENANT,    BLOOD_GUARD        },
    { KNIGHT_CAPTAIN,       LEGIONNAIRE        },
    { KNIGHT_CHAMPION,      CENTURION          },
    { LIEUTENANT_COMMANDER, CHAMPION           },
    { COMMANDER,            LIEUTENANT_GENERAL },
    { MARSHAL,              GENERAL            },
    { FIELD_MARSHAL,        WARLORD            },
    { GRAND_MARSHAL,        HIGH_WARLORD       }
};

// The achievement each rank grants, used to spot the ones a character is missing.
IppPvPAchievementData const AchievementData[IPP_PVP_RANK_COUNT] =
{
    { ACHIEVEMENT_PRIVATE,              ACHIEVEMENT_SCOUT              },
    { ACHIEVEMENT_CORPORAL,             ACHIEVEMENT_GRUNT              },
    { ACHIEVEMENT_SERGEANT,             ACHIEVEMENT_SERGEANT_H         },
    { ACHIEVEMENT_MASTER_SERGEANT,      ACHIEVEMENT_SENIOR_SERGEANT    },
    { ACHIEVEMENT_SERGEANT_MAJOR,       ACHIEVEMENT_FIRST_SERGEANT     },
    { ACHIEVEMENT_KNIGHT,               ACHIEVEMENT_STONE_GUARD        },
    { ACHIEVEMENT_KNIGHT_LIEUTENANT,    ACHIEVEMENT_BLOOD_GUARD        },
    { ACHIEVEMENT_KNIGHT_CAPTAIN,       ACHIEVEMENT_LEGIONNAIRE        },
    { ACHIEVEMENT_KNIGHT_CHAMPION,      ACHIEVEMENT_CENTURION          },
    { ACHIEVEMENT_LIEUTENANT_COMMANDER, ACHIEVEMENT_CHAMPION           },
    { ACHIEVEMENT_COMMANDER,            ACHIEVEMENT_LIEUTENANT_GENERAL },
    { ACHIEVEMENT_MARSHAL,              ACHIEVEMENT_GENERAL            },
    { ACHIEVEMENT_FIELD_MARSHAL,        ACHIEVEMENT_WARLORD            },
    { ACHIEVEMENT_GRAND_MARSHAL,        ACHIEVEMENT_HIGH_WARLORD       }
};

class IndividualProgression
{
public:
    static IndividualProgression* instance();

    std::map<uint32, uint8> customProgressionMap;
    questXpMapType questXpMap;
    float vanillaPowerAdjustment, tbcPowerAdjustment, vanillaHealingAdjustment, tbcHealingAdjustment;
    bool enabled, questXpFix, enforceGroupRules, f14PreserveVerifiedRandomBotStageOnLogin, EnableSetRepCommand, EnableAllSpellRanks, LimitedSetRepCommand, fishingFix, VanillaHunterPets, WarlockDemonTrainers, simpleConfigOverride, MaxMonsterSight, questMoneyAtLevelCap, repeatableVanillaQuestsXp, disableDefaultProgression, earlyDungeonSet2, earlyScourgeBosses, requireNaxxStrath, doableNaxx40Bosses_4H, doableNaxx40Bosses_Gluth, doableNaxx40Bosses_Patchwerk, doableNaxx40Bosses_Razuvious, DisableQuestMarkers, DisableRDF, VanillaPvpTitlesKeepPostVanilla, VanillaPvpTitlesEarnPostVanilla, VanillaPvpKeepAllEarnedTitles, BotAccountsEarnPvPTitles, BotOnlyAdjustments, LockLaterExpansionGear, AllowVanillaRaidAccess;
    // Preserve owner characters by default; this upstream opt-in can delete ranks/achievements.
    bool ProfessionTierCap = false;
    int progressionLimit, startingProgression, tbcRacesProgressionLevel, tbcRacesStartingProgression, deathKnightProgressionLevel, deathKnightStartingProgression, RequiredZulGurubProgression, RequiredZulAmanProgression, tbcArenaSeason, wotlkArenaSeason, BotAccountsMaxLevel;
    uint32 VanillaPvpKillRank1, VanillaPvpKillRank2, VanillaPvpKillRank3, VanillaPvpKillRank4, VanillaPvpKillRank5, VanillaPvpKillRank6, VanillaPvpKillRank7, VanillaPvpKillRank8, VanillaPvpKillRank9, VanillaPvpKillRank10, VanillaPvpKillRank11, VanillaPvpKillRank12, VanillaPvpKillRank13, VanillaPvpKillRank14;
    std::string excludedAccountsRegex, botAccountsRegex, sharedFactionIdsRegex;
    bool AutoAttune = false;

    // Paid expansion entitlement, default OFF (IndividualProgressionExpansionPolicy.h).
    // An earned final milestone only makes a character eligible; buying from
    // the expansion vendor opens the next era.
    bool paidExpansionEnabled = false;
    bool paidExpansionGrandfatherStage13 = false;
    // F14: verified headless racial RandomBot login stage floor. Do not
    // enable until observer+combat+WHO concealment is actually wired.
    bool f14ForceVerifiedRandomBotTbcFloorOnLogin = false;
    // F14 world-player and cached WHO pilot, fail OFF until full Core refresh.
    bool f14ExperimentalRndbotPlayerVisibility = false;
    // F14 attack/corpse lifecycle registry: bookkeeping only, never hides.
    // Its own verified-login identity opt-in; forced OFF without the Core
    // attack-event hook or the Playerbots API.
    bool f14ExperimentalAttackLifecycleRegistry = false;
    // Independent F14 group-time pilot; leave OFF until owner approval.
    bool f14ProtectVerifiedRandomBotGroupFloor = false;
    // F14 stage-8 floor durability: refuse IP-owned destructive writes that
    // would push a positively verified headless BE/Draenei RandomBot below an
    // already earned stage 8+. Default OFF; never creates or grants a stage.
    bool f14ProtectVerifiedRandomBotStageFloor = false;
    // F14 social isolation (default OFF): a verified BE/Draenei RandomBot
    // declines whisper/trade/group with a still-Vanilla human, leaves that
    // human's /who and answers once in character. Never hides in the world.
    bool f14RandomBotSocialIsolation = false;
    uint32 f14RandomBotSocialIsolationReplyCooldownSeconds = 60;
    // The reply text can change on .reload while sessions read it.
    std::string GetF14SocialIsolationReply();
    void SetF14SocialIsolationReply(std::string reply);
    std::string paidExpansionVendorName;

    // progression is derived from rewarded hidden quests (IDs 66000 + progression)
    uint8 GetPlayerProgressionFromQuests(Player* player) const;

    bool hasPassedProgression(Player* player, ProgressionState state) const;
    static bool isBeforeProgression(Player* player, ProgressionState state) ;
    void UpdateProgressionState(Player* player, ProgressionState newState) const;
    static void ForceUpdateProgressionState(Player* player, ProgressionState newState);

    void CheckAdjustments(Player* player) const;
    bool hasCustomProgressionValue(uint32 creatureEntry);
    bool isExcludedAccount(Player* player);
    bool isGMAccount(Player* player);
    bool isExcludedAccount(uint32 accountId);
    bool isBotAccount(const Player* player);
    bool isBotAccount(uint32 accountId);
    bool isNormalAccount(Player* player);
#if defined(COSMIC_IP_F14_CORE6_POSITIVE_RNDBOT_VIEWER_POLICY_EXPERIMENT) && COSMIC_IP_F14_CORE6_POSITIVE_RNDBOT_VIEWER_POLICY_EXPERIMENT >= 1
    // Only the existing login-thread-warmed classification may qualify a
    // genuine human viewer. NEVER perform blocking Auth DB lookups from Core
    // per-viewer actor/WHO visibility queries; cache MISS => FAIL VISIBLE.
    bool TryReadF14CachedNormalHumanAccount(uint32 accountId);
#endif
    bool isLockedExpansionGear(Player* player, ItemTemplate const* proto);
    void LoadAccountRegexes();
    void SyncBotsProgressionToLeader(Group* group);
    // F14: verified GUID is recorded only on the login thread; group workers never call Playerbots.
    // Compile-only F14 current-login identity publication for a future
    // Core6 player/WHO reader. It is not a suppression, paid or stage grant.
    // The published entry may be read only when independently enabled;
    // normal builds return false and maintain no additional record.
    struct F14VerifiedActorPublication
    {
        ObjectGuid fullGuid{};
        uint32 accountId = 0;
        uint8 race = 0;
        std::uint64_t loginEpoch = 0;
    };
    bool TryReadF14VerifiedActorPublication(
        ObjectGuid const& fullGuid, F14VerifiedActorPublication& out);
    struct F14ActorPublicationLoginLease
    {
        std::uint64_t generation = 0;
        bool publicationWasEnabled = false;
    };
    // Ordinary builds return a disabled value-only lease.
    F14ActorPublicationLoginLease CaptureF14ActorPublicationLoginLease();
#if defined(COSMIC_IP_F14_VERIFIED_ACTOR_PUBLICATION_EXPERIMENT) && COSMIC_IP_F14_VERIFIED_ACTOR_PUBLICATION_EXPERIMENT >= 1
    // Called from the existing WorldScript config thread. Disable/evict
    // before re-reading settings; only re-arm after a completed reload.
    void BeginF14ActorPublicationConfigReload();
    void FinishF14ActorPublicationConfigReload(bool ipEnabled);
#endif
    // Keep the captured entry-time lease explicit for verified RandomBot logins.
    // A no-lease legacy call is fail-closed for optional actor publication.
    // Avoid a default argument for this nested aggregate: GCC rejects it
    // before the containing class is complete.
    void RememberF14VerifiedRandomBotGroupIdentity(
        Player* player, bool verified, F14ActorPublicationLoginLease sourceLease);
    void RememberF14VerifiedRandomBotGroupIdentity(Player* player, bool verified)
    {
        RememberF14VerifiedRandomBotGroupIdentity(
            player, verified, F14ActorPublicationLoginLease{});
    }
    void ForgetF14VerifiedRandomBotGroupIdentity(Player* player);
    // Read-only current verified incarnation; no Playerbots access on
    // observer/WHO threads. Missing or stale means ALLOW visibility.
    bool HasF14VerifiedRandomBotIdentity(Player const* player);
    // True => ForceUpdateProgressionState(player, requested) must not run.
    bool BlocksF14VerifiedStageFloorDowngrade(Player* player, uint8 requestedStage);
    bool HasF14VerifiedRandomBotGuid(ObjectGuid const& guid);
    std::uint64_t GetF14VerifiedRandomBotLoginEpoch(ObjectGuid const& guid);
    // F14 attack/corpse lifecycle registry (IndividualProgressionF14LifecycleScript.cpp).
    // Read-only status for diagnostics; no concealment decision is exposed.
    struct F14LifecycleStatus
    {
        bool enabled = false;
        bool poisoned = false;
        std::size_t trackedCreatures = 0;
        std::size_t capacity = 0;
        std::uint64_t verifiedBegins = 0;
        std::uint64_t verifiedEnds = 0;
        std::uint64_t unverifiedMarks = 0;
        std::uint64_t expiryFanout = 0;
        std::uint64_t retired = 0;
        std::uint64_t evidenceInvalidations = 0;
        std::uint64_t snapshotsApplied = 0;
        std::uint64_t snapshotsOnlyVerifiedBots = 0;
    };
    F14LifecycleStatus GetF14LifecycleStatus();
    void ResetF14LifecycleRegistry();
    // Must be called WITHOUT _f14GroupCacheLock held (lock order).
    void ExpireF14LifecycleActor(std::uint64_t loginEpoch);
    bool ShouldSkipF14VerifiedRandomBotGroupDowngrade(Player* player, uint8 targetStage);
    void checkHunterPetSpells(Player* player);
    void checkWarlockPetSpells(Player* player);
    bool isAttuned(Player* player);
    bool canEnterVanillaRaidAt80(Player* player);
    bool isPlayerInDungeonOrRaid(Player* player);
    void checkIPPhasing(Player* player, uint32 newArea);
    void checkIPProgression(Player* player);
    void UpdateProgressionAchievements(Player* player, uint16 achievementID);
    void UpdateGroupAttunement(Player* player, std::string location);
    void GrantAttunements(Player* player, ProgressionState state);
    void UpdateRNDbotSpells(Player* player);
    void TrainerRNDbotSpellsUnlock(Player const* player, uint32 spellId, Trainer::SpellState& state);
    uint16 GetProfessionSkillCap(Player* player);
    bool IsProfessionRankAboveCap(Player* player, uint32 spellId);
    void CapProfessionSkills(Player* player);
    void CapProfessionAchievements(Player* player);
    // Credit and actual killing actor are distinct in a group. A caller
    // without the actual actor may advance IP, but may not record evidence.
    void checkKillProgression(Player* player, Creature* killed, Player* actualKiller=nullptr);
    bool checkCustomKillProgression(Player* killer, Creature* killed);
	void UpdateAccountReputation(uint32 factionId, uint32 accountId, Player* player);
    void CleanUpVanillaPvpTitles(Player* player);
    void AwardEarnedVanillaPvpTitles(Player* player);
    uint32 GetVanillaPvpKillRequirement(uint8 rank) const;
    int8 GetEarnedVanillaPvpRank(Player* player) const;
    int8 GetRecordedVanillaPvpRank(Player* player) const;
    static void LoadCustomProgressionEntries(const std::string& customProgressionString);
    static void RemovePlayerAchievement(ObjectGuid::LowType playerGUID, uint32 achievementId);
    static float ComputeVanillaAdjustment(uint8 playerLevel, float configAdjustmentValue);
    static uint8 GetAccountProgression(uint32 accountId);

    // Paid expansion entitlement API. Eligibility alone never authorizes
    // a charge. The legacy synchronous purchase entry fails closed until
    // the durable managed-session adapter is connected.
    bool IsPaidExpansionActive() const;
    uint8 GetEffectiveProgression(Player* player);
    bool IsAutomaticGrantAllowed(Player* player, uint8 targetStage);
    bool HasExpansionEntitlement(Player* player, IndividualProgressionExpansionPolicy::Era era);
    // Refuse to consume a previously paid 10259 when DDP prevents stage 8.
    bool MustHoldPaidTbcQuestReward(Player* player);
    IndividualProgressionExpansionPolicy::PurchaseResult CanPurchaseExpansion(Player* player, uint8 eraValue, uint32 costCopper);
    IndividualProgressionExpansionPolicy::PurchaseResult PurchaseExpansion(Player* player, uint8 eraValue, uint32 costCopper);
    // Development seam for the future durable purchase adapter. Both quotes
    // and the DB snapshot are authoritative server-side objects, not gossip
    // input. The caller must already hold the exact managed writer fence
    // and execute on the actual Player owner context.
    std::optional<IndividualProgressionAltPurchase::PreparedExpansion> PrepareExpansionPurchase(
        Player* player, IndividualProgressionAltPurchase::Quote const& shown,
        IndividualProgressionAltPurchase::Quote const& fresh,
        IndividualProgressionAltPurchase::Snapshot const& fencedBefore,
        uint32 purchaseEpoch);
    // Read-only candidate offer. It is not a reservation or a writer
    // attestation. The full saved preimage is checked again before debit.
#define COSMIC_IP_CONTROLLED_EXPANSION_OFFER_API_VERSION 1
    struct ControlledExpansionOffer
    {
        uint8 era;
        uint32 copper;
        IndividualProgressionAltPurchase::Snapshot before;
        // Opaque server-side candidate evidence; consistent layout in all TUs.
        std::shared_ptr<IndividualProgressionForwardOffer::Display const> displayedEvidence{};
        uint32 displayedLimit=0;
        bool displayedDefaultDisabled=false,displayedPersonalCap=false;
    };
    std::optional<ControlledExpansionOffer> ReadControlledExpansionOffer(Player* player,uint8 era);
#define COSMIC_IP_CONTROLLED_REFERENCE_OFFER_API_VERSION 1
    struct ControlledReferenceOffer
    {
        IndividualProgressionAltPurchase::Service service;
        IndividualProgressionAltTariff::Quote tariff;
        uint8 ceiling;
        uint32 referenceGuid;
        uint64 preferenceRevision,authorizationRevision;
        IndividualProgressionAltPurchase::Snapshot before;
        // Opaque server-side candidate evidence; consistent layout in all TUs.
        std::shared_ptr<IndividualProgressionForwardOffer::Display const> displayedEvidence{};
        uint32 displayedLimit=0;
        bool displayedDefaultDisabled=false,displayedPersonalCap=false;
    };
    using ControlledVanillaOffer=ControlledReferenceOffer;
    using ControlledTravelOffer=ControlledReferenceOffer;
#ifdef COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION
    std::optional<ControlledReferenceOffer> ReadManagedReferenceOffer(Player* player,
        Acore::CharacterWriteOrdering::ManagedCharacterCoordinator& coordinator,
        Acore::CharacterWriteOrdering::DurableCharacterFence const& fence,
        IndividualProgressionAltPurchase::Service service);
    // Preparation only: consumed server offer and exact managed fence.
    std::shared_ptr<IndividualProgressionManagedPurchase::Plan const> PrepareManagedReferencePurchase(
        Player* player,Acore::CharacterWriteOrdering::ManagedCharacterCoordinator& coordinator,
        Acore::CharacterWriteOrdering::DurableCharacterFence const& fence,ControlledReferenceOffer const& shown,
        IndividualProgressionAltPurchase::Quote const& quote,uint32 purchaseEpoch);
#endif
    std::optional<ControlledTravelOffer> ReadControlledTravelOffer(Player* player);
    bool QueueControlledTravelPurchase(Player* player,ControlledTravelOffer const& shown,
        IndividualProgressionAltPurchase::Quote const& quote,uint32 purchaseEpoch,
        bool exclusiveWritersVerified);
    std::optional<ControlledVanillaOffer> ReadControlledVanillaOffer(Player* player,
        IndividualProgressionAltPurchase::Service service);
    bool QueueControlledVanillaPurchase(Player* player,ControlledVanillaOffer const& shown,
        IndividualProgressionAltPurchase::Quote const& quote,uint32 purchaseEpoch,
        bool exclusiveWritersVerified);
#define COSMIC_IP_CONFIRMED_RELOG_PLAN_API_VERSION 1
    // Only the exact consumed NPC confirmation can allocate this plan.
    // Writer coverage must still be established before queueing delivery.
    std::optional<IndividualProgressionAltPurchase::PreparedExpansion> PrepareConfirmedRelogPurchase(
        Player* player,ControlledExpansionOffer const& shown);
    std::optional<IndividualProgressionAltPurchase::PreparedExpansion> PrepareConfirmedRelogPurchase(
        Player* player,ControlledReferenceOffer const& shown);
#define COSMIC_IP_PROTECTED_CONFIRMED_QUEUE_API_VERSION 1
    // Isolated candidate: exact NPC confirmation -> server plan -> protected
    // relog queue. No caller-supplied writer assertion or client price.
    bool QueueConfirmedProtectedPurchase(Player* player,ControlledExpansionOffer const& shown);
    bool QueueConfirmedProtectedPurchase(Player* player,ControlledReferenceOffer const& shown);
    // Controlled relog path for an exact server-authorized expansion quote.
    // Writer exclusion and quote authority must be established by caller;
    // this method never treats the feature switch as evidence of either.
    bool QueueControlledExpansionPurchase(Player* player,
        IndividualProgressionAltPurchase::Quote const& shown,
        IndividualProgressionAltPurchase::Quote const& fresh,
        IndividualProgressionAltPurchase::Snapshot const& before,uint32 purchaseEpoch,
        bool exclusiveWritersVerified);
    bool CanPrepareExpansionReconciliation(Player* player,
        IndividualProgressionAltPurchase::PreparedExpansion const& plan,
        IndividualProgressionAltPurchase::ExpansionSettlement const& settlement,
        IndividualProgressionAltPurchase::Snapshot const& observed);
    // Development-only consumer of an exact durable outcome. No live
    // caller until the writer/owner adapter and money hook policy are ready.
    enum class ExpansionReconcileResult : uint8 { Refused, Applied, NoEffect, BlockedAfterStart };
    ExpansionReconcileResult ApplyVerifiedExpansionResult(Player* player,
        Acore::CharacterWriteOrdering::SessionLeases& leases,
        IndividualProgressionAltPurchase::PreparedExpansion const& plan,
        IndividualProgressionAltPurchase::ExpansionSettlement const& settlement,
        IndividualProgressionAltPurchase::Snapshot const& observed);
#ifdef COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION
    // Candidate owner-context bridge. No live caller until the worldserver
    // provides exclusive writer coverage, durable admission, authoritative
    // quote revisions, money-hook compatibility and shutdown recovery.
    // Caller retains only the value plan and fence across world ticks.
    // Read the exact purchase-owned durable state for an attached owner.
    // Requires actual writer exclusion; does not establish eligibility.
    std::optional<IndividualProgressionAltPurchase::Snapshot> ReadManagedExpansionPurchaseSnapshot(
        Player* player,Acore::CharacterWriteOrdering::ManagedCharacterCoordinator& coordinator,
        Acore::CharacterWriteOrdering::DurableCharacterFence const& fence,
        bool exclusiveWritersAndMoneyHooksVerified);
    std::optional<IndividualProgressionAltPurchase::PreparedExpansion> BeginManagedExpansionPurchase(
        Player* player,Acore::CharacterWriteOrdering::ManagedCharacterCoordinator& coordinator,
        Acore::CharacterWriteOrdering::DurableCharacterFence const& fence,
        IndividualProgressionAltPurchase::Quote const& shown,
        IndividualProgressionAltPurchase::Quote const& fresh,
        IndividualProgressionAltPurchase::Snapshot const& fencedBefore,uint32 purchaseEpoch,
        bool exclusiveWritersAndMoneyHooksVerified);
    bool DecideManagedExpansionPurchase(Player* player,
        Acore::CharacterWriteOrdering::ManagedCharacterCoordinator& coordinator,
        Acore::CharacterWriteOrdering::DurableCharacterFence const& fence,
        IndividualProgressionAltPurchase::PreparedExpansion const& plan,
        IndividualProgressionAltPurchase::Quote const& fresh,
        bool exclusiveWritersAndMoneyHooksVerified);
    bool ReconcileManagedExpansionPurchase(Player* player,
        Acore::CharacterWriteOrdering::ManagedCharacterCoordinator& coordinator,
        Acore::CharacterWriteOrdering::DurableCharacterFence const& fence,
        IndividualProgressionAltPurchase::PreparedExpansion const& plan,
        bool exclusiveWritersAndMoneyHooksVerified);
    // Final owner-context delivery, only after exact durable settlement.
    bool MatchesManagedExpansionDelivery(Player* player,
        IndividualProgressionAltPurchase::PreparedExpansion const& plan,
        IndividualProgressionAltPurchase::Outcome outcome);
    bool DeliverManagedExpansionPurchase(Player* player,
        Acore::CharacterWriteOrdering::ManagedCharacterCoordinator& coordinator,
        Acore::CharacterWriteOrdering::DurableCharacterFence const& originalFence,
        IndividualProgressionAltPurchase::PreparedExpansion const& plan,
        bool ownerStateAndIndependentWritersRecovered);
#endif
    uint8 GetMaxServiceGrantableStage(Player* player);
    // Account maximum for unlock checks: identical to GetAccountProgression
    // when the feature is OFF; an unpaid stage 13 counts as 12 when ON.
    static uint8 GetAccountEffectiveProgression(uint32 accountId);
#define COSMIC_IP_ALT_OBSERVATION_REPORT_API_VERSION 1
    struct AltObservationReport
    {
        uint32 guid;
        std::string name;
        uint8 observedStage;
    };
    // Read-only diagnostics. NEVER use these reports as verifiedCeiling.
    std::optional<std::vector<AltObservationReport>> ReadAltObservationReports(Player* buyer);

#define COSMIC_IP_AUDITED_REFERENCE_API_VERSION 1
    struct AuditedReferenceReport
    {
        uint32 guid;
        std::string name;
        uint8 eligibleStage;
        uint64 authorizationRevision;
    };
    // Explicit owner-approved legacy records only. Never infer an eligible
    // reference from diagnostic observations or paid-only progression.
    std::optional<std::vector<AuditedReferenceReport>> ReadAuditedReferenceReports(Player* buyer);
    // Development snapshot only. Reads are separate from the purchase menu.
    void LoadAltTravelEntitlement(Player* player);
    void ForgetAltTravelEntitlement(Player* player);
    bool MayUnphaseAltFlightMaster(Player* player, Creature const* creature);
    void LoadPaidExpansionEntitlement(Player* player);
    void EvaluatePaidExpansionGrandfather(Player* player);
    void SendPaidExpansionReminder(Player* player);

private:
    struct AccountMatch
    {
        bool excluded = false;
        bool bot = false;
        bool gm = false;
    };

    AccountMatch GetAccountMatch(uint32 accountId);

    // excludedAccountsRegex and botAccountsRegex compiled once per config load, and what each
    // account name matched. The damage and healing hooks ask on map update threads.
    std::regex _excludedAccountsRegex, _botAccountsRegex;
    std::unordered_map<uint32, AccountMatch> _accountMatchCache;
    std::shared_mutex _accountMatchLock;

    // Paid expansion purchase bits per character (low GUID -> PaidExpansionBit*).
    // Refreshed on the login thread before the character enters a map, so the
    // frequent access checks never touch the Core settings store.
    IndividualProgressionExpansionPolicy::CharacterFacts GetExpansionFacts(Player* player);
    uint8 GetConfiguredStartStage(Player* player) const;
    void SetPaidExpansionFlag(Player* player, uint32 index, uint32 value);
    std::optional<IndividualProgressionAltPurchase::LiveExpansionPreimage> CaptureExpansionPurchasePreimage(Player* player);
    std::optional<IndividualProgressionAltPurchase::Snapshot> ReadControlledPurchaseSnapshot(Player* player,bool queued);
    std::optional<ControlledReferenceOffer> ReadControlledReferenceOffer(Player* player,
        IndividualProgressionAltPurchase::Service service,bool queued);
    friend class WorldSession;
    bool QueueConfirmedManagedPurchase(Player* player,ControlledExpansionOffer const& shown);
    bool QueueConfirmedManagedPurchase(Player* player,ControlledReferenceOffer const& shown);
    IndividualProgressionExpansionPolicy::PurchaseResult CanPurchaseExpansionInternal(
        Player* player,uint8 eraValue,uint32 costCopper,uint64 ownReservation);
    // Local cache only. A durable travel receipt is published only by
    // the original owner after positive settlement, not by this reader.
    bool MatchesManagedTravelCache(Player const* player,uint64 operation);
    bool PublishManagedTravelCache(Player const* player,uint64 operation);
    bool RevalidateManagedReferencePurchase(Player* player,IndividualProgressionManagedPurchase::Plan const& plan);
    // Same quote algorithm for either exact owner-fenced snapshot.
    std::optional<ControlledReferenceOffer> ReadReferenceOfferFromSnapshot(Player* player,
        IndividualProgressionAltPurchase::Service service,IndividualProgressionAltPurchase::Snapshot const& snapshot);
    bool HasUsefulAltFlightMaster(Player* player);
    bool QueueControlledReferencePurchase(Player* player,ControlledReferenceOffer const& shown,
        IndividualProgressionAltPurchase::Quote const& quote,uint32 purchaseEpoch,bool exclusiveWritersVerified);
    bool QueueControlledPurchasePlan(Player* player,IndividualProgressionAltPurchase::PreparedExpansion const& plan,
        std::optional<ControlledReferenceOffer> referenceOffer,
        std::optional<ControlledExpansionOffer> expansionOffer=std::nullopt);
    std::unordered_map<uint32, uint8> _paidExpansionFlags;
    // Missing or invalid RAW settings are unknown, never free purchases.
    std::unordered_map<uint32, IndividualProgressionReceiptPolicy::Ledger> _paidExpansionLedgers;
    std::shared_mutex _paidExpansionLock;
    struct AltTravelLoginReceipt
    {
        Player const* incarnation;
        uint32 account;
        uint64 operation;
    };
    std::unordered_map<uint32, AltTravelLoginReceipt> _altTravelLoginReceipts;
    std::shared_mutex _altTravelLoginLock;

    // F14 optional GroupSync containment; only positively verified headless
    // Blood Elf / Draenei RandomBots are present, refreshed on each login.
    std::unordered_map<uint32, bool> _f14VerifiedRandomBotGroupCache;
    // Do not recycle a GUID-only identity for a new login incarnation.
    std::unordered_map<uint32, std::uint64_t> _f14VerifiedRandomBotLoginEpoch;
#if defined(COSMIC_IP_F14_VERIFIED_ACTOR_PUBLICATION_EXPERIMENT) && COSMIC_IP_F14_VERIFIED_ACTOR_PUBLICATION_EXPERIMENT >= 1
    // Only the existing *login-thread-verified* positive RandomBot may
    // publish. Revoked inside the same identity lock on every login/logout.
    std::unordered_map<uint32, F14VerifiedActorPublication> _f14VerifiedActorPublications;
    // Do not read the old non-atomic public IP 'enabled' Boolean on
    // observer/WHO workers. This atomic is publication-only and starts OFF.
    std::atomic_bool _f14ActorPublicationEnabled{false};
    // A pending verified-login writer must never cross a config reload and
    // publish an identity from its previous generation after re-enable.
    // Saturate instead of wrapping; generation exhaustion disables publishing.
    std::atomic<std::uint64_t> _f14ActorPublicationReloadGeneration{0};
#endif
    std::uint64_t _f14NextRandomBotLoginEpoch = 0;
    std::shared_mutex _f14GroupCacheLock;
    std::mutex _f14SocialIsolationReplyLock;
    std::string _f14SocialIsolationReply;
};

#define sIndividualProgression IndividualProgression::instance()

#endif //AZEROTHCORE_INDIVIDUALPROGRESSION_H
