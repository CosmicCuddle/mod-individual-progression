"""Current-source default-OFF contracts (U2).

Five historical pins (see docs in CosmicCuddle/Naxxramas-Server-Coordination#80,
Part 64 inventory, group D/E) asserted that code was still *unwired* or that
the login identity capture had exactly four reasons. Later merged work wired
that code behind compile-time experiment guards and added two login reasons.
The historical pins keep running unchanged on their exact reviewed commits
(tests/ip_historical_guard_replay.py). These contracts state what must hold on
the CURRENT source instead:

1. Every newly wired observer token appears only inside both of its
   default-OFF experiment guards, and the module never defines those macros.
2. The pure restore protocol header cannot reach a default build: every
   include path from a translation unit to it passes a default-OFF guard.
3. The login identity capture has exactly the current six OR-ed reasons and
   four AND-ed identity gates, and every reason is default OFF.

Comments and string literals are ignored. Bounded extraction only; every
anchor must be found, so drift fails instead of silently passing.
Set IP_DEFAULT_OFF_CONTRACT_ROOT to check another tree (used by the controls).
"""

import os
import re
import unittest
from pathlib import Path

ROOT = Path(os.environ.get("IP_DEFAULT_OFF_CONTRACT_ROOT") or Path(__file__).resolve().parents[1])
SRC = ROOT / "src"

ATTACK_GUARD = "COSMIC_F14_ATTACK_EVENT_HOOK_VERSION"
TAGGED_GUARD = "COSMIC_IP_F14_TAGGED_GUID_OBSERVER_EXPERIMENT"
PUBLICATION_GUARD = "COSMIC_IP_F14_VERIFIED_ACTOR_PUBLICATION_EXPERIMENT"
CURRENT_LIFECYCLE_GUARD = "COSMIC_IP_F14_CURRENT_CORE_LIFECYCLE_OBSERVER_EXPERIMENT"
REQUIRED_OFF_MACROS = (ATTACK_GUARD, TAGGED_GUARD, PUBLICATION_GUARD, CURRENT_LIFECYCLE_GUARD)

WIRED_TOKENS = (
    "IndividualProgressionF14TaggedGuidObserverScript",
    "IndividualProgressionF14HumanViewerEpochScript",
    "OnF14ShouldAttributeCreatureCreateAttempt",
    "OnF14BeforeCreatureSuppression",
    "OnF14CreatureSuppressionDecision",
    "OnF14VisibilityBatchOutOfRangeAttempt",
    "OnF14VisibilityBatchCreateAttempt",
    "_sourceDecisionSnapshots",
)
RESTORE_PROTOCOL = "IndividualProgressionF14ViewerRestoreProtocol.h"

LOGIN_REASONS = {
    "f14SourceLease.publicationWasEnabled",
    "sIndividualProgression->f14ProtectVerifiedRandomBotGroupFloor",
    "sIndividualProgression->f14ExperimentalRndbotPlayerVisibility",
    "sIndividualProgression->f14ExperimentalAttackLifecycleRegistry",
    "sIndividualProgression->f14RandomBotSocialIsolation",
    "sIndividualProgression->f14ProtectVerifiedRandomBotStageFloor",
}
LOGIN_GATES = {
    "sIndividualProgression->isBotAccount(player)",
    "(player->getRace() == RACE_DRAENEI || player->getRace() == RACE_BLOODELF)",
    "player->GetSession()",
    "player->GetSession()->IsHeadless()",
}
CONFIG_REASONS = {
    "f14ProtectVerifiedRandomBotGroupFloor": "IndividualProgression.F14.ProtectVerifiedRandomBotGroupFloor",
    "f14ExperimentalRndbotPlayerVisibility": "IndividualProgression.F14.ExperimentalRndbotPlayerVisibility",
    "f14ExperimentalAttackLifecycleRegistry": "IndividualProgression.F14.ExperimentalAttackLifecycleRegistry",
    "f14RandomBotSocialIsolation": "IndividualProgression.F14.RandomBotSocialIsolation",
    "f14ProtectVerifiedRandomBotStageFloor": "IndividualProgression.F14.ProtectVerifiedRandomBotStageFloor",
}


def strip(text, keep_strings=False):
    """Blank comments (and, unless keep_strings, string/char literal bodies),
    preserving every newline so line numbers stay exact."""
    out, i, n = [], 0, len(text)
    while i < n:
        c, nxt = text[i], text[i + 1] if i + 1 < n else ""
        if c == "/" and nxt == "/":
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif c == "/" and nxt == "*":
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("".join(ch if ch == "\n" else " " for ch in text[i:j]))
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == "\\" else 1
            j = min(j + 1, n)
            body = text[i:j]
            out.append(body if keep_strings else c + "".join(ch if ch == "\n" else " " for ch in body[1:-1]) + c)
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def sources():
    return sorted(p for p in SRC.iterdir() if p.suffix in (".cpp", ".h"))


OFF_GUARD = re.compile(r"^#\s*if\s+defined\s*\(\s*(COSMIC_[A-Z0-9_]+)\s*\)\s*&&\s*\1\s*>=\s*1\s*$")


def active_guards(text):
    """Per line (1-based), the set of macros whose `#if defined(M) && M >= 1`
    branch is active there. #elif/#else branches of such a guard do not count."""
    lines = strip(text, keep_strings=True).split("\n")
    stack, result, k = [], [None], 0
    while k < len(lines):
        line = lines[k]
        start = k
        while line.rstrip().endswith("\\") and k + 1 < len(lines):
            k += 1
            line = line.rstrip()[:-1] + " " + lines[k]
        s = " ".join(line.strip().split())
        if s.startswith("#"):
            d = s[1:].strip()
            if d.startswith("if"):
                m = OFF_GUARD.match("#" + d)
                stack.append(m.group(1) if m else None)
            elif d.startswith("el"):
                if not stack:
                    raise AssertionError("unbalanced #else/#elif")
                stack[-1] = None
            elif d.startswith("endif"):
                if not stack:
                    raise AssertionError("unbalanced #endif")
                stack.pop()
        active = frozenset(x for x in stack if x)
        for _ in range(start, k + 1):
            result.append(active)
        k += 1
    if stack:
        raise AssertionError("unterminated #if")
    return result


def defined_macros():
    """Macros the module itself defines (src #define, or any build script)."""
    found = set()
    for p in sources():
        found.update(re.findall(r"^\s*#\s*define\s+(COSMIC_[A-Z0-9_]+)", strip(p.read_text(encoding="utf-8")), re.M))
    build_files = [ROOT / "include.sh", *ROOT.glob("conf/*.sh*")]
    build_files += [p for p in ROOT.rglob("*") if p.is_file() and (p.name == "CMakeLists.txt" or p.suffix == ".cmake") and ".git" not in p.parts]
    for p in build_files:
        if p.is_file():
            found.update(re.findall(r"(COSMIC_[A-Z0-9_]+)", p.read_text(encoding="utf-8")))
    return found


def balanced(text, open_at):
    """Index just past the bracket matching text[open_at] in stripped text."""
    pairs = {"(": ")", "{": "}"}
    opener = text[open_at]
    closer, depth = pairs[opener], 0
    for i in range(open_at, len(text)):
        if text[i] == opener:
            depth += 1
        elif text[i] == closer:
            depth -= 1
            if depth == 0:
                return i + 1
    raise AssertionError("unbalanced " + opener)


def split_top(expr, op):
    parts, depth, cur, i = [], 0, [], 0
    while i < len(expr):
        c = expr[i]
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        if depth == 0 and expr.startswith(op, i):
            parts.append("".join(cur))
            cur, i = [], i + len(op)
            continue
        cur.append(c)
        i += 1
    parts.append("".join(cur))
    return [" ".join(p.split()) for p in parts]


def unwrap(expr):
    expr = expr.strip()
    while expr.startswith("(") and balanced(expr, 0) == len(expr):
        expr = expr[1:-1].strip()
    return expr


class GuardedObserverWiring(unittest.TestCase):
    def test_module_never_defines_the_default_off_macros(self):
        defined = defined_macros()
        for macro in REQUIRED_OFF_MACROS:
            self.assertNotIn(macro, defined, f"{macro} must stay opt-in (never defined by the module)")

    def test_each_wired_token_only_inside_both_guards(self):
        seen = {t: 0 for t in WIRED_TOKENS}
        for path in sources():
            text = path.read_text(encoding="utf-8")
            code = strip(text)
            guards = None
            for lineno, line in enumerate(code.split("\n"), 1):
                for token in WIRED_TOKENS:
                    if re.search(r"(?<![A-Za-z0-9_])" + re.escape(token) + r"(?![A-Za-z0-9_])", line):
                        guards = guards or active_guards(text)
                        seen[token] += 1
                        missing = {ATTACK_GUARD, TAGGED_GUARD} - guards[lineno]
                        self.assertFalse(missing, f"{path.name}:{lineno} {token} outside {sorted(missing)}")
        for token, count in seen.items():
            self.assertGreater(count, 0, f"anchor drift: {token} no longer found")


class RestoreProtocolReachability(unittest.TestCase):
    def test_restore_protocol_never_reaches_a_default_build(self):
        names = {p.name for p in sources()}
        self.assertIn(RESTORE_PROTOCOL, names)
        edges, includers = {}, 0
        module_defined = defined_macros()
        for path in sources():
            text = path.read_text(encoding="utf-8")
            guards = active_guards(text)
            code = strip(text, keep_strings=True)
            for lineno, line in enumerate(code.split("\n"), 1):
                m = re.match(r'\s*#\s*include\s+"([^"]+)"', line)
                if m and m.group(1) in names:
                    # A guard only counts if the module never defines its macro.
                    edges.setdefault(path.name, []).append((m.group(1), bool(guards[lineno] - module_defined)))
                    includers += m.group(1) == RESTORE_PROTOCOL
        self.assertGreater(includers, 0, "anchor drift: nobody includes the restore protocol")

        def unguarded_reach(start):
            seen, todo = {start}, [start]
            while todo:
                for header, guarded in edges.get(todo.pop(), ()):
                    if not guarded and header not in seen:
                        seen.add(header)
                        todo.append(header)
            return seen

        for path in sources():
            if path.suffix == ".cpp":
                self.assertNotIn(RESTORE_PROTOCOL, unguarded_reach(path.name),
                                 f"{path.name} reaches {RESTORE_PROTOCOL} without a default-OFF guard")


class LoginIdentityCaptureReasons(unittest.TestCase):
    def condition(self):
        code = strip(read("src/IndividualProgressionPlayer.cpp"), keep_strings=True)
        anchor = "void OnPlayerLogin(Player* player) override"
        self.assertEqual(code.count(anchor), 1)
        start = code.index("{", code.index(anchor))
        body = code[start:balanced(code, start)]
        hits = [m.start() for m in re.finditer(r"\bif\s*\(", body)
                if "isBotAccount(player)" in body[m.end() - 1:balanced(body, m.end() - 1)]
                and "publicationWasEnabled" in body[m.end() - 1:balanced(body, m.end() - 1)]]
        self.assertEqual(len(hits), 1, "exactly one login identity-capture condition")
        open_at = body.index("(", hits[0])
        return body[open_at + 1:balanced(body, open_at) - 1]

    def test_exact_six_or_reasons_and_four_and_gates(self):
        conjuncts = split_top(unwrap(self.condition()), "&&")
        reasons = [c for c in conjuncts if "publicationWasEnabled" in c]
        self.assertEqual(len(reasons), 1)
        self.assertEqual(set(split_top(unwrap(reasons[0]), "||")), LOGIN_REASONS)
        self.assertEqual(len(split_top(unwrap(reasons[0]), "||")), len(LOGIN_REASONS))
        gates = [c for c in conjuncts if c is not reasons[0]]
        self.assertEqual(len(gates), len(LOGIN_GATES))
        self.assertEqual(set(gates), LOGIN_GATES)

    def test_each_config_reason_defaults_off(self):
        loader = " ".join(strip(read("src/IndividualProgression.cpp"), keep_strings=True).split())
        conf = read("conf/individualProgression.conf.dist")
        for member, key in CONFIG_REASONS.items():
            reads = re.findall(r"sIndividualProgression->" + member + r" = sConfigMgr->GetOption<bool>\( \"" + re.escape(key) + r"\", (\w+)\);", loader)
            self.assertEqual(reads, ["false"], f"{key} must be read once with default false")
            values = re.findall(r"^" + re.escape(key) + r"\s*=\s*(\S+)\s*$", conf, re.M)
            self.assertEqual(values, ["0"], f"{key} must ship as 0")

    def test_publication_reason_is_compile_time_opt_in(self):
        header = strip(read("src/IndividualProgression.h"))
        self.assertEqual(len(re.findall(r"\bbool publicationWasEnabled = false;", header)), 1)
        for rel in ("src/IndividualProgression.cpp", "src/IndividualProgression.h"):
            text = read(rel)
            guards = active_guards(text)
            hits = 0
            for lineno, line in enumerate(strip(text).split("\n"), 1):
                if re.search(r"_f14ActorPublicationEnabled|\.publicationWasEnabled\s*=(?!=)|F14ActorPublicationConfigReload\s*\(", line):
                    hits += 1
                    self.assertIn(PUBLICATION_GUARD, guards[lineno], f"{rel}:{lineno} enables publication outside its guard")
            self.assertGreater(hits, 0, f"anchor drift in {rel}")


if __name__ == "__main__":
    unittest.main()
