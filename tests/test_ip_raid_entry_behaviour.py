"""Behaviour regression for vanilla Onyxia and Naxxramas entry (package R).

Runs the real entry code of the current tree instead of pinning its text:
- src/vanillaScripts/instance_onyxias_lair.cpp: onyxia_entrance_trigger::OnTrigger;
- src/naxx40Scripts/custom_gameobjects_40.cpp: gobject_naxx40_tele::OnGossipHello;
- src/IndividualProgressionPlayer.cpp: OnPlayerBeforeTeleport, reduced to the
  statements that can run for map 249 (Onyxia's Lair) or 533 (Naxxramas). Every
  other top-level statement must be an `if` gated on another map, with no
  top-level `else`, or the extraction fails;
- src/IndividualProgression.cpp: canEnterVanillaRaidAt80, hasPassedProgression,
  GetPlayerProgressionFromQuests, isNormalAccount and isAttuned;
- the ProgressionState, DungeonKeys and NX40AttunementQuests enums.

They are compiled into tests/ip_raid_entry_behaviour_harness.cpp with stand-ins
for Player, Group, ChatHandler, the account checks, the instance template table
and the paid stage (paid mode OFF: the effective stage is the rewarded stage).
Expected results are written in the harness from the conf comments
(AllowVanillaRaidAccess, RequireNaxxStrathEntrance), the ProgressionState enum,
the hook's own documented rules and upstream commit cc9216cd's stated intent, not
from the extracted code. The five behaviours CS01 recorded as owner decisions
pending are not asserted here: see docs/IP_RAID_ENTRY_GM_BEHAVIOUR_TESTS.md.
No server, DB or config is touched.
"""

import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(os.environ.get("IP_RAID_GM_BEHAVIOUR_ROOT") or Path(__file__).resolve().parents[1])
SRC = ROOT / "src"
HARNESS = Path(__file__).resolve().parent / "ip_raid_entry_behaviour_harness.cpp"

IP_FUNCTIONS = (
    "uint8 IndividualProgression::GetPlayerProgressionFromQuests(Player* player) const",
    "bool IndividualProgression::hasPassedProgression(Player* player, ProgressionState state) const",
    "bool IndividualProgression::isAttuned(Player* player)",
    "bool IndividualProgression::canEnterVanillaRaidAt80(Player* player)",
    "bool IndividualProgression::isNormalAccount(Player* player)",
)

TRIGGER_CLASS = "class onyxia_entrance_trigger : public AreaTriggerScript"
TRIGGER = "    bool OnTrigger(Player* player, AreaTrigger const* /*areaTrigger*/) override"
RUNE_CLASS = "class gobject_naxx40_tele : public GameObjectScript"
RUNE = "    bool OnGossipHello(Player* player, GameObject* /*go*/) override"
HOOK = ("    bool OnPlayerBeforeTeleport(Player* player, uint32 mapid, float x, float y, float z, "
        "float /*orientation*/, uint32 /*options*/, Unit* /*target*/) override")
TESTED_MAPS = ("MAP_ONYXIAS_LAIR", "MAP_NAXXRAMAS")


def unique_index(src, anchor, start=0):
    first = src.index(anchor, start)
    assert src.find(anchor, first + 1) < 0, f"anchor not unique: {anchor!r}"
    return first


def skip_literal(src, i):
    quote = src[i]
    i += 1
    while src[i] != quote:
        i += 2 if src[i] == "\\" else 1
    return i + 1


def matching(src, i, opening, closing):
    """Index just past the bracket that closes src[i], skipping comments and literals."""
    assert src[i] == opening
    depth = 0
    while i < len(src):
        if src.startswith("//", i):
            i = src.index("\n", i)
            continue
        if src.startswith("/*", i):
            i = src.index("*/", i) + 2
            continue
        c = src[i]
        if c in "\"'":
            i = skip_literal(src, i)
            continue
        depth += c == opening
        depth -= c == closing
        i += 1
        if depth == 0:
            return i
    raise AssertionError(f"unbalanced {opening}{closing}")


def balanced_block(src, anchor, start=0):
    i = unique_index(src, anchor, start)
    return src[i:matching(src, src.index("{", i), "{", "}")]


def member_after(src, class_anchor, anchor):
    """A member function inside one class, without its `override`."""
    start = unique_index(src, class_anchor)
    end = matching(src, src.index("{", start), "{", "}")
    i = src.index(anchor, start)
    assert i < end and src.find(anchor, i + 1) < 0, f"{anchor!r} not unique in {class_anchor!r}"
    return balanced_block(src, anchor, start).replace(") override", ")", 1)


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", " ", text).strip()


def statements(body):
    """Top-level statements of a function body; an `if` keeps any `else` chain."""
    out, start, i = [], 0, 0
    while i < len(body):
        if body.startswith("//", i):
            i = body.index("\n", i)
            continue
        if body.startswith("/*", i):
            i = body.index("*/", i) + 2
            continue
        c = body[i]
        if c in "\"'":
            i = skip_literal(body, i)
        elif c == "(":
            i = matching(body, i, "(", ")")
        elif c == "{":
            i = matching(body, i, "{", "}")
            if not re.match(r"\s*(//[^\n]*\s*)*else\b", body[i:]):
                out.append(body[start:i])
                start = i
        elif c == ";":
            i += 1
            out.append(body[start:i])
            start = i
        else:
            i += 1
    assert not strip_comments(body[start:]), "trailing text after the last statement"
    return out


def condition(statement):
    code = strip_comments(statement)
    assert code.startswith("if"), code[:80]
    open_paren = code.index("(")
    return code[open_paren + 1:matching(code, open_paren, "(", ")") - 1], code


def gated_on_other_map(statement):
    cond, code = condition(statement)
    rest = code[len("if") + 1 + len(cond) + 1:]
    if re.search(r"\belse\b", re.sub(r"\{.*\}", "{}", rest, flags=re.S)):
        return False
    terms = [term.strip() for term in re.split(r"&&", cond)]
    for term in terms:
        maps = re.findall(r"mapid == (MAP_\w+)", term)
        bare = re.fullmatch(r"\(?\s*mapid == MAP_\w+(\s*\|\|\s*mapid == MAP_\w+)*\s*\)?", term)
        if maps and bare and not set(maps) & set(TESTED_MAPS):
            return True
    return False


def hook_for_tested_maps(src):
    block = member_after(src, "class IndividualPlayerProgression : public PlayerScript", HOOK)
    body = block[block.index("{") + 1:block.rindex("}")]
    kept, preamble = [], True
    for statement in statements(body):
        code = strip_comments(statement)
        if preamble:
            kept.append(statement)
            preamble = "bool const progressionRules" not in code
            continue
        if (code.startswith("if (mapid == MAP_ONYXIAS_LAIR)") or code.startswith("InstanceTemplate const* instanceTemplate")
                or code.startswith("if (instanceTemplate)") or code == "return true;"):
            kept.append(statement)
            continue
        assert gated_on_other_map(statement), f"statement not gated on another map:\n{code[:300]}"
    assert not preamble, "progressionRules not found"
    names = [strip_comments(s)[:60] for s in kept]
    assert sum("MAP_ONYXIAS_LAIR" in s for s in kept) >= 1, names
    assert sum(strip_comments(s).startswith("if (instanceTemplate)") for s in kept) == 1, names
    assert strip_comments(kept[-1]) == "return true;", names
    return ("bool BeforeTeleport(Player* player, uint32 mapid)\n{\n" + "\n".join(kept) + "\n}\n")


def enum_block(src, anchor):
    return balanced_block(src, anchor) + ";\n"


def compilers():
    found = [name for name in (os.environ.get("CXX"), "g++", "clang++") if name and shutil.which(name)]
    return list(dict.fromkeys(found))


def write_includes(root, out):
    header = (root / "src/IndividualProgression.h").read_text()
    (out / "enums.inc").write_text(
        enum_block(header, "enum ProgressionState : uint8") + enum_block(header, "enum DungeonKeys")
        + enum_block((root / "src/naxx40Scripts/naxxramas_40.h").read_text(), "enum NX40AttunementQuests"))
    core = (root / "src/IndividualProgression.cpp").read_text()
    (out / "ip_functions.inc").write_text("".join(balanced_block(core, a) + "\n" for a in IP_FUNCTIONS))
    (out / "onyxia_trigger.inc").write_text(
        member_after((root / "src/vanillaScripts/instance_onyxias_lair.cpp").read_text(), TRIGGER_CLASS, TRIGGER))
    (out / "naxx40_rune.inc").write_text(
        member_after((root / "src/naxx40Scripts/custom_gameobjects_40.cpp").read_text(), RUNE_CLASS, RUNE))
    (out / "teleport_hook.inc").write_text(
        hook_for_tested_maps((root / "src/IndividualProgressionPlayer.cpp").read_text()))


def build_and_run(root, harness, out, compiler, standard):
    executable = out / f"{Path(compiler).name}-{standard}"
    built = subprocess.run(
        [compiler, f"-std={standard}", "-O1", "-Wall", "-Wextra", "-Werror", "-pedantic",
         "-I", str(out), "-I", str(root / "src"), str(harness), "-o", str(executable)],
        capture_output=True, text=True)
    if built.returncode:
        return built.returncode, "BUILD FAILED\n" + built.stderr
    ran = subprocess.run([str(executable)], capture_output=True, text=True)
    return ran.returncode, ran.stdout + ran.stderr


class RaidEntryBehaviour(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.out = Path(tempfile.mkdtemp(prefix="ip-raid-entry-"))
        write_includes(ROOT, cls.out)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.out)

    def test_hook_reduction_keeps_only_map_gated_statements(self):
        hook = (self.out / "teleport_hook.inc").read_text()
        self.assertIn("bool const progressionRules", hook)
        self.assertIn("if (mapid == MAP_ONYXIAS_LAIR)", hook)
        self.assertIn("instanceTemplate->Parent == MAP_NORTHREND && mapid == MAP_NAXXRAMAS", hook)
        self.assertNotIn("MAP_BLACK_TEMPLE", hook)

    def test_behaviour(self):
        self.assertTrue(compilers(), "no C++ compiler")
        for compiler in compilers():
            for standard in ("c++17", "c++20"):
                with self.subTest(compiler=compiler, standard=standard):
                    code, output = build_and_run(ROOT, HARNESS, self.out, compiler, standard)
                    self.assertEqual(code, 0, output)
                    self.assertRegex(output, r"checks=\d+ failures=0")


if __name__ == "__main__":
    unittest.main()
