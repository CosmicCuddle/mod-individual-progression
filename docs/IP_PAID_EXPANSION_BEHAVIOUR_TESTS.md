# Paid expansion: behaviour tests for the stale source assertions

**Status:** DRAFT, test-only. No change to `src`, `conf`, `data`, workflows or the existing tests. Not native or gameplay evidence.

**Files:** `tests/test_ip_paid_expansion_behaviour.py` and `tests/ip_paid_expansion_behaviour_harness.cpp`.

**Run:** `python3 -B -m unittest discover -s tests -p 'test_ip_paid_expansion_behaviour.py' -v`

This file has two parts. **Behaviour** says what the new tests check and which documented rule each check comes from. **Provenance** records which old assertions failed and why. The two are kept apart on purpose: a provenance pin records review history, not gameplay.

## Behaviour

### How the tests work

The Python driver extracts the real code into include files and compiles it with the real policy headers (`IndividualProgressionExpansionPolicy.h`, `IndividualProgressionGroupPolicy.h`, `IndividualProgressionF14StageFloorPolicy.h`, `IndividualProgressionF14LoginPolicy.h`). It then builds with GCC and Clang, C++17 and C++20, `-O1 -Wall -Wextra -Werror -pedantic`, and runs each build.

| Source file | Extracted |
| --- | --- |
| `src/IndividualProgression.cpp` | `GetPlayerProgressionFromQuests`, `hasPassedProgression`, `isBeforeProgression`, `UpdateProgressionState`, `ForceUpdateProgressionState`, `BlocksF14VerifiedStageFloorDowngrade`, `ShouldSkipF14VerifiedRandomBotGroupDowngrade`, `SyncBotsProgressionToLeader` |
| `src/IndividualProgressionExpansion.cpp` | the purchase bit constants, `IsPaidExpansionActive`, `GetConfiguredStartStage`, `GetExpansionFacts`, `GetEffectiveProgression`, `IsAutomaticGrantAllowed`, `HasExpansionEntitlement` |
| `src/IndividualProgressionPlayer.cpp` | `OnPlayerCanGroupInvite`, `OnPlayerCanGroupAccept` |
| `src/IndividualProgression.h` | the `ProgressionState` enum |

**Stand-ins:** Player (quest status per progression marker), Group, the quest templates 66000–66018, the account checks, the purchase cache that `LoadPaidExpansionEntitlement` fills, `GrantAttunements` (records the call only) and the login-verified identity lookup.

**Expected values:** written from the conf comments and `docs/IP_PAID_EXPANSION_ENTITLEMENT_2026-11-01.md`, not computed with the policy headers. Flags stay default OFF in conf; the harness sets them per case.

### What is checked

**1. Ordinary gameplay with the flag OFF** (default; "Established progression is unchanged"):
- the effective stage equals the rewarded stage for every stage 0–18, for humans, Blood Elves, Death Knights and bot or excluded accounts, whatever purchase bits are stored;
- `hasPassedProgression` and `isBeforeProgression` follow the rewarded stage, and `hasPassedProgression` still honours `ProgressionLimit`;
- every automatic grant is allowed, and `UpdateProgressionState` raises the stage to the target, never lowers it, and never passes the limit;
- with IP disabled, the paid feature is never active, even if requested.

**2. The same reads with the flag ON**, so that the OFF checks are not vacuous:
- an unpaid stage 13 on a normal account counts as 12 (no Northrend), and cannot earn 14;
- a Wrath purchase, a stage of 14+, or a Death Knight start of 13 owns Wrath;
- buying TBC keeps stage 7, and the quest grant to 8 then succeeds; unpaid, it is refused;
- Kil'jaeden to 13 is earned without buying Wrath;
- bot and excluded accounts are never gated.

**3. Forced progression update** (a privileged override, "not gated"):
- it sets exactly the requested stage from every stage 0–18 to every stage 0–18, with the flag OFF and ON, paid or not, human or bot;
- it is not limited by `ProgressionLimit` (recorded as historical behaviour in the entitlement doc);
- it leaves exactly markers 1..stage rewarded, and calls `GrantAttunements` once with the new stage;
- it never writes a purchase;
- it does nothing for a player who is missing or not in world;
- the F14 stage floor is OFF by default: a verified headless Blood Elf RandomBot is lowered as asked. With the floor ON, only a write that would put an earned 8+ below 8 is refused and the stage is kept.

**4. Group invite and accept:**
- with `EnforceGroupRules = 0` (default), invite and accept are always allowed;
- with `EnforceGroupRules = 1`, the phases compare by effective stage. An unpaid 13 groups with TBC and not with a paid 13. TBC races are never in a Vanilla group, a stage above a nonzero limit is refused, and offline members or invitees are refused;
- accept never writes a human's stage, and with enforcement ON it never writes anyone's;
- with enforcement OFF, a bot or excluded joiner syncs to the leader's **raw** stage, so an unpaid 13 leader gives 13 even with the flag ON;
- an offline leader keeps membership with no sync when OFF, and is refused when ON;
- with IP disabled, both are allowed and nothing is written.

**5. Bot progression sync to the leader:**
- with enforcement OFF, bots take the leader's raw stage; a stage-0 leader is skipped;
- with enforcement ON, bots take the leader's effective stage if they are in the same phase and within the limit, and are left alone otherwise;
- human members and the leader are never written, and no purchase is written;
- there is no sync when IP is disabled, with no group, with no leader or an offline leader, or with a bot or excluded leader.

### Results

| Check | Result |
| --- | --- |
| Builds | 4 (GCC 13.3 and Clang 18, C++17 and C++20) |
| Checks per build | 565,746 |
| Failures | 0 |
| GCC ASan + UBSan | clean |

**Mutation check (scratch only):** 26 broken copies of the real source were built. All 26 were caught. Each removed or changed one of:
- the 13→12 cap;
- the effective read in `hasPassedProgression` and in `isBeforeProgression`;
- the automatic-grant gate;
- either half of `IsPaidExpansionActive`;
- in the forced update: an added paid gate, an added limit clamp, the marker removal, the attunement call, and the floor option check;
- the invite target read, the offline-member refusal in invite, and the OFF early return in invite;
- the accept joiner and leader reads, the raw OFF sync, and the human exclusion in accept;
- in the sync: the raw/effective selection (both directions), the human exclusion, the ON era check, and the OFF stage-0 skip;
- the Wrath purchase bit, the bot exemption, and the Death Knight start privilege.

### Not covered

- `GetAccountEffectiveProgression` (Death Knight and TBC-race creation, the Outland start zone). It reads the character database and needs a separate DB stand-in.
- Purchases, receipts, the login reminder, the 10259 quest gates and the config load lifecycle. These are covered by the existing source and policy tests.
- Native compile, a running server, and the stored `character_settings` row.

## Provenance

### The six stale failures

These are in `tests/test_ip_paid_expansion_source.py`, at IP master `b7d1eaf2` and at #197 `17e81f27`. The file is identical in both. The six failures come from four test methods. Both pin against PR 20's parent `5fe0f9105d55d249aa55a25510d3fa23e3d84148`, which later reviewed work has moved past.

| # | Old assertion | Why it fails now | What replaces it |
| --- | --- | --- | --- |
| 1 | `AccessWiring.test_force_update_is_unchanged` | It freezes the body of `ForceUpdateProgressionState` at the parent. The default-OFF F14 stage-floor guard and the `GrantAttunements` call were added later. | Behaviour section 3. The rule it protected was "the paid feature does not gate forced updates". |
| 2 | `AccessWiring.test_only_documented_player_cpp_changes` | It allows only eight paid edits and four F19 removals in `IndividualProgressionPlayer.cpp` relative to the parent. Later F14 login work and upstream merges rewrote other hooks, such as `OnPlayerLogin` and `OnPlayerCanTeleport`. The first line it rejects is the old `if (!sIndividualProgression->enabled)` at the start of `OnPlayerLogin`. | Behaviour section 4 covers the group invite and accept reads: effective in the ON comparisons, raw in the OFF writes. The two account-ceiling reads are not covered (see above). |
| 3–5 | `Provenance.test_protected_files_unchanged` (three subtests) | `src/IndividualProgressionSpells.cpp` and `src/IndividualProgression_loader.cpp` changed after the parent. The Spells blob pin `6ee93e11` is now `00b31b76`. The `cs_individualProgression.cpp` pin `278aaa48` (now `dce8e36d`) is never reached, because the Spells pin fails first. | None. These record review history, not gameplay. |
| 6 | `Provenance.test_no_sql_or_data_or_script_dir_change` | Later reviewed work changed `data/sql` and the script directories after the parent. | None, for the same reason. |

### Policy for this draft

- The old file, its pins and its workflow are **left as they are**, pending CS01 review. Retiring them, re-pinning them to the chosen tuple, or splitting the provenance pins from the behaviour checks is CS01's decision.
- No new workflow is added. Hosted CI was not dispatched.
- The hosted workflow `ip-paid-expansion-entitlement-20261101.yml` also pins Core `8daffdab`, Playerbots `e88cc409`, Naxx `80e9de1c` and the cs blob `278aaa48`. Those pins are part of the separate tuple decision and are not changed here.
