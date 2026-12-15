// CosmicCuddle: conservative Vanilla city quest source evidence, unregistered draft.
#include "IndividualProgressionReputation.h"
#include "IndividualProgressionReputationVanillaQuestData.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "QuestDef.h"
#include <algorithm>

namespace IndividualProgressionReputation
{
std::optional<SourceEvidence> ResolveVanillaCityQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover)
{
    // This registry establishes source classification for the grey-rate decision,
    // not access to a faction or quest. Never use it for expansion cities.
    if (!recipient || !recipient->IsInWorld() || !incremental || spillover ||
        origin.Kind != ReputationRewardKind::Quest || !origin.GreyQuest ||
        !origin.SourceId || origin.OriginalFaction != primary || primary != destination ||
        !Policy::Contains(Policy::OriginalCities, destination))
        return std::nullopt;

    namespace Data = IndividualProgressionReputationVanillaQuestData;
    auto const it = std::lower_bound(Data::Rows.begin(), Data::Rows.end(), origin.SourceId,
        [](Data::Row const& row, uint32 id) { return row.id < id; });
    if (it == Data::Rows.end() || it->id != origin.SourceId)
        return std::nullopt;
    Quest const* quest = sObjectMgr->GetQuestTemplate(origin.SourceId);
    if (!quest || quest->GetQuestId() != origin.SourceId ||
        quest->GetQuestLevel() <= 0 || quest->GetQuestLevel() > 60)
        return std::nullopt;

    static_assert(QUEST_REPUTATIONS_COUNT == 5, "REP quest reward slot layout changed");
    unsigned matches = 0;
    for (std::size_t i = 0; i < QUEST_REPUTATIONS_COUNT; ++i)
    {
        // SQL ends by clearing override values for slots with no faction.
        int32 const expected = quest->RewardFactionId[i] ? it->overrides[i] : 0;
        if (quest->RewardFactionValueIdOverride[i] != expected)
            return std::nullopt; // changed live definition needs review
        if (quest->RewardFactionId[i] == destination)
        {
            if (expected <= 0)
                return std::nullopt;
            ++matches;
        }
    }
    if (matches != 1)
        return std::nullopt; // no inferred slot when the original faction is ambiguous

    SourceEvidence proof;
    proof.recipient = recipient;
    proof.origin = origin;
    proof.primary = primary;
    proof.destination = destination;
    proof.incremental = incremental;
    proof.spillover = spillover;
    proof.facts.bound = true;
    proof.facts.eligible = true;
    proof.facts.era = Policy::Era::Vanilla;
    proof.facts.route = Policy::Route::Ordinary;
    return proof;
}
}
