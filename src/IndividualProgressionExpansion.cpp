/*
 * CosmicCuddle Individual Progression — paid expansion entitlement.
 *
 * Default OFF (IndividualProgression.PaidExpansion.Enable = 0). Rules live in
 * IndividualProgressionExpansionPolicy.h; this file gathers per-character
 * facts, stores purchases and exposes the API a vendor NPC (Character
 * Services / Chronomancer Vezrath) must use.
 *
 * Storage: Core character settings (table character_settings, saved in the
 * same SaveToDB transaction as money and quest status). Requires worldserver
 * EnablePlayerSettings = 1; otherwise the feature forces itself OFF.
 */

#include "IndividualProgression.h"
#include "IndividualProgressionAltObservation.h"
#include "IndividualProgressionAltTravelPolicy.h"
#include "ConditionMgr.h"
#include "DBCStores.h"
#include "ReputationMgr.h"
#if defined(COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION) && COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION >= 2
#include "CharacterSessionLeases.h"
#endif
#ifdef COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION
#include "IndividualProgressionManagedPurchaseSql.h"
#include "IndividualProgressionExclusiveExpansionSql.h"
#include "ObjectAccessor.h"
#include "WorldSessionMgr.h"
#include "ScriptDefines/WorldScript.h"
#endif
#include "World.h"
#include <ctime>
#include "AllCreatureScript.h"
#include "ScriptDefines/ServerScript.h"
#include "Opcodes.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#if defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION) && defined(COSMIC_PROTECTED_SUCCESSOR_LOGIN_API_VERSION)
#include "IndividualProgressionProtectedPurchaseSql.h"
#endif
// This macro is deliberately set only by the isolated non-installed
// syntax check. No normal build or runtime configuration enables it.
#if defined(COSMIC_ALT_PROGRESSION_FORWARD_CONFIRMATION_TEST)
#if !defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION) || !defined(COSMIC_PROTECTED_SUCCESSOR_LOGIN_API_VERSION) || !defined(COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION) || COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION < 2 || !defined(COSMIC_CONTROLLED_RELOG_QUOTE_IDENTITY_VERSION)
#error "Forward confirmation candidate requires the matched protected relog API"
#endif
#include "IndividualProgressionForwardOfferSql.h"
#include "AltProgressionTrustedSaveSql.h"
#include "AltProgressionSettlementRecoveryRead.h"
#endif
#include "ScriptedGossip.h"

#include <limits>
#include <mutex>

using namespace IndividualProgressionExpansionPolicy;
namespace ReceiptPolicy = IndividualProgressionReceiptPolicy;

namespace
{
#if defined(COSMIC_ALT_PROGRESSION_FORWARD_CONFIRMATION_TEST)
    // The isolated forward-confirmation runtime must remain OFF until an
    // explicitly approved, audited per-process activation contract exists.
    // A clean inventory or configuration reload cannot confer authority.
    // This is intentionally not a mutable config toggle or a recovery API.
    bool ForwardRuntimeActivationApproved() noexcept { return false; }

    void InspectForwardStartup()
    {
        namespace T=Acore::AltProgressionTrustedSave;
        if (sConfigMgr->GetOption<bool>("Cluster.Enabled",false) ||
            sWorldSessionMgr->GetActiveAndQueuedSessionCount()!=0 ||
            sWorldSessionMgr->GetPlayerCount()!=0)
        {
            LOG_WARN("module","Alt Progression forward startup: exclusive pre-login inspection unavailable; forward runtime remains disabled");
            return;
        }
        auto view=T::InspectStartupRecovery([](std::string const& sql){return CharacterDatabase.Query(sql);});
        char const* disposition="inventory unavailable";
        switch (view.state)
        {
            case T::StartupRecoveryState::Unavailable: break;
            case T::StartupRecoveryState::ActiveRealmRequiresSuspension:
                disposition="active realm requires audited suspension"; break;
            case T::StartupRecoveryState::SuspendedUnresolved:
                disposition="suspended realm requires reconciliation"; break;
            case T::StartupRecoveryState::SuspendedDrained:
                disposition="suspended drained realm requires explicit activation approval"; break;
        }
        LOG_WARN("module","Alt Progression forward startup: {}; domain {}, revision {}, started occurrences {}, pending attempts {}, credited attempts {}, pending settlement intents {}, pending allocation intents {}, retained purchases {}, online characters {}; forward runtime remains disabled, no rows changed",
            disposition,view.domain,view.realmRevision,view.startedOccurrences,view.startedAttempts,
            view.creditedAttempts,view.pendingSettlementIntents,view.pendingAllocationIntents,view.activePurchases,view.onlineCharacters);
        auto allocations=T::InspectPendingAllocations([](std::string const& sql){return CharacterDatabase.Query(sql);});
        if (!allocations.available || allocations.rows.size()!=view.pendingAllocationIntents)
        {
            LOG_WARN("module","Alt Progression allocation recovery inventory unavailable, inconsistent or exceeds bound; runtime remains disabled");
            return;
        }
        for (auto const& row:allocations.rows)
        {
            char const* observation="unverified";
            if (row.observation==T::PendingAllocationObservation::NoMatchingOccurrence) observation="no matching occurrence (not proof of noncommit)";
            else if (row.observation==T::PendingAllocationObservation::ExactStartedPair) observation="exact started pair (not acknowledgement)";
            LOG_WARN("module","Alt Progression retained allocation: domain {}, character {}, original account {}, current account {}, epoch {}, observed sequence {}, attempt {}, {}; no clearance",
                row.domain,row.guid,row.account,row.currentAccount,row.epoch,row.sequence,row.attempt,observation);
        }
    }
#endif

    // Settings row name and slots. Values: FlagNone / FlagPaid / FlagGrandfathered.
    constexpr char const* PaidExpansionSettingSource = "ip_paid_expansion";
    constexpr uint32 SettingTbc = 0;
    constexpr uint32 SettingWrath = 1;
    constexpr uint32 SettingGrandfatherEvaluated = 2;

    constexpr uint8 PaidExpansionBitTbc = 0x1;
    constexpr uint8 PaidExpansionBitWrath = 0x2;

    // Purchase bits are TBC/Wrath only; the cached receipt mirrors all slots.
    uint8 BitForSetting(uint32 index)
    {
        switch (index)
        {
            case SettingTbc: return PaidExpansionBitTbc;
            case SettingWrath: return PaidExpansionBitWrath;
            default: return 0;
        }
    }

    // Rewarded stage read without IndividualProgression's IsInWorld guard,
    // for use before the character is added to a map. Same rule as
    // GetPlayerProgressionFromQuests otherwise.
    uint8 RawStageBeforeMap(Player* player)
    {
        uint8 stage = 0;
        for (uint8 i = PROGRESSION_MOLTEN_CORE; i <= PROGRESSION_WOTLK_TIER_5; ++i)
            if (player->GetQuestStatus(66000 + i) == QUEST_STATUS_REWARDED)
                stage = i;
        return stage;
    }

    char const* EraName(Era era)
    {
        return era == Era::Tbc ? "The Burning Crusade" : "Wrath of the Lich King";
    }

    // Owner-final rule: OFF, bots/excluded accounts and historic TBC starting
    // privileges are unchanged; only unpaid normal humans are refused.
    bool MustRefuseUnpaidTbcQuest(Player* player)
    {
        return player && sIndividualProgression->IsPaidExpansionActive() &&
            sIndividualProgression->isNormalAccount(player) &&
            !sIndividualProgression->HasExpansionEntitlement(player, Era::Tbc);
    }
}

// Startup snapshot: paidExpansionEnabled is forced OFF at startup when the
// settings store is unavailable and cannot be turned on by .reload. Reading
// the live store setting here would hand out free Wrath if it were switched
// off mid-session; purchases check the live setting separately instead.
bool IndividualProgression::IsPaidExpansionActive() const
{
    return enabled && paidExpansionEnabled;
}

static bool PaidExpansionStoreSaving()
{
    return sWorld->getBoolConfig(CONFIG_PLAYER_SETTINGS_ENABLED);
}

static ReceiptPolicy::Decoded ReadStrictPaidLedger(uint32 guid)
{
    // Read untouched RAW data: Core GetPlayerSetting may drop malformed tokens.
    QueryResult result = CharacterDatabase.Query(
        "SELECT data FROM character_settings WHERE guid = {} AND source = '{}' LIMIT 1",
        guid, PaidExpansionSettingSource);
    if (!result)
        return ReceiptPolicy::DecodeRaw({}, false);
    Field* fields = result->Fetch();
    return ReceiptPolicy::DecodeRaw(fields[0].IsNull() ? std::string() :
        fields[0].Get<std::string>(), true);
}

uint8 IndividualProgression::GetConfiguredStartStage(Player* player) const
{
    // Mirrors the normal-account start rules in IndividualProgressionPlayer.cpp
    // OnPlayerLogin, so DK / TBC-race / server start privileges stay intact.
    int start = startingProgression;
    if ((player->getRace() == RACE_DRAENEI || player->getRace() == RACE_BLOODELF) && tbcRacesStartingProgression > start)
        start = tbcRacesStartingProgression;
    if (player->getClass() == CLASS_DEATH_KNIGHT && deathKnightStartingProgression > start)
        start = deathKnightStartingProgression;
    if (start < 0)
        return 0;
    return start > LastSupportedStage ? LastSupportedStage : static_cast<uint8>(start);
}

CharacterFacts IndividualProgression::GetExpansionFacts(Player* player)
{
    CharacterFacts facts;
    facts.featureActive = IsPaidExpansionActive();
    if (!player)
        return facts;

    facts.rawStage = GetPlayerProgressionFromQuests(player);
    facts.progressionLimit = progressionLimit;
    if (!facts.featureActive)
        return facts;

    facts.gated = isNormalAccount(player);
    facts.startStage = GetConfiguredStartStage(player);

    uint8 bits = 0;
    {
        std::shared_lock<std::shared_mutex> lock(_paidExpansionLock);
        auto const itr = _paidExpansionFlags.find(player->GetGUID().GetCounter());
        if (itr != _paidExpansionFlags.end())
            bits = itr->second;
    }
    facts.tbcPaid = bits & PaidExpansionBitTbc;
    facts.wrathPaid = bits & PaidExpansionBitWrath;
    return facts;
}


bool IndividualProgression::MustHoldPaidTbcQuestReward(Player* player)
{
    // Source-only safeguard while the paid feature is OFF by default.
    // Check the real per-character paid bit, not race alone or an inferred
    // entitlement, so privileged TBC races/DKs remain on their old path.
    return player && IsPaidExpansionActive() && disableDefaultProgression &&
           PaidTbcRewardWouldStrand(GetExpansionFacts(player), disableDefaultProgression);
}

uint8 IndividualProgression::GetEffectiveProgression(Player* player)
{
    uint8 const raw = GetPlayerProgressionFromQuests(player);
    // Fast path: OFF, or below the only stage the feature can cap.
    if (raw < WrathAccessStage || !IsPaidExpansionActive())
        return raw;
    return EffectiveStage(GetExpansionFacts(player));
}

bool IndividualProgression::IsAutomaticGrantAllowed(Player* player, uint8 targetStage)
{
    if (targetStage < TbcEntryStage || !IsPaidExpansionActive())
        return true;
    return AutomaticGrantAllowed(GetExpansionFacts(player), targetStage);
}

bool IndividualProgression::HasExpansionEntitlement(Player* player, Era era)
{
    return Owns(GetExpansionFacts(player), era);
}

uint8 IndividualProgression::GetMaxServiceGrantableStage(Player* player)
{
    return MaxServiceGrantableStage(GetExpansionFacts(player));
}

uint8 IndividualProgression::GetAccountEffectiveProgression(uint32 accountId)
{
    if (!sIndividualProgression->IsPaidExpansionActive())
        return GetAccountProgression(accountId);

    // Same characters and markers as GetAccountProgression, plus each
    // character's stored purchase slots.
    QueryResult result = CharacterDatabase.Query(
        "SELECT MAX(q.quest), s.data FROM characters c "
        "JOIN character_queststatus_rewarded q ON q.guid = c.guid AND q.quest BETWEEN {} AND {} "
        "LEFT JOIN character_settings s ON s.guid = c.guid AND s.source = '{}' "
        "WHERE c.account = {} GROUP BY c.guid, s.data;",
        66000 + PROGRESSION_MOLTEN_CORE, 66000 + PROGRESSION_WOTLK_TIER_5, PaidExpansionSettingSource, accountId);

    uint8 best = 0;
    if (result)
    {
        do
        {
            Field* fields = result->Fetch();
            uint8 const raw = static_cast<uint8>(fields[0].Get<uint32>() - 66000);
            std::string const data = fields[1].IsNull() ? std::string() : fields[1].Get<std::string>();
            ReceiptPolicy::Decoded const decoded = ReceiptPolicy::DecodeRaw(data, !fields[1].IsNull());
            bool const verifiedWrath = decoded &&
                decoded.ledger.fields[ReceiptPolicy::WrathFlag] != ReceiptPolicy::FlagNone;
            uint8 const stage = EffectiveAccountStage(raw, verifiedWrath);
            if (stage > best)
                best = stage;
        } while (result->NextRow());
    }
    return best;
}

std::optional<std::vector<IndividualProgression::AltObservationReport>>
IndividualProgression::ReadAltObservationReports(Player* buyer)
{
#if defined(COSMIC_ALT_OBSERVATION_SETTINGS_API_VERSION) && COSMIC_ALT_OBSERVATION_SETTINGS_API_VERSION >= 1
    namespace O=IndividualProgressionAltObservation;
    if (!buyer || !buyer->GetSession() || !buyer->HasPaidExpansionSnapshotLoad() ||
        buyer->GetSession()->IsHeadless() || buyer->GetSession()->GetSecurity()!=SEC_PLAYER ||
        buyer->IsGameMaster() || isGMAccount(buyer) || !isNormalAccount(buyer) ||
        !sConfigMgr->GetOption<bool>("CharacterServices.AltProgression.Enable",false)) return std::nullopt;
    auto const account=buyer->GetSession()->GetAccountId();
    auto const own=buyer->GetGUID().GetCounter();
    // Include buyer's own row to distinguish no alternatives from failed
    // lookup. Read exact persisted bytes and latest journal payload for each
    // source; do not select or certify a reference from this report.
    auto rows=CharacterDatabase.Query(
        "SELECT c.guid,c.name,b.source,b.data,q.source,q.data,"
        " (SELECT HEX(j.boss_observation) FROM cosmic_character_full_save j WHERE j.guid=c.guid AND j.account_id=c.account"
        " AND j.ok=1 AND j.boss_observation IS NOT NULL ORDER BY j.epoch DESC,j.prior_revision DESC LIMIT 1),"
        " (SELECT HEX(j.quest_observation) FROM cosmic_character_full_save j WHERE j.guid=c.guid AND j.account_id=c.account"
        " AND j.ok=1 AND j.quest_observation IS NOT NULL ORDER BY j.epoch DESC,j.prior_revision DESC LIMIT 1),"
        " HEX(b.data),HEX(q.data),"
        " (SELECT BIT_OR(CAST(1 AS UNSIGNED) << (r.quest-66001)) FROM character_queststatus_rewarded r"
        " WHERE r.guid=c.guid AND r.active=1 AND r.quest BETWEEN 66001 AND 66018),"
        " (SELECT BIT_OR(CASE r.quest WHEN 8743 THEN 1 WHEN 108743 THEN 2 WHEN 108744 THEN 4 WHEN 10259 THEN 8 END)"
        " FROM character_queststatus_rewarded r WHERE r.guid=c.guid AND r.active=1 AND r.quest IN (8743,108743,108744,10259))"
        " FROM characters c LEFT JOIN character_settings b ON b.guid=c.guid AND b.source='ip_alt_observed_boss'"
        " LEFT JOIN character_settings q ON q.guid=c.guid AND q.source='ip_alt_observed_quest'"
        " WHERE c.account={} AND c.deleteDate IS NULL"
#ifdef COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION
        " AND (c.guid={} OR NOT EXISTS (SELECT 1 FROM ip_alt_active_operation a WHERE a.buyer_guid=c.guid))"
#endif
        " ORDER BY c.guid",account
#ifdef COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION
        ,own
#endif
        );
    if (!rows) return std::nullopt;
    std::vector<AltObservationReport> result;
    bool buyerFound=false;
    do
    {
        auto* f=rows->Fetch();
        auto guid=f[0].Get<uint32>();
        if (guid==own) { buyerFound=true; continue; }
        auto boss=f[3].IsNull()?std::string():f[3].Get<std::string>();
        auto quest=f[5].IsNull()?std::string():f[5].Get<std::string>();
        auto exact=[&](unsigned journal,unsigned raw)
        {
            return !f[journal].IsNull() && !f[raw].IsNull() &&
                f[journal].Get<std::string>()==f[raw].Get<std::string>();
        };
        // A previously journalled source which has disappeared is not an
        // ordinary absent row. Suppress the entire diagnostic candidate.
        if ((f[2].IsNull() && !f[6].IsNull()) || (f[4].IsNull() && !f[7].IsNull())) continue;
        auto stage=O::Ceiling({!f[2].IsNull(),exact(6,8),boss},
            {!f[4].IsNull(),exact(7,9),quest},account,f[10].Get<uint32>(),f[11].Get<uint32>());
        if (stage && *stage)
            result.push_back({guid,f[1].Get<std::string>(),*stage});
    } while (rows->NextRow());
    if (!buyerFound) return std::nullopt;
    std::sort(result.begin(),result.end(),[](auto const& a,auto const& b)
    {
        return a.observedStage!=b.observedStage?a.observedStage>b.observedStage:a.guid<b.guid;
    });
    return result;
#else
    return std::nullopt;
#endif
}

std::optional<std::vector<IndividualProgression::AuditedReferenceReport>>
IndividualProgression::ReadAuditedReferenceReports(Player* buyer)
{
#ifdef COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION
    namespace X=IndividualProgressionExclusiveExpansion;
    if (!buyer || !buyer->GetSession() || !buyer->IsInWorld() ||
        !buyer->HasPaidExpansionSnapshotLoad() || buyer->GetSession()->IsHeadless() ||
        buyer->GetSession()->GetSecurity()!=SEC_PLAYER || buyer->IsGameMaster() ||
        isGMAccount(buyer) || !isNormalAccount(buyer) ||
        !sConfigMgr->GetOption<bool>("CharacterServices.AltProgression.Enable",false) ||
        !X::LegacyAuthorizationSchemaPresent()) return std::nullopt;
    auto const account=buyer->GetSession()->GetAccountId();
    auto const own=buyer->GetGUID().GetCounter();
    // Include the buyer as a sentinel so an empty alternative list is
    // distinguishable from SQL failure. Current receipt remains IP authority.
    auto rows=CharacterDatabase.Query(
        "SELECT c.guid,c.name,a.ceiling,a.revision,"
        " (SELECT COALESCE(MAX(q.quest-66000),0) FROM character_queststatus_rewarded q"
        " WHERE q.guid=c.guid AND q.active=1 AND q.quest BETWEEN 66001 AND 66018),s.data"
        " FROM characters c LEFT JOIN ip_alt_legacy_authorization a ON a.character_guid=c.guid"
        " LEFT JOIN character_settings s ON s.guid=c.guid AND BINARY s.source=BINARY 'ip_paid_expansion'"
        " WHERE c.account={} AND c.deleteDate IS NULL AND (c.guid={} OR (({})))"
        " ORDER BY c.guid LIMIT 257",account,own,X::LegacyAuthorizationPredicate());
    if (!rows || rows->GetRowCount()>256) return std::nullopt;
    std::vector<AuditedReferenceReport> reports;
    bool foundBuyer=false;
    do
    {
        auto* f=rows->Fetch();
        auto guid=f[0].Get<uint32>();
        if (guid==own)
        {
            if (foundBuyer) return std::nullopt;
            foundBuyer=true;
            continue;
        }
        if (!guid || f[1].IsNull() || f[2].IsNull() || f[3].IsNull() || f[4].IsNull())
            return std::nullopt;
        auto ceiling=f[2].Get<uint8>();
        auto revision=f[3].Get<uint64>();
        auto raw=f[4].Get<uint32>();
        if (!ceiling || ceiling>18 || !revision || raw<ceiling || raw>18)
            return std::nullopt;
        uint8 effective=static_cast<uint8>(raw);
        if (IsPaidExpansionActive())
        {
            if (f[5].IsNull()) continue;
            auto receipt=ReceiptPolicy::DecodeRaw(f[5].Get<std::string>(),true);
            if (!receipt) continue;
            effective=EffectiveAccountStage(effective,
                receipt.ledger.fields[ReceiptPolicy::WrathFlag]!=ReceiptPolicy::FlagNone);
        }
        auto eligible=std::min(ceiling,effective);
        if (eligible)
            reports.push_back({guid,f[1].Get<std::string>(),eligible,revision});
    } while (rows->NextRow());
    if (!foundBuyer) return std::nullopt;
    std::sort(reports.begin(),reports.end(),[](auto const& x,auto const& y)
    {
        return x.eligibleStage!=y.eligibleStage?x.eligibleStage>y.eligibleStage:x.guid<y.guid;
    });
    return reports;
#else
    return std::nullopt;
#endif
}

void IndividualProgression::ForgetAltTravelEntitlement(Player* player)
{
    if (!player) return;
    std::unique_lock<std::shared_mutex> lock(_altTravelLoginLock);
    auto const it=_altTravelLoginReceipts.find(player->GetGUID().GetCounter());
    // A delayed logout must not erase a different Player incarnation.
    if (it!=_altTravelLoginReceipts.end() && it->second.incarnation==player)
        _altTravelLoginReceipts.erase(it);
}

void IndividualProgression::LoadAltTravelEntitlement(Player* player)
{
    if (!player) return;
    auto const guid=player->GetGUID().GetCounter();
    {
        std::unique_lock<std::shared_mutex> lock(_altTravelLoginLock);
        _altTravelLoginReceipts.erase(guid);
    }
#if defined(COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION) && COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION >= 4
    // Only managed development logins can use the disposable schema.
    // Do not use the sale switch to revoke an already settled entitlement.
    if (!enabled || !player->IsInWorld() || !player->HasPaidExpansionSnapshotLoad() ||
        !player->GetSession() || player->GetSession()->IsHeadless() ||
        player->GetSession()->GetSecurity()!=SEC_PLAYER || player->IsGameMaster() ||
        isGMAccount(player) || !isNormalAccount(player)) return;
    auto const account=player->GetSession()->GetAccountId();
    // Positive proof of a settled, exact 50g travel operation for this
    // character/account. A raw travel row or effect alone is not enough.
    auto row=CharacterDatabase.Query(
        "SELECT t.operation_id FROM ip_alt_travel t"
        " JOIN characters c ON c.guid=t.buyer_guid"
        " JOIN ip_alt_operation o ON o.operation_id=t.operation_id AND o.buyer_guid=t.buyer_guid AND o.buyer_account=c.account"
        " JOIN ip_alt_managed_reserved_fence f ON f.operation_id=o.operation_id AND f.buyer_guid=o.buyer_guid AND f.account_id=o.buyer_account AND f.lease_epoch=o.session_epoch"
        " JOIN ip_alt_managed_effect e ON e.operation_id=o.operation_id AND e.buyer_guid=o.buyer_guid AND e.account_id=o.buyer_account AND e.lease_epoch=f.lease_epoch"
        " AND e.reserved_revision=f.reserved_revision AND e.effect_revision=f.reserved_revision+1 AND e.claim_token=f.claim_token"
        " JOIN ip_alt_resolution r ON r.operation_id=o.operation_id AND r.buyer_guid=o.buyer_guid AND r.outcome=1"
        " AND r.write_sequence=e.effect_revision AND r.write_fence=e.lease_epoch AND r.write_token=e.claim_token"
        " WHERE c.guid={} AND c.account={} AND c.deleteDate IS NULL AND t.version=1"
        " AND o.service=0 AND o.charge_copper=500000 AND o.start_stage=o.target_stage AND o.before_travel_operation=0"
        " AND o.reference_guid<>0 AND o.reference_guid<>o.buyer_guid"
        " AND NOT EXISTS (SELECT 1 FROM ip_alt_active_operation a WHERE a.operation_id=o.operation_id)",
        guid,account);
    uint64 operation=row && row->GetRowCount()==1 ? row->Fetch()[0].Get<uint64>() : 0;
#ifdef COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION
    // The narrow purchase path has its own positive settlement proof.
    // Never infer ownership from an unconfirmed travel row or require the
    // original gold/reference to remain unchanged after settlement.
    if (!operation)
        operation=IndividualProgressionExclusiveExpansion::ReadSettledTravelOperation(guid,account);
#endif
    if (!operation || !player->GetSession() || player->GetSession()->GetAccountId()!=account) return;
    {
        std::unique_lock<std::shared_mutex> lock(_altTravelLoginLock);
        _altTravelLoginReceipts.insert_or_assign(guid,AltTravelLoginReceipt{player,account,operation});
    }
    player->UpdateObjectVisibility();
#endif
}

bool IndividualProgression::MayUnphaseAltFlightMaster(Player* player, Creature const* creature)
{
#if defined(COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION) && COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION >= 4
    namespace T=IndividualProgressionAltTravel;
    if (!player || !creature || !T::AllowedEntry(creature->GetEntry()) ||
        !player->HasPaidExpansionSnapshotLoad() || !player->GetSession() ||
        player->GetSession()->IsHeadless() || player->GetSession()->GetSecurity()!=SEC_PLAYER ||
        player->IsGameMaster() || !isNormalAccount(player) || isGMAccount(player) ||
        !creature->IsTaxi() || creature->IsHostileTo(player)) return false;
    auto const guid=player->GetGUID().GetCounter();
    auto const account=player->GetSession()->GetAccountId();
    {
        std::shared_lock<std::shared_mutex> lock(_altTravelLoginLock);
        auto const it=_altTravelLoginReceipts.find(guid);
        if (it==_altTravelLoginReceipts.end() || it->second.incarnation!=player ||
            it->second.account!=account || !it->second.operation) return false;
    }
    // Use the same team-specific node lookup as the normal taxi handler.
    // The caller is ONLY the two existing progression-denial branches.
    auto const node=sObjectMgr->GetNearestTaxiNode(*creature,player->GetTeamId(true));
    for (auto const& flight:T::FlightMasters)
        if (flight.entry==creature->GetEntry() && flight.taxiNode==node)
            return T::MayUnphase({flight.entry,guid,guid,T::Ownership::Confirmed,true,true,true,true});
#endif
    return false;
}

void IndividualProgression::SetPaidExpansionFlag(Player* player, uint32 index, uint32 value)
{
    // Managed receipt changes are reconciled only from verified SQL.
#if defined(COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION) && COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION >= 4
    if (player->HasPaidExpansionSnapshotLoad()) return;
#endif
    player->UpdatePlayerSetting(PaidExpansionSettingSource, index, value);

    uint8 const bit = BitForSetting(index);
    std::unique_lock<std::shared_mutex> lock(_paidExpansionLock);
    uint32 const guid = player->GetGUID().GetCounter();
    auto const receipt = _paidExpansionLedgers.find(guid);
    // The evaluation marker (slot 2) is not a purchase bit, but MUST
    // stay current in the ledger that PurchaseExpansion later writes whole.
    if (receipt != _paidExpansionLedgers.end() && index < ReceiptPolicy::Slots)
        receipt->second.fields[index] = value;
    if (!bit)
        return;
    uint8& bits = _paidExpansionFlags[guid];
    if (value != FlagNone)
        bits |= bit;
    else
        bits &= ~bit;
}

void IndividualProgression::LoadPaidExpansionEntitlement(Player* player)
{
    if (!player)
        return;
    uint32 const guid = player->GetGUID().GetCounter();
    if (!IsPaidExpansionActive())
    {
        std::unique_lock<std::shared_mutex> lock(_paidExpansionLock);
        _paidExpansionFlags.erase(guid);
        _paidExpansionLedgers.erase(guid);
        return;
    }
    ReceiptPolicy::Decoded ledger;
#if defined(COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION) && COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION >= 3
    if (player->HasPaidExpansionSnapshotLoad())
    {
        std::string sourceRaw, playerRaw;
        bool sourcePresent = false;
        if (!player->TakePaidExpansionSnapshotReceipt(sourceRaw,sourcePresent))
        {
            // Reconnect/worldport can run this hook again for the same
            // Player. Never re-read old login bytes or replace a newer
            // receipt from an unordered SELECT. Missing IP cache fails
            // closed; never reconstruct from the permissive settings map.
            std::shared_lock<std::shared_mutex> lock(_paidExpansionLock);
            auto const it = _paidExpansionLedgers.find(guid);
            if (it != _paidExpansionLedgers.end() && ReceiptPolicy::ValidLedger(it->second))
            {
                sourceRaw = ReceiptPolicy::Serialize(it->second);
                sourcePresent = true;
            }
        }
        bool const playerPresent = player->TryGetCachedPaidExpansionReceipt(playerRaw);
        ledger = IndividualProgressionAltPurchase::DecodeMatchingReceipt(
            sourceRaw,sourcePresent,playerRaw,playerPresent);
    }
    else
#endif
    {
        // Preserve established behavior for nonexperimental logins and
        // older supported Core builds.
        ledger = ReadStrictPaidLedger(guid);
    }
    uint8 bits = 0;
    if (ledger && RawStageBeforeMap(player) >= VanillaFinalStage)
    {
        if (ledger.ledger.fields[ReceiptPolicy::TbcFlag] != ReceiptPolicy::FlagNone)
            bits |= PaidExpansionBitTbc;
        if (ledger.ledger.fields[ReceiptPolicy::WrathFlag] != ReceiptPolicy::FlagNone)
            bits |= PaidExpansionBitWrath;
    }
    std::unique_lock<std::shared_mutex> lock(_paidExpansionLock);
    if (ledger)
        _paidExpansionLedgers[guid] = ledger.ledger;
    else
    {
        _paidExpansionLedgers.erase(guid);
        LOG_WARN("module", "IndividualProgression: refusing invalid/missing paid ledger for character {} (status {})",
            guid, static_cast<uint32>(ledger.status));
    }
    if (bits)
        _paidExpansionFlags[guid] = bits;
    else
        _paidExpansionFlags.erase(guid);
}


PurchaseResult IndividualProgression::CanPurchaseExpansion(Player* player, uint8 eraValue, uint32 costCopper)
{
    return CanPurchaseExpansionInternal(player,eraValue,costCopper,0);
}

PurchaseResult IndividualProgression::CanPurchaseExpansionInternal(Player* player,uint8 eraValue,uint32 costCopper,uint64 ownReservation)
{
    (void)ownReservation; // older IP/Core builds keep the public path unchanged
    if (!player || !player->IsInWorld() || player->IsBeingTeleportedFar() ||
        costCopper > static_cast<uint32>(std::numeric_limits<int32>::max()))
        return PurchaseResult::InvalidRequest;

    // Managed purchase callers and the NPC must use the same fixed tariff.
    // The old public check accepted an arbitrary amount, including zero.
    // Only tighten the new mode; preserve the established legacy behavior.
    if (sConfigMgr->GetOption<bool>("CharacterServices.AltProgression.Enable",false))
    {
        namespace T=IndividualProgressionAltTariff;
        if (!IsKnownEra(eraValue) ||
            costCopper!=(static_cast<Era>(eraValue)==Era::Tbc?T::TbcCopper:T::WrathCopper))
            return PurchaseResult::InvalidRequest;
        if (!player->GetSession() || player->GetSession()->IsHeadless() ||
            player->GetSession()->GetSecurity()!=SEC_PLAYER || player->IsGameMaster() ||
            isGMAccount(player) || !isNormalAccount(player))
            return PurchaseResult::NotApplicable;
        if (player->IsBeingTeleportedNear())
            return PurchaseResult::InvalidRequest;
    }

    // Money is always saved; the purchase flag only if the store is saving.
    if (IsPaidExpansionActive() && !StoreWritesAllowed(true, PaidExpansionStoreSaving()))
        return PurchaseResult::FeatureInactive;

    CharacterFacts const facts = GetExpansionFacts(player);
    if (IsPaidExpansionActive())
    {
        std::shared_lock<std::shared_mutex> lock(_paidExpansionLock);
        if (_paidExpansionLedgers.find(player->GetGUID().GetCounter()) == _paidExpansionLedgers.end())
            return PurchaseResult::EntryUnavailable;
    }
    bool entryAvailable = true;
    if (IsKnownEra(eraValue) && static_cast<Era>(eraValue) == Era::Tbc)
    {
        // Never take money if either the stage-8 marker or the actual
        // Into the Breach (10259) entry quest is missing from this world.
        // Visibility/share/reward gating is implemented separately.
        entryAvailable = sObjectMgr->GetQuestTemplate(66000 + TbcEntryStage) != nullptr &&
                         sObjectMgr->GetQuestTemplate(INTO_THE_BREACH) != nullptr;
        // A pre-rewarded, nonrepeatable 10259 at raw stage 7 would strand
        // the buyer: it cannot be handed in again. Until an owner-reviewed
        // recovery rule exists, refuse the SALE before any money is moved.
        // This is a release safeguard, not a completed migration solution.
        if (player->GetQuestStatus(INTO_THE_BREACH) == QUEST_STATUS_REWARDED)
            entryAvailable = false;
        // Paid TBC must be advanced by the reward of quest 10259.
        // If the operator disabled default IP progression, that reward
        // cannot award stage 8. Do not sell a permanently stalled TBC
        // entitlement: refuse the offer before any monetary debit.
        // Wrath is unaffected because its purchase opens effective 13
        // without an additional progression-quest hand-in.
        if (disableDefaultProgression)
            entryAvailable = false;
    }

    auto const result=CheckPurchase(facts, eraValue, player->HasEnoughMoney(costCopper), entryAvailable);
#ifdef COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION
    // New Alt Progression mode requires provenance, not a raw marker.
    // E1 permits the buyer's own settled purchased stage 7 for TBC only.
    // Explicitly audited historical final kills are a separate path.
    // Mere approval as a reference is NOT evidence of either final kill.
    if (result==PurchaseResult::Success &&
        sConfigMgr->GetOption<bool>("CharacterServices.AltProgression.Enable",false))
    {
        namespace X=IndividualProgressionExclusiveExpansion;
        if (!player->HasPaidExpansionSnapshotLoad() || !player->GetSession())
            return PurchaseResult::EntryUnavailable;
        auto const guid=player->GetGUID().GetCounter();
        auto const account=player->GetSession()->GetAccountId();
        bool const wrath=static_cast<Era>(eraValue)==Era::Wrath;
        if (!(!wrath && X::HasSettledPurchasedVanillaFinal(guid,account,ownReservation)) &&
            !X::HasAuthorizedLegacyFinal(guid,account,wrath,ownReservation))
            return PurchaseResult::EntryUnavailable;
    }
#endif
    return result;
}

std::optional<IndividualProgressionAltPurchase::PreparedExpansion> IndividualProgression::PrepareExpansionPurchase(
    Player* player, IndividualProgressionAltPurchase::Quote const& shown,
    IndividualProgressionAltPurchase::Quote const& fresh,
    IndividualProgressionAltPurchase::Snapshot const& fencedBefore, uint32 purchaseEpoch)
{
    namespace P = IndividualProgressionAltPurchase;
#if defined(COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION) && COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION >= 4
    if (!player || !player->HasPaidExpansionSnapshotLoad()) return std::nullopt;
#else
    return std::nullopt; // No managed receipt writer boundary on older Core.
#endif
    if (!player || !player->GetSession() ||
        (fresh.service != P::Service::Tbc && fresh.service != P::Service::Wrath))
        return std::nullopt;
    uint8 const era = static_cast<uint8>(fresh.service == P::Service::Tbc ? Era::Tbc : Era::Wrath);
    auto const eligible = CanPurchaseExpansion(player,era,fresh.copper);
    if (eligible != PurchaseResult::Success)
        return std::nullopt;

    auto live = CaptureExpansionPurchasePreimage(player);
    if (!live) return std::nullopt;
    // No ModifyMoney, settings write, flag grant, quest grant, SaveToDB
    // or success message here. The durable adapter must next reserve and
    // settle the operation, verify exact readback, then reconcile Player.
    return P::PrepareExpansion(shown,fresh,fencedBefore,*live,eligible,purchaseEpoch);
}

std::optional<IndividualProgressionAltPurchase::LiveExpansionPreimage>
IndividualProgression::CaptureExpansionPurchasePreimage(Player* player)
{
    namespace P = IndividualProgressionAltPurchase;
    if (!player || !player->GetSession() || !PaidExpansionStoreSaving())
        return std::nullopt;
#if defined(COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION) && COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION >= 1
    P::LiveExpansionPreimage live{player->GetGUID().GetCounter(),
        player->GetSession()->GetAccountId(),player->GetMoney(),0,{}};
    for (uint8 stage=1; stage<=LastSupportedStage; ++stage)
        if (player->GetQuestStatus(66000+stage)==QUEST_STATUS_REWARDED)
            live.rewardedMarkers |= P::StageBit(stage);
    if (!player->TryGetCachedPaidExpansionReceipt(live.canonicalReceipt))
        return std::nullopt;
    {
        std::shared_lock<std::shared_mutex> lock(_paidExpansionLock);
        auto const it = _paidExpansionLedgers.find(live.guid);
        if (it == _paidExpansionLedgers.end() || !ReceiptPolicy::ValidLedger(it->second) ||
            ReceiptPolicy::Serialize(it->second) != live.canonicalReceipt)
            return std::nullopt;
        auto const bits = _paidExpansionFlags.find(live.guid);
        uint8 const actual = bits == _paidExpansionFlags.end() ? 0 : bits->second;
        uint8 const expected = (it->second.fields[ReceiptPolicy::TbcFlag] != FlagNone ? PaidExpansionBitTbc : 0) |
            (it->second.fields[ReceiptPolicy::WrathFlag] != FlagNone ? PaidExpansionBitWrath : 0);
        if (actual != expected) return std::nullopt;
    }
    return live;
#else
    // Older cores cannot attest the current paid settings cache without
    // implicit creation. Do not fall back to the login receipt or DB read.
    return std::nullopt;
#endif
}

std::optional<IndividualProgressionAltPurchase::Snapshot>
IndividualProgression::ReadControlledPurchaseSnapshot(Player* player,bool queued)
{
#if defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION) && defined(COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION) && COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION >= 2
    namespace P=IndividualProgressionAltPurchase;
    if (!enabled || !player || !player->GetSession() || !player->IsInWorld() ||
        player->IsBeingTeleportedNear() || player->IsBeingTeleportedFar() ||
        player->GetSession()->IsHeadless() || player->GetSession()->GetSecurity()!=SEC_PLAYER ||
        player->IsGameMaster() || !isNormalAccount(player) || isGMAccount(player) ||
        !IsPaidExpansionActive() || !PaidExpansionStoreSaving() ||
        !sConfigMgr->GetOption<bool>("CosmicAltProgression.ExperimentalLoginSnapshot",false) ||
        !sConfigMgr->GetOption<bool>("CharacterServices.Enable",false) ||
        !sConfigMgr->GetOption<bool>("CharacterServices.AltProgression.Enable",false) ||
        !player->HasPaidExpansionSnapshotLoad() ||
        (!queued && player->GetSession()->HasControlledRelogSavePending()))
        return std::nullopt;
    auto live=CaptureExpansionPurchasePreimage(player);
    if (!live) return std::nullopt;
    // This review never manufactures a state revision or declares writer
    // exclusion. Refuse mismatched or unsaved preimages; the player can
    // save/relog and review again. No implicit creation or repair.
    auto schema=CharacterDatabase.Query(
        "SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()"
        " AND TABLE_TYPE='BASE TABLE' AND ENGINE='InnoDB' AND BINARY TABLE_NAME IN ("
        "'characters','character_settings','character_queststatus_rewarded',"
        "'ip_alt_travel','ip_alt_purchased_milestone','ip_alt_active_operation','cosmic_character_owner_active')");
    if (!schema || schema->GetRowCount()!=1 || schema->Fetch()[0].IsNull() ||
        schema->Fetch()[0].Get<uint64>()!=7) return std::nullopt;
    auto row=CharacterDatabase.Query(
        "SELECT c.guid,c.account,c.money,"
        " (SELECT COALESCE(BIT_OR(CAST(1 AS UNSIGNED) << (q.quest-66001)),0)"
        " FROM character_queststatus_rewarded q WHERE q.guid=c.guid AND q.quest BETWEEN 66001 AND 66018),"
        " (SELECT COALESCE(BIT_OR(CAST(1 AS UNSIGNED) << (m.stage-1)),0)"
        " FROM ip_alt_purchased_milestone m WHERE m.buyer_guid=c.guid),"
        " COALESCE(t.operation_id,0),s.data"
        " FROM characters c JOIN character_settings s ON s.guid=c.guid AND BINARY s.source=BINARY 'ip_paid_expansion'"
        " LEFT JOIN ip_alt_travel t ON t.buyer_guid=c.guid"
        " WHERE c.guid={} AND c.account={} AND c.deleteDate IS NULL AND c.online=1"
        " AND (SELECT COUNT(*) FROM character_settings x WHERE x.guid=c.guid AND x.source='ip_paid_expansion')=1"
        " AND (t.buyer_guid IS NULL OR (t.version=1 AND t.operation_id>0))"
        " AND NOT EXISTS (SELECT 1 FROM character_queststatus_rewarded q WHERE q.guid=c.guid"
        " AND q.quest BETWEEN 66001 AND 66018 AND (q.active IS NULL OR q.active<>1))"
        " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone m WHERE m.buyer_guid=c.guid AND m.stage NOT BETWEEN 1 AND 7)"
        " AND NOT EXISTS (SELECT 1 FROM ip_alt_active_operation a WHERE a.buyer_guid=c.guid)"
        " AND {}",
        live->guid,live->account,
#if defined(COSMIC_MANAGED_IP_CONFIRMED_OFFER_API_VERSION)
        // Read-only gossip display, NOT an owner fence or authority to
        // charge. Exact native ownership is mandatory on consumption.
        WorldSession::ManagedIpOfferModeRequested() ?
            "EXISTS (SELECT 1 FROM cosmic_character_owner_active a WHERE a.guid=c.guid AND a.account_id=c.account)" :
#endif
            "NOT EXISTS (SELECT 1 FROM cosmic_character_owner_active a WHERE a.guid=c.guid)");
    if (!row || row->GetRowCount()!=1) return std::nullopt;
    auto* f=row->Fetch();
    for (unsigned i=0;i<7;++i) if (f[i].IsNull()) return std::nullopt;
    auto rewarded=f[3].Get<uint64>(),purchased=f[4].Get<uint64>();
    if (rewarded>262143 || purchased>127) return std::nullopt;
    P::Snapshot before{f[0].Get<uint32>(),f[1].Get<uint32>(),f[2].Get<uint32>(),
        static_cast<uint32>(rewarded),static_cast<uint32>(purchased),f[5].Get<uint64>(),true,f[6].Get<std::string>()};
    auto current=CaptureExpansionPurchasePreimage(player);
    if (!current || !P::MatchesExpansionPreimage(before,*live) ||
        !P::MatchesExpansionPreimage(before,*current))
        return std::nullopt;
    return before;
#else
    (void)player; (void)queued;
    return std::nullopt;
#endif
}

std::optional<IndividualProgression::ControlledExpansionOffer>
IndividualProgression::ReadControlledExpansionOffer(Player* player,uint8 eraValue)
{
    namespace T=IndividualProgressionAltTariff;
    if (!IsKnownEra(eraValue)) return std::nullopt;
    uint32 const copper=static_cast<Era>(eraValue)==Era::Tbc?T::TbcCopper:T::WrathCopper;
#if defined(COSMIC_ALT_PROGRESSION_FORWARD_CONFIRMATION_TEST)
    if (!ForwardRuntimeActivationApproved() || !player || !player->GetSession()) return std::nullopt;
    namespace O=IndividualProgressionForwardOffer;
    auto display=O::Display::Capture([](std::string const& sql){return CharacterDatabase.Query(sql);},
        player->GetGUID().GetCounter(),player->GetSession()->GetAccountId(),1,1,true);
    auto const shownLimit=progressionLimit;
    auto const shownDefault=disableDefaultProgression;
    auto const shownCap=sConfigMgr->GetOption<bool>("IndividualProgression.PersonalXPAwardCap.Enable",false);
    if (!display) return std::nullopt;
#endif
    if (CanPurchaseExpansion(player,eraValue,copper)!=PurchaseResult::Success)
        return std::nullopt;
    auto before=ReadControlledPurchaseSnapshot(player,false);
    if (!before || CanPurchaseExpansion(player,eraValue,copper)!=PurchaseResult::Success)
        return std::nullopt;
    ControlledExpansionOffer result{eraValue,copper,std::move(*before)};
#if defined(COSMIC_ALT_PROGRESSION_FORWARD_CONFIRMATION_TEST)
    if (progressionLimit!=shownLimit || disableDefaultProgression!=shownDefault ||
        sConfigMgr->GetOption<bool>("IndividualProgression.PersonalXPAwardCap.Enable",false)!=shownCap ||
        !display->Current([](std::string const& sql){return CharacterDatabase.Query(sql);},
            result.before.guid,result.before.account,true)) return std::nullopt;
    result.displayedEvidence=std::move(display);
    result.displayedLimit=shownLimit;
    result.displayedDefaultDisabled=shownDefault;
    result.displayedPersonalCap=shownCap;
#endif
    return result;
}

std::optional<IndividualProgression::ControlledVanillaOffer>
IndividualProgression::ReadControlledVanillaOffer(Player* player,IndividualProgressionAltPurchase::Service service)
{
    if (service!=IndividualProgressionAltPurchase::Service::NextTier &&
        service!=IndividualProgressionAltPurchase::Service::Complete) return std::nullopt;
    return ReadControlledReferenceOffer(player,service,false);
}

std::optional<IndividualProgression::ControlledTravelOffer>
IndividualProgression::ReadControlledTravelOffer(Player* player)
{
    return ReadControlledReferenceOffer(player,IndividualProgressionAltPurchase::Service::Travel,false);
}

bool IndividualProgression::HasUsefulAltFlightMaster(Player* player)
{
#if defined(COSMIC_OBJECT_VISIBILITY_SPAWN_QUERY_VERSION) && COSMIC_OBJECT_VISIBILITY_SPAWN_QUERY_VERSION >= 1
    namespace T=IndividualProgressionAltTravel;
    if (!player || !enabled || !player->IsInWorld() || isExcludedAccount(player) ||
        !player->GetFactionTemplateEntry()) return false;
    // The five spawn GUIDs are the verified v3.9 world rows (p.43).
    // Inspect loaded templates/spawns, not arbitrary nearby NPCs; decline
    // altered, conditional or ambiguous spawns instead of promising access.
    constexpr uint32 spawnIds[]{23723,14323,39104,200818,202771};
    auto events=WorldDatabase.Query("SELECT COUNT(*) FROM game_event_creature"
        " WHERE guid IN (23723,14323,39104,200818,202771)");
    if (!events || events->GetRowCount()!=1 || events->Fetch()[0].IsNull() ||
        events->Fetch()[0].Get<uint64>()!=0) return false;
    for (unsigned i=0;i<T::FlightMasters.size();++i)
    {
        auto const& flight=T::FlightMasters[i];
        auto stage=flight.normalStage==6?PROGRESSION_AQ:PROGRESSION_PRE_TBC;
        if (hasPassedProgression(player,stage)) continue;
        auto const* spawn=sObjectMgr->GetCreatureData(spawnIds[i]);
        auto const* proto=sObjectMgr->GetCreatureTemplate(flight.entry);
        if (!spawn || !proto || spawn->id!=flight.entry || spawn->id2 || spawn->id3 ||
            !spawn->dbData || spawn->poolId || spawn->spawnGroupId ||
            !T::UsesExpectedSpawnScript(proto->ScriptID,spawn->ScriptId) ||
            spawn->phaseMask!=1 || spawn->spawnMask!=1 ||
            !((spawn->npcflag?spawn->npcflag:proto->npcflag)&UNIT_NPC_FLAG_FLIGHTMASTER) ||
            sObjectMgr->GetScriptName(proto->ScriptID)!=(flight.normalStage==6?"npc_ipp_naxx40":"npc_ipp_tbc") ||
            !sConditionMgr->GetConditionsForObjectVisibility(flight.entry,0,spawnIds[i]).empty() ||
            !sConditionMgr->GetConditionsForNotGroupedEntry(CONDITION_SOURCE_TYPE_CREATURE_RESPAWN,flight.entry).empty() ||
            !sConditionMgr->GetConditionsForNotGroupedEntry(CONDITION_SOURCE_TYPE_CREATURE_RESPAWN,spawnIds[i]).empty())
            continue;
        auto const* faction=sFactionTemplateStore.LookupEntry(proto->faction);
        if (!faction || Unit::GetFactionReactionTo(faction,player->GetFactionTemplateEntry())<=REP_HOSTILE)
            continue;
        if (auto const* rank=player->GetReputationMgr().GetForcedRankIfAny(faction);rank && *rank<=REP_HOSTILE)
            continue;
        if (auto const* reputation=sFactionStore.LookupEntry(faction->faction);
            reputation && reputation->CanHaveReputation() &&
            player->GetReputationMgr().GetRank(reputation)<=REP_HOSTILE)
            continue;
        if (sObjectMgr->GetNearestTaxiNode(spawn->posX,spawn->posY,spawn->posZ,spawn->mapid,
            player->GetTeamId(true))==flight.taxiNode)
            return true;
    }
#else
    (void)player;
#endif
    return false;
}

std::optional<IndividualProgression::ControlledReferenceOffer>
IndividualProgression::ReadControlledReferenceOffer(Player* player,
    IndividualProgressionAltPurchase::Service service,bool queued)
{
#if defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION) && defined(COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION) && COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION >= 2
    namespace P=IndividualProgressionAltPurchase;
    bool const travel=service==P::Service::Travel;
    if (!travel && service!=P::Service::NextTier && service!=P::Service::Complete) return std::nullopt;
#if defined(COSMIC_ALT_PROGRESSION_FORWARD_CONFIRMATION_TEST)
    if (!ForwardRuntimeActivationApproved() || !player || !player->GetSession()) return std::nullopt;
    namespace O=IndividualProgressionForwardOffer;
    auto const shownLimit=progressionLimit;
    auto const shownDefault=disableDefaultProgression;
    auto const shownCap=sConfigMgr->GetOption<bool>("IndividualProgression.PersonalXPAwardCap.Enable",false);
    std::shared_ptr<O::Display const> display;
    if (!queued)
    {
        display=O::Display::Capture([](std::string const& sql){return CharacterDatabase.Query(sql);},
            player->GetGUID().GetCounter(),player->GetSession()->GetAccountId(),1,1,false);
        if (!display) return std::nullopt;
    }
#endif
    auto before=ReadControlledPurchaseSnapshot(player,queued);
    if (!before) return std::nullopt;
    auto result=ReadReferenceOfferFromSnapshot(player,service,*before);
    if (!result) return std::nullopt;
#if defined(COSMIC_ALT_PROGRESSION_FORWARD_CONFIRMATION_TEST)
    if (!queued)
    {
        if (progressionLimit!=shownLimit || disableDefaultProgression!=shownDefault ||
            sConfigMgr->GetOption<bool>("IndividualProgression.PersonalXPAwardCap.Enable",false)!=shownCap ||
            !display->Current([](std::string const& sql){return CharacterDatabase.Query(sql);},
                result->before.guid,result->before.account,false)) return std::nullopt;
        result->displayedEvidence=std::move(display);
        result->displayedLimit=shownLimit;
        result->displayedDefaultDisabled=shownDefault;
        result->displayedPersonalCap=shownCap;
    }
#endif
    return result;
#else
    (void)player; (void)service; (void)queued;
    return std::nullopt;
#endif
}

std::optional<IndividualProgression::ControlledReferenceOffer>
IndividualProgression::ReadReferenceOfferFromSnapshot(Player* player,
    IndividualProgressionAltPurchase::Service service,IndividualProgressionAltPurchase::Snapshot const& snapshot)
{
#if defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION) && defined(COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION) && COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION >= 2
    namespace P=IndividualProgressionAltPurchase;
    namespace T=IndividualProgressionAltTariff;
    bool const travel=service==P::Service::Travel;
    if ((!travel && service!=P::Service::NextTier && service!=P::Service::Complete) ||
        !player || !player->GetSession() || !enabled || !IsPaidExpansionActive() || !PaidExpansionStoreSaving() ||
        !sConfigMgr->GetOption<bool>("CharacterServices.Enable",false) ||
        !sConfigMgr->GetOption<bool>("CharacterServices.AltProgression.Enable",false))
        return std::nullopt;
    auto live=CaptureExpansionPurchasePreimage(player);
    if (!live || !P::MatchesExpansionPreimage(snapshot,*live)) return std::nullopt;
    auto before=std::optional<P::Snapshot>(snapshot);
    auto preference=CharacterDatabase.Query(
        "SELECT mode,reference_guid,revision FROM ip_alt_reference WHERE buyer_guid={}",before->guid);
    // The current durable purchase contract requires a persisted positive
    // preference revision. Do not fabricate one for an absent row.
    if (!preference || preference->GetRowCount()!=1) return std::nullopt;
    auto* f=preference->Fetch();
    if (f[0].IsNull() || f[2].IsNull()) return std::nullopt;
    auto mode=f[0].Get<uint8>();
    auto revision=f[2].Get<uint64>();
    if (!revision || (mode!=0 && mode!=1) || (mode==0)!=f[1].IsNull())
        return std::nullopt;
    uint32 chosen=mode==1?f[1].Get<uint32>():0;
    if (mode==1 && (!chosen || chosen==before->guid)) return std::nullopt;
    auto reports=ReadAuditedReferenceReports(player);
    if (!reports || reports->empty()) return std::nullopt;
    auto reference=mode==0?reports->begin():
        std::find_if(reports->begin(),reports->end(),[chosen](auto const& item){return item.guid==chosen;});
    if (reference==reports->end() || !reference->authorizationRevision) return std::nullopt;
    uint8 ceiling=travel?reference->eligibleStage:std::min<uint8>(reference->eligibleStage,7);
    if (!travel && progressionLimit>0 && progressionLimit<ceiling) ceiling=static_cast<uint8>(progressionLimit);
    auto const start=P::HighestStage(before->rewardedMarkers);
    std::optional<T::Quote> tariff;
    if (travel)
    {
        namespace V=IndividualProgressionAltTravel;
        if (!V::MayOffer(true,true,true,
            before->travelOperation?V::Ownership::Confirmed:V::Ownership::Unowned,
            {before->guid,reference->guid,before->account,before->account,ceiling,true},
            HasUsefulAltFlightMaster(player))) return std::nullopt;
        tariff=T::Quote{start,start,V::CostCopper,0,V::CostCopper};
    }
    else
        tariff=T::MakeQuote(start,ceiling,
            service==P::Service::NextTier?T::Kind::Next:T::Kind::Complete);
    if (!tariff || before->money<tariff->total) return std::nullopt;
    // Only the hidden IP markers belong to paid catch-up. Preserve
    // independent attunements and refuse missing or active marker quests.
    for (uint32 stage=tariff->start+1;stage<=tariff->target;++stage)
        if (!sObjectMgr->GetQuestTemplate(66000+stage) ||
            player->GetQuestStatus(66000+stage)!=QUEST_STATUS_NONE)
            return std::nullopt;
    auto current=CaptureExpansionPurchasePreimage(player);
    if (!current || !P::MatchesExpansionPreimage(*before,*current)) return std::nullopt;
    ControlledReferenceOffer result{service,*tariff,ceiling,reference->guid,revision,
        reference->authorizationRevision,std::move(*before)};
    return result;
#else
    (void)player; (void)service; (void)snapshot;
    return std::nullopt;
#endif
}

namespace
{
    bool SameReferenceOffer(IndividualProgression::ControlledReferenceOffer const& a,
        IndividualProgression::ControlledReferenceOffer const& b)
    {
        return a.service==b.service && a.ceiling==b.ceiling && a.referenceGuid==b.referenceGuid &&
            a.preferenceRevision==b.preferenceRevision && a.authorizationRevision==b.authorizationRevision &&
            a.tariff.start==b.tariff.start && a.tariff.target==b.tariff.target &&
            a.tariff.subtotal==b.tariff.subtotal && a.tariff.surcharge==b.tariff.surcharge &&
            a.tariff.total==b.tariff.total &&
            IndividualProgressionAltPurchase::SameSnapshot(a.before,b.before);
    }
}

bool IndividualProgression::QueueControlledVanillaPurchase(Player* player,ControlledVanillaOffer const& shown,
    IndividualProgressionAltPurchase::Quote const& quote,uint32 purchaseEpoch,bool exclusiveWritersVerified)
{
    if (shown.service!=IndividualProgressionAltPurchase::Service::NextTier &&
        shown.service!=IndividualProgressionAltPurchase::Service::Complete) return false;
    return QueueControlledReferencePurchase(player,shown,quote,purchaseEpoch,exclusiveWritersVerified);
}

bool IndividualProgression::QueueControlledTravelPurchase(Player* player,ControlledTravelOffer const& shown,
    IndividualProgressionAltPurchase::Quote const& quote,uint32 purchaseEpoch,bool exclusiveWritersVerified)
{
    if (shown.service!=IndividualProgressionAltPurchase::Service::Travel) return false;
    return QueueControlledReferencePurchase(player,shown,quote,purchaseEpoch,exclusiveWritersVerified);
}

namespace
{
    std::optional<uint32> ControlledPurchaseEpoch()
    {
        auto now=std::time(nullptr);
        if (now<=0 || static_cast<uint64>(now)>std::numeric_limits<uint32>::max())
            return std::nullopt;
        return static_cast<uint32>(now);
    }
}

std::optional<IndividualProgressionAltPurchase::PreparedExpansion>
IndividualProgression::PrepareConfirmedRelogPurchase(Player* player,ControlledExpansionOffer const& shown)
{
#if defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION) && defined(COSMIC_CONTROLLED_RELOG_QUOTE_IDENTITY_VERSION)
    namespace P=IndividualProgressionAltPurchase;
    namespace X=IndividualProgressionExclusiveExpansion;
    if (!player || !player->GetSession() || !player->GetSession()->IsAltProgressionOwnerCallback(player))
        return std::nullopt;
    auto fresh=ReadControlledExpansionOffer(player,shown.era);
    if (!fresh || fresh->era!=shown.era || fresh->copper!=shown.copper ||
        !P::SameSnapshot(shown.before,fresh->before)) return std::nullopt;
    auto epoch=ControlledPurchaseEpoch();
    if (!epoch) return std::nullopt;
    auto id=player->GetSession()->AllocateControlledQuoteIdentity(player,shown.era);
    if (!id) return std::nullopt;
    auto service=static_cast<Era>(shown.era)==Era::Tbc?P::Service::Tbc:P::Service::Wrath;
    uint8 stage=service==P::Service::Tbc?7:13;
    auto plan=P::PrepareConfirmedRelog(id->operationId,id->sessionEpoch,id->stateVersion,id->guid,id->account,
        service,stage,stage,0,0,0,shown.copper,shown.before,*epoch);
    return plan && X::Valid(*plan)?plan:std::nullopt;
#else
    (void)player; (void)shown;
    return std::nullopt;
#endif
}

std::optional<IndividualProgressionAltPurchase::PreparedExpansion>
IndividualProgression::PrepareConfirmedRelogPurchase(Player* player,ControlledReferenceOffer const& shown)
{
#if defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION) && defined(COSMIC_CONTROLLED_RELOG_QUOTE_IDENTITY_VERSION)
    namespace P=IndividualProgressionAltPurchase;
    namespace X=IndividualProgressionExclusiveExpansion;
    if (!player || !player->GetSession() || !player->GetSession()->IsAltProgressionOwnerCallback(player))
        return std::nullopt;
    auto fresh=ReadControlledReferenceOffer(player,shown.service,false);
    if (!fresh || !SameReferenceOffer(shown,*fresh)) return std::nullopt;
    auto epoch=ControlledPurchaseEpoch();
    if (!epoch) return std::nullopt;
    auto id=player->GetSession()->AllocateControlledQuoteIdentity(player,
        static_cast<uint8>(16+static_cast<uint8>(shown.service)));
    if (!id) return std::nullopt;
    auto plan=P::PrepareConfirmedRelog(id->operationId,id->sessionEpoch,id->stateVersion,id->guid,id->account,
        shown.service,shown.tariff.start,shown.tariff.target,shown.ceiling,shown.referenceGuid,
        shown.preferenceRevision,shown.tariff.total,shown.before,*epoch);
    return plan && X::Valid(*plan)?plan:std::nullopt;
#else
    (void)player; (void)shown;
    return std::nullopt;
#endif
}

bool IndividualProgression::QueueConfirmedProtectedPurchase(Player* player,ControlledExpansionOffer const& shown)
{
#if defined(COSMIC_MANAGED_IP_CONFIRMED_OFFER_API_VERSION) && defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION)
    // Native and legacy modes are exclusive. Refusal in native mode
    // is not permission to use the old controlled-relog debit path.
    if (WorldSession::ManagedIpOfferModeRequested())
        return QueueConfirmedManagedPurchase(player,shown);
#endif
#if defined(COSMIC_PROTECTED_SUCCESSOR_LOGIN_API_VERSION) && defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION)
    if (!WorldSession::ProtectedWriteOwnershipEnabled() ||
        !sConfigMgr->GetOption<bool>("CosmicAltProgression.ExperimentalVezrathPurchases",false) ||
        !sConfigMgr->GetOption<bool>("CosmicAltProgression.ExperimentalControlledRelogPayments",false) ||
        !sConfigMgr->GetOption<bool>("CharacterServices.Enable",false) ||
        !sConfigMgr->GetOption<bool>("CharacterServices.AltProgression.Enable",false))
        return false;
    auto plan=PrepareConfirmedRelogPurchase(player,shown);
    return plan && QueueControlledPurchasePlan(player,*plan,std::nullopt,shown);
#else
    (void)player; (void)shown;
    return false;
#endif
}

bool IndividualProgression::QueueConfirmedProtectedPurchase(Player* player,ControlledReferenceOffer const& shown)
{
#if defined(COSMIC_MANAGED_IP_CONFIRMED_OFFER_API_VERSION) && defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION)
    // Native and legacy modes are exclusive. Refusal in native mode
    // is not permission to use the old controlled-relog debit path.
    if (WorldSession::ManagedIpOfferModeRequested())
        return QueueConfirmedManagedPurchase(player,shown);
#endif
#if defined(COSMIC_PROTECTED_SUCCESSOR_LOGIN_API_VERSION) && defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION)
    if (!WorldSession::ProtectedWriteOwnershipEnabled() ||
        !sConfigMgr->GetOption<bool>("CosmicAltProgression.ExperimentalVezrathPurchases",false) ||
        !sConfigMgr->GetOption<bool>("CosmicAltProgression.ExperimentalControlledRelogPayments",false) ||
        !sConfigMgr->GetOption<bool>("CharacterServices.Enable",false) ||
        !sConfigMgr->GetOption<bool>("CharacterServices.AltProgression.Enable",false))
        return false;
    auto plan=PrepareConfirmedRelogPurchase(player,shown);
    return plan && QueueControlledPurchasePlan(player,*plan,shown);
#else
    (void)player; (void)shown;
    return false;
#endif
}

bool IndividualProgression::QueueConfirmedManagedPurchase(Player* player,ControlledExpansionOffer const& shown)
{
#if defined(COSMIC_MANAGED_IP_CONFIRMED_OFFER_API_VERSION) && defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION)
    namespace P=IndividualProgressionAltPurchase;
    namespace W=Acore::CharacterWriteOrdering;
    namespace M=IndividualProgressionManagedPurchase;
    if (!player || !player->GetSession() || !IsKnownEra(shown.era)) return false;
    auto* session=player->GetSession();
    auto* owner=sWorldSessionMgr->GetManagedCharacterCoordinator();
    auto fence=session->ReadConfirmedManagedIpFence(player,shown.era);
    if (!owner || !fence) return false;
    auto fresh=ReadControlledExpansionOffer(player,shown.era);
    auto before=ReadManagedExpansionPurchaseSnapshot(player,*owner,*fence,true);
    if (!fresh || !before || fresh->era!=shown.era || fresh->copper!=shown.copper ||
        !P::SameSnapshot(shown.before,fresh->before) || !P::SameSnapshot(shown.before,*before)) return false;
    auto epoch=ControlledPurchaseEpoch();
    if (!epoch) return false;
    auto id=session->AllocateManagedIpQuoteIdentity(player,shown.era,*fence);
    if (!id) return false;
    auto service=static_cast<Era>(shown.era)==Era::Tbc?P::Service::Tbc:P::Service::Wrath;
    uint8 const stage=service==P::Service::Tbc?7:13;
    auto prepared=P::PrepareConfirmedRelog(id->operationId,id->sessionEpoch,id->stateVersion,id->guid,id->account,
        service,stage,stage,0,0,0,shown.copper,*before,*epoch);
    if (!prepared) return false;
    M::Plan plan{*fence,prepared->quote,prepared->before,*epoch,true};
    return session->BeginManagedIpExpansionPurchase(plan);
#else
    (void)player; (void)shown; return false;
#endif
}

bool IndividualProgression::QueueConfirmedManagedPurchase(Player* player,ControlledReferenceOffer const& shown)
{
#if defined(COSMIC_MANAGED_IP_CONFIRMED_OFFER_API_VERSION) && defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION)
    namespace P=IndividualProgressionAltPurchase;
    if (!player || !player->GetSession()) return false;
    auto* session=player->GetSession();
    auto* owner=sWorldSessionMgr->GetManagedCharacterCoordinator();
    auto const token=static_cast<uint8>(16+static_cast<uint8>(shown.service));
    auto fence=session->ReadConfirmedManagedIpFence(player,token);
    if (!owner || !fence) return false;
    auto fresh=ReadManagedReferenceOffer(player,*owner,*fence,shown.service);
    if (!fresh || !SameReferenceOffer(shown,*fresh)) return false;
    auto epoch=ControlledPurchaseEpoch();
    if (!epoch) return false;
    auto id=session->AllocateManagedIpQuoteIdentity(player,token,*fence);
    if (!id) return false;
    auto prepared=P::PrepareConfirmedRelog(id->operationId,id->sessionEpoch,id->stateVersion,id->guid,id->account,
        shown.service,shown.tariff.start,shown.tariff.target,shown.ceiling,shown.referenceGuid,
        shown.preferenceRevision,shown.tariff.total,shown.before,*epoch);
    if (!prepared) return false;
    auto plan=PrepareManagedReferencePurchase(player,*owner,*fence,shown,prepared->quote,*epoch);
    return plan && session->BeginManagedIpExpansionPurchase(*plan);
#else
    (void)player; (void)shown; return false;
#endif
}

bool IndividualProgression::QueueControlledReferencePurchase(Player* player,ControlledReferenceOffer const& shown,
    IndividualProgressionAltPurchase::Quote const& quote,uint32 purchaseEpoch,bool exclusiveWritersVerified)
{
#if defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION) && defined(COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION) && COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION >= 2
    namespace P=IndividualProgressionAltPurchase;
    namespace X=IndividualProgressionExclusiveExpansion;
    if (!exclusiveWritersVerified || !player || !player->GetSession() ||
        !player->GetSession()->IsAltProgressionOwnerCallback(player) ||
        !sConfigMgr->GetOption<bool>("CosmicAltProgression.ExperimentalControlledRelogPayments",false))
        return false;
    auto fresh=ReadControlledReferenceOffer(player,shown.service,false);
    if (!fresh || !SameReferenceOffer(shown,*fresh) ||
        quote.service!=shown.service || quote.start!=shown.tariff.start || quote.target!=shown.tariff.target ||
        quote.ceiling!=shown.ceiling || quote.referenceGuid!=shown.referenceGuid ||
        quote.referenceVersion!=shown.preferenceRevision || quote.copper!=shown.tariff.total)
        return false;
    auto after=P::ExpectedAfter(quote,shown.before,purchaseEpoch);
    if (!after) return false;
    P::PreparedExpansion plan{quote,shown.before,*after,purchaseEpoch};
    if (!X::Valid(plan)) return false;
    return QueueControlledPurchasePlan(player,plan,shown);
#else
    (void)player; (void)shown; (void)quote; (void)purchaseEpoch; (void)exclusiveWritersVerified;
    return false;
#endif
}

bool IndividualProgression::QueueControlledExpansionPurchase(Player* player,
    IndividualProgressionAltPurchase::Quote const& shown,
    IndividualProgressionAltPurchase::Quote const& fresh,
    IndividualProgressionAltPurchase::Snapshot const& before,uint32 purchaseEpoch,
    bool exclusiveWritersVerified)
{
#if defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION) && defined(COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION) && COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION >= 2
    namespace X=IndividualProgressionExclusiveExpansion;
    namespace P=IndividualProgressionAltPurchase;
    if (!exclusiveWritersVerified || !player || !player->GetSession() ||
        !player->GetSession()->IsAltProgressionOwnerCallback(player) ||
        !sConfigMgr->GetOption<bool>("CosmicAltProgression.ExperimentalControlledRelogPayments",false) ||
        !sConfigMgr->GetOption<bool>("CharacterServices.Enable",false) ||
        !sConfigMgr->GetOption<bool>("CharacterServices.AltProgression.Enable",false))
        return false;
    auto prepared=PrepareExpansionPurchase(player,shown,fresh,before,purchaseEpoch);
    if (!prepared || !X::Valid(*prepared)) return false;
    return QueueControlledPurchasePlan(player,*prepared,std::nullopt);
#else
    (void)player; (void)shown; (void)fresh; (void)before; (void)purchaseEpoch; (void)exclusiveWritersVerified;
    return false;
#endif
}

bool IndividualProgression::QueueControlledPurchasePlan(Player* player,
    IndividualProgressionAltPurchase::PreparedExpansion const& plan,
    std::optional<ControlledReferenceOffer> referenceOffer,
    std::optional<ControlledExpansionOffer> expansionOffer)
{
#if defined(COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION) && defined(COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION) && COSMIC_CONTROLLED_RELOG_SAVE_API_VERSION >= 2 && defined(COSMIC_CONTROLLED_RELOG_QUOTE_IDENTITY_VERSION)
    namespace X=IndividualProgressionExclusiveExpansion;
    namespace P=IndividualProgressionAltPurchase;
    using Delivery=WorldSession::ControlledRelogDelivery;
    (void)expansionOffer;
    if (!player || !player->GetSession() || !player->GetSession()->IsAltProgressionOwnerCallback(player) ||
        !X::Valid(plan) ||
        (X::Vanilla(plan.quote.service) || plan.quote.service==P::Service::Travel)!=referenceOffer.has_value() ||
        (referenceOffer && referenceOffer->service!=plan.quote.service) ||
        (!referenceOffer && plan.quote.service!=P::Service::Tbc && plan.quote.service!=P::Service::Wrath))
        return false;
    auto const& q=plan.quote;
    uint8 const serviceToken=referenceOffer?
        static_cast<uint8>(16+static_cast<uint8>(q.service)):
        static_cast<uint8>(q.service==P::Service::Tbc?Era::Tbc:Era::Wrath);
    if (q.policyVersion!=P::ControlledRelogPolicyRevision ||
        !player->GetSession()->MatchesControlledQuoteIdentity(player,
            {q.operationId,q.sessionEpoch,q.stateVersion,q.buyerGuid,q.account,serviceToken}))
        return false;
    // Freeze the reference input set on the consumed confirmation,
    // before logout. A later valid-looking but different receipt or
    // candidate set must not silently replace the confirmed selection.
    std::optional<X::ReferenceSelectionGuard> guard;
    if (referenceOffer)
    {
        guard=X::CaptureReferenceSelection(plan,referenceOffer->authorizationRevision,
            static_cast<uint8>(progressionLimit>0?std::min<uint32>(progressionLimit,18):0));
        if (!guard) return false;
    }
#if defined(COSMIC_ALT_PROGRESSION_FORWARD_CONFIRMATION_TEST)
    // Bind the consumed confirmation while the original owner is attached.
    // This is an isolated candidate using version-1 trust/baseline schema.
    // Legacy authority is still mandatory; structural evidence grants none.
    namespace O=IndividualProgressionForwardOffer;
    if (!ForwardRuntimeActivationApproved() || !WorldSession::ProtectedWriteOwnershipEnabled()) return false;
    bool const single=!referenceOffer.has_value();
    if (single!=expansionOffer.has_value()) return false;
    auto const& display=single?expansionOffer->displayedEvidence:referenceOffer->displayedEvidence;
    auto const confirmedLimit=single?expansionOffer->displayedLimit:referenceOffer->displayedLimit;
    auto const confirmedDefaultDisabled=single?expansionOffer->displayedDefaultDisabled:referenceOffer->displayedDefaultDisabled;
    auto const confirmedPersonalCap=single?expansionOffer->displayedPersonalCap:referenceOffer->displayedPersonalCap;
    if (!display || progressionLimit!=confirmedLimit || disableDefaultProgression!=confirmedDefaultDisabled ||
        sConfigMgr->GetOption<bool>("IndividualProgression.PersonalXPAwardCap.Enable",false)!=confirmedPersonalCap)
        return false;
    auto evidence=display->Bind([](std::string const& sql){return CharacterDatabase.Query(sql);},
        q.operationId,q.buyerGuid,q.account,single);
    if (!evidence) return false;
#endif
    // Only immutable values survive logout; no Player or session pointer
    // is captured. This is not a caller that establishes writer coverage.
    return player->GetSession()->QueueControlledRelogSave(plan.quote.operationId,
        [this,plan,referenceOffer,guard
#if defined(COSMIC_ALT_PROGRESSION_FORWARD_CONFIRMATION_TEST)
            ,evidence,single,confirmedLimit,confirmedDefaultDisabled,confirmedPersonalCap
#endif
        ](Player* current,uint64 operation)
        {
            if (!current || operation!=plan.quote.operationId ||
                !sConfigMgr->GetOption<bool>("CharacterServices.Enable",false) ||
                !sConfigMgr->GetOption<bool>("CharacterServices.AltProgression.Enable",false))
                return false;
#if defined(COSMIC_ALT_PROGRESSION_FORWARD_CONFIRMATION_TEST)
            if (!ForwardRuntimeActivationApproved() || !WorldSession::ProtectedWriteOwnershipEnabled() || !evidence ||
                progressionLimit!=confirmedLimit || disableDefaultProgression!=confirmedDefaultDisabled ||
                sConfigMgr->GetOption<bool>("IndividualProgression.PersonalXPAwardCap.Enable",false)!=confirmedPersonalCap ||
                !O::Matches([](std::string const& sql){return CharacterDatabase.Query(sql);},*evidence,
                    plan.quote.operationId,plan.quote.buyerGuid,plan.quote.account,single))
                return false;
#endif
            if (referenceOffer)
            {
                auto fresh=ReadControlledReferenceOffer(current,referenceOffer->service,true);
                if (!fresh || !SameReferenceOffer(*referenceOffer,*fresh) || !guard)
                    return false;
                auto proof=CharacterDatabase.Query("SELECT IF((1{}),1,0)",
                    X::ExactReferenceSelection(plan,&*guard));
                return proof && proof->GetRowCount()==1 && !proof->Fetch()[0].IsNull() &&
                    proof->Fetch()[0].Get<uint32>()==1;
            }
            auto const era=static_cast<uint8>(plan.quote.service==P::Service::Tbc?Era::Tbc:Era::Wrath);
            auto live=CaptureExpansionPurchasePreimage(current);
            return live && P::MatchesExpansionPreimage(plan.before,*live) &&
                CanPurchaseExpansion(current,era,plan.quote.copper)==PurchaseResult::Success;
        },
        [this,plan,referenceOffer,guard
#if defined(COSMIC_ALT_PROGRESSION_FORWARD_CONFIRMATION_TEST)
            ,evidence,single,confirmedLimit,confirmedDefaultDisabled,confirmedPersonalCap
#endif
        ](WorldSession& session,uint64 operation,uint32 guid,uint32 account)
        {
            if (operation!=plan.quote.operationId || guid!=plan.quote.buyerGuid ||
                account!=plan.quote.account || !session.HasVerifiedControlledRelogSave(operation,guid,account) ||
                !sConfigMgr->GetOption<bool>("CharacterServices.Enable",false) ||
                !sConfigMgr->GetOption<bool>("CharacterServices.AltProgression.Enable",false) ||
                !sConfigMgr->GetOption<bool>("CosmicAltProgression.ExperimentalControlledRelogPayments",false) ||
                !IsPaidExpansionActive() || !PaidExpansionStoreSaving())
                return Delivery::Refused;
#if defined(COSMIC_ALT_PROGRESSION_FORWARD_CONFIRMATION_TEST)
            if (!ForwardRuntimeActivationApproved() || !WorldSession::ProtectedWriteOwnershipEnabled() || !evidence ||
                progressionLimit!=confirmedLimit || disableDefaultProgression!=confirmedDefaultDisabled ||
                sConfigMgr->GetOption<bool>("IndividualProgression.PersonalXPAwardCap.Enable",false)!=confirmedPersonalCap)
                return Delivery::Refused;
#endif
            if (referenceOffer)
            {
                if (!guard || !enabled || (X::Vanilla(plan.quote.service) && progressionLimit>0 &&
                    progressionLimit<referenceOffer->ceiling)) return Delivery::Refused;
                // Do not recapture a replacement snapshot after detach.
                // Reservation and debit independently test the original
                // confirmed guard under the exclusive SQL boundary.
                for (uint32 stage=plan.quote.start+1;stage<=plan.quote.target;++stage)
                    if (!sObjectMgr->GetQuestTemplate(66000+stage)) return Delivery::Refused;
                // The durable transaction repeats reference preference,
                // authority and exact buyer snapshot predicates.
            }
            else
            {
                // Configuration or entry templates may change during the
                // asynchronous final save. Reapply the realm policy before
                // reserving/debiting, not just while the buyer was attached.
                auto const era=plan.quote.service==P::Service::Tbc?Era::Tbc:Era::Wrath;
                bool const entryAvailable=era!=Era::Tbc ||
                    (sObjectMgr->GetQuestTemplate(66000+TbcEntryStage) &&
                     sObjectMgr->GetQuestTemplate(INTO_THE_BREACH));
                if (!MayDeliverExpansion(era,progressionLimit,disableDefaultProgression,entryAvailable))
                    return Delivery::Refused;
            }
#if defined(COSMIC_PROTECTED_SUCCESSOR_LOGIN_API_VERSION)
            // The matched Core now binds the exact Player epoch through
            // final save and detachment. Never fall back to the legacy
            // exclusive SQL dispatcher if the protected path refuses.
#if defined(COSMIC_ALT_PROGRESSION_FORWARD_CONFIRMATION_TEST)
            // Never recapture after detach or retry without the original guard.
            auto outcome=IndividualProgressionProtectedPurchase::Deliver(plan,guard?&*guard:nullptr,&*evidence);
#else
            auto outcome=IndividualProgressionProtectedPurchase::Deliver(plan,guard?&*guard:nullptr);
#endif
#else
            auto outcome=X::DeliverReservedOffline(plan,true,guard?&*guard:nullptr);
#endif
            switch (outcome)
            {
                case X::OfflineDelivery::Settled: return Delivery::Settled;
                case X::OfflineDelivery::Retained: return Delivery::Retained;
                case X::OfflineDelivery::Uncertain: return Delivery::Uncertain;
                case X::OfflineDelivery::Refused:
                case X::OfflineDelivery::BusyBeforeReservation: return Delivery::Refused;
            }
            return Delivery::Uncertain;
        });
#else
    (void)player; (void)plan; (void)referenceOffer; (void)expansionOffer;
    return false;
#endif
}

bool IndividualProgression::CanPrepareExpansionReconciliation(Player* player,
    IndividualProgressionAltPurchase::PreparedExpansion const& plan,
    IndividualProgressionAltPurchase::ExpansionSettlement const& settlement,
    IndividualProgressionAltPurchase::Snapshot const& observed)
{
    // Exact current Player context and durable lease are caller obligations.
    // No writes, money hooks, phasing, or success acknowledgement here.
    auto live = CaptureExpansionPurchasePreimage(player);
    return live && IndividualProgressionAltPurchase::CanPrepareReconciliation(plan,settlement,observed,*live);
}

IndividualProgression::ExpansionReconcileResult IndividualProgression::ApplyVerifiedExpansionResult(
    Player* player, Acore::CharacterWriteOrdering::SessionLeases& leases,
    IndividualProgressionAltPurchase::PreparedExpansion const& plan,
    IndividualProgressionAltPurchase::ExpansionSettlement const& settlement,
    IndividualProgressionAltPurchase::Snapshot const& observed)
{
#if defined(COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION) && COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION >= 4 && \
    defined(COSMIC_PURCHASE_RECONCILIATION_COMPLETION_API_VERSION) && COSMIC_PURCHASE_RECONCILIATION_COMPLETION_API_VERSION >= 1 && \
    defined(COSMIC_ALT_PROGRESSION_WORLD_CALLBACK_API_VERSION) && COSMIC_ALT_PROGRESSION_WORLD_CALLBACK_API_VERSION >= 1
    namespace P = IndividualProgressionAltPurchase;
    using Result = ExpansionReconcileResult;
    // Caller must be on the actual Player owner context, with all writers
    // and conflicting gameplay held, including derived quest/achievement
    // changes. Local lease ownership alone does not establish that fact.
    if (!player || !player->GetSession() || player->GetSession()->GetPlayer()!=player ||
        !player->HasPaidExpansionSnapshotLoad() ||
        !player->GetSession()->IsAltProgressionOwnerCallback(player) ||
        !CanPrepareExpansionReconciliation(player,plan,settlement,observed))
        return Result::Refused;
    auto const next = ReceiptPolicy::DecodeRaw(observed.expansionRaw,observed.expansionRowPresent);
    if (!next) return Result::Refused;

    if (!leases.ClaimPurchaseReconciliation({settlement.guid,settlement.account,settlement.sessionEpoch},
        settlement.originalRevision,settlement.operationId))
        return Result::Refused;

    // Once claimed, never replay a partial application or refund an
    // already committed debit. Keep the lane until authoritative recovery.
    try
    {
        if (settlement.outcome == P::Outcome::VerifiedNoEffect)
        {
            // CanPrepareExpansionReconciliation verified the unchanged live
            // preimage and durable no-effect outcome before the claim.
            return leases.CompletePurchaseReconciliation(
                {settlement.guid,settlement.account,settlement.sessionEpoch},
                settlement.originalRevision,settlement.operationId,
                Acore::CharacterWriteOrdering::MutationOutcome::VerifiedNoEffect)
                ? Result::NoEffect : Result::BlockedAfterStart;
        }

        {
            std::unique_lock<std::shared_mutex> lock(_paidExpansionLock);
            auto const ledger = _paidExpansionLedgers.find(settlement.guid);
            if (ledger == _paidExpansionLedgers.end() ||
                ReceiptPolicy::Serialize(ledger->second) != plan.before.expansionRaw)
                return Result::BlockedAfterStart;
            // Allocate the flag entry before touching Player state.
            auto bits = _paidExpansionFlags.try_emplace(settlement.guid,0).first;
            if (!player->ReplaceCachedPaidExpansionReceipt(plan.before.expansionRaw,observed.expansionRaw))
                return Result::BlockedAfterStart;
            ledger->second = next.ledger;
            bits->second = (next.ledger.fields[ReceiptPolicy::TbcFlag] != FlagNone ? PaidExpansionBitTbc : 0) |
                (next.ledger.fields[ReceiptPolicy::WrathFlag] != FlagNone ? PaidExpansionBitWrath : 0);
        }
        // Absolute already-committed balance, NOT a second ModifyMoney
        // charge. SetMoney updates quest/achievement state. The mutable
        // pre-debit OnPlayerMoneyChanged hook is intentionally not replayed
        // after commit. Its compatibility policy remains a release blocker;
        // this function has no runtime callers until reviewed.
        player->SetMoney(observed.money);

        if (!player->GetSession() || !player->GetSession()->IsAltProgressionOwnerCallback(player))
            return Result::BlockedAfterStart;
        auto const actual = CaptureExpansionPurchasePreimage(player);
        if (!actual || actual->guid!=observed.guid || actual->account!=observed.account ||
            actual->money!=observed.money || actual->rewardedMarkers!=observed.rewardedMarkers ||
            actual->canonicalReceipt!=observed.expansionRaw)
            return Result::BlockedAfterStart;
        // No SaveToDB, slot release, phasing refresh or success message.
        // The owner must settle all derived writes and the durable slot.
        return leases.CompletePurchaseReconciliation(
            {settlement.guid,settlement.account,settlement.sessionEpoch},
            settlement.originalRevision,settlement.operationId,
            Acore::CharacterWriteOrdering::MutationOutcome::VerifiedCommit)
            ? Result::Applied : Result::BlockedAfterStart;
    }
    catch (...)
    {
        return Result::BlockedAfterStart;
    }
#else
    return ExpansionReconcileResult::Refused;
#endif
}

#ifdef COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION
namespace
{
    namespace W = Acore::CharacterWriteOrdering;
    namespace P = IndividualProgressionAltPurchase;
    namespace M = IndividualProgressionManagedPurchase;

    bool IsExactManagedExpansionOwner(Player* player,W::DurableCharacterFence const& fence)
    {
        return player && player->GetSession() && player->GetSession()->GetPlayer()==player &&
            player->HasPaidExpansionSnapshotLoad() &&
            player->GetSession()->IsAltProgressionOwnerCallback(player) &&
            W::ManagedCharacterAdmissionSql::Valid(fence) &&
            player->GetGUID().GetCounter()==fence.key.guid &&
            player->GetSession()->GetAccountId()==fence.key.account;
    }

    std::optional<M::Plan> ExactManagedPlan(W::DurableCharacterFence const& fence,
        P::PreparedExpansion const& plan)
    {
        M::Plan sql{fence,plan.quote,plan.before,plan.purchaseEpoch};
#ifdef COSMIC_MANAGED_IP_EXPANSION_PURCHASE_API_VERSION
        sql.nativeSharedOwner=true;
#endif
        if (!M::Valid(sql) || (plan.quote.service!=P::Service::Tbc && plan.quote.service!=P::Service::Wrath))
            return std::nullopt;
        auto after=P::ExpectedAfter(plan.quote,plan.before,plan.purchaseEpoch);
        if (!after || !P::SameSnapshot(*after,plan.after)) return std::nullopt;
        return sql;
    }
}

#ifdef COSMIC_MANAGED_IP_EXPANSION_PURCHASE_API_VERSION
namespace
{
    namespace X=IndividualProgressionExclusiveExpansion;
    bool NativeReferenceService(P::Service service)
    { return X::Vanilla(service) || service==P::Service::Travel; }

    bool ValidNativeExpansionPlan(M::Plan const& plan)
    {
        if (!plan.nativeSharedOwner || !M::Valid(plan) || !plan.before.expansionRowPresent ||
            plan.quote.policyVersion!=P::ControlledRelogPolicyRevision) return false;
        auto after=P::ExpectedAfter(plan.quote,plan.before,plan.purchaseEpoch);
        if (!after || !X::Valid({plan.quote,plan.before,*after,plan.purchaseEpoch})) return false;
        if (NativeReferenceService(plan.quote.service))
            return plan.referenceSelection && plan.referenceAuthorityRevision && plan.referenceProgressionLimit<=18;
        return !plan.referenceSelection && !plan.referenceAuthorityRevision && !plan.referenceProgressionLimit;
    }

    // Fixed native builders derive debit guards only from the typed plan
    // and established authorization policy. No arbitrary module SQL.
    // Reference changes after debit never undo a settled purchase.
    W::ManagedCharacterCoordinator::PurchaseSql NativeCoordinatorSql(M::Plan const& plan)
    {
        if (!ValidNativeExpansionPlan(plan)) throw std::invalid_argument("invalid native IP plan");
        P::PreparedExpansion prepared{plan.quote,plan.before,*P::ExpectedAfter(plan.quote,plan.before,plan.purchaseEpoch),plan.purchaseEpoch};
        auto reference=X::ReferenceAtConfirmation(prepared)+
            X::ExactReferenceSelection(prepared,plan.referenceSelection.get())+X::NewMarkersClear(prepared);
        auto before=reference+X::ExpansionAtConfirmation(prepared);
        auto effect=reference+X::ExpansionAtConfirmation(prepared,plan.quote.operationId);
        if (before.empty() || effect.empty()) throw std::invalid_argument("missing native debit authority");
        auto sql=M::CoordinatorSql(plan);
        sql.reserve=[plan,before]{return M::Detail::Reserve(plan.fence.key,plan.fence.revision,
            plan.quote,plan.before,plan.purchaseEpoch,false,true,before);};
        sql.apply=[plan,effect]{return M::Detail::Apply(plan.fence.key,plan.fence.revision+1,
            plan.quote,plan.before,plan.purchaseEpoch,true,effect);};
        return sql;
    }

    bool SameNativeExpansionPlan(M::Plan const& a,M::Plan const& b)
    {
        return a.nativeSharedOwner==b.nativeSharedOwner &&
            a.fence.key.guid==b.fence.key.guid && a.fence.key.account==b.fence.key.account &&
            a.fence.key.token==b.fence.key.token && a.fence.epoch==b.fence.epoch &&
            a.fence.revision==b.fence.revision && a.purchaseEpoch==b.purchaseEpoch &&
            a.referenceAuthorityRevision==b.referenceAuthorityRevision &&
            a.referenceProgressionLimit==b.referenceProgressionLimit &&
            bool(a.referenceSelection)==bool(b.referenceSelection) &&
            (!a.referenceSelection || *a.referenceSelection==*b.referenceSelection) &&
            P::SameQuote(a.quote,b.quote) && P::SameSnapshot(a.before,b.before);
    }

    bool MatchesNativeExpansionPlayer(Player* player,P::Snapshot const& expected)
    {
        if (!player || player->GetMoney()!=expected.money ||
            player->GetGUID().GetCounter()!=expected.guid ||
            !player->GetSession() || player->GetSession()->GetAccountId()!=expected.account) return false;
        uint32 markers=0;
        for (uint8 stage=1;stage<=18;++stage)
            if (player->GetQuestStatus(66000+stage)==QUEST_STATUS_REWARDED)
                markers|=P::StageBit(stage);
        std::string receipt;
        return expected.expansionRowPresent && markers==expected.rewardedMarkers &&
            player->TryGetCachedPaidExpansionReceipt(receipt) && receipt==expected.expansionRaw;
    }
}

// Definitions live with IP's existing typed policy and SQL, not a second
// Core tariff implementation. No reference from Core when IP is absent.
bool WorldSession::MatchesManagedIpPurchaseContext(M::Plan const& plan,
    ManagedIpPurchasePhase phase,bool requireRetained)
{
    auto* owner=sWorldSessionMgr->GetManagedCharacterCoordinator();
    auto* player=GetPlayer();
    auto const coverage=_commissionedIpPurchaseCoverage;
    auto retained=_pendingManagedIpPurchase;
    if (!owner || !coverage || !ValidNativeExpansionPlan(plan) ||
        !MatchesManagedCharacterAttachment(*owner,plan.fence,player) ||
        (requireRetained && (!retained || !SameNativeExpansionPlan(*retained,plan) ||
            !owner->MatchesPurchasePlan(M::CoordinatorSql(plan)))) ||
        (!requireRetained && (retained || !owner->MatchesAttachedFence(plan.fence))))
        return false;
    return coverage(player,plan,phase) && _commissionedIpPurchaseCoverage==coverage &&
        _pendingManagedIpPurchase==retained &&
        MatchesManagedCharacterAttachment(*owner,plan.fence,player);
}

bool IndividualProgression::MatchesManagedTravelCache(Player const* player,uint64 operation)
{
    if (!player || !player->GetSession()) return false;
    std::shared_lock<std::shared_mutex> lock(_altTravelLoginLock);
    auto it=_altTravelLoginReceipts.find(player->GetGUID().GetCounter());
    if (!operation) return it==_altTravelLoginReceipts.end();
    return it!=_altTravelLoginReceipts.end() && it->second.incarnation==player &&
        it->second.account==player->GetSession()->GetAccountId() && it->second.operation==operation;
}

bool IndividualProgression::PublishManagedTravelCache(Player const* player,uint64 operation)
{
    if (!player || !player->GetSession() || !operation) return false;
    std::unique_lock<std::shared_mutex> lock(_altTravelLoginLock);
    auto const guid=player->GetGUID().GetCounter();
    auto const account=player->GetSession()->GetAccountId();
    // Never replace another incarnation or a previously owned entitlement.
    auto [it,inserted]=_altTravelLoginReceipts.try_emplace(guid,AltTravelLoginReceipt{player,account,operation});
    return inserted || (it->second.incarnation==player && it->second.account==account && it->second.operation==operation);
}

bool WorldSession::BeginManagedIpExpansionPurchase(M::Plan const& plan)
{
    auto* owner=sWorldSessionMgr->GetManagedCharacterCoordinator();
    auto* player=GetPlayer();
    if (!owner || _managedIpPurchaseActive || _pendingManagedIpPurchase ||
        _pendingChallengeHardcoreDeath || _pendingChallengeRewardBatch || _pendingChallengeSemiPenalty ||
        _challengeRewardCreationActive || _heldChallengeRewardCreation || _heldChallengeRewardCreationItem ||
        _pendingChallengeRewardMail || _pendingChallengeRewardItem || _completedChallengeRewardMail ||
        HasControlledRelogSavePending() || !ValidNativeExpansionPlan(plan)) return false;
#if defined(COSMIC_MANAGED_IP_CONFIRMED_OFFER_API_VERSION)
    uint8 const serviceToken=NativeReferenceService(plan.quote.service)?
        static_cast<uint8>(16+static_cast<uint8>(plan.quote.service)):
        static_cast<uint8>(plan.quote.service==P::Service::Tbc?IndividualProgressionExpansionPolicy::Era::Tbc:
            IndividualProgressionExpansionPolicy::Era::Wrath);
    if (!ManagedIpOfferModeRequested() || HasManagedIpPurchasePending() ||
        !MatchesControlledQuoteIdentity(player,{plan.quote.operationId,plan.quote.sessionEpoch,plan.quote.stateVersion,
            plan.quote.buyerGuid,plan.quote.account,serviceToken})) return false;
#endif
    _managedIpPurchaseActive=true;
    struct Reset { bool& active; ~Reset(){active=false;} } reset{_managedIpPurchaseActive};
    if (!MatchesManagedIpPurchaseContext(plan,ManagedIpPurchasePhase::Reserve,false) ||
        !MatchesNativeExpansionPlayer(player,plan.before) ||
        !sIndividualProgression->MatchesManagedTravelCache(player,plan.before.travelOperation)) return false;
    // Reject an active/dirty hidden marker before reserving any payment.
    // Only the exact durable purchased rows may later be hydrated.
    if (X::Vanilla(plan.quote.service))
        for (uint32 stage=plan.quote.start+1;stage<=plan.quote.target;++stage)
        {
            uint32 const quest=66000+stage;
            if (player->m_QuestStatus.count(quest) || player->m_QuestStatusSave.count(quest) ||
                player->m_RewardedQuests.count(quest) || player->m_RewardedQuestsSave.count(quest))
                return false;
        }
    // Reuse the existing fresh owner eligibility and exact durable
    // snapshot; caller-provided price/preimage alone grants no authority.
    auto durable=sIndividualProgression->ReadManagedExpansionPurchaseSnapshot(player,*owner,plan.fence,true);
    if (!durable || !P::SameSnapshot(*durable,plan.before)) return false;
    if (NativeReferenceService(plan.quote.service))
    {
        if (!sIndividualProgression->RevalidateManagedReferencePurchase(player,plan)) return false;
    }
    else if (!sIndividualProgression->PrepareExpansionPurchase(player,plan.quote,plan.quote,*durable,plan.purchaseEpoch))
        return false;
    if (!MatchesManagedIpPurchaseContext(plan,ManagedIpPurchasePhase::Reserve,false)) return false;
    auto builders=NativeCoordinatorSql(plan);
#if defined(COSMIC_MANAGED_IP_CONFIRMED_OFFER_API_VERSION)
    // Final check after all read-only quote and evidence construction.
    // A DB read that consumed the remaining offer lifetime cannot debit.
    if (!MatchesManagedIpConfirmation(player,serviceToken) ||
        !MatchesControlledQuoteIdentity(player,{plan.quote.operationId,plan.quote.sessionEpoch,plan.quote.stateVersion,
            plan.quote.buyerGuid,plan.quote.account,serviceToken}) ||
        !owner->MatchesAttachedFence(plan.fence)) return false;
#endif
    _pendingManagedIpPurchase=std::make_shared<M::Plan const>(plan);
#if defined(COSMIC_MANAGED_IP_CONFIRMED_OFFER_API_VERSION)
    _managedIpPurchasePendingFlag.store(true);
#endif
    auto held=owner->BeginPurchaseInternal(plan.fence.key,plan.quote.operationId,true);
    if (!held) return false; // conservative retained original; no fallback
    W::ManagedSessionAttachment session{_managedSessionToken,_altOwnerAttachmentGeneration};
    if (!owner->MatchesSessionAttachment(plan.fence,session) ||
        !owner->SubmitPurchaseInternal(std::move(builders),true))
    { owner->BlockNativePurchase(plan.fence,session,plan.quote.operationId); return false; }
#if defined(COSMIC_MANAGED_IP_CONFIRMED_OFFER_API_VERSION)
    _managedIpPurchasePoll=[](WorldSession& session){session.AdvanceManagedIpPurchase();};
#endif
    return true;
}

bool WorldSession::DecideManagedIpExpansionPurchase(M::Plan const& plan,P::Quote const& fresh)
{
    auto* owner=sWorldSessionMgr->GetManagedCharacterCoordinator();
    auto* player=GetPlayer();
    if (!owner || _managedIpPurchaseActive) return false;
    _managedIpPurchaseActive=true;
    struct Reset { bool& active; ~Reset(){active=false;} } reset{_managedIpPurchaseActive};
    if (!MatchesManagedIpPurchaseContext(plan,ManagedIpPurchasePhase::Decide,true)) return false;
    bool authorize=false;
    if (NativeReferenceService(plan.quote.service))
        authorize=P::SameQuote(plan.quote,fresh) && sIndividualProgression->RevalidateManagedReferencePurchase(player,plan);
    else
    {
        // Only the actual positively reserved original operation may
        // be excluded from the legacy final-stage active-operation guard.
        if (owner->Status(plan.fence.key.guid)!=W::ManagedCharacterCoordinator::State::PurchaseReserved)
            return false;
        auto proof=CharacterDatabase.Query("SELECT IF(({}),1,0)",M::Reserved(plan));
        if (!proof || proof->GetRowCount()!=1 || proof->GetFieldCount()!=1 ||
            proof->Fetch()[0].IsNull() || proof->Fetch()[0].Get<uint32>()!=1)
            return false;
        auto live=sIndividualProgression->CaptureExpansionPurchasePreimage(player);
        auto const era=static_cast<uint8>(plan.quote.service==P::Service::Tbc?IndividualProgressionExpansionPolicy::Era::Tbc:
            IndividualProgressionExpansionPolicy::Era::Wrath);
        auto eligible=sIndividualProgression->CanPurchaseExpansionInternal(player,era,plan.quote.copper,plan.quote.operationId);
        auto rechecked=live?P::PrepareExpansion(plan.quote,fresh,plan.before,*live,eligible,plan.purchaseEpoch):std::nullopt;
        auto after=P::ExpectedAfter(plan.quote,plan.before,plan.purchaseEpoch);
        authorize=rechecked && after && P::SameQuote(rechecked->quote,plan.quote) &&
            P::SameSnapshot(rechecked->before,plan.before) && P::SameSnapshot(rechecked->after,*after);
    }
    if (!MatchesManagedIpPurchaseContext(plan,ManagedIpPurchasePhase::Decide,true)) return false;
#if defined(COSMIC_MANAGED_IP_CONFIRMED_OFFER_API_VERSION)
    authorize=authorize && ManagedIpOfferModeRequested();
#endif
    return owner->DecideReservedPurchaseInternal(plan.fence.key,plan.quote.operationId,authorize,true);
}

bool WorldSession::ReconcileManagedIpExpansionPurchase(M::Plan const& plan)
{
    auto* owner=sWorldSessionMgr->GetManagedCharacterCoordinator();
    auto* player=GetPlayer();
    if (!owner || _managedIpPurchaseActive) return false;
    _managedIpPurchaseActive=true;
    struct Reset { bool& active; ~Reset(){active=false;} } reset{_managedIpPurchaseActive};
    if (!MatchesManagedIpPurchaseContext(plan,ManagedIpPurchasePhase::Reconcile,true)) return false;
    auto outcome=owner->PurchaseReconciliationOutcome(plan.fence.key,plan.quote.operationId);
    auto after=P::ExpectedAfter(plan.quote,plan.before,plan.purchaseEpoch);
    if (!outcome || !after) return false;
    auto retained=_pendingManagedIpPurchase;
    auto lease=player->_characterWriteLease;
    auto const generation=_altOwnerAttachmentGeneration;
    auto const token=_managedSessionToken;
    auto const coverage=_commissionedIpPurchaseCoverage;
    // The coordinator deliberately rejects all Find/FindKey calls
    // during synchronous reconciliation. Recheck the original local
    // identity without reentering the coordinator or changing its guard.
    auto sameLocal=[&]()
    {
        return GetPlayer()==player && IsAltProgressionOwnerCallback(player) &&
            _pendingManagedIpPurchase==retained && _altOwnerAttachmentGeneration==generation &&
            _managedSessionToken==token && player->_characterWriteLease==lease &&
            _commissionedIpPurchaseCoverage==coverage;
    };
    P::PreparedExpansion prepared{plan.quote,plan.before,*after,plan.purchaseEpoch};
    return owner->ReconcilePurchaseInternal(plan.fence.key,plan.quote.operationId,
        [&](W::SessionLeases& leases,W::MutationOutcome verified)
        {
            if (verified!=*outcome || !sameLocal()) return false;
            bool commit=verified==W::MutationOutcome::VerifiedCommit;
            P::ExpansionSettlement evidence{plan.quote.operationId,plan.fence.key.guid,plan.fence.key.account,
                plan.fence.epoch,plan.fence.revision,plan.fence.revision+2,
                commit?P::Outcome::VerifiedCommit:P::Outcome::VerifiedNoEffect,true,true,true};
            if (NativeReferenceService(plan.quote.service))
            {
                auto const& observed=commit?prepared.after:prepared.before;
                auto live=sIndividualProgression->CaptureExpansionPurchasePreimage(player);
                if (!live || !P::CanPrepareReconciliation(prepared,evidence,observed,*live,true) ||
                    !sIndividualProgression->MatchesManagedTravelCache(player,plan.before.travelOperation))
                    return false;
                // The database effect is already positively verified.
                // Refuse active, dirty, missing or replacement marker
                // state rather than overwriting a separate quest writer.
                if (X::Vanilla(plan.quote.service))
                    for (uint32 stage=plan.quote.start+1;stage<=plan.quote.target;++stage)
                    {
                        uint32 const quest=66000+stage;
                        if (!sObjectMgr->GetQuestTemplate(quest) || player->GetQuestStatus(quest)!=QUEST_STATUS_NONE ||
                            player->m_QuestStatus.count(quest) || player->m_QuestStatusSave.count(quest) ||
                            player->m_RewardedQuests.count(quest) || player->m_RewardedQuestsSave.count(quest))
                            return false;
                    }
                if (!sameLocal() || !leases.ClaimPurchaseReconciliation(
                    {evidence.guid,evidence.account,evidence.sessionEpoch},evidence.originalRevision,evidence.operationId))
                    return false;
                if (commit)
                {
                    if (X::Vanilla(plan.quote.service))
                        for (uint32 stage=plan.quote.start+1;stage<=plan.quote.target;++stage)
                        {
                            // Hydrate precisely the already-persisted paid
                            // marker. Do not run RewardQuest, create natural
                            // origin evidence, or enqueue another SQL write.
                            if (!player->m_RewardedQuests.insert(66000+stage).second) return false;
                        }
                    player->SetMoney(observed.money);
                }
                // Travel becomes visible only after durable settlement.
                // Reconciliation changes the verified gold image once.
                if (!sameLocal() || !MatchesNativeExpansionPlayer(player,observed) ||
                    !sIndividualProgression->MatchesManagedTravelCache(player,plan.before.travelOperation)) return false;
                if (X::Vanilla(plan.quote.service))
                    for (uint32 stage=plan.quote.start+1;stage<=plan.quote.target;++stage)
                    {
                        auto quest=66000+stage;
                        if (player->m_QuestStatus.count(quest) || player->m_QuestStatusSave.count(quest) ||
                            player->m_RewardedQuestsSave.count(quest)) return false;
                    }
                return leases.CompletePurchaseReconciliation(
                    {evidence.guid,evidence.account,evidence.sessionEpoch},evidence.originalRevision,evidence.operationId,verified);
            }
            auto result=sIndividualProgression->ApplyVerifiedExpansionResult(player,leases,prepared,evidence,
                commit?prepared.after:prepared.before);
            return sameLocal() && result==(commit?IndividualProgression::ExpansionReconcileResult::Applied:
                IndividualProgression::ExpansionReconcileResult::NoEffect);
        },true);
}

WorldSession::ManagedIpPurchaseResult WorldSession::FinishManagedIpExpansionPurchase(M::Plan const& plan)
{
    using Result=ManagedIpPurchaseResult;
    using State=W::ManagedCharacterCoordinator::State;
    auto* owner=sWorldSessionMgr->GetManagedCharacterCoordinator();
    auto* player=GetPlayer();
    auto retained=_pendingManagedIpPurchase;
    if (!owner || !retained || !SameNativeExpansionPlan(*retained,plan) ||
        _managedIpPurchaseActive || !MatchesManagedCharacterAttachment(*owner,plan.fence,player))
        return Result::Held;
    auto state=owner->Status(plan.fence.key.guid).value_or(State::Blocked);
    if (state==State::PurchaseWaiting || state==State::PurchaseProof || state==State::PurchaseNativeReleaseProof)
        return Result::Pending;
    if (state!=State::PurchaseNativeSettledHeld && state!=State::PurchaseNativeReleaseReady) return Result::Held;
    W::ManagedSessionAttachment session{_managedSessionToken,_altOwnerAttachmentGeneration};
    _managedIpPurchaseActive=true;
    struct Reset { bool& active; ~Reset(){active=false;} } reset{_managedIpPurchaseActive};
    auto* entry=owner->FindKey(plan.fence.key);
    if (!entry || !entry->purchaseOutcome || !owner->MatchesNativePurchaseHeld(plan.fence,session,plan.quote.operationId,state))
        return Result::Held;
    auto const outcome=*entry->purchaseOutcome;
    auto after=P::ExpectedAfter(plan.quote,plan.before,plan.purchaseEpoch);
    if (!after) return Result::Held;
    bool const commit=outcome==W::MutationOutcome::VerifiedCommit;
    auto const& expected=commit?*after:plan.before;
    P::PreparedExpansion prepared{plan.quote,plan.before,*after,plan.purchaseEpoch};
    if (!MatchesManagedIpPurchaseContext(plan,ManagedIpPurchasePhase::Release,true) ||
        !sIndividualProgression->MatchesManagedExpansionDelivery(player,prepared,
            commit?P::Outcome::VerifiedCommit:P::Outcome::VerifiedNoEffect) ||
        !MatchesNativeExpansionPlayer(player,expected) || _pendingManagedIpPurchase!=retained)
    { owner->BlockNativePurchase(plan.fence,session,plan.quote.operationId); return Result::Held; }
    if (state==State::PurchaseNativeSettledHeld)
    {
        // The coordinator has now positively acknowledged and proved
        // settlement. Publish the viewer-only receipt while the original
        // owner is still held. No visibility hooks or taxi-mask changes.
        if (commit && plan.quote.service==P::Service::Travel)
        {
            if (!sIndividualProgression->PublishManagedTravelCache(player,expected.travelOperation))
            { owner->BlockNativePurchase(plan.fence,session,plan.quote.operationId); return Result::Held; }
        }
        if (!sIndividualProgression->MatchesManagedTravelCache(player,expected.travelOperation))
        { owner->BlockNativePurchase(plan.fence,session,plan.quote.operationId); return Result::Held; }
        auto stamp=CharacterDatabase.TryObserveRepairReleasePoolIdle();
        if (!stamp) return Result::Pending;
        return owner->BeginNativePurchaseRelease(plan.fence,session,plan.quote.operationId,*stamp)?
            Result::Pending:Result::Held;
    }
    auto stamp=owner->ReadNativePurchaseReleaseStamp(plan.fence,session,plan.quote.operationId);
    if (!stamp || !sIndividualProgression->MatchesManagedTravelCache(player,expected.travelOperation))
    { owner->BlockNativePurchase(plan.fence,session,plan.quote.operationId); return Result::Held; }
    bool changed=false;
    auto gate=CharacterDatabase.TryAcquireRepairReleasePoolGate(*stamp,changed);
    if (!gate.owns_lock())
    {
        if (changed) owner->BlockNativePurchase(plan.fence,session,plan.quote.operationId);
        return changed?Result::Held:Result::Pending;
    }
    // No module callback or SQL under the gate. Exact live money,
    // markers, receipt and original attachment are still required.
    if (_pendingManagedIpPurchase!=retained ||
        !MatchesManagedCharacterAttachment(*owner,plan.fence,player) ||
        !MatchesNativeExpansionPlayer(player,expected) ||
        !sIndividualProgression->MatchesManagedTravelCache(player,expected.travelOperation))
    { owner->BlockNativePurchase(plan.fence,session,plan.quote.operationId); return Result::Held; }
    auto result=owner->CompleteNativePurchaseRelease(plan.fence,session,plan.quote.operationId);
    if (!result || *result!=outcome) return Result::Held;
    _pendingManagedIpPurchase.reset();
#if defined(COSMIC_MANAGED_IP_CONFIRMED_OFFER_API_VERSION)
    _managedIpPurchasePoll=nullptr;
    _managedIpPurchasePendingFlag.store(false);
#endif
    return commit?Result::VerifiedCommit:Result::VerifiedNoEffect;
}

#if defined(COSMIC_MANAGED_IP_CONFIRMED_OFFER_API_VERSION)
// Actual world-manager poll, retaining the exact original plan; no
// map-thread submission or retry of an uncertain operation.
void WorldSession::AdvanceManagedIpPurchase()
{
    using State=W::ManagedCharacterCoordinator::State;
    using Result=ManagedIpPurchaseResult;
    auto plan=_pendingManagedIpPurchase;
    auto* owner=sWorldSessionMgr->GetManagedCharacterCoordinator();
    auto* player=GetPlayer();
    auto hold=[&]()
    {
        _managedIpPurchasePoll=nullptr;
        if (player && GetPlayer()==player)
            player->SendSystemMessage("Purchase retained for verification. Do not repeat the purchase.");
    };
    if (!plan || !owner || !MatchesManagedCharacterAttachment(*owner,plan->fence,player))
    { hold(); return; }
    switch (owner->Status(plan->fence.key.guid).value_or(State::Blocked))
    {
        case State::PurchaseWaiting:
        case State::PurchaseProof:
        case State::PurchaseNativeReleaseProof:
            return;
        case State::PurchaseReserved:
            if (!DecideManagedIpExpansionPurchase(*plan,plan->quote)) hold();
            return;
        case State::PurchaseReconcile:
            if (!ReconcileManagedIpExpansionPurchase(*plan)) hold();
            return;
        case State::PurchaseNativeSettledHeld:
        case State::PurchaseNativeReleaseReady:
            break;
        default:
            hold(); return;
    }
    auto result=FinishManagedIpExpansionPurchase(*plan);
    if (result==Result::Pending) return;
    if (result==Result::Held) { hold(); return; }
    // Only after the original verified release. A refresh is not a new
    // payment. Do not send another character the original outcome.
    if (GetPlayer()!=player || !IsAltProgressionOwnerCallback(player)) return;
    if (result==Result::VerifiedNoEffect)
    {
        player->SendSystemMessage("Purchase was not completed. No gold was charged.");
        return;
    }
    player->UpdateObjectVisibility();
    switch (plan->quote.service)
    {
        case P::Service::Travel:
            player->SendSystemMessage("Early Flight Paths purchased. Normal faction, discovery and fares still apply.");
            break;
        case P::Service::NextTier:
        case P::Service::Complete:
            player->UpdateForQuestWorldObjects();
            player->SendSystemMessage("Vanilla progression purchase completed.");
            break;
        case P::Service::Tbc:
            player->SendSystemMessage("The Burning Crusade access purchased. Complete Into the Breach (10259).");
            break;
        case P::Service::Wrath:
            player->SendSystemMessage("Wrath of the Lich King access purchased. Earn the next raid tier normally.");
            break;
    }
}
#endif

#endif
bool IndividualProgression::MatchesManagedExpansionDelivery(Player* player,P::PreparedExpansion const& plan,P::Outcome outcome)
{
    auto live=CaptureExpansionPurchasePreimage(player);
    return live && P::MatchesExpansionDelivery(plan,outcome,*live,true);
}

std::optional<P::Snapshot> IndividualProgression::ReadManagedExpansionPurchaseSnapshot(
    Player* player,W::ManagedCharacterCoordinator& coordinator,W::DurableCharacterFence const& fence,
    bool exclusiveWritersAndMoneyHooksVerified)
{
    if (!exclusiveWritersAndMoneyHooksVerified || !IsExactManagedExpansionOwner(player,fence) ||
        !player->GetSession()->MatchesManagedCharacterAttachment(coordinator,fence,player) ||
        !coordinator.MatchesAttachedFence(fence)) return std::nullopt;
    auto live=CaptureExpansionPurchasePreimage(player);
    if (!live) return std::nullopt;
    // One consistent SELECT on the owner callback with independently held
    // writers. Do not use a gossip-derived balance or absent row as proof.
    // This is development schema only and is not a general login query.
    auto row=CharacterDatabase.Query(
        "SELECT c.guid,c.account,c.money,"
        " (SELECT COALESCE(BIT_OR(CAST(1 AS UNSIGNED) << (q.quest-66001)),0)"
        " FROM character_queststatus_rewarded q WHERE q.guid=c.guid AND q.quest BETWEEN 66001 AND 66018),"
        " (SELECT COALESCE(BIT_OR(CAST(1 AS UNSIGNED) << (m.stage-1)),0)"
        " FROM ip_alt_purchased_milestone m WHERE m.buyer_guid=c.guid),"
        " COALESCE(t.operation_id,0),s.data"
        " FROM characters c"
        " JOIN character_settings s ON s.guid=c.guid AND s.source='ip_paid_expansion'"
        " LEFT JOIN ip_alt_travel t ON t.buyer_guid=c.guid"
        " WHERE c.guid={} AND c.account={} AND c.deleteDate IS NULL AND {}"
        " AND BINARY s.source=BINARY 'ip_paid_expansion'"
        " AND (SELECT COUNT(*) FROM character_settings x WHERE x.guid=c.guid AND x.source='ip_paid_expansion')=1"
        " AND (t.buyer_guid IS NULL OR (t.version=1 AND t.operation_id>0))"
        " AND NOT EXISTS (SELECT 1 FROM character_queststatus_rewarded q WHERE q.guid=c.guid"
        " AND q.quest BETWEEN 66001 AND 66018 AND (q.active IS NULL OR q.active<>1))"
        " AND NOT EXISTS (SELECT 1 FROM ip_alt_purchased_milestone m WHERE m.buyer_guid=c.guid AND m.stage NOT BETWEEN 1 AND 7)"
        " AND NOT EXISTS (SELECT 1 FROM ip_alt_active_operation a WHERE a.buyer_guid=c.guid)",
        fence.key.guid,fence.key.account,W::ManagedCharacterAdmissionSql::Current(fence));
    if (!row || row->GetRowCount()!=1) return std::nullopt;
    auto* f=row->Fetch();
    for (unsigned i=0;i<7;++i) if (f[i].IsNull()) return std::nullopt;
    auto rewarded=f[3].Get<uint64>(),purchased=f[4].Get<uint64>();
    if (rewarded>262143 || purchased>127) return std::nullopt;
    P::Snapshot snapshot{f[0].Get<uint32>(),f[1].Get<uint32>(),f[2].Get<uint32>(),
        static_cast<uint32>(rewarded),static_cast<uint32>(purchased),f[5].Get<uint64>(),true,f[6].Get<std::string>()};
    if (!P::MatchesExpansionPreimage(snapshot,*live) ||
        !player->GetSession()->MatchesManagedCharacterAttachment(coordinator,fence,player) ||
        !coordinator.MatchesAttachedFence(fence)) return std::nullopt;
    return snapshot;
}

std::optional<IndividualProgression::ControlledReferenceOffer> IndividualProgression::ReadManagedReferenceOffer(
    Player* player,W::ManagedCharacterCoordinator& coordinator,W::DurableCharacterFence const& fence,P::Service service)
{
#ifdef COSMIC_MANAGED_IP_EXPANSION_PURCHASE_API_VERSION
    // Only the exact managed owner may obtain the new candidate quote.
    // Coverage is independently required again by the native debit path.
    auto before=ReadManagedExpansionPurchaseSnapshot(player,coordinator,fence,true);
    if (!before) return std::nullopt;
    auto offer=ReadReferenceOfferFromSnapshot(player,service,*before);
    if (!offer || !player->GetSession()->MatchesManagedCharacterAttachment(coordinator,fence,player) ||
        !coordinator.MatchesAttachedFence(fence)) return std::nullopt;
    return offer;
#else
    (void)player; (void)coordinator; (void)fence; (void)service;
    return std::nullopt;
#endif
}

std::shared_ptr<M::Plan const> IndividualProgression::PrepareManagedReferencePurchase(
    Player* player,W::ManagedCharacterCoordinator& coordinator,W::DurableCharacterFence const& fence,
    ControlledReferenceOffer const& shown,P::Quote const& quote,uint32 purchaseEpoch)
{
#ifdef COSMIC_MANAGED_IP_EXPANSION_PURCHASE_API_VERSION
    auto fresh=ReadManagedReferenceOffer(player,coordinator,fence,shown.service);
    if (!fresh || !SameReferenceOffer(shown,*fresh) || quote.service!=shown.service ||
        quote.start!=shown.tariff.start || quote.target!=shown.tariff.target || quote.ceiling!=shown.ceiling ||
        quote.referenceGuid!=shown.referenceGuid || quote.referenceVersion!=shown.preferenceRevision ||
        quote.copper!=shown.tariff.total) return {};
    M::Plan plan{fence,quote,shown.before,purchaseEpoch,true};
    plan.referenceAuthorityRevision=shown.authorizationRevision;
    plan.referenceProgressionLimit=static_cast<uint8>(progressionLimit>0?std::min<uint32>(progressionLimit,18):0);
    auto after=P::ExpectedAfter(quote,shown.before,purchaseEpoch);
    if (!after || !M::Valid(plan)) return {};
    auto selection=X::CaptureReferenceSelection({quote,shown.before,*after,purchaseEpoch},
        plan.referenceAuthorityRevision,plan.referenceProgressionLimit);
    if (!selection) return {};
    plan.referenceSelection=std::make_shared<X::ReferenceSelectionGuard const>(std::move(*selection));
    if (!ValidNativeExpansionPlan(plan) || !RevalidateManagedReferencePurchase(player,plan) ||
        !player->GetSession()->MatchesManagedCharacterAttachment(coordinator,fence,player) ||
        !coordinator.MatchesAttachedFence(fence)) return {};
    return std::make_shared<M::Plan const>(std::move(plan));
#else
    (void)player; (void)coordinator; (void)fence; (void)shown; (void)quote; (void)purchaseEpoch;
    return {};
#endif
}

bool IndividualProgression::RevalidateManagedReferencePurchase(Player* player,M::Plan const& plan)
{
#ifdef COSMIC_MANAGED_IP_EXPANSION_PURCHASE_API_VERSION
    if (!ValidNativeExpansionPlan(plan) || !NativeReferenceService(plan.quote.service) ||
        plan.referenceProgressionLimit!=static_cast<uint8>(progressionLimit>0?std::min<uint32>(progressionLimit,18):0))
        return false;
    auto fresh=ReadReferenceOfferFromSnapshot(player,plan.quote.service,plan.before);
    auto const& q=plan.quote;
    if (!fresh || fresh->tariff.start!=q.start || fresh->tariff.target!=q.target ||
        fresh->tariff.total!=q.copper || fresh->ceiling!=q.ceiling ||
        fresh->referenceGuid!=q.referenceGuid || fresh->preferenceRevision!=q.referenceVersion ||
        fresh->authorizationRevision!=plan.referenceAuthorityRevision) return false;
    auto after=P::ExpectedAfter(q,plan.before,plan.purchaseEpoch);
    auto selection=X::CaptureReferenceSelection({q,plan.before,*after,plan.purchaseEpoch},
        plan.referenceAuthorityRevision,plan.referenceProgressionLimit);
    return selection && *selection==*plan.referenceSelection;
#else
    (void)player; (void)plan; return false;
#endif
}

std::optional<P::PreparedExpansion> IndividualProgression::BeginManagedExpansionPurchase(
    Player* player,W::ManagedCharacterCoordinator& coordinator,W::DurableCharacterFence const& fence,
    P::Quote const& shown,P::Quote const& fresh,P::Snapshot const& fencedBefore,uint32 purchaseEpoch,
    bool exclusiveWritersAndMoneyHooksVerified)
{
    if (!exclusiveWritersAndMoneyHooksVerified || !IsExactManagedExpansionOwner(player,fence) ||
        !player->GetSession()->MatchesManagedCharacterAttachment(coordinator,fence,player) ||
        !coordinator.MatchesAttachedFence(fence)) return std::nullopt;
    auto durable=ReadManagedExpansionPurchaseSnapshot(player,coordinator,fence,exclusiveWritersAndMoneyHooksVerified);
    if (!durable || !P::SameSnapshot(*durable,fencedBefore)) return std::nullopt;
    auto plan=PrepareExpansionPurchase(player,shown,fresh,*durable,purchaseEpoch);
    if (!plan) return std::nullopt;
    auto sql=ExactManagedPlan(fence,*plan);
    if (!sql) return std::nullopt;
    // Build immutable predicates before reserving the local lane. The
    // caller already owns the external freeze; no gameplay or DB mutation
    // occurs during preparation. The coordinator owns all SQL submission.
#ifdef COSMIC_MANAGED_IP_EXPANSION_PURCHASE_API_VERSION
    if (!player->GetSession()->BeginManagedIpExpansionPurchase(*sql)) return std::nullopt;
    return plan;
#else
    auto builders=M::CoordinatorSql(*sql);
    auto held=coordinator.BeginPurchase(fence.key,plan->quote.operationId);
    if (!held) return std::nullopt;
    if (held->epoch!=fence.epoch || held->revision!=fence.revision ||
        !coordinator.SubmitPurchase(std::move(builders)))
        return std::nullopt; // retained hold, NOT permission to retry/fallback
    return plan;
#endif
}

bool IndividualProgression::DecideManagedExpansionPurchase(Player* player,
    W::ManagedCharacterCoordinator& coordinator,W::DurableCharacterFence const& fence,
    P::PreparedExpansion const& plan,P::Quote const& fresh,bool exclusiveWritersAndMoneyHooksVerified)
{
    if (!exclusiveWritersAndMoneyHooksVerified || !IsExactManagedExpansionOwner(player,fence) ||
        !player->GetSession()->MatchesManagedCharacterAttachment(coordinator,fence,player))
        return false; // leave the reservation held for recovery
    auto sql=ExactManagedPlan(fence,plan);
    if (!sql || !coordinator.MatchesPurchasePlan(M::CoordinatorSql(*sql))) return false;
#ifdef COSMIC_MANAGED_IP_EXPANSION_PURCHASE_API_VERSION
    return player->GetSession()->DecideManagedIpExpansionPurchase(*sql,fresh);
#else
    // Re-evaluate actual eligibility and live preimage after the reservation
    // is positively verified. Changed server quote or state rejects the
    // reserved purchase via the coordinator's durable no-effect fence.
    auto rechecked=PrepareExpansionPurchase(player,plan.quote,fresh,plan.before,plan.purchaseEpoch);
    bool authorize=rechecked && P::SameQuote(rechecked->quote,plan.quote) &&
        P::SameSnapshot(rechecked->before,plan.before) && P::SameSnapshot(rechecked->after,plan.after);
    return coordinator.DecideReservedPurchase(fence.key,plan.quote.operationId,authorize);
#endif
}

bool IndividualProgression::ReconcileManagedExpansionPurchase(Player* player,
    W::ManagedCharacterCoordinator& coordinator,W::DurableCharacterFence const& fence,
    P::PreparedExpansion const& plan,bool exclusiveWritersAndMoneyHooksVerified)
{
    if (!exclusiveWritersAndMoneyHooksVerified || !IsExactManagedExpansionOwner(player,fence) ||
        !player->GetSession()->MatchesManagedCharacterAttachment(coordinator,fence,player))
        return false;
    auto sql=ExactManagedPlan(fence,plan);
    if (!sql || !coordinator.MatchesPurchasePlan(M::CoordinatorSql(*sql))) return false;
#ifdef COSMIC_MANAGED_IP_EXPANSION_PURCHASE_API_VERSION
    return player->GetSession()->ReconcileManagedIpExpansionPurchase(*sql);
#else
    auto outcome=coordinator.PurchaseReconciliationOutcome(fence.key,plan.quote.operationId);
    if (!outcome) return false;
    // The matched coordinator can expose this state only after positive
    // exact committed-effect or fenced-rejection SQL readback at +2.
    // Its predicate includes the full expected purchase-owned postimage;
    // the value below represents that verified image, not a guessed DB row.
    // ReconcilePurchase invokes this callback synchronously and retains
    // no Player pointer. It requires the exact lease completion before
    // submitting settlement. Success is NOT reportable at this point.
    return coordinator.ReconcilePurchase(fence.key,plan.quote.operationId,
        [&](W::SessionLeases& leases,W::MutationOutcome verified)
        {
            if (verified!=*outcome || !IsExactManagedExpansionOwner(player,fence)) return false;
            bool commit=verified==W::MutationOutcome::VerifiedCommit;
            P::ExpansionSettlement evidence{plan.quote.operationId,fence.key.guid,fence.key.account,
                fence.epoch,fence.revision,fence.revision+2,
                commit?P::Outcome::VerifiedCommit:P::Outcome::VerifiedNoEffect,true,true,true};
            auto result=ApplyVerifiedExpansionResult(player,leases,plan,evidence,commit?plan.after:plan.before);
            return result==(commit?ExpansionReconcileResult::Applied:ExpansionReconcileResult::NoEffect);
        });
#endif
}
bool IndividualProgression::DeliverManagedExpansionPurchase(Player* player,
    W::ManagedCharacterCoordinator& coordinator,W::DurableCharacterFence const& originalFence,
    P::PreparedExpansion const& plan,bool ownerStateAndIndependentWritersRecovered)
{
    if (!ownerStateAndIndependentWritersRecovered || !IsExactManagedExpansionOwner(player,originalFence) ||
        originalFence.revision>std::numeric_limits<uint64>::max()-3) return false;
    auto sql=ExactManagedPlan(originalFence,plan);
    if (!sql || !coordinator.MatchesPurchasePlan(M::CoordinatorSql(*sql))) return false;
#ifdef COSMIC_MANAGED_IP_EXPANSION_PURCHASE_API_VERSION
    using Result=WorldSession::ManagedIpPurchaseResult;
    auto result=player->GetSession()->FinishManagedIpExpansionPurchase(*sql);
    if (result!=Result::VerifiedCommit && result!=Result::VerifiedNoEffect) return false;
    bool committed=result==Result::VerifiedCommit;
#else
    // Settlement advances the owner fence (+3 committed, +2 rejected).
    // Require the exact same live session at that advanced fence, not
    // the original reservation revision or merely a matching GUID.
    auto finalFence=originalFence;
    finalFence.revision+=3;
    bool committed=player->GetSession()->MatchesManagedCharacterAttachment(coordinator,finalFence,player);
    if (!committed)
    {
        --finalFence.revision;
        if (!player->GetSession()->MatchesManagedCharacterAttachment(coordinator,finalFence,player))
            return false;
    }
    auto live=CaptureExpansionPurchasePreimage(player);
    auto expected=committed?P::Outcome::VerifiedCommit:P::Outcome::VerifiedNoEffect;
    if (!live || !P::MatchesExpansionDelivery(plan,expected,*live)) return false;
    // TakePurchaseResult is one-shot and only succeeds in PurchaseSettled.
    // No message, visibility change or additional debit before this proof.
    auto result=coordinator.TakePurchaseResult(originalFence.key,plan.quote.operationId);
    if (!result || *result!=(committed?W::MutationOutcome::VerifiedCommit:W::MutationOutcome::VerifiedNoEffect))
        return false;
#endif
    if (!committed)
    {
        ChatHandler(player->GetSession()).PSendSysMessage("Expansion purchase was not completed. No gold was charged.");
        return true;
    }
    player->UpdateObjectVisibility();
    if (plan.quote.service==P::Service::Tbc)
        ChatHandler(player->GetSession()).PSendSysMessage("The Burning Crusade access purchased. Complete Into the Breach (10259) to enter the next progression stage.");
    else
        ChatHandler(player->GetSession()).PSendSysMessage("Wrath of the Lich King access purchased. Your next raid tier must still be earned normally.");
    return true;
}
#endif

PurchaseResult IndividualProgression::PurchaseExpansion(Player* player, uint8 eraValue, uint32 costCopper)
{
    // Retain the existing API signature for dependent modules. The legacy
    // fire-and-forget debit/receipt/save path cannot prove durability.
    // This isolated candidate must not charge even if the feature option
    // is accidentally enabled before managed writer integration exists.
    auto const check = CanPurchaseExpansion(player,eraValue,costCopper);
    return check == PurchaseResult::Success ? PurchaseResult::EntryUnavailable : check;
}

// "First login" means the character's first login with the feature ON. Every
// gated character is marked evaluated then, whatever the option, so turning
// GrandfatherStage13 on later never grants Wrath retroactively.
void IndividualProgression::EvaluatePaidExpansionGrandfather(Player* player)
{
    // With the store not saving, the "evaluated" marker of an already
    // evaluated character would read as unset and could grant Wrath.
    if (!player || !StoreWritesAllowed(IsPaidExpansionActive(), PaidExpansionStoreSaving()))
        return;

    // Grandfathering and its evaluation marker need their own durable
    // managed write before experimental activation. Preserve legacy mode.
#if defined(COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION) && COSMIC_CACHED_PAID_EXPANSION_RECEIPT_API_VERSION >= 4
    if (player->HasPaidExpansionSnapshotLoad()) return;
#endif
    CharacterFacts const facts = GetExpansionFacts(player);
    if (!facts.gated)
        return;
    {
        std::shared_lock<std::shared_mutex> lock(_paidExpansionLock);
        if (_paidExpansionLedgers.find(player->GetGUID().GetCounter()) == _paidExpansionLedgers.end())
            return;
    }

    bool const evaluated = player->GetPlayerSetting(PaidExpansionSettingSource, SettingGrandfatherEvaluated).value != FlagNone;
    if (ShouldGrandfatherWrath(facts, paidExpansionGrandfatherStage13, evaluated))
    {
        SetPaidExpansionFlag(player, SettingWrath, FlagGrandfathered);
        LOG_INFO("module", "IndividualProgression: character {} grandfathered Wrath entitlement at stage {}",
            player->GetGUID().GetCounter(), facts.rawStage);
    }
    if (!evaluated)
        SetPaidExpansionFlag(player, SettingGrandfatherEvaluated, 1);
}

void IndividualProgression::SendPaidExpansionReminder(Player* player)
{
    if (!player || !player->GetSession() || !IsPaidExpansionActive())
        return;

    CharacterFacts const facts = GetExpansionFacts(player);
    for (Era era : {Era::Tbc, Era::Wrath})
    {
        if (!ShouldRemind(facts, era))
            continue;
        // A stage-7 character whose nonrepeatable 10259 was already
        // rewarded cannot buy passage until the legacy quest is reconciled.
        // Do not repeatedly direct them to a vendor that must refuse sale.
        if (era == Era::Tbc && facts.rawStage < TbcEntryStage &&
            player->GetQuestStatus(INTO_THE_BREACH) == QUEST_STATUS_REWARDED)
        {
            ChatHandler(player->GetSession()).PSendSysMessage(
                "|cffffff00Into the Breach is already completed, but your progression is still stage 7. Contact server staff to review TBC passage. No purchase was processed.|r");
            continue;
        }
        ChatHandler(player->GetSession()).PSendSysMessage(
            "|cffffff00You have completed the requirements to unlock {}! Visit {} to purchase access.|r",
            EraName(era), paidExpansionVendorName);
    }
}

class IndividualProgression_PaidExpansionPlayerScript : public PlayerScript
{
public:
    IndividualProgression_PaidExpansionPlayerScript() : PlayerScript("IndividualProgression_PaidExpansion",
        { PLAYERHOOK_ON_SEND_INITIAL_PACKETS_BEFORE_ADD_TO_MAP, PLAYERHOOK_ON_LOGIN,
          PLAYERHOOK_ON_BEFORE_QUEST_COMPLETE, PLAYERHOOK_ON_PLAYER_QUEST_ACCEPT
#if defined(COSMIC_PLAYER_PRE_QUEST_REWARD_API_VERSION) && COSMIC_PLAYER_PRE_QUEST_REWARD_API_VERSION >= 1
          , PLAYERHOOK_ON_CAN_REWARD_QUEST
#endif
        }) { }

    // Defence in depth: Core's CompleteQuest invokes this veto BEFORE setting
    // quest COMPLETE. Conditions.ScriptName is not evaluated by our pinned
    // Core; and the reward hook fires too late to stop an unpaid quest reward.
    // No change to OFF, bots/excluded accounts or start-stage exemptions.
    // A GM targeting an unpaid normal character does NOT bypass this hook
    // via .quest complete; the audited .ip set override remains available.
    bool OnPlayerBeforeQuestComplete(Player* player, uint32 questId) override
    {
        // A formerly paid raw-stage-7 human must not irreversibly consume
        // nonrepeatable quest 10259 when the default stage writer is OFF.
        // Keep the quest incomplete and the paid receipt untouched.
        if (questId == INTO_THE_BREACH &&
            sIndividualProgression->MustHoldPaidTbcQuestReward(player))
        {
            if (player->GetSession())
                ChatHandler(player->GetSession()).PSendSysMessage(
                    "|cffffff00Into the Breach cannot be completed while default progression is disabled. Your quest and TBC purchase are preserved.|r");
            return false;
        }

        if (questId != INTO_THE_BREACH || !player ||
            !sIndividualProgression->IsPaidExpansionActive() ||
            !sIndividualProgression->isNormalAccount(player) ||
            sIndividualProgression->HasExpansionEntitlement(player, Era::Tbc))
            return true;

        if (player->GetSession())
            ChatHandler(player->GetSession()).PSendSysMessage(
                "|cffffff00Purchase The Burning Crusade from Chronomancer Vezrath before completing Into the Breach.|r");
        return false;
    }

#if defined(COSMIC_PLAYER_PRE_QUEST_REWARD_API_VERSION) && COSMIC_PLAYER_PRE_QUEST_REWARD_API_VERSION >= 1
    // Covers direct RewardQuest calls, not merely client choose-reward
    // packets. Do not consume a nonrepeatable quest if its progression
    // cannot be awarded. Preserve normal COMPLETE status and objectives.
    bool OnPlayerCanRewardQuest(Player* player, Quest const* quest, bool notify) override
    {
        if (!player || !quest || quest->GetQuestId()!=INTO_THE_BREACH)
            return true;
        bool const hold=sIndividualProgression->MustHoldPaidTbcQuestReward(player);
        if (!hold && !MustRefuseUnpaidTbcQuest(player))
            return true;
        if (notify && player->GetSession())
            ChatHandler(player->GetSession()).PSendSysMessage(hold
                ? "|cffffff00Into the Breach cannot be rewarded while default progression is disabled. Your quest and TBC purchase are preserved.|r"
                : "|cffffff00Purchase The Burning Crusade from Chronomancer Vezrath before claiming Into the Breach.|r");
        return false;
    }
#endif

    // Core 8daffdabe has no pre-take quest veto. Undo only the attempted
    // 10259 accept on unpaid normal accounts immediately after Core AddQuest.
    // Clearing the log slot is mandatory: RemoveActiveQuest alone leaves a
    // dangling slot, and the later completion check must see no active quest.
    void OnPlayerQuestAccept(Player* player, Quest const* quest) override
    {
        if (!quest || quest->GetQuestId() != INTO_THE_BREACH ||
            !MustRefuseUnpaidTbcQuest(player))
            return;

        uint16 const slot = player->FindQuestSlot(INTO_THE_BREACH);
        if (slot < MAX_QUEST_LOG_SIZE)
            player->SetQuestSlot(slot, 0);

        player->RemoveActiveQuest(INTO_THE_BREACH, true);
        player->RemoveTimedAchievement(ACHIEVEMENT_TIMED_TYPE_QUEST, INTO_THE_BREACH);
        if (player->GetSession())
            ChatHandler(player->GetSession()).PSendSysMessage(
                "|cffffff00Purchase The Burning Crusade from Chronomancer Vezrath before taking Into the Breach.|r");
        LOG_INFO("module", "IndividualProgression: refused unpaid character {} quest 10259 acceptance",
            player->GetGUID().GetCounter());
    }

    // Login thread, after the character (and its settings) loaded from the
    // database and before it enters a map; also on reconnect and worldport.
    void OnPlayerSendInitialPacketsBeforeAddToMap(Player* player, WorldPacket& /*data*/) override
    {
        sIndividualProgression->LoadPaidExpansionEntitlement(player);
    }

    void OnPlayerLogin(Player* player) override
    {
        sIndividualProgression->EvaluatePaidExpansionGrandfather(player);

        // Core has no pre-RewardQuest veto: a saved COMPLETE from an offline GM
        // command or before this feature was enabled could otherwise be rewarded
        // while the unpaid stage-8 grant is denied, permanently stranding 10259.
        // Defer ONLY that saved status; IncompleteQuest preserves kill progress,
        // quest ownership, stage markers, and already-REWARDED quest history.
        if (player && sIndividualProgression->IsPaidExpansionActive() &&
            sIndividualProgression->isNormalAccount(player) &&
            !sIndividualProgression->HasExpansionEntitlement(player, Era::Tbc) &&
            player->GetQuestStatus(INTO_THE_BREACH) == QUEST_STATUS_COMPLETE)
        {
            player->IncompleteQuest(INTO_THE_BREACH);
            if (player->GetSession())
                ChatHandler(player->GetSession()).PSendSysMessage(
                    "|cffffff00Into the Breach has been kept in your quest log without losing objective progress. Purchase TBC passage before claiming its reward.|r");
            LOG_INFO("module", "IndividualProgression: deferred unpaid character {} quest 10259 completion at login",
                player->GetGUID().GetCounter());
        }

        sIndividualProgression->SendPaidExpansionReminder(player);
    }

    // No logout hook: erasing on OnPlayerLogout left a window where a paid,
    // still in-world character read as unpaid. The entry (purchase bits only)
    // is replaced on every load, so a stale one is never used.
};

// Hide the ordinary quest-giver menu for a normal unpaid human without
// changing the NPC's ScriptName or any world SQL. Core's direct query packet
// still exposes details; the acceptance undo above is the authoritative gate.
// The '!' icon is NOT hidden by this AllCreatureScript hook.
class IndividualProgression_PaidExpansionQuestGossip : public AllCreatureScript
{
public:
    IndividualProgression_PaidExpansionQuestGossip() :
        AllCreatureScript("IndividualProgression_PaidExpansionQuestGossip") { }

    bool CanCreatureGossipHello(Player* player, Creature* creature) override
    {
        if (!creature || creature->GetEntry() != 19942 ||
            !MustRefuseUnpaidTbcQuest(player) ||
            player->GetQuestStatus(INTO_THE_BREACH) != QUEST_STATUS_NONE)
            return false;

        ClearGossipMenuFor(player);
        if (player->GetSession())
            ChatHandler(player->GetSession()).PSendSysMessage(
                "|cffffff00Purchase The Burning Crusade from Chronomancer Vezrath before taking Into the Breach.|r");
        CloseGossipMenuFor(player);
        return true;
    }
};

// Defence-in-depth for a quest already COMPLETE before default progression
// was disabled. Pinned Core's choose-reward handler calls RewardQuest directly;
// it does NOT invoke OnPlayerBeforeQuestComplete again. Only block the normal
// client packet when the same narrowly verified paid human would be stranded.
// Other direct Core reward call sites still need an authoritative pre-reward
// veto before the paid feature can be enabled on a real realm.
class IndividualProgression_PaidTbcQuestRewardPacketGuard final : public ServerScript
{
public:
    IndividualProgression_PaidTbcQuestRewardPacketGuard()
        : ServerScript("IndividualProgression_PaidTbcQuestRewardPacketGuard",
            {SERVERHOOK_CAN_PACKET_RECEIVE}) { }

    bool CanPacketReceive(WorldSession* session, WorldPacket const& packet) override
    {
        if (packet.GetOpcode() != CMSG_QUESTGIVER_CHOOSE_REWARD || !session ||
            !session->GetPlayer() || packet.size() < 16)
            return true;

        Player* player = session->GetPlayer();
        if (!sIndividualProgression->MustHoldPaidTbcQuestReward(player))
            return true;

        // Core QuestHandler.cpp consumes guid (8 bytes), quest id and reward
        // index in precisely this order. Never mutate the caller's read cursor.
        WorldPacket copy(packet);
        copy.rpos(0);
        ObjectGuid questGiver;
        uint32 questId = 0;
        uint32 reward = 0;
        copy >> questGiver >> questId >> reward;
        if (questId != INTO_THE_BREACH)
            return true;

        // The quest must remain COMPLETE/unrewarded; do not alter its
        // objectives, bought entitlement, money or progression markers.
        // Core must never run RewardQuest for this client packet.
        // A packet veto is otherwise silent; explain why the hand-in was
        // refused so the player doesn't mistake it for a lost purchase.
        ChatHandler(session).PSendSysMessage(
            "|cffffff00Into the Breach cannot be rewarded while default progression is disabled. Your quest and TBC purchase are preserved.|r");
        return false;
    }
};

#ifdef COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION
// Before World::SetInitialWorldSettings returns: network listeners, CLI,
// remote access and world update have not started in the matched Core.
// Never use the later OnStartup hook (network already listening there).
class IndividualProgression_ExclusivePurchaseStartupRecovery final : public WorldScript
{
public:
    IndividualProgression_ExclusivePurchaseStartupRecovery()
        : WorldScript("IndividualProgression_ExclusivePurchaseStartupRecovery") { }

    void OnBeforeWorldInitialized() override
    {
        namespace X=IndividualProgressionExclusiveExpansion;
        static bool invoked=false;
        if (invoked) return;
        invoked=true;
#if defined(COSMIC_ALT_PROGRESSION_FORWARD_CONFIRMATION_TEST)
        // Independently of the legacy purchase inspection toggle. No startup
        // write, activation, automatic retry, refund, or release is permitted.
        InspectForwardStartup();
#endif
        // Default OFF; do not silently commission a production schema.
        // Shared/cluster writers cannot be proven absent here.
        if (!sConfigMgr->GetOption<bool>("CosmicAltProgression.ExperimentalLoginSnapshot",false) ||
            sConfigMgr->GetOption<bool>("Cluster.Enabled",false) ||
            sWorldSessionMgr->GetActiveAndQueuedSessionCount()!=0 || sWorldSessionMgr->GetPlayerCount()!=0)
            return;

        auto schema=CharacterDatabase.Query(
            "SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE()"
            " AND TABLE_TYPE='BASE TABLE' AND ENGINE='InnoDB' AND BINARY TABLE_NAME IN ("
            "'ip_alt_operation','ip_alt_active_operation','ip_alt_resolution','ip_alt_travel',"
            "'ip_alt_purchased_milestone','ip_alt_managed_assertion','ip_alt_managed_reserved_fence',"
            "'ip_alt_managed_effect','ip_alt_managed_cancel','cosmic_character_owner_active')");
        if (!schema || schema->GetRowCount()!=1 || schema->Fetch()[0].Get<uint64>()!=10)
        {
            LOG_WARN("module","Alt Progression startup recovery: schema unavailable; retained purchases not released");
            return;
        }
#if defined(COSMIC_PROTECTED_SUCCESSOR_LOGIN_API_VERSION)
        // Previous-process ownership and quarantine cannot be reconstructed
        // from durable SQL alone. Inspect every retained row, even an
        // online/missing/deleted buyer, but NEVER release it at startup.
        namespace Protected=IndividualProgressionProtectedPurchase;
        auto retainedCount=CharacterDatabase.Query("SELECT COUNT(*) FROM ip_alt_active_operation");
        if (!retainedCount || retainedCount->GetRowCount()!=1 || retainedCount->Fetch()[0].IsNull())
        {
            LOG_ERROR("module","Alt Progression recovery inspection unavailable; all retained purchases remain blocked");
            return;
        }
        auto count=retainedCount->Fetch()[0].Get<uint64>();
        if (!count) return;
        if (count>256)
        {
            LOG_WARN("module","Alt Progression recovery: {} retained purchases exceed bounded review; no rows changed",count);
            return;
        }
        auto retained=CharacterDatabase.Query(
            "SELECT a.buyer_guid,o.buyer_account,a.operation_id FROM ip_alt_active_operation a"
            " LEFT JOIN ip_alt_operation o ON o.operation_id=a.operation_id AND o.buyer_guid=a.buyer_guid"
            " ORDER BY a.buyer_guid LIMIT 257");
        if (!retained || retained->GetRowCount()!=count)
        {
            LOG_ERROR("module","Alt Progression recovery: retained row inventory changed/unavailable; no rows changed");
            return;
        }
        unsigned unpaid=0,effect=0,paid=0,cancelled=0,unknown=0;
        do
        {
            auto* f=retained->Fetch();
            auto guid=f[0].Get<uint32>();
            auto operation=f[2].Get<uint64>();
            auto inspected=f[1].IsNull()?Protected::RecoveryInspection{}:
                Protected::InspectRetained(guid,f[1].Get<uint32>());
            char const* disposition="unverified";
            if (inspected.plan && inspected.plan->quote.operationId==operation)
            {
                switch (inspected.state)
                {
                    case Protected::RecoveryState::UnpaidReservation: ++unpaid; disposition="unpaid reservation"; break;
                    case Protected::RecoveryState::CommittedEffect: ++effect; disposition="committed effect without terminal proof"; break;
                    case Protected::RecoveryState::PaidRetained: ++paid; disposition="paid retained"; break;
                    case Protected::RecoveryState::CancelledRetained: ++cancelled; disposition="cancelled retained"; break;
                    default: ++unknown; break;
                }
            }
            else ++unknown;
            LOG_WARN("module","Alt Progression recovery: character {} operation {}: {}; retained for explicit reconciliation",
                guid,operation,disposition);
        } while (retained->NextRow());
        LOG_INFO("module","Alt Progression recovery read-only: {} unpaid, {} effect, {} paid, {} cancelled, {} unverified; no holds released",
            unpaid,effect,paid,cancelled,unknown);
        return;
#else
        auto rows=CharacterDatabase.Query(
            "SELECT a.buyer_guid,o.buyer_account,o.service FROM ip_alt_active_operation a"
            " JOIN ip_alt_operation o ON o.operation_id=a.operation_id AND o.buyer_guid=a.buyer_guid"
            " JOIN characters c ON c.guid=a.buyer_guid AND c.account=o.buyer_account"
            " WHERE c.online=0 AND c.deleteDate IS NULL ORDER BY a.buyer_guid LIMIT 257");
        if (!rows) return;
        if (rows->GetRowCount()>256)
        {
            LOG_WARN("module","Alt Progression startup recovery: too many retained purchases; manual review required");
            return;
        }
        unsigned recovered=0,cancelled=0,held=0;
        do
        {
            auto* fields=rows->Fetch();
            uint32 guid=fields[0].Get<uint32>(),account=fields[1].Get<uint32>();
            auto service=static_cast<X::P::Service>(fields[2].Get<uint8>());
            auto noLiveOwner=[&]
            {
                return guid && account &&
                    !sWorldSessionMgr->GetActiveAndQueuedSessionCount() &&
                    !sWorldSessionMgr->FindSession(account) &&
                    !sWorldSessionMgr->FindOfflineSession(account) &&
                    !sWorldSessionMgr->FindOfflineSessionForCharacterGUID(guid) &&
                    !ObjectAccessor::FindConnectedPlayer(ObjectGuid::Create<HighGuid::Player>(guid)) &&
                    !sWorldSessionMgr->BlocksLegacyCharacterAdmission(account,guid);
            };
            if (!noLiveOwner()) { ++held; continue; }
            auto kind=service==X::P::Service::Travel ? X::RecoveryKind::Travel :
                X::Vanilla(service) ? X::RecoveryKind::Vanilla : X::RecoveryKind::Expansion;
            // Never complete a merely reserved purchase on startup.
            // Only an exact phase-59 unchanged preimage may be cancelled.
            // Eligibility may have expired; cancellation does not grant it.
            if (auto unpaid=X::ReadPendingUnpaidReservation(guid,account,kind))
            {
                if (X::CancelOfflineReservation(*unpaid,noLiveOwner())==X::Result::VerifiedCommit)
                    ++cancelled;
                else
                    ++held;
                continue;
            }
            auto plan=X::ReadPendingCommitted(guid,account,kind);
            // No in-memory character has been loaded. A subsequent fresh
            // admission must read the settled DB state, not an old holder.
            // Busy or uncertain: retain recovery protection; never re-debit.
            if (plan && X::FinishOfflineRecovery(*plan,noLiveOwner())==X::Result::VerifiedCommit)
                ++recovered;
            else
                ++held;
        } while (rows->NextRow());
        LOG_INFO("module","Alt Progression startup recovery: {} verified settlements, {} verified unpaid cancellations, {} held for review",
            recovered,cancelled,held);
#endif
    }
};
#endif

void AddSC_ip_paid_expansion()
{
#ifdef COSMIC_IP_MANAGED_EXPANSION_BRIDGE_VERSION
    new IndividualProgression_ExclusivePurchaseStartupRecovery();
#if defined(COSMIC_PROTECTED_SUCCESSOR_LOGIN_API_VERSION)
    if (!WorldSession::RegisterProtectedSuccessorProvider(
        [](uint32 guid,uint32 account,Acore::CharacterWriteOrdering::Fence::Admission& admission)
        {
            namespace Protected=IndividualProgressionProtectedPurchase;
            return Protected::AdmitRetainedSuccessor(guid,account,admission)==Protected::Result::VerifiedCommit;
        }))
        LOG_ERROR("module","Alt Progression protected successor provider registration refused; retained login remains blocked");
#endif
#endif
    new IndividualProgression_PaidExpansionPlayerScript();
    new IndividualProgression_PaidExpansionQuestGossip();
    new IndividualProgression_PaidTbcQuestRewardPacketGuard();
}
