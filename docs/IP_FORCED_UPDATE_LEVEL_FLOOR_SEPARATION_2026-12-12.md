# Forced update and login level floor: gameplay checks vs historical source pins (2026-12-12)

Test-only draft on exact #202 head `5459f25501a308e8f8b7cc50969f6e02f5a062db`
(itself three commits on exact #199 `22be15423509413eaecabd58891c9d22fd0613f9`).

This draft adds two files: this document and the manual evidence script
`tests/ip_forced_update_level_floor_controls.py`. That script is not named
`test_*.py`, so `unittest discover` never collects it.

It changes no runtime source, configuration, SQL, data or workflow file. It
does not edit, delete, skip or mark as expected-failure any existing test. It
moves no pins. Every historical assertion below is still in its file,
unchanged.

## 1. Scope

Two areas of ordinary progression are in scope:

- **The forced update.** `IndividualProgression::ForceUpdateProgressionState`
  in `src/IndividualProgression.cpp`. Every IP-owned route that sets a stage
  directly goes through it.
- **The login level floor.** This is the bot and excluded-account stage write
  in `OnPlayerLogin`, in `src/IndividualProgressionPlayer.cpp`:
  - level 60 or below gets stage 0;
  - level 61–70 gets stage 8;
  - level 71 or above gets stage 13.

  It also includes its pure mirror, `LevelStage`, in
  `src/IndividualProgressionF14LoginPolicy.h`.

Specialised tests that only mention `ForceUpdateProgressionState` in passing
are out of scope and untouched. These include the F14 stage-floor, group-floor,
GM-command, social-isolation and publication tests. Each of them pins its own
feature, not the ordinary write.

## 2. The exact historical assertions

| Id | Assertion (unchanged file:line) | What it asserts | Status on #202 |
|---|---|---|---|
| F1 | `tests/test_ip_paid_expansion_source.py:247` `AccessWiring.test_force_update_is_unchanged` | The whole forced-update body is byte-identical to PR 20 head `5fe0f910`. | FAIL |
| L1 | `tests/test_ip_f19_login_floor_source.py:120` `Wiring.test_original_level_write_unchanged` | The flattened login region contains `if (!preserveVerifiedRandomBotStage) { …(0) … (8) … (13) }`. | FAIL |
| L2 | `tests/test_ip_f19_login_floor_source.py:129` `Wiring.test_policy_mirrors_original_level_write` | `LevelStage` and the preserve rule have exact text in the pure header, which includes only `<cstdint>`. | PASS |
| L3 | `tests/test_ip_combined_c3_f14_partial_login.py:270` `GuardConditions.test_original_level_writes_unchanged_when_not_preserving` | Same literal as L1. | not run: module import aborts |
| L4 | `tests/test_ip_combined_c3_f14_partial_login.py:280` `GuardConditions.test_guard_never_writes_a_stage` | No `ForceUpdateProgressionState`, `UpdateProgressionState` or `RewardQuest` text appears before the `if (!preserveVerifiedRandomBotStage)` write. | not run: module import aborts |
| L5 | `tests/test_ip_combined_c3_f14_partial_login.py:307` `SyntheticMatrix.test_off_baseline_identical_to_parent_behaviour` | A Python model of the guard. With the flag OFF it never preserves and always writes 0, 8 or 13. It reads no source. | not run: module import aborts |

### Why each one fails or does not run on #202

All four causes below are reviewed work that is already in master `b7d1eaf2`.

- **F1** first failed at `0c2ce118` (2026-11-04, the Grim AutoAttune merge).
  That merge added `sIndividualProgression->GrantAttunements(player, newState);`
  at the end of the body. `GrantAttunements` returns at once unless
  `IndividualProgression.AutoAttune` is on, and its default is 0.
  `b2e91d3b` (2026-11-05) then added the F14 stage-floor guard. Its option,
  `F14.ProtectVerifiedRandomBotStageFloor`, also defaults to OFF.
- **L1** first failed at `fae6f52c` (2026-11-04, the default-OFF verified
  RandomBot TBC login floor). The write guard became
  `if (!preserveVerifiedRandomBotStage && !appliedVerifiedRandomBotTbcFloor)`.
- **L3 to L5** stopped running at `8a84a12f` (2026-11-08). That commit reworded
  the comment `// F14 optional group-sync containment. Refresh the GUID on every`,
  which the module's import-time helper `without_f14_group_floor_player`
  requires exactly once. It now occurs zero times. The assertion message says
  "not unique", but the anchor is in fact missing. Every test in the module
  aborts, not only these three.

### Historical replay

All six assertions are green on their original heads. I ran each by id in a
detached worktree:

| Head | F1 | L1 | L2 | L3 | L4 | L5 |
|---|---|---|---|---|---|---|
| IP19-C3 `d53eb71c` | (file absent) | (file absent) | (file absent) | OK | OK | OK |
| IP23-paid `8dc16ffb` | OK | (file absent) | (file absent) | OK | OK | OK |
| IP32-F19-paid-GM `6c180c0a` | OK | OK | OK | OK | OK | OK |

`.github/workflows/ip-historical-current-regression-separation.yml` already
replays these files on exactly those three heads. As history, they keep
working there whatever happens on current heads.

## 3. Gameplay intent vs source shape, and where each intent is now tested

The replacement checks are the existing behaviour tests from #201 and #200:

- `tests/test_ip_paid_expansion_behaviour.py`, with
  `tests/ip_paid_expansion_behaviour_harness.cpp`;
- `tests/test_ip_login_group_behaviour.py`, with
  `tests/ip_login_group_behaviour_harness.cpp`.

Both extract the real functions from `src/`. They compile them with the real
policy headers under GCC and Clang, C++17 and C++20, with `-Werror`, and check
the results against expectations written from the conf comments and docs. This
draft adds no new behaviour test.

### F1: forced update unchanged

**Gameplay intent:**
1. Not in world, or no player: no-op.
2. Sets exactly the requested stage.
3. Removes every higher marker, 1 to 18.
4. Rewards markers 1 to the new stage.
5. Not gated by the paid-expansion feature.
6. Not limited by `ProgressionLimit`.
7. Writes no purchase.

These are covered by `CheckForcedUpdate` in
`tests/ip_paid_expansion_behaviour_harness.cpp:571-622`. It runs every
from/to pair 0–18 × paid flag OFF/ON × limit {0, 8, 12} × 4 profiles × 3
purchase states, and checks:

| Line | Check | Intents |
|---|---|---|
| `:587` | "forced update sets exactly the requested stage" | 2, 5, 6 |
| `:588` | "leaves markers 1..stage only", using `MarkersExactly` at `:302` | 3, 4 |
| `:591` | "never writes a purchase" | 7 |
| `:599`, `:601` | the no-op checks | 1 |

**Later reviewed additions, also covered:**

| Line | Check |
|---|---|
| `:589` | `GrantAttunements(player, newState)` is called exactly once, for the new stage. The harness records the call; what AutoAttune then grants is not in scope (see section 6). |
| `:603-621` | The F14 stage floor: OFF lowers as asked; ON refuses a drop below an earned 8+. |

**Source shape only, not behaviour:** byte equality with PR 20, including the
dead `if (!newState && newState != 0)` line, comments and formatting.

**Equivalence with PR 20 (control F-x below).** I put PR 20's exact
forced-update body back into #202 and ran the full #201 harness with every
failure listed (`--categorise F-x`). The result was 565,746 checks and 26,870
failures:

| Failures | Check | Cause |
|---|---|---|
| 25,992 | "forced update grants attunements … once" | the AutoAttune call is absent |
| 820 | "sync write count" | the harness counts the same attunement call as a write |
| 26 | "bot accept OFF writes once on change" | same as above |
| 32 | "forced update and F14 stage floor" | 16 are the attunement count with the floor OFF; 16 are the floor-ON refusals |

**No stage or marker check failed.** So under default configuration, where
AutoAttune and the F14 floor are both OFF, today's forced update sets the same
stages and markers as PR 20's for every transition. This was F1's gameplay
intent. The byte check can no longer show it, because two later default-OFF
features changed the text.

### L1 and L3: original level write unchanged when not preserving

**Gameplay intent:** for a bot or excluded account that is not preserved, the
write is level ≤60 → 0, 61–70 → 8, 71+ → 13, written exactly once. A normal
account never takes this write.

These are covered by `CheckLoginStageWrites` in
`tests/ip_login_group_behaviour_harness.cpp:243-294`. It runs:
- 2 F14 login flags (4 combinations);
- bot account or excluded account;
- 3 races;
- headless or not;
- RandomBot or not;
- levels {1, 58, 60, 61, 70, 71, 80};
- saved stage {0, 7, 8, 12, 13, 18};
- limit {0, 8, 12, 18}.

It runs that matrix in three builds: Playerbots with and without the
refresh-hook marker, and no Playerbots. With both flags OFF (`flags == 0`),
the expected result is always `LevelStage(level)` with one write. The
expectation uses the harness's own literal `LevelStage` at `:216`
(`level <= 60 ? 0 : level <= 70 ? 8 : 13`), not the header's.

| Line | Check |
|---|---|
| `:272` | "login stage" |
| `:273` | "login write count" |
| `:274` | "login left a stage below the level floor" |
| `:282`, `:283` | the matrix reached every path the build enables |
| `:293` | "normal account untouched by the bot write" |

**Source shape only:** the exact guard text `if (!preserveVerifiedRandomBotStage)`
and the if/else-if layout.

### L4: the guard never writes a stage

**Gameplay intent:** deciding whether to preserve never writes a stage itself.
At most one stage write happens at login.

This is covered by `:273` "login write count", which expects 0 writes when
the stage is preserved and 1 otherwise.

**Source shape only:** the absence of three identifiers in a text region.

### L5: the OFF baseline is identical to the parent

**Gameplay intent:** with the F14 flag OFF, the original write always happens.

This is covered by `CheckLoginStageWrites` with `flags == 0`, against the real
code. L5 itself tests a Python model, not code, so it has no source shape to
separate.

### L2: the policy header mirrors the original level write

**Gameplay intent:** the header's `LevelStage` thresholds, and the F19 rule
"never preserve below `LevelStage` or above a non-zero limit".

This is covered twice:
- `tests/f14_login_preserve_policy.cpp`. Its `static_assert`s state
  `LevelStage(1) == 0`, `LevelStage(60) == 0`, `LevelStage(61) == 8`,
  `LevelStage(70) == 8`, `LevelStage(71) == 13` and `LevelStage(80) == 13`,
  and it has a preserve matrix. The F19 workflow already runs it.
- `CheckLoginStageWrites`, whose independent oracle disagrees with any edit to
  the header thresholds (controls L-h and L-i).

**Source shape only:** exact line breaks, and that the header includes only
`<cstdint>`. L2 still passes and stays as it is.

## 4. Negative controls

Run with `python3 -B tests/ip_forced_update_level_floor_controls.py`. The
script makes a detached worktree of HEAD, applies one exact edit to `src/` and
runs:
- the old assertions by id;
- the replacing behaviour test with every compiler, C++17 and C++20, and every
  variant;
- for login-floor controls, `tests/f14_login_preserve_policy.cpp`.

Each edit must match exactly once inside the named function or block.

These are the results on this branch. Its `src/` is identical to #202's.

| Control | Kind | Edit | Old assertion(s) | Behaviour test |
|---|---|---|---|---|
| base | baseline | none | F1 FAIL | #201 PASS |
| F-a | gameplay | drop the not-in-world guard | F1 FAIL (already failing) | #201 **FAIL** |
| F-b | gameplay | removal loop skips stage 18 | F1 FAIL | #201 **FAIL** |
| F-c | gameplay | higher markers never removed | F1 FAIL | #201 **FAIL** |
| F-d | gameplay | reward loop stops one stage short | F1 FAIL | #201 **FAIL** |
| F-e | gameplay | attunements not granted | F1 FAIL | #201 **FAIL** |
| F-f | gameplay | gated by the paid-expansion grant rule | F1 FAIL | #201 **FAIL** |
| F-g | gameplay | clamped to `ProgressionLimit` | F1 FAIL | #201 **FAIL** |
| F-h | gameplay | F14 floor ignores its default-OFF option | F1 FAIL | #201 **FAIL** |
| F-x | restore | PR 20's exact body put back | F1 **PASS** | #201 FAIL (attunement call and floor ON only; see section 3) |
| F-n | neutral | `uint32 const PROGRESSION_QUEST = 66000u + i;` | F1 FAIL | #201 PASS |

For the login-floor controls, L3, L4 and L5 report IMPORT-ERROR in every row,
because the module does not import.

| Control | Kind | Edit | L1 | L2 | #200 | f14_login_preserve_policy.cpp |
|---|---|---|---|---|---|---|
| base | baseline | none | FAIL | PASS | PASS | PASS |
| L-a | gameplay | `<= 60` becomes `< 60` in the write | FAIL | PASS | **FAIL** | PASS |
| L-b | gameplay | 61–70 band ends at 69 in the write | FAIL | PASS | **FAIL** | PASS |
| L-c | gameplay | 61–70 written as stage 7 | FAIL | PASS | **FAIL** | PASS |
| L-d | gameplay | 71+ written as stage 12 | FAIL | PASS | **FAIL** | PASS |
| L-e | gameplay | write ignores the preserve decision | FAIL | PASS | **FAIL** (checks) | PASS |
| L-f | gameplay | write only when preserving (inverted) | FAIL | PASS | **FAIL** | PASS |
| L-g | gameplay | preserve guard writes the saved stage itself | FAIL | PASS | **FAIL** (write count) | PASS |
| L-h | gameplay | header `LevelStage` band ends at 69 | FAIL | **FAIL** | **FAIL** | **FAIL** (static_assert) |
| L-i | gameplay | header and write both end the band at 69 | FAIL | **FAIL** | **FAIL** (independent oracle) | **FAIL** (static_assert) |
| L-x | restore | guard text put back to `if (!preserveVerifiedRandomBotStage)` | **PASS** | PASS | FAIL (TBC floor ON: write count and stage only) | PASS |
| L-n | neutral | write `LevelStage(player->GetLevel())` through the header | FAIL | PASS | PASS | PASS |

Notes on the controls:

- **Restore controls.** L-e and L-x add `(void)…;` for the variable they stop
  reading. That way GCC's set-but-unused warning cannot fail the build, and
  only behaviour checks decide the result.
- **L-x breakdown** (`--categorise L-x`, first variant): 388 failures, all
  "login write count" (238) or "login stage" (150). They are in the TBC floor
  ON cases, where the floor's write is followed by the old level write.
- **L-e breakdown:** 684 failures, all "login write count" (378) or "login
  stage" (306).
- **L-g breakdown:** 2,688 failures, all "login write count".

### What the controls show

- **Catching:** the behaviour tests caught all 17 gameplay edits. F1 and L1
  catch nothing, because they fail on unmodified #202. L3 to L5 cannot run.
  L2 catches only the two header edits (L-h, L-i).
- **Restoring:** putting the historical text back makes F1 and L1 pass, and
  makes the behaviour tests fail. The old text no longer describes reviewed
  behaviour: it lacks the AutoAttune call, the F14 floor and the TBC floor.
- **Rewording:** the behaviour tests accept a rewrite that leaves behaviour
  unchanged (F-n, L-n). A byte or text pin rejects it.

## 5. Proposed workflow wiring for the replacement checks (not applied)

No workflow file is changed in this draft. The proposal has three parts.

### (a) A separate current-behaviour job in two workflows

Add the job below to `.github/workflows/ip-paid-expansion-entitlement-20261101.yml`
and `.github/workflows/ip-f19-login-floor-20261101.yml`. Make it a separate job
with no `if:`, so its result shows on its own and is not skipped when an
inherited pin step fails:

```yaml
  current-gameplay-behaviour:
    name: Forced update and login level floor behaviour (GCC and Clang, C++17/C++20)
    runs-on: ubuntu-24.04
    timeout-minutes: 15
    steps:
      - uses: actions/checkout@v4
        with:
          persist-credentials: false
      - name: Behaviour tests extracted from current src
        shell: bash
        run: |
          set -euo pipefail
          g++ --version | head -1
          clang++ --version | head -1
          python3 -B -m unittest discover -s tests -p 'test_ip_paid_expansion_behaviour.py' -v
          python3 -B -m unittest discover -s tests -p 'test_ip_login_group_behaviour.py' -v
          for cxx in g++ clang++; do
            for std in c++17 c++20; do
              "$cxx" "-std=$std" -O2 -Wall -Wextra -Werror -pedantic tests/f14_login_preserve_policy.cpp -o "/tmp/f19-$cxx-$std"
              "/tmp/f19-$cxx-$std"
            done
          done
```

### (b) Path triggers for both workflows

An edit to a replacement check, or to a source file it reads, should start the
job. Both workflows already list `src/IndividualProgression.cpp`,
`src/IndividualProgression.h`, `src/IndividualProgressionPlayer.cpp` and
`src/IndividualProgressionGroupPolicy.h`.

Both workflows lack:

```yaml
      - src/IndividualProgressionF14StageFloorPolicy.h
      - tests/test_ip_paid_expansion_behaviour.py
      - tests/ip_paid_expansion_behaviour_harness.cpp
      - tests/test_ip_login_group_behaviour.py
      - tests/ip_login_group_behaviour_harness.cpp
```

The paid workflow also lacks:

```yaml
      - src/IndividualProgressionF14LoginPolicy.h
      - tests/f14_login_preserve_policy.cpp
```

The F19 workflow also lacks:

```yaml
      - src/IndividualProgressionExpansion.cpp
      - src/IndividualProgressionExpansionPolicy.h
```

### (c) The C3/F14 workflow

`.github/workflows/ip-combined-c3-f14-partial-login-20261031.yml` runs the
aborting C3 module on current heads. The same `test_ip_login_group_behaviour.py`
line can go in a new job there, with the same paths.

### Later, only after CS01 review, and as its own change

The current-head steps would stop running F1, L1 and the C3 module. That
change would land together with (a) to (c). F1, L1 and L3 to L5 would stay
exactly as they are in their files, and in the historical replay workflow,
where they pass. L2 still passes and needs no change. This draft does none of
it.

## 6. Suite counts

Each `tests/test_*.py` file was run separately with
`python3 -B -m unittest discover -s tests -p <file>`.

| Tree | Files passing | Files failing | Failing set |
|---|---|---|---|
| #202 `5459f255` (baseline) | 34 / 70 | 36 | the 36 files reported in #202 |
| This branch | 34 / 70 | 36 | identical lines to #202 |

No `test_*.py` file was added, so the counts cannot move. The 36 inherited
failing files and the 14 import-aborting modules are unchanged, with no waiver.

## 7. Behaviour this draft does not cover

- **What `GrantAttunements` grants.** The items, the mail fallback and the
  limit cap are behind AutoAttune, which defaults to OFF. #201 records only
  that the forced update calls it once with the new stage.
- **A missing quest template.** The forced update's `if (!quest) continue;`
  skip is not exercised, because the stand-in has every template 66001–66018.
  The real data has them all (`data/sql`).
- **Real Core quest calls and persistence.** `AddQuest`, `CompleteQuest`,
  `RewardQuest`, `RemoveRewardedQuest` and saving to the database are
  stand-ins. No database is used.
- **The rest of `OnPlayerLogin`.** Only the bot and excluded-account branch,
  plus the identity prefix, is extracted. The order relative to the rest of
  login, and the normal-account starting-stage writes, are outside this scope.
- **Levels above 80.** They are not in the matrix.
- **Real Playerbots.** The F14 preserve and TBC floor paths use stand-in
  `RandomPlayerbotMgr` and session objects.
- **Native builds and servers.** No native Worldserver build, server, Core
  pin or gameplay run.
