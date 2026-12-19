#include "IndividualProgression.h"
#include "IndividualProgressionCapitalReputation.h"
#include "IndividualProgressionGroupPolicy.h"
#include "IndividualProgressionF14LoginPolicy.h"
#include <algorithm>
#include <limits>
#include <cmath>
// Optional Playerbots dependency: the original IP fork can build without it.
#if __has_include("../../mod-playerbots/src/Bot/RandomPlayerbotMgr.h")
#include "../../mod-playerbots/src/Bot/RandomPlayerbotMgr.h"
#define COSMIC_IP_F14_PLAYERBOTS_AVAILABLE 1
#else
#define COSMIC_IP_F14_PLAYERBOTS_AVAILABLE 0
#endif

// Hosted full-build QA requires this integration, unlike the portable default
// fork which must remain buildable without an installed Playerbots module.
#if defined(COSMIC_IP_F14_REQUIRE_PLAYERBOTS) && !COSMIC_IP_F14_PLAYERBOTS_AVAILABLE
#error "F14 login guard: required Playerbots RandomPlayerbotMgr API was not found"
#endif

static_assert(PROGRESSION_PRE_TBC == IndividualProgressionGroupPolicy::FirstTbcStage,
              "Individual Progression TBC stage boundary changed");
static_assert(PROGRESSION_TBC_TIER_5 == IndividualProgressionGroupPolicy::FirstWrathStage,
              "Individual Progression WotLK stage boundary changed");
static_assert(PROGRESSION_WOTLK_TIER_5 == IndividualProgressionGroupPolicy::LastSupportedStage,
              "Individual Progression maximum stage changed");
static_assert(RACE_BLOODELF == IndividualProgressionGroupPolicy::BloodElfRace &&
              RACE_DRAENEI == IndividualProgressionGroupPolicy::DraeneiRace,
              "TBC race identifiers changed");

#include "naxxramas_40.h"
// #include "Spell.h"

class IndividualPlayerProgression : public PlayerScript
{

private:
    static bool IsTBCRaceStartingZone(uint32 mapid, float x, float y, float z)
    {
        Map const *map = sMapMgr->FindMap(mapid, 0);
        uint32 zoneId = map->GetZoneId(0, x, y, z);
        return (zoneId == AREA_AZUREMYST_ISLE || zoneId == AREA_BLOODMYST_ISLE || zoneId == AREA_GHOSTLANDS || zoneId == AREA_EVERSONG_WOODS ||
                zoneId == AREA_THE_EXODAR || zoneId == AREA_SILVERMOON_CITY || zoneId == AREA_AMMEN_VALE || zoneId == AREA_VEILED_SEA);
    }

public:
    IndividualPlayerProgression() : PlayerScript("IndividualProgression") { }

#if defined(COSMIC_REP_CAPITAL_HOOK_VERSION) && COSMIC_REP_CAPITAL_HOOK_VERSION >= 1
    bool OnPlayerEvaluateReputationReward(Player* player, ReputationRewardContext const& context,
        uint32 primary, uint32 destination, bool incremental, bool spillover, float& amount) override
    {
        return IndividualProgressionCapitalReputation::Evaluate(player, context, primary, destination,
            incremental, spillover, amount);
    }
#endif

    void OnPlayerLogin(Player* player) override
    {
        if (!player)
            return;

        // F14 identity invalidation must precede *every* new login,
        // including login when IP is disabled or the Player is not yet in
        // world. Otherwise an older verified bot GUID/epoch can survive a
        // settings change and be mistaken for this new login incarnation.
        // Forget also expires prior attack-lifecycle evidence. It never
        // awards stage, paid entitlements or conceals another character.
        // Capture the opt-in publication lease BEFORE the old identity
        // is revoked and BEFORE the original Playerbots verification.
        IndividualProgression::F14ActorPublicationLoginLease const f14SourceLease =
            sIndividualProgression->CaptureF14ActorPublicationLoginLease();
        sIndividualProgression->ForgetF14VerifiedRandomBotGroupIdentity(player);
        sIndividualProgression->LoadAltTravelEntitlement(player);

        if (!sIndividualProgression->enabled || !player->IsInWorld())
            return;

        // F14 group/login identity is republished below only after the
        // original, positively verified Playerbots source check.
#if COSMIC_IP_F14_PLAYERBOTS_AVAILABLE
        // The optional compile-gated actor publisher must be reachable
        // without enabling unrelated F14 runtime pilots. In ordinary builds
        // the lease is always disabled, so the old four-option gate is intact.
        // This remains only a positively verified login-time identity producer;
        // the Core actor/WHO and creature hide callbacks still return FALSE.
        if ((f14SourceLease.publicationWasEnabled ||
             sIndividualProgression->f14ProtectVerifiedRandomBotGroupFloor ||
             sIndividualProgression->f14ExperimentalRndbotPlayerVisibility ||
             sIndividualProgression->f14ExperimentalAttackLifecycleRegistry ||
             sIndividualProgression->f14RandomBotSocialIsolation ||
             sIndividualProgression->f14ProtectVerifiedRandomBotStageFloor) &&
            sIndividualProgression->isBotAccount(player) &&
            (player->getRace() == RACE_DRAENEI || player->getRace() == RACE_BLOODELF) &&
            player->GetSession() && player->GetSession()->IsHeadless())
        {
            sIndividualProgression->RememberF14VerifiedRandomBotGroupIdentity(
                player, sRandomPlayerbotMgr.IsRandomBot(player->GetGUID().GetCounter()),
                f14SourceLease);
        }
#endif

        if (!sIndividualProgression->isNormalAccount(player)) // bot or exluded account
        {
            // Keep bot-specific spell and inventory grants limited to bot
            // accounts. The historical non-normal branch also includes
            // excluded HUMAN accounts, which must not receive bot rewards.
            if (sIndividualProgression->isBotAccount(player))
            {
                sIndividualProgression->UpdateRNDbotSpells(player); // give class spells to RNDbots that have been removed from trainers by IP.

                if (player->getClass() == CLASS_ROGUE)
                {
                    uint32 ITEM_THIEVES_TOOLS = 5060;
                    if (!player->HasItemCount(ITEM_THIEVES_TOOLS, 1))
                        player->AddItem(ITEM_THIEVES_TOOLS, 1);
                }
            }

            // F14: independently default-OFF TBC floor for positively selected
            // headless BE/Draenei RandomBots. This is NOT a visibility fix.
            // The Core bridge version must exist at compile time, or the
            // option is forced OFF during config load. Without a full map/WHO/
            // combat observer refresh, showing these bots to Vanilla humans
            // would be wrong; owner must approve actual feature activation.
            bool appliedVerifiedRandomBotTbcFloor = false;
#if COSMIC_IP_F14_PLAYERBOTS_AVAILABLE && defined(COSMIC_F14_VISIBILITY_REFRESH_HOOK_VERSION) && COSMIC_F14_VISIBILITY_REFRESH_HOOK_VERSION >= 1
            if (sIndividualProgression->f14ForceVerifiedRandomBotTbcFloorOnLogin &&
                sIndividualProgression->isBotAccount(player) &&
                (player->getRace() == RACE_DRAENEI || player->getRace() == RACE_BLOODELF) &&
                player->GetSession() && player->GetSession()->IsHeadless() &&
                sRandomPlayerbotMgr.IsRandomBot(player->GetGUID().GetCounter()))
            {
                uint8 const savedStage = sIndividualProgression->GetPlayerProgressionFromQuests(player);
                if (IndividualProgressionF14LoginPolicy::CanSetVerifiedTbcRaceStage(
                        savedStage, player->GetLevel(), sIndividualProgression->progressionLimit))
                {
                    uint8 const newStage = IndividualProgressionF14LoginPolicy::DesiredVerifiedTbcRaceStage(
                        savedStage, player->GetLevel());
                    if (savedStage < newStage)
                        sIndividualProgression->ForceUpdateProgressionState(
                            player, static_cast<ProgressionState>(newStage));
                    appliedVerifiedRandomBotTbcFloor = true;
                }
            }
#endif

            // F14 partial safeguard, OFF by default. Only preserve an already
            // recorded TBC/WotLK stage for a positively selected headless RNDbot.
            // This does not initialize stage 8, grant TBC, alter normal players,
            // or implement the separate pre-map rndbot visibility feature.
            bool preserveVerifiedRandomBotStage = false;
#if COSMIC_IP_F14_PLAYERBOTS_AVAILABLE
            if (sIndividualProgression->f14PreserveVerifiedRandomBotStageOnLogin &&
                (player->getRace() == RACE_DRAENEI || player->getRace() == RACE_BLOODELF) &&
                player->GetSession() && player->GetSession()->IsHeadless())
            {
                uint8 const savedStage = sIndividualProgression->GetPlayerProgressionFromQuests(player);
                // F19: never keep a stage below the original level write
                // (<=60 -> 0, 61-70 -> 8, 71+ -> 13) or above a set limit.
                if (savedStage >= IndividualProgressionGroupPolicy::FirstTbcStage &&
                    savedStage <= IndividualProgressionGroupPolicy::LastSupportedStage &&
                    IndividualProgressionF14LoginPolicy::PreservesAtLeastLevelStage(
                        savedStage, player->GetLevel(), sIndividualProgression->progressionLimit))
                {
                    // This is deliberately the GUID overload: the PlayerbotAI
                    // may not yet exist during Core's PlayerScript login. It is
                    // itself backed by the mutable currentBots set, which is
                    // only safe on the source-verified WorldScript login thread;
                    // do not call it from other hooks or threads.
                    preserveVerifiedRandomBotStage =
                        sRandomPlayerbotMgr.IsRandomBot(player->GetGUID().GetCounter());
                }
            }

#endif
            if (!preserveVerifiedRandomBotStage && !appliedVerifiedRandomBotTbcFloor)
            {
                if (player->GetLevel() <= 60)
                    sIndividualProgression->ForceUpdateProgressionState(player, static_cast<ProgressionState>(0));
                else if ((player->GetLevel() > 60) && (player->GetLevel() <= 70))
                    sIndividualProgression->ForceUpdateProgressionState(player, static_cast<ProgressionState>(8));
                else
                    sIndividualProgression->ForceUpdateProgressionState(player, static_cast<ProgressionState>(13));
            }
        }
        else // normal account
        {
            if ((player->getRace() == RACE_DRAENEI || player->getRace() == RACE_BLOODELF) && sIndividualProgression->tbcRacesStartingProgression && !sIndividualProgression->hasPassedProgression(player, static_cast<ProgressionState>(sIndividualProgression->tbcRacesStartingProgression)))
            {
                sIndividualProgression->UpdateProgressionState(player, static_cast<ProgressionState>(sIndividualProgression->tbcRacesStartingProgression));
                sIndividualProgression->GrantAttunements(player, static_cast<ProgressionState>(sIndividualProgression->tbcRacesStartingProgression));
            }

            if (player->getClass() == CLASS_DEATH_KNIGHT && sIndividualProgression->deathKnightStartingProgression && !sIndividualProgression->hasPassedProgression(player, static_cast<ProgressionState>(sIndividualProgression->deathKnightStartingProgression)))
            {
                sIndividualProgression->UpdateProgressionState(player, static_cast<ProgressionState>(sIndividualProgression->deathKnightStartingProgression));
                sIndividualProgression->GrantAttunements(player, static_cast<ProgressionState>(sIndividualProgression->deathKnightStartingProgression));
            }

            if (sIndividualProgression->startingProgression && !sIndividualProgression->hasPassedProgression(player, static_cast<ProgressionState>(sIndividualProgression->startingProgression)))
            {
                sIndividualProgression->UpdateProgressionState(player, static_cast<ProgressionState>(sIndividualProgression->startingProgression));
                sIndividualProgression->GrantAttunements(player, static_cast<ProgressionState>(sIndividualProgression->startingProgression));
            }

            sIndividualProgression->checkIPProgression(player);
        }

        sIndividualProgression->CheckAdjustments(player);
        sIndividualProgression->CapProfessionSkills(player);
        sIndividualProgression->CapProfessionAchievements(player);

        if (sIndividualProgression->enabled)
        {
            if (!player->GetSession())
                return;

            ChatHandler(player->GetSession()).SendSysMessage("|cff00ff00Individual Progression: |cffccccccenabled|r");
        }
    }

    // Release login-local visibility state, never durable entitlements.
    void OnPlayerLogout(Player* player) override
    {
        sIndividualProgression->ForgetAltTravelEntitlement(player);
        sIndividualProgression->ForgetF14VerifiedRandomBotGroupIdentity(player);
    }

    void OnPlayerGetTrainerSpellState(Player const* player, uint32 /*trainerId*/, uint32 spellId, Trainer::SpellState& state) override
    {
        if (!player || !player->IsInWorld())
            return;

        sIndividualProgression->TrainerRNDbotSpellsUnlock(player, spellId, state);

        // The trainer takes the money before the spell is learned, so a rank above the cap must be
        // refused here and not only in OnPlayerCanLearnSpell. hasPassedProgression only reads quest status.
        if (state == Trainer::SpellState::Available && sIndividualProgression->IsProfessionRankAboveCap(const_cast<Player*>(player), spellId))
            state = Trainer::SpellState::Unavailable;
    }

    bool OnPlayerCanLearnSpell(Player* player, uint32 spellId) override
    {
        return !sIndividualProgression->IsProfessionRankAboveCap(player, spellId);
    }

    // A book casts the rank, and that steps the skill without learnSpell, so it is refused before the cast.
    bool OnPlayerCanUseItem(Player* player, ItemTemplate const* proto, InventoryResult& result) override
    {
        // This hook runs for ordinary items too; disabled tier caps should
        // not scan every item spell or dereference a missing ItemTemplate.
        if (!player || !proto || !sIndividualProgression->enabled ||
            !sIndividualProgression->ProfessionTierCap)
            return true;

        for (auto const& spell : proto->Spells)
        {
            if (spell.SpellId > 0 && sIndividualProgression->IsProfessionRankAboveCap(player, spell.SpellId))
            {
                result = EQUIP_ERR_CANT_EQUIP_SKILL;
                return false;
            }
        }

        return true;
    }

    void OnPlayerEquip(Player* player, Item* /*it*/, uint8 /*bag*/, uint8 /*slot*/, bool /*update*/) override
    {
        if (!player || !player->IsInWorld())
            return;

        // exluded accounts should be effected by server nerfs as well
        sIndividualProgression->CheckAdjustments(player);
    }

    void OnPlayerLevelChanged(Player* player, uint8 /*oldLevel*/) override
    {
        if (!player || !player->IsInWorld())
            return;

        if (sIndividualProgression->isBotAccount(player))
            sIndividualProgression->UpdateRNDbotSpells(player);
    }

    void OnPlayerResurrect(Player* player, float /*restore_percent*/, bool& /*applySickness*/) override
    {
        if (!player || !player->IsInWorld())
            return;

        sIndividualProgression->CheckAdjustments(player);
    }

    void OnPlayerQuestComputeXP(Player* player, Quest const* quest, uint32& xpValue) override
    {
        if (!sIndividualProgression->enabled || !quest || !xpValue || !player || !player->IsInWorld())
            return;

        if (!sIndividualProgression->questXpFix)
            return;

        if (sIndividualProgression->questXpMap.count(quest->GetQuestId()))
        {
            uint32 vanillaXpValue = sIndividualProgression->questXpMap[quest->GetQuestId()];
            if (player)
            {
                uint32 originalXpValue = quest->XPValue(quest->GetQuestLevel() == -1 ? player->GetLevel() : quest->GetQuestLevel());
                xpValue *= vanillaXpValue * 1.0 / originalXpValue;
            }
        }
    }

#if defined(COSMIC_PLAYER_XP_AWARD_CAP_API_VERSION) && COSMIC_PLAYER_XP_AWARD_CAP_API_VERSION >= 1
    uint32 GetPlayerXPAwardLevelCap(Player* player, uint32 maxLevel) override
    {
        // This optional adapter supplements (does not replace) OnPlayerGiveXP.
        // Keep disabled until the matched Core and gameplay parity are approved.
        if (!sIndividualProgression->enabled || !player || !player->IsInWorld() ||
            !player->GetSession() ||
            !sConfigMgr->GetOption<bool>("IndividualProgression.PersonalXPAwardCap.Enable", false))
            return maxLevel;

        if (sIndividualProgression->isExcludedAccount(player))
            return maxLevel;

        if (sIndividualProgression->isBotAccount(player))
        {
            auto const botCap = sIndividualProgression->BotAccountsMaxLevel;
            return botCap > 0 ? std::min(maxLevel, static_cast<uint32>(botCap)) : maxLevel;
        }

        // Reuse the existing IP progression/limit semantics, including paid
        // effective stage when that feature is active. TBC payment at raw7
        // alone does not satisfy PRE_TBC; unpaid KJ effective12 stays at 70.
        if (!sIndividualProgression->hasPassedProgression(player, PROGRESSION_PRE_TBC))
            return std::min(maxLevel, uint32(60));
        if (!sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_5))
            return std::min(maxLevel, uint32(70));

        return maxLevel;
    }
#endif

    void OnPlayerGiveXP(Player* player, uint32& amount, Unit* /*victim*/, uint8 xpSource) override
    {
        if (!sIndividualProgression->enabled || !player || !player->IsInWorld() || !amount)
            return;

        if (sIndividualProgression->isExcludedAccount(player))
            return;

        if (sIndividualProgression->isBotAccount(player))
        {
            if (player->GetLevel() >= sIndividualProgression->BotAccountsMaxLevel)
            {
                // Still award XP to pets - they won't be able to pass the player's level
                Pet* pet = player->GetPet();
                if (pet && xpSource == XPSOURCE_KILL)
                    pet->GivePetXP(player->GetGroup() ? amount / 2 : amount);

                amount = 0;
            }
        }
        else // normal account
        {
            // Player is still in Vanilla content - do not give XP past level 60
            if (!sIndividualProgression->hasPassedProgression(player, PROGRESSION_PRE_TBC) && player->GetLevel() >= 60)
            {
                // Still award XP to pets - they won't be able to pass the player's level
                Pet* pet = player->GetPet();
                if (pet && xpSource == XPSOURCE_KILL)
                    pet->GivePetXP(player->GetGroup() ? amount / 2 : amount);

                amount = 0;
            }
            // Player is in TBC content - do not give XP past level 70
            else if (!sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_5) && player->GetLevel() >= 70)
            {
                // Still award XP to pets - they won't be able to pass the player's level
                Pet* pet = player->GetPet();
                if (pet && xpSource == XPSOURCE_KILL)
                    pet->GivePetXP(player->GetGroup() ? amount / 2 : amount);

                amount = 0;
            }
        }
    }

    bool OnPlayerBeforeTeleport(Player* player, uint32 mapid, float x, float y, float z, float /*orientation*/, uint32 /*options*/, Unit* /*target*/) override
    {
        if (!player)
            return false;

        // Not in world means between maps. The core only teleports such a player as a fallback (homebind after a failed worldport ack), and refusing it strands the player on no map for the session.
        if (!player->IsInWorld())
            return true;

        if (!sIndividualProgression->enabled || player->IsGameMaster() || sIndividualProgression->isBotAccount(player))
            return true;

        // An excluded account is exempt from progression, not from the keys: the Drakefire Amulet, the Naxxramas attunement and those of the TBC raids
        bool const progressionRules = sIndividualProgression->isNormalAccount(player);

        if (progressionRules && mapid == MAP_BLACKWING_LAIR && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_ONYXIA))
        {
            ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_ONYXIA);
            return false;
        }
        if (mapid == MAP_ONYXIAS_LAIR)
        {
            // 10 Heroic is the 40-player version. It needs the Drakefire Amulet at every level and progression, but only when entering the map.
            bool const vanillaVersion = player->GetMapId() != mapid && player->GetDifficulty(true) == RAID_DIFFICULTY_10MAN_HEROIC;

            if (player->GetLevel() <= 70) // vanilla version
            {
                if (progressionRules && (player->GetLevel() < 50 || !player->HasItemCount(ITEM_DRAKEFIRE_AMULET)))
                    return false;

                if (!progressionRules || sIndividualProgression->hasPassedProgression(player, PROGRESSION_WOTLK_TIER_5))
                {
                    if (vanillaVersion && !player->HasItemCount(ITEM_DRAKEFIRE_AMULET))
                    {
                        ChatHandler(player->GetSession()).PSendSysMessage("You need to have the Drakefire Amulet in your inventory.");
                        return false;
                    }
                }
                else // progression 0-17
                {
                    if (player->GetLevel() < 50)
                        return false;
                    if (sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_5)) // Death Knights
                        return false;
                    if (!player->HasItemCount(ITEM_DRAKEFIRE_AMULET))
                        return false;
                }
            }
            else // WotLK
            {
                if (player->GetLevel() < 80)
                    return false;

                if (vanillaVersion)
                {
                    if (!sIndividualProgression->canEnterVanillaRaidAt80(player))
                    {
                        ChatHandler(player->GetSession()).PSendSysMessage("You need progression 18 or vanilla raid access enabled to enter the vanilla version of Onyxia's Lair.");
                        return false;
                    }
                    if (!player->HasItemCount(ITEM_DRAKEFIRE_AMULET))
                    {
                        ChatHandler(player->GetSession()).PSendSysMessage("You need to have the Drakefire Amulet in your inventory.");
                        return false;
                    }
                }
            }
        }
        if (mapid == MAP_ZUL_GURUB)
        {
            uint32 PLAYER_PROGRESSION = sIndividualProgression->GetPlayerProgressionFromQuests(player);
            ProgressionState REQUIRED_ZG_PROGRESSION = static_cast<ProgressionState>(sIndividualProgression->RequiredZulGurubProgression);

            if (progressionRules && PLAYER_PROGRESSION < REQUIRED_ZG_PROGRESSION)
            {
                ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", REQUIRED_ZG_PROGRESSION);
                return false;
            }
        }
        if (progressionRules && mapid == MAP_AHN_QIRAJ_TEMPLE && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_PRE_AQ))
        {
            ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_PRE_AQ);
            return false;
        }
        if (progressionRules && mapid == MAP_RUINS_OF_AHN_QIRAJ && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_PRE_AQ))
        {
            ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_PRE_AQ);
            return false;
        }
        if (progressionRules && mapid == MAP_OUTLAND)
        {
            if (!sIndividualProgression->hasPassedProgression(player, PROGRESSION_PRE_TBC))
            {
                uint32 accountId = player->GetSession()->GetAccountId();
                uint8 highestProgression = sIndividualProgression->GetAccountEffectiveProgression(accountId);

                if ((highestProgression < sIndividualProgression->tbcRacesProgressionLevel) && (player->getRace() != RACE_DRAENEI && player->getRace() != RACE_BLOODELF))
                {
                    ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", sIndividualProgression->tbcRacesProgressionLevel);
                    return false;
                }
                else
                    return IsTBCRaceStartingZone(mapid, x, y, z);
            }

            Map const *map = sMapMgr->FindMap(mapid, 0);
            uint32 zoneId = map->GetZoneId(0, x, y, z);

            if (!sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_4) && zoneId == AREA_ISLE_OF_QUEL_DANAS)
            {
                ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_TBC_TIER_4);
                return false;
            }
        }
        if (mapid == MAP_ZUL_AMAN)
        {
            uint32 PLAYER_PROGRESSION = sIndividualProgression->GetPlayerProgressionFromQuests(player);
            ProgressionState REQUIRED_ZA_PROGRESSION = static_cast<ProgressionState>(sIndividualProgression->RequiredZulAmanProgression);

            if (progressionRules && PLAYER_PROGRESSION < REQUIRED_ZA_PROGRESSION)
            {
                ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", REQUIRED_ZA_PROGRESSION);
                return false;
            }
        }
        if (progressionRules && mapid == MAP_NORTHREND && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_5))
        {
            const uint16 AREA_COLD_HEARTH_MANOR = 166;
            const uint16 AREA_DRYGULCH_RAVINE = 370;
            const uint16 AREA_STORMWIND_GREAT_SEA = 2364;
            const uint16 AREA_WETLANDS_GREAT_SEA = 2365;
            const uint16 AREA_STORMWIND_HARBOR = 4411;

            uint16 NPC_DEATHGUARD_BARTH = 31708; // Zeppelin Crewman in Tirisfal Glades
            uint16 NPC_GRUNT_GRITCH = 31726; // Zeppelin Crewman in Durotar
            uint16 NPC_SAILOR_JANSEN = 31759;
            uint16 NPC_SAILOR_DAVIES = 31761;
            uint16 NPC_SAILOR_PICARDO = 31792;

            switch (player->GetAreaId())
            {
            case AREA_STORMWIND_GREAT_SEA:
                if (player->FindNearestCreature(NPC_SAILOR_PICARDO, 80.0f))
                    player->TeleportTo(0, -8290.685f, 1395.097f, 4.851f, 0); // Stormwind Harbor
                break;
            case AREA_STORMWIND_HARBOR:
                if (player->FindNearestCreature(NPC_SAILOR_JANSEN, 60.0f) || player->FindNearestCreature(NPC_SAILOR_DAVIES, 40.0f))
                    player->TeleportTo(0, -8641.461f, 1322.536f, 5.537f, 0); // Stormwind Harbor
                break;
            case AREA_WETLANDS_GREAT_SEA:
                if (player->FindNearestCreature(NPC_SAILOR_JANSEN, 60.0f) || player->FindNearestCreature(NPC_SAILOR_DAVIES, 40.0f))
                    player->TeleportTo(0, -3730.277f, -584.316f, 4.7365f, 0); // Menethil Harbor
                break;
            case AREA_DUROTAR:
            case AREA_DRYGULCH_RAVINE:
                if (player->FindNearestCreature(NPC_GRUNT_GRITCH, 40.0f))
                    player->TeleportTo(1, 1174.13f, -4152.37f, 51.746f, 0); // Durotar Zeppelin Master
                break;
            case AREA_TIRISFAL_GLADES:
            case AREA_COLD_HEARTH_MANOR:
                if (player->FindNearestCreature(NPC_DEATHGUARD_BARTH, 40.0f))
                    player->TeleportTo(0, 2060.0942f, 361.5912f, 82.5f, 0); // Tirisfal Glades Zeppelin Master
                break;
            }

            ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_TBC_TIER_5);
            return false;
        }
        if (progressionRules && mapid == MAP_ULDUAR && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_WOTLK_TIER_1))
        {
            ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_WOTLK_TIER_1);
            return false;
        }
        if (progressionRules && (mapid == MAP_TRIAL_OF_THE_CHAMPION || mapid == MAP_TRIAL_OF_THE_CRUSADER) && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_WOTLK_TIER_2))
        {
            ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_WOTLK_TIER_2);
            return false;
        }
        // This will also restrict other Frozen Halls dungeons, because Forge of Souls must be completed first to access them
        if (progressionRules && (mapid == MAP_ICECROWN_CITADEL || mapid == MAP_THE_FORGE_OF_SOULS) && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_WOTLK_TIER_3))
        {
            ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_WOTLK_TIER_3);
            return false;
        }
        if (progressionRules && mapid == MAP_THE_RUBY_SANCTUM && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_WOTLK_TIER_4))
        {
            ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_WOTLK_TIER_4);
            return false;
        }
        if (progressionRules && mapid == MAP_MAGISTERS_TERRACE && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_4))
        {
            ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_TBC_TIER_4);
            return false;
        }
        if (progressionRules && mapid == MAP_THE_SUNWELL && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_4))
        {
            ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_TBC_TIER_4);
            return false;
        }
        if (mapid == MAP_TEMPEST_KEEP)
        {
            if (progressionRules && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_1))
            {
                ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_TBC_TIER_1);
                return false;
            }
 			else if (!player->HasItemCount(ITEM_TEMPEST_KEY))
            {
                ChatHandler(player->GetSession()).PSendSysMessage("You must possess the Tempest Key to enter The Eye.");
                return false;
            }
 			else if (player->GetQuestStatus(TRIAL_MAGTHERIDON) != QUEST_STATUS_REWARDED)
            {
                ChatHandler(player->GetSession()).PSendSysMessage("You must complete the quest Trial of the Naaru: Magtheridon to enter The Eye.");
                return false;
            }
        }
        if (mapid == MAP_COILFANG_SERPENTSHRINE_CAVERN)
        {
            if (progressionRules && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_1))
            {
                ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_TBC_TIER_1);
                return false;
            }
 			else if (player->GetQuestStatus(CUDGEL_OF_KARDESH) != QUEST_STATUS_REWARDED)
            {
                ChatHandler(player->GetSession()).PSendSysMessage("You must complete the quest The Cudgel of Kar\'desh to enter Serpentshrine Reservoir.");
                return false;
            }
        }
        if (mapid == MAP_THE_BATTLE_FOR_MOUNT_HYJAL)
        {
            if (progressionRules && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_2))
            {
                ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_TBC_TIER_2);
                return false;
            }
 			else if (player->GetQuestStatus(VIALS_OF_ETERNITY) != QUEST_STATUS_REWARDED)
            {
                ChatHandler(player->GetSession()).PSendSysMessage("You must complete the quest The Vials of Eternity to enter the Battle of Mount Hyjal.");
                return false;
            }
        }
        if (mapid == MAP_BLACK_TEMPLE)
        {
            if (progressionRules && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_2))
            {
                ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_TBC_TIER_2);
                return false;
            }
 			else if (!player->HasItemCount(ITEM_MEDALLION_OF_KARABOR) && !player->HasItemCount(ITEM_BLESSED_MEDALLION_OF_KARABOR))
            {
                ChatHandler(player->GetSession()).PSendSysMessage("You must possess the Medallion of Karabor to enter the Black Temple.");
                return false;
            }
        }

        InstanceTemplate const* instanceTemplate = sObjectMgr->GetInstanceTemplate(mapid);
        if (instanceTemplate)
        {
            if (progressionRules && instanceTemplate->Parent == MAP_OUTLAND && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_PRE_TBC))
                return false;

            if (progressionRules && instanceTemplate->Parent == MAP_NORTHREND && mapid != MAP_NAXXRAMAS && !sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_5))
                return false;

            if (instanceTemplate->Parent == MAP_NORTHREND && mapid == MAP_NAXXRAMAS)
            {
                // 10 Heroic is the 40-player version. It needs the attunement at every level and progression, but only when entering the map.
                bool const vanillaVersion = player->GetMapId() != mapid && player->GetDifficulty(true) == RAID_DIFFICULTY_10MAN_HEROIC;

                if (player->GetLevel() <= 70)
                {
                    if (progressionRules && !sIndividualProgression->isAttuned(player))
                        return false;

                    if (!progressionRules || sIndividualProgression->hasPassedProgression(player, PROGRESSION_WOTLK_TIER_5))
                    {
                        if (vanillaVersion && !sIndividualProgression->isAttuned(player))
                        {
                            ChatHandler(player->GetSession()).PSendSysMessage("You are not attuned to Naxxramas.");
                            return false;
                        }
                    }
                    else // progression 0-17
                    {
                        if (!sIndividualProgression->isAttuned(player))
                            return false;

                        if (sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_5)) // Death Knights
                            return false;
                    }
                }
                else // level 71+
                {
                    if (player->GetLevel() < 80)
                        return false;

                    if (vanillaVersion)
                    {
                        if (!sIndividualProgression->canEnterVanillaRaidAt80(player))
                        {
                            ChatHandler(player->GetSession()).PSendSysMessage("You need progression 18 or vanilla raid access enabled to enter the vanilla version of Naxxramas.");
                            return false;
                        }
                        if (!sIndividualProgression->isAttuned(player))
                        {
                            ChatHandler(player->GetSession()).PSendSysMessage("You are not attuned to Naxxramas.");
                            return false;
                        }
                    }
                }
            }
        }

        return true;
    }

#if defined(COSMIC_PERSONAL_CAP_QUEST_MONEY_API_VERSION) && COSMIC_PERSONAL_CAP_QUEST_MONEY_API_VERSION >= 1
    uint32 GetPlayerPersonalCapQuestMoney(Player* player, Quest const* quest) override
    {
        // Preserve the established IP 6 copper per adjusted quest XP
        // formula. Core calls only before an ordinary XP award; native
        // global-cap conversion or another money-instead-of-XP hook wins.
        if (!player || !quest || !player->IsInWorld() || !player->GetSession() ||
            !sIndividualProgression->enabled || !sIndividualProgression->questMoneyAtLevelCap ||
            !sIndividualProgression->isNormalAccount(player) || sIndividualProgression->isExcludedAccount(player) ||
            !sConfigMgr->GetOption<bool>("IndividualProgression.PersonalXPAwardCap.Enable",false))
            return 0;
        uint8 const level=player->GetLevel();
        if (!((level==60 && !sIndividualProgression->hasPassedProgression(player,PROGRESSION_PRE_TBC)) ||
            (level==70 && !sIndividualProgression->hasPassedProgression(player,PROGRESSION_TBC_TIER_5))))
            return 0;
        uint32 const questLvl=quest->GetQuestLevel()==-1?level:quest->GetQuestLevel();
        uint32 const original=quest->XPValue(questLvl);
        double xp=original;
        if (sIndividualProgression->questXpFix && sIndividualProgression->questXpMap.count(quest->GetQuestId()))
            xp=sIndividualProgression->questXpMap[quest->GetQuestId()];
        if (original && level!=questLvl)
            xp=std::trunc(xp*quest->XPValue(level)/original);
        double const copper=xp*6*COPPER*sWorld->getRate(RATE_REWARD_BONUS_MONEY);
        if (!std::isfinite(copper) || copper<=0) return 0;
        return static_cast<uint32>(std::min(copper,double(std::numeric_limits<int32>::max())));
    }
#endif

    void OnPlayerCompleteQuest(Player* player, Quest const* quest) override
    {
        if (!player || !player->IsInWorld() || !quest || !sIndividualProgression->enabled)
            return;

        if (!sIndividualProgression->isNormalAccount(player))
            return;

        if (sIndividualProgression->questMoneyAtLevelCap
#if defined(COSMIC_PERSONAL_CAP_QUEST_MONEY_API_VERSION) && COSMIC_PERSONAL_CAP_QUEST_MONEY_API_VERSION >= 1
            // Matched optional Core already evaluates this before the
            // reward and saves it in the normal quest transaction.
            && !sConfigMgr->GetOption<bool>("IndividualProgression.PersonalXPAwardCap.Enable",false)
#endif
        )
        {
            int32 moneyRew = 0;
            int32 XPValue = 0;
            uint8 playerLvl = player->GetLevel();

            if ((!sIndividualProgression->hasPassedProgression(player, PROGRESSION_PRE_TBC) && playerLvl == 60) ||
                (!sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_5) && playerLvl == 70))
            {
                uint32 questLvl = quest->GetQuestLevel() == -1 ? playerLvl : quest->GetQuestLevel();
                uint32 originalFullXp = quest->XPValue(questLvl);

                if (sIndividualProgression->questXpFix && sIndividualProgression->questXpMap.count(quest->GetQuestId()))
                    XPValue = sIndividualProgression->questXpMap[quest->GetQuestId()];
                else
                    XPValue = originalFullXp;

                if (originalFullXp && playerLvl != questLvl)
                    XPValue *= quest->XPValue(playerLvl) * 1.0 / originalFullXp;
            }

            moneyRew = (XPValue * (6 * COPPER)) * sWorld->getRate(RATE_REWARD_BONUS_MONEY);

            if (moneyRew > 0)
            {
                player->ModifyMoney(moneyRew);
                uint32 gold = moneyRew / GOLD;
                uint32 silv = (moneyRew % GOLD) / SILVER;
                // uint32 copp = (moneyRew % GOLD) % SILVER;

                if (gold > 0)
                    ChatHandler(player->GetSession()).PSendSysMessage("Received {} Gold, {} Silver.", gold, silv);
                else
                    ChatHandler(player->GetSession()).PSendSysMessage("Received {} Silver.", silv);
            }
        }

        switch (quest->GetQuestId())
        {
        case BANG_A_GONG:
        case SIMPLY_BANG_A_GONG:
            if (!sIndividualProgression->disableDefaultProgression)
            {
                sIndividualProgression->UpdateProgressionState(player, PROGRESSION_PRE_AQ);
#if defined(COSMIC_ALT_OBSERVATION_SETTINGS_API_VERSION) && COSMIC_ALT_OBSERVATION_SETTINGS_API_VERSION >= 1
                // Record only this actual reward callback, not the hidden
                // stage marker or a generic/forced progression grant.
                if (player->GetSession() && !player->GetSession()->IsHeadless() &&
                    player->GetSession()->GetSecurity()==SEC_PLAYER && !player->IsGameMaster() &&
                    !sIndividualProgression->isGMAccount(player) && player->GetQuestRewardStatus(quest->GetQuestId()) &&
                    (!sIndividualProgression->progressionLimit || sIndividualProgression->progressionLimit>=PROGRESSION_PRE_AQ) &&
                    sIndividualProgression->IsAutomaticGrantAllowed(player,PROGRESSION_PRE_AQ))
                    (void)player->RecordAltProgressionObservation(true,PROGRESSION_PRE_AQ,quest->GetQuestId());
#endif
            }
            break;
        case CHAOS_AND_DESTRUCTION:
            if (!sIndividualProgression->disableDefaultProgression)
            {
                sIndividualProgression->UpdateProgressionState(player, PROGRESSION_AQ_WAR);
#if defined(COSMIC_ALT_OBSERVATION_SETTINGS_API_VERSION) && COSMIC_ALT_OBSERVATION_SETTINGS_API_VERSION >= 1
                // Record only this actual reward callback, not the hidden
                // stage marker or a generic/forced progression grant.
                if (player->GetSession() && !player->GetSession()->IsHeadless() &&
                    player->GetSession()->GetSecurity()==SEC_PLAYER && !player->IsGameMaster() &&
                    !sIndividualProgression->isGMAccount(player) && player->GetQuestRewardStatus(quest->GetQuestId()) &&
                    (!sIndividualProgression->progressionLimit || sIndividualProgression->progressionLimit>=PROGRESSION_AQ_WAR) &&
                    sIndividualProgression->IsAutomaticGrantAllowed(player,PROGRESSION_AQ_WAR))
                    (void)player->RecordAltProgressionObservation(true,PROGRESSION_AQ_WAR,quest->GetQuestId());
#endif
            }
            break;
        case INTO_THE_BREACH:
            if (!sIndividualProgression->disableDefaultProgression)
            {
                sIndividualProgression->UpdateProgressionState(player, PROGRESSION_PRE_TBC);
#if defined(COSMIC_ALT_OBSERVATION_SETTINGS_API_VERSION) && COSMIC_ALT_OBSERVATION_SETTINGS_API_VERSION >= 1
                // Record only this actual reward callback, not the hidden
                // stage marker or a generic/forced progression grant.
                if (player->GetSession() && !player->GetSession()->IsHeadless() &&
                    player->GetSession()->GetSecurity()==SEC_PLAYER && !player->IsGameMaster() &&
                    !sIndividualProgression->isGMAccount(player) && player->GetQuestRewardStatus(quest->GetQuestId()) &&
                    (!sIndividualProgression->progressionLimit || sIndividualProgression->progressionLimit>=PROGRESSION_PRE_TBC) &&
                    sIndividualProgression->IsAutomaticGrantAllowed(player,PROGRESSION_PRE_TBC))
                    (void)player->RecordAltProgressionObservation(true,PROGRESSION_PRE_TBC,quest->GetQuestId());
#endif
            }
            break;
        case QUEST_MORROWGRAIN:
        case QUEST_TROLL_NECKLACE:
        case QUEST_DEADWOOD:
        case QUEST_WINTERFALL:
            if (sIndividualProgression->repeatableVanillaQuestsXp)
            {
                // Reset the quest status so the player can take it and receive rewards again
                player->RemoveRewardedQuest(quest->GetQuestId());
            }
            break;
        }
    }

    bool OnPlayerCanGroupInvite(Player* player, std::string& membername) override
    {
        if (!player || !player->IsInWorld())
            return false;

        // Preserve the owner's existing 0=OFF behaviour and disabled-IP path.
        if (!sIndividualProgression->enabled || !sIndividualProgression->enforceGroupRules)
            return true;

        Player* invitee = ObjectAccessor::FindPlayerByName(membername, false);
        if (!invitee || !invitee->IsInWorld())
            return false; // Cannot establish the target's effective expansion safely.

        // Paid expansion (default OFF): eras compare by effective stage, so an
        // unpaid stage-13 character groups as TBC. Identical to raw when OFF.
        uint8 const targetState = sIndividualProgression->GetEffectiveProgression(invitee);
        int32 const limit = sIndividualProgression->progressionLimit;

        // Validate all stored group members, not just those online, to prevent
        // adding a new member to an unknown or mixed-expansion group.
        if (Group* group = player->GetGroup())
        {
            // Offline members have no verified IP tier in this callback:
            // fail closed instead of silently omitting them from era checks.
            for (auto const& slot : group->GetMemberSlots())
            {
                Player* member = ObjectAccessor::FindConnectedPlayer(slot.guid);
                if (!member || !member->IsInWorld())
                    return false;

                uint8 const memberState = sIndividualProgression->GetEffectiveProgression(member);
                if (!IndividualProgressionGroupPolicy::MayGroup(
                        memberState, member->getRace(), targetState, invitee->getRace(), limit))
                    return false;
            }
        }

        return IndividualProgressionGroupPolicy::MayGroup(
            sIndividualProgression->GetEffectiveProgression(player),
            player->getRace(), targetState, invitee->getRace(), limit);
    }

    bool OnPlayerCanGroupAccept(Player* player, Group* group) override
    {
        if (!player || !player->IsInWorld() || !group)
            return false;

        if (!sIndividualProgression->enabled)
            return true;

        Player* leader = ObjectAccessor::FindPlayerByLowGUID(group->GetLeaderGUID().GetCounter());

        // With an unavailable/offline group leader there is NO verified stage.
        // Never interpret GetPlayerProgressionFromQuests(nullptr) as Vanilla 0:
        // OFF preserves membership and skips the destructive tier sync;
        // ON denies a group whose expansion cannot be validated.
        if (!leader || !leader->IsInWorld())
            return !sIndividualProgression->enforceGroupRules;

        uint8 const joiningState = sIndividualProgression->GetPlayerProgressionFromQuests(player);
        uint8 const leaderState = sIndividualProgression->GetPlayerProgressionFromQuests(leader);

        if (sIndividualProgression->enforceGroupRules)
        {
            int32 const limit = sIndividualProgression->progressionLimit;
            // Paid expansion (default OFF): compare eras by effective stage.
            uint8 const joiningEra = sIndividualProgression->GetEffectiveProgression(player);
            uint8 const leaderEra = sIndividualProgression->GetEffectiveProgression(leader);
            if (!IndividualProgressionGroupPolicy::MayGroup(
                    joiningEra, player->getRace(), leaderEra, leader->getRace(), limit))
                return false;

            // Offline members have no verified IP tier in this callback:
            // fail closed instead of silently omitting them from era checks.
            for (auto const& slot : group->GetMemberSlots())
            {
                Player* member = ObjectAccessor::FindConnectedPlayer(slot.guid);
                if (!member || !member->IsInWorld())
                    return false;

                uint8 const memberState = sIndividualProgression->GetEffectiveProgression(member);
                if (!IndividualProgressionGroupPolicy::MayGroup(
                        joiningEra, player->getRace(), memberState, member->getRace(), limit))
                    return false;
            }

            // Do not mutate hidden progression quests while accepting an
            // invitation. The Core can still fail to create/add the group
            // AFTER this hook. GroupScript::OnAddMember performs the permitted
            // same-expansion bot sync only after membership is established.
            // Mandatory F14 rndbot tier-8 floor remains separate/unimplemented.
            return true;
        }

        // Preserve the existing OFF pathway: bots/excluded accounts sync to
        // the leader's exact tier when accepting; human accounts do not.
        // F14 will separately harden the RNDBOT TBC-race minimum for all paths.
        // F14 pilot: leave historic OFF grouping semantics unchanged while
        // refusing only a *downgrade* below a login-verified TBC-race bot floor.
        // No stage write here; return true still accepts the group.
        if (!sIndividualProgression->isNormalAccount(player) && joiningState != leaderState &&
            sIndividualProgression->ShouldSkipF14VerifiedRandomBotGroupDowngrade(player, leaderState))
            return true;
        if (!sIndividualProgression->isNormalAccount(player) && joiningState != leaderState)
            sIndividualProgression->ForceUpdateProgressionState(
                player, static_cast<ProgressionState>(leaderState));

        return true;
    }

    void OnPlayerCreatureKill(Player* killer, Creature* killed) override
    {
        if (!sIndividualProgression->enabled || !killed || !killer || !killer->IsInWorld())
            return;

        Group* group = killer->GetGroup();
        uint32 entry = killed->GetEntry();

        if (killer->GetMap()->GetId() == MAP_DEADMINES)
        {
            if (entry == RHAHK_ZOR || entry == SNEED || entry == GILNID)
            {
                if (group)
                {
                    for (GroupReference* itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
                    {
                        Player* member = itr->GetSource();
                        if (!member || !sIndividualProgression->isNormalAccount(member))
                            continue;

                        switch (entry)
                        {
                        case RHAHK_ZOR:
                            member->CastSpell(member, IPP_PHASE, false);
                            break;
                        case SNEED:
                            member->CastSpell(member, IPP_PHASE_II, false);
                            break;
                        case GILNID:
                            member->CastSpell(member, IPP_PHASE_III, false);
                            break;
                        }
                    }
                }
                else // no group
                {
                    switch (entry)
                    {
                    case RHAHK_ZOR:
                        killer->CastSpell(killer, IPP_PHASE, false);
                        break;
                    case SNEED:
                        killer->CastSpell(killer, IPP_PHASE_II, false);
                        break;
                    case GILNID:
                        killer->CastSpell(killer, IPP_PHASE_III, false);
                        break;
                    }
                }
            }
            return;
        }

        if (killer->GetMap()->GetId() == MAP_ALTERAC_VALLEY)
        {
            static constexpr std::array<uint32, 20> AV_commanders =
            {
                13137, // Lieutenant Rugba
                13138, // Lieutenant Spencer
                13139, // Commander Randolph
                13140, // Commander Dardosh
                13143, // Lieutenant Stronghoof
                13144, // Lieutenant Vol'talar
                13145, // Lieutenant Grummus
                13146, // Lieutenant Murp
                13147, // Lieutenant Lewis
                13152, // Commander Malgor
                13153, // Commander Mulfort
                13154, // Commander Louis Philips
                13296, // Lieutenant Largent
                13297, // Lieutenant Stouthandle
                13298, // Lieutenant Greywand
                13299, // Lieutenant Lonadin
                13300, // Lieutenant Mancuso
                13318, // Commander Mortimer
                13319, // Commander Duffy
                13320  // Commander Karl Philips
            };

            for (uint32 commanderId : AV_commanders)
            {
                if (killed->GetEntry() == commanderId)
                {
                    TeamId teamId = killer->GetTeamId(true);

                    if (Battleground* bg = killer->GetBattleground())
                        bg->RewardHonorToTeam(198, teamId);
                }
            }
            return;
        }

        if (killed->GetCreatureTemplate()->rank > CREATURE_ELITE_NORMAL)
        {       
            if (sIndividualProgression->disableDefaultProgression)
            {
                bool CustomCreatureKilled = false;
                
                if (group)
                {
                    for (GroupReference* itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
                    {
                        Player* member = itr->GetSource();
                        if (!member || !sIndividualProgression->isNormalAccount(member))
                            continue;

                        if (sIndividualProgression->checkCustomKillProgression(killer, killed))
                            CustomCreatureKilled = true;
                    }
                }
                else // no group
                {
                    if (sIndividualProgression->checkCustomKillProgression(killer, killed)) 
                        CustomCreatureKilled = true;
                }

                if (CustomCreatureKilled)
                    return;
            }
   
            if (group)
            {
                for (GroupReference* itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
                {
                    Player* member = itr->GetSource();
                    if (!member || !sIndividualProgression->isNormalAccount(member))
                        continue;

                    if (killer->IsAtLootRewardDistance(member))
                    {
                        if (!sIndividualProgression->hasCustomProgressionValue(entry))
                            sIndividualProgression->checkKillProgression(member, killed, killer);
                    }
                }
            }
            else // no group
            {
                if (!sIndividualProgression->hasCustomProgressionValue(entry))
                    sIndividualProgression->checkKillProgression(killer, killed, killer);
            }
        }
    }

    bool OnPlayerUpdateFishingSkill(Player* player, int32 /*skill*/, int32 /*zone_skill*/, int32 chance, int32 roll) override
    {
        if (!player || !player->IsInWorld() || !chance || !roll)
            return false;

        if (!sIndividualProgression->enabled || !sIndividualProgression->fishingFix)
            return true;

        if (chance < roll)
            return false;

        return true;
    }

    void OnPlayerMapChanged(Player* player) override
    {
        if (!sIndividualProgression->enabled || !player || !player->IsInWorld())
            return;

        if (sIndividualProgression->isNormalAccount(player))
            sIndividualProgression->checkIPProgression(player);

        if (!sIndividualProgression->isBotAccount(player) || sIndividualProgression->BotAccountsEarnPvPTitles)
        {
            sIndividualProgression->AwardEarnedVanillaPvpTitles(player);
            sIndividualProgression->CleanUpVanillaPvpTitles(player);
        }

        sIndividualProgression->CheckAdjustments(player);
    }

    void OnPlayerUpdateZone(Player* player, uint32 /*newZone*/, uint32 newArea) override
    {
        if (!sIndividualProgression->enabled || !player || !player->IsInWorld() || !newArea)
            return;

        sIndividualProgression->checkIPPhasing(player, newArea);
    }

    void OnPlayerUpdateArea(Player* player, uint32 oldArea, uint32 newArea) override
    {
        if (!player || !player->IsInWorld() || !newArea || !oldArea)
            return;

        if (!sIndividualProgression->enabled || player->IsGameMaster())
            return;

        if (newArea == oldArea)
            return;

        uint32 mapid = player->GetMap()->GetId();

        if (mapid && mapid == MAP_OUTLAND) // prevent entering Sun's Reach Harbor in Quel'Danas without proper progression
        {
            if (sIndividualProgression->isNormalAccount(player))
            {
                if (!sIndividualProgression->hasPassedProgression(player, PROGRESSION_TBC_TIER_4) && newArea == 4087) // Sun's Reach Harbor
                {
                    ChatHandler(player->GetSession()).PSendSysMessage("Progression Level Required = |cff00ffff{}|r", PROGRESSION_TBC_TIER_4);

                    TeamId teamId = player->GetTeamId(true);
                    if (teamId == TEAM_ALLIANCE)
                        player->TeleportTo(0, 2270.32f, -5341.56f, 87, 1.34946f); // Light's Hope Chapel
                    else // Horde
                        player->TeleportTo(530, 9373.69f, -7168.46f, 9.17572f, 1.04876f); // Eversong Woods
                }
            }
        }

        sIndividualProgression->checkIPPhasing(player, newArea);
    }

    bool OnPlayerCanEquipItem(Player* player, uint8 /*slot*/, uint16& /*dest*/, Item* pItem, bool /*swap*/, bool not_loading) override
    {
        if (!player || !pItem)
            return false;

        // At login the core mails everything that fails here, so only new gear is stopped.
        if (not_loading && sIndividualProgression->isLockedExpansionGear(player, pItem->GetTemplate()))
        {
            if (!sIndividualProgression->isBotAccount(player))
                ChatHandler(player->GetSession()).SendSysMessage("You have not reached the expansion this item is from.");

            return false;
        }

        if (pItem->GetTemplate()->RequiredHonorRank == 0)
            return true;

        if (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) == 0) // value is 0 player login
            return true;

        switch (pItem->GetTemplate()->RequiredHonorRank)
        {
        case 5:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 5);
            break;
        case 6:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 6);
            break;
        case 7:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 7);
            break;
        case 8:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 8);
            break;
        case 9:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 9);
            break;
        case 10:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 10);
            break;
        case 11:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 11);
            break;
        case 12:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 12);
            break;
        case 13:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 13);
            break;
        case 14:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 14);
            break;
        case 15:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 15);
            break;
        case 16:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 16);
            break;
        case 17:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 17);
            break;
        case 18:
            return (player->GetByteValue(PLAYER_FIELD_BYTES, PLAYER_FIELD_BYTES_OFFSET_LIFETIME_MAX_PVP_RANK) >= 18);
            break;
        default:
            break;
        }
        return true;
    }
};

class IndividualPlayerProgression_AccountScript : public AccountScript
{
public:
    IndividualPlayerProgression_AccountScript() : AccountScript("IndividualProgression_AccountScript") { }

    bool CanAccountCreateCharacter(uint32 accountId, uint8 charRace, uint8 charClass) override
    {
        if (!accountId || !charRace || !charClass)
            return false;

        if ((!sIndividualProgression->enabled) ||
            (charRace != RACE_DRAENEI && charRace != RACE_BLOODELF && charClass != CLASS_DEATH_KNIGHT) ||
            (!sIndividualProgression->tbcRacesProgressionLevel && !sIndividualProgression->deathKnightProgressionLevel))
        {
            return true;
        }

        // Check if the account is a bot or excluded from progression
        if (sIndividualProgression->isBotAccount(accountId) || sIndividualProgression->isExcludedAccount(accountId))
            return true;

        uint8 highestProgression = sIndividualProgression->GetAccountEffectiveProgression(accountId);
        bool allowed = true;
        
        if ((charRace == RACE_DRAENEI || charRace == RACE_BLOODELF) && sIndividualProgression->tbcRacesProgressionLevel != 0)
        {
            if (highestProgression < sIndividualProgression->tbcRacesProgressionLevel)
                allowed = false;
        }
        if (charClass == CLASS_DEATH_KNIGHT && sIndividualProgression->deathKnightProgressionLevel != 0)
        {
            if (highestProgression < sIndividualProgression->deathKnightProgressionLevel)
                allowed = false;
        }
        return allowed;
    }
};

class IndividualPlayerProgression_GroupScript : public GroupScript
{
public:
    IndividualPlayerProgression_GroupScript() : GroupScript("IndividualPlayerProgression_GroupScript") { }

    void OnAddMember(Group* group, ObjectGuid guid) override
    {
        if (!group || !guid)
            return;

        Player* added = ObjectAccessor::FindPlayer(guid);
        if (!added)
            return;

        sIndividualProgression->SyncBotsProgressionToLeader(group);
    }
};

// F14 *player-only* WorldObjectScript observer pilot. Requires the exact
// optional Core hook and an explicit OFF-by-default IP config opt-in.
// This is NOT creature combat concealment or immediate visibility refresh; cached WHO is filtered only when explicitly enabled.
#if defined(COSMIC_F14_OBSERVER_HOOK_VERSION)
class IndividualProgressionF14ObserverScript : public WorldObjectScript
{
public:
    IndividualProgressionF14ObserverScript()
#if defined(COSMIC_F14_WHO_FILTER_HOOK_VERSION)
        : WorldObjectScript("IndividualProgression_F14Observer",
                            {WORLDOBJECTHOOK_ON_WORLD_OBJECT_CAN_BE_SEEN_BY_PLAYER,
                             WORLDOBJECTHOOK_ON_WHO_LIST_ENTRY_CAN_BE_SEEN_BY_PLAYER}) { }
#else
        : WorldObjectScript("IndividualProgression_F14Observer",
                            {WORLDOBJECTHOOK_ON_WORLD_OBJECT_CAN_BE_SEEN_BY_PLAYER}) { }
#endif

    bool OnWorldObjectCanBeSeenByPlayer(Player const* observer, WorldObject const* target) override
    {
        // Every uncertain, unverified or disabled state is visible.
        if (!sIndividualProgression->enabled ||
            !sIndividualProgression->f14ExperimentalRndbotPlayerVisibility ||
            !observer || !target || !target->IsPlayer())
            return true;

        Player const* candidate = target->ToPlayer();
        if (!candidate || candidate == observer || !candidate->IsInWorld() ||
            (candidate->getRace() != RACE_DRAENEI && candidate->getRace() != RACE_BLOODELF) ||
            !candidate->GetSession() || !candidate->GetSession()->IsHeadless() ||
            !sIndividualProgression->HasF14VerifiedRandomBotIdentity(candidate))
            return true;

        // No GM, account-excluded human, altbot or unverified observer denial.
        // Core's own hook additionally bypasses GMs and null-session observers.
        if (!observer->IsInWorld() || !observer->GetSession() ||
            observer->GetSession()->IsHeadless())
            return true;
        Player* viewer = const_cast<Player*>(observer);
        if (!sIndividualProgression->isNormalAccount(viewer))
            return true;

        // Effective stage respects per-character paid expansion entitlements.
        // A normal observer at stage 8 or higher sees the verified RandomBot.
        return sIndividualProgression->GetEffectiveProgression(viewer) >= PROGRESSION_PRE_TBC;
    }

#if defined(COSMIC_F14_WHO_FILTER_HOOK_VERSION)
    bool OnWhoListEntryCanBeSeenByPlayer(Player const* observer, ObjectGuid const& targetGuid,
                                          uint8 targetRace) override
    {
        // WHO is a cached snapshot. Do NOT fetch or dereference the target Player.
        // Reuse only login-verified RandomBot GUID identity; default ALLOW.
        if (!sIndividualProgression->enabled ||
            !sIndividualProgression->f14ExperimentalRndbotPlayerVisibility ||
            !observer || !targetGuid || observer->GetGUID() == targetGuid ||
            (targetRace != RACE_DRAENEI && targetRace != RACE_BLOODELF) ||
            !sIndividualProgression->HasF14VerifiedRandomBotGuid(targetGuid))
            return true;

        // Core's WHO handler also bypasses this hook for GM observers.
        if (!observer->IsInWorld() || !observer->GetSession() ||
            observer->GetSession()->IsHeadless())
            return true;
        Player* viewer = const_cast<Player*>(observer);
        if (!sIndividualProgression->isNormalAccount(viewer))
            return true;

        return sIndividualProgression->GetEffectiveProgression(viewer) >= PROGRESSION_PRE_TBC;
    }
#endif
};
#endif

// A separate C++ class, never the original false-only adapter, implements
// the future positive Core6 policy only under an explicit additional build
// macro; this keeps the old regression and ABI source exactly unchanged.
#if defined(COSMIC_IP_F14_CORE6_POSITIVE_RNDBOT_VIEWER_POLICY_EXPERIMENT) && COSMIC_IP_F14_CORE6_POSITIVE_RNDBOT_VIEWER_POLICY_EXPERIMENT >= 1
#include "IndividualProgressionF14Core6PositiveRndbotAdapter.h"
#endif

// Experimental Core6 ABI adapter ONLY. It is not an F14 policy provider.
// Both newer Core APIs interpret TRUE as HIDE; older IP observer returns TRUE
// to ALLOW, so never forward the legacy Boolean into these callbacks.
// The correct unified IP/Playerbots producer and restoration rights are not
// implemented. This class is entirely absent from ordinary builds.
// On explicit compile-only opt-in, both callbacks STILL always return FALSE.
#if defined(COSMIC_IP_F14_CORE6_ACTOR_WHO_NEGATIVE_ADAPTER_EXPERIMENT) && COSMIC_IP_F14_CORE6_ACTOR_WHO_NEGATIVE_ADAPTER_EXPERIMENT >= 1
class IndividualProgressionF14Core6NegativeActorWhoAdapter final : public WorldObjectScript
{
public:
    IndividualProgressionF14Core6NegativeActorWhoAdapter()
        : WorldObjectScript("IndividualProgression_F14Core6NegativeActorWho",
            {WORLDOBJECTHOOK_ON_F14_VIEWER_PLAYER_SUPPRESSION_QUERY,
             WORLDOBJECTHOOK_ON_F14_WHO_GUID_EXCLUSION_QUERY}) { }

    // New Core6 actor client CREATE/OUT query: TRUE would hide a Player.
    // NO positive identity publication, current-epoch, human rights or
    // previously-hidden restoration proof is supplied yet. Fail visible.
    bool OnF14ShouldSuppressPlayerForViewer(
        Player const* /*viewer*/, Player const* /*actor*/) override
    {
        return false;
    }

    // New Core5 cached WHO query: TRUE would EXCLUDE a WHO row.
    // Older IP OnWhoListEntryCanBeSeenByPlayer uses TRUE=ALLOW and is
    // NOT compatible. The cache itself cannot verify target epoch, account,
    // genuine RandomBot origin or active lifetime; fail visible.
    bool OnF14ShouldExcludeWhoEntryForViewer(
        Player const* /*viewer*/, ObjectGuid const& /*targetGuid*/,
        uint32 /*cachedRace*/) override
    {
        return false;
    }
};
#endif

void AddSC_mod_individual_progression_player()
{
    new IndividualPlayerProgression();
    new IndividualPlayerProgression_GroupScript();
    new IndividualPlayerProgression_AccountScript();
#if defined(COSMIC_IP_F14_CORE6_ACTOR_WHO_NEGATIVE_ADAPTER_EXPERIMENT) && COSMIC_IP_F14_CORE6_ACTOR_WHO_NEGATIVE_ADAPTER_EXPERIMENT >= 1
#if defined(COSMIC_IP_F14_CORE6_POSITIVE_RNDBOT_VIEWER_POLICY_EXPERIMENT) && COSMIC_IP_F14_CORE6_POSITIVE_RNDBOT_VIEWER_POLICY_EXPERIMENT >= 1
    new IndividualProgressionF14Core6PositiveRndbotAdapter();
#else
    new IndividualProgressionF14Core6NegativeActorWhoAdapter();
#endif
#endif
#if defined(COSMIC_F14_OBSERVER_HOOK_VERSION)
    new IndividualProgressionF14ObserverScript();
#endif
}
