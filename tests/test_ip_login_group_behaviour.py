"""Behaviour regression for the login stage write, F14 login identity and group accept.

Replaces source-text assertions with tests of what the code does. The bot or
excluded-account login branch, the F14 identity refresh at login, the logout
hook and OnPlayerCanGroupAccept are extracted from
src/IndividualProgressionPlayer.cpp, and ShouldSkipF14VerifiedRandomBotGroupDowngrade
from src/IndividualProgression.cpp. They are compiled with the real policy
headers into tests/ip_login_group_behaviour_harness.cpp, against stand-in
Player, Group, account checks, identity cache writer and RandomPlayerbotMgr.

Each build variant matches a real one: Playerbots present with and without the
Core visibility-refresh marker, and Playerbots absent. Flags stay default OFF in
conf; the harness sets them per case. No server, DB or config is touched.
"""

import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PLAYER = ROOT / "src" / "IndividualProgressionPlayer.cpp"
CORE = ROOT / "src" / "IndividualProgression.cpp"
HARNESS = ROOT / "tests" / "ip_login_group_behaviour_harness.cpp"
VARIANTS = {
    "playerbots+refresh-hook": ["-DCOSMIC_IP_F14_PLAYERBOTS_AVAILABLE=1",
                                "-DCOSMIC_F14_VISIBILITY_REFRESH_HOOK_VERSION=1"],
    "playerbots": ["-DCOSMIC_IP_F14_PLAYERBOTS_AVAILABLE=1"],
    # Without Playerbots the login lease is only read inside compiled-out blocks.
    "no-playerbots": ["-DCOSMIC_IP_F14_PLAYERBOTS_AVAILABLE=0", "-Wno-unused-variable", "-Wno-unused-but-set-variable"],
}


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


def player_hooks(src):
    login = balanced_block(src, "    void OnPlayerLogin(Player* player) override")
    prefix_start = unique_index(
        login, "        IndividualProgression::F14ActorPublicationLoginLease const f14SourceLease =")
    branch_anchor = "        if (!sIndividualProgression->isNormalAccount(player))"
    branch_start = login.index(branch_anchor, prefix_start)
    branch = balanced_block(login[branch_start:], branch_anchor)
    assert "ForceUpdateProgressionState" in branch
    parts = [
        "    void Login(Player* player)\n    {\n        if (!player)\n            return;\n\n",
        login[prefix_start:branch_start],
        branch,
        "\n    }\n",
    ]
    for anchor in ("    void OnPlayerLogout(Player* player) override",
                   "    bool OnPlayerCanGroupAccept(Player* player, Group* group) override"):
        parts.append(balanced_block(src, anchor).replace(") override", ")", 1) + "\n")
    return "".join(parts)


def skip_downgrade(src):
    return balanced_block(src, "bool IndividualProgression::ShouldSkipF14VerifiedRandomBotGroupDowngrade(") + "\n"


def compilers():
    found = [name for name in (os.environ.get("CXX"), "g++", "clang++") if name and shutil.which(name)]
    return list(dict.fromkeys(found))


class LoginAndGroupBehaviour(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = Path(tempfile.mkdtemp(prefix="ip-login-group-"))
        (cls.temporary / "player_hooks.inc").write_text(player_hooks(PLAYER.read_text()))
        (cls.temporary / "skip_downgrade.inc").write_text(skip_downgrade(CORE.read_text()))

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.temporary)

    def test_variants(self):
        self.assertTrue(compilers(), "no C++ compiler")
        for compiler in compilers():
            for standard in ("c++17", "c++20"):
                for name, defines in VARIANTS.items():
                    with self.subTest(compiler=compiler, standard=standard, variant=name):
                        executable = self.temporary / f"{Path(compiler).name}-{standard}-{name}"
                        built = subprocess.run(
                            [compiler, f"-std={standard}", "-O1", "-Wall", "-Wextra", "-Werror", "-pedantic", *defines,
                             "-I", str(self.temporary), "-I", str(ROOT / "src"), str(HARNESS), "-o", str(executable)],
                            capture_output=True, text=True)
                        self.assertEqual(built.returncode, 0, built.stderr)
                        ran = subprocess.run([str(executable)], capture_output=True, text=True)
                        self.assertEqual(ran.returncode, 0, ran.stderr)
                        self.assertRegex(ran.stderr, r"checks=\d+ failures=0")


if __name__ == "__main__":
    unittest.main()
