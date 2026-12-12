#!/usr/bin/env python3
"""Negative controls: old forced-update / login level-floor pins vs behaviour tests.

Manual evidence script, not a unittest module (its name does not match
``test_*.py``, so ``unittest discover`` never collects it). It is referenced by
docs/IP_FORCED_UPDATE_LEVEL_FLOOR_SEPARATION_2026-12-12.md.

For each control it makes a throwaway detached git worktree of HEAD (committed
source only; uncommitted edits in this checkout are not seen), applies one
exact edit to src/ inside the function or block it names, and runs:

  * the exact historical source-shape assertions, by unittest id;
  * the behaviour test that replaces each of them
    (tests/test_ip_paid_expansion_behaviour.py for the forced update,
    tests/test_ip_login_group_behaviour.py for the login level floor);
  * for edits to the pure login policy header, tests/f14_login_preserve_policy.cpp.

Every edit must match exactly once inside its scope, or the script stops.
Nothing in this checkout is modified; the worktree is removed afterwards.
No server, database, configuration or network is touched.

Run: python3 -B tests/ip_forced_update_level_floor_controls.py [--quick]
     python3 -B tests/ip_forced_update_level_floor_controls.py --categorise F-x
  --quick       build behaviour tests with g++ only (default: every compiler
                the behaviour modules find, C++17 and C++20, all variants).
  --categorise  apply one control and list every failing behaviour check,
                grouped by message, from an uncapped copy of the harness.
"""
from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CORE = "src/IndividualProgression.cpp"
PLAYER = "src/IndividualProgressionPlayer.cpp"
POLICY = "src/IndividualProgressionF14LoginPolicy.h"
PARENT_20 = "5fe0f9105d55d249aa55a25510d3fa23e3d84148"
FORCE_SIG = "void IndividualProgression::ForceUpdateProgressionState(Player* player, ProgressionState newState)"
LOGIN_SIG = "    void OnPlayerLogin(Player* player) override"

# Exact historical assertions in scope (unchanged files, run by id).
OLD_FORCE = {
    "F1": "test_ip_paid_expansion_source.AccessWiring.test_force_update_is_unchanged",
}
OLD_LEVEL = {
    "L1": "test_ip_f19_login_floor_source.Wiring.test_original_level_write_unchanged",
    "L2": "test_ip_f19_login_floor_source.Wiring.test_policy_mirrors_original_level_write",
    "L3": "test_ip_combined_c3_f14_partial_login.GuardConditions.test_original_level_writes_unchanged_when_not_preserving",
    "L4": "test_ip_combined_c3_f14_partial_login.GuardConditions.test_guard_never_writes_a_stage",
    "L5": "test_ip_combined_c3_f14_partial_login.SyntheticMatrix.test_off_baseline_identical_to_parent_behaviour",
}
BEHAVIOUR_FORCE = "test_ip_paid_expansion_behaviour"
BEHAVIOUR_LEVEL = "test_ip_login_group_behaviour"


def balanced_block(src: str, anchor: str) -> tuple[int, int]:
    assert src.count(anchor) == 1, f"anchor not unique: {anchor!r}"
    i = src.index(anchor)
    depth = 0
    for k in range(src.index("{", i), len(src)):
        depth += src[k] == "{"
        depth -= src[k] == "}"
        if depth == 0:
            return i, k + 1
    raise AssertionError(f"unbalanced block after {anchor!r}")


def scoped_replace(scope: str | None):
    """Replace ``old`` with ``new`` exactly once, inside ``scope``'s block if given."""
    def apply(text: str, old: str, new: str) -> str:
        start, end = balanced_block(text, scope) if scope else (0, len(text))
        part = text[start:end]
        assert part.count(old) == 1, f"edit target must occur once in scope: {old!r}"
        return text[:start] + part.replace(old, new) + text[end:]
    return apply


IN_FORCE = scoped_replace(FORCE_SIG)
IN_LOGIN = scoped_replace(LOGIN_SIG)
WHOLE = scoped_replace(None)


def restore_parent_force_body(worktree: Path) -> None:
    """Historical restore: the forced update exactly as on PR 20's head."""
    path = worktree / CORE
    text = path.read_text()
    parent = git(worktree, "show", f"{PARENT_20}:{CORE}")
    ps, pe = balanced_block(parent, FORCE_SIG)
    s, e = balanced_block(text, FORCE_SIG)
    path.write_text(text[:s] + parent[ps:pe] + text[e:])


LEVEL_WRITE = (
    "                if (player->GetLevel() <= 60)\n"
    "                    sIndividualProgression->ForceUpdateProgressionState(player, static_cast<ProgressionState>(0));\n"
    "                else if ((player->GetLevel() > 60) && (player->GetLevel() <= 70))\n"
    "                    sIndividualProgression->ForceUpdateProgressionState(player, static_cast<ProgressionState>(8));\n"
    "                else\n"
    "                    sIndividualProgression->ForceUpdateProgressionState(player, static_cast<ProgressionState>(13));\n")
WRITE_GUARD = "            if (!preserveVerifiedRandomBotStage && !appliedVerifiedRandomBotTbcFloor)\n"

# (id, group, description, kind, edits); kind: gameplay (should be caught),
# restore (historical text put back), neutral (same behaviour, new text).
# Each edit is (path, scoped replace, old, new) or a callable(worktree).
CONTROLS = [
    ("F-a", "force", "not-in-world guard removed", "gameplay",
     [(CORE, IN_FORCE, "    if (!player || !player->IsInWorld())\n        return;\n", "    if (!player)\n        return;\n")]),
    ("F-b", "force", "removal loop skips stage 18", "gameplay",
     [(CORE, IN_FORCE, "i <= PROGRESSION_WOTLK_TIER_5; ++i)", "i < PROGRESSION_WOTLK_TIER_5; ++i)")]),
    ("F-c", "force", "higher markers never removed", "gameplay",
     [(CORE, IN_FORCE, "            player->RemoveRewardedQuest(PROGRESSION_QUEST);\n", "            (void)PROGRESSION_QUEST;\n")]),
    ("F-d", "force", "reward loop stops one stage short", "gameplay",
     [(CORE, IN_FORCE, "i <= newState; ++i)", "i < newState; ++i)")]),
    ("F-e", "force", "attunements not granted", "gameplay",
     [(CORE, IN_FORCE, "    sIndividualProgression->GrantAttunements(player, newState);\n", "")]),
    ("F-f", "force", "gated by the paid-expansion grant rule", "gameplay",
     [(CORE, IN_FORCE, "    if (!newState && newState != 0)\n        return;\n",
       "    if (!sIndividualProgression->IsAutomaticGrantAllowed(player, newState))\n        return;\n")]),
    ("F-g", "force", "clamped to ProgressionLimit", "gameplay",
     [(CORE, IN_FORCE, "    if (!newState && newState != 0)\n        return;\n",
       "    if (progressionLimit && newState > progressionLimit)\n        newState = ProgressionState(progressionLimit);\n")]),
    ("F-h", "force", "F14 stage floor ignores its default-OFF option", "gameplay",
     [(CORE, WHOLE, "if (!enabled || !f14ProtectVerifiedRandomBotStageFloor || !player || !player->IsInWorld())",
       "if (!enabled || !player || !player->IsInWorld())")]),
    ("F-x", "force", "historical restore: PR 20 forced-update body (drops reviewed F14 floor)", "restore",
     [restore_parent_force_body]),
    ("F-n", "force", "neutral rewrite: const quest id in removal loop", "neutral",
     [(CORE, IN_FORCE,
       "        uint32 PROGRESSION_QUEST = 66000 + i;\n        if (player->GetQuestStatus(PROGRESSION_QUEST) == QUEST_STATUS_REWARDED)",
       "        uint32 const PROGRESSION_QUEST = 66000u + i;\n        if (player->GetQuestStatus(PROGRESSION_QUEST) == QUEST_STATUS_REWARDED)")]),

    ("L-a", "level", "level 60 written as TBC (<= 60 became < 60)", "gameplay",
     [(PLAYER, IN_LOGIN, "                if (player->GetLevel() <= 60)\n", "                if (player->GetLevel() < 60)\n")]),
    ("L-b", "level", "61-70 band ends at 69", "gameplay",
     [(PLAYER, IN_LOGIN, "(player->GetLevel() <= 70))", "(player->GetLevel() <= 69))")]),
    ("L-c", "level", "61-70 band written as stage 7", "gameplay",
     [(PLAYER, IN_LOGIN, "static_cast<ProgressionState>(8));\n                else\n",
       "static_cast<ProgressionState>(7));\n                else\n")]),
    ("L-d", "level", "71+ written as stage 12", "gameplay",
     [(PLAYER, IN_LOGIN, "static_cast<ProgressionState>(13));\n            }\n",
       "static_cast<ProgressionState>(12));\n            }\n")]),
    ("L-e", "level", "level write ignores the preserve decision", "gameplay",
     [(PLAYER, IN_LOGIN, WRITE_GUARD,
       "            (void)preserveVerifiedRandomBotStage;\n            if (!appliedVerifiedRandomBotTbcFloor)\n")]),
    ("L-f", "level", "level write only when preserving (inverted)", "gameplay",
     [(PLAYER, IN_LOGIN, WRITE_GUARD,
       "            if (preserveVerifiedRandomBotStage && !appliedVerifiedRandomBotTbcFloor)\n")]),
    ("L-g", "level", "preserve guard writes the saved stage itself", "gameplay",
     [(PLAYER, IN_LOGIN,
       "                uint8 const savedStage = sIndividualProgression->GetPlayerProgressionFromQuests(player);\n"
       "                // F19:",
       "                uint8 const savedStage = sIndividualProgression->GetPlayerProgressionFromQuests(player);\n"
       "                sIndividualProgression->ForceUpdateProgressionState(player, static_cast<ProgressionState>(savedStage));\n"
       "                // F19:")]),
    ("L-h", "level", "header LevelStage 61-70 band ends at 69", "gameplay",
     [(POLICY, WHOLE, "        if (level <= 70)\n            return 8;\n", "        if (level <= 69)\n            return 8;\n")]),
    ("L-i", "level", "coherent double edit: header and login write both end the band at 69", "gameplay",
     [(POLICY, WHOLE, "        if (level <= 70)\n            return 8;\n", "        if (level <= 69)\n            return 8;\n"),
      (PLAYER, IN_LOGIN, "(player->GetLevel() <= 70))", "(player->GetLevel() <= 69))")]),
    ("L-x", "level", "historical restore: pre-TBC-floor write guard text", "restore",
     [(PLAYER, IN_LOGIN, WRITE_GUARD,
       "            (void)appliedVerifiedRandomBotTbcFloor;\n            if (!preserveVerifiedRandomBotStage)\n")]),
    ("L-n", "level", "neutral rewrite: write LevelStage(level) through the policy header", "neutral",
     [(PLAYER, IN_LOGIN, LEVEL_WRITE,
       "                sIndividualProgression->ForceUpdateProgressionState(\n"
       "                    player, static_cast<ProgressionState>(IndividualProgressionF14LoginPolicy::LevelStage(player->GetLevel())));\n")]),
]

BOOTSTRAP = r"""
import importlib.util, sys, unittest
path, quick = sys.argv[1], sys.argv[2] == "1"
spec = importlib.util.spec_from_file_location("behaviour_under_test", path)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
if quick:
    module.compilers = lambda: ["g++"]
result = unittest.TextTestRunner(verbosity=0).run(unittest.defaultTestLoader.loadTestsFromModule(module))
sys.exit(0 if result.wasSuccessful() else 1)
"""


def git(cwd: Path, *args: str) -> str:
    return subprocess.run(["git", "-C", str(cwd), *args], capture_output=True, text=True, check=True).stdout


def run_old(worktree: Path, test_id: str) -> str:
    r = subprocess.run([sys.executable, "-B", "-m", "unittest", test_id], cwd=worktree / "tests",
                       capture_output=True, text=True)
    if r.returncode == 0:
        return "PASS"
    if "ImportError" in r.stderr or "Failed to import" in r.stderr or "AssertionError: F14 start" in r.stderr:
        return "IMPORT-ERROR"
    return "FAIL"


def run_behaviour(worktree: Path, module: str, quick: bool) -> str:
    r = subprocess.run([sys.executable, "-B", "-c", BOOTSTRAP, str(worktree / "tests" / f"{module}.py"),
                        "1" if quick else "0"], cwd=worktree, capture_output=True, text=True)
    if r.returncode == 0:
        return "PASS"
    why = "build" if "error:" in r.stderr and "checks=" not in r.stderr else "checks"
    return f"FAIL({why})"


def run_policy(worktree: Path) -> str:
    out = Path(tempfile.mkdtemp(prefix="f19-policy-"))
    try:
        for cxx in ("g++",):
            built = subprocess.run([cxx, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-pedantic",
                                    str(worktree / "tests/f14_login_preserve_policy.cpp"), "-o", str(out / "p")],
                                   capture_output=True, text=True)
            if built.returncode:
                return "FAIL(build)"
            if subprocess.run([str(out / "p")], capture_output=True).returncode:
                return "FAIL(checks)"
        return "PASS"
    finally:
        shutil.rmtree(out)


def apply(worktree: Path, edits) -> None:
    for edit in edits:
        if callable(edit):
            edit(worktree)
            continue
        path, replace, old, new = edit
        target = worktree / path
        target.write_text(replace(target.read_text(), old, new))


CATEGORISE = r"""
import collections, importlib.util, re, subprocess, sys
from pathlib import Path
path, harness_name, cls_name = sys.argv[1], sys.argv[2], sys.argv[3]
spec = importlib.util.spec_from_file_location("behaviour_under_test", path)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
cls = getattr(module, cls_name)
cls.setUpClass()
tmp = cls.temporary
harness = tmp / "uncapped.cpp"
text = module.HARNESS.read_text()
uncapped, count = re.subn(r"if \(failures <= \d+\)", "if (true)", text)
assert count == 1, "failure print cap not found exactly once"
harness.write_text(uncapped)
defines = list(getattr(module, "VARIANTS", {"": []}).values())[0]
subprocess.run(["g++", "-std=c++17", "-O1", *defines, "-I", str(tmp), "-I", str(Path(path).parents[1] / "src"),
                "-I", str(module.HARNESS.parent), str(harness), "-o", str(tmp / "x")], check=True)
ran = subprocess.run([str(tmp / "x")], capture_output=True, text=True)
lines = [l[6:] for l in ran.stderr.splitlines() if l.startswith("FAIL: ")]
stems = collections.Counter(re.split(r"human|blood elf|death knight|bot or excluded| guid=| race=| floor=", l)[0].strip()
                            for l in lines)
print(ran.stderr.splitlines()[-1])
for stem, n in stems.most_common():
    print(f"{n:7}  {stem}")
"""


def categorise(worktree: Path, cid: str) -> None:
    matches = [c for c in CONTROLS if c[0] == cid]
    assert matches, f"unknown control {cid}"
    _, group, desc, _, edits = matches[0]
    apply(worktree, edits)
    module, cls = ((BEHAVIOUR_FORCE, "PaidExpansionBehaviour") if group == "force"
                   else (BEHAVIOUR_LEVEL, "LoginAndGroupBehaviour"))
    print(f"{cid}: {desc}; {module}, first variant")
    subprocess.run([sys.executable, "-B", "-c", CATEGORISE, str(worktree / "tests" / f"{module}.py"), module, cls],
                   cwd=worktree, check=True)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--quick", action="store_true")
    parser.add_argument("--categorise", metavar="CONTROL",
                        help="list every failing behaviour check of one control, grouped by message (g++, C++17)")
    args = parser.parse_args()
    head = git(ROOT, "rev-parse", "HEAD").strip()
    worktree = Path(tempfile.mkdtemp(prefix="ip-fu-lf-controls-")) / "tree"
    git(ROOT, "worktree", "add", "--detach", "--quiet", str(worktree), head)
    if args.categorise:
        try:
            categorise(worktree, args.categorise)
        finally:
            git(ROOT, "worktree", "remove", "--force", str(worktree))
            shutil.rmtree(worktree.parent, ignore_errors=True)
        return 0
    print(f"HEAD {head}; compilers: {'g++ only' if args.quick else 'all found by the behaviour modules'}")
    rows = []
    try:
        for cid, group, desc, kind, edits in [("base", "both", "unmodified HEAD", "baseline", [])] + CONTROLS:
            git(worktree, "checkout", "--quiet", "--", "src")
            apply(worktree, edits)
            groups = ("force", "level") if group == "both" else (group,)
            cells = []
            for g in groups:
                old = OLD_FORCE if g == "force" else OLD_LEVEL
                cells += [f"{k}={run_old(worktree, v)}" for k, v in old.items()]
                module = BEHAVIOUR_FORCE if g == "force" else BEHAVIOUR_LEVEL
                cells.append(f"{module}={run_behaviour(worktree, module, args.quick)}")
                if g == "level":
                    cells.append(f"f14_login_preserve_policy.cpp={run_policy(worktree)}")
            row = f"{cid:5} {kind:9} {desc} | " + " ".join(cells)
            rows.append(row)
            print(row, flush=True)
        git(worktree, "checkout", "--quiet", "--", "src")
        assert git(worktree, "status", "--porcelain").strip() == "", "worktree not restored"
    finally:
        git(ROOT, "worktree", "remove", "--force", str(worktree))
        shutil.rmtree(worktree.parent, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
