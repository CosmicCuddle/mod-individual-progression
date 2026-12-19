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

namespace
{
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
        if (!request || !sConfigMgr->GetOption<bool>("IndividualProgression.NQuestieSync.Enable", false))
            return false;
        auto now = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
        if (!rate.Allow(player->GetGUID().GetRawValue(), now))
            return false;

        // Read only the interactive session owner; no arbitrary target,
        // account lookup, SQL writes or new entitlement interpretation.
        IPNQuestie::State state{
            sIndividualProgression->GetPlayerProgressionFromQuests(player),
            sIndividualProgression->GetEffectiveProgression(player),
            sIndividualProgression->progressionLimit,
            sIndividualProgression->enabled
        };
        auto reply = IPNQuestie::BuildReply(*request, player->GetName(), state);
        if (reply)
        {
            WorldPacket packet;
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
    }
};
}

void AddSC_individual_progression_nquestie_adapter()
{
    new NQuestieProgressionAdapter();
}
