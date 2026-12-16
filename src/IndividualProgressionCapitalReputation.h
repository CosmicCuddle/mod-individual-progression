// CosmicCuddle: isolated capital-city trial adapter.
#pragma once
#include "IndividualProgressionCapitalReputationPolicy.h"
#include "ReputationMgr.h"
namespace IndividualProgressionCapitalReputation
{
bool ConfigureTrial(bool balance, float cityQuestRate);
#if defined(COSMIC_REP_CAPITAL_HOOK_VERSION) && COSMIC_REP_CAPITAL_HOOK_VERSION >= 1
bool Evaluate(Player* player, ReputationRewardContext const& context, uint32 primary,
    uint32 destination, bool incremental, bool spillover, float& amount);
#endif
}
