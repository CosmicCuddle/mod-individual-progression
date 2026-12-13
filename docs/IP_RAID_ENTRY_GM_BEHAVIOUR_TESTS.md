# Raid entry and GM command behaviour tests (packages R and G), 13 December 2026

Test-only. No runtime source, config, SQL, data or existing test or workflow is changed. Approved by the owner through CS01 (coordination issue #80, comment 7662659279) on the exact parent `f3e2ac3bfce6337f935b48cb0f447f27cfbb164f` (IP #208).

## What runs

| Package | Real code run | Harness | Checks |
|---|---|---|---|
| R | `onyxia_entrance_trigger::OnTrigger`, `gobject_naxx40_tele::OnGossipHello`, `OnPlayerBeforeTeleport` (maps 249 and 533), `canEnterVanillaRaidAt80`, `hasPassedProgression`, `GetPlayerProgressionFromQuests`, `isNormalAccount`, `isAttuned` | `tests/ip_raid_entry_behaviour_harness.cpp`, driven by `tests/test_ip_raid_entry_behaviour.py` | 99,396 per build |
| G | `CheckProgressionAchievements`; the `.ip get`, `set`, `setbot`, `setrep`, `tele` and `attune` handlers; `IndividualProgressionGmCommandAccessPolicy.h`; `IndividualProgressionExpansionPolicy.h`; `GetPlayerProgressionFromQuests`, `isNormalAccount`, `isAttuned`; and the command table's security levels | `tests/ip_gm_command_behaviour_harness.cpp`, driven by `tests/test_ip_gm_command_behaviour.py` | 8,292 per build |

- **Builds:** each package builds with GCC and Clang, C++17 and C++20, with `-Wall -Wextra -Werror -pedantic`.
- **Extraction:** functions are cut out by anchored, balanced-brace extraction. An anchor that is missing or appears twice fails the test.
- **Teleport hook:** it is reduced to the statements that can run for maps 249 and 533. Every other top-level statement must be an `if` gated on another map, with no top-level `else`, or extraction is refused.
- **Stand-ins:** Player, Group, ChatHandler, WorldSession, PlayerIdentifier, the account checks (which read the auth DB in Core), the instance template table and the module log. The IP side effects (stage write, phasing, adjustments, attunement, account reputation, achievement removal) are recorders.
- **Paid and F14 floor predicates:** these stand-ins follow their documented rules. The real predicates and the stage write are covered by package #201 (`tests/test_ip_paid_expansion_behaviour.py`).

## Where the expected results come from

They are written in the harnesses from documents, not from the extracted code:

- **conf comments:**
  - `AllowVanillaRaidAccess` (level 80 vanilla access; excluded accounts already have it; default 0);
  - `RequireNaxxStrathEntrance` (Stratholme first, before the EPL crystal, only when 1; default 0);
  - `EnableSetRepCommand` (default 0);
  - `LimitedSetRepCommand` (default 1; Aldor, Scryers and Brood of Nozdormu need Honored even when 0; the faction list is the one in `cs_individualProgression.cpp`, to which the comment points);
  - `sharedFactionIdsRegex` (the valid ids).
- **Upstream commit `cc9216cd`** (Vezajin, upstream PR #330, in master through the 2026-12-01 sync `fa8609ba`):
  - excluded accounts bypass progression but still need the keys, also in the teleport hook, "so summons cannot bypass the attunement";
  - level 80 vanilla access is progression 18, an excluded account or `AllowVanillaRaidAccess`;
  - levels 71–79 stay outside both raids;
  - level 80 enters the WotLK versions without vanilla keys;
  - the rune stone checks each member.
- **The teleport hook's documented rules:** 10 Heroic is the 40-player version, and its key is checked only when entering the map.
- **`ProgressionState` and `ProgressionAchievements`:**
  - stage 13 opens WotLK, so a level ≤ 70 normal account at stages 13–17 is past the 40-player versions, while stage 18 may return;
  - lowering a stage takes back the boss achievement of each stage undone.
- **`docs/IP_GM_SELF_AUDIT_CS01_2026-11-01.md`:** the owner rule and manual acceptance steps 1–6:
  - self-only `.ip get`; selection ignored; other name refused, own name accepted;
  - GM or console by name or selection; console without a target refused;
  - unchanged raw line; paid ON shows earned 13 / current 12 for an unpaid 13;
  - `.ip set` warns and logs only when an era is newly gained, never for a repeated set, an owned era or a bot, and writes no purchase flag;
  - GM tele requires raw < 13; bots and excluded accounts keep the old behaviour.
- **`docs/IP_GM_COMPOSED_REVIEW_2026-11-01.md`:**
  - set and tele use a supplied identifier before the selection;
  - unavailable, offline or unloaded targets fail before any write;
  - setbot, setrep and attune refuse a console session or absent player first.

## Controls

`tests/ip_raid_entry_gm_controls.py` edits scratch copies of `src/` and `conf/` and re-runs one harness. The repository is never modified. There are 43 controls, all giving the expected result:

- **R: 18 breakages.** Every clause of `canEnterVanillaRaidAt80` dropped or weakened; the hook's level bracket, inside-map key check, excluded-account key checks and bot exemption; an Onyxia check moved outside the Onyxia block (refused by the extraction); the trigger's level minimum, level-80 amulet check and group difficulty; the rune stone's distance and map guard, `RequireNaxxStrathEntrance`, level-80 access, member 71–79 check and attunement.
- **G: 19 breakages.** The get lookup, selection and paid line; stage 11; the floor refusal moved after the achievement clean-up; the current stage's achievement kept; a paid warning for an owned era; no re-phasing; selection winning over a name; setbot writing normal accounts or ignoring the floor; tele at raw 13, without the amulet, or setting the grouped target alone; setrep's Honored rule, friendly threshold, disabled switch and team lists; attune refusing `bt`.
- **6 harmless rewrites** (reordered clauses and lookups, an unrelated map check added to the hook, a reordered faction list, edited comments and wording) still pass.

## Owner decisions pending (recorded, not asserted)

The owner asked for these to be recorded separately as decisions pending, not as pass/fail expectations. No test asserts them, and no correction is proposed. They were found by reading the source of `f3e2ac3b`; no in-game check was made.

1. **Excluded accounts at level ≤ 70 are checked differently at the entrances and in the hook.**
   - The Onyxia trigger and the rune stone apply the level-50 minimum (Onyxia) and the "stage 13–17 too high" rule without asking whether the account is excluded.
   - The trigger then does not switch such a player to the 40-player difficulty, and the rune stone does not teleport them.
   - The teleport hook exempts excluded accounts from progression and asks only for the key, so a summon admits them.
2. **The rune stone teleports every bot member of the group** whatever its level, distance or map. Human members must be allowed, within 30 yd and outside map 533. This was already upstream before `cc9216cd`.
3. **`.ip tele` has no level-80 route**, even with `AllowVanillaRaidAccess = 1`.
   - After the command, the target's teleport still passes through `OnPlayerBeforeTeleport`, which can refuse it. For example, a normal level-45 character with the Amulet: the command accepts it, the hook needs level 50.
   - The command returns success and the GM gets no message.
4. **`.ip setbot` writes every non-normal member, including excluded human accounts**, though its message says "RND bots". The same filter is upstream.
5. **`.ip setrep` is registered `SEC_GAMEMASTER`**, while its conf comment says "Enable the .ip setrep command for normal AND gm accounts". It is the same upstream (`42c9a328`, `dd96f2b7`).

### Also left unasserted (not documented either way)

- **GM members outside the level bracket at the rune stone** are allowed by its member check, while a GM using the stone themselves is refused outside the bracket. The bracket is level ≤ 70, or level 80 with vanilla access.
- **At level ≤ 70, the Onyxia trigger lets stage 18 override the level-50 minimum**, while the hook keeps it. A stage-18 character below level 50 is not an ordinary state.
- **Bot accounts at the Onyxia trigger.**

## Limits and native gaps

This does not cover:
- the AreaTrigger and gameobject script bindings in `data/sql/world/base/dungeon_onyxia.sql` and `naxx40_gameobjects.sql`;
- Core map entry, access requirements, instance binds, and what Core does after the trigger returns `false`;
- whether `TeleportTo` completes;
- account regexes loaded from the auth DB;
- the SQL behind achievement removal and account reputation;
- the chat command parser (`Optional<PlayerIdentifier>`, numeric first arguments) and real RBAC;
- Playerbots;
- paid mode ON in the entry code. Entry uses the effective stage, which is package #201's coverage.

`.ip pet` and `.ip pvp` are not covered.

All of these remain native or in-game gates.

## How to run

```bash
python3 -B -m unittest discover -s tests -p 'test_ip_raid_entry_behaviour.py' -v
python3 -B -m unittest discover -s tests -p 'test_ip_gm_command_behaviour.py' -v
python3 -B tests/ip_raid_entry_gm_controls.py
```

The workflow `.github/workflows/ip-raid-entry-gm-behaviour.yml` runs all three on pull requests that touch these sources or tests.
