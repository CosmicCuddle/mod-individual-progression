# Paid expansion: behaviour tests for ordinary gameplay

Test-only. No runtime code, configuration, SQL or default changes. The existing
`tests/test_ip_paid_expansion_source.py` is left exactly as it is, including its six
failing checks, until it is reviewed.

Files:

- `tests/ip_paid_expansion_behaviour_harness.cpp`
- `tests/test_ip_paid_expansion_behaviour.py`

Run:

```bash
python3 -B -m unittest discover -s tests -p 'test_ip_paid_expansion_behaviour.py'
```

## Part 1: behaviour

The runner copies the real functions out of the current source and compiles them with
stand-ins for Player, Group, account checks, quest templates, attunement grants and the
character database. It builds with every C++ compiler it finds, in C++17 and C++20.

Expected results come from a separate model in the harness, written from the comments in
`conf/individualProgression.conf.dist` (`IndividualProgression.PaidExpansion.*`,
`EnforceGroupRules`, starting stages). The model never calls the code under test.

### 1. Stage reads and automatic progression

Matrix: flag OFF, flag ON with IP disabled, both OFF, flag ON; progression limits 0, 7, 12,
13 and 18; three sets of starting stages; normal, bot and excluded accounts; Human, Blood
Elf and Draenei; Warrior and Death Knight; every stored purchase bit; stages 0 to 18; in
and out of the world.

- **Flag OFF (the default):** the effective stage is the earned stage, and both eras count
  as owned. Automatic progression is never refused for payment. `hasPassedProgression`
  and `isBeforeProgression` match the earned stage and the server limit. Stored purchase
  bits have no effect.
- **Flag ON with IP disabled:** behaves as OFF.
- **Flag ON:** this is the only case where results change.
  - A normal account at stage 13 without Wrath counts as stage 12.
  - Automatic progression to 8 or above needs TBC, and to 14 or above needs Wrath.
  - Bot and excluded accounts keep their access, as do Death Knight, TBC-race and
    server starting stages, and characters at stage 14 or above.
- **`UpdateProgressionState`:**
  - it only raises the stage, never past the limit, and never into an era the character
    doesn't own;
  - it never grants attunements;
  - quests outside the progression range are untouched.
- **Account-wide reads:** with the flag OFF, the unlock read is the plain account maximum,
  with no extra database query.

### 2. Forced progression update

`ForceUpdateProgressionState` is used by the GM command and by group sync. Matrix: flag
OFF and ON, IP enabled and disabled, every account type, stored purchase bits, a missing
quest template, in and out of the world, every pair of stages from 0 to 18.

- **Exact stage:** the result is exactly the requested stage, raising or lowering it, and
  the paid flags are not consulted. A forced update is not an automatic grant. A missing
  template is skipped, and unrelated quests are kept.
- **Attunements:** it asks for attunements exactly once, for the requested stage. What
  they contain is AutoAttune's scope (default OFF) and is not tested here.
- **Outside the world:** a character that is not in the world is left alone.
- **F14 stage floor (default OFF):** only a write into Vanilla for a login-verified Blood
  Elf or Draenei headless RandomBot that has already earned stage 8 or above is refused.
  Every other combination writes normally.

### 3. Group invitation (`OnPlayerCanGroupInvite`)

Every pair of 56 player variants, each combining one of stages 0, 7, 8, 12, 13, 14 and
18, Human or Blood Elf, a normal or bot account, and unpaid or fully paid. Each pair is
tested with no group, an offline member and 12 different online members. It is also
tested with IP on or off, enforcement on or off, the flag on or off, and limits 0, 12 and
13.

- **Enforcement OFF (the default) or IP disabled:** the invite is allowed.
- **Enforcement ON:**
  - the inviter, the invitee and every member must share an expansion, compared on
    effective stage;
  - TBC races never join a Vanilla group;
  - stages above the limit never group;
  - an offline member, or an invitee who can't be found, refuses the invite.
- **No stage writes:** an invite never changes a stage.

### 4. Group acceptance (`OnPlayerCanGroupAccept`)

The same variants, with the leader offline, the leader alone, an online member, or an
offline member.

- **Enforcement ON:** the joiner, the leader and the members are compared on effective
  stage, and no stage is written. An offline leader or member refuses.
- **Enforcement OFF:**
  - acceptance is allowed;
  - a bot or excluded joiner is moved to the leader's earned stage, the raw stage even
    with the flag ON;
  - a normal account is never moved;
  - an offline leader means no move.
- **IP disabled:** acceptance is allowed and nothing is written.

### 5. Progression sync (`GroupScript::OnAddMember` → `SyncBotsProgressionToLeader`)

A normal leader, or a bot or excluded leader, with three members drawn from a pool of
stages, races and account types. One member is optionally offline. Tested with IP on or
off, enforcement on or off, the flag on or off, and limits 0, 12, 13 and -1.

- **When nothing is synced:** if IP is disabled, the leader is a bot or excluded account,
  or the added member can't be found.
- **Enforcement OFF:**
  - each online bot or excluded member is moved to the leader's earned stage, the raw
    stage even with the flag ON;
  - a stage-0 leader moves nobody;
  - normal members and offline members are never moved.
- **Enforcement ON:**
  - the reference is the leader's effective stage, so an unpaid stage-13 leader syncs
    bots to 12;
  - only members in the same expansion as the leader are moved, and none already at that
    stage;
  - a stage-0 leader moves Vanilla bots to 0;
  - limits that are negative, too large, or below the leader's stage stop the sync.
- **F14 group floor (default OFF, enforcement OFF only):** a login-verified Blood Elf or
  Draenei headless RandomBot at stage 8 or above is not synced into Vanilla.

### Current behaviour worth a decision (not changed here)

- **IP disabled:** `ForceUpdateProgressionState` writes even when IP is disabled. It checks
  only that the character is in the world. Its callers check `enabled` themselves; the
  harness records this as current behaviour.
- **No-op syncs with enforcement OFF:** a bot already at the leader's stage is still
  rewritten. Its hidden quests are removed and re-added, and attunements are asked for
  again. With enforcement ON this no-op is skipped.

### Results

| Compiler | C++17 | C++20 |
|---|---|---|
| GCC 13.3 | 19,445,294 checks, 0 failures | 19,445,294 checks, 0 failures |
| Clang 18 | 19,445,294 checks, 0 failures | 19,445,294 checks, 0 failures |

GCC 13.3 C++20 with AddressSanitizer and UndefinedBehaviorSanitizer: 19,445,294 checks,
0 failures. The existing `tests/test_ip_paid_expansion_source.py` still reports the same
six failures (48 tests).

24 deliberately broken copies of the source were run, using GCC 13.3 in C++20. The tests
caught 23. The 24th, which lets `UpdateProgressionState` take any changed stage instead
of only a higher one, cannot change behaviour, because its loop starts at the current
stage and never runs for a lower one.

Caught:

- **Paid feature:**
  - the flag ignoring IP's own switch;
  - the stage-13 cap removed;
  - automatic progression no longer gated on payment;
  - a forced update gated on payment;
  - the Death Knight starting stage ignored;
  - excluded accounts treated as normal;
  - the OFF account read querying the database.
- **Stage reads and forced updates:**
  - the progression limit ignored in `hasPassedProgression`;
  - a forced update no longer asking for attunements;
  - a forced update keeping higher stages;
  - the F14 stage floor removed.
- **Sync:**
  - OFF sync using the effective stage;
  - ON sync using the raw stage;
  - same-stage bots rewritten under enforcement;
  - a stage-0 leader followed with enforcement OFF;
  - human members synced;
  - a bot leader followed;
  - sync running with IP disabled.
- **Invite and accept:**
  - the invite comparing the invitee's raw stage;
  - the invite skipping offline members;
  - the invite ignoring IP's switch;
  - acceptance comparing the joiner's raw stage;
  - acceptance moving human joiners.

### Limits

- **Stand-ins:** these compile the real functions against stand-ins, not a native server
  build. There is no worldserver, database, configuration file or client.
- **Not covered:**
  - the GM command that calls the forced update (`cs_individualProgression.cpp`);
  - the contents of AutoAttune;
  - purchases and receipts;
  - the database rows behind the flag-ON account read.
- **Account and session checks:** the account classification, the F14 identity cache and
  the headless session flag are stand-ins.

## Part 2: provenance

This part records where the tests come from and why the older checks fail. It says
nothing about gameplay.

**Extracted code** comes from the working tree at test time, with nothing pinned:

- `src/IndividualProgression.cpp`:
  - `GetPlayerProgressionFromQuests`, `hasPassedProgression`, `isBeforeProgression`;
  - `UpdateProgressionState`, `ForceUpdateProgressionState`, `isNormalAccount`;
  - `BlocksF14VerifiedStageFloorDowngrade`, `ShouldSkipF14VerifiedRandomBotGroupDowngrade`;
  - `SyncBotsProgressionToLeader`.
- `src/IndividualProgressionExpansion.cpp`:
  - the anonymous-namespace helpers;
  - `IsPaidExpansionActive`, `GetConfiguredStartStage`, `GetExpansionFacts`;
  - `GetEffectiveProgression`, `IsAutomaticGrantAllowed`, `HasExpansionEntitlement`;
  - `GetAccountEffectiveProgression`.
- `src/IndividualProgressionPlayer.cpp`: `OnPlayerCanGroupInvite`,
  `OnPlayerCanGroupAccept` and `GroupScript::OnAddMember`.
- `src/IndividualProgression.h`: the `ProgressionState` enum.

The policy headers are included unchanged. The quest stand-in follows
`data/sql/world/base/player_progression.sql`, which defines hidden quests 66001 to 66018
and no 66000.

**The six failing checks** in `tests/test_ip_paid_expansion_source.py` compare against
the pre-merge parent `5fe0f910` and fixed file hashes. They fail because of later,
separately reviewed work, not because of a paid-expansion change:

| Check | Why it fails now | Introduced by |
|---|---|---|
| `test_protected_files_unchanged`, `IndividualProgressionSpells.cpp` | the Grim Hunter pet and spell import, and the profession short-circuit | `875a4316`, `7562a526` |
| `test_protected_files_unchanged`, `IndividualProgression_loader.cpp` | Borean Tundra script registration | `aad70048` |
| `test_protected_files_unchanged`, Spells hash `6ee93e11` | same as above; the file is now `00b31b76`. The second pin, `cs_individualProgression.cpp` `278aaa48`, is never reached; that file is now `dce8e36d` | as above |
| `test_no_sql_or_data_or_script_dir_change` | 26 files under `data/`, `optional/` and the script directories changed: the Grimfeather upstream sync and its SQL and script staging, upstream content fixes (Desolace, Karazhan, Onyxia, Howling Fjord, Borean Tundra) and the Aqual Quintessence work, including the dated update `2026_12_05_00_aqual_quintessence.sql` | `fa8609ba`, `05ff032b` and the `merge(ip): stage …` series; `09a50da7` to `c806056c` |
| `AccessWiring.test_force_update_is_unchanged` | the default-OFF F14 stage-floor guard and the AutoAttune grant call were added to `ForceUpdateProgressionState` | `b2e91d3b`; `7c1087d1`, `43cb27c2`, merged in `0c2ce118` |
| `AccessWiring.test_only_documented_player_cpp_changes` | a ninth removed line, `if (!sIndividualProgression->enabled)` at the top of `OnPlayerLogin`, from the F14 disabled-login revoke | `8a84a12f` |

**Behaviour each failing check guarded, and where it is now tested:**

- **The four file-history checks** guarded review scope only: the paid change touched no
  unrelated file. They have no gameplay meaning and no behaviour replacement.
- **`test_force_update_is_unchanged`** guarded "a forced update is not gated on payment".
  Section 2 now tests that, and the `force_paid_gated` broken copy is caught.
- **`test_only_documented_player_cpp_changes`** guarded "group and account reads moved to
  the effective stage, and nothing else". Sections 1, 3 and 4 now test that, and the
  `invite_raw_target`, `accept_raw_era`, `accept_syncs_humans` and `account_off_queries`
  broken copies are caught.

Retiring, re-pinning or keeping the old checks is a separate decision. This change doesn't
make it.
