// CosmicCuddle: capital-only trial, deliberately no expansion-gate activation.
#include "IndividualProgressionCapitalReputation.h"
#include "IndividualProgression.h"
#include <cmath>
#include <mutex>
#if defined(COSMIC_REP_CAPITAL_HOOK_VERSION) && COSMIC_REP_CAPITAL_HOOK_VERSION >= 1
#include "IndividualProgressionReputationVanillaQuestData.h"
#include "IndividualProgressionCapitalClassicGrey.h"
#include "IndividualProgressionCapitalGreyExceptions.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "QuestDef.h"
#include <algorithm>
#endif
namespace IndividualProgressionCapitalReputation
{
namespace Policy = IndividualProgressionCapitalReputationPolicy;
namespace
{
std::mutex trialMutex;
Policy::Trial trial;
}
bool ConfigureTrial(bool balance, float cityQuestRate)
{
    bool const valid = std::isfinite(cityQuestRate) && cityQuestRate >= 0.f && cityQuestRate <= 1.f;
    std::lock_guard<std::mutex> lock(trialMutex);
    trial = {balance, valid ? cityQuestRate : 0.75f};
    return valid;
}
#if defined(COSMIC_REP_CAPITAL_HOOK_VERSION) && COSMIC_REP_CAPITAL_HOOK_VERSION >= 1
namespace
{
bool ReviewedVanilla(uint32 id, uint32 destination)
{
    namespace Data = IndividualProgressionReputationVanillaQuestData;
    if (!Policy::OriginalCity(destination) || !id)
        return false;
    auto const it = std::lower_bound(Data::Rows.begin(), Data::Rows.end(), id,
        [](Data::Row const& row, uint32 key) { return row.id < key; });
    Quest const* quest = sObjectMgr->GetQuestTemplate(id);
    if (!quest || quest->GetQuestId() != id || quest->GetQuestLevel() <= 0 || quest->GetQuestLevel() > 60)
        return false;
    static_assert(QUEST_REPUTATIONS_COUNT == 5, "REP quest reward slot layout changed");
    namespace Exceptions = IndividualProgressionCapitalGreyExceptions;
    std::array<Exceptions::Reward, 5> rewards{};
    for (std::size_t i = 0; i < rewards.size(); ++i)
        rewards[i] = {quest->RewardFactionId[i], quest->RewardFactionValueId[i], quest->RewardFactionValueIdOverride[i]};
    if (Exceptions::Matches(id, quest->GetTitle(), quest->GetQuestLevel(),
            quest->GetZoneOrSort(), destination, rewards))
        return true;
    namespace Classic = IndividualProgressionCapitalClassicGrey;
    if (quest->GetQuestLevel() <= 51)
    {
        if (auto const* row = Classic::Find(id, destination))
        {
            unsigned count = 0;
            for (std::size_t i = 0; i < QUEST_REPUTATIONS_COUNT; ++i)
                if (quest->RewardFactionId[i] == destination)
                    ++count;
            if (count == 1 && row->slot < QUEST_REPUTATIONS_COUNT &&
                quest->RewardFactionId[row->slot] == destination &&
                Classic::Matches(row, Classic::TitleHash(quest->GetTitle()), row->slot,
                    quest->RewardFactionValueId[row->slot], quest->RewardFactionValueIdOverride[row->slot]))
                return true;
        }
    }
    if (it == Data::Rows.end() || it->id != id)
        return false;
    unsigned matches = 0;
    for (std::size_t i = 0; i < QUEST_REPUTATIONS_COUNT; ++i)
    {
        int32 const expected = quest->RewardFactionId[i] ? it->overrides[i] : 0;
        if (quest->RewardFactionValueIdOverride[i] != expected)
            return false;
        if (quest->RewardFactionId[i] == destination)
        {
            if (expected <= 0)
                return false;
            ++matches;
        }
    }
    return matches == 1;
}
}
bool Evaluate(Player* player, ReputationRewardContext const& context, uint32 primary,
    uint32 destination, bool incremental, bool spillover, float& amount)
{
    if (!player || !sIndividualProgression->enabled || !Policy::City(destination))
        return true;
    Policy::Trial settings;
    {
        std::lock_guard<std::mutex> lock(trialMutex);
        settings = trial;
    }
    Policy::Kind kind = Policy::Kind::Unknown;
    if (context.OriginalFaction == primary)
    {
        switch (context.Kind)
        {
            case ReputationRewardKind::Quest: kind = Policy::Kind::Quest; break;
            case ReputationRewardKind::Creature: kind = Policy::Kind::Creature; break;
            case ReputationRewardKind::Spell: kind = Policy::Kind::Spell; break;
            default: break;
        }
    }
    bool reviewed = false;
    if (settings.balance && incremental && !spillover && primary == destination && amount > 0 &&
        kind == Policy::Kind::Quest && context.GreyQuest && Policy::OriginalCity(destination))
    {
        reviewed = ReviewedVanilla(context.SourceId, destination);
        if (!reviewed)
            LOG_DEBUG("module", "REP capital trial: unresolved grey quest {} faction {}; ordinary rate pending review",
                context.SourceId, destination);
    }
    float const current = incremental ? 0.f : static_cast<float>(player->GetReputationMgr().GetReputation(destination));
    auto const result = Policy::Evaluate({primary, destination, kind, true, incremental,
        spillover, context.GreyQuest, reviewed, amount, current}, settings);
    amount = result.amount;
    return result.allow;
}
#endif
}
