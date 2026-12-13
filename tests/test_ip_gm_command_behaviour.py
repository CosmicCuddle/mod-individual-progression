"""Behaviour regression for the `.ip` GM commands (package G).

Runs the real handler bodies of src/cs_individualProgression.cpp instead of
pinning their text: CheckProgressionAchievements and the get, set, setbot,
setrep, tele and attune handlers, with the real
src/IndividualProgressionGmCommandAccessPolicy.h and
src/IndividualProgressionExpansionPolicy.h, and the real
GetPlayerProgressionFromQuests, isNormalAccount and isAttuned from
src/IndividualProgression.cpp.

They are compiled into tests/ip_gm_command_behaviour_harness.cpp. ChatHandler,
WorldSession, PlayerIdentifier, Player, Group, the module log, the account checks
and the IP side effects (forced stage write, phasing, adjustments, attunement,
account reputation and achievement removal, which reach the DB in Core) are
stand-ins that record what the handler asked for. The stage write itself and the
paid and F14 floor predicates are package #201's coverage; here they follow
their documented rules. Expected results come from
docs/IP_GM_SELF_AUDIT_CS01_2026-11-01.md (owner rule and manual acceptance
steps), docs/IP_GM_COMPOSED_REVIEW_2026-11-01.md, the register entries and the
conf comments, not from the extracted code. The command table is checked for the
owner rule (only `get` is SEC_PLAYER); `setrep`'s security level, `.ip tele` at
level 80, the silent hook refusal after `.ip tele` and `.ip setbot` on excluded
accounts are owner decisions pending and not asserted: see
docs/IP_RAID_ENTRY_GM_BEHAVIOUR_TESTS.md. No server, DB or config is touched.
"""

import re
import shutil
import tempfile
import unittest
from pathlib import Path

import test_ip_raid_entry_behaviour as shared

ROOT = shared.ROOT
HARNESS = Path(__file__).resolve().parent / "ip_gm_command_behaviour_harness.cpp"
COMMAND_CLASS = "class individualProgression_commandscript : public CommandScript"

HANDLERS = (
    "    static void CheckProgressionAchievements(Player* target, uint8 currentState, uint32 progressionLevel)",
    "    static bool HandleGetIndividualProgressionCommand(ChatHandler* handler, Optional<PlayerIdentifier> player)",
    "    static bool HandleSetIndividualProgressionCommand(ChatHandler* handler, Optional<PlayerIdentifier> player, uint32 progressionLevel)",
    "    static bool HandleSetBotIndividualProgressionCommand(ChatHandler* handler)",
    "    static bool HandleSetRepIndividualProgressionCommand(ChatHandler* handler)",
    "    static bool HandleTeleIndividualProgressionCommand(ChatHandler* handler, Optional<PlayerIdentifier> player, std::string location)",
    "    static bool HandleAttuneIndividualProgressionCommand(ChatHandler* handler, std::string location)",
)

IP_FUNCTIONS = (
    "uint8 IndividualProgression::GetPlayerProgressionFromQuests(Player* player) const",
    "bool IndividualProgression::isAttuned(Player* player)",
    "bool IndividualProgression::isNormalAccount(Player* player)",
)


def write_includes(root, out):
    header = (root / "src/IndividualProgression.h").read_text()
    (out / "enums.inc").write_text(
        shared.enum_block(header, "enum ProgressionState : uint8") + shared.enum_block(header, "enum DungeonKeys")
        + shared.enum_block(header, "enum ProgressionAchievements")
        + shared.enum_block((root / "src/naxx40Scripts/naxxramas_40.h").read_text(), "enum NX40AttunementQuests"))
    core = (root / "src/IndividualProgression.cpp").read_text()
    (out / "ip_functions.inc").write_text("".join(shared.balanced_block(core, a) + "\n" for a in IP_FUNCTIONS))
    commands = (root / "src/cs_individualProgression.cpp").read_text()
    (out / "commands.inc").write_text(
        "".join(shared.member_after(commands, COMMAND_CLASS, a) + "\n" for a in HANDLERS))


def command_rows(root):
    src = (root / "src/cs_individualProgression.cpp").read_text()
    table = shared.balanced_block(src, "        static ChatCommandTable ipTable =")
    return dict(re.findall(r'\{\s*"(\w+)",\s*\w+,\s*(SEC_\w+),\s*Console::\w+\s*\}', table))


class GmCommandBehaviour(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.out = Path(tempfile.mkdtemp(prefix="ip-gm-command-"))
        write_includes(ROOT, cls.out)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.out)

    def test_only_get_is_a_player_command(self):
        # Owner rule: any player may read their own progression; the other commands stay GM-only.
        # `setrep` is left out: its level versus its conf comment is an owner decision pending.
        rows = command_rows(ROOT)
        self.assertEqual(rows.get("get"), "SEC_PLAYER")
        for name in ("set", "pet", "tele", "setbot", "pvp", "attune"):
            self.assertEqual(rows.get(name), "SEC_GAMEMASTER", name)

    def test_behaviour(self):
        self.assertTrue(shared.compilers(), "no C++ compiler")
        for compiler in shared.compilers():
            for standard in ("c++17", "c++20"):
                with self.subTest(compiler=compiler, standard=standard):
                    code, output = shared.build_and_run(ROOT, HARNESS, self.out, compiler, standard)
                    self.assertEqual(code, 0, output)
                    self.assertRegex(output, r"checks=\d+ failures=0")


if __name__ == "__main__":
    unittest.main()
