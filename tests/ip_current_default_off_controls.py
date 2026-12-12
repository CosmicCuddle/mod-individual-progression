"""Regression controls for tests/test_ip_current_default_off_contracts.py (U2).

Manual script, not part of the suite (not test_*.py). Each control copies src/,
conf/ and include.sh into a temporary root, applies one edit, and runs the
contracts against it through IP_DEFAULT_OFF_CONTRACT_ROOT. A "caught" control
must make the contracts fail; a "neutral" control (a rewrite that keeps every
default-OFF property) must leave them passing. The repository is never modified.

Usage: python3 tests/ip_current_default_off_controls.py
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SUITE = "tests/test_ip_current_default_off_contracts.py"
LIFE = "src/IndividualProgressionF14LifecycleScript.cpp"
PLAYER = "src/IndividualProgressionPlayer.cpp"
CORE = "src/IndividualProgression.cpp"
HEADER = "src/IndividualProgression.h"
CONF = "conf/individualProgression.conf.dist"

TAGGED_IF = "#if defined(COSMIC_IP_F14_TAGGED_GUID_OBSERVER_EXPERIMENT) && COSMIC_IP_F14_TAGGED_GUID_OBSERVER_EXPERIMENT >= 1"
REGISTRATION = TAGGED_IF + """
    new IndividualProgressionF14HumanViewerEpochScript();
    new IndividualProgressionF14TaggedGuidObserverScript();
#endif"""
ATTACK_REGISTRATION = """#if defined(COSMIC_F14_ATTACK_EVENT_HOOK_VERSION) && COSMIC_F14_ATTACK_EVENT_HOOK_VERSION >= 1
    new IndividualProgressionF14LifecycleScript();"""
PLAYER_INCLUDES = '#include "IndividualProgressionF14LoginPolicy.h"\n'
REASONS = """        if ((f14SourceLease.publicationWasEnabled ||
             sIndividualProgression->f14ProtectVerifiedRandomBotGroupFloor ||
             sIndividualProgression->f14ExperimentalRndbotPlayerVisibility ||
             sIndividualProgression->f14ExperimentalAttackLifecycleRegistry ||
             sIndividualProgression->f14RandomBotSocialIsolation ||
             sIndividualProgression->f14ProtectVerifiedRandomBotStageFloor) &&"""
GATES = """            sIndividualProgression->isBotAccount(player) &&
            (player->getRace() == RACE_DRAENEI || player->getRace() == RACE_BLOODELF) &&
            player->GetSession() && player->GetSession()->IsHeadless())"""
SOCIAL_READ = """        sIndividualProgression->f14RandomBotSocialIsolation = sConfigMgr->GetOption<bool>(
            "IndividualProgression.F14.RandomBotSocialIsolation", false);"""
LEASE = """    F14ActorPublicationLoginLease lease;
#if defined(COSMIC_IP_F14_VERIFIED_ACTOR_PUBLICATION_EXPERIMENT)"""
PLAYER_TAIL = "    new IndividualProgressionF14ObserverScript();\n#endif\n}"

# (name, kind, [(file, old, new)]); old=None creates/overwrites the file with new.
CONTROLS = [
    ("registration moved before both guards", "caught",
     [(LIFE, ATTACK_REGISTRATION, "    new IndividualProgressionF14TaggedGuidObserverScript();\n" + ATTACK_REGISTRATION),
      (LIFE, "    new IndividualProgressionF14TaggedGuidObserverScript();\n#endif", "#endif")]),
    ("registration moved into the #else of the tagged guard", "caught",
     [(LIFE, REGISTRATION, TAGGED_IF + """
#else
    new IndividualProgressionF14HumanViewerEpochScript();
    new IndividualProgressionF14TaggedGuidObserverScript();
#endif""")]),
    ("tagged guard forced on with || 1", "caught",
     [(LIFE, TAGGED_IF + "\nnamespace", "#if defined(COSMIC_IP_F14_TAGGED_GUID_OBSERVER_EXPERIMENT) || 1\nnamespace")]),
    ("module defines the tagged guard macro", "caught",
     [(LIFE, "/*\n * CosmicCuddle IP F14", "#define COSMIC_IP_F14_TAGGED_GUID_OBSERVER_EXPERIMENT 1\n/*\n * CosmicCuddle IP F14")]),
    ("build file defines the attack hook macro", "caught",
     [("CMakeLists.txt", None, "add_definitions(-DCOSMIC_F14_ATTACK_EVENT_HOOK_VERSION=1)\n")]),
    ("unguarded include of the restore shards in Player.cpp", "caught",
     [(PLAYER, PLAYER_INCLUDES, PLAYER_INCLUDES + '#include "IndividualProgressionF14OwnedRestoreShards.h"\n')]),
    ("restore protocol included by an always-included header", "caught",
     [(HEADER, '#include "ScriptMgr.h"\n', '#include "ScriptMgr.h"\n#include "IndividualProgressionF14ViewerRestoreProtocol.h"\n')]),
    ("restore shards guarded only by a module-defined macro", "caught",
     [(PLAYER, "#endif\n\n// Hosted full-build QA", "#endif\n#if defined(COSMIC_IP_F14_PLAYERBOTS_AVAILABLE) && COSMIC_IP_F14_PLAYERBOTS_AVAILABLE >= 1\n#include \"IndividualProgressionF14OwnedRestoreShards.h\"\n#endif\n\n// Hosted full-build QA")]),
    ("seventh login reason added", "caught",
     [(PLAYER, REASONS, REASONS.replace("f14ProtectVerifiedRandomBotStageFloor) &&",
                                        "f14ProtectVerifiedRandomBotStageFloor ||\n             sIndividualProgression->f14ForceVerifiedRandomBotTbcFloorOnLogin) &&"))]),
    ("login reason removed", "caught",
     [(PLAYER, REASONS, REASONS.replace("             sIndividualProgression->f14RandomBotSocialIsolation ||\n", ""))]),
    ("headless gate dropped", "caught",
     [(PLAYER, GATES, GATES.replace(" && player->GetSession()->IsHeadless())", ")"))]),
    ("race gate OR-ed instead of AND-ed", "caught",
     [(PLAYER, GATES, GATES.replace("RACE_BLOODELF) &&", "RACE_BLOODELF) ||"))]),
    ("config reason defaults to true", "caught",
     [(CORE, SOCIAL_READ, SOCIAL_READ.replace('Isolation", false);', 'Isolation", true);'))]),
    ("config reason ships enabled", "caught",
     [(CONF, "IndividualProgression.F14.RandomBotSocialIsolation = 0", "IndividualProgression.F14.RandomBotSocialIsolation = 1")]),
    ("publication lease enabled outside its guard", "caught",
     [(CORE, LEASE, "    F14ActorPublicationLoginLease lease;\n    lease.publicationWasEnabled = true;\n#if defined(COSMIC_IP_F14_VERIFIED_ACTOR_PUBLICATION_EXPERIMENT)")]),
    ("publication lease field defaults to true", "caught",
     [(HEADER, "bool publicationWasEnabled = false;", "bool publicationWasEnabled = true;")]),
    # Neutral rewrites: every default-OFF property still holds.
    ("token named in a comment outside the guards", "neutral",
     [(PLAYER, PLAYER_TAIL, PLAYER_TAIL + "\n// OnF14CreatureSuppressionDecision and _sourceDecisionSnapshots stay in the guarded lifecycle file.\n")]),
    ("token named in a string literal outside the guards", "neutral",
     [(PLAYER, PLAYER_TAIL, PLAYER_TAIL + '\nstatic char const* const kF14Note = "IndividualProgressionF14TaggedGuidObserverScript";\n')]),
    ("login reasons reordered", "neutral",
     [(PLAYER, REASONS, """        if ((sIndividualProgression->f14ProtectVerifiedRandomBotStageFloor ||
             sIndividualProgression->f14RandomBotSocialIsolation ||
             f14SourceLease.publicationWasEnabled ||
             sIndividualProgression->f14ExperimentalAttackLifecycleRegistry ||
             sIndividualProgression->f14ExperimentalRndbotPlayerVisibility ||
             sIndividualProgression->f14ProtectVerifiedRandomBotGroupFloor) &&""")]),
    ("login condition reflowed onto fewer lines", "neutral",
     [(PLAYER, GATES, "            sIndividualProgression->isBotAccount(player) && (player->getRace() == RACE_DRAENEI || player->getRace() == RACE_BLOODELF) && player->GetSession() && player->GetSession()->IsHeadless())")]),
    ("restore protocol included only by an unused header", "neutral",
     [("src/IndividualProgressionF14UnusedControlHeader.h", None, '#pragma once\n#include "IndividualProgressionF14ViewerRestoreProtocol.h"\n')]),
]


def run_suite(root):
    env = dict(os.environ, IP_DEFAULT_OFF_CONTRACT_ROOT=str(root))
    r = subprocess.run([sys.executable, "-B", "-m", "unittest", "discover", "-s", str(ROOT / "tests"),
                        "-p", Path(SUITE).name], cwd=ROOT, env=env, capture_output=True, text=True, timeout=600)
    return r.returncode == 0, r.stdout + r.stderr


def main():
    clean_ok, out = run_suite(ROOT)
    if not clean_ok:
        print(out)
        print("FAIL: contracts do not pass on the unmodified tree")
        return 1
    unexpected = 0
    for name, kind, edits in CONTROLS:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            shutil.copytree(ROOT / "src", root / "src")
            shutil.copytree(ROOT / "conf", root / "conf")
            shutil.copy2(ROOT / "include.sh", root / "include.sh")
            for rel, old, new in edits:
                path = root / rel
                if old is None:
                    path.write_text(new, encoding="utf-8")
                    continue
                text = path.read_text(encoding="utf-8")
                if text.count(old) != 1:
                    print(f"SETUP ERROR [{name}]: anchor occurs {text.count(old)} times in {rel}")
                    return 2
                path.write_text(text.replace(old, new), encoding="utf-8")
            ok, out = run_suite(root)
            good = (not ok) if kind == "caught" else ok
            unexpected += not good
            caught_by = sorted(set(re.findall(r"^(?:FAIL|ERROR): (test_\w+)", out, re.M)))
            print(f"{'ok ' if good else 'BAD'} {kind:7} {name}: contracts {'pass' if ok else 'fail'}"
                  + (f" ({', '.join(caught_by)})" if caught_by else ""))
            if not good:
                print(out[-3000:])
    print(f"controls run={len(CONTROLS)} unexpected={unexpected}")
    return 1 if unexpected else 0


if __name__ == "__main__":
    sys.exit(main())
