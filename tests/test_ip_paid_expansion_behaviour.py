"""Behaviour regression for the paid expansion gate, forced updates, grouping and bot sync.

Tests by behaviour the gameplay rules that the stale source-text assertions in
tests/test_ip_paid_expansion_source.py pinned by text: the flag OFF leaves
progression unchanged, forced updates are not gated, and group invite/accept and
bot sync compare effective stages but write raw ones. The old assertions are left
in place; docs/IP_PAID_EXPANSION_BEHAVIOUR_TESTS.md records, separately, which of
the six failures each case covers and which are provenance pins only.

The real code is extracted and compiled into
tests/ip_paid_expansion_behaviour_harness.cpp with the real policy headers:
- src/IndividualProgression.cpp: GetPlayerProgressionFromQuests,
  hasPassedProgression, isBeforeProgression, UpdateProgressionState,
  ForceUpdateProgressionState, BlocksF14VerifiedStageFloorDowngrade,
  ShouldSkipF14VerifiedRandomBotGroupDowngrade and SyncBotsProgressionToLeader;
- src/IndividualProgressionExpansion.cpp: the purchase bit constants,
  IsPaidExpansionActive, GetConfiguredStartStage, GetExpansionFacts,
  GetEffectiveProgression, IsAutomaticGrantAllowed and HasExpansionEntitlement;
- src/IndividualProgressionPlayer.cpp: OnPlayerCanGroupInvite and
  OnPlayerCanGroupAccept;
- src/IndividualProgression.h: the ProgressionState enum.

Player, Group, quest templates, account checks, GrantAttunements and the
login-verified identity lookup are stand-ins. Expected results are written from
the conf comments and docs/IP_PAID_EXPANSION_ENTITLEMENT_2026-11-01.md, not from
the policy headers. Flags stay default OFF in conf; the harness sets them per
case. No server, DB or config is touched.
"""

import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"
HARNESS = ROOT / "tests" / "ip_paid_expansion_behaviour_harness.cpp"


def unique_index(src, anchor, start=0):
    first = src.index(anchor, start)
    assert src.find(anchor, first + 1) < 0, f"anchor not unique: {anchor!r}"
    return first


def balanced_block(src, anchor):
    i = unique_index(src, anchor)
    j = src.index("{", i)
    depth = 0
    for k in range(j, len(src)):
        depth += src[k] == "{"
        depth -= src[k] == "}"
        if depth == 0:
            return src[i:k + 1]
    raise AssertionError(f"unbalanced block after {anchor!r}")


CORE_FUNCTIONS = (
    "uint8 IndividualProgression::GetPlayerProgressionFromQuests(Player* player) const",
    "bool IndividualProgression::hasPassedProgression(Player* player, ProgressionState state) const",
    "bool IndividualProgression::isBeforeProgression(Player* player, ProgressionState state)",
    "void IndividualProgression::UpdateProgressionState(Player* player, ProgressionState newState) const",
    "void IndividualProgression::ForceUpdateProgressionState(Player* player, ProgressionState newState)",
    "bool IndividualProgression::BlocksF14VerifiedStageFloorDowngrade(Player* player, uint8 requestedStage)",
    "bool IndividualProgression::ShouldSkipF14VerifiedRandomBotGroupDowngrade(Player* player, uint8 targetStage)",
    "void IndividualProgression::SyncBotsProgressionToLeader(Group* group)",
)

EXPANSION_FUNCTIONS = (
    "bool IndividualProgression::IsPaidExpansionActive() const",
    "uint8 IndividualProgression::GetConfiguredStartStage(Player* player) const",
    "CharacterFacts IndividualProgression::GetExpansionFacts(Player* player)",
    "uint8 IndividualProgression::GetEffectiveProgression(Player* player)",
    "bool IndividualProgression::IsAutomaticGrantAllowed(Player* player, uint8 targetStage)",
    "bool IndividualProgression::HasExpansionEntitlement(Player* player, Era era)",
)

PLAYER_HOOKS = (
    "    bool OnPlayerCanGroupInvite(Player* player, std::string& membername) override",
    "    bool OnPlayerCanGroupAccept(Player* player, Group* group) override",
)


def progression_enum(header):
    block = balanced_block(header, "enum ProgressionState : uint8")
    return block + ";\n"


def expansion_source(src):
    parts = []
    for name in ("PaidExpansionBitTbc", "PaidExpansionBitWrath"):
        lines = re.findall(rf"^\s*constexpr uint8 {name} = 0x[0-9A-Fa-f]+;$", src, re.M)
        assert len(lines) == 1, name
        parts.append(lines[0].strip() + "\n")
    parts.extend(balanced_block(src, anchor) + "\n" for anchor in EXPANSION_FUNCTIONS)
    return "".join(parts)


def core_source(src):
    return "".join(balanced_block(src, anchor) + "\n" for anchor in CORE_FUNCTIONS)


def player_hooks(src):
    return "".join(balanced_block(src, anchor).replace(") override", ")", 1) + "\n" for anchor in PLAYER_HOOKS)


def compilers():
    found = [name for name in (os.environ.get("CXX"), "g++", "clang++") if name and shutil.which(name)]
    return list(dict.fromkeys(found))


class PaidExpansionBehaviour(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = Path(tempfile.mkdtemp(prefix="ip-paid-behaviour-"))
        (cls.temporary / "progression_enum.inc").write_text(
            progression_enum((SRC / "IndividualProgression.h").read_text()))
        (cls.temporary / "expansion.inc").write_text(
            expansion_source((SRC / "IndividualProgressionExpansion.cpp").read_text()))
        (cls.temporary / "core.inc").write_text(core_source((SRC / "IndividualProgression.cpp").read_text()))
        (cls.temporary / "player_hooks.inc").write_text(
            player_hooks((SRC / "IndividualProgressionPlayer.cpp").read_text()))

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.temporary)

    def test_builds(self):
        self.assertTrue(compilers(), "no C++ compiler")
        for compiler in compilers():
            for standard in ("c++17", "c++20"):
                with self.subTest(compiler=compiler, standard=standard):
                    executable = self.temporary / f"{Path(compiler).name}-{standard}"
                    built = subprocess.run(
                        [compiler, f"-std={standard}", "-O1", "-Wall", "-Wextra", "-Werror", "-pedantic",
                         "-I", str(self.temporary), "-I", str(SRC), str(HARNESS), "-o", str(executable)],
                        capture_output=True, text=True)
                    self.assertEqual(built.returncode, 0, built.stderr)
                    ran = subprocess.run([str(executable)], capture_output=True, text=True)
                    self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                    self.assertRegex(ran.stderr, r"checks=\d+ failures=0")


if __name__ == "__main__":
    unittest.main()
