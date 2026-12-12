"""Current-code contracts carried forward from the 14 historical F14 source guards.

The historical modules tests/test_f14_*_source.py stay unchanged. Each one is a
straight run of require(...) calls whose first line freezes the changed-path
scope of one reviewed child, so on any later head it stops before its
current-code checks. Their workflows now replay them unchanged on their exact
reviewed commits (see each workflow). This file runs the current-code part of
those modules against HEAD, independently of that replay:

* every check that read only current files, carried forward with the same
  needles, but with each body extracted by its own balanced braces instead of
  "from this anchor up to the next class";
* the checks whose old window or whole-file scan later reviewed children
  invalidated, restated against the reviewed behaviour now in the tree;
* three checks that compared against a reviewed parent's diff, restated as
  bounded checks on the current class or function they protected.

Each test names the historical module and line it carries. Pinned-Core logout
ordering is in tests/f14_pinned_core_logout_order_check.py (needs a Core path).
Source only: nothing is built or run here, and F14 stays default OFF.

F14_CONTRACT_ROOT may point at another checkout (used by the regression controls).
"""

import os
import re
import unittest
from pathlib import Path

ROOT = Path(os.environ.get("F14_CONTRACT_ROOT") or Path(__file__).resolve().parents[1])
LIFECYCLE = "src/IndividualProgressionF14CurrentCoreLifecycle.cpp"
LEGACY = "src/IndividualProgressionF14LifecycleScript.cpp"

POSITIVE_ACTIONS = (".Open(", ".Reserve(", ".Commit(", "SendDirectMessage(", "DestroyForPlayer(")


def read(rel):
    return (ROOT / rel).read_text()


def _skip_literal_or_comment(src, k):
    """Return the index after a comment or literal starting at k, else k."""
    if src.startswith("//", k):
        end = src.find("\n", k)
        return len(src) if end < 0 else end
    if src.startswith("/*", k):
        end = src.find("*/", k + 2)
        assert end >= 0, "unterminated comment"
        return end + 2
    if src[k] in "\"'":
        quote = src[k]
        k += 1
        while src[k] != quote:
            k += 2 if src[k] == "\\" else 1
        return k + 1
    return k


def block(src, anchor):
    """Exact unique anchor through its balanced closing brace (C++-aware)."""
    count = src.count(anchor)
    assert count == 1, f"anchor must occur exactly once, found {count}: {anchor!r}"
    start = src.index(anchor)
    k = src.index("{", start)
    depth = 0
    while k < len(src):
        nxt = _skip_literal_or_comment(src, k)
        if nxt != k:
            k = nxt
            continue
        if src[k] == "{":
            depth += 1
        elif src[k] == "}":
            depth -= 1
            if depth == 0:
                return src[start:k + 1]
        k += 1
    raise AssertionError(f"unbalanced block after {anchor!r}")


def body(src, anchor):
    """The inside of block(), without the anchor line and outer braces."""
    whole = block(src, anchor)
    return whole[whole.index("{") + 1:-1]


def method(src, class_anchor, method_anchor):
    return body(block(src, class_anchor), method_anchor)


def ordered(test, text, *needles):
    positions = []
    for needle in needles:
        test.assertEqual(text.count(needle), 1, f"expected exactly one {needle!r}")
        positions.append(text.index(needle))
    test.assertEqual(positions, sorted(positions), f"order must be {needles}")


class Contract(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.cpp = read(LIFECYCLE)
        cls.legacy = read(LEGACY)


class SessionRebindIP158(Contract):
    """tests/test_f14_session_rebind_observer_source.py (reviewed d72cb188)."""

    def test_l40_rebind_contract_present(self):
        for needle in ("COSMIC_IP_F14_SESSION_REBIND_OBSERVER_EXPERIMENT",
                       "COSMIC_F14_SESSION_REBIND_EXPERIMENT",
                       "PLAYERHOOK_ON_F14_SESSION_REBOUND",
                       "void OnF14PlayerSessionRebound(Player* player) override"):
            self.assertIn(needle, self.cpp)

    def rebind(self):
        return method(self.cpp, "class CurrentViewerSessionRebind final",
                      "void OnF14PlayerSessionRebound(Player* player) override")

    def test_l43_l49_debt_then_teardown_then_fresh_identity(self):
        ordered(self, self.rebind(), "BeforeDeparture(player);", "Logout(player);",
                "isNormalAccount(player)", "LoginIssuer().Issue()", "BindLogin(",
                "Enter(player, player->GetMap())")

    def test_l53_l54_legacy_epoch_revoked_before_refresh(self):
        legacy = method(self.legacy, "class IndividualProgressionF14HumanViewerEpochScript final",
                        "void OnF14PlayerSessionRebound(Player* player) override")
        ordered(self, legacy, "RevokeViewerStamp(player);", "OnPlayerLogin(player);")

    def test_l60_rebind_class_has_no_positive_authority(self):
        cls = block(self.cpp, "class CurrentViewerSessionRebind final")
        for forbidden in POSITIVE_ACTIONS + ("OnF14ShouldSuppress", "UpdateObjectVisibility("):
            self.assertNotIn(forbidden, cls)


class PassIdentityIP159(Contract):
    """tests/test_f14_current_pass_identity_source.py (reviewed 013a2e0e)."""

    def test_l46_pass_identity_contract_present(self):
        for needle in ("COSMIC_IP_F14_CURRENT_PASS_IDENTITY_EXPERIMENT",
                       "IndividualProgressionF14CurrentPassIdentity.h",
                       "WORLDOBJECTHOOK_ON_F14_VIEWER_VISIBILITY_PASS_BEGIN",
                       "WORLDOBJECTHOOK_ON_F14_VIEWER_VISIBILITY_PASS_BATCH_SEND_ATTEMPT",
                       "WORLDOBJECTHOOK_ON_F14_VIEWER_VISIBILITY_PASS_END",
                       "PassTracker().Begin(token, CurrentPassViewer(viewer))",
                       "PassTracker().ObserveBatch(token, CurrentPassViewer(viewer))",
                       "PassTracker().End(token, CurrentPassViewer(viewer))",
                       "PassTracker().RevokeViewer(viewer->GetGUID().GetRawValue())",
                       "PLAYERHOOK_ON_F14_SESSION_REBOUND",
                       "ALLMAPHOOK_ON_F14_BEFORE_PLAYER_MAP_REMOVAL"):
            self.assertIn(needle, self.cpp)

    def test_l55_restated_pass_classes_have_no_positive_authority(self):
        # Old window: CurrentPassIdentityObserver .. CurrentViewerSessionRebind.
        # IP160 later placed its hard-false token callback inside that window,
        # so the window is restated as the three pass-identity classes.
        for anchor in ("class CurrentPassIdentityObserver final",
                       "class CurrentPassIdentityLifecycle final",
                       "class CurrentPassIdentityMap final"):
            cls = block(self.cpp, anchor)
            for forbidden in (".Open(", ".Reserve(", ".Commit(", "OnF14ShouldSuppress",
                              "ShouldF14Suppress", "SendDirectMessage(",
                              "UpdateObjectVisibility(", "DestroyForPlayer(",
                              "RecordConfirmedF14Suppression"):
                self.assertNotIn(forbidden, cls, anchor)

    def test_l59_pure_correlation_invariants(self):
        header = read("src/IndividualProgressionF14CurrentPassIdentity.h")
        for needle in ("Begin(", "ObserveBatch(", "BatchWasObserved(", "End(",
                       "RevokeViewer(", "MismatchLocked", "poisoned"):
            self.assertIn(needle, header)


class TokenBoundIP160(Contract):
    """tests/test_f14_token_bound_initial_out_observer_source.py (reviewed 390040f5)."""

    def test_l35_token_bound_contract_present(self):
        for needle in ("COSMIC_IP_F14_TOKEN_BOUND_INITIAL_OUT_OBSERVER_EXPERIMENT",
                       "COSMIC_F14_TOKEN_BOUND_CREATURE_OUT_QUERY_EXPERIMENT",
                       "WORLDOBJECTHOOK_ON_F14_VIEWER_CREATURE_INITIAL_OUT_TOKEN_QUERY",
                       "OnF14ShouldSuppressCreatureInitialOutForViewer(",
                       "PassTracker().IsActive(passToken, identity)",
                       "CombatTracker().ActiveAttackers(key) == 0"):
            self.assertIn(needle, self.cpp)

    def token_class(self):
        return block(self.cpp, "class CurrentTokenBoundInitialOutObserver final")

    def test_l38_l39_callback_is_hard_false(self):
        cls = self.token_class()
        self.assertNotIn("return true;", cls)
        self.assertGreaterEqual(cls.count("return false;"), 5)
        # Every return in the callback is the literal false.
        callback = body(cls, "bool OnF14ShouldSuppressCreatureInitialOutForViewer(")
        returns = re.findall(r"\breturn\b[^;]*;", callback)
        self.assertTrue(returns)
        self.assertEqual(set(returns), {"return false;"})

    def test_l44_no_store_packet_or_visibility_authority(self):
        cls = self.token_class()
        for forbidden in (".Open(", ".Reserve(", ".Commit(", "RecordConfirmedF14Suppression",
                          "SendDirectMessage(", "UpdateObjectVisibility(", "DestroyForPlayer("):
            self.assertNotIn(forbidden, cls)

    def test_restated_only_suppression_answer_is_this_hard_false_callback(self):
        # Restates departure :41, combat ownership :56 and pass identity :55,
        # whose file or window scans now meet this one reviewed callback.
        self.assertEqual(self.cpp.count("OnF14ShouldSuppress"), 1)
        self.assertIn("OnF14ShouldSuppress", self.token_class())


class CombatNameCollisionIP161(Contract):
    """tests/test_f14_combat_script_name_collision_source.py (reviewed cfed841d)."""

    def test_l40_l45_identifiers_and_registration_string(self):
        cpp = self.cpp
        self.assertIn("Creature* CurrentCombatCreature(Player const* actor, Unit* target)", cpp)
        self.assertNotIn("class CurrentCombatCreature final", cpp)
        self.assertNotIn("new CurrentCombatCreature();", cpp)
        self.assertIn("class CurrentCombatCreatureRemoval final", cpp)
        self.assertIn("new CurrentCombatCreatureRemoval();", cpp)
        self.assertIn('AllCreatureScript("IndividualProgression_F14CurrentCombatCreature")', cpp)


class CombatSlotRelease(Contract):
    """tests/test_f14_combat_slot_release_source.py (reviewed efe91f3f)."""

    def test_l39_tracker_release_and_poisoned_inspection(self):
        header = read("src/IndividualProgressionF14CurrentCombatOwnership.h")
        for needle in ("bool ReleaseActor(ActorKey actor)", "slot->used = false;",
                       "slot->actor = {};", "if (_poisoned)\n                return {};"):
            self.assertIn(needle, header)

    def test_l42_l51_session_only_slot_release(self):
        self.assertEqual(self.cpp.count("CombatTracker().ReleaseActor(actor);"), 1)
        session = body(self.cpp, "void EndCombatActorSession(Player const* player)")
        ordered(self, session, "CombatTracker().EndActor(actor);", "CombatTracker().ReleaseActor(actor);")
        self.assertNotIn("ReleaseActor", body(self.cpp, "void LeaveCombatActorMap(Player const* player, Map const* map)"))
        self.assertNotIn("ReleaseActor", body(self.cpp, "void EndCombatActorTarget(Player const* player)"))


class RightsRefreshIP164(Contract):
    """tests/test_f14_current_rights_refresh_source.py (reviewed 2b46cc76)."""

    def rights(self):
        return block(self.cpp, "class CurrentRightsRefreshUnit final")

    def test_l39_token_callback_never_positive(self):
        self.assertNotIn("return true;", block(self.cpp, "class CurrentTokenBoundInitialOutObserver final"))

    def test_l58_rights_refresh_contract_present(self):
        # IP168 (45559732) deliberately removed UNITHOOK_MODIFY_SPELL_DAMAGE_TAKEN,
        # UNITHOOK_MODIFY_HEAL_RECEIVED and the immediate (true) sweep; those three
        # needles are restated by RightsRefreshPerformanceIP168. The rest stand.
        for needle in ("COSMIC_IP_F14_CURRENT_RIGHTS_REFRESH_EXPERIMENT",
                       "IndividualProgressionF14CurrentRightsRefresh::Pending rightsRefresh;",
                       "RequestActorCurrentCreatureRefresh(",
                       "ResolveCurrentCombatCreature(",
                       "RequestInteractionRightsRefresh(",
                       "class CurrentRightsRefreshUnit final",
                       "UNITHOOK_ON_DAMAGE", "UNITHOOK_MODIFY_PERIODIC_DAMAGE_AURAS_TICK",
                       "UNITHOOK_ON_HEAL", "UNITHOOK_ON_AURA_APPLY",
                       "UNITHOOK_ON_AURA_REMOVE", "UNITHOOK_ON_UNIT_UPDATE"):
            self.assertIn(needle, self.cpp)

    def test_l61_l64_restated_single_visibility_request_from_unit_update(self):
        rights = self.rights()
        self.assertEqual(rights.count("UpdateObjectVisibility("), 1)
        update = body(rights, "void OnUnitUpdate(Unit* unit, uint32 /*diff*/) override")
        self.assertIn("creature->UpdateObjectVisibility(false);", update)
        self.assertEqual(self.cpp.count("UpdateObjectVisibility("), 1,
                         "the coalesced Unit::Update request is the file's only visibility call")

    def test_l70_restated_event_callbacks_only_mark_pending_work(self):
        rights = self.rights()
        events = ("void OnHeal(", "void OnDamage(", "void ModifyPeriodicDamageAurasTick(",
                  "void OnAuraApply(", "void OnAuraRemove(", "void OnUnitEnterEvadeMode(",
                  "void OnUnitEnterCombat(", "void OnUnitExitCombat(", "void OnUnitDeath(")
        for event in events:
            piece = body(rights, event)
            self.assertNotIn("UpdateObjectVisibility", piece, event)
            self.assertRegex(piece, r"Request(Interaction|Participant)RightsRefresh\(", event)

    def test_l76_restated_rights_class_adds_no_positive_or_debt_action(self):
        rights = self.rights()
        for forbidden in (".Open(", ".Reserve(", ".Commit(", "DestroyForPlayer(",
                          "SendDirectMessage(", "SetPhaseMask(", "return true;"):
            self.assertNotIn(forbidden, rights)

    def test_l80_l87_old_target_refresh_before_retirement(self):
        self.assertIn("RequestActorCurrentCreatureRefresh",
                      body(self.cpp, "void EndCombatActorTarget(Player const* player)"))
        for name, piece in (("map leave", body(self.cpp, "void LeaveCombatActorMap(Player const* player, Map const* map)")),
                            ("session end", body(self.cpp, "void EndCombatActorSession(Player const* player)"))):
            self.assertIn("RequestActorKeyCreatureRefresh", piece, name)
            self.assertNotIn("RequestActorCurrentCreatureRefresh", piece, name)
        ordered(self, body(self.cpp, "void RetireCombatCreature(Creature* creature)"),
                "RequestCreatureRightsRefresh", "CombatTracker().RetireCreature")


class SessionDisconnectIP165(Contract):
    """tests/test_f14_session_disconnect_observer_source.py (reviewed 246b6381)."""

    def test_l34_disconnect_contract_present(self):
        for needle in ("COSMIC_IP_F14_SESSION_DISCONNECT_OBSERVER_EXPERIMENT",
                       "COSMIC_F14_SESSION_DISCONNECT_EXPERIMENT",
                       "PLAYERHOOK_ON_F14_SESSION_DISCONNECTED",
                       "class CurrentViewerSessionDisconnect final",
                       "void OnF14PlayerSessionDisconnected(Player* player) override",
                       "new CurrentViewerSessionDisconnect();"):
            self.assertIn(needle, self.cpp)

    def disconnect_class(self):
        return block(self.cpp, "class CurrentViewerSessionDisconnect final")

    def test_l38_l41_debt_fence_revoke_logout_no_fresh_identity(self):
        callback = body(self.disconnect_class(), "void OnF14PlayerSessionDisconnected(Player* player) override")
        ordered(self, callback, "BeforeDeparture(player);", "RevokePassViewer(player);", "Logout(player);")
        for forbidden in ("LoginIssuer().Issue()", "BindLogin(", "Enter(player"):
            self.assertNotIn(forbidden, callback)

    def test_l43_no_socket_state_read(self):
        self.assertNotIn("IsSocketClosed", self.cpp)

    def test_l46_pass_identity_requires_disconnect_observer(self):
        guard = self.cpp.split("#if defined(COSMIC_IP_F14_CURRENT_PASS_IDENTITY_EXPERIMENT)", 1)[1]
        guard = guard.split("#if defined(COSMIC_IP_F14_CURRENT_RIGHTS_REFRESH_EXPERIMENT)", 1)[0]
        self.assertIn("disconnect-safe current viewer identity", guard)

    def test_l49_disconnect_class_has_no_positive_authority(self):
        cls = self.disconnect_class()
        for forbidden in (".Open(", ".Reserve(", ".Commit(", "return true;",
                          "SendDirectMessage(", "DestroyForPlayer("):
            self.assertNotIn(forbidden, cls)


class PassEndInvalidCleanupIP166(Contract):
    """tests/test_f14_pass_end_invalid_cleanup_source.py (reviewed d3aea3c9)."""

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        cls.header = read("src/IndividualProgressionF14CurrentPassIdentity.h")

    def test_l25_l29_invalid_end_clears_slot_before_poison(self):
        end = body(self.header, "Result End(std::uint64_t token, ViewerIdentity identity)")
        self.assertIn("if (!token)", end)
        self.assertIn("if (!identity || !(slot->identity == identity))", end)
        self.assertNotIn("if (!token || !identity)", end)
        ordered(self, end, "Slot* slot = FindToken(token);",
                "if (!identity || !(slot->identity == identity))")
        mismatch = body(end, "if (!identity || !(slot->identity == identity))")
        ordered(self, mismatch, "*slot = {};", "return MismatchLocked();")

    def test_l37_tracker_has_no_positive_authority(self):
        for forbidden in (".Open(", ".Reserve(", ".Commit(", "ShouldF14Suppress",
                          "OnF14ShouldSuppress", "SendDirectMessage(", "UpdateObjectVisibility(",
                          "DestroyForPlayer(", "RecordConfirmedF14Suppression"):
            self.assertNotIn(forbidden, self.header)

    def test_l47_invalid_end_regression_kept_in_model(self):
        test = read("tests/f14_current_pass_identity_test.cpp")
        for needle in ("CHECK(t.Begin(750,a) == P::Result::Recorded);",
                       "CHECK(t.End(750,{}) == P::Result::Mismatch);",
                       "CHECK(s.poisoned && s.active == 0 && s.mismatches == 1);",
                       "CHECK(t.Begin(751,a) == P::Result::Poisoned);",
                       "CHECK(t.Inspect().active == 0);"):
            self.assertIn(needle, test)


class CombatSessionReleaseIP167(Contract):
    """tests/test_f14_combat_session_release_source.py (reviewed b4a0ee2a)."""

    def test_l38_session_release_contract(self):
        header = read("src/IndividualProgressionF14CurrentCombatOwnership.h")
        release = body(header, "bool ReleaseActorSession(std::uint64_t guid, std::uint64_t loginEpoch)")
        self.assertIn("slot->actor.loginEpoch != loginEpoch", release)
        self.assertIn("slot->used = false;", release)

    def test_l48_lifecycle_session_release_evidence(self):
        for needle in ("mutable std::uint64_t releaseGuid = 0;",
                       "mutable std::uint64_t releaseLoginEpoch = 0;",
                       "marker->releaseGuid = player->GetGUID().GetRawValue();",
                       "marker->releaseLoginEpoch = published.loginEpoch;",
                       "CombatTracker().ReleaseActorSession(marker->releaseGuid, marker->releaseLoginEpoch);"):
            self.assertIn(needle, self.cpp)

    def test_l51_l54_map_leave_keeps_release_identity_session_clears_after(self):
        leave = body(self.cpp, "void LeaveCombatActorMap(Player const* player, Map const* map)")
        self.assertNotIn("releaseGuid = 0", leave)
        self.assertNotIn("releaseLoginEpoch = 0", leave)
        session = body(self.cpp, "void EndCombatActorSession(Player const* player)")
        ordered(self, session, "ReleaseActorSession", "marker->releaseGuid = 0;")

    def test_l56_positive_concealment_fail_visible(self):
        callback = body(self.cpp, "bool OnF14ShouldSuppressCreatureInitialOutForViewer(")
        self.assertIn("return false;", callback)


class RightsRefreshPerformanceIP168(Contract):
    """tests/test_f14_rights_refresh_performance_source.py (reviewed 45559732)."""

    def rights(self):
        return block(self.cpp, "class CurrentRightsRefreshUnit final")

    def test_l34_l36_static_lifetime_string_keys(self):
        for key in ("MarkerKey", "CombatActorMarkerKey", "CombatCreatureMarkerKey"):
            self.assertIn("std::string const " + key, self.cpp)
            self.assertNotIn("constexpr char const* " + key, self.cpp)
        self.assertIn("#include <string>", self.cpp)

    def test_l45_l47_one_coalesced_request_no_immediate_sweep(self):
        rights = self.rights()
        self.assertEqual(rights.count("creature->UpdateObjectVisibility(false);"), 1)
        self.assertNotIn("creature->UpdateObjectVisibility(true);", rights)

    def test_l58_calculation_only_hooks_absent(self):
        rights = self.rights()
        for forbidden in ("UNITHOOK_MODIFY_SPELL_DAMAGE_TAKEN", "UNITHOOK_MODIFY_HEAL_RECEIVED",
                          "void ModifySpellDamageTaken(", "void ModifyHealReceived("):
            self.assertNotIn(forbidden, rights)

    def test_l69_applied_and_transition_hooks_present(self):
        rights = self.rights()
        for required in ("UNITHOOK_ON_DAMAGE", "UNITHOOK_ON_HEAL",
                         "UNITHOOK_MODIFY_PERIODIC_DAMAGE_AURAS_TICK", "UNITHOOK_ON_AURA_APPLY",
                         "UNITHOOK_ON_AURA_REMOVE", "UNITHOOK_ON_UNIT_ENTER_COMBAT",
                         "UNITHOOK_ON_UNIT_EXIT_COMBAT", "UNITHOOK_ON_UNIT_DEATH"):
            self.assertIn(required, rights)

    def test_l76_token_callback_never_positive(self):
        self.assertNotIn("return true;", block(self.cpp, "class CurrentTokenBoundInitialOutObserver final"))

    def test_l92_restated_rights_class_adds_no_positive_or_debt_action(self):
        rights = self.rights()
        for forbidden in (".Open(", ".Reserve(", ".Commit(", "DestroyForPlayer(",
                          "SendDirectMessage(", "SetPhaseMask(", "return true;"):
            self.assertNotIn(forbidden, rights)


class CurrentCombatOwnership(Contract):
    """tests/test_f14_current_combat_ownership_source.py (reviewed 394b3017)."""

    def test_l45_combat_observer_contract_present(self):
        for needle in ("COSMIC_IP_F14_CURRENT_COMBAT_OWNERSHIP_EXPERIMENT",
                       "TryReadF14VerifiedActorPublication(",
                       "PLAYERHOOK_ON_PLAYER_ENTER_COMBAT", "PLAYERHOOK_ON_PLAYER_LEAVE_COMBAT",
                       "PLAYERHOOK_ON_UPDATE", "PLAYERHOOK_ON_PLAYER_JUST_DIED",
                       "UNITHOOK_ON_UNIT_DEATH", "OnCreatureRemoveWorld(Creature* creature) override",
                       "player->GetVictim()", "CombatTracker().Observe(",
                       "CombatTracker().EndActor(", "CombatTracker().RetireCreature("):
            self.assertIn(needle, self.cpp)

    def test_l48_enter_combat_uses_actual_victim(self):
        enter = method(self.cpp, "class CurrentCombatPlayer final",
                       "void OnPlayerEnterCombat(Player* player, Unit* /*enemy*/) override")
        self.assertIn("ObserveCombatTarget(player, player ? player->GetVictim() : nullptr);", enter)

    def test_l56_restated_combat_observer_has_no_positive_action(self):
        # The old whole-file scan now meets IP160's hard-false callback and the
        # IP164/IP168 coalesced visibility request; both have their own contracts.
        for forbidden in POSITIVE_ACTIONS:
            self.assertNotIn(forbidden, self.cpp)
        for anchor in ("class CurrentCombatPlayer final", "class CurrentCombatUnit final",
                       "class CurrentCombatCreatureRemoval final"):
            cls = block(self.cpp, anchor)
            for forbidden in ("UpdateObjectVisibility(", "OnF14ShouldSuppress"):
                self.assertNotIn(forbidden, cls, anchor)
        for helper in ("void ObserveCombatTarget(Player* player, Unit* target)",
                       "void EndCombatActorTarget(Player const* player)",
                       "void LeaveCombatActorMap(Player const* player, Map const* map)",
                       "void EndCombatActorSession(Player const* player)",
                       "void RetireCombatCreature(Creature* creature)"):
            piece = block(self.cpp, helper)
            for forbidden in ("UpdateObjectVisibility(", "OnF14ShouldSuppress"):
                self.assertNotIn(forbidden, piece, helper)


class PairRightsRiskIP172(Contract):
    """tests/test_f14_current_pair_rights_risk_source.py (reviewed aed05a92)."""

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        cls.h = read("src/IndividualProgressionF14CurrentPairRightsRisk.h")

    def test_l48_completeness_contract(self):
        for needle in ("EvidenceIncomplete", "NoKnownVeto_NotAuthority",
                       "viewerEligibilityEvidenceComplete", "creatureEligibilityEvidenceComplete",
                       "directInteractionEvidenceComplete", "ownedUnitEvidenceComplete",
                       "creatureRoleEvidenceComplete", "groupLootEvidenceComplete",
                       "auraEvidenceComplete", "pendingSpellEvidenceComplete",
                       "serviceInteractionEvidenceComplete", "scriptedRewardEvidenceComplete",
                       "questEvidenceComplete", "viewerOnCreatureThreatOrCombatReferences",
                       "ownedUnitOnCreatureThreatOrCombatReferences",
                       "creatureIsPlayerOwnedOrSummoned", "creatureIsVehicleOrHasPlayerPassenger",
                       "creatureCastAuraOnViewer",
                       "viewerOrOwnedUnitHasPendingSpellOrChannelOnCreature",
                       "viewerUsesCreatureServiceOrEscort", "skinningOrScriptedRewardInterest",
                       "encounterOrScriptedInteractionInterest",
                       "constexpr bool IsConcealmentAuthorized(Facts const&) { return false; }"):
            self.assertIn(needle, self.h)

    def test_l65_every_completeness_fact_defaults_false(self):
        for fact in ("viewerEligibility", "creatureEligibility", "directInteraction", "ownedUnit",
                     "creatureRole", "groupLoot", "aura", "pendingSpell", "serviceInteraction",
                     "scriptedReward", "quest"):
            self.assertIn(f"bool {fact}EvidenceComplete = false;", self.h)

    def test_l72_pure_model_has_no_runtime_dependency(self):
        for forbidden in ("Player.h", "Creature.h", "WorldSession", "ScriptMgr", "ObjectMgr",
                          "LootTemplates_Creature", "GetAppliedAuras", "Reserve(", "Commit(",
                          "DestroyForPlayer", "SendDirectMessage"):
            self.assertNotIn(forbidden, self.h)


class DepartureStorageBridge(Contract):
    """tests/test_f14_departure_storage_bridge_source.py (reviewed e72bcf10).

    Text contracts only. Call order is tested by behaviour in
    tests/test_f14_departure_callback_behaviour.py.
    """

    CALLBACKS = (
        ("class CurrentViewerLogin final", "void OnPlayerBeforeLogout(Player* player) override", "Logout(player);"),
        ("class CurrentViewerLogin final", "void OnPlayerLogout(Player* player) override", "Logout(player);"),
        ("class CurrentViewerMap final",
         "void OnF14BeforePlayerMapRemoval(Map const* map, Player const* player, bool /*remove*/) override",
         "GetMarker(player)"),
    )

    def test_l36_l38_restated_each_callback_routes_departure_before_teardown(self):
        # Old window ran from OnPlayerLogout to "class CurrentViewerMap"; IP165
        # inserted the disconnect class there, so it counted two calls. Each
        # callback is now its own balanced body. One call per callback is not a
        # claim of one call per logout: a logout reaches several of these.
        for cls, callback, teardown in self.CALLBACKS:
            ordered(self, method(self.cpp, cls, callback), "BeforeDeparture(player);", teardown)

    def test_l39_actual_store_route(self):
        self.assertIn("RestorationStore().BeforeViewerDeparture(",
                      body(self.cpp, "void BeforeDeparture(Player const* player)"))

    def test_l41_restated_no_positive_runtime_action(self):
        for forbidden in (".Open(", ".Reserve(", ".Commit(", "SendDirectMessage"):
            self.assertNotIn(forbidden, self.cpp)
        # OnF14ShouldSuppress: TokenBoundIP160 restated test (one hard-false callback).
        # UpdateObjectVisibility: RightsRefreshIP164 restated test (one coalesced request).

    def test_restated_departure_callbacks_registered_on_their_hooks(self):
        login = block(self.cpp, "class CurrentViewerLogin final")
        self.assertIn("{PLAYERHOOK_ON_LOGIN, PLAYERHOOK_ON_BEFORE_LOGOUT, PLAYERHOOK_ON_LOGOUT}", login)
        viewer_map = block(self.cpp, "class CurrentViewerMap final")
        self.assertIn("ALLMAPHOOK_ON_F14_BEFORE_PLAYER_MAP_REMOVAL", viewer_map)
        registration = body(self.cpp, "void AddSC_mod_individual_progression_f14_current_core_lifecycle()")
        for new in ("new CurrentViewerLogin();", "new CurrentViewerMap();",
                    "new CurrentViewerSessionDisconnect();", "new CurrentViewerSessionRebind();"):
            self.assertEqual(registration.count(new), 1, new)


class PrelogoutEpoch(Contract):
    """tests/test_f14_prelogout_epoch_source.py (reviewed 9af3dbb0); Core order is separate."""

    def legacy_script(self):
        return block(self.legacy, "class IndividualProgressionF14HumanViewerEpochScript final")

    def test_l54_restated_current_observer_registered_once_from_legacy_entry(self):
        self.assertEqual(self.legacy.count("void AddSC_mod_individual_progression_f14_current_core_lifecycle();"), 1)
        entry = body(self.legacy, "void AddSC_mod_individual_progression_f14_lifecycle()")
        self.assertEqual(entry.count("AddSC_mod_individual_progression_f14_current_core_lifecycle();"), 1)

    def test_restated_both_logout_hooks_revoke_only_the_stamp(self):
        # The historical exact-composition pin (:56) stays in the replay. Its
        # current meaning: both hooks revoke the observer stamp and nothing else.
        script = self.legacy_script()
        for hook in ("void OnPlayerBeforeLogout(Player* player) override",
                     "void OnPlayerLogout(Player* player) override"):
            self.assertEqual(body(script, hook).strip(), "RevokeViewerStamp(player);", hook)
        revoke = body(script, "static void RevokeViewerStamp(Player* player)")
        self.assertIn("state->stamp.Clear();", revoke)


if __name__ == "__main__":
    unittest.main()
