"""Behaviour tests for the paid-expansion layer in ordinary gameplay.

Covers the default-OFF flag, forced progression updates, group invitation and acceptance, and
bot progression sync. The real functions are extracted from the current source and compiled
into tests/ip_paid_expansion_behaviour_harness.cpp with stand-ins for Player, Group, account
checks, quest templates, attunement grants and the character database. Expected results come
from a model written from the configuration comments, not from the code under test.

These tests do not pin commits, blobs or file lists. See docs/PAID_EXPANSION_BEHAVIOUR_TESTS.md
for what they cover, and for the provenance of the older source-history checks in
tests/test_ip_paid_expansion_source.py, which are left unchanged.

Run: python3 -B -m unittest discover -s tests -p 'test_ip_paid_expansion_behaviour.py'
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

CORE_FUNCTIONS = (
    "uint8 IndividualProgression::GetPlayerProgressionFromQuests(Player* player) const",
    "bool IndividualProgression::hasPassedProgression(Player* player, ProgressionState state) const",
    "bool IndividualProgression::isBeforeProgression(Player* player, ProgressionState state)",
    "void IndividualProgression::UpdateProgressionState(Player* player, ProgressionState newState) const",
    "void IndividualProgression::ForceUpdateProgressionState(Player* player, ProgressionState newState)",
    "bool IndividualProgression::isNormalAccount(Player* player)",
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
    "uint8 IndividualProgression::GetAccountEffectiveProgression(uint32 accountId)",
)

PLAYER_HOOKS = (
    "bool OnPlayerCanGroupInvite(Player* player, std::string& membername) override",
    "bool OnPlayerCanGroupAccept(Player* player, Group* group) override",
    "void OnAddMember(Group* group, ObjectGuid guid) override",
)


def balanced(text: str, signature: str) -> str:
    """Text from ``signature`` through the brace that closes its body. Exactly one match."""
    assert text.count(signature) == 1, f"expected one definition of {signature!r}, found {text.count(signature)}"
    start = text.index(signature)
    brace = text.index("{", start)
    depth = 0
    for i in range(brace, len(text)):
        depth += text[i] == "{"
        depth -= text[i] == "}"
        if depth == 0:
            return text[start:i + 1]
    raise AssertionError(f"unbalanced body for {signature!r}")


def extract(workdir: Path) -> None:
    header = (SRC / "IndividualProgression.h").read_text()
    core = (SRC / "IndividualProgression.cpp").read_text()
    expansion = (SRC / "IndividualProgressionExpansion.cpp").read_text()
    player = (SRC / "IndividualProgressionPlayer.cpp").read_text()

    enum = balanced(header, "enum ProgressionState : uint8") + ";\n"
    (workdir / "progression_state.inc").write_text(enum)

    (workdir / "core_functions.inc").write_text(
        "\n\n".join(balanced(core, sig) for sig in CORE_FUNCTIONS) + "\n")

    alias = "namespace ReceiptPolicy = IndividualProgressionReceiptPolicy;"
    using = "using namespace IndividualProgressionExpansionPolicy;"
    assert expansion.count(alias) == 1 and expansion.count(using) == 1
    anonymous = balanced(expansion, "namespace\n{")
    parts = [using, alias, anonymous] + [balanced(expansion, sig) for sig in EXPANSION_FUNCTIONS]
    (workdir / "expansion_functions.inc").write_text("\n\n".join(parts) + "\n")

    hooks = [balanced(player, sig).replace(sig, sig[: -len(" override")], 1) for sig in PLAYER_HOOKS]
    (workdir / "group_hooks.inc").write_text("\n\n".join(hooks) + "\n")


def compilers():
    found = []
    for name in ("g++", "clang++"):
        path = shutil.which(name)
        if path:
            for std in ("c++17", "c++20"):
                found.append((name, path, std))
    return found


class PaidExpansionBehaviour(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.workdir = Path(cls.tmp.name)
        extract(cls.workdir)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_extraction_found_every_function(self):
        core = (self.workdir / "core_functions.inc").read_text()
        for sig in CORE_FUNCTIONS:
            self.assertIn(sig, core)
        expansion = (self.workdir / "expansion_functions.inc").read_text()
        for sig in EXPANSION_FUNCTIONS:
            self.assertIn(sig, expansion)
        hooks = (self.workdir / "group_hooks.inc").read_text()
        self.assertNotIn(" override", hooks.split("{", 1)[0])
        self.assertEqual(hooks.count("bool OnPlayerCanGroup"), 2)

    def test_harness_passes_with_every_available_compiler(self):
        available = compilers()
        self.assertTrue(available, "no C++ compiler found")
        for name, path, std in available:
            with self.subTest(compiler=name, std=std):
                binary = self.workdir / f"harness-{name}-{std}"
                cmd = [path, f"-std={std}", "-O1", "-Wall", "-Wextra", "-Werror",
                       "-Wno-unused-function", "-Wno-unused-parameter", "-Wno-unused-const-variable",
                       "-Wno-unused-variable", "-Wno-unknown-warning-option",
                       f"-I{self.workdir}", f"-I{SRC}", str(HARNESS), "-o", str(binary)]
                build = subprocess.run(cmd, capture_output=True, text=True)
                self.assertEqual(build.returncode, 0, build.stderr[-4000:])
                run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=600)
                self.assertEqual(run.returncode, 0, run.stdout + run.stderr[-4000:])
                match = re.search(r"checks=(\d+) failures=(\d+)", run.stdout)
                self.assertIsNotNone(match, run.stdout)
                self.assertEqual(match.group(2), "0")
                self.assertGreater(int(match.group(1)), 1_000_000)
                if os.environ.get("IP_BEHAVIOUR_VERBOSE"):
                    print(f"{name} {std}: {run.stdout.strip()}")


if __name__ == "__main__":
    unittest.main()
