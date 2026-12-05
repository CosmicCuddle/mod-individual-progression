/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Affero General Public License as published by the
 * Free Software Foundation; either version 3 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "InstanceScript.h"
#include "ScriptMgr.h"
#include "ScriptedCreature.h"
#include "GameObjectAI.h"
#include "TemporarySummon.h"
#include "Cell.h"
#include "CellImpl.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "ObjectDefines.h"
#include "ObjectMgr.h"
#include "molten_core.h"

#include "ProgressionSystem.h"
#include "AqualQuintessencePolicy.h"
#include "Chat.h"
#include "Group.h"
#include "Item.h"
#include "Player.h"
#include "Spell.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "WorldSession.h"
#include <sstream>

MinionData const minionData[] =
        {
                { NPC_FIRESWORN,                DATA_GARR },
                { NPC_FLAMEWALKER,              DATA_GEHENNAS },
                { NPC_FLAMEWALKER_PROTECTOR,    DATA_LUCIFRON },
                { NPC_FLAMEWALKER_PRIEST,       DATA_SULFURON },
                { NPC_FLAMEWALKER_HEALER,       DATA_MAJORDOMO_EXECUTUS },
                { NPC_FLAMEWALKER_ELITE,        DATA_MAJORDOMO_EXECUTUS },
                { 0, 0 } // END
        };

struct MCBossObject
{
    uint32 bossId;
    uint32 runeId;
    uint32 circleId;
};

constexpr uint8 MAX_MC_LINKED_BOSS_OBJ = 7;
MCBossObject const linkedBossObjData[MAX_MC_LINKED_BOSS_OBJ]=
        {
                { DATA_MAGMADAR,    GO_RUNE_KRESS,      GO_CIRCLE_MAGMADAR  },
                { DATA_GEHENNAS,    GO_RUNE_MOHN,       GO_CIRCLE_GEHENNAS  },
                { DATA_GARR,        GO_RUNE_BLAZ,       GO_CIRCLE_GARR      },
                { DATA_SHAZZRAH,    GO_RUNE_MAZJ,       GO_CIRCLE_SHAZZRAH  },
                { DATA_GEDDON,      GO_RUNE_ZETH,       GO_CIRCLE_GEDDON    },
                { DATA_GOLEMAGG,    GO_RUNE_THERI,      GO_CIRCLE_GOLEMAGG  },
                { DATA_SULFURON,    GO_RUNE_KORO,       GO_CIRCLE_SULFURON  },
        };

constexpr uint8 SAY_SPAWN = 1;
constexpr uint32 SPELL_AQUAL_QUINTESSENCE = 21358;

namespace
{
    bool AqualEnabled()
    {
        return sConfigMgr->GetOption<bool>("IP.AqualQuintessence.Enable", false) &&
            sConfigMgr->GetOption<int>("IndividualProgression.MoltenCore.ManualRuneHandling", 1) == 1;
    }

    bool RealParticipant(Player const* player)
    {
        return player && player->GetSession() && !player->GetSession()->IsHeadless();
    }

    unsigned RuneIndex(uint32 entry)
    {
        for (unsigned i = 0; i < MAX_MC_LINKED_BOSS_OBJ; ++i)
            if (linkedBossObjData[i].runeId == entry)
                return i;
        return MAX_MC_LINKED_BOSS_OBJ;
    }

    // Scope is held only during the native Open Lock effect, never across
    // casts, map ticks or delayed callbacks. A direct click has no permit.
    struct AqualEffectPermit
    {
        Player* player;
        GameObject* rune;
        bool consumed = false;
        bool completed = false;
    };
    thread_local AqualEffectPermit* activeAqualEffect = nullptr;

    struct ScopedAqualEffect
    {
        AqualEffectPermit permit;
        AqualEffectPermit* previous;
        ScopedAqualEffect(Player* player, GameObject* rune)
            : permit{player, rune, false}, previous(activeAqualEffect)
        {
            activeAqualEffect = &permit;
        }
        ~ScopedAqualEffect() { activeAqualEffect = previous; }
        ScopedAqualEffect(ScopedAqualEffect const&) = delete;
        ScopedAqualEffect& operator=(ScopedAqualEffect const&) = delete;
    };
}


class instance_molten_core_60_1_A : public InstanceMapScript
{
public:
    instance_molten_core_60_1_A() : InstanceMapScript(MCScriptName, 409) {}

    struct instance_molten_core_InstanceMapScript : public InstanceScript
    {
        instance_molten_core_InstanceMapScript(Map* map) : InstanceScript(map)
        {
            SetBossNumber(MAX_ENCOUNTER);
            LoadMinionData(minionData);
        }

        void OnPlayerEnter(Player* player) override
        {
            if (UsesAqualAllowances() && !_aqual.Frozen() && ObserveRaid(player))
                SaveToDB();
            if (CheckMajordomoExecutus())
            {
                SummonMajordomoExecutus();
            }
        }

        void OnCreatureCreate(Creature* creature) override
        {
            switch (creature->GetEntry())
            {
                case NPC_GOLEMAGG_THE_INCINERATOR:
                {
                    _golemaggGUID = creature->GetGUID();
                    break;
                }
                case NPC_CORE_RAGER:
                {
                    _golemaggMinionsGUIDS.insert(creature->GetGUID());
                    break;
                }
                case NPC_MAJORDOMO_EXECUTUS:
                {
                    _majordomoExecutusGUID = creature->GetGUID();
                    break;
                }
                case NPC_GARR:
                {
                    _garrGUID = creature->GetGUID();
                    break;
                }
                case NPC_RAGNAROS:
                {
                    _ragnarosGUID = creature->GetGUID();
                    break;
                }
                case NPC_FIRESWORN:
                case NPC_FLAMEWALKER:
                case NPC_FLAMEWALKER_PROTECTOR:
                case NPC_FLAMEWALKER_PRIEST:
                case NPC_FLAMEWALKER_HEALER:
                case NPC_FLAMEWALKER_ELITE:
                {
                    AddMinion(creature, true);
                    break;
                }
            }
        }

        void OnCreatureRemove(Creature* creature) override
        {
            switch (creature->GetEntry())
            {
                case NPC_FIRESWORN:
                {
                    AddMinion(creature, false);
                    break;
                }
                case NPC_FLAMEWALKER:
                case NPC_FLAMEWALKER_PROTECTOR:
                case NPC_FLAMEWALKER_PRIEST:
                case NPC_FLAMEWALKER_HEALER:
                case NPC_FLAMEWALKER_ELITE:
                {
                    AddMinion(creature, false);
                    break;
                }
            }
        }

        void OnGameObjectCreate(GameObject* go) override
        {
            switch (go->GetEntry())
            {
                case GO_CACHE_OF_THE_FIRELORD:
                {
                    _cacheOfTheFirelordGUID = go->GetGUID();
                    break;
                }
                case GO_CIRCLE_GEDDON:
                case GO_CIRCLE_GARR:
                case GO_CIRCLE_GEHENNAS:
                case GO_CIRCLE_GOLEMAGG:
                case GO_CIRCLE_MAGMADAR:
                case GO_CIRCLE_SHAZZRAH:
                case GO_CIRCLE_SULFURON:
                {
                    for (uint8 i = 0; i < MAX_MC_LINKED_BOSS_OBJ; ++i)
                    {
                        if (linkedBossObjData[i].circleId != go->GetEntry())
                        {
                            continue;
                        }

                        if (UsesAqualAllowances()
                            ? (_aqual.RuneMask() & (1u << i)) != 0
                            : GetBossState(linkedBossObjData[i].bossId) == DONE)
                        {
                            go->DespawnOrUnsummon();
                        }
                        else
                        {
                            _circlesGUIDs[linkedBossObjData[i].bossId] = go->GetGUID();
                        }
                    }

                    break;
                }
                case GO_RUNE_KRESS:
                case GO_RUNE_MOHN:
                case GO_RUNE_BLAZ:
                case GO_RUNE_MAZJ:
                case GO_RUNE_ZETH:
                case GO_RUNE_THERI:
                case GO_RUNE_KORO:
                {
                    for (uint8 i = 0; i < MAX_MC_LINKED_BOSS_OBJ; ++i)
                    {
                        if (linkedBossObjData[i].runeId != go->GetEntry())
                        {
                            continue;
                        }

                        if (UsesAqualAllowances())
                        {
                            bool const doused = (_aqual.RuneMask() & (1u << i)) != 0;
                            bool const defeated = GetBossState(linkedBossObjData[i].bossId) == DONE;
                            _runesGUIDs[linkedBossObjData[i].bossId] = go->GetGUID();
                            _runeStatus[go->GetEntry()] = doused;
                            if (defeated)
                                go->SetGoState(GO_STATE_ACTIVE);
                            go->ApplyModFlag(GAMEOBJECT_FLAGS, GO_FLAG_NOT_SELECTABLE,
                                !defeated || doused || _aqualInvalid);
                            continue;
                        }

                        if (GetBossState(linkedBossObjData[i].bossId) == DONE)
                        {
                            go->SetGoState(GO_STATE_ACTIVE);
                            _runeStatus[go->GetEntry()] = true;
                        }
                        else
                        {
                            _runesGUIDs[linkedBossObjData[i].bossId] = go->GetGUID();
                            _runeStatus[go->GetEntry()] = false;
                        }
                    }
                    break;
                }
                case GO_LAVA_STEAM:
                {
                    _lavaSteamGUID = go->GetGUID();
                    break;
                }
                case GO_LAVA_SPLASH:
                {
                    _lavaSplashGUID = go->GetGUID();
                    break;
                }
                case GO_LAVA_BURST:
                {
                    if (Creature* ragnaros = instance->GetCreature(_ragnarosGUID))
                    {
                        ragnaros->AI()->SetGUID(go->GetGUID(), GO_LAVA_BURST);
                    }
                    break;
                }
            }
        }

        ObjectGuid GetGuidData(uint32 type) const override
        {
            switch (type)
            {
                case DATA_GOLEMAGG:
                    return _golemaggGUID;
                case DATA_MAJORDOMO_EXECUTUS:
                    return _majordomoExecutusGUID;
                case DATA_GARR:
                    return _garrGUID;
                case DATA_LAVA_STEAM:
                    return _lavaSteamGUID;
                case DATA_LAVA_SPLASH:
                    return _lavaSplashGUID;
                case DATA_RAGNAROS:
                    return _ragnarosGUID;
            }

            return ObjectGuid::Empty;
        }

        bool SetBossState(uint32 bossId, EncounterState state) override
        {
            if (!InstanceScript::SetBossState(bossId, state))
            {
                return false;
            }

            if (bossId == DATA_MAJORDOMO_EXECUTUS && state == DONE)
            {
                DoRespawnGameObject(_cacheOfTheFirelordGUID, 7 * DAY);
            }
            else if (bossId == DATA_GOLEMAGG)
            {
                switch (state)
                {
                    case NOT_STARTED:
                    case FAIL:
                    {
                        if (!_golemaggMinionsGUIDS.empty())
                        {
                            for (ObjectGuid const& minionGuid : _golemaggMinionsGUIDS)
                            {
                                Creature* minion = instance->GetCreature(minionGuid);
                                if (minion && minion->isDead())
                                {
                                    minion->Respawn();
                                }
                            }
                        }
                        break;
                    }
                    case IN_PROGRESS:
                    {
                        if (!_golemaggMinionsGUIDS.empty())
                        {
                            for (ObjectGuid const& minionGuid : _golemaggMinionsGUIDS)
                            {
                                if (Creature* minion = instance->GetCreature(minionGuid))
                                {
                                    minion->AI()->DoZoneInCombat(nullptr, 150.0f);
                                }
                            }
                        }
                        break;
                    }
                    case DONE:
                    {
                        if (!_golemaggMinionsGUIDS.empty())
                        {
                            for (ObjectGuid const& minionGuid : _golemaggMinionsGUIDS)
                            {
                                if (Creature* minion = instance->GetCreature(minionGuid))
                                {
                                    minion->CastSpell(minion, SPELL_CORE_RAGER_QUIET_SUICIDE, true);
                                }
                            }
                            _golemaggMinionsGUIDS.clear();
                        }
                        break;
                    }
                    default:
                        break;
                }
            }
            // Capture participants before a successful rune can freeze the roster.
            if (UsesAqualAllowances() && state == DONE && bossId < DATA_MAJORDOMO_EXECUTUS)
            {
                if (!_aqual.Frozen())
                {
                    bool changed = false;
                    for (auto const& member : instance->GetPlayers())
                        changed = ObserveRaid(member.GetSource()) || changed;
                    if (changed)
                        SaveToDB();
                }
                for (unsigned i = 0; i < MAX_MC_LINKED_BOSS_OBJ; ++i)
                {
                    if (linkedBossObjData[i].bossId != bossId)
                        continue;
                    if (GameObject* rune = instance->GetGameObject(_runesGUIDs[bossId]))
                    {
                        rune->SetGoState(GO_STATE_ACTIVE);
                        rune->ApplyModFlag(GAMEOBJECT_FLAGS, GO_FLAG_NOT_SELECTABLE,
                            _aqualInvalid || (_aqual.RuneMask() & (1u << i)) != 0);
                    }
                    break;
                }
                return true;
            }
            // Perform needed checks for Majordomu
            if (bossId < DATA_MAJORDOMO_EXECUTUS && state == DONE)
            {
                if (GameObject* rune = instance->GetGameObject(_runesGUIDs[bossId]))
                {
                    if (sConfigMgr->GetOption<int>("IndividualProgression.MoltenCore.ManualRuneHandling", 1) == 1)
                    {
                        if (GameObject* circle = instance->GetGameObject(_circlesGUIDs[bossId]))
                        {
                            rune->SetGoState(GO_STATE_ACTIVE);
                            rune->RemoveFlag(GAMEOBJECT_FLAGS, GO_FLAG_NOT_SELECTABLE);

                            if (_runeStatus[rune->GetEntry()] == true)
                            {
                                circle->DespawnOrUnsummon();
                                _circlesGUIDs[bossId].Clear();
                            }
                        }
                    }
                    else
                    {
                        if (GameObject* circle = instance->GetGameObject(_circlesGUIDs[bossId]))
                        {
                            circle->DespawnOrUnsummon();
                            _circlesGUIDs[bossId].Clear();
                        }

                        rune->SetGoState(GO_STATE_ACTIVE);

                        if (CheckMajordomoExecutus())
                        {
                            SummonMajordomoExecutus();
                        }
                    }

                    _runesGUIDs[bossId].Clear();
                }
            }

            return true;
        }

        void SetData(uint32 index, uint32 data) override
        {
            if (index == DATA_RUNE_STATUS && !UsesAqualAllowances())
            {
                _runeStatus[data] = true;
            }
        }

        void DoAction(int32 action) override
        {
            if (action == ACTION_RESET_GOLEMAGG_ENCOUNTER)
            {
                if (Creature* golemagg = instance->GetCreature(_golemaggGUID))
                {
                    golemagg->AI()->EnterEvadeMode();
                }

                if (!_golemaggMinionsGUIDS.empty())
                {
                    for (ObjectGuid const& minionGuid : _golemaggMinionsGUIDS)
                    {
                        if (Creature* minion = instance->GetCreature(minionGuid))
                        {
                            minion->AI()->EnterEvadeMode();
                        }
                    }
                }
            }
            else if (action == ACTION_CHECK_RUNES)
            {
                if (CheckMajordomoExecutus())
                {
                    SummonMajordomoExecutus();
                }
            }
        }

        void SummonMajordomoExecutus()
        {
            if (instance->GetCreature(_majordomoExecutusGUID))
            {
                return;
            }

            if (GetBossState(DATA_MAJORDOMO_EXECUTUS) != DONE)
            {
                if (Creature* creature = instance->SummonCreature(NPC_MAJORDOMO_EXECUTUS, MajordomoSummonPos))
                {
                    creature->AI()->Talk(SAY_SPAWN);
                }
            }
            else
            {
                instance->SummonCreature(NPC_MAJORDOMO_EXECUTUS, MajordomoRagnaros);
            }
        }

        bool CheckMajordomoExecutus() const
        {
            if (GetBossState(DATA_RAGNAROS) == DONE)
            {
                return false;
            }

            for (uint8 i = 0; i < DATA_MAJORDOMO_EXECUTUS; ++i)
            {
                if (i == DATA_LUCIFRON)
                {
                    continue;
                }

                if (GetBossState(i) != DONE)
                {
                    return false;
                }
            }

            // Prevent spawning if Ragnaros is present
            if (instance->GetCreature(_ragnarosGUID))
            {
                return false;
            }

            if (sConfigMgr->GetOption<int>("IndividualProgression.MoltenCore.ManualRuneHandling", 1) == 1)
            {
                return CheckFirelordRunes();
            }
			else
			{
                return true;
			}
        }

        bool CheckFirelordRunes() const
        {
            if (UsesAqualAllowances())
                return !_aqualInvalid && _aqual.RuneMask() == ((1u << MAX_MC_LINKED_BOSS_OBJ) - 1);
            for (auto const& status : _runeStatus)
            {
                if (!status.second)
                {
                    return false;
                }
            }

            return true;
        }


        bool UsesAqualAllowances() const
        {
            return AqualEnabled() && !_aqualLegacy;
        }

        bool ObserveRaid(Player* player)
        {
            if (_aqual.Frozen() || _aqualInvalid || !RealParticipant(player))
                return false;
            bool changed = false;
            auto observe = [&](Player const* member)
            {
                if (!RealParticipant(member))
                    return;
                auto id = member->GetGUID().GetCounter();
                if (std::find(_aqualRoster.begin(), _aqualRoster.end(), id) != _aqualRoster.end())
                    return;
                if (_aqualRoster.size() >= IPAqualQuintessence::MaxRaidMembers)
                {
                    // A changed roster must never silently enlarge the budget.
                    _aqualInvalid = true;
                    changed = true;
                    return;
                }
                _aqualRoster.push_back(id);
                changed = true;
            };
            observe(player);
            if (Group* group = player->GetGroup())
                for (GroupReference* member = group->GetFirstMember(); member; member = member->next())
                    observe(member->GetSource());
            return changed;
        }

        bool CanDouse(Player* player, GameObject* go)
        {
            if (!UsesAqualAllowances() || _aqualInvalid || !RealParticipant(player) ||
                !go || player->GetMap() != instance || go->GetMap() != instance ||
                !player->IsAlive() || !go->isSpawned() ||
                go->HasFlag(GAMEOBJECT_FLAGS, GO_FLAG_NOT_SELECTABLE))
                return false;
            unsigned const index = RuneIndex(go->GetEntry());
            if (index >= MAX_MC_LINKED_BOSS_OBJ ||
                GetBossState(linkedBossObjData[index].bossId) != DONE)
                return false;
            auto const tracked = _runesGUIDs.find(linkedBossObjData[index].bossId);
            if (tracked == _runesGUIDs.end() || tracked->second != go->GetGUID())
                return false;
            if (ObserveRaid(player))
                SaveToDB();
            if (_aqualInvalid)
                return false;
            if (_aqual.Frozen())
                return _aqual.CanDouse(player->GetGUID().GetCounter(), index, true);
            IPAqualQuintessence::Allowances candidate;
            return candidate.Freeze(_aqualRoster) &&
                candidate.CanDouse(player->GetGUID().GetCounter(), index, true);
        }

        unsigned RemainingAqualUses(Player const* player) const
        {
            return _aqual.Remaining(player->GetGUID().GetCounter());
        }

        bool CommitDouse(Player* player, GameObject* go)
        {
            if (!CanDouse(player, go))
                return false;
            unsigned const index = RuneIndex(go->GetEntry());
            if (!_aqual.Frozen() && !_aqual.Freeze(_aqualRoster))
                return false;
            if (!_aqual.RecordSuccessfulDouse(player->GetGUID().GetCounter(), index, true))
                return false;
            _runeStatus[go->GetEntry()] = true;
            go->SetFlag(GAMEOBJECT_FLAGS, GO_FLAG_NOT_SELECTABLE);
            GameObject* circle = go->GetLinkedTrap();
            if (!circle)
                circle = instance->GetGameObject(_circlesGUIDs[linkedBossObjData[index].bossId]);
            if (circle)
                circle->DespawnOrUnsummon();
            _circlesGUIDs[linkedBossObjData[index].bossId].Clear();
            SaveToDB();
            ChatHandler(player->GetSession()).PSendSysMessage(
                "Aqual Quintessence: {} allocated charges remaining for this raid.",
                _aqual.Remaining(player->GetGUID().GetCounter()));
            DoAction(ACTION_CHECK_RUNES);
            return true;
        }

        void WriteSaveDataMore(std::ostringstream& data) override
        {
            // Disabled or previously progressed lockouts keep legacy handling.
            if (!AqualEnabled() || _aqualLegacy)
            {
                data << "AQ1 0 ";
                return;
            }
            if (_aqualInvalid)
            {
                data << "AQ1 3 ";
                return;
            }
            if (_aqual.Frozen())
            {
                data << "AQ1 2 " << _aqual.RuneMask() << ' ' << _aqual.Shares().size() << ' ';
                for (auto const& share : _aqual.Shares())
                    data << share.character << ' ' << share.allowance << ' ' << share.used << ' ';
            }
            else
            {
                data << "AQ1 1 " << _aqualRoster.size() << ' ';
                for (auto id : _aqualRoster)
                    data << id << ' ';
            }
        }

        void ReadSaveDataMore(std::istringstream& data) override
        {
            std::string tag;
            if (!(data >> tag))
            {
                // Pre-feature progressed lockouts cannot reconstruct old douses.
                for (unsigned i = 0; i < MAX_ENCOUNTER; ++i)
                    if (GetBossState(i) == DONE)
                        _aqualLegacy = true;
                return;
            }
            unsigned mode = 0;
            if (tag != "AQ1" || !(data >> mode))
            {
                _aqualInvalid = true;
                return;
            }
            if (mode == 0)
            {
                _aqualLegacy = true;
                return;
            }
            if (mode == 1)
            {
                unsigned count = 0;
                if (!(data >> count) || count > IPAqualQuintessence::MaxRaidMembers)
                {
                    _aqualInvalid = true;
                    return;
                }
                for (unsigned i = 0; i < count; ++i)
                {
                    IPAqualQuintessence::CharacterId id = 0;
                    if (!(data >> id) || !id ||
                        std::find(_aqualRoster.begin(), _aqualRoster.end(), id) != _aqualRoster.end())
                    {
                        _aqualInvalid = true;
                        return;
                    }
                    _aqualRoster.push_back(id);
                }
                return;
            }
            if (mode == 2)
            {
                unsigned mask = 0, count = 0;
                std::vector<IPAqualQuintessence::Share> shares;
                if (!(data >> mask >> count) || count == 0 || count > IPAqualQuintessence::MaxRaidMembers)
                {
                    _aqualInvalid = true;
                    return;
                }
                for (unsigned i = 0; i < count; ++i)
                {
                    IPAqualQuintessence::Share share;
                    if (!(data >> share.character >> share.allowance >> share.used))
                    {
                        _aqualInvalid = true;
                        return;
                    }
                    shares.push_back(share);
                }
                _aqualInvalid = !_aqual.Restore(shares, mask);
                for (unsigned i = 0; i < MAX_MC_LINKED_BOSS_OBJ; ++i)
                    if ((mask & (1u << i)) && GetBossState(linkedBossObjData[i].bossId) != DONE)
                        _aqualInvalid = true;
                return;
            }
            _aqualInvalid = true;
        }

    private:
        IPAqualQuintessence::Allowances _aqual;
        std::vector<IPAqualQuintessence::CharacterId> _aqualRoster;
        bool _aqualLegacy = false;
        bool _aqualInvalid = false;
        std::unordered_map<uint32 /*bossid*/, ObjectGuid /*circleGUID*/> _circlesGUIDs;
        std::unordered_map<uint32/*bossid*/, ObjectGuid/*runeGUID*/> _runesGUIDs;
        std::unordered_map<uint32 /*bossid*/, bool /*status*/> _runeStatus;

        // Golemagg encounter related
        ObjectGuid _golemaggGUID;
        GuidSet _golemaggMinionsGUIDS;

        // Ragnaros encounter related
        ObjectGuid _ragnarosGUID;
        ObjectGuid _lavaSteamGUID;
        ObjectGuid _lavaSplashGUID;

        ObjectGuid _majordomoExecutusGUID;
        ObjectGuid _cacheOfTheFirelordGUID;
        ObjectGuid _garrGUID;
        ObjectGuid _magmadarGUID;
    };

    InstanceScript* GetInstanceScript(InstanceMap* map) const override
    {
        return new instance_molten_core_InstanceMapScript(map);
    }
};

namespace
{
    using AqualInstance = instance_molten_core_60_1_A::instance_molten_core_InstanceMapScript;

    AqualInstance* GetAqualInstance(GameObject* go)
    {
        return go && go->GetMapId() == 409
            ? dynamic_cast<AqualInstance*>(go->GetInstanceScript()) : nullptr;
    }

    bool ValidQuintessence(Player* player, Item* item)
    {
        return RealParticipant(player) && item && item->GetOwnerGUID() == player->GetGUID() &&
            (item->GetEntry() == 17333 || item->GetEntry() == 22754) &&
            player->HasItemCount(item->GetEntry(), 1, false);
    }
}

class spell_ip_aqual_quintessence : public SpellScript
{
    PrepareSpellScript(spell_ip_aqual_quintessence);

    SpellCastResult CheckCast()
    {
        GameObject* go = GetExplTargetGObj();
        AqualInstance* mc = GetAqualInstance(go);
        if (!mc || !mc->UsesAqualAllowances() || RuneIndex(go->GetEntry()) >= MAX_MC_LINKED_BOSS_OBJ)
            return SPELL_CAST_OK;
        Player* player = GetCaster()->ToPlayer();
        if (GetSpell()->GetSpellInfo()->Speed != 0.0f || GetSpell()->GetSpellInfo()->IsChanneled())
            return SPELL_FAILED_BAD_TARGETS;
        if (!ValidQuintessence(player, GetCastItem()) || !mc->CanDouse(player, go))
        {
            if (player && player->GetSession())
                ChatHandler(player->GetSession()).SendSysMessage(
                    "You have no allocated Aqual Quintessence charges available for this rune in this raid.");
            return SPELL_FAILED_DONT_REPORT;
        }
        return SPELL_CAST_OK;
    }

    void PreserveVialUntilSuccessfulFinalUse()
    {
        GameObject* go = GetExplTargetGObj();
        AqualInstance* mc = GetAqualInstance(go);
        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        Item* item = GetCastItem();
        if (mc && mc->UsesAqualAllowances() && RuneIndex(go->GetEntry()) < MAX_MC_LINKED_BOSS_OBJ &&
            ValidQuintessence(player, item) &&
            IPAqualQuintessence::PreservePhysicalCharge(true, item->GetEntry(),
                GetSpell()->GetSpellInfo()->Speed == 0.0f && !GetSpell()->GetSpellInfo()->IsChanneled(),
                false, 0))
            GetSpell()->SetCastItemConsumptionSuppressed(true);
    }

    void HandleOpenLock(SpellEffIndex index)
    {
        GameObject* go = GetHitGObj();
        AqualInstance* mc = GetAqualInstance(go);
        if (!mc || !mc->UsesAqualAllowances() || RuneIndex(go->GetEntry()) >= MAX_MC_LINKED_BOSS_OBJ)
            return;
        PreventHitDefaultEffect(index);
        Player* player = GetCaster()->ToPlayer();
        if (!ValidQuintessence(player, GetCastItem()) || !mc->CanDouse(player, go))
            return;
        ScopedAqualEffect scope(player, go);
        // Reuse native lock validation and native gossip dispatch.
        GetSpell()->EffectOpenLock(index);
        // Only a committed final use restores the ordinary native decrement.
        // Eternal Quintessence is not affected by this physical-item override.
        if (scope.permit.completed && GetCastItem() && GetCastItem()->GetEntry() == 17333)
            GetSpell()->SetCastItemConsumptionSuppressed(
                IPAqualQuintessence::PreservePhysicalCharge(true, GetCastItem()->GetEntry(),
                    true, true, mc->RemainingAqualUses(player)));
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_ip_aqual_quintessence::CheckCast);
        OnCast += SpellCastFn(spell_ip_aqual_quintessence::PreserveVialUntilSuccessfulFinalUse);
        OnEffectHitTarget += SpellEffectFn(spell_ip_aqual_quintessence::HandleOpenLock,
            EFFECT_ALL, SPELL_EFFECT_OPEN_LOCK);
    }
};

class go_firelord_rune : public GameObjectScript
{
public:
    go_firelord_rune() : GameObjectScript("go_firelord_rune") { }

    bool OnGossipHello(Player* player, GameObject* go) override
    {
        AqualInstance* mc = GetAqualInstance(go);
        // A wrong instance-script binding must not fall through to a free
        // douse while this feature is configured on.
        if (AqualEnabled() && go->GetMapId() == 409 && !mc)
            return true;
        if (mc && mc->UsesAqualAllowances())
        {
            if (!activeAqualEffect || activeAqualEffect->consumed ||
                activeAqualEffect->player != player || activeAqualEffect->rune != go)
                return true;
            activeAqualEffect->consumed = true;
            if (!mc->CommitDouse(player, go))
                return true;
            activeAqualEffect->completed = true;
            if (player->GetSpellCooldownDelay(SPELL_AQUAL_QUINTESSENCE))
            {
                int32 cooldownredux = sConfigMgr->GetOption<int>("IndividualProgression.MoltenCore.AqualEssenceCooldownReduction", 0);
                player->ModifySpellCooldown(SPELL_AQUAL_QUINTESSENCE, -(cooldownredux * MINUTE * IN_MILLISECONDS));
            }
            return true;
        }
        go->SetFlag(GAMEOBJECT_FLAGS, GO_FLAG_NOT_SELECTABLE);

        if (GameObject* circle = go->GetLinkedTrap())
        {
            circle->DespawnOrUnsummon();
        }

        if (InstanceScript* instance = go->GetInstanceScript())
        {
            instance->SetData(DATA_RUNE_STATUS, go->GetEntry());
            instance->DoAction(ACTION_CHECK_RUNES);
        }

        if (uint32 cooldown = player->GetSpellCooldownDelay(SPELL_AQUAL_QUINTESSENCE))
        {
            int32 cooldownredux = sConfigMgr->GetOption<int>("IndividualProgression.MoltenCore.AqualEssenceCooldownReduction", 0);
            player->ModifySpellCooldown(SPELL_AQUAL_QUINTESSENCE, -(cooldownredux * MINUTE * IN_MILLISECONDS));
        }

        return true;
    }
};

void AddSC_instance_molten_core_60_1_A()
{
    new instance_molten_core_60_1_A();
    new go_firelord_rune();
    RegisterSpellScript(spell_ip_aqual_quintessence);
}
