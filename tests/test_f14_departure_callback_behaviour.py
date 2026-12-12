"""Behaviour test for the F14 departure callbacks (replaces text-only wiring evidence).

The real bodies of five callbacks are extracted from
src/IndividualProgressionF14CurrentCoreLifecycle.cpp, each by its own balanced
braces:

* CurrentViewerLogin::OnPlayerBeforeLogout
* CurrentViewerLogin::OnPlayerLogout
* CurrentViewerSessionDisconnect::OnF14PlayerSessionDisconnected
* CurrentViewerMap::OnF14BeforePlayerMapRemoval
* CurrentViewerSessionRebind::OnF14PlayerSessionRebound

They are compiled into tests/f14_departure_callback_harness.cpp against
stand-ins that record each call, and run for every combination of the two
macros the bodies branch on (pass identity, combat ownership), with g++ and
clang++, C++17 and C++20, -Wall -Wextra -Werror.

What it shows: each callback routes exactly one departure, before that
callback's identity teardown, and the rebind issues a fresh identity only after
teardown and eligibility. What it does not show: that one logout routes one
departure (a logout reaches several of these callbacks), what the real store
does with repeats (tests/f14_departure_storage_bridge_test.cpp models that), or
anything at runtime. F14 stays default OFF; no server, DB or config is touched.

F14_CONTRACT_ROOT may point at another checkout (used by the regression controls).
"""

import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(os.environ.get("F14_CONTRACT_ROOT") or Path(__file__).resolve().parents[1])
LIFECYCLE = ROOT / "src" / "IndividualProgressionF14CurrentCoreLifecycle.cpp"
HARNESS = Path(__file__).resolve().parent / "f14_departure_callback_harness.cpp"

CALLBACKS = (
    ("class CurrentViewerLogin final", "void OnPlayerBeforeLogout(Player* player) override"),
    ("class CurrentViewerLogin final", "void OnPlayerLogout(Player* player) override"),
    ("class CurrentViewerSessionDisconnect final", "void OnF14PlayerSessionDisconnected(Player* player) override"),
    ("class CurrentViewerMap final",
     "void OnF14BeforePlayerMapRemoval(Map const* map, Player const* player, bool /*remove*/) override"),
    ("class CurrentViewerSessionRebind final", "void OnF14PlayerSessionRebound(Player* player) override"),
)
VARIANTS = {
    "pass+combat": ["-DCOSMIC_IP_F14_CURRENT_PASS_IDENTITY_EXPERIMENT=1",
                    "-DCOSMIC_IP_F14_CURRENT_COMBAT_OWNERSHIP_EXPERIMENT=1"],
    "pass": ["-DCOSMIC_IP_F14_CURRENT_PASS_IDENTITY_EXPERIMENT=1"],
    "combat": ["-DCOSMIC_IP_F14_CURRENT_COMBAT_OWNERSHIP_EXPERIMENT=1"],
    "neither": [],
}
STANDARDS = ("c++17", "c++20")


def _skip_literal_or_comment(src, k):
    if src.startswith("//", k):
        end = src.find("\n", k)
        return len(src) if end < 0 else end
    if src.startswith("/*", k):
        end = src.find("*/", k + 2)
        assert end >= 0, "unterminated comment"
        return end + 2
    if src[k] in "\"'":
        quote = src[k]
        k += 1
        while src[k] != quote:
            k += 2 if src[k] == "\\" else 1
        return k + 1
    return k


def block(src, anchor):
    count = src.count(anchor)
    assert count == 1, f"anchor must occur exactly once, found {count}: {anchor!r}"
    start = src.index(anchor)
    k = src.index("{", start)
    depth = 0
    while k < len(src):
        nxt = _skip_literal_or_comment(src, k)
        if nxt != k:
            k = nxt
            continue
        if src[k] == "{":
            depth += 1
        elif src[k] == "}":
            depth -= 1
            if depth == 0:
                return src[start:k + 1]
        k += 1
    raise AssertionError(f"unbalanced block after {anchor!r}")


def extracted_callbacks(src):
    parts = []
    for cls, callback in CALLBACKS:
        method = block(block(src, cls), callback)
        parts.append(method.replace(") override", ")", 1) + "\n")
    return "".join(parts)


def compilers():
    found = [name for name in (os.environ.get("CXX"), "g++", "clang++") if name and shutil.which(name)]
    return list(dict.fromkeys(found))


class DepartureCallbackBehaviour(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = Path(tempfile.mkdtemp(prefix="f14-departure-callbacks-"))
        (cls.tmp / "f14_departure_callbacks.inc").write_text(extracted_callbacks(LIFECYCLE.read_text()))

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def test_every_callback_variant_compiler_and_standard(self):
        found = compilers()
        self.assertTrue(found, "no C++ compiler found; this test never skips")
        for compiler in found:
            for standard in STANDARDS:
                for variant, flags in VARIANTS.items():
                    with self.subTest(compiler=compiler, standard=standard, variant=variant):
                        executable = self.tmp / f"departure-{Path(compiler).name}-{standard}-{variant}"
                        built = subprocess.run(
                            [compiler, f"-std={standard}", "-Wall", "-Wextra", "-Werror", *flags,
                             "-I", str(self.tmp), str(HARNESS), "-o", str(executable)],
                            capture_output=True, text=True)
                        self.assertEqual(built.returncode, 0, built.stderr[-4000:])
                        ran = subprocess.run([str(executable)], capture_output=True, text=True)
                        self.assertEqual(ran.returncode, 0, ran.stdout[-4000:] + ran.stderr[-2000:])
                        self.assertRegex(ran.stdout, r"checks=\d+ failures=0")


if __name__ == "__main__":
    unittest.main()
