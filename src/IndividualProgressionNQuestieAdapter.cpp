// Isolated N-Questie read-only adapter. No progression writer is modified.
#include "IndividualProgression.h"
#include "IndividualProgressionNQuestieProtocol.h"
#include "Chat.h"
#include "Config.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <chrono>
#include <map>

namespace
{
std::uint64_t Now()
{
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

IPNQuestie::State Snapshot(Player* player, bool rewards, bool compound)
{
    std::uint32_t mask = 0;
    if (rewards)
        for (std::uint32_t stage = 1; stage <= 18; ++stage)
            if (player->GetQuestRewardStatus(66000 + stage))
                mask |= 1u << (stage - 1);
    // Fixed, reviewed AV conditions only. No arbitrary quest-ID requests.
    if (compound)
    {
        if (player->GetQuestRewardStatus(7202)) mask |= 1u << 18;
        if (player->GetQuestRewardStatus(7181)) mask |= 1u << 19;
    }
    return {sIndividualProgression->GetPlayerProgressionFromQuests(player),
        sIndividualProgression->GetEffectiveProgression(player),
        sIndividualProgression->progressionLimit, sIndividualProgression->enabled, mask};
}

bool Enabled()
{
    return sConfigMgr->GetOption<bool>("IndividualProgression.NQuestieSync.Enable", false) &&
        sWorld->getBoolConfig(CONFIG_ADDON_CHANNEL);
}

// The pinned Core processes CMSG_MESSAGECHAT and logout on the world thread;
// OnWorldUpdate is after session/map/CLI work. No writer callbacks or map-thread
// observer are installed. Use only GUID lookup and the current session.
class Subscribers
{
    struct Entry
    {
        ObjectGuid guid;
        WorldSession* session; // identity comparison only; never dereference a stored pointer
        std::string token;
        bool rewards, compound;
        IPNQuestie::State state;
        std::uint64_t renewed;
    };
    std::map<std::uint64_t, Entry> entries;
    std::uint64_t cursor = 0, nextSweep = 0;
    bool sweeping = false;
    static constexpr std::size_t Capacity = 16384;
public:
    void Subscribe(Player* player, WorldSession* session, std::string const& token,
        bool rewards, bool compound, IPNQuestie::State state, std::uint64_t now)
    {
        auto key = player->GetGUID().GetRawValue();
        if (!key || (entries.size() >= Capacity && entries.find(key) == entries.end())) return;
        entries.insert_or_assign(key, Entry{player->GetGUID(), session, token, rewards, compound, state, now});
    }
    void Forget(Player* player)
    {
        if (player) entries.erase(player->GetGUID().GetRawValue());
    }
    void Tick()
    {
        if (entries.empty()) { sweeping = false; cursor = 0; return; }
        if (!Enabled()) { entries.clear(); sweeping = false; cursor = 0; return; }
        auto now = Now();
        if (!sweeping)
        {
            if (now < nextSweep) return;
            nextSweep = now + 5;
            sweeping = true;
            cursor = 0;
        }
        // At most 64 subscription checks per world tick. Sweep resumes by key,
        // so a query/logout between ticks cannot invalidate an iterator.
        for (unsigned i = 0; i < 64; ++i)
        {
            auto it = entries.upper_bound(cursor);
            if (it == entries.end()) { sweeping = false; cursor = 0; break; }
            cursor = it->first;
            auto& sub = it->second;
            if (now >= sub.renewed && now - sub.renewed >= 420)
            {
                entries.erase(it);
                continue;
            }
            Player* player = ObjectAccessor::FindConnectedPlayer(sub.guid);
            if (!player || player->GetSession() != sub.session)
            {
                entries.erase(it);
                continue;
            }
            auto* session = player->GetSession();
            if (!session || session->GetPlayer() != player || session->IsHeadless() ||
                session->PlayerLogout() || !player->IsInWorld() ||
                (player->HasAura(1852) && !player->IsGameMaster())) continue;
            auto state = Snapshot(player, sub.rewards, sub.compound);
            if (IPNQuestie::SameState(state, sub.state)) continue;
            auto hint = IPNQuestie::BuildHint(sub.token, player->GetName());
            if (!hint) continue;
            sub.state = state;
            WorldPacket packet;
            ChatHandler::BuildChatPacket(packet, CHAT_MSG_WHISPER, LANG_ADDON,
                player->GetGUID(), player->GetGUID(), *hint, 0, "", "", 0, false);
            session->SendPacket(&packet);
        }
    }
};
Subscribers subscribers;

class NQuestieProgressionObserver final : public WorldScript
{
public:
    NQuestieProgressionObserver() : WorldScript("IP_NQuestieReadOnlyObserver", {WORLDHOOK_ON_UPDATE}) { }
    void OnUpdate(uint32 /*diff*/) override { subscribers.Tick(); }
};

class NQuestieProgressionAdapter final : public PlayerScript
{
    IPNQuestie::RateGate rate;
public:
    NQuestieProgressionAdapter() : PlayerScript("IP_NQuestieReadOnlyAdapter") { }

    bool OnPlayerCanUseChat(Player* player, uint32 type, uint32 language,
        std::string& msg, Player* receiver) override
    {
        // All other addon traffic and normal chat remain untouched.
        if (type != CHAT_MSG_WHISPER || language != LANG_ADDON || !IPNQuestie::Reserved(msg))
            return true;

        // Consume this exact reserved prefix even while disabled, including
        // client-origin response/hint attempts. Never forward it to a player.
        if (!player || receiver != player || !player->IsInWorld())
            return false;
        WorldSession* session = player->GetSession();
        if (!session || session->GetPlayer() != player || session->IsHeadless() || session->PlayerLogout())
            return false;
        auto request = IPNQuestie::ParseRequest(msg);
        if (!request || !Enabled())
            return false;
        auto now = Now();
        if (!rate.Allow(player->GetGUID().GetRawValue(), now))
            return false;

        // Read only the interactive session owner; no arbitrary target,
        // account lookup, SQL writes or new entitlement interpretation.
        auto state = Snapshot(player, request->rewards, request->compound);
        auto reply = IPNQuestie::BuildReply(*request, player->GetName(), state);
        if (reply)
        {
            WorldPacket packet;
            subscribers.Subscribe(player, session, request->token, request->rewards, request->compound, state, now);
            // Use the GUID overload deliberately: the WorldObject overload
            // chooses SMSG_GM_MESSAGECHAT for accounts with GM chat RBAC.
            // The NQIP1 addon reply must use the ordinary message envelope.
            ChatHandler::BuildChatPacket(packet, CHAT_MSG_WHISPER, LANG_ADDON,
                player->GetGUID(), player->GetGUID(), *reply, 0, "", "", 0, false);
            session->SendPacket(&packet);
        }
        return false;
    }

    void OnPlayerLogout(Player* player) override
    {
        if (player) rate.Forget(player->GetGUID().GetRawValue());
        subscribers.Forget(player);
    }
};
}

void AddSC_individual_progression_nquestie_adapter()
{
    new NQuestieProgressionAdapter();
    new NQuestieProgressionObserver();
}
