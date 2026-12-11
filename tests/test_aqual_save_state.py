"""Regression for the Molten Core Aqual save hooks, not a Worldserver build.

Extract WriteSaveDataMore and ReadSaveDataMore verbatim from the instance
script, compile them into tests/aqual/aqual_save_state_harness.cpp, and run
the save/load cases: enabled AQ2 and AQ3 round trips, legacy and invalid
handling, and the disabled-server save that writes legacy mode 0 over a valid
ledger. The same harness then compiles the IP master hooks and checks how an
older binary reads what the current hooks write. No server, DB or config.
"""

import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = "src/vanillaScripts/instance_molten_core.cpp"
IDS = "src/vanillaScripts/molten_core.h"
HELPERS = ("src/vanillaScripts/AqualQuintessencePolicy.h", "src/vanillaScripts/AqualQuintessenceSave.h")
HARNESS = ROOT / "tests" / "aqual" / "aqual_save_state_harness.cpp"
# IP master before the Eternal exemption: the binary a downgrade would return to.
BASE = "b7d1eaf2260b05266b29f7c30e2c5f87e87821d0"
STANDARDS = ("c++17", "c++20")


def save_hooks(script):
    start = script.index("        void WriteSaveDataMore(std::ostringstream& data) override")
    end = script.index("\n    private:\n", start)
    region = script[start:end]
    assert "void ReadSaveDataMore(std::istringstream& data) override" in region
    return region + "\n"


def boss_ids(script, header):
    values = {name: int(value) for name, value in re.findall(r"\b(DATA_\w+)\s*=\s*(\d+)", header)}
    max_encounter = int(re.search(r"MAX_ENCOUNTER\s*=\s*(\d+)", header).group(1))
    table = script[script.index("MCBossObject const linkedBossObjData"):]
    table = table[: table.index("};")]
    runes = re.findall(r"\{\s*(DATA_\w+)\s*,\s*GO_RUNE_\w+\s*,\s*GO_CIRCLE_\w+\s*\}", table)
    assert len(runes) == 7, runes
    return (
        f"constexpr uint32 MAX_ENCOUNTER = {max_encounter};\n"
        "constexpr uint8 MAX_MC_LINKED_BOSS_OBJ = 7;\n"
        "struct MCBossObject { uint32 bossId; };\n"
        "constexpr MCBossObject linkedBossObjData[MAX_MC_LINKED_BOSS_OBJ] = {"
        + ", ".join("{%d}" % values[name] for name in runes)
        + "};\n"
    )


def git_show(ref, path):
    return subprocess.run(["git", "-C", str(ROOT), "show", f"{ref}:{path}"],
                          check=True, capture_output=True, text=True).stdout


def compilers():
    found = [name for name in (os.environ.get("CXX"), "g++", "clang++") if name and shutil.which(name)]
    return list(dict.fromkeys(found))


class AqualSaveStateRegression(unittest.TestCase):
    def setUp(self):
        self.temporary = Path(tempfile.mkdtemp(prefix="ip-aqual-save-"))
        self.addCleanup(shutil.rmtree, self.temporary)
        self.assertTrue(compilers(), "no C++ compiler")

    def stage(self, name, read):
        folder = self.temporary / name
        folder.mkdir()
        script = read(SCRIPT)
        (folder / "save_hooks.inc").write_text(save_hooks(script))
        (folder / "molten_core_ids.inc").write_text(boss_ids(script, read(IDS)))
        for helper in HELPERS:
            (folder / Path(helper).name).write_text(read(helper))
        return folder

    def build_and_run(self, folder, compiler, standard, base, stdin=""):
        executable = folder / f"harness-{Path(compiler).name}-{standard}"
        command = [compiler, f"-std={standard}", "-O1", "-Wall", "-Wextra", "-Werror", "-pedantic",
                   "-I", str(folder), str(HARNESS), "-o", str(executable)]
        if base:
            command.insert(1, "-DIP_SAVE_BASE")
        built = subprocess.run(command, capture_output=True, text=True)
        self.assertEqual(built.returncode, 0, built.stderr)
        ran = subprocess.run([str(executable)], input=stdin, capture_output=True, text=True)
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assertRegex(ran.stderr, r"checks=\d+ failures=0")
        return ran

    def test_current_and_base_hooks(self):
        current = self.stage("current", lambda path: (ROOT / path).read_text())
        base = self.stage("base", lambda path: git_show(BASE, path))
        for compiler in compilers():
            for standard in STANDARDS:
                with self.subTest(compiler=compiler, standard=standard):
                    texts = self.build_and_run(current, compiler, standard, False).stdout
                    self.assertIn("TEXT aq3 AQ3 2 ", texts)
                    self.build_and_run(base, compiler, standard, True, texts)


if __name__ == "__main__":
    unittest.main()
