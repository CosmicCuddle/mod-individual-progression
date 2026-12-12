"""Replay unchanged historical source guards on their exact reviewed commits.

Not a test module (not test_*.py). Each historical file below asserts facts
about the tree at its own review (exact path sets, byte-identical parents,
"still unwired" code). Later merged work legitimately changed that tree, so the
files fail when run against the current checkout. They are never edited,
skipped or waived; instead this helper runs each one, as it is, inside a
detached worktree of the exact commit where the whole file passes.

For every file it first proves that the module being replayed is the current
file: its blob at the pinned commit must equal its blob at HEAD, and the pin
must be an ancestor of HEAD. Any skip is reported explicitly (stdout, a GitHub
warning annotation and the job summary); any failure fails the run.

Usage: python3 tests/ip_historical_guard_replay.py <test_file.py> [...]
       python3 tests/ip_historical_guard_replay.py --list
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# Exact commit where each unchanged file passes in full (CosmicCuddle/
# Naxxramas-Server-Coordination#80, Part 64). Every pin is on stable master.
PINS = {
    "test_f14_social_isolation_source.py": "2f8398889fdadac7db628506f3d13c814a33747b",
    "test_ip142_e1_pure_composition_source.py": "0392fc48c0a6d93299723f0881ddabd149eed001",
    "test_ip_combined_c3_f14_partial_login.py": "0dae9d256f3f0f6a57812c8da5c6d9daafdb0232",
    "test_ip_f14_combined_pure_protocol_source.py": "d8aa20cb4f59df7caceab7842247f38d003867d5",
    "test_ip_f14_core6_positive_rndbot_adapter_source.py": "f259c8593f7a8ac5521bee343c40d5a2a35fd76b",
    "test_ip_f14_core_active_quest_veto_source.py": "fa7aba46c1a267698527912a246d69771377edaf",
    "test_ip_f14_core_group_aura_veto_source.py": "5800d2e8b0a654cf4aab46cfda4b46fc445e2f16",
    "test_ip_f14_core_quest_loot_veto_source.py": "8bb664c290a76ff2a0778b8bdf31f9d8afe3b030",
    "test_ip_f14_guid_send_attempt_evidence_source.py": "f98563fb973373e29afe6f1a5e34aebba7d09551",
    "test_ip_f14_human_viewer_session_epoch_source.py": "7bae42899730f89a0dba0ff13bf8f5a0cbb39b51",
    "test_ip_f14_lifecycle_source.py": "1f852bc8fb6e4ac727a995ee23bec4b25f9c4daf",
    "test_ip_f14_preunlink_source_attribution.py": "03f8caed77acede8d4ca69dfbee8baa135b23392",
    "test_ip_f14_real_core_guid_observer_source.py": "3c273c8060eb9f1f90c01f76669b9bec0d1d8935",
    "test_ip_f14_source_decision_creature_snapshot.py": "9a05466112807fba9335b95152a4daaed7fc31d4",
    "test_ip_f14_viewer_rights_gate_source.py": "a37d69d283b77b74ebc689beba1a2d4a8f1f1376",
    "test_ip_f14_viewer_suppression_attribution.py": "fa78130c415cc1753153dc0693cb95e336038fc1",
    "test_ip_f19_login_floor_source.py": "0dae9d256f3f0f6a57812c8da5c6d9daafdb0232",
    "test_ip_grim_20261104_source_preservation.py": "7562a526ff3f20a38876e0a4f916593fee773c37",
    "test_ip_paid_expansion_source.py": "26d5b7a1de30ad92a595aaf251fc14754cf54f32",
}

# Commits some replayed files read that are not reachable from master, so a
# fresh full clone may lack them (the existing historical workflows fetch them too).
EXTRA_OBJECTS = (
    "5fe0f9105d55d249aa55a25510d3fa23e3d84148",
    "c44c3320406670cdc8f25c963ebba13e9cf24b71",
    "a18397bbb0c7054052030a83ac30b699ac382d38",
    "76033c17f7179b6ff999f0296551d16574e6dcb9",
)


def git(*args, check=True):
    return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, check=check)


def annotate(kind, title, message):
    if os.environ.get("GITHUB_ACTIONS"):
        print(f"::{kind} title={title}::{message}")
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as fh:
            fh.write(f"- **{title}**: {message}\n")


def ensure_objects():
    for sha in EXTRA_OBJECTS:
        if git("cat-file", "-e", f"{sha}^{{commit}}", check=False).returncode != 0:
            fetched = git("fetch", "--no-tags", "--quiet", "origin", sha, check=False)
            if fetched.returncode != 0:
                print(f"note: could not fetch {sha}: {fetched.stderr.strip()}")


def replay(name):
    if name not in PINS:
        print(f"FAIL {name}: no reviewed pin; refusing to guess a commit")
        return False
    pin = PINS[name]
    rel = f"tests/{name}"
    if git("merge-base", "--is-ancestor", pin, "HEAD", check=False).returncode != 0:
        print(f"FAIL {name}: pin {pin} is not an ancestor of HEAD")
        return False
    old = git("rev-parse", f"{pin}:{rel}", check=False).stdout.strip()
    new = git("rev-parse", f"HEAD:{rel}", check=False).stdout.strip()
    if not old or old != new:
        print(f"FAIL {name}: module differs between {pin[:12]} ({old or 'absent'}) and HEAD ({new or 'absent'}); "
              "the replay only runs the unchanged current file")
        return False
    with tempfile.TemporaryDirectory() as tmp:
        tree = Path(tmp) / "reviewed"
        git("worktree", "add", "--quiet", "--detach", str(tree), pin)
        try:
            run = subprocess.run([sys.executable, "-B", "-m", "unittest", "discover", "-s", "tests", "-p", name, "-v"],
                                 cwd=tree, capture_output=True, text=True, timeout=1800)
        finally:
            git("worktree", "remove", "--force", str(tree), check=False)
    output = run.stdout + run.stderr
    print(output)
    ran = re.search(r"^Ran (\d+) tests?", output, re.M)
    ran = int(ran.group(1)) if ran else 0
    skipped = re.findall(r"^(test\w+) \(([\w.]+)\) \.\.\. skipped '(.*)'$", output, re.M)
    ok = run.returncode == 0 and ran > 0
    print(f"REPLAY {name} @ {pin[:12]} (blob {new[:12]} = HEAD): {'OK' if ok else 'FAILED'}, ran {ran}, skipped {len(skipped)}")
    for test, where, reason in skipped:
        annotate("warning", "Historical replay skip", f"{name} {where}.{test} skipped at {pin[:12]}: {reason}")
    if not ok:
        annotate("error", "Historical replay failure", f"{name} failed at its reviewed commit {pin[:12]}")
    return ok


def main(argv):
    if argv == ["--list"]:
        for name, pin in sorted(PINS.items()):
            print(f"{name} {pin}")
        return 0
    if not argv:
        print(__doc__)
        return 2
    ensure_objects()
    results = [replay(name) for name in argv]
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
