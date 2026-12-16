// CosmicCuddle: native REP bridge, source-only candidate. No registration.
#pragma once
#include "IndividualProgressionReputationPolicy.h"
#include "ReputationMgr.h"
#include <optional>

namespace IndividualProgressionReputation
{
namespace Policy = IndividualProgressionReputationPolicy;
// Call-scoped proof, never cached by faction alone or manufactured from race/map.
struct SourceEvidence
{
    Player const* recipient = nullptr;
    ReputationRewardContext origin{};
    uint32 primary = 0;
    uint32 destination = 0;
    bool incremental = true;
    bool spillover = false;
    Policy::Evidence facts{};
};
// Only direct, static-spawn rewards in four reviewed instance routes.
// No claim of provenance for dynamic spawns, difficulty variants or spell rewards.
std::optional<SourceEvidence> ResolveDirectInstanceKill(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Narrow direct static outdoor pilot; not an exhaustive source list.
std::optional<SourceEvidence> ResolveDirectOutdoorKill(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Reviewed normal Skull Pile summon path; no global hook registration.
std::optional<SourceEvidence> ResolveNormalSkyguardKill(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Reviewed normal Ancient Skull Pile event path; no global hook registration.
std::optional<SourceEvidence> ResolveNormalTerokkKill(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Reviewed custom Murkblood escort ambush kill path.
std::optional<SourceEvidence> ResolveNormalMurkbloodKill(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Narrow early-race quest evidence pilot; not an exhaustive source list.
std::optional<SourceEvidence> ResolveEarlyOwnCityQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Exact cloth donation quest definitions, including repeatable runecloth.
std::optional<SourceEvidence> ResolveClothDonation(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Exact IP Vanilla restoration record and live override fingerprint for grey city quests.
std::optional<SourceEvidence> ResolveVanillaCityQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Reviewed single-faction nonrepeatable Skyguard quest turn-ins.
std::optional<SourceEvidence> ResolveSkyguardQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Reviewed NPC-backed daily, repeatable and dual-faction Skyguard quests.
std::optional<SourceEvidence> ResolveSkyguardExtendedQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Reviewed NPC-backed Netherwing quest rewards, including egg turn-ins.
std::optional<SourceEvidence> ResolveNetherwingQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Reviewed NPC-backed Tranquillien and Sporeggar quest sources.
std::optional<SourceEvidence> ResolveRegionalQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Reviewed ordinary NPC-backed Consortium quest sources.
std::optional<SourceEvidence> ResolveConsortiumQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Reviewed scripted escort completion rewards.
std::optional<SourceEvidence> ResolveMurkbloodEscortQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Reviewed ordinary Outland kill quests with actual log objective counters.
std::optional<SourceEvidence> ResolveOrdinaryOutlandQuest(Player* recipient,
    ReputationRewardContext const& origin, uint32 primary, uint32 destination,
    bool incremental, bool spillover);
// Publish both trial settings together, including on config reload.
// False reports an invalid rate; the published rate then uses 0.75.
bool ConfigureTrial(bool balance, double cityQuestRate);
Policy::Trial ReadTrial();
struct Result
{
    Policy::Verdict verdict;
    float amount;
};
// The eventual policy hook must resolve exact evidence first, log review/block
// decisions, and never register until the complete source inventory is accepted.
Result EvaluateReward(Player* recipient, ReputationRewardContext const& origin,
    uint32 primary, uint32 destination, bool incremental, bool spillover, float amount,
    SourceEvidence const* evidence, Policy::Trial trial);
// Configured entry point for eventual hook registration, still unregistered.
Result EvaluateConfiguredReward(Player* recipient, ReputationRewardContext const& origin,
    uint32 primary, uint32 destination, bool incremental, bool spillover, float amount,
    SourceEvidence const* evidence);
}
