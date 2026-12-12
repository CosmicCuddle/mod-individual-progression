"""Regression controls for the current F14 contracts and departure behaviour test.

Manual script, not part of the suite (not test_*.py). Each control copies
src/ and the files the suites read into a temporary root, applies one edit, and
runs tests/test_f14_current_lifecycle_contracts.py and
tests/test_f14_departure_callback_behaviour.py against it through
F14_CONTRACT_ROOT. A "caught" control must make the named suite(s) fail; a
"neutral" control (behaviour-preserving rewrite) must leave both passing.
The repository itself is never modified.

Usage: python3 tests/f14_current_contracts_controls.py [--quick]
  --quick  run only the contract suite (no compiler), skipping T3-only controls.
"""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LC = "src/IndividualProgressionF14CurrentCoreLifecycle.cpp"
LEGACY = "src/IndividualProgressionF14LifecycleScript.cpp"
PASS_H = "src/IndividualProgressionF14CurrentPassIdentity.h"
PAIR_H = "src/IndividualProgressionF14CurrentPairRightsRisk.h"
COMBAT_H = "src/IndividualProgressionF14CurrentCombatOwnership.h"
SUITES = {
    "contracts": "tests/test_f14_current_lifecycle_contracts.py",
    "behaviour": "tests/test_f14_departure_callback_behaviour.py",
}

LOGOUT = """        void OnPlayerLogout(Player* player) override
        {
            BeforeDeparture(player);
            Logout(player);
        }
    };"""
BEFORE_LOGOUT = """        void OnPlayerBeforeLogout(Player* player) override
        {
            BeforeDeparture(player);
            Logout(player);
        }"""
MAP_FENCE = """#endif
            BeforeDeparture(player);
            if (Marker const* marker = GetMarker(player))"""
DISCONNECT = """            BeforeDeparture(player);
#if defined(COSMIC_IP_F14_CURRENT_PASS_IDENTITY_EXPERIMENT) && COSMIC_IP_F14_CURRENT_PASS_IDENTITY_EXPERIMENT >= 1
            RevokePassViewer(player);
#endif
            Logout(player);
        }"""
REBIND = """            BeforeDeparture(player);
            Logout(player);
            if (!EligibleSession(player) || !sIndividualProgression->isNormalAccount(player))
                return;
            std::uint64_t const epoch = LoginIssuer().Issue();"""

# (name, kind, suites expected to fail, [(file, old, new), ...])
CONTROLS = [
    # Departure wiring (T3 behaviour and the restated departure contract).
    ("logout drops its departure", "caught", {"contracts", "behaviour"},
     [(LC, LOGOUT, LOGOUT.replace("            BeforeDeparture(player);\n", "", 1))]),
    ("before-logout tears down before the fence", "caught", {"contracts", "behaviour"},
     [(LC, BEFORE_LOGOUT, BEFORE_LOGOUT.replace("BeforeDeparture(player);\n            Logout(player);",
                                                "Logout(player);\n            BeforeDeparture(player);"))]),
    ("logout routes departure twice", "caught", {"contracts", "behaviour"},
     [(LC, LOGOUT, LOGOUT.replace("BeforeDeparture(player);", "BeforeDeparture(player);\n            BeforeDeparture(player);", 1))]),
    ("map removal drops its departure", "caught", {"contracts", "behaviour"},
     [(LC, MAP_FENCE, MAP_FENCE.replace("            BeforeDeparture(player);\n", "", 1))]),
    ("map removal fences after identity leave", "caught", {"contracts", "behaviour"},
     [(LC, MAP_FENCE, MAP_FENCE.replace("            BeforeDeparture(player);\n", "", 1)),
      (LC, "                marker->state.Leave(player->GetGUID().GetRawValue(), Key(map));\n            }\n        }",
           "                marker->state.Leave(player->GetGUID().GetRawValue(), Key(map));\n            }\n            BeforeDeparture(player);\n        }")]),
    ("map removal keeps going after invalidation", "caught", {"behaviour"},
     [(LC, "                    marker->state.InvalidateMap();\n                    return;\n                }\n                marker->state.Leave",
           "                    marker->state.InvalidateMap();\n                }\n                marker->state.Leave")]),
    ("map removal stops leaving combat", "caught", {"behaviour"},
     [(LC, "            LeaveCombatActorMap(player, map);\n", "")]),
    ("disconnect revokes pass identity after logout", "caught", {"contracts", "behaviour"},
     [(LC, DISCONNECT, DISCONNECT.replace("            Logout(player);\n        }", "        }").replace(
         "            RevokePassViewer(player);\n#endif\n", "            Logout(player);\n            RevokePassViewer(player);\n#endif\n"))]),
    ("disconnect issues a fresh identity", "caught", {"contracts", "behaviour"},
     [(LC, DISCONNECT, DISCONNECT.replace("            Logout(player);\n        }",
                                          "            Logout(player);\n            Enter(player, player->GetMap());\n        }"))]),
    ("rebind checks eligibility before teardown", "caught", {"contracts", "behaviour"},
     [(LC, REBIND, REBIND.replace("            BeforeDeparture(player);\n            Logout(player);\n", "").replace(
         "                return;\n", "                return;\n            BeforeDeparture(player);\n            Logout(player);\n"))]),
    ("rebind skips the account check", "caught", {"contracts", "behaviour"},
     [(LC, REBIND, REBIND.replace(" || !sIndividualProgression->isNormalAccount(player)", ""))]),
    ("rebind enters before binding the new epoch", "caught", {"contracts", "behaviour"},
     [(LC, """            marker->state.BindLogin(player->GetGUID().GetRawValue(), epoch);
            if (player->IsInWorld())
                Enter(player, player->GetMap());
        }
    };
#endif""", """            if (player->IsInWorld())
                Enter(player, player->GetMap());
            marker->state.BindLogin(player->GetGUID().GetRawValue(), epoch);
        }
    };
#endif""")]),
    ("departure no longer reaches the store", "caught", {"contracts"},
     [(LC, "        RestorationStore().BeforeViewerDeparture(\n", "        (void)RestorationStore();\n        (\n")]),
    ("departure callbacks lose a registration", "caught", {"contracts"},
     [(LC, "    new CurrentViewerMap();\n", "")]),
    # Hard-false and positive-authority contracts.
    ("token callback answers true", "caught", {"contracts"},
     [(LC, "concealment still forced FALSE\");\n            return false;", "concealment still forced FALSE\");\n            return true;")]),
    ("pass observer gains a suppression answer", "caught", {"contracts"},
     [(LC, "            LogPoisonOnce(PassTracker().ObserveBatch(token, CurrentPassViewer(viewer)));",
           "            LogPoisonOnce(PassTracker().ObserveBatch(token, CurrentPassViewer(viewer)));\n            (void)&WorldObjectScript::OnF14ShouldSuppressCreatureInitialOutForViewer;")]),
    ("rights refresh goes back to an immediate sweep", "caught", {"contracts"},
     [(LC, "creature->UpdateObjectVisibility(false);", "creature->UpdateObjectVisibility(true);")]),
    ("damage callback sweeps visibility itself", "caught", {"contracts"},
     [(LC, "RequestInteractionRightsRefresh(attacker, victim, RightsRefresh::Reason::DirectDamage);",
           "RequestInteractionRightsRefresh(attacker, victim, RightsRefresh::Reason::DirectDamage);\n            if (Creature* c = victim ? victim->ToCreature() : nullptr) c->UpdateObjectVisibility(false);")]),
    ("rights class changes phase", "caught", {"contracts"},
     [(LC, "            creature->UpdateObjectVisibility(false);", "            creature->UpdateObjectVisibility(false);\n            creature->SetPhaseMask(1, true);")]),
    ("combat target end forces visibility", "caught", {"contracts"},
     [(LC, "        Combat::ActorKey const actor = ReadCombatActor(player);\n        if (actor)\n            CombatTracker().EndActor(actor);",
           "        Combat::ActorKey const actor = ReadCombatActor(player);\n        if (actor)\n            CombatTracker().EndActor(actor);\n        if (player) const_cast<Player*>(player)->UpdateObjectVisibility(true);")]),
    ("rights class sends a packet", "caught", {"contracts"},
     [(LC, "            creature->UpdateObjectVisibility(false);", "            creature->UpdateObjectVisibility(false);\n            creature->SendDirectMessage(nullptr);")]),
    # Lifecycle ordering contracts.
    ("map leave releases the session slot", "caught", {"contracts"},
     [(LC, "        CombatTracker().EndActor(actor);\n        if (!map || !(marker->map == CombatMap(map)))",
           "        CombatTracker().EndActor(actor);\n        CombatTracker().ReleaseActor(actor);\n        if (!map || !(marker->map == CombatMap(map)))")]),
    ("map leave clears release identity", "caught", {"contracts"},
     [(LC, "        marker->mapGeneration = 0;\n        marker->map = {};\n    }\n\n    void EndCombatActorSession",
           "        marker->mapGeneration = 0;\n        marker->releaseGuid = 0;\n        marker->map = {};\n    }\n\n    void EndCombatActorSession")]),
    ("session end releases before retiring target", "caught", {"contracts"},
     [(LC, "            CombatTracker().EndActor(actor);\n            CombatTracker().ReleaseActor(actor);",
           "            CombatTracker().ReleaseActor(actor);\n            CombatTracker().EndActor(actor);")]),
    ("creature retired before refresh request", "caught", {"contracts"},
     [(LC, "        RequestCreatureRightsRefresh(creature, RightsRefresh::Reason::CreatureRetired);\n#endif\n        CombatTracker().RetireCreature(key);",
           "#endif\n        CombatTracker().RetireCreature(key);\n#if defined(COSMIC_IP_F14_CURRENT_RIGHTS_REFRESH_EXPERIMENT)\n        RequestCreatureRightsRefresh(creature, RightsRefresh::Reason::CreatureRetired);")]),
    ("enter combat trusts the enemy argument", "caught", {"contracts"},
     [(LC, "ObserveCombatTarget(player, player ? player->GetVictim() : nullptr);", "ObserveCombatTarget(player, nullptr);")]),
    ("rights refresh loses the death hook", "caught", {"contracts"},
     [(LC, "             UNITHOOK_ON_UNIT_EXIT_COMBAT, UNITHOOK_ON_UNIT_DEATH}) { }", "             UNITHOOK_ON_UNIT_EXIT_COMBAT}) { }")]),
    ("marker key back to a char pointer", "caught", {"contracts"},
     [(LC, 'std::string const MarkerKey = ', 'constexpr char const* MarkerKey = ')]),
    ("invalid End returns before clearing the slot", "caught", {"contracts"},
     [(PASS_H, "            {\n                *slot = {};\n                return MismatchLocked();",
               "            {\n                return MismatchLocked();")]),
    ("pair-rights fact defaults permissive", "caught", {"contracts"},
     [(PAIR_H, "bool auraEvidenceComplete = false;", "bool auraEvidenceComplete = true;")]),
    ("pair-rights grants concealment", "caught", {"contracts"},
     [(PAIR_H, "constexpr bool IsConcealmentAuthorized(Facts const&) { return false; }",
               "constexpr bool IsConcealmentAuthorized(Facts const&) { return true; }")]),
    ("session release ignores the login epoch", "caught", {"contracts"},
     [(COMBAT_H, "slot->actor.loginEpoch != loginEpoch", "false")]),
    ("legacy rebind refreshes before revoking", "caught", {"contracts"},
     [(LEGACY, "        RevokeViewerStamp(player);\n        OnPlayerLogin(player);", "        OnPlayerLogin(player);\n        RevokeViewerStamp(player);")]),
    ("legacy logout hook gains a side effect", "caught", {"contracts"},
     [(LEGACY, "    void OnPlayerLogout(Player* player) override\n    {\n        RevokeViewerStamp(player);",
               "    void OnPlayerLogout(Player* player) override\n    {\n        RevokeViewerStamp(player);\n        OnPlayerLogin(player);")]),
    # Behaviour-preserving rewrites that the old text windows could not tolerate.
    ("neutral: comment with braces inside logout", "neutral", set(),
     [(LC, LOGOUT, LOGOUT.replace("            BeforeDeparture(player);", "            // keep { order } here\n            BeforeDeparture(player);", 1))]),
    ("neutral: new class between logout and map script", "neutral", set(),
     [(LC, "    class CurrentViewerMap final : public AllMapScript",
           "    struct UnrelatedHelper final { void Touch(Player const* player) { BeforeDeparture(player); Logout(player); } };\n    class CurrentViewerMap final : public AllMapScript")]),
    ("neutral: string with a brace in the token log", "neutral", set(),
     [(LC, "concealment still forced FALSE\");", "concealment still forced FALSE {}\");")]),
]


def make_root(base, edits):
    root = base / "root"
    shutil.copytree(ROOT / "src", root / "src")
    (root / "tests").mkdir()
    shutil.copy2(ROOT / "tests" / "f14_current_pass_identity_test.cpp", root / "tests")
    for rel, old, new in edits:
        path = root / rel
        text = path.read_text()
        count = text.count(old)
        assert count == 1, f"control anchor must occur once in {rel}, found {count}: {old[:80]!r}"
        path.write_text(text.replace(old, new, 1))
    return root


def run_suite(root, suite):
    env = dict(os.environ, F14_CONTRACT_ROOT=str(root))
    result = subprocess.run([sys.executable, "-B", "-m", "unittest", str(ROOT / SUITES[suite])],
                            cwd=ROOT, env=env, capture_output=True, text=True)
    return result.returncode == 0


def main():
    quick = "--quick" in sys.argv[1:]
    suites = ["contracts"] if quick else ["contracts", "behaviour"]
    bad = 0
    ran = 0
    with tempfile.TemporaryDirectory(prefix="f14-contract-controls-") as tmp:
        base = Path(tmp)
        clean = make_root(base / "clean", [])
        for suite in suites:
            if not run_suite(clean, suite):
                print(f"BASELINE FAIL {suite}")
                return 1
        for name, kind, expect_fail, edits in CONTROLS:
            wanted = expect_fail & set(suites)
            if kind == "caught" and not wanted:
                continue
            ran += 1
            root = make_root(base / f"c{ran}", edits)
            failed = {suite for suite in suites if not run_suite(root, suite)}
            ok = failed == wanted if kind == "caught" else not failed
            bad += not ok
            print(f"{'ok  ' if ok else 'BAD '} {kind:7s} {name}: failed={sorted(failed)} expected={sorted(wanted)}")
            shutil.rmtree(root.parent, ignore_errors=True)
    print(f"controls run={ran} unexpected={bad}")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
