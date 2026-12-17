# Custom Modifications Register — Individual Progression fork

**Owner:** CosmicCuddle  
**Scope:** Custom source changes and planned IP-owned features in CosmicCuddle's Individual Progression fork, with external module dependencies recorded separately. This is **not** a complete inventory of the installed server.  
**Last reviewed:** 2026-10-30  
**Authority:** CosmicCuddle's approved gameplay rules; coordination Issues are the two-way decision log.  
**Operating rule:** Update this register for every proposed or implemented IP customization. Review it and actual owner source before upstream integration. Keep retired entries, and distinguish requested behaviour, committed source, passing builds, owner-reported game tests, verified live binaries and merged releases.

## IP-GROUP-SAFETY-002-INTEGRATION — Offline-leader no-stage0 port to combined Hunter/grouping (DRAFT)

| Field | Record |
| --- | --- |
| Intended behaviour | On combined Hunter+grouping candidate `OnPlayerCanGroupAccept`, never treat unavailable/offline group leader as legitimate stage0. OFF → allow join with no guessed progression write; ON → fail closed with no write. Real online-leader rules remain exactly as #10. |
| Owner/coordination | CosmicCuddle; CS02 review C3 [Issue #11](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11); Information grouping decision [Issue #10](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/10). Independently developed original-code fix in [DRAFT #15](https://github.com/CosmicCuddle/mod-individual-progression/pull/15), this is a **semantic integration port**, not replacement. |
| Owning component/branch | `CosmicCuddle/mod-individual-progression` branch `integration/hunter-grouping-offline-leader-guard-20261031`, stacked on original combined Hunter/grouping [DRAFT #10](https://github.com/CosmicCuddle/mod-individual-progression/pull/10) exact `d3688e243a24441438eaff7b3488b05f41614deb`. |
| Executable source | Only `src/IndividualProgressionPlayer.cpp` `OnPlayerCanGroupAccept`: check leader non-null/in-world before stage access. Preserve Hunter `IndividualProgressionSpells.cpp`, grouping `IndividualProgression.cpp`, group policy and GroupScript. |
| Supporting source | [Detailed review/rollback](IP_COMBINED_HUNTER_GROUP_OFFLINE_LEADER_PORT_2026-10-31.md), `tests/test_ip_combined_offline_leader_guard.py`, strict integration source/static-C++ CI. |
| Config / SQL / DBC / client | No new switches, SQL/DB schema, DBC or client patches; only existing `IndividualProgression.Enable` and `EnforceGroupRules`. |
| Risks | The pinned PB accept action checks for an online leader, so this mainly addresses excluded-account or alternate-accept-path edge cases; some legitimate online-guild/offline-leader group acceptance remains fail-closed with enforcement ON; special Core group types, direct Playerbots `AddMember` bypass, normal online-leader downgrades, F14 stage8+ floor and PB `ResetQuests` outside scope. Actual owner installed versions and config unknown. |
| CI / runtime status | Dedicated child source/policy checks succeeded at previous head `55b2fbfc` ([run #41196812266](https://github.com/CosmicCuddle/mod-individual-progression/actions/runs/41196812266)); new six-file exact-head check must be rerun. Inherited #10 **frozen exact-five-file step** is branch-scoped to original #10 only; Hunter/group regression steps run on all relevant child PRs. #16 separately verifies original Hunter/engine/policy blobs, source and step-only scoping. At any approved merge of #16 into #10, rebaseline #10's frozen path/source assertion under review; it will otherwise correctly fail. Parent combined Worldserver pinned compile known successful; this updated executable source has **not** been newly proven compiled/linked or tested in game. Owner explicit test approval required after actual backups/source match. |
| Merge / rollback | Do **not** blindly merge this with #3/#10/#15 or overwrite the earlier source/register; reconcile all tested custom changes via a later approved combined release. Branch revert for source; character/group DB snapshots for lost stage markers. No live source, binaries, data or server changed. |

## IP-HUNTER-001 — Preserve same-pet Hunter autocast across rank reconciliation

| Field | Record |
| --- | --- |
| Feature | Retain native Hunter pet autocast ON or OFF during legal *same-loaded-pet / same-ability-chain* rank replacement by Individual Progression |
| Intended behaviour | Keep prior native ON/OFF and valid action-bar placement; preserve IP's family/progression rules; no transfer between pets or nonmatching spells; preserve native default for freshly learned spells |
| Decision / authority | [CosmicCuddle's explicit 2026-10-30 approval](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/3#issuecomment-6524119930) for **this narrow behaviour**, not A02 stored-preference replay or permission to deploy |
| Owning component | CosmicCuddle **Individual Progression fork**, Hunter spell reconciliation and PetScript/PlayerScript callbacks |
| Proposed branch | `fix/hunter-autocast-rank-continuity-20261030` based on `develop/cosmic-ip` |
| Protected source ref | `baseline/installed-ip-dd96f2b-2026-10-30` at historical IP commit `dd96f2b77e3ebfa2a4726bf785525ba133f1ab61` (name is a historical snapshot; **actual running IP revision unverified**) |
| Review PR | [DRAFT PR #1](https://github.com/CosmicCuddle/mod-individual-progression/pull/1), **OPEN / UNMERGED** as at this review |
| Affected implementation file | `src/IndividualProgressionSpells.cpp`: Hunter `reconcile` path, bounded delayed-pet event identity check, Hunter-only post-loading recovery |
| Supporting files | Hunter review document, source regression checker, static CI workflow and full-build CI workflows in DRAFT PR #1 |
| Core APIs | `Pet::m_spells`, `m_autospells`, `ToggleAutocast`, `unlearnSpell`, `learnSpell`, `CharmInfo` action bar, pet GUID/CustomData, `PlayerScript::OnPlayerAfterUpdate`. Historical [core ref](https://github.com/Grimfeather/azerothcore-wotlk/tree/b7f06a16ac7120b5abc2e8d3f96a94265a363224) only; verify installed implementation |
| Playerbots interactions | Existing `isBotAccount` exclusion is retained; verify exact installed Playerbots/core and that updates do not add bot regressions |
| Config dependencies | Existing `IndividualProgression.Enable`, VanillaHunterPets and individual progression gates; **no new config key proposed** |
| SQL / database | Existing native `pet_spell` autocast state and action bar persistence; **no SQL/schema changes proposed**. Real schema and loaded settings not inspected |
| DBC / client-patch | No new patch proposed; actual installed spell-chain/DBC data and WotLK client response must be verified |
| Risks | Unexpected rank chains; multiple/stale spell and autocast entries; action-bar ghost slot; packet timing; async pet-load races; prolonged loading; per-tick hook overhead; cross-module dependencies; owner core API drift |
| Tests completed | Source preservation checks; verified pinned native Worldserver [CI 41073281260](https://github.com/CosmicCuddle/mod-individual-progression/actions/runs/41073281260) and owner-source-matched full Worldserver [CI 41084770943](https://github.com/CosmicCuddle/mod-individual-progression/actions/runs/41084770943) both PASSED. On 2026-10-30 CosmicCuddle reported a successful **local** Worldserver build after updating Core/Playerbots and a working Wolf Bite Rank 8 in-game before Molten Core. Do not infer every autocast edge case passed. |
| Tests outstanding | Controlled autocast **ON and OFF across actual same-chain rank replacements**, stable swapping two distinct pets, relog/save, delayed pet loading, correct client bar packets and Playerbots/Warlock regression on the updated owner's environment. Initial Bite-rank correctness alone is not proof of every case. |
| Rollback prerequisites | Verified backup of source, binary, configuration and **test pet/character DB state** before gameplay tests; known-good version / restore exercise. Revert a draft branch before merge, or a separately approved release rollback if ever deployed |
| Live status | **Owner reports successful local build and positive initial in-game testing** after preparing installation, but the running executable/source fingerprint has not been independently verified. **OPEN DRAFT PR #1 UNMERGED.** Owner locally tested Hunter source commit f0044987cc2d6f0b73c1cd25d17012a26a764beb on branch hunter-autocast-test. |
| Blockers | [Coordination #3](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/3), [#4](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/4); remaining direct autocast acceptance cases, exact running-binary evidence and owner's approval before merge or future deployment |

### Never conflate with other features

- **P1:** restoring a persisted setting requires fresh post-combat display-only current-pet prompt and separate protected human apply click.
- **K1:** different pets—even with the same displayed name—retain separate settings. Runtime pet GUID or recycled PetNumber is not a durable identity/provenance guarantee.
- **D18:** in-combat prearmed Pet A→B protected execution remains forbidden.
- **A02/N-Core:** separate addon-side saved preference research is not delivered or authorised by this in-place IP rank continuity rule.
- Existing commented Cower and other `keepId=0` removal-only lines are not granted or transformed into learned spells.


## IP-GROUP-001 — Expansion-based EnforceGroupRules (EXPERIMENTAL DRAFT CODE)

| Field | Record |
| --- | --- |
| Intended behaviour | Keep the existing config switch: **0 = OFF** (original grouping and bot sync); **1 = ON** (same **effective expansion**, not exact raid tier). Vanilla stages **0–7**, TBC **8–12**, WotLK **13–18**; distinct raid tiers within a single expansion can group. Do not alter human characters' stages to make them eligible. |
| Race exception | When enforcement is ON, Blood Elves and Draenei cannot join Vanilla groups, including human characters; **humans are never concealed**. Whether this must also apply with enforcement OFF has not been separately selected. |
| Owner rule | CosmicCuddle's 2026-10-30 instruction, recorded in [Coordination #10](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/10). Separate from **rndbot-only visibility and starting tier floor** in #9. |
| Branch / owning component | Isolated **`feature/expansion-group-rules-20261030`** development branch from `develop/cosmic-ip`, preserving Hunter DRAFT PR #1 separately. IP fork only. |
| Changed implementation files | **`src/IndividualProgressionGroupPolicy.h`** new pure policy; **`src/IndividualProgressionPlayer.cpp`** invitation and acceptance paths with **no progression quest mutation until successful member add when ON**; **`src/IndividualProgression.cpp`** group-add sync eligibility and recorded tier. Existing GroupScript::OnAddMember is reused. No Hunter spell files changed. |
| Source/test documentation | [Detailed review](EXPANSION_GROUP_RULES_REVIEW_2026-10-30.md), `tests/group_expansion_policy.cpp`, `tests/check_group_expansion_source.py`, `.github/workflows/ip-expansion-group-policy.yml`. Draft branch created after the documentation-only PR #2 merged into protected develop. |
| Source ref / dependencies | Recorded rewarded-quest stage defines expansion; `ProgressionLimit` disallows **over-cap stages** rather than reclassifying their expansion. Existing stage/race enum values are static-asserted. Group lookups use existing Core script hooks. Updated owner Core/Playerbots commits and Worldserver compile compatibility are not independently verified. |
| Config / SQL / DBC / client | **Existing** `IndividualProgression.EnforceGroupRules` only, 0/1; no added config key or config value changed. No SQL/schema, DBC, client patch or production modifications. |
| Direct group-add bypass (BLOCKER) | [Source-backed audit](EXPANSION_GROUP_ADDMEMBER_BYPASS_AUDIT_2026-10-30.md): pinned Playerbots `GroupInviteOperation`, arena group creation and `BattleGroundJoinAction` invoke **`Group::AddMember` directly**, bypassing `OnPlayerCanGroupInvite` and `OnPlayerCanGroupAccept`. Current historical Core `Group::AddMember` offers no verified *pre-insert* IP veto; post-add callback cannot guarantee prevention. This DRAFT **does not enforce all bot-created groups** and must NOT merge as a global guarantee. Confirm owner Core/Playerbots versions, coordinate minimal approved Core seam or exhaustive Playerbots guard, then native build and game test. |
| Known incomplete dependency | F14 positive rndbot race-10/11 **tier-8 starting floor is NOT enforced by this grouping patch**. Its pure predicate is intentionally **unwired** pending verified RandomBot identity, spawn/login handling and cap safety. With enforcement OFF, legacy group sync remains including the tier-0 skip. When ON, online bot members **can now sync to a pre-MC stage-0 leader** and identical-stage no-op sync writes are skipped; this needs game validation. Also when ON, offline group members are handled **fail-closed** via persisted Group::GetMemberSlots (no DB quest reads); this can block inviting new players while any existing member is offline and needs owner acceptance testing. DO NOT MERGE until this interaction is resolved or separately authorised. |
| Tests completed / outstanding | Latest source-tested hosted [GitHub Actions run 41132972902](https://github.com/CosmicCuddle/mod-individual-progression/actions/runs/41132972902): **PASS** in C++17 and C++20, **3,681/3,681 stage/race/cap policy cases per standard** plus **20/20 static source-wiring checks**, read from the original job log. These verify original OFF-path hooks, enforced bot invitations, and post-add-only quest writes, but **do not cover direct Group::AddMember bypasses** or actual gameplay. Full native Worldserver build [run 41132972780](https://github.com/CosmicCuddle/mod-individual-progression/actions/runs/41132972780) was queued/pending at review; no native compilation outcome or deploy evidence. Actual owner Core/Playerbots compatibility, direct-add paths, offline group members and all in-client regressions are still required. |
| Status / rollback | **CODE COMMITTED ON ISOLATED DRAFT BRANCH, NOT MERGED, NOT DEPLOYED.** Not yet proven compiled or tested in game; do not run on production. Retain original protected develop/source and binary/config/character-data backups and plan branch-revert rollback before any later live test. |

## IP-F14-001 — Blood Elf/Draenei rndbots start in TBC (PLANNED, NO CODE)

| Field | Record |
| --- | --- |
| Intended behaviour | **Verified Random Bots (rndbots)** of race 10 Blood Elf or race 11 Draenei must **start at IP tier 8 (TBC)**, never be assigned Vanilla tiers **0–7**, and may progress through TBC/WotLK. Other race rndbots keep Vanilla eligibility. This is mandatory independently of the optional grouping setting. |
| Owner / reference | CosmicCuddle 2026-10-30; [F14 Issue #9](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/9), [grouping Issue #10](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/10). |
| Component / affected files | IP fork with reviewed Playerbots integration. src/IndividualProgressionPlayer.cpp::OnPlayerLogin presently assigns tier 0 to non-normal accounts level <=60; group accept can force a leader's stage; src/IndividualProgression.cpp::SyncBotsProgressionToLeader and ForceUpdateProgressionState can also write tiers below 8. Check rndbot creation/generation and manual tier changes. **No paths changed for this feature.** |
| Safety | Under an active Vanilla progression cap, **never force tier 8 just to bypass that cap**. Race-10/11 rndbots should not be eligible for Vanilla population/grouping; design precise non-destructive suppression for pre-existing bots rather than deleting characters or changing live data without approval. Humans, Altbots, SelfBots and unknown identities are not subject to this rndbot-specific starting rule. |
| Config / SQL / DBC / client | No new config, SQL/schema, DBC, client patch or live bot migration approved. Verify actual installed Core/Playerbots revisions before implementation. |
| Risk / tests | Positive rndbot identity (not account regex alone), initial spawn/login, relog, level and stage transitions, manual changes to 0/7/8/12/13, group accept/sync, Vanilla vs TBC server cap, human/Altbot negative controls and rollback. |
| Status / rollback | **OWNER REQUEST ONLY. NOT IMPLEMENTED, COMPILED, GAMEPLAY-TESTED OR DEPLOYED.** Future isolated PR and backup/migration/rollback proposal require owner review. |

## IP-F14-002 — Hide TBC-race rndbots from Vanilla observers (RESEARCH, NO CODE)

| Field | Record |
| --- | --- |
| Intended behaviour | A Vanilla-stage observer should not see **positively identified** Blood Elf/Draenei rndbots; TBC+ observers can. **Real human characters must remain visible**, as must Altbots, SelfBots and Unknown identities unless the owner explicitly changes the rule. Concealment applies consistently to agreed /who and world interaction surfaces, not race alone. |
| Owner / reference | CosmicCuddle's 2026-10-30 **rndbot-only** decision; [F14 handover #9](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/9). No coding-ownership transfer authorised yet. |
| Component / affected paths | Candidate policy owner: IP fork; possible narrow reviewed AzerothCore visibility hook if needed, plus positive Playerbots identity. Existing Naxxramas research: [WHO draft #145](https://github.com/CosmicCuddle/Mod-Naxxramas-Core/pull/145), [classifier #197](https://github.com/CosmicCuddle/Mod-Naxxramas-Core/pull/197), [facts #202](https://github.com/CosmicCuddle/Mod-Naxxramas-Core/pull/202), [race exposure #234](https://github.com/CosmicCuddle/Mod-Naxxramas-Core/pull/234). Reuse their work, avoid parallel implementations. |
| Technical blocker | Historical Grimfeather core 8daffdabe9202c228e45d833c9a1d399597a15cd returns visible ordinary players before the OnPlayerNotVisibleGloballyFor hook, so full world concealment purely through IP is not yet proven. WHO-only concealment does not hide name query, fields, model, or guarantee interaction/targeting restrictions. Existing #145 hides humans too and must NOT be enabled as written. |
| Config / SQL / DBC / client | Default OFF until approved, no new key or data/client patch authorised; inspect installed current revisions and effective IP cap. |
| Risk / tests | Visibility for real humans and unknowns; who counts, name query, first-sight and stage transitions, groups, permitted combat, GM/self open decisions; Playerbots snapshot concurrency with 8 map threads; safe fallback. |
| Status / rollback | **ARCHITECTURE RESEARCH ONLY; NOT IMPLEMENTED, COMPILED, IN-GAME TESTED OR DEPLOYED.** Plan one authoritative owner, reversible default-OFF implementation and separate approval before editing code. |

## External dependency checkpoint (not an IP fork source modification)

On 2026-10-30 CosmicCuddle updated Core and Playerbots before the Hunter local build. The updated Core required CreateAsyncConnection for Playerbots' queue-based database connection override, while the checked-out Playerbots header still had CreateConnection for that overload. CosmicCuddle backed up the header and corrected the one method name; the owner subsequently reported a successful Worldserver build. That Playerbots header change is **outside this IP repository**, and its persistence across future Playerbots updates must be checked. New owner Core/Playerbots Git HEADs, compiled install fingerprint and restoration status are not independently verified. See [build coordination #4](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/4).

## IP-INT-001 — Hunter/autocast + expansion grouping unified DRAFT candidate (31 Oct 2026; NOT MERGED)

| Field | Record |
| --- | --- |
| Feature | **Review-only integration** of owner-reviewed Hunter same-pet autocast rank continuity [PR #1](https://github.com/CosmicCuddle/mod-individual-progression/pull/1) and expansion-era `EnforceGroupRules` [PR #3](https://github.com/CosmicCuddle/mod-individual-progression/pull/3), preserving both original source branches |
| Intended behaviour | Keep original Hunter native ON/OFF across same-loaded-pet legal rank reconciliation and grouping Vanilla 0–7 / TBC 8–12 / WotLK 13–18 with switch ON; OFF preserves historic grouping behaviour |
| Owning component / files | CosmicCuddle IP fork: exactly inherited grouped `src/IndividualProgression.cpp`, `src/IndividualProgressionPlayer.cpp`, `src/IndividualProgressionGroupPolicy.h` plus original **Hunter `src/IndividualProgressionSpells.cpp`** at Git blob `6ee93e1174b5aef6c5d61c9ea31526506c9d08da`; original Hunter checker `tests/check_hunter_autocast_source.py`, existing grouping checks, new integration CI and [integration memo](HUNTER_GROUPING_INTEGRATION_REVIEW_2026-10-31.md) |
| Source refs / dependencies | Parent exact grouping SHA `e0cd785f6b2090c8f099c824811077d0ab2a9de5`, Hunter executable source revision `f0044987cc2d6f0b73c1cd25d17012a26a764beb`; pinned Core `8daffdabe...`, Playerbots `e88cc409...` with **runner-only** historical 2-line compatibility substitutions; Naxx `80e9de1...`; actual owner installed and dirty changes **NOT VERIFIED** |
| SQL/config/DBC/client | No additional SQL, DB schema, DBC, client patch or new config key. Existing `IndividualProgression.Enable`, `VanillaHunterPets`, `EnforceGroupRules`, `ProgressionLimit` and saved pet state apply. Snapshot `ProgressionLimit=0` is unlimited IP limit, **NOT** stage7 cap |
| Tests | **Historical native S4 success**: [combined full Worldserver run #41145398854](https://github.com/CosmicCuddle/mod-individual-progression/actions/runs/41145398854), all 3 IP source units compiled and executable linked/verified. Original Hunter native/standalone grouped native runs independently passed. [Exact source-review CI 41186284245](https://github.com/CosmicCuddle/mod-individual-progression/actions/runs/41186284245) **completed/success at HEAD 93dc97b1d81274056223cbfddd1d3f8fd0e42f10**: strict five-path scope, source blob preservation, original Hunter checker and grouping C++17/C++20 policy matrix all PASS; later docs-only heads require rerunning review CI. No full owner-compatible/source-matched game client or manual bot group/dual-pet ON/OFF acceptance |
| Live status | **Unmerged DRAFT / no new deployment**, not evidence of owner running both new features. Preserve all original PR branches for provenance |
| Known risks / decisions | Blocked: direct Playerbots `AddMember` preflight missing, offline-party policy owner undecided, arena/BG special groups undecided, F14 positive race10/11 RandomBot stage8 protection and observer filtering unimplemented; Hunter OFF/default ambiguity and two-pet relog/stable need actual acceptance; Chromaggus upstream removal not approved |
| Rollback / release gate | Development-only revert of committed integration branch possible; production requires restorable owner backups, source/binary fingerprints, matched build, real group/pet tests, single reconciled Custom Modifications Register, and CosmicCuddle's separate explicit approval to merge and deploy |

## Other existing custom changes — inventory not yet complete

The protected `develop/cosmic-ip` baseline already contains individual progression rules and prior local behaviour. **Those changes are not yet individually enumerated here.** They must be recorded after comparing the owner-installed core/IP/Playerbots/module revisions and custom working-tree modifications. Do not treat this initial register as a licence to reset, overwrite, rebase, prune or upgrade them. See [coordination #4](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/4) for the evidence gate.

## Upstream integration checklist

Before every proposed Grimfeather update: identify actual installed commits and dirty files; compare upstream paths and ABI; cross-check this register and live issue decisions; propose a conflict-preservation plan; compile in a separate environment; test game outcomes and custom regressions; document backup and rollback; and request CosmicCuddle's approval before merge or production change.

## IP-INT-002 — Partial F14 saved-stage login safeguard ported onto combined Hunter/grouping/C3 (31 Oct 2026; DRAFT, flag OFF, NOT MERGED)

| Field | Record |
| --- | --- |
| Feature / intended behaviour | One branch containing #16 (Hunter autocast, expansion grouping, C3 offline-leader guard) **and** #13's default-OFF partial F14 login safeguard. When the flag is ON, a positively identified headless Blood Elf/Draenei RandomBot whose saved stage is already 8–18 skips the destructive level-based login `ForceUpdateProgressionState`. All other characters, and every character with the flag OFF, follow the original login path. |
| Owner / coordination | CosmicCuddle; assignment and claim in [Coordination Issue #13](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/13). IP #14 GM-command fixes are deliberately **not** included. |
| Branch / parents | `integration/hunter-group-c3-f14-partial-login-20261031`, created from [DRAFT #16](https://github.com/CosmicCuddle/mod-individual-progression/pull/16) `c44c3320406670cdc8f25c963ebba13e9cf24b71`. Port source [DRAFT #13](https://github.com/CosmicCuddle/mod-individual-progression/pull/13) `a18397bbb0c7054052030a83ac30b699ac382d38`. Both parents are unchanged and preserved. |
| Executable source | `src/IndividualProgressionPlayer.cpp`: #13's optional Playerbots include head and login guard, verbatim. #16's `OnPlayerCanGroupAccept` is byte-identical. `src/IndividualProgression.cpp`: the config read plus a forced-OFF error when the header is missing. `src/IndividualProgression.h`: one `bool`. Hunter `IndividualProgressionSpells.cpp` (blob `6ee93e11…`), group policy and GM commands are unchanged. |
| Config / SQL / DBC / client | New `IndividualProgression.F14.PreserveVerifiedRandomBotStageOnLogin = 0` in `conf.dist`; the code default is also `false`. No owner configuration changed. No SQL, schema, DBC or client patch. |
| Supporting files | [Port memo](IP_COMBINED_C3_F14_PARTIAL_LOGIN_PORT_2026-10-31.md), `tests/test_ip_combined_c3_f14_partial_login.py`, the isolated workflow `ip-combined-c3-f14-partial-login-20261031.yml`. Declared deviation: #16's own frozen six-file step is scoped to #16's head with one `if:`, while its regression steps still run on this child. |
| CI / runtime status | Source tests and the pinned full Worldserver link (Core `8daffdab…`, Playerbots `e88cc409…` with two runner-only compatibility substitutions, Naxx `80e9de1c…`, `-DCOSMIC_IP_F14_REQUIRE_PLAYERBOTS`) are recorded in the PR and the coordination issue. The earlier #13 and #16 builds do not certify this combination. **No launch, no gameplay test, no owner-installed proof.** |
| Known risks / blockers | Partial F14 only: no stage 8 creation, TBC eligibility, stage 0–7 migration or rndbot visibility. C1 Playerbots `ResetQuests` and the other marker-removal routes are **not** protected. The enforcement-OFF group-accept write before a possible Core rejection remains, as does the direct Playerbots `Group::AddMember` bypass and the GM command hazards (IP #14). Live DB engine, `sql_mode`, installed revisions and effective settings are **UNKNOWN**. |
| Merge / rollback | Do not merge automatically. Folding into #16 requires a reviewed rebaseline of #16's frozen assertions. Revert or discard this branch only. Turning the flag OFF or restoring a binary does not restore deleted markers; restorable character and world DB backups and the owner's approval are required before any staging. |

### IP-INT-003 — reviewed GM null-safety port onto combined Hunter/C3/F14 child (DRAFT)

| Field | Preservation record |
| --- | --- |
| Intent / owner | CosmicCuddle's existing `.ip set`, `.ip tele`, `.ip setbot`, `.ip setrep`, `.ip attune` remain usable without dereferencing absent target, offline/unloaded player or missing console session; respect explicitly named/GUID targets. No change to valid GM stage progression authority or command permissions. |
| Owning component and source | IP fork `src/cs_individualProgression.cpp`; exact complete source blob **`654119d29e0519600d50b179ccd5a9c5df8695b0`** ported from standalone DRAFT [#14](https://github.com/CosmicCuddle/mod-individual-progression/pull/14) HEAD `d05f51a1f68fdf25e8f705dd1deddbcb397f22fc` onto frozen combined [#19](https://github.com/CosmicCuddle/mod-individual-progression/pull/19) parent `d53eb71c39c35f2ed488f2315565f89d8be71aa7`. Baseline #14 original GM file and #19 GM source had identical SHA `dd5754716e5b5546fa05324dc9e2250334cd5313` before this isolated port. |
| Code and tests | One real GM C++ file plus original `tests/test_ip_gm_command_null_safety.py` (15 tests); `tests/test_ip_combined_c3_f14_partial_login.py` now checks exact reviewed GM blob instead of old parent blob; dedicated six-path source workflow `.github/workflows/ip19-gm-null-safety-integration-20261101.yml`. All original Hunter, group, C3, optional default-OFF F14, source/config blobs remain untouched. Inherited combined #19 workflow runs source tests and separately compiles and links full Worldserver at child's exact head. |
| Config / SQL / DBC / client | No added config, migrations, SQL, DBC or client patch; existing `IndividualProgression.F14.PreserveVerifiedRandomBotStageOnLogin` still OFF by default. Existing GM command RBAC/settings untouched. |
| Tests / runtime / status | **DRAFT child/unmerged/not deployed.** The original #14 historical full native build passed, but this child's exact joint compile/link and gameplay must be evidenced separately before claiming success. Command name/GUID/selected target, console, offline and numeric parser cases remain **NOT GAME-TESTED**. |
| Risks and dependencies | Known unchecked intentional valid-path GM stage writes can remove rewarded quest markers; C1 Playerbots `ResetQuests` and direct drop unprotected; expansion-group OFF pre-accept write/direct PB add hazards remain; full F14 RandomBot tier8 initialization and WHO/population remain missing; owner-installed Core/PB/IP/Naxx/SQL config, backup and restore unknown. |
| Decision and rollback | No owner merge/release approval. [Composed review memo](IP_GM_COMPOSED_REVIEW_2026-11-01.md). Do not silently overwrite this port in later upstream sync. Discard/revert only new child branch for source rollback. Before any approved staging, privately capture restorable character/world DB backups; binary/source rollback cannot restore deleted rewarded-stage rows. |

## IP-11 — Paid expansion entitlement: earned final milestone, then Vezrath purchase (1 Nov 2026; DRAFT, flag OFF, NOT MERGED)

| Field | Record |
| --- | --- |
| Feature / intended behaviour | Owner rule: the final milestone of an era (current source: Kel'Thuzad 40 = stage 7; Kil'jaeden = stage 13) only makes a character **eligible**. The next expansion opens after buying it from Chronomancer Vezrath. A TBC purchase grants stage 8 (start of TBC). A Wrath purchase stores a flag and writes no stage. An unpaid stage 13 counts as 12 for every access check, and stage 14 is never granted by a purchase. A yellow login reminder shows while the character is eligible and unpaid. |
| Owner / coordination | CosmicCuddle. Assignment and claim in [Coordination #13](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/13); gameplay record [Coordination #18](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/18); plan [IP #22](https://github.com/CosmicCuddle/mod-individual-progression/pull/22) §3. |
| Branch / parent | `feature/ip-paid-expansion-entitlement-20261101`, created from [DRAFT #20](https://github.com/CosmicCuddle/mod-individual-progression/pull/20) `5fe0f9105d55d249aa55a25510d3fa23e3d84148`. Parents are unchanged. |
| Executable source | New `src/IndividualProgressionExpansionPolicy.h` (pure rules) and `src/IndividualProgressionExpansion.cpp` (purchase API, cache, reminder, grandfather option). In `src/IndividualProgression.cpp`: `hasPassedProgression`/`isBeforeProgression` use the effective stage; `UpdateProgressionState` refuses unpaid cross-era grants; bot-sync ON comparison uses the effective stage; config read; force-OFF; registration. In `src/IndividualProgressionPlayer.cpp`: group invite and accept enforcement-ON comparisons use the effective stage. `src/IndividualProgression.h` gains new lines only. Hunter spells, GM commands, group policy, loader and all scripts are unchanged. |
| Config / SQL / DBC / client | New `IndividualProgression.PaidExpansion.Enable = 0`, `.GrandfatherStage13 = 0` and `.VendorName`. **No SQL**: purchases use Core `character_settings` (source `ip_paid_expansion`), saved in the same transaction as money. Requires worldserver `EnablePlayerSettings = 1`; otherwise the feature forces itself OFF. The live value is UNKNOWN. No DBC or client change. |
| Not gated | Bot and excluded accounts; configured DK / TBC-race / server start stages that already reach the era; characters already at stage 8+ (TBC) or 14+ (Wrath); GM `.ip` commands and `ForceUpdateProgressionState`. |
| Supporting files | [Design memo](IP_PAID_EXPANSION_ENTITLEMENT_2026-11-01.md), `tests/expansion_purchase_policy.cpp` (C++17/20, both eras), `tests/test_ip_paid_expansion_source.py`, workflow `ip-paid-expansion-entitlement-20261101.yml`. Declared deviations: #20's frozen six-path step is scoped to #20's head; #19's test reverses only the documented group substitutions before its strict comparisons. |
| CI / runtime status | Source, policy and pinned full Worldserver link results are recorded in the PR and Coordination #13. **No launch, no gameplay test, no Character Services integration, no owner-installed proof.** |
| Known risks / open decisions | Independent review (Coordination #11) open items: DB `conditions` on quest 66013 still pass for unpaid stage-13 characters (vendor stock, phasing gossip); DK / TBC-race start stages still grant their era (account unlocks now use an effective ceiling where an unpaid 13 counts as 12); no GM entitlement command; GM `.ip tele` reads the raw stage. Also: exact final requirements; grandfathering of existing stage-13 characters (decide before first enable); GM / Altbot exemptions; within-era catch-up; live prices; `/reload` is login-only. Character Services must switch from `ForceUpdateProgressionState(8/14)` to `PurchaseExpansion` and cap catch-up with `GetMaxServiceGrantableStage`. Bots remain ungated, and Playerbots `ResetQuests` (C1) can still remove bot stage markers. |
| Merge / rollback | Do not merge automatically. Set `PaidExpansion.Enable = 0` and restart to return to parent behaviour; stored flags are then ignored. Revert this branch to remove the code. Gold is never refunded automatically; any live cleanup needs backups and owner approval. |

### IP-CS01-GM-SELF-AUDIT — player-self get and paid-mode GM grant warning (DRAFT, 1 Nov 2026)

- **Owner intent:** CosmicCuddle previously specified `.ip get` usable by any player **for their own progression only**. Historical GM-only `.ip set`, `.ip tele`, `.ip setbot`, etc. retain security. GM stage overrides remain intentional, but must visibly warn and operationally log when they newly open a paid-era without a purchase. No new paid entitlement grant/revoke authority or forced syntax.
- **Source path / baseline:** `src/cs_individualProgression.cpp` exact changed blob `278aaa48dc5fb7770bd6013e659e4872752d4b03`; new `src/IndividualProgressionGmCommandAccessPolicy.h`, tests and DRAFT workflow; base [IP paid #23](https://github.com/CosmicCuddle/mod-individual-progression/pull/23) `8dc16ffb3ca7f70a9c7ddc7cfbe6c5bd40088e37`. Temporary CS01 Maintenance branch, NOT Claude's claimed branch.
- **Implementation:** `get` SEC_PLAYER with issuer-self-only direct resolution and explicit-name rejection for non-GMs; selected target ignored for ordinary players; GM/console original lookup retained. Historical OFF output remains; when paid ON, additionally show earned/raw vs effective/current access for normal account only. `set` logs only newly granted era rights for a normal account in paid mode, preserving original force update, achievement rollback and phasing. Log contains actor/name/account id or console, target GUID, before/after raw stage and era rights, no passwords or paid flags. `.ip tele` unchanged; historical raw `<13` condition documented.
- **Dependencies/risks:** new API v1 methods `GetEffectiveProgression` and `HasExpansionEntitlement`; pinned Core command parser `Optional<PlayerIdentifier>`, `WorldSession::GetSecurity`, Core module logging. The standard `module` logger may not be durable without host logging configuration. Console, offline targets, privacy of identifiers, staging `.ip get` permission and native Core linking require verification. No new secret storage, SQL, DBC or client patch.
- **Tests/evidence:** pure C++ policy compiled and executed GCC/Clang C++17/C++20 against exact Github header/test blobs (4/4 local PASS). New source-wiring tests and inherited exact-Git-blob contracts updated to the new `cs_` blob; hosted source/native CI, in-game command tests and actual owner account permissions remain NOT TESTED/PENDING.
- **Status/approval:** only reviewable default-off development; no server process or configuration change, no merge, no production. Rollback: revert this separate PR to the #23 head; owner approval required before live changes. Source memo: `docs/IP_GM_SELF_AUDIT_CS01_2026-11-01.md`.

### IP-11 review addendum — startup warning accuracy and storage-outage recovery (1 Nov 2026; DRAFT)

| Field | Record |
| --- | --- |
| Intended behaviour | Keep paid entitlement **OFF by default** and retain historical DK/TBC-race creation/unlock logic. Startup messages must warn only when a high starting stage is **combined with** an absent/too-low account creation threshold. No operator should lower historical DK start 13 to quiet a false warning. |
| Ownership / source | Maintenance child of [IP paid entitlement DRAFT #23](https://github.com/CosmicCuddle/mod-individual-progression/pull/23) at `8dc16ffb3ca7f70a9c7ddc7cfbe6c5bd40088e37`; [Grok independent #23 delta review](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6561460786). |
| Files | `src/IndividualProgression.cpp` (log-warning guards only), `tests/test_ip_paid_expansion_source.py` (exact warning contracts), `docs/IP_PAID_EXPANSION_ENTITLEMENT_2026-11-01.md` (storage-outage and rollback runbook), this register. |
| Dependencies | `PaidExpansion.Enable` stays OFF by default; `EnablePlayerSettings` must remain ON for future owner-authorized paid feature. No migration, SQL, DBC, Core, Playerbots, vendor, character or bot state change. |
| Known risk | During settings-store downtime, a character who temporarily reads unpaid may have an automatic cross-era progression grant refused; recovery of stored purchase bits does **not** replay missed grants. Source does not produce per-character refusal audit logs. Manual repairs require verified affected players, owner approval, character backups and rollback. No live situation claimed. |
| Test / status | Source/CI checks are pending at the new draft SHA; no actual Worldserver compilation, in-game account creation, interrupted-store acceptance, GM remediation or live deployment is established by this addendum. |
| Rollback | Revert this child branch to recover the original warnings and text; owner must separately approve any future binary change. Turning the paid switch OFF restores historical raw-stage access and must not be represented as entitlement validation. |

### IP-11 PR #27 addendum — cross-era start warning coverage (1 Nov 2026; DRAFT)

| Field | Record |
| --- | --- |
| Source and review | [Grok review of #27 exact `cbc51cf4`](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6562168799) found two warning-only gaps; this addendum updates the same CS01-owned [draft #27](https://github.com/CosmicCuddle/mod-individual-progression/pull/27), not #23 or #25. |
| Intended behaviour | Check both TBC and Wrath access for **each** DK and TBC-race start/unlock combination; DK 8/7 and race 13/12 must warn, while historical default DK 13/13 and gated race 8/8 remain quiet. Two logs may occur if a configuration bypasses both eras. |
| Changed code | `src/IndividualProgression.cpp` adds two `LOG_WARN`-only guards, no stage/purchase/character/account writes; `tests/test_ip_paid_expansion_source.py` increases warning count to six, asserts both era thresholds and adds a labelled synthetic matrix; runbook updates example combinations. |
| Dependencies and risks | Owner-specific actual config still UNKNOWN; `PaidExpansion.Enable = 0` by default. No SQL, DBC, Core/Playerbots/vendor change, account race-creation rule change or installation. Warnings are startup-only and cannot establish live bypasses. |
| Tests, release, rollback | Source/matrix CI pending; native compile/gameplay and owner-host logging NOT verified. Revert the same child draft diff if declined; never overwrite #23, and obtain owner approval plus backup and rollback before any live deployment. |

### IP-11 integrated candidate — CS01 GM self-audit + cross-era warning delta (DRAFT)

| Field | Record |
| --- | --- |
| Intent | Compose separately reviewed [IP #25](https://github.com/CosmicCuddle/mod-individual-progression/pull/25) player-self/GM audit with [IP #27](https://github.com/CosmicCuddle/mod-individual-progression/pull/27) warning-only fixes, on a separate child branch. Preserve original parent #23 and both review branches unchanged. |
| Runtime boundaries | New GM self-only get / paid-mode set warning from #25, plus six operator-only startup log warnings from #27. No other runtime code, SQL, vendor, Core, Playerbots, paid-flag default or owner config modification. |
| Collision resolution | Retained #25 exact `cs_individualProgression.cpp` blob pin and the repaired explicit GM-exception test, while layering #27's six-log source contract and synthetic matrix. Register retains both separate changes append-only. |
| Evidence | Combined review/source/CI pending. No Worldserver native link, GM gameplay, vendor purchase or owner-host deployment proven. Default paid switch OFF; rollback by dropping this integration child. |

### IP-11 PR warning-label source-test follow-up (1 Nov 2026; DRAFT / no runtime change)

| Field | Record |
| --- | --- |
| Purpose / reviewer finding | [Grok #28 exact-head PASS with Low message-label gap](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6563199772): C++ paid-era warning conditions were source-checked but swapping their quoted TBC/Wrath operator labels could still pass all tests. |
| Owning component / files | CS01 isolated child of [IP #28](https://github.com/CosmicCuddle/mod-individual-progression/pull/28) exact parent `740a792da88ba3cbf8b0d0db74ce438266247fc2`; **only** `tests/test_ip_paid_expansion_source.py` and this appended register entry. |
| Intended behaviour | Preserve six existing warning-only logs and default-OFF paid mode; require each of four DK/TBC-race × TBC/Wrath C++ conditions to have the **same era name** in its operator warning. No character, gold, GM permission, entitlement, group, database or config behavior changed. |
| Source / dependencies | Existing pinned `src/IndividualProgression.cpp` unchanged. Python source test now captures the TBC/Wrath warning label and checks it against the exact threshold in the same complete `if (...) LOG_WARN` shape. No SQL/DBC/client, Core or Playerbots changes. |
| Verification / risks | GitHub source diff and structural sanity checks are not a complete Python suite, C++ compile or owner-host gameplay. Grok to perform independent exact-head read-only source/test/mutation check. Original startup warnings can report a risky setting but do not enforce access. |
| Live status / rollback | DRAFT, NOT merged/installed. Revert this child test/docs-only delta if declined; original canonical #28 branch remains frozen for Claude receipt integration. No production action or approval implied. |

## IP-F14-005 — F19 level floor and progression limit for the F14 saved-stage login guard (1 Nov 2026; DRAFT, F14 flag OFF, NOT MERGED)

| Field | Record |
| --- | --- |
| Feature / intended behaviour | With the default-OFF F14 login safeguard ON, keep a verified bot's saved stage only if it is at least the original level-based login stage (≤60 → 0, 61–70 → 8, 71+ → 13) and not above a nonzero `progressionLimit`; otherwise run the original write. Turning the safeguard ON can then never leave a bot below the original behaviour. |
| Owner / coordination | CosmicCuddle. Independent review findings F19-1/2/6 and Maintenance decision in [Coordination #11](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11); claim in [Coordination #13](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/13). |
| Branch / parent | `fix/ip-f19-login-preserve-level-floor-20261101`, created from [DRAFT #20](https://github.com/CosmicCuddle/mod-individual-progression/pull/20) `5fe0f9105d55d249aa55a25510d3fa23e3d84148`. #19 and #20 unchanged. |
| Executable source | New pure `src/IndividualProgressionF14LoginPolicy.h`; `src/IndividualProgressionPlayer.cpp` gains one include, one extra guard condition and a corrected comment. Nothing else changes. |
| Config / SQL / DBC / client | None. The existing `IndividualProgression.F14.PreserveVerifiedRandomBotStageOnLogin = 0` stays the default. |
| Supporting files | [F19 memo](IP_F19_LOGIN_FLOOR_2026-11-01.md), `tests/f14_login_preserve_policy.cpp`, `tests/test_ip_f19_login_floor_source.py`, workflow `ip-f19-login-floor-20261101.yml`. Declared deviations: #20's frozen six-path step scoped to #20's head; #19's test reverts only the documented F19 lines before its strict comparisons. |
| CI / runtime status | Results are recorded in the PR and Coordination #13. **No launch, no gameplay test, no owner-installed proof.** |
| Merge / rollback | Do not merge automatically. Leave the F14 flag at 0, or revert this branch. |

### IP-11 + IP-F14-005 — combined F19 login floor and paid-expansion candidate (1 Nov 2026; DRAFT)

| Field | Record |
| --- | --- |
| Owner/component | CS01 Maintenance integration of separately reviewed #24 F19 into existing #30 warning-label/purchase source child, **without changing either source branch**; governing owner: CosmicCuddle. |
| Intended behaviour | With the existing default-OFF F14 RandomBot login preservation feature ON, preserve a saved stage only if it meets the historic level floor (0/8/13) and does not exceed a configured nonzero progression limit. Otherwise use the original normal-account-excluded level-stage write. All default-OFF IP, normal human paid-era effective group rules and Vezrath/GM logic remain inherited untouched. |
| Source changes and dependencies | `IndividualProgressionPlayer.cpp` only receives the exact #24 login-region plus `IndividualProgressionF14LoginPolicy.h` include; the rest of that C++ file retains the paid-effective group/account logic at #30. New standalone F19 policy header/test, F19 source contracts and native CI workflow pinned to the integrated GM command blob; prior F19 memo retained. Inherited paid/Hunter/group regression tests are adjusted only to admit the exact F19 changes. No SQL, Playerbots fork edit, config/DBC/client patch or live process. |
| Risks/tests | Original #24 source/policy harness is a reviewed *separate* source snapshot. This new combined HEAD needs its own Python, C++17/20 policy, full pinned Worldserver link and bot login acceptance. The historical pinned Worldserver/Playerbots source is NOT the owner-installed revision. `GrandfatherStage13`, F14 and paid mode are OFF in default configs. |
| Release/rollback | Isolated stacked DRAFT; revert child or retain F14 OFF if F19 has not passed combined test. No migration/DB/gold, source merge or owner-host deployment; request approval before any live activation. Preserve all previously registered custom changes. |

### IP-F19 + Paid/GM combined CI — historical fallback non-goal (1 Nov 2026; review-only DRAFT)

| Field | Record |
| --- | --- |
| Owner and parent | CosmicCuddle; CS01 child of independently Grok-source/Python-PASSed [IP #31](https://github.com/CosmicCuddle/mod-individual-progression/pull/31) exact `6b67cb9c1fdbdb54cabd8e4f83a88236ee7ffd51`. Does **not** modify source runtime, original parent, Claude receipt branch or installed realm. |
| Intended behaviour | Exercise paid purchase, GM command access, Hunter/group/F14/F19 source tests **together** when these files change; correct the operator memo to say saved F14 stage must be **at least** level stage and no higher than a configured nonzero cap. |
| Affected paths | `.github/workflows/ip-f19-login-floor-20261101.yml` adds five paths to PR triggering and paid/GM Python + C++17/20 pure-policy suites; `docs/IP_PAID_EXPANSION_ENTITLEMENT_2026-11-01.md` documents exact fallback; this append-only register entry. |
| Source dependencies and risks | Historical Core+Playerbots+Naxx pins, IP GM and paid source at #31 unchanged; no SQL, config, DBC or client patch. `ForceUpdateProgressionState(LevelStage(level))` can set level 71+ non-normal accounts (including excluded humans) to stage13 even with limit below13. This is confirmed historic OFF behaviour, **not** a new F19 cap bypass. Owner needs to decide whether to retain it or develop a separately guarded, default-OFF policy. |
| Verification status | Exact-head hosted CI, GCC/Clang and Worldserver link **not verified** for this child. The original #31 Grok independent source/local policy PASS is inherited evidence, not this workflow's execution. No gameplay, purchase, migration or owner-host test. |
| Live/rollback | DRAFT / unmerged / not enabled. Revert this child CI/doc amendment to restore original #31. Before any real install require native link, bot and excluded-human staged acceptance, backups, rollback and CosmicCuddle's explicit approval. |


## IP-PAID-TBC-QUEST-PURCHASE-SLICE-20261102 — owner-final stage7 purchase without auto8 (DRAFT, 2 November 2026)

| Field | Record |
| --- | --- |
| Owner rule | Owner [final specification via Grok](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6566353358) **supersedes** the earlier entry 'TBC purchase grants 8': KT40 earns raw7; paying Vezrath grants per-character TBC entitlement but leaves raw7, permits `Into the Breach` 10259, and **quest hand-in** grants8. Wrath KJ raw13/effective unpaid12 remains buy-and-go effective13, no stage14. |
| Owning component/parent | CS01 IP source-only child of [#32](https://github.com/CosmicCuddle/mod-individual-progression/pull/32) `6c180c0a78cdadcf6c79e8e627f2cc2e91e0fdae`; Claude's separate receipt work remains on [coordination #13](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/13). Do not overwrite #32, Claude or IP upstream. |
| New source/test paths | `src/IndividualProgressionExpansionPolicy.h` (purchase grants no stage, paid raw7 generic-service cap7); `src/IndividualProgressionExpansion.cpp` (no stage award, verify unchanged raw+paid flag, preflight quest10259/66008 templates, refuse previously rewarded quest before debit, explicitly register and veto unpaid quest10259 completion in PlayerScript); `tests/expansion_purchase_policy.cpp` and `tests/test_ip_paid_expansion_source.py` updated for owner rule and hook source contract. |
| Documentation | [Full implementation, exclusions, release gates and rollback](IP_TBC_QUEST_PURCHASE_BOUNDARY_2026-11-02.md) and amended prior paid expansion memo. |
| Config, SQL, DBC and client patches | No new config switch, SQL, DBC or client file. Uses existing paid OFF by default. **Quest availability gate is not yet implemented**; stock world quest giver/ender must be verified before an SQL/ConditionScript design. |
| Compatibility and risks | Source now vetoes **new unpaid quest10259 completion** through Core's before-complete hook and refuses already-rewarded 10259 **before charging**, but it **does not hide/refuse quest offer/accept/share**, protect a previously saved COMPLETE from rewarding, or recover rewarded-at-raw7 characters. Pinned Core's `ConditionScript` call is commented out in `ConditionMgr.cpp`: **DO NOT use a SourceType19 ScriptName-only condition**; static paid marker would also break OFF unless handled. `DisableDefaultProgression=1` still makes paid hand-in inert. Claude receipt must support paid raw7/no quest-stage write with strict settings; `.pdump` still blocked. Preserve GM/bot/DK/race/grandfather exemptions, Wrath immediate effective13, quest66013 earned KJ. |
| Test status | Portable policy C++ and Python tests **authored, not executed here**, exact native Worldserver/Character Services or owner gameplay **not verified**, source branch unmerged, owner production permission absent. Re-check exact-head CI before calling it PASS. |
| Live and rollback | **NOT LIVE / NOT READY TO ENABLE**. Discard isolated child to revert to #32 source; actual backup/test/rollback plan and explicit owner approval required for any future real installation. |


### IP-PAID-TBC-10259-SAVED-COMPLETE-S1 — safe login-only deferral (2 Nov 2026; DRAFT)

| Field | Record |
| --- | --- |
| Owner / source | CosmicCuddle, CS01-IP Maintenance; isolated child of [#33](https://github.com/CosmicCuddle/mod-individual-progression/pull/33) at exact `201177b55489148f450770a91b2711efb63feefd`. Grok IP-only audit in [Coordination #11](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6573638063). |
| Intended behavior | With paid mode ON, an unpaid normal character whose nonrepeatable quest10259 is already saved COMPLETE is returned to INCOMPLETE at login, **without deleting objective counts or quest history**, so a direct reward cannot strand them at unpaid stage7. Paid/bot/excluded/start-stage and default OFF remain unchanged. Never touch REWARDED. |
| Source affected | `src/IndividualProgressionExpansion.cpp` existing OnPlayerLogin callback only; `tests/test_ip_paid_expansion_source.py` source/negative model assertions. No Core, Playerbots, Character Services, SQL, config, DBC or client patch changes. |
| Dependencies and risks | Core `Player::IncompleteQuest` at pinned 8daffdabe... changes status and log COMPLETE bit, not objective counters. Login ordering, actual quest client refresh, persisted status and re-login must be tested. Direct offline GM `.quest reward` remains unenforceable in IP and is an operator block. Offer/accept/share gating, already REWARDED recovery, receipts, DisableDefaultProgression and pdump stay release-blocking. |
| Verification | Exact-head CI/source tests and real Worldserver/Playerbots/Character Services link **not yet verified at creation**; game/DB/host tests not performed. Source/model tests are not gameplay evidence. |
| Live status / rollback | Development-only DRAFT, feature OFF. Drop isolated child to restore #33 unchanged. Before production require owner approval, restorable backups and staged quest/raid regression checks. |

### IP-PAID-TBC-10259-A1A2-ACCESS — scoped quest-accept undo and gossip suppression (2 Nov 2026; DRAFT)

| Field | Record |
| --- | --- |
| Owner / parent | CosmicCuddle / CS01-IP, distinct isolated child of [IP #34](https://github.com/CosmicCuddle/mod-individual-progression/pull/34) exact `a6ac77d9fae9690be91f6ddb97422476164c0ca2`; Grok [Issue #11](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6573888217). |
| Intended behaviour | Normal unpaid humans with paid mode ON cannot retain quest10259 after an online Core quest accept; the ordinary Proudwell quest menu is suppressed. Bot/excluded, paid/start privileges and mode OFF unchanged; stage8 and reward remain protected by H1/S1. |
| Source and dependencies | `src/IndividualProgressionExpansion.cpp`: `PLAYERHOOK_ON_PLAYER_QUEST_ACCEPT` post-add slot-clear + active-quest removal + timed-achievement cleanup; separate `AllCreatureScript::CanCreatureGossipHello` for NPC19942 with proper registration. `tests/test_ip_paid_expansion_source.py` exact-method source checks. No Core/Playerbots/Services SQL, configuration, DBC or client patch. |
| Known exceptions | Direct quest query still displays details; ! icon persists; Playerbots-driven normal-account AI bypasses the post-add PlayerScript; offline GM commands bypass. This is an effective online human accept defence, **not** a full pre-take or all-account quest-invisibility gate. Client flicker/quest-tracker artifact and modified world quest-giver source require real-game verification. |
| Verification | CI/native and game acceptance **NOT yet verified at creation**. Hook ordering source-checked on pinned Core `8daffdabe...`; tests are contracts, not gameplay. |
| Live / rollback | DRAFT, unmerged, paid OFF; discard isolated child to retain #34. Owner approval, restorable backups and latest joint Worldserver/quest gameplay before enabling. |

### IP-PAID-RECEIPT-STRICT-LEDGER-20261102 — CS01 interim receipt coding (DRAFT, source/model only)

| Field | Record |
| --- | --- |
| Owner / developer | CosmicCuddle; CS01 Maintenance temporary takeover from Claude/CS03-IP by explicit owner request. Child of IP #35 source `3a9997984ea827223e3cb31022b1cfe8cdf7c75c`; Claude's unreported work remains untouched. |
| Intended behaviour | Validate raw `ip_paid_expansion` character settings with version/presence sentinel and per-era money/timestamp pairs. Refuse legacy/missing/malformed/shifting/unsupported rows rather than inferring zero, gift entitlement or recharging; TBC purchase still must remain raw stage7, Wrath effective13. |
| Affected files | New `src/IndividualProgressionReceiptPolicy.h`, `tests/receipt_ledger_policy.cpp`, `.github/workflows/ip-receipt-ledger-policy-20261102.yml`, `docs/IP_RECEIPT_TAKEOVER_2026-11-02.md`, this append. No existing runtime C++ modified by this first slice. |
| Dependencies/risks | Pinned Core `PlayerSettings.cpp` malformed-token dropping and `SaveToDB` malformed-row overwrite, missing/pdump source rows, owner-approved bootstrap, actual transaction wiring and costs are **not solved**. No SQL, Core, Playerbots, client, DBC or config change. |
| Tests / live | Disposable C++17/20 policy CI and negative raw-token cases authored, job results must be checked; no native Worldserver, DB, money or gameplay claim. Default feature OFF. |
| Rollback | Discard isolated child to restore #35 unchanged; no production rollback or DB migration. Require owner approval before any live activation. |


### IP-RECEIPT-STRICT-RUNTIME-20261102 — guarded payment source candidate (DRAFT)

| Field | Record |
| --- | --- |
| Owner/component | CosmicCuddle; CS01 interim Claude receipt takeover, isolated child of policy #36 exact `73ce3be8df5fc2fadf2af3e5a52d9e2e82077c1c`. |
| Desired behaviour | Raw v1 validated on login/account; no missing/invalid entitlement; no debit without valid ledger; amount/time prepared before charge and saved through Player in-memory settings in same SaveToDB transaction. TBC raw7 and Wrath effective13 unchanged. |
| Files | `src/IndividualProgression.h`, `src/IndividualProgressionExpansion.cpp`, source contracts, this register and receipt memo; standalone policy header remains unchanged. No SQL/config/DB/Core/Playerbots/client changes. |
| Risks/tests | **Blocking:** no approved new/legacy ledger bootstrap, Core permissive parser may rewrite malformed bytes, pdump omits settings, real native build & gameplay pending. No production money tests. Fail-closed store means no owner character can buy without pre-provisioned valid v1 row. |
| Live/rollback | Feature OFF, unmerged. Discard child to restore strict policy #36. Owner staging, backups and explicit approval required. |


### IP-RECEIPT-CORE-RAW-PRESERVE-20261102 — pinned disposable Core source patch (DRAFT)

| Field | Record |
| --- | --- |
| Owner / source | CosmicCuddle / CS01 Maintenance; child of IP receipt #37 `6a2ee86742f0df3c37de16e093f6c14569129666`, Core pinned `8daffdabe...` source blob `f1eb863...`; Grok High-1 [Issue #11](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6575653080). |
| Intended | Preserve malformed `ip_paid_expansion` original bytes across ordinary Core autosave/logout and refuse offline standalone writes to malformed source; leave all unrelated setting sources unchanged. No false entitlement mint from permissive Core token skipping. |
| Files | `tests/core_patches/preserve_paid_receipt_row.patch` targeting Core `src/server/game/Entities/Player/PlayerSettings.cpp` in disposable runner ONLY; source and negative test, CI, memo, register. No installed Core/DB/config/SQL/DBC/client changes. |
| Dependencies / risks | Owner Core fork unavailable; integrate only after approved source owner branch and regression tests. Explicit other module `Player::UpdatePlayerSetting` can still rewrite; true v1 bootstrap/pdump missing; Core patch currently uncompiled in native Worldserver until follow-on check. |
| Tests | Exact file git-blob/pin patch-check source CI and counterexample model authored, results must be verified. No gameplay, gold or owner data. |
| Live status/rollback | Unmerged DRAFT, paid OFF. Discard child to remove patch; no live rollback necessary. |


**IP-RECEIPT-CORE-RAW-PRESERVE-20261102 follow-up:** Added mandatory version-zero `ValidLedger` negative coverage, replaced NDEBUG-elidable assert-only checks, and required debug/NDEBUG GCC+Clang C++17/20 CI. Same Core patch, paid source/runtime and owner host unchanged. Grok L2/L4 reviewed findings [Issue #11](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6575653080); result pending exact-head CI.


**IP-RECEIPT-CORE-RAW-PRESERVE-20261102 compiled harness follow-up:** Added `tests/core_patches/stubs/` plus `tests/core_patches/core_settings_harness.cpp` and CI GCC/Clang C++17/C++20 compilation of the actual patched Core `PlayerSettings.cpp` with a disposable fake database. Tests malformed two-login/save/offline writes, valid paid/grandfather and unrelated setting source. No production file or player data touched; native full Worldserver/MySQL still separately required.


**IP-RECEIPT-CORE-RAW-PRESERVE-20261102 canonical agreement:** Tightened actual IP strict `DecodeRaw` to accept exactly the pinned Core serializer's v1 eight-slot canonical text, preserving noncanonical original rows without Core cache rewriting; added missing-trailing/leading-zero negatives. This is an explicit data-integrity restriction, not a migration. Owner-approved reconciliation needed for noncanonical original paid rows; Core patch itself unchanged.


### CORE-PAID-ROW-READ-WRITE-BLOCK-20261102 — two-file Core no-overwrite extension (DRAFT)

| Field | Record |
| --- | --- |
| Owner/component | CosmicCuddle; Maintenance CS01 while Claude is away. Child of IP #38 first one-file preservation patch, based on Grok [MEDIUM-1](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6576287053). |
| Intent | If paid RAW source was malformed on login, preserve original bytes against implicit GetPlayerSetting and explicit UpdatePlayerSetting, as well as autosave and offline UpdateSetting. Other settings sources and valid paid rows unaffected. |
| Files/dependencies | Reviewable pinned patch for Grimfeather Core `PlayerSettings.cpp` and `Player.h` (two original SHA/blob guards); guarded Player bool, mock unit test, negative model and CI. The owner Core fork is not connected; no installed Core, SQL, client/DBC/config changes. |
| Risks/tests | Source tests compile actual protected .cpp against mocked Player/DB with both getter/setter calls; real Player.h only compiled in future native link. Need independent Grok exact-SHA review, real MySQL gameplay/transfer/canonical commissioning tests. |
| Live/rollback | DRAFT, default paid OFF, no owner data touched. Discard isolated child to retain first #38 patch. No production install without owner approval, backups and regression tests. |


**CORE-PAID-ROW-READ-WRITE-BLOCK-20261102 reviewer follow-up:** fake-DB harness expanded with independent Grok L1/L2/L3 negative checks: unrelated source update while paid source is blocked, a deliberately poisoned in-memory paid cache entry unable to survive SaveToDB, and same-object reload after replacing malformed original with canonical valid data. Source patch and paid OFF defaults unchanged; requires new exact-head CI pass.

### IP-PAID-TBC-DISABLED-DEFAULT-PREFLIGHT — no-stranding sale refusal (2 Nov 2026, DRAFT)

| Field | Record |
| --- | --- |
| Owner, context | CosmicCuddle, paid-era IP fork owner. Owner-final KT40 stage7 -> pay TBC still stage7 -> quest10259 rewards stage8; distinct Wrath direct effective13 purchase unchanged. Grok identified a confirmed source-level stranding when DisableDefaultProgression=1 in [coordination #11](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6588597481). |
| Intended behaviour | Fail closed and refuse only TBC sale **before money moves** if IP default quest-based progression is disabled; result EntryUnavailable, no stage/gold mutation. No behaviour change for Wrath, paid flag OFF, or DisableDefaultProgression=0. This is a conservative source candidate, not owner final policy. |
| Ownership/version | `CosmicCuddle/mod-individual-progression` isolated child of strict paid receipt [PR #39](https://github.com/CosmicCuddle/mod-individual-progression/pull/39) at exact 8c7d0532082e92f862a3bd715c7f08ad1289a0f0. Existing receipt and Core patch files untouched. |
| Affected paths | `src/IndividualProgressionExpansion.cpp` narrow existing CanPurchaseExpansion TBC branch; `tests/test_ip_paid_tbc_disabled_progression_sale.py`; `docs/IP_PAID_TBC_DISABLED_DEFAULT_PROGRESSION_2026-11-02.md`; this append-only register. No SQL, DBC, Character Services, Playerbots, Core or conf changes. |
| Dependencies/risks | Feature OFF means unchanged production behaviour. Conservative rejection prevents a permanently stranded TBC buyer but may make TBC purchases unavailable on specially configured disabled-progression realms; owner must approve alternative reward exception or refusal. Receipt commissioning and transfer issues still unresolved. |
| Tests / release state | Source/policy negative tests drafted and will require exact-head CI, native Core/IP/Services link, disposable paid/unpaid 10259 reward and quest state, default progression toggles, gold and row persistence. No live build/game/DB change or merge, no production approval. |
| Rollback | Discard source draft or leave paid feature OFF; if ever deployed, revert approved branch/binary with backup and verify ongoing purchased character records separately. |


**IP-PAID-TBC-DISABLED-DEFAULT-PREFLIGHT addendum (Part 18, 2 Nov 2026):**
Additional no-stranding safeguard protects a character who already purchased
TBC but has not yet completed 10259 when default quest progression later
becomes disabled. `IndividualProgression::MustHoldPaidTbcQuestReward` uses
the real per-character paid bit, raw stage, account eligibility, and start
privilege; the before-complete hook refuses consuming the quest without
making a stage, gold, character setting or quest-state write. Added pure
C++ source-policy acceptance checks and Python source wiring checks.
Affects `IndividualProgression.h`,
`IndividualProgressionExpansion.cpp`,
`IndividualProgressionExpansionPolicy.h`, and corresponding tests.
Depends on Core before-complete hook and strict ledger reads; native link
and actual staged gameplay remain unproven. Paid feature default OFF.
Rollback: revert reviewed draft changes; never delete paid ledger data.
Owner still decides refusal vs narrow paid quest grant under DDP.

**IP-PAID-10259-CLIENT-REWARD-PACKET-GUARD — DRAFT child (2 Nov 2026):**
Default-OFF parent paid mode; adds only a narrow `ServerScript`
`CMSG_QUESTGIVER_CHOOSE_REWARD` interception to existing
`IndividualProgressionExpansion.cpp` registration, guarding the client
hand-in of an already-COMPLETE quest 10259 for a positively verified
already-paid stage<8 human when `DisableDefaultProgression=1`.
Includes Python source contracts, limitations and staged native test needs.
No new SQL/DBC/config key, no payment, quest or character modification.
Core direct/nonpacket `RewardQuest` remains unsupported until separate
pre-reward gate is reviewed. Source parent IP #41 exact `ee6f893c`;
rollback by dropping the isolated child branch. No live deployment.

**IP-Paid-TBC-10259 packet UX addendum (3 Nov 2026):** In existing DRAFT
IP #42, the normal client packet veto now sends a single explanatory
`ChatHandler(session).PSendSysMessage` when blocking an unsafe
already-COMPLETE 10259 hand-in under default progression OFF. The quest,
paid receipt, gold, progression and packet remain unmodified. Updated source
assertions; no new config/SQL/DBC/Core interface. Runtime source only:
`src/IndividualProgressionExpansion.cpp`; same overall default-OFF flag.
GM/nonpacket reward bypass unresolved. Rollback: revert this additive draft
code/test; do not change payment records. Native and owner gameplay pending.

## IP-PAID-RECEIPT-8SLOT (3 Nov 2026) — first-write persistence integrity
**Owner:** CosmicCuddle. **Component:** Individual Progression paid TBC/Wrath
purchase, protected strict v1 per-character `character_settings` receipt.
**Status:** ISOLATED DRAFT child of IP #42, never installed; paid feature OFF.

**Intended behavior:** after checking eligibility and staging a complete valid v1
receipt, preserve the existing one-time money debit / refund path and one
`Player::SaveToDB(false,false)`. Unlike the old partial writer (flag0, version3,
copper4, epoch5 for a first TBC purchase), write each of v1's **eight slots**
from the validated `stagedLedger.fields` through `UpdatePlayerSetting` before
that save, preserving other era bits, prior payments, evaluated/grandfather
state and canonical trailing-space serialisation. Pinned Core
`PlayerSettings.cpp::UpdatePlayerSetting` sizes a new vector to index+1;
the old first TBC write could create a six-token row, rejected on the next
login by `ReceiptPolicy::DecodeRaw`. This prevents that specific data-loss
shape if a missing-row policy is later approved. Current purchase refusal for
`Status::Missing`, legacy three-token, malformed, noncanonical and unknown
versions is **unchanged** and MUST remain fail-closed. No purchaser can
bypass commissioning merely because of this fix.

**Files:** `src/IndividualProgressionExpansion.cpp`,
`tests/test_ip_paid_expansion_source.py`,
`tests/paid_receipt_full_slot_model.cpp`,
`.github/workflows/ip-paid-purchase-all-eight-receipt-20261103.yml`.
**Dependencies:** pinned Grimfeather Core `8daffdabe...` index+1 vector model,
v1 receipt policy's exact eight-token canonical decoder, existing two-file
Core RAW-invalid-row preservation patch (currently runner-only), persistent
player settings enabled, IP/Character Services paid API.
**Tests:** source contract must pin the loop, before single save, and keep
unknown row refusal before debit; executable standalone C++ harness reproduces
old six-token reject and verifies full eight-token TBC+Wrath+evaluation under
g++/clang++ C++17/20. This is a **model**, not the real Core/DB.
Native exact pin Worldserver and owner-approved MySQL/quest/relog/refund
tests are still required; no CI/compilation success claimed by this entry.
**Known risks:** real DB failure, race/relog, old malformed rows, legacy
row migration, lost-transfer, first-time missing-row policy and owner
B1/B2 remain blocking. No SQL or automatic migration.
**Rollback:** drop this child DRAFT and retain IP #42; do not delete or
rewrite existing paid rows or charge any character to test this.

## IP-PAID-RECEIPT-GRANDFATHER-CACHE (3 Nov 2026) — same-session receipt preservation
**Owner:** CosmicCuddle. **Component:** Individual Progression strict paid expansion receipts.
**Status:** source and model tests updated on existing isolated DRAFT #43 only; paid mode OFF; NOT merged, installed, tested in game, or authorised for live use.

**Intended behaviour:** SetPaidExpansionFlag mirrors every valid receipt slot into _paidExpansionLedgers while holding _paidExpansionLock, before returning for non-purchase-bit slots. Bit-mask _paidExpansionFlags remains TBC/Wrath-only. A login-time GrandfatherEvaluated slot-2 write must stay 1 during a later same-session TBC/Wrath purchase, because PurchaseExpansion writes the entire cached 8-slot ledger; otherwise it could restore zero and allow unintended future re-evaluation.

**Changed files:** src/IndividualProgressionExpansion.cpp, tests/test_ip_paid_expansion_source.py, tests/paid_receipt_full_slot_model.cpp; this register.
**Dependencies:** parent IP DRAFT #43 c0c04574; pinned Core Player settings storage and strict v1 receipt reader; Character Services vendor API. No new SQL/DBC/client patch/configuration; paid feature stays default OFF.

**Regression coverage:** static contract requires the cache ledger mirror before non-purchase-bit return; whole-ledger purchase loop cannot conditionally skip slot 2, and the staged cache assignment must precede the single save. Portable Core-vector model loads empty canonical receipt, sets evaluation during login, purchases TBC during same session, and checks a canonical 8-slot, evaluated=1 paid receipt. CI status must be checked at exact branch HEAD; NOT live MySQL/gold/relog proof.
**Known risks and release gates:** malformed/missing/legacy rows still fail closed; A1/A2 commissioning, migration, DB atomicity, crash/relog, GM bypass, quest10259, native build, owner acceptance unresolved. Preserve owner-final expansion rules.
**Rollback:** discard/revert this DRAFT revision without touching paid data. Do not repair existing receipts without backups and owner approval.
**Review:** https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6600242422

## F14-RNDBOT-GROUP-FLOOR (3 Nov 2026) — skip-only expansion floor at group sync
**Owner:** CosmicCuddle. **Module:** Individual Progression (source only; depends
on Playerbots positive identity at WorldScript login). **State:** isolated DRAFT,
default OFF, NOT merged, NOT compiled into an owner binary, NOT gameplay-tested and NOT live.

**Intended behavior:** with the independent
`IndividualProgression.F14.ProtectVerifiedRandomBotGroupFloor = 1` opt-in
AND `EnforceGroupRules = 0`, only a positively identified HEADLESS RandomBot
of race 10 (Blood Elf) or 11 (Draenei), on a configured bot account, with
an **already rewarded** raw stage 8+ at any level skips a *destructive*
group-accept or post-join
`ForceUpdateProgressionState` write whose requested stage is below stage 8.
No new stage is given; a same-era transfer still occurs. When OFF, the
existing group path is retained including legacy leader stage-0 handling.
When `EnforceGroupRules = 1`, the existing per-era grouping policy applies.
Human characters, controlled Altbots, excluded accounts and unverified bots
must be unchanged. No direct Playerbots identity calls occur in group handlers.

**Files:** `src/IndividualProgression.{h,cpp}`,
`src/IndividualProgressionPlayer.cpp`,
`src/IndividualProgressionF14LoginPolicy.h`,
`conf/individualProgression.conf.dist`, new source and portable C++ model
tests and isolated GitHub CI workflow, and this register.
**Dependencies:** source-matched AzerothCore PlayerScript Login/Logout and
GroupScript callbacks, `mod-playerbots/src/Bot/RandomPlayerbotMgr.h` with GUID
`IsRandomBot`, original IP bot-account detection, rewarded progression quest
markers, GroupPolicy. Missing Playerbots header forces pilot OFF. No new SQL,
DBC, other module files or client patch.

**Known limitations:** a bot can be reset to stage 0 by Playerbots after
login; this branch neither restores it nor raises it. It does not hide a bot
from Vanilla observer visibility or /who, prevent cross-era grouping, restore
earned stages 9–18, or prove PB identity across unusual login lifecycles.
This pilot intentionally does not enforce a Wrath group minimum stage 13
at level 71+; that separate policy needs owner approval. Stage 13+ may
sync to stage 8 under current group-enforcement OFF behavior.
Cache identity is refreshed on login and erased at logout only; any
callback/order deviations or PB respawns require live test. With group rules
OFF, a verified stage-8 bot may still belong to a Vanilla group even when
its marker is preserved. This is an unresolved owner-facing policy choice.
The feature is **not** a complete F14 release.

**Tests/evidence:** Python source contracts cover default OFF, login-only
positive identification, login/logout cache lifetime, both destructive
group seams and bot-only behavior. C++17/20 pure policy matrix checks
floor = 8/13 and no new stage grant. CI/native build results must be
recorded by exact HEAD separately; no tests claimed in this entry. Real
owner-client PB login/relog/instanced group, level bands 60/61/70/71,
leader stage 0/7/8/9/13, F14 OFF, random vs Altbot vs human,
PB re-randomise, and visibility tests still needed.

**Rollback:** keep OFF; discard this DRAFT code before integration. If a
future enabled version is deployed, first preserve source/config/character
backup and require owner approval; switching OFF resumes original
synchronisation but cannot automatically restore prior progression markers.
**Review:** https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6600875179

## IP-UPSTREAM-20261104 — Grimfeather source integration (DEVELOPMENT / NOT DEPLOYED)

**Owner:** CosmicCuddle. **Source refs:** Grimfeather IP master 42c9a32892740af55a40e076e6381cc879181396; original common ancestor dd96f2b77e3ebfa2a4726bf785525ba133f1ab61; protected Cosmic custom candidate IP #46 at 26d5b7a1de30ad92a595aaf251fc14754cf54f32.

**Proposed intended behaviour:** Accept reviewed upstream bug fixes without removing CosmicCuddle's paid-era receipts, F14 group/login default-OFF safeguards, Hunter autocast/rank continuity, GM target/access/paid audits, quest and group progression rules, or established Chromaggus Time Lapse. The new optional upstream AutoAttune must remain 0/OFF; if later enabled it can grant raid attunement items, complete quests or mail items. Owner policy is still unresolved.

**Owning component and staged files:** Individual Progression fork, isolated work/cs01-grim-upstream-source-merge-20261104 branch. Six manually reconciled shared paths: conf/individualProgression.conf.dist, src/IndividualProgression.cpp, src/IndividualProgression.h, src/IndividualProgressionPlayer.cpp, src/IndividualProgressionSpells.cpp, src/cs_individualProgression.cpp. Another 18 exact upstream-only source/SQL/optional files were copied. Exact inventory and merge design: docs/UPSTREAM_GRIM_20261104_INTEGRATION_MATRIX.md. Upstream mirror draft PR #57; conflict exploration draft PR #58. Development-only two-parent merge commit `39299ddf` is now present on DRAFT #59, never merged to master or installed.

**Deliberately protected upstream deviations:** Chromaggus boss_chromaggus.cpp removal, related IndividualProgression_loader.cpp symbol removal and dungeon_blackwing_lair.sql binding removal are NOT accepted (coordination Issue #5). Upstream excluded-human Stage18 force-login update is deliberately NOT adopted over Cosmic IP's historical non-normal-account 0/8/13 fallback (Issue #25). Both are pending owner decisions and tests. Eight GM command source collisions retain stronger custom null/session/in-world checks. Existing custom AutoAttune config remains OFF.

**Core / config / SQL / DBC / client dependencies:** Historical Grim Core 8daffdabe9202c228e45d833c9a1d399597a15cd, Playerbots e88cc4099e69f35126b28942a412ca702d20453b, Naxx #292, Services #16; latest Grim Core 0d754d1921261dfd939f91060ebc022eae280f71 is 84 commits newer and has SQL / C++ deltas; no latest core compile proof. Owner actual installed files/configs, world/auth/characters DB, optional SQL/DBC/client files, backup restore readiness and migrations must be inspected before a deployment.

**Risks:** C++ API changes, auto-grant stage/quest/item/mailing behaviour, excluded-human stage reset, paid receipt overwrite, Hunter pet autocast, world SQL DELETE/REPLACE and player quest flags, Chromaggus threat, compatibility with other modules. All source-only SQL copies remain UNAPPLIED to database.

**Tests / live status:** Source comparisons, hunk overlap inspection and preservation checks passed during proposal assembly only. No native build, game test, live installed version check, DB migration, host edit or deployment verified. Continue actual native Worldserver compilation and regression on disposable CI, then owner-approved isolated game/client tests. Paid/F14 experimental and AutoAttune flags remain OFF.

**Decisions & rollback:** Source authority CosmicCuddle; AutoAttune policy coordination #35, Chromaggus #5, excluded-account login #25, manual GM commands #14, paid eras #18. Owner approval before merge/deploy/migration. Today discard draft source branches to roll back; future deployment rollback requires exact source+binaries+effective config backups and restorable DB snapshots, with character data protection.

## 2026-11-04 — Guard upstream ProfessionTierCap to OFF before first Cosmic sync release

**Intended behaviour:** No established character should lose profession ranks, skill progress, achievements or earned titles just by updating the fork and logging in. Grim's new profession-tier cap is retained as an **explicit opt-in only**; fork defaults and missing-config fallback must be `false`. This changes upstream's default, not its optional ON-path implementation; no owner authorisation to enable was found.

**Owning component/refs:** `CosmicCuddle/mod-individual-progression` DRAFT [#59](https://github.com/CosmicCuddle/mod-individual-progression/pull/59), Grim upstream `42c9a328`, protected Cosmic source `26d5b7a1`. Modified source/config: `conf/individualProgression.conf.dist` (0), `src/IndividualProgression.cpp` (missing-key fallback false), `src/IndividualProgression.h` (initialized OFF), `tests/test_ip_grim_20261104_source_preservation.py` (source gate); this register and integration matrix.

**Dependencies and risks:** `src/IndividualProgressionSpells.cpp` and player-login hooks may reduce professions to 300/375, remove learned ranks, erase profession achievements and related titles when ON. This depends on actual effective config, live player stage markers, account achievements and DB state; source defaults alone cannot guarantee an owner's existing deployed config is OFF. SQL/DBC/client patch requirements not established; cross-module account-achievement restoration risk. No database change or migration is authorised.

**Tests/live status/decision:** Require source regression that config, C++ fallback and member initialiser all equal OFF, plus a real disposable-character relog proving unchanged skills/achievements/titles with OFF. Run native combined build and ON-path policy/backup tests only after separate owner decision. This is a development-only change, not installed, not gameplay-tested. Rollback of this draft is to discard the commit; once an ON-path has stripped live data, restoring solely the flag cannot recover achievements or skills — restorable character DB backups would be required. Final authority: CosmicCuddle.

## 4 November 2026 — Grim upstream profession hook OFF fast-path and headless safety (IP DRAFT #59)

**Intent:** Retain Grim's complete opt-in `ProfessionTierCap` gameplay while making it less costly by default and safely handling a missing Playerbot/Player session. **Risk addressed:** the new generic spell/item-use hooks performed SpellMgr / ItemTemplate work on every action even with feature OFF; new `isGMAccount` and existing excluded-account access assumed a session, and enabling the tier cap could dereference an absent session for a headless/between-logout bot. This is a guarded compatibility change, **not a policy decision to cap professions**.

**Source scope:** `src/IndividualProgression.cpp` (`isGMAccount` session guard), `src/IndividualProgressionSpells.cpp` (`GetProfessionSkillCap` session fail-open and early `IsProfessionRankAboveCap` OFF/null guard), `src/IndividualProgressionPlayer.cpp` (`OnPlayerCanUseItem` OFF/null template guard). New additive test: `tests/test_ip_grim_20261104_source_preservation.py`. Branch `work/cs01-grim-upstream-source-merge-20261104` in development DRAFT [#59](https://github.com/CosmicCuddle/mod-individual-progression/pull/59), upstream `42c9a328`.

**Semantics:** when feature OFF (default in config and C++), spell/item-use hooks permit normal behavior and don't inspect profession ranks. When ON with a legitimate in-world session, the upstream cap logic is unchanged. When there is **no session**, skip profession enforcement/cleanup rather than delete character data or crash. Existing (non-profession) account helper paths are **not** broadly rewritten. This does not mean tier cap is approved ON; [coordination #36](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/36) still asks for owner policy.

**Dependencies/tests/status:** Player session lifecycle, Playerbots/RNDbots, Grim Core `PlayerScript` hooks, achievement DB, account security cache. Additive offline source tests and CI compile required; full Core+PB+Naxx+Services native link, bot runtime/headless paths, GM/excluded accounts and character backup/rollback still required. No SQL/DBC/config/client changes. No host/DB/server operation or live gameplay test. Rollback: revert this scoped development commit without altering installed data.

## 4 November 2026 — F14 verified racial RandomBot TBC login floor (IP development-only child of #59)

**Owner intent:** positively verified headless Blood Elf/Draenei RandomBots must reach TBC progression while Vanilla observers must not see them or combat with creatures that appear to attack thin air. Only selected RandomBots are eligible; HUMAN Blood Elves/Draenei and Altbots are excluded. See coordination Issue #9 and existing UNWIRED F14 PR #56.

**Implementation and source:** src/IndividualProgressionF14LoginPolicy.h supplies pure DesiredVerifiedTbcRaceStage / CanSetVerifiedTbcRaceStage helpers. OnPlayerLogin in src/IndividualProgressionPlayer.cpp requires the bot account, positively selected RandomBot GUID, race 10/11, headless session and enabled option. Eligible login target is max(saved progression, TBC 8, level-based 0/8/13). It never lowers a higher saved stage, refuses unsupported stage above 18 and nonzero ProgressionLimit below target. Only a needed upward raw quest stage write is made. All other characters and skipped paths retain the original login fallback, with paid-expansion entitlements unchanged.

**OFF and fail-safe dependencies:** IndividualProgression.F14.ForceVerifiedRandomBotTbcFloorOnLogin = 0 in dist config, default-false C++ member and absent-key config fallback. Also forcibly OFF if the Playerbots API header or Core COSMIC_F14_VISIBILITY_REFRESH_HOOK_VERSION >= 1 compile marker is absent. These hooks are not currently installed: this feature is intentionally INACTIVE. A future compile marker is only a prerequisite, NOT proof that world/WHO/creature/corpse/combat/loot/client refresh works. Never activate until all F14 requirements are implemented and tested with two humans and bots and CosmicCuddle approves.

**Affected paths:** src/IndividualProgressionF14LoginPolicy.h, src/IndividualProgression.h, src/IndividualProgression.cpp, src/IndividualProgressionPlayer.cpp, conf/individualProgression.conf.dist, tests/f14_verified_rndbot_tbc_floor.cpp, tests/test_ip_f14_verified_rndbot_tbc_floor.py, .github/workflows/ip-f14-rndbot-stage-floor-20261104.yml, this register. This is a separate development branch based on Grim IP sync draft #59 at 7562a526; no changes to master, live Core, Playerbots, Naxx, Services, SQL, DBC or client.

**Validation, risks and rollback:** source + four-compiler pure model tests required; native full Worldserver compile, positively selected Playerbots identity in the real login path, group downgrades, actual world visibility, corpse rights and persistent character stages remain UNTESTED. Avoid activating in the Vanilla server because it could expose bots and mutate hidden stage markers. Development rollback is discard this isolated branch. Live activation would need restorable auth/world/characters backups, approved gameplay rules and staged in-game tests before deployment.

## 4 November 2026 — F14 tested pure-model preservation on current Grim sync (isolated draft)

**Owner/component:** CosmicCuddle; Individual Progression F14, with future narrow Core observer/refresh dependency. **Intent:** preserve the four existing tested, *pure/unwired* F14 policies for protected RandomBots attacking creatures, observer concealment decisions, refresh generation and fan-out on logout/death, while migrating to newer Grim IP source. Never generalise to human races 10/11 or Altbots. In-progress stage-floor draft #62 is the parent of this separate preservation child.

**Exact source provenance:** carry these source/test pairs unchanged by blob ID from F14 DRAFT #56 HEAD `6cf528c0f1728ed3ec8fdd11e020f07ec23f3af5`:
- src/IndividualProgressionF14MultiAttackerPolicy.h + tests/f14_multi_attacker_policy.cpp (88 policy assertions)
- src/IndividualProgressionF14ActorCreatureIndex.h + tests/f14_actor_creature_index.cpp (61 policy assertions)
- src/IndividualProgressionF14CombatVisibilityPolicy.h + tests/ip_f14_combat_visibility_policy.cpp
- src/IndividualProgressionF14RefreshPolicy.h + tests/f14_visibility_refresh_policy.cpp

Also carry the pre-existing F14_MULTI_ATTACKER_LIFECYCLE_POLICY and F14_COMBAT_VISIBILITY_SAFETY Markdown research reference files from the same exact branch. A new, scoped four-compiler workflow validates the byte-identity of **all ten carried blobs**, four standalone model executables, source-provenance boundaries and exact changed-file allowlist against Grim #62 `a24fd911`; it does not rewrite old frozen PR baselines.

**Invariants:** all four policy headers remain side-effect-free and **UNWIRED**; there is no new `.cpp` worldserver logic, no map/WHO/packet/attacker callback, no Playerbots call or DB writes, and no F14 switch ON. Unknown/stale/overflow identities fail visible; positive concealment requires full current-map rights/threat/tap/observer audit and completed client refresh. Pure model capacities (16 attackers, 32 creatures, 64 expired-login and 64 retired-creature tokens) are **NOT proven sufficient** for a real worldserver.

**Intersections and pending work:** parent #62 includes default-OFF verified BE/Draenei RNDbot TBC floor requiring the missing Core visibility-refresh marker; all previous custom paid, grouped era, Hunter, Chromaggus, GM and Grim upstream changes must remain untouched. Future actual runtime seam must reconcile separate experimental Core patch/prototype files, serialise attacker event generation on map thread, refresh visible players and restore creatures/corpses on death/combat end, preserve PvP, quest and loot rights and test multiple bots and humans. Do NOT enable based on this model integration; full native cross-module and gameplay tests with restorable backups/owner approval still outstanding. **Rollback:** discard this isolated child draft; no host, world SQL, character state, config, DBC or client changed.

## 4 November 2026 — F14 first world-player and cached WHO observer pilot on Grim (separate review-only child)

**Owner/gameplay intent:** Blood Elf/Draenei RandomBots only, positively selected and headless, should be hidden from Vanilla-era normal human observers. Do not hide legitimate human race10/11 characters, player Altbots, other races, GM or excluded accounts. This is a separately guarded player-only/WHO pilot: it does NOT conceal creatures, restore corpse/loot rights, or issue visibility refresh packets. Integration parent #63 carries the exact 4 pure combat safety models from old PR #56; upstream Grim IP and new profession/paid/GM/Hunter/group rules remain protected.

**Source provenance and exact controlled changes:** per-viewer default-ALLOW WorldObjectScript observer + cached GUID/race WHO callback originated from isolated older F14 #56 (pinned `6cf528c0`) and is scoped to `src/IndividualProgressionPlayer.cpp`; observer callback reads only lock-protected positive login identity / epoch, not mutable Playerbots state. Login identity capture remains on the source-verified WorldScript/PlayerScript login thread; refresh on each selected bot login evicts stale epochs and verifies `IsRandomBot` only for bot-account + races 10/11 + headless. `src/IndividualProgression.cpp` adds epoch storage and source-proven read-only getters under shared mutex. Epoch overflow never wraps, failing visible. Logout evicts identity. Old group-downgrade behaviour is preserved with the original true/false cache. ON option is independent of the F14 TBC-stage floor in parent #62.

**Safety gate:** `IndividualProgression.F14.ExperimentalRndbotPlayerVisibility = 0` in dist config, absent-key fallback false, C++ initializer false. Even if ON in a config, forcibly disabled if Playerbots API unavailable or any required Core hook missing: `COSMIC_F14_OBSERVER_HOOK_VERSION`, `COSMIC_F14_WHO_FILTER_HOOK_VERSION`, `COSMIC_F14_VISIBILITY_REFRESH_HOOK_VERSION >= 1`. Only the first two exist in the current test-only default-ALLOW patches; **the real immediate refresh hook is ABSENT**. Therefore F14 visibility remains INERT, normal players and bots see original default behaviour even with these scripts compiled. The future bridge needs a complete, separately tested map-thread observer invalidation implementation, not a macro alone.

**Affected existing paths:** `src/IndividualProgression.cpp`, `src/IndividualProgression.h`, `src/IndividualProgressionPlayer.cpp`, `conf/individualProgression.conf.dist`, plus this register, new contract tests and isolated build workflow. No SQL, DBC, Core/Playerbots/Naxx/Services source commits or host operations; no effective player/entity visibility change. Tests: source+portable tests and linked native Worldserver with original Core prototype patches required; real WHO packet, client redraw, visibility/tap/corpse/multi-attacker regression and owner approval not done. Production install/enable forbidden. Development rollback: close draft/discard child branch without changes to production. Future host deployment requires backups/rollback and explicit CosmicCuddle approval.

## 4 November 2026 — F14 attack/corpse lifecycle registry (IP-side event consumer, separate review-only child)

**Owner/gameplay intent:** later F14 work may need to know which positively verified headless Blood Elf/Draenei RandomBots are fighting which world creature, so that a creature fought only by such bots can eventually be handled consistently with the hidden bots. This entry adds **bookkeeping only**. It hides nothing, sends no visibility refresh, changes no stage, quest, loot, tap or database data, and does not repair Playerbots. Parent is draft #64 (`c2cc14bc`), which inherits #63, #62 and the protected Grim integration #59.

**Source and exact changes:**
- New pure header `src/IndividualProgressionF14LifecycleRegistry.h`: a bounded registry built on the unchanged `F14MultiAttackerPolicy`.
  - Actor tokens are the existing monotonic per-login epochs; 0 means unverified.
  - Creature tokens are issued monotonically and never reused. They are stamped in the live Creature's own `CustomData`, so a recycled GUID, instance id or Creature object cannot inherit an old roster.
  - Only a verified begin creates an entry, seeded from the creature's complete current attacker set.
  - Humans, Altbots, GMs, pets/minions, creatures or unknown participants only mark an entry uncertain.
  - Retirement happens on corpse-ready, respawn, removal from the world (despawn, grid or instance unload), and evade with no verified attacker left. A same-key stale incarnation is dropped, never merged.
  - Every overflow or impossible state poisons the whole registry (fail visible) until config reload.
  - Event-built rosters never carry the complete participant/rights proof, so no entry is ever a concealment candidate.
- New `src/IndividualProgressionF14LifecycleScript.cpp`, compiled only when `COSMIC_F14_ATTACK_EVENT_HOOK_VERSION >= 1`:
  - A `UnitScript` consumer for the three original default-ALLOW prototype hooks (attack target transition, corpse ready, respawned).
  - An `AllCreatureScript` subscriber on the **existing, unpatched** Core hook `OnCreatureRemoveWorld`. `Creature::RemoveFromWorld` calls it first, while map, instance and GUID are still valid.
  - It converts callback pointers to value tokens under one mutex and never stores `Unit*`. The attacker snapshot is a fixed-size array (no allocation under the mutex).
  - Actor identity is read only from the login-thread cache; there are no Playerbots calls on map threads.
- `src/IndividualProgression.cpp` / `.h`:
  - Option `IndividualProgression.F14.ExperimentalAttackLifecycleRegistry`: member false, fallback false. It is forced OFF without the attack-event hook or the Playerbots API. It is an independent opt-in and does not need any other F14 option. The registry is reset on every config (re)load.
  - Logout/relogin expires the previous login epoch after the identity lock is released. Lock order: registry mutex, then identity lock.
  - Read-only `GetF14LifecycleStatus()`.
  - The script is registered from `AddSC_mod_individual_progression()`, so the upstream Grim loader stays byte-identical.
- `src/IndividualProgressionPlayer.cpp`: one line only. The existing `OnPlayerLogin` positive-identity gate gains `|| f14ExperimentalAttackLifecycleRegistry` as a third reason to verify. The bot account, BE/Draenei race, headless session and positive `IsRandomBot` gates are unchanged, so humans, Altbots, GMs and unknown GUIDs stay unverified. No group or stage semantics change.
- `conf/individualProgression.conf.dist`: the new key `= 0`.

**Known gaps (not invented around):**
- Removal from the world now uses the existing Core `OnCreatureRemoveWorld` hook. Bounded capacity with poison, same-key stale replacement and per-object stamps remain as backstops. Instance-unload retirement is proven by source order only, not by a runtime test.
- There is no pet/minion owner-resolution contract, so bot pets mark creatures uncertain.
- Threat-only participants (healers, DoTs without an attack target) are not audited. No tap, loot or quest rights are checked.
- `COSMIC_F14_VISIBILITY_REFRESH_HOOK_VERSION` remains undefined, and every F14 visibility path stays inert.

**Tests:**
- `tests/f14_lifecycle_registry.cpp`: native GCC/Clang, C++17/20, with and without NDEBUG.
- `tests/test_ip_f14_lifecycle_source.py`: source contracts.
- A full native Worldserver link on newest Grim Core `0d754d19` with unmodified Playerbots `e88cc409`, Naxx #292, Services #16 and the original prototypes @ `6cf528c0`.
- No in-game combat, corpse, logout, visibility or client test was done. Production install or enable is forbidden.

**Rollback:** close the draft or discard the child branch. Nothing on any host, database, config, client or Core fork was changed. A future host deployment needs backups, rollback and explicit CosmicCuddle approval.

## 4 November 2026 — F14 stage 2: non-authoritative participant evidence collector (separate review-only child)

**Intent:** record conservative, map-thread **evidence** about who is involved with a creature that verified bots fight, so a later, separate complete rights audit can build on it. This is **bookkeeping only**. It hides nothing, sends no packets, requests no visibility refresh, writes no stage, quest, loot or tap data, and never calls Playerbots. Parent is draft #69 (`1ca9823`).

**CS01 acceptance rule (applied):** Core threat, combat and tap snapshots are **not a complete census** of participants or rights. So this stage **never** sets the pure model's participant proof. It never calls `ReverifyCompleteParticipantFacts` or `ReplaceWithFullyVerifiedRoster`. `IsConcealmentCandidate()` and `HasVerifiedAttackerCandidates()` stay false for every entry. Snapshots can only **add** uncertainty, never remove it.

**Source and exact changes:**
- **`src/IndividualProgressionF14LifecycleRegistry.h`:**
  - **`ParticipantSnapshot`:** a bounded set of value tokens. **`SnapshotFacts`** holds the per-entry result, valid only at the policy generation it was taken at.
  - **`SnapshotCollector`:** a pure, bounded builder with one **total visit budget** (`MaxSnapshotVisits = 64`) shared by the threat list, PvE combat refs and attacker set, **duplicates included**. It stops on the budget, the first unknown participant, participant or attacker overflow, or API unavailability. The runtime `break`s each loop immediately, so the global lifecycle mutex is never held for an unbounded scan (CS01 review).
  - **Zero participants:** a tracked creature with zero observed participants is treated as unknown, so it stays visible.
  - **`ApplyParticipantSnapshot`:** any token-0 participant, overflow, an unenumerable list or a dead creature marks the entry uncertain. Otherwise it only records evidence.
  - **Read-only outputs:** `GetConservativeEvidence` is explicitly non-authoritative and never consumed. `BuildCreatureSnapshot` fills only identity, revision and plain observations; every authoritative proof field stays **false**.
  - **Invalidation:** `OnParticipantEvidence` handles damage, periodic and heal sources; `OnAssistOfActor` handles heals on rostered bots; `OnCreatureLeftCombat` handles combat end and evade.
- **`src/IndividualProgressionF14LifecycleScript.cpp`:** existing `UnitScript` hooks `OnDamage`, `ModifyPeriodicDamageAurasTick` (DoT and HoT), `OnHeal`, `OnUnitEnterCombat`, `OnUnitExitCombat` and `OnUnitEnterEvadeMode`. These are invalidation evidence only, and amounts are never modified.
  - **No snapshot in the same event:** an unverified or unrostered source only adds uncertainty. A snapshot is taken only on a later event from an already-rostered verified bot.
  - **Snapshot contents:** the full unsorted threat list (offline entries included), PvE combat refs, the attacker set and the loot recipient.
  - **Unknown means visible:** a PvP ref, a missing threat list, a creature not in its map, overflow, any loot group, or any human, Altbot, GM, pet, minion, totem, creature or unknown participant.
  - **Creature scope:** a type-scope exclusion only. **Hostility is not verified**, so the pure model's `plainUnscriptedNonEliteHostileNpc` stays false. Rare, elite or boss creatures, ScriptName or AIName, summons, vehicles, charmed units, pets, guardians, totems, triggers, guards, civilians and any NPC flag are excluded.
  - **Untracked creatures:** they return before any lock is taken.
  - **Retirement cleanup:** retirement on corpse, respawn, removal and combat end runs whenever a stamp exists, even if IP itself is disabled (CS01 cleanup edge).
- **`src/IndividualProgression.h`:** three read-only status counters.

**Unchanged:** the config (still `ExperimentalAttackLifecycleRegistry = 0`), `IndividualProgression.cpp`, `IndividualProgressionPlayer.cpp`, the loader, all four pure policy headers, Core, Playerbots and SQL.

**Open needs (stated, not invented):** each of these is required before any hiding can be approved.
- **Complete participant census:** delayed damage, heals and zero-threat effects.
- **Minion and pet ownership.**
- **Loot-group membership** across maps and offline.
- **Quest, skin and kill credit.**
- **The observer half.**
- **The Core per-viewer refresh bridge.**
- **Thread ownership:** there is no Core thread-ownership API. The hooks fire from map updates by construction.
- **An in-game rights audit.**

**Tests:**
- **Native registry tests:** 232 checks on GCC and Clang, C++17 and C++20, with and without NDEBUG. They include budget exhaustion by duplicate flooding, one shared budget across the three ranges, stopping on unknown participants and overflow, and zero participants. They include CS01's named cases: zero-threat, DoT-only, no attack target, caster damage, cross-map/offline loot group, unknown pet owner, enemy creature links, API unavailability, overflow and the logout race. They also show that the pure model never conceals from this stage, even with every observer fact true.
- **Source contracts:** 23, including that all three loops break immediately. Deliberate breakages were verified.
- **CI:** an exact 7-path scope against `1ca9823`, and a full native Worldserver link on #69's pins with an `nm` check of all ten hook overrides.
- **No in-game test was done.**

**Rollback:** close the draft or discard the child branch. Nothing on any host, database, config or client was changed.

## 4 November 2026 — F14 stage 3: verified-owner minion evidence (non-authoritative, separate review-only child)

**Intent:** today every pet, guardian, totem or summon of a verified bot is "unknown", so a creature fought by a bot hunter or warlock always fails visible. This stage records separate, **weaker evidence** that such a minion belongs to a verified bot whose login is current, for a later complete rights audit to use. It is **bookkeeping only and never proof**. It hides nothing, sends no packets, requests no visibility refresh, writes no stage, quest, loot or tap data, adds no flags, and never calls Playerbots. Parent is draft #73 (`8a354e1`), approved by CS01 as a development-only task.

**Source and exact changes:**
- **`src/IndividualProgressionF14LifecycleRegistry.h`:**
  - **`MinionLineage`** holds raw GUID values only, and every default fails. **`LineageMatchesSingleOwner`** is a pure rule. A unit counts only when all of these hold:
    - it is a pet, guardian, totem or summon
    - it is not a vehicle and not possessed
    - its owner is a player
    - its charmer is empty or equals the owner
    - its creator is empty or equals the owner
    - for a summon, summon data is available and the summoner is empty or equals the owner
  - **`MinionOwnerEvidence`** returns the owner's **current** verified login epoch only if the lineage matched; otherwise 0.
  - **`SnapshotCollector::AddMinion`** spends the same 64-visit budget before de-duplication. An unknown owner (0) stops the collector, and there are at most 16 distinct owner epochs; overflow stops it.
  - **Separate storage:** minion owners are kept apart from participants, attackers and the roster, so a minion never becomes an eligible bot token.
  - **Uncertainty is unchanged:** any minion presence still adds uncertainty. First-party `threatCombatAndAttackersObservedOnlyVerifiedBots` stays false when any minion is present. A new, separate evidence field (`observedOnlyVerifiedBotsOrVerifiedOwnerMinions`) and owner count are added.
  - **Owner expiry:** `ExpireActor(epoch)` also invalidates entries whose minion evidence names that owner epoch, so the evidence goes stale and uncertain on owner logout.
  - **Authoritative fields:** the five authoritative `CreatureSnapshot` fields and `IsConcealmentCandidate` stay hard false.
- **`src/IndividualProgressionF14LifecycleScript.cpp`:**
  - **`MinionOwnerEpochOf`** copies only GUID values (`GetOwnerGUID`, `GetCharmerGUID`, `GetCreatorGUID`, `TempSummon::GetSummonerGUID`) and possession and vehicle state into the pure lineage. It reads the owner's epoch from the login-thread cache under `LifecycleLock`, only after the lineage matched. There is no owner, charmer or summoner dereference.
  - **`VisitUnit`** tries a first-party verified bot, then a verified-owner minion, then unknown, in that order. All three bounded loops still `break` immediately.

**Unchanged:** the config, `IndividualProgression.cpp` and `.h`, `IndividualProgressionPlayer.cpp`, the loader, the four pure policy headers, #69 and #73 workflows, Core, Playerbots and SQL.

**Open needs:** these remain before any hiding:
- a complete participant census
- loot-group membership
- quest, skin and kill credit
- hostility
- the observer half and the Core refresh bridge
- a thread-ownership API
- an in-game rights audit

**Tests:**
- **Native registry tests:** 293 checks on GCC and Clang, C++17 and C++20, with and without NDEBUG. They cover every lineage mismatch, a disconnected or unverified owner, evidence kept separate from proof, an unknown owner stopping the collector, minion flooding against the visit budget, owner overflow, and stale evidence after owner logout.
- **Source contracts:** 27, with deliberate breakages verified.
- **CI:** an exact 6-path scope against `8a354e1`, and the same full native Worldserver link and 10-hook `nm` check.
- **No in-game test was done.**

**Rollback:** close the draft or discard the child branch. Nothing on any host, database, config or client was changed.


### F14 event-driven post-retirement one-shot refresh requester — CS01 (4 Nov 2026)

- **Intended behaviour:** default-OFF guarded actual UnitScript consumer queues a one-shot *request for a visibility pass* on a previously tracked creature's engagement, target switch, last attacker, combat retirement, corpse and respawn. The request survives erasing the old F14 tracked token, allowing a future *reveal* to be requested after current hide eligibility disappears. It NEVER denies/changes player or creature visibility itself.
- **Owning component:** CosmicCuddle/mod-individual-progression, experimental CS01 branch `research/cs01-f14-postevent-reveal-request-20261104` (child of frozen Claude IP #78 `4bb8a8e`); **source:** `src/IndividualProgressionF14LifecycleScript.cpp`; tests: `tests/test_ip_f14_postevent_reveal_request_source.py`; workflow: isolated newest Grim #77 Core hook integration; detailed guidance in `docs/F14_POSTEVENT_REVEAL_REQUEST_CONSUMER_2026-11-04.md`.
- **Core version/dependencies:** Grimfeather/azerothcore-wotlk `0d754d1921261dfd939f91060ebc022eae280f71` plus disposable reviewed #56/#67/#76/#77 Core patches; Playerbots pinned `e88cc409` unchanged; Naxx #292 and Services #16 pinned; **experimental compiler-only** `COSMIC_IP_F14_POSTEVENT_REFRESH_EXPERIMENT=1` requires the #77 UnitScript hook, never shipped as an enabled config. `COSMIC_F14_VISIBILITY_REFRESH_HOOK_VERSION` (full-ready) is NOT defined. No SQL, DBC or client patch.
- **Known risks/limits:** a server-side visibility *pass* is not a client ACK or actual hide/reveal. No rights-complete viewer/creature deny, bot logout fanout, prior-hidden per-viewer ledger or proof of human loot/DoT/quest/tap. The only Core event request is still default-FALSE without this experimental source+compile gate. Never activate hide or stage floor from this development proof.
- **Tests:** five source contracts pending hosted CI; full pinned Worldserver native compile/link pending; no server start/gameplay acceptance. Existing source model can be checked without production changes.
- **Live status:** **NOT DEPLOYED; default OFF**. **Decision/approval:** no protected merge/production/feature enablement approved. CosmicCuddle remains final decision-maker. **Rollback:** close/discard the isolated DRAFT; production rollback would require installed-version/backups and an approved plan.


### F14 value-only bot-logout -> owning-map creature refresh — CS01 (4 Nov 2026)

- **Intended behaviour:** when a positively verified selected RandomBot's login epoch expires without Core `AttackStop`, record **only creature key (map ID, instance ID, raw GUID) and incarnation token**; let the live creature consume a one-shot visibility-refresh request in its own map-thread `Unit::Update`, *after* the IP lifecycle lock is released. No rights, concealment, packet ACK, stage changes, or mutating Playerbots read.
- **Owning component/files:** `CosmicCuddle/mod-individual-progression`, `src/IndividualProgressionF14LifecycleRegistry.h`, `src/IndividualProgressionF14LifecycleScript.cpp`, `src/IndividualProgressionF14LogoutRefreshQueue.h`; native/pure/source tests `tests/f14_logout_refresh_queue.cpp`, `tests/test_ip_f14_logout_mapthread_source.py`, `tests/test_ip_f14_postevent_reveal_request_source.py`; review and rollback `docs/F14_LOGOUT_MAPTHREAD_REFRESH_2026-11-04.md`; isolated child of IP #82 `2df1eadb1`.
- **Source refs/dependencies:** pinned Grim Core `0d754d1921261dfd939f91060ebc022eae280f71` plus disposable #56/#67/#76/#77 F14 hooks, Claude IP #78 and CS01 #82 (default-OFF source), unmodified PB `e88cc409`, Naxx #292, Services #16. **Compiler-only** `COSMIC_IP_F14_POSTEVENT_REFRESH_EXPERIMENT=1` in disposable CI. No live config option, SQL, DBC or client patch.
- **Risk/invariants:** value-only queue is bounded to max 4096, rejects recycled incarnation, fails permanently poisoned on overflow. **This is NOT enough to enable hiding**: a previously hidden viewer must have an independent guaranteed fail-visible restore if a queue exhausts, map is unloaded, config changes or packet updates aren't delivered. Core `UpdateObjectVisibility(true)` is not a client acknowledgement. Never hold `LifecycleLock` when making the visibility callback or map-visible object update.
- **Tests/status:** C++ queue and regression/source contracts, plus pinned native full Worldserver compile/link, pending hosted CI at time of entry. Not gameplay tested. No changes on installed live host; flags OFF.
- **Rollback/decision:** discard isolated DRAFT. Do not merge into protected branches, deploy, touch credentials/DB/characters or enable concealment without CosmeticCuddle's explicit approval and one full integrated gameplay acceptance test.


## 5 November 2026 — F14 human threat/assist rights-change owning-map refresh (EXPERIMENTAL, OFF)

- **Intended behavior / owner:** CosmicCuddle; if a previously tracked NPC gains a real-player damage, DoT, healing or assist participant, request a visibility pass on its owning map thread; this cannot be permission to hide or alter human quests, loot, tap or combat.
- **Source ref / owning files:** isolated branch `research/cs01-f14-rights-change-mapthread-refresh-20261105`, child of F14 #83 `1f71b99c`. Modified `src/IndividualProgressionF14LifecycleRegistry.h`, `src/IndividualProgressionF14LifecycleScript.cpp`, successor `tests/test_ip_f14_lifecycle_source.py`; new `tests/f14_rights_refresh_handoff.cpp`, `tests/test_ip_f14_rights_refresh_source.py`, `docs/F14_RIGHTS_CHANGE_MAPTHREAD_REFRESH_2026-11-05.md`, one native CI workflow. Existing `IndividualProgressionF14LogoutRefreshQueue.h` stays unchanged.
- **Dependencies:** Grim Core pinned `0d754d19`, existing Core F14 #56/#67/#76/#77, IP #83, Playerbots `e88cc409`, Naxx #292, Character Services #16. No new SQL/DBC/client/config key, install or migration. Compile-only opt-in `COSMIC_IP_F14_POSTEVENT_REFRESH_EXPERIMENT=1` on disposable runner; no full-ready macro.
- **Safety/known risks:** only a bounded, value-only request (map/instance/GUID/incarnation) is held under the existing lifecycle mutex; future target `OnUnitUpdate` consumes and calls Core outside lock. Poison means stop accepting new requests, NOT live client restoration. Human target, ongoing DoT and all rights classes need complete implementation before any hide. Viewer ledger #85 and Core attribution #86 remain UNWIRED. Do not mistake source tests / native C++ link for client packet or in-game behavior.
- **Tests/status:** new strict source+C++ models and pinned Worldserver native CI requested; outcomes must be read before claiming success. Not merged, not deployed, not enabled; existing Playerbots marker keep-list remains OFF.
- **Rollback and decision:** discard isolated draft, no host or data altered. CosmicCuddle must approve any future combined deployment after backups, installed-version inventory and actual 3.3.5a gameplay acceptance.


## 5 November 2026 — F14 damage/heal refresh-queue poison diagnostics and status (OFF, DRAFT)

- **Intended behavior and owner:** CosmicCuddle; if a future map-thread F14 refresh channel poisons due to human damage/DoT/healer-assist burst or owner logout, the status must report `poisoned=true`, and one warning must be logged irrespective of which event overflowed the queue. NO new hide, restoration, grant or gameplay change.
- **Component/source ref:** `CosmicCuddle/mod-individual-progression`, isolated `research/cs01-f14-refresh-poison-status-20261105`, child of F14 #88 `c6cd97366f080b78a2712238b853025b20584d0a`. Changed `src/IndividualProgressionF14LifecycleScript.cpp`; new `tests/test_ip_f14_refresh_poison_status_source.py`, `docs/F14_REFRESH_POISON_STATUS_2026-11-05.md` and isolated CI. Existing `IndividualProgressionF14LogoutRefreshQueue.h` untouched.
- **Behavior:** shared mutex-held `LogPoisonOnce()` now checks queue poison BEFORE early-return when only the lifecycle registry is healthy; all queue-using hooks call it. Original bot-logout duplicate logger removed. `GetF14LifecycleStatus().poisoned` ORs independently poisoned registry and queue under experimental compile flag. No change to queue capacity, false poison, actual packet route, observer policy, eligibility or data.
- **Dependencies:** exact pinned Grim Core `0d754d19` + F14 #56/#67/#76/#77, IP #83/#88, unchanged PB `e88cc409`, Naxx #292 and Services #16; no extra config/SQL/DBC/client requirement. All live flags OFF and full-ready macro absent.
- **Risks/tests:** a diagnostic is NOT client link restoration, and resetting a queue cannot clear hidden-link obligations if any future concealment is activated. Source tests check one logger, both event categories, independent poison in status and default OFF. Existing #88 rights C++/source and pinned Worldserver native tests must pass before acceptance. No in-game test or host build claimed.
- **Live status/rollback:** not merged, not installed, no host/DB/client action. Rollback by closing/discarding the DRAFT. Requires CosmicCuddle's explicit approval, backups and real 3.3.5a gameplay checks before enabling any future F14 visibility feature.


## 5 November 2026 — Integrated F14 earned-stage floor + rights-map-thread refresh (REAL SOURCE, DRAFT/OFF)

- **Owner/intent:** CosmicCuddle. Keep already earned stage 8–18 for verified selected BE/Draenei RNDBOTs against destructive IP-owned downgrades below 8, while preserving the existing F14 #88/#90 conservative human damage/DoT/healer-assist invalidation and saturated queue health reporting. Never alter humans/Altbots or automatically grant stage8.
- **Owning branch:** `research/cs01-ip-f14-rights-stagefloor-integration-20261105`, based on IP F14 #90 exact `4ec81739efef98adb6fcdc2fa15a731458bfba04`, with Claude #80 rev2 exact `c64c6f7ef496419d6fa82c054035892f1ab91864` nine frozen source/config/test blobs, plus minimal additive four-identity-reason correction in `tests/test_ip_f14_lifecycle_source.py`. Docs `docs/F14_RIGHTS_STAGEFLOOR_SOURCE_INTEGRATION_2026-11-05.md` and new dedicated native CI.
- **Affected executable files:** `src/IndividualProgression.cpp`, `src/IndividualProgression.h`, `src/IndividualProgressionPlayer.cpp`, `src/cs_individualProgression.cpp` plus new `src/IndividualProgressionF14StageFloorPolicy.h`; config `conf/individualProgression.conf.dist`; three new native/GM/source tests and updated existing lifecycle source test. #88/#90 `src/IndividualProgressionF14LifecycleScript.cpp`, registry and queue **left exactly unchanged**. All five preexisting #80-overlay source/config paths verified byte-equal to #83 in #90 parent, preventing silent loss of later modifications.
- **Dependencies:** exact newest pinned Grim Core `0d754d19` and approved experimental F14 #56/#67/#76/#77/#86 patches only on disposable runner, original PB `e88cc409` with selected RNDBOT-only #49/#74 patches CI-only (empty/off preservation list), Naxx #292, Services #16. No new SQL/DBC/client patch or new live config. Stage durability flag `F14.ProtectVerifiedRandomBotStageFloor` **OFF**, all F14 visibility/paid keys OFF and no full-ready concealment macro.
- **Risks/tests:** actual source integration requires exact-branch source/preservation, policy GCC/Clang C++17/C++20, GM successor/login reason, #88/#90 human rights/poison and full pinned Worldserver CI. Native build evidence does not prove positive RNDBOT identity, player threat/loot/tap/quest rights, real packet/client ack or actual game behaviour; prior-hidden ledger #85 and real source-attributed hide #86 not wired. **No activation, merge, DB or gameplay test** approved.
- **Live state/decision/rollback:** UNMERGED DRAFT/NOT DEPLOYED, all options OFF. Close/discard this branch for rollback; any later owner-approved install needs exact installed versions, backups, integrated client gameplay tests and a documented reverse plan.


### 5 November 2026 — #92 source fixture correction (no runtime enablement)

- Initial source-integrated native Actions `42037256826` failed **before compiling**, because the original #92 real-source ancestry (#90) lacked two #86 Core observer pilot fixtures used by the full-native CI workflow. No runtime C++ build failure, and the source/model job succeeded.
- Restored exact read-only #86 Git blobs: `tests/core_patches/apply_f14_viewer_suppression_attribution.py` at `8c00f7b557d7c82e2472768f8c35300df6ff0122`, and `tests/test_ip_f14_viewer_suppression_attribution.py` at `f94f6911052db873e941b74025b90d82c401198d`. The Core source still changes **only on an ephemeral CI checkout**, with the callback explicitly default-FALSE and no positive IP consumer. Scope contracts now require 15 exact child paths plus the two fixture pins.
- Pure source/model and full pinned native CI must be rechecked at the NEW exact head before any success claim. Original Claude #80 stagefloor nine blobs and #90 rights/queue native files remain unchanged. No merge, deployment, flag, config, SQL, database, DBC or client change. Rollback: discard this DRAFT.

### F14 pure prior-hidden restoration protocol imported onto actual IP #92 source (5 Nov 2026, DRAFT/OFF)
- **Owner / source:** CosmicCuddle / CS01-IP; copies Claude CS03-IP's exact unchanged #94 pure ledger and restore protocol source (original #94 head `61302474b2c0e2acfcc6b5c32036dde1517e43c5`) into separate child of real IP #92 via CI-only #96 `869325e7d78391b6924901699093c58487aec2d8`; original developer branch untouched.
- **Intended behaviour:** bounded, conservative, per-viewer F14-only server link evidence; previous unproven concealment requires restore, no positive owner/pair rights inferred, no session/creature incarnation guess and **no client ACK** claimed. Pure headers remain **UNWIRED** and do not grant concealment.
- **Affected source/tests:** adds `src/IndividualProgressionF14PriorHiddenLedger.h` (exact original blob `2250bae56bb09a810d337927f738bd3cbcf5fddd`), `src/IndividualProgressionF14ViewerRestoreProtocol.h` (`f520356a8152d98580751604f4649fe1b564f072`), `tests/f14_viewer_restore_protocol.cpp` (`9bce90ed2c3e0f05dc41583d8e96b4f53f661422`), a source gate/test workflow and design note. All existing IP runtime files and #92 lifecycle registry remain byte-identical.
- **Dependencies:** #92 newer registry blob `2d6bf7fb473ae118be35a0c9f98276b8bed1e2e8`, #96 isolated combined Core/PB/Naxx/Services verification. No config/SQL/DB/DBC/client patch. All F14/paid default OFF.
- **Risks:** pure model is not thread safe and not a live observer; server link or SendDirectMessage function call cannot prove object presentation or restoration on a 3.3.5a client. Future wiring must use map-thread ownership, source-attributed positive selected RNDBOT-only proof, full human rights and separately validated restore completion. Do not clear ledger through unproven client state.
- **Tests / live status:** dedicated GCC/Clang × C++17/C++20 × NDEBUG source/model CI planned; do not claim new exact-head success before hosted results. Original #96 source cross-header compatibility had SUCCESS on its own head, but this does not certify copied final branch. No live server, binary, DB/client, merge or deployment changes.
- **Decisions and rollback:** owner controls any eventual positive visibility feature and complete combined release. Reject this DRAFT to discard the source import; original Claude #94 and protected #92 remain unchanged. Testing must include restored viewer targetability/client objects after all combat/corpse/logout/map/overflow events.

### F14 conservative viewer rights + restoration protocol joint gate (5 Nov 2026; CS01; DRAFT/OFF)
- **Intended behaviour:** pure, fail-visible composition of existing F14 combat/observer policy and original Claude #94 prior-hidden protocol. If a current viewer–creature pair's complete rights and independent owning-map provenance are unproven, never consider hypothetical concealment. All source authority flags default false. The only positive model outcome is explicitly `HypotheticalModelOnly`, never permission to activate hiding.
- **Owner/components:** CosmicCuddle; CS01 Maintenance, child of combined IP [DRAFT #97](https://github.com/CosmicCuddle/mod-individual-progression/pull/97) exact parent `d8aa20cb4f59df7caceab7842247f38d003867d5`. Original Claude #94 and all established IP/Naxx/PB/Services runtime untouched.
- **Affected files:** additive `src/IndividualProgressionF14ViewerRightsGate.h`, `tests/f14_viewer_rights_gate.cpp`, `tests/test_ip_f14_viewer_rights_gate_source.py`, `.github/workflows/ip-f14-joint-rights-gate-source-20261105.yml`, `docs/F14_JOINT_VIEWER_RIGHTS_GATE_2026-11-05.md`, and this append-only entry. No executable module source includes the pure gate. No configs, SQL, DBC/client changes.
- **Dependencies:** existing F14 CombatVisibilityPolicy; exact Claude #94 ledger/restore protocol blobs `2250bae5...`, `f520356a...`; #92 updated lifecycle registry `2d6bf7fb...`; future positive policy requires full current human rights, viewer era, actor identity, current attack and independently safe restore across session/incarnation. Existing Core #93/#95 observers are only send-call attempts.
- **Known risks:** a synthetic model-positive input is NOT live proof. Existing threat/attacker/tap snapshots cannot establish group quest/loot/DoT/target/spell/minion/assist/kill rights. Client object rendering and ACK cannot be inferred from send attempts; no ledger clearance. No positive Core callback or gameplay permission is connected.
- **Tests/live status:** 4 compiler configurations × debug/NDEBUG pure tests and exact-child source/off-gates in hosted workflow; do not claim PASS before inspecting completed exact-head Actions. All F14 and paid options OFF; no launched Worldserver, installed host/core, DB or in-game test.
- **Owner decisions/rollback:** no concealment until complete rights and controlled 3.3.5a client restoration, installed source/DB inventory, backups and owner approval. Reject DRAFT to roll back; deployed environment unchanged.

### F14 Core direct human/pet/loot interest veto (5 Nov 2026; CS01 DRAFT/OFF)
- **Intended behaviour:** negative-only, directly observed per-viewer keep-visible veto after (never before) a future positive F14-specific Core query. Viewer selection, direct combat/victim, pet selection/combat/victim, viewer loot recipient, *any* group-loot tap, dead target, cross-map/out-of-world pair and GM require visibility. Existing no-listener/default-FALSE F14 Core query means NO active suppression.
- **Owner / component:** CosmicCuddle / CS01-IP; CI-only disposable `Grimfeather/azerothcore-wotlk` pinned `0d754d1921261dfd939f91060ebc022eae280f71`, source child of actual #92 + pure #94 model integration #97 and human pair-rights gate #98 (`0379602d74753bc239cefba1810635b10adb51fb`); original Claude source unchanged.
- **Files / versions:** add `tests/core_patches/apply_f14_direct_interaction_veto.py`, `tests/test_ip_f14_direct_interaction_veto_source.py`, dedicated pinned workflow, `docs/F14_CORE_DIRECT_INTERACTION_VETO_2026-11-05.md`, and this entry. Patch only `src/server/game/Entities/Player/PlayerUpdates.cpp` in disposable Core, after exact #86/#93/#95 test prototypes. Existing Core, IP, Playerbots, Naxx, Services protected source remains unchanged.
- **Dependencies:** direct Core `Player::GetTarget`, `GetVictim`, `GetPet`; `Creature::GetLootRecipientGUID`, `GetLootRecipientGroupGUID`; Pet/Unit target/victim, existing pinned `Pet.h`; earlier default FALSE source F14 query. No SQL, DBC, client patch or live config. Experimental/paid flags OFF.
- **Known risks:** this is a **veto only**, not a complete rights census; missing group quest/kill/loot/DoT/spells/assist/totems/guardians/nearby aggro evidence must fail visible elsewhere. It is not a client ACK, server packet delivery or ledger clearance. Do not register a positive hide consumer based merely on this helper.
- **Tests/status:** exact two Core visibility path source assertions, pinned API and short-circuit checks, negative-only source review and optional disposable native Worldserver compile. Status must be checked at the exact GitHub Actions commit; no live game/DB/client tests or deployment.
- **Owner decision/rollback:** owner approval before full F14 enablement, production source installation or game test. Drop this draft branch to revert; no live rollback needed.

### F14 Core group membership / bounded active aura negative veto (5 Nov 2026; CS01 DRAFT/OFF)
- **Intended behaviour:** enhance the existing #99 one-file pinned Core negative-only viewer veto so any currently targeting/fighting charmed unit or Guardian, any grouped viewer, >64 applied creature auras, unknown/null aura application/caster or any player-cast aura (bots included) blocks a FUTURE explicit F14 hide, even if direct player/pet target/loot checks are clean. This is deliberately conservative, may make eligible NPCs remain visible and cannot grant concealment.
- **Owner/component/version:** CosmicCuddle / Maintenance CS01; child of #99 exact `0856c31fb43731821f45405ce6be8f8bebc7d4bc`; disposable pinned Grim `0d754d1921261dfd939f91060ebc022eae280f71`, original #86/#93/#95 overlays and #99 helper. Claude #94 prior-hidden model and actual IP #92 game source unchanged.
- **Affected files:** `tests/core_patches/apply_f14_core_group_aura_veto.py`, `tests/f14_core_group_aura_veto_model.cpp`, `tests/test_ip_f14_core_group_aura_veto_source.py`, `.github/workflows/ip-f14-core-group-aura-veto-model-20261105.yml`, `docs/F14_CORE_GROUP_AURA_VETO_2026-11-05.md`, and this append. Only disposable Core `src/server/game/Entities/Player/PlayerUpdates.cpp` helper changes upon future test overlay. No protected modules/DB/conf/SQL/DBC/client modifications.
- **Dependencies:** Unit::GetCharm and Unit::GetGuardianPet (real pinned Core), Player::GetGroup, Creature/Unit::GetAppliedAuras, AuraApplication::GetBase, Aura::GetCasterGUID, ObjectGuid::IsPlayer and #99 direct/pet/loot helper, existing default-FALSE F14 Core script query. No new runtime features or migration dependencies; all flags OFF.
- **Known risks:** scanning aura map in a visibility hook would have hot-path cost if a positive policy is ever enabled, bounded to 64 entries. This is a **negative veto, NOT complete quest, group, threat, assist, pet, spell/DoT ownership proof**. Real-world game/client visibility restoration is not observable from server send attempts. No positive script listener and no ledger clearance.
- **Tests/live status:** Python exact 6-path/immutable source checks, compiler-run original transformed Core helper under stubbed APIs in GCC+Clang C++17/C++20 and NDEBUG normal; pinned Core signatures checked. New overlay's full native Worldserver build required before calling native compiled; no deployed live changes or completed game tests.
- **Owner decision/rollback:** CosmicCuddle controls positive F14 hide and full combined release. Reject isolated DRAFT to roll back; #99 and live server unaffected.

### F14 active viewer NPC / alternate kill-credit quest negative veto (5 Nov 2026; CS01 DRAFT/OFF)
- **Intended behaviour:** extend the existing pinned Core #99/#100 negative-only per-viewer F14 helper to keep a real player's quest creature visible if any current **INCOMPLETE** quest-log slot positively names its creature entry or one of its alternate `CreatureTemplate::KillCredit` entries. Unknown active quest template fails visible. A negative or absent objective does not grant hide; positive F14 owner policy remains unregistered/default FALSE.
- **Owner/components/version:** CosmicCuddle / CS01 Maintenance; exact child of #100 `8d9bb660116d196e1ea8b9d20e72f7bfb549825b`; disposable pinned Grim Core `0d754d1921261dfd939f91060ebc022eae280f71` (not protected Core fork). Claude #94 exact pure model and existing #92 IP stagefloor/rights preserved.
- **Affected paths:** adds `tests/core_patches/apply_f14_core_active_quest_veto.py`, `tests/f14_core_active_quest_veto_model.cpp`, `tests/test_ip_f14_core_active_quest_veto_source.py`, dedicated source+native CI workflow, `docs/F14_CORE_ACTIVE_QUEST_VETO_2026-11-05.md`, and this append. The patch only touches disposable Core `src/server/game/Entities/Player/PlayerUpdates.cpp`. No protected IP/runtime, PB, Naxx, Services, SQL, config, DBC/client or host changes.
- **Dependencies:** real Core `GetQuestSlotQuestId`, `GetQuestStatus`, `sObjectMgr->GetQuestTemplate`, `Quest::RequiredNpcOrGo`, `Quest::RequiredNpcOrGoCount`, `CreatureTemplate::KillCredit`, `MAX_QUEST_LOG_SIZE`, `QUEST_OBJECTIVES_COUNT`, `MAX_KILL_CREDIT`. Only used behind existing default-FALSE F14 source hook. No migrations.
- **Risks:** limited known NPC objectives, not complete quest item drops, gossip interactions, scripted quest credit, skinning, group rights, pending spells or real-player assist/DoT/corpse rights. Use a bounded quest log and fail visible when active quest template missing. More native/client tests required; false negatives for unrecognized quest interest are **not** authorization to conceal because no positive F14 provider exists.
- **Tests/live state:** six-path source + original #99/#100 patcher sha preservation, exact transformed Core C++ stub tests under eight compiler configs; pinned Worldserver native C++ compile/link must separately be verified before calling pass. No live/client/DB test or deployment, all F14 and paid flags OFF.
- **Decisions/rollback:** only owner may approve the complete positive policy and combined rollout after real client/host backups and restoration. Reject isolated DRAFT to revert; nothing installed.

### F14 per-player creature quest-loot visibility veto (5 Nov 2026; CS01 DRAFT/OFF)
- **Intended behaviour:** extend #99/#100/#101 per-viewer keep-visible Core guard with actual `LootTemplates_Creature.HaveQuestLootForPlayer(creatureTemplate->lootid, viewer)`. TRUE means do not hide; FALSE is **not** proof of no loot or quest rights. Unchanged default-FALSE positive F14 script hook means no hiding.
- **Owner/components/versions:** CosmicCuddle / CS01 Maintenance; exact parent IP #101 `be42db4cf4c1a89d300aa607118c3690b4d1f287`; disposable pinned Grim Core `0d754d1921261dfd939f91060ebc022eae280f71`. Original Claude #94 pure protocol and protected Core unchanged.
- **Files:** `tests/core_patches/apply_f14_core_quest_loot_veto.py`, `tests/f14_core_quest_loot_veto_model.cpp`, `tests/test_ip_f14_core_quest_loot_veto_source.py`, `.github/workflows/ip-f14-core-quest-loot-veto-native-20261105.yml`, `docs/F14_CORE_QUEST_LOOT_VETO_2026-11-05.md`, this register appendix. Only the disposable runner Core `src/server/game/Entities/Player/PlayerUpdates.cpp` is patched.
- **Dependencies:** Core `LootMgr.h`, exported `LootTemplates_Creature`, `LootStore::HaveQuestLootForPlayer`, `CreatureTemplate::lootid`; parent #101 quest template/source and #100 group/aura/charm/guardian, #99 target/pet/loot, #95 source-attributed OFF observer. No SQL/DBC/client/host dependencies added.
- **Risks:** loot store TRUE gives a negative-only veto but FALSE cannot prove no scripted, group, item source, skinning, kill credit, quest, assistance or client targetability rights. Potential rare-path scan overhead if any future positive F14 hook is approved; no client ACK and no prior-hidden ledger clearance. Do not turn into positive authorization.
- **Tests/live status:** exact six-path / immutable original patchers, eight C++ compile/model configurations with direct quest-loot conditions, actual pinned Core API source checks and full combined disposable native Worldserver compile/link in CI. Verify exact-head results before PASS. All F14/paid defaults OFF; no protected source, DB, production or game test.
- **Owner decision/rollback:** complete real-player rights and restoration plus CosmicCuddle approval required before enablement. Reject this isolated DRAFT to revert, no live restore required.

### F14 exact Core GUID send-attempt to original Claude restore-protocol evidence (5 Nov 2026, CS01 DRAFT/OFF)
- **Intended behaviour:** pure, UNWIRED adapter of original #93 F14-source-attributed GUID OUT-OF-RANGE and #95 GUID CREATE post-`SendDirectMessage` call facts into *only* the original Claude #94 `ObserveProposedBatchFlush` evidence stage. Require exact viewer session epoch, owning-map/instance, creature incarnation and GUID, source tag, post-send call, a prior F14 suppression and matching OUT/CREATE direction. Reject all late notifications after global restore freeze AND reject an OUT attempt if its exact viewer/creature pair already owes restoration after stop, death, logout or viewer rights/era change. **Never treat server-call evidence as client ACK or complete a ledger.**
- **Owner/component/ref:** CosmicCuddle; CS01 Maintenance; child of [DRAFT IP #102](https://github.com/CosmicCuddle/mod-individual-progression/pull/102) exact `aa60e5892d98509d6bcbf62b791eb0c759018766`, while Claude's original #94 protocol `f520356a...` and ledger `2250bae...` are unchanged. Source provenance from immutable #93/#95 CI-only Core overlays; no real source listener registered.
- **Affected files:** additive `src/IndividualProgressionF14GuidSendAttemptEvidence.h`, `tests/f14_guid_send_attempt_evidence.cpp`, `tests/test_ip_f14_guid_send_attempt_evidence_source.py`, dedicated pure GitHub workflow, `docs/F14_GUID_SEND_ATTEMPT_EVIDENCE_2026-11-05.md`, this append-only register entry. Existing `src/*.cpp`, Core, Playerbots, Naxx, Character Services, config, SQL, DBC/client and host untouched.
- **Dependencies:** #92 real registry, #94 unchanged Protocol + PriorHiddenLedger, #93/#95 exact per-GUID source-attributed send-call semantics, single owning map thread/serialized Protocol access; no new runtime/SQL/DBC/client dependency.
- **Known risks:** caller-provided booleans are NOT authority on the real server; no client object ACK exists in 3.3.5a, so even matching CREATE send calls do not satisfy reappearance or targetability. Source-stage upgrade cannot imply a complete human-rights census or safe positive F14 hide. Global-frozen evidence remains frozen; future activation would need a separately reviewed actual Core/IP bridge.
- **Tests/status:** GCC/Clang C++17/C++20 normal/NDEBUG real original-protocol model, synthetic session/map/incarnation/direction/duplicates/stop/death/global freeze; exact six-path source scope, original blob/flag checks, #93/#95 read-only source pins. Check exact-head CI before asserting PASS. No full Worldserver runtime consumer, install, DB or 3.3.5a client test.
- **Owner decision/rollback:** all F14 and paid flags OFF, no merge/deploy; CosmicCuddle controls any future enabled/test candidate. Reject isolated draft to revert; live state unchanged.

### F14 real Core tagged per-GUID observer registration, default OFF (5 Nov 2026; CS01 DRAFT)
- **Intended behaviour:** compile/register a genuine `WorldObjectScript` subclass only with an explicit disposable build macro, subscribing to pinned #93 F14-source-attributed per-GUID OUT-OF-RANGE and #95 CREATE **post-`SendDirectMessage` call-attempt** hooks. Always return **FALSE** from CREATE attribution. Count valid and invalid calls in aggregate only and issue at most one generic diagnostic log per category; **no GUID/player identity retained**, no positive hiding or restoration claim.
- **Owner/component/version:** CosmicCuddle / CS01 IP lifecycle, child of [#103](https://github.com/CosmicCuddle/mod-individual-progression/pull/103) exact `b2b546e490d2ce5966dce610086b32e6ad3012b7`. Disposable pinned Grim Core `0d754d1921261dfd939f91060ebc022eae280f71` with original #86/#93/#95 and negative Core #99–#102 overlays. Claude's original #94 ledger/protocol blobs and source #92 stage-floor/rights untouched.
- **Affected files:** `src/IndividualProgressionF14LifecycleScript.cpp` receives isolated macro-guarded observer class and registration; add `tests/test_ip_f14_real_core_guid_observer_source.py`, `.github/workflows/ip-f14-real-core-guid-observer-native-20261105.yml`, `docs/F14_REAL_CORE_GUID_OBSERVER_2026-11-05.md` and this append. Original lifecycle logic remains byte-identical when guard is absent. No Core fork, PB/Naxx/Services, config/SQL/DBC/client/DB/host edits.
- **Dependencies:** `WorldObjectScript` / three exact Core F14 batch hook enums and callbacks, `Player::IsInWorld/GetMap`, `ObjectGuid::IsEmpty/IsCreature`, `LOG_INFO/LOG_ERROR`; compile only with `COSMIC_IP_F14_TAGGED_GUID_OBSERVER_EXPERIMENT=1` **and** `COSMIC_F14_ATTACK_EVENT_HOOK_VERSION>=1`. No production default flag. No new schema or client patch.
- **Risks:** the post-send callback lacks independently verified viewer login epoch and retired creature incarnation; callback does **not** feed these incomplete facts to Claude's #94 or the pure #103 adapter, clear a prior-hidden ledger, send a packet or claim client ACK. Unrelated hook scripts could nominate CREATE; this observer always says FALSE. Real host installed versions and 3.3.5a client restore remain unknown. Counters are diagnostic only.
- **Tests/state:** exact five-path and byte-for-byte existing lifecycle source preservation, negative-only source checks, full disposable Worldserver native compile/link with explicit test-only macro, compiled-symbol verification. CI result must be checked at exact head; no live gameplay or production deployment.
- **Owner/rollback:** all paid/F14 concealment options OFF, CosmicCuddle must approve any integration, runtime F14 positive policy or combined test. Reject DRAFT; no live rollback required.

### F14 independently stamped live human viewer login epoch — diagnostics-only (5 Nov 2026; CS01 DRAFT/OFF)
- **Intent:** complement the #104 real Core GUID attempt observer with an actual `PlayerScript` login/logout stamp. Issue a nonzero strictly increasing, never-reused uint64 epoch to a non-headless Player login **only for current normal accounts (never classified bot/excluded accounts)**, bind it to the full GUID in that Player object's existing `CustomData`, invalidate it at logout and reject #104 anonymous diagnostics if the current viewer lacks a valid in-world session stamp. This epoch is **not** a completed F14 prior-hidden session/creature authority.
- **Owner/components/source:** CosmicCuddle, CS01 IP maintenance; child of [IP #104](https://github.com/CosmicCuddle/mod-individual-progression/pull/104) `3c273c8060eb9f1f90c01f76669b9bec0d1d8935`, pinned Grim Core `0d754d1921261dfd939f91060ebc022eae280f71` for disposable testing. Unchanged original Claude #94 ledger/protocol and #103 pure adapter.
- **Affected paths:** add `src/IndividualProgressionF14HumanViewerEpoch.h`, edit **only** macro-guarded blocks in `src/IndividualProgressionF14LifecycleScript.cpp`; add `tests/f14_human_viewer_session_epoch.cpp`, `tests/test_ip_f14_human_viewer_session_epoch_source.py`, `.github/workflows/ip-f14-human-viewer-session-epoch-20261105.yml`, `docs/F14_HUMAN_VIEWER_SESSION_EPOCH_2026-11-05.md`, this register appendix. No original IP gameplay, PB/Naxx/Services, Core fork, paid source, SQL/conf/DBC/client/host edits.
- **Dependencies:** actual Core `PlayerScript::OnPlayerLogin/OnPlayerLogout`, `Player::CustomData` via `DataMap::Get/GetDefault`, `WorldSession::IsHeadless`, `ObjectGuid::GetRawValue/IsPlayer`, C++ `std::atomic`. Enabled only when developer build explicitly sets `COSMIC_IP_F14_TAGGED_GUID_OBSERVER_EXPERIMENT=1` AND the existing F14 Core lifecycle hook version is present; normal build and all F14/paid settings OFF.
- **Risks:** player login/logout callback ordering, owner map-thread and concurrency need actual 3.3.5a run tests; a monotonic viewer stamp alone cannot recover a historical **creature incarnation** for a post-OUT Core send call, verify complete human rights, or prove client reappearance. Do not feed original #103 adapter with guessed missing facts. Counter exhaustion fails with epoch zero, no wrap.
- **Tests/state:** exact seven-path source isolation, byte-for-byte original #104 lifecycle reconstruction, original Claude Git blobs pinned, eight GCC/Clang C++17/20 NDEBUG/normal pure provenance cases, and an explicit opt-in CI-only pinned Worldserver build gate when verified. No runtime/gameplay, 3.3.5a client, or production proof.
- **Owner authority/rollback:** no positive suppression, ledger clear, packet changes, migrations or live state. Reject DRAFT to revert. Any installed test/deployment requires CosmicCuddle's approval and real backups/rollback.

### F14 F14-only suppression decision matched current creature stamp/registry snapshot (5 Nov 2026; CS01 DRAFT/OFF)
- **Intended behaviour:** add a CI opt-in `WorldObjectScript::OnF14CreatureSuppressionDecision` subscriber to the existing #104/#105 observer, recording only aggregate counts for a source-attributed F14 positive decision with current human normal-account login epoch and current NPC full GUID/map/instance/`Creature::CustomData` incarnation matching the #92 lifecycle-registry entry. All missing/poisoned/mismatched facts reject. A generic Core link change, post-OUT GUID, or current stamp alone is NOT previous-hidden/client-delivery evidence. Current F14 positive policy is absent/default FALSE, so callback dormant.
- **Owner/source:** CosmicCuddle, CS01 Maintenance. Child of #105 exact `48c0e3613473b2b48cbea4830fdba68b968bdc74`; disposable pinned Grim Core `0d754d1921261dfd939f91060ebc022eae280f71` with #86 source-specific decision callback and earlier #93/#95 GUID send-call + negative Core #99–#102. Claude #94 ledger/protocol, #103 pure adapter, paid expansion and original IP runtime semantics unchanged.
- **Affected files:** new `src/IndividualProgressionF14SuppressionDecisionIdentity.h`; narrow opt-in callback/counters in compiled `src/IndividualProgressionF14LifecycleScript.cpp`; `tests/f14_suppression_decision_identity.cpp`; `tests/test_ip_f14_source_decision_creature_snapshot.py`; dedicated CI workflow; `docs/F14_SOURCE_DECISION_INCARNATION_SNAPSHOT_2026-11-05.md`; this append-only register. No Core fork, Playerbots, Naxx, Services, conf/SQL/DBC/client/DB/host edits.
- **Dependencies:** exact #86 `WORLDOBJECTHOOK_ON_F14_VIEWER_CREATURE_SUPPRESSION_DECIDED` Core interface; #105 viewer `CustomData` login epoch; existing #92 `F14CreatureIncarnation` stamp and registry `Lookup`; `std::try_to_lock`; explicit `COSMIC_IP_F14_TAGGED_GUID_OBSERVER_EXPERIMENT=1` only in disposable CI, never owner config. No migrations.
- **Risks and limits:** Callback fires only after a future positive suppression decision, which **currently cannot happen** because no positive listener. This is decision-source identity diagnostics, **not guaranteed pre-unlink map-thread proof**, human rights, previous-hidden record, client ACK or creature restoration. Never feed original Claude #94 ledger with these facts; only anonymous counters, no per-pair state, locks fail-closed.
- **Tests/live status:** exact seven-path source/byte-identical #105 lifecycle reconstruction, original Claude #94 and #103 blob pin, conservative pure C++ snapshots in eight compiler modes, full pinned Worldserver compile/link with opt-in macro and actual callback symbol required. Mark each exact CI job status only after verifying it. No real gameplay or live environment changes.
- **Owner decision and rollback:** all F14/paid options OFF. Requires CosmicCuddle's explicit approval, complete independent player rights, installed inventory, backups/rollback and client tests before any combined deployment. Reject isolated DRAFT to revert; no production rollback needed.

### F14 source-attributed *before viewer-link mutation* Core intent (6 Nov 2026; CS01 DRAFT/OFF)
- **Intent and behaviour:** add a new **Core-only, disposable** #86 F14-specific pre-link observation hook AFTER `f14PositiveSuppression` is evaluated but **BEFORE** either batch/direct viewer-link update or creature CREATE/OUT update construction. The F14 policy query remains default FALSE and **no registered positive hide provider exists**. The actual IP compiled lifecycle's opt-in observer records separate anonymous current-viewer/current-creature **pre-link** and existing **post-link** source identity diagnostics; all previous #106 consumer semantics remain unchanged.
- **Owner/version/branch:** CosmicCuddle; CS01 Maintenance child of [IP DRAFT #106](https://github.com/CosmicCuddle/mod-individual-progression/pull/106) `46947e4c59a34a3de1ecc8cfb2f3bcc52e975154`; disposable pinned Grim Core `0d754d1921261dfd939f91060ebc022eae280f71` + #86/#93/#95 and rights #99–#102. Original Claude #94 prior-hidden/restore files and #103 adapter preserved.
- **Files:** new `tests/core_patches/apply_f14_preunlink_suppression_decision.py` (four temporary Core files only); `src/IndividualProgressionF14LifecycleScript.cpp` guarded callback and shared synchronous inspector; `tests/test_ip_f14_preunlink_source_attribution.py`; scoped native workflow `.github/workflows/ip-f14-preunlink-source-attribution-native-20261106.yml`; design note; this append. No paid source, production Core fork, IP progression rules, other modules, configs, SQL, DBC/client/DB/host changes.
- **Dependencies:** #86 source-specific positive F14 decision, Core `Player::UpdateVisibilityOf` direct/batch, `ScriptMgr/WorldObjectScript`, existing #105 human `Player::CustomData` login epoch, #92 creature stamp/registry, #106 fail-closed identity classifier. Compile observer only with `COSMIC_IP_F14_TAGGED_GUID_OBSERVER_EXPERIMENT=1` on temporary CI builds; normal default OFF.
- **Risks:** pre-link event proves **code-site ordering only**. It is after a positive hide policy decision, not independent map-owner-thread evidence, guaranteed OUT/client ACK, rights clearance or approved positive F14 scope. No per-pair historical hidden record is created or Claude #94 ledger cleared; no packet/client interaction. Callback dormant with default FALSE F14 query; full human rights and 3.3.5a reappearance/targetability remain unproven.
- **Test status:** new synthetic two-path, fail-atomic/reapply-refusal Core overlay tests plus source/immutability tests; dedicated pinned native Core/IP/Playerbots/Naxx #292/Services #16 Worldserver link and symbols. **Check exact-head CI before saying PASS.** No actual host/client gameplay or backup restore test.
- **Owner approval/rollback:** no protected merge, deployment or activation without CosmicCuddle's explicit approval and verified installed baseline/backups. Reject the isolated draft to revert; live environment untouched.


### F14 current Map::Update *invocation* diagnostics (6 Nov 2026; CS01 isolated DRAFT/OFF)
- **Intent/behaviour:** distinguish a real current synchronous pinned-Core `Map::Update` call stack from a merely matching viewer/creature Map pointer in experimental F14 pre/post source identity observation. A pooled worker thread is never cached as map authority; nested frames restore the preceding thread-local Map token on exit. If a current same-map snapshot originates outside `Map::Update`, the opt-in observer rejects/counts it, with F14 hiding still disabled.
- **Owner/branch/version:** CosmicCuddle, CS01 Maintenance; isolated child of [IP DRAFT #107](https://github.com/CosmicCuddle/mod-individual-progression/pull/107) `0697960f3f726c5abe48dd10138467e854086f6b`. Disposable exact Grim Core `0d754d1921261dfd939f91060ebc022eae280f71`, not owner-installed Core proof.
- **Source and dependencies:** two Core files (`Map.h`, `Map.cpp`) changed **only in a disposable overlay** by `tests/core_patches/apply_f14_map_update_invocation_diagnostic.py`; existing macro-gated `src/IndividualProgressionF14LifecycleScript.cpp` receives one additional negative-only frame check and `Map.h` include; new `tests/test_ip_f14_map_update_invocation_source.py`, source-only CI workflow `.github/workflows/ip-f14-map-update-invocation-source-20261106.yml`, design note `docs/F14_MAP_UPDATE_INVOCATION_SOURCE_AUDIT_2026-11-06.md`, this append. Earlier Claude #94 and #103 evidence unchanged. No config, SQL, DBC, client, DB, Playerbots, Naxx, Services or owner host modifications.
- **Risks:** a scoped `Map::Update` invocation token is **not** proof of exclusive map scheduling/thread ownership, comprehensive player rights, a prior-hidden pair, client ACK or restoration. Callers outside a frame (e.g. map enter/teleport) fail diagnostics. The Core patch must be applied to a pinned disposable tree before compiling the IP observer with the test-only `COSMIC_IP_F14_TAGGED_GUID_OBSERVER_EXPERIMENT=1`; never compile the experimental IP consumer against unmodified Core. No positive F14 hiding callback exists or may be inferred.
- **Test status/live:** exact-anchor patch/RAII/rollback/refused-double-patch fixture tests, pinned source-only GitHub CI and unchanged pure viewer/creature C++ models are requested. **No native Worldserver compilation or in-game/client testing is claimed for this child draft**; check exact CI before asserting test results. No live server touched.
- **Owner decision/rollback:** owner requires one coherent combined test and explicit deployment approval after installed inventory and real recoverable backups. Close/reject this child DRAFT to discard without a production rollback. F14 and paid flags stay OFF.

### F14 actual *pre-positive-policy* current map-frame negative veto (6 Nov 2026; CS01 stacked DRAFT/OFF)
- **Intended behaviour:** enforce a new F14-only, strictly negative, fail-**visible** short-circuit **before** the optional `ShouldF14SuppressCreatureForViewer` policy query in **both** pinned Core `Player::UpdateVisibilityOf` paths. Require viewer/creature in-world, exact same live Map, and current `Map::Update` frame marker from #108; fail closed to ordinary Core baseline visibility off-frame, on map entry and on stale/cross-map state. Keep the existing #99–#102 direct targeting/pet/group/aura/quest/loot veto and original default-FALSE policy untouched.
- **Ownership/source pin:** CosmicCuddle; CS01-IP stacked on [#109](https://github.com/CosmicCuddle/mod-individual-progression/pull/109) exact `566c9524f81ca537623a95789568bd8a708a082f`. Disposable original Grim Core `0d754d1921261dfd939f91060ebc022eae280f71` plus reviewed exact Core #86/#93/#95/#99–#102, #107 pre-link and #108 Map-frame overlays; selected Playerbots `e88cc4099e69f35126b28942a412ca702d20453b`, Naxx #292 and Services #16 retained for native integration.
- **Files/dependencies:** new `tests/core_patches/apply_f14_prequery_map_frame_hard_veto.py` patches only disposable Core `PlayerUpdates.cpp`; `tests/test_ip_f14_prequery_map_frame_hard_veto.py`, `tests/f14_prequery_map_frame_hard_veto_model.cpp`, scoped source and pinned native workflows, `docs/F14_PREQUERY_MAP_FRAME_HARD_VETO_2026-11-06.md` and this register append. No production owner Core fork or IP runtime code, Playerbots/Naxx/Services gameplay, SQL, schema, config, DBC/client or host changes. The observer remains guarded by `COSMIC_IP_F14_TAGGED_GUID_OBSERVER_EXPERIMENT`.
- **Known risks and assurance boundary:** this is **actual source negative gating**, unlike #108's diagnostic-only observer, but proves only **synchronous Map::Update call context**, not exclusive owner thread, all human rights, positive selected RNDBOT-only identity, historic prior-hidden pairing, client ACK or restoration. It cannot cause hide alone: no positive listener registered and F14 default FALSE. Future positive policy requires independent rights/selected bot/restore evidence and explicit CosmicCuddle sign-off.
- **Tests/live status:** strict two-path pre-query source ordering and fail-no-write/reapplication fixture assertions; 2,048-case pure C++ conjunctive gating model; source-only CI and an isolated pinned **full Worldserver compile/link plus compiled symbols** must be verified on exact heads before claiming success. Never infer native/client PASS from source tests. Actual host/client gameplay, effective installed versions and backup restore still untested.
- **Decision/rollback:** keep disabled/unmerged. Reject the isolated draft and disposable Core overlay for rollback; no live rollback necessary. One complete owner-approved combined in-game candidate only after the full release gate and verified backups.

### F14 Core negative HUMAN viewer session/GM pre-query gate (6 November 2026, CS01 isolated DRAFT/OFF)
- **Owner/intended behaviour:** CosmicCuddle. Only normal human Vanilla viewers may ever have an eligible attack-target NPC temporarily concealed from them; never headless RandomBot viewers or active GM viewers. In BOTH direct/batched `Player::UpdateVisibilityOf`, before any F14-only positive callback, require a non-null `GetSession()`, `!GetSession()->IsHeadless()` and `!IsGameMaster()`; otherwise fail **VISIBLE** through normal Core baseline behavior. This is an additional **necessary negative condition**, NOT proof of normal account, current personal era, approved bot source, rights or client restoration.
- **Components/pins:** IP development-only test tooling; disposable exact Grim Core `0d754d1921261dfd939f91060ebc022eae280f71` `PlayerUpdates.cpp`, `Player.h` and `WorldSession.h`; preserved #107 pre-link, #108 map-frame, #110 fail-visible frame check and #99–#102 negative interaction vetoes. Pinned historical Playerbots `e88cc4099e69f35126b28942a412ca702d20453b`; Naxx #292 / Character Services #16 unchanged.
- **Files:** `tests/core_patches/apply_f14_human_viewer_prequery_veto.py` (CI-only exact one-file Core overlay), `tests/test_ip_f14_human_viewer_prequery_veto.py`, `tests/f14_human_viewer_prequery_veto_model.cpp`, `.github/workflows/ip-f14-human-viewer-prequery-source-20261106.yml`, `docs/F14_HUMAN_VIEWER_PREQUERY_VETO_2026-11-06.md` and this register. No Core fork, IP C++ runtime, Playerbots/Naxx/Services, SQL/schema/config/DBC/client/host changes.
- **Tests & risks:** fail-no-write source fixture, exact pinned Core/Playerbots API checks and 8,192 combined direct/batched boolean cases in each of 8 GCC/Clang C++17/C++20 NDEBUG/normal modes with active assertions. Source-only is NOT native-worldserver/real-client proof. Session headless + GM flag are NOT full human-account or Vanilla entitlement proof; a future positive policy remains absent. A selected headless BE/Draenei RandomBot source, real quest/tap/loot/DoT/group/assist rights, prior-hidden pairs and 3.3.5a client restoration are still blocked.
- **Status/decision/rollback:** isolated child of [IP #110](https://github.com/CosmicCuddle/mod-individual-progression/pull/110) exact `7cf5c48898077236891d7f57f4732865636cefaf`; draft, all paid/F14 default-OFF. No installation/merge or owner host operations. Reject/close the CI child and its disposable overlay for rollback. No release before final combined test and CosmicCuddle explicit approval.

### F14 Alive-only pre-policy NEW-hide veto (6 November 2026, CS01 DRAFT / OFF)
- **Owner/behaviour:** CosmicCuddle; a future positive policy may **never start new F14-specific NPC concealment** while a creature is `JustDied`, `Corpse`, `Dead` or `JustRespawned`. The exact pinned Grim Core `Unit::IsAlive()` requires `DeathState::Alive`. F14-only `target->ToCreature()->IsAlive()` short-circuits in both `Player::UpdateVisibilityOf` paths after #110 current map-frame and #111 viewer-session/GM vetoes and **before** any future positive policy callback, prior direct interaction veto, pre-link event or viewer link. Normal baseline Core visibility remains unaffected.
- **Dependencies/pins:** CS01 child of exact native-green [IP DRAFT #112](https://github.com/CosmicCuddle/mod-individual-progression/pull/112) commit `221d7b65c9d1721be9ec936fe16ae38afb9e8f9b`; disposable Grim Core `0d754d1921261dfd939f91060ebc022eae280f71`, Playerbots `e88cc4099e69f35126b28942a412ca702d20453b`, Naxx #292, Services #16. Reviewed Core #86/#93/#95/#99–#102/#107/#108/#110/#111 overlays preserved in CI only. Source proof `Unit.h` exact Alive-only semantics; `Creature::Update` calls `Unit::Update` in Corpse but not Dead.
- **Paths/config:** `tests/core_patches/apply_f14_alive_prequery_corpse_veto.py`, `tests/test_ip_f14_alive_prequery_corpse_veto.py`, `tests/f14_alive_prequery_corpse_veto_model.cpp`, source/native CI workflows, `docs/F14_ALIVE_PREQUERY_CORPSE_GUARD_2026-11-06.md` and register append. **No owner Core fork or IP runtime source**, Playerbots/Naxx/Services features, SQL/schema/config/DBC/client/host changes; all paid/F14 defaults OFF and no positive hide provider.
- **Tests/proof:** fail-atomic exact two-path source fixture and pinned Unit.h semantic proof; **20,480 pure cases per compiler mode** covering death state and existing prior-hidden debt (which is NEVER cleared); eight GCC/Clang C++17/C++20 regular/NDEBUG modes; full pinned Worldserver integration must independently compile/link before native PASS is asserted. Source/CI-only and native compilations are NOT game/client tests.
- **Known risk / essential distinction:** this prevents **new** concealment of a non-Alive NPC, but CANNOT restore a previously hidden NPC or corpse if a deferred `OnUnitUpdate` is missed once the creature transitions to Dead. Original Claude #94 prior-hidden ledger and #103 client send-attempt bridge remain pure/unwired. Human/Altbot rights, selected headless BE/Draenei RandomBot-only source, exclusive owning-map safety, actual timely per-pair restore and client targetability/loot sparkle remain release blockers. `F08` short-corpse client matrix NOT RUN.
- **Decision/live/rollback:** keep stacked DRAFT/default OFF, no owner-host merge/deployment. Rollback by rejecting this isolated child/disposable CI patch. Do not enable F14 or update live server without recoverable owner backups, complete full-stack candidate, in-game client acceptance and explicit CosmicCuddle approval.

### F14 two pinned Core corpse-removal modes + original #94/#103 restore-debt source regression (6 November 2026; CS01 source-only DRAFT/OFF)
- **Owner/intent:** CosmicCuddle; proactively protect actual 3.3.5a per-viewer corpse restoration and rights. Exact pinned Grim `Creature::RemoveCorpse` has (1) compatibility path `Corpse→Dead`, `DestroyForVisiblePlayers`, loot clear, and (2) dynamic path `SaveRespawnTime`, `AddObjectToRemoveList`. Neither proves a future `OnUnitUpdate` callback after removal; client reappearance MUST not be assumed from link/packet attempt. This is a design/safety test, not a report of a live bug or an active feature.
- **Source/owner dependencies:** Child of [IP #113](https://github.com/CosmicCuddle/mod-individual-progression/pull/113), exact `3116ce3938f78d53c39628288b99e8d09a084efc`. Public pinned Core `Grimfeather/azerothcore-wotlk@0d754d1921261dfd939f91060ebc022eae280f71`. Compiles unchanged original Claude #85 prior-hidden ledger, [#94 protocol](https://github.com/CosmicCuddle/mod-individual-progression/pull/94) and [#103 GUID-send attempt bridge](https://github.com/CosmicCuddle/mod-individual-progression/pull/103), no runtime wiring.
- **Files/test dependency:** New `tests/f14_two_corpse_modes_restore_debt.cpp` tests 16 synthetic combinations (two Core removal modes × linked/withheld × direct/batch × server relink observed/missed) with active assertions under GCC/Clang × C++17/C++20 × normal/NDEBUG (eight modes); new strict source-only workflow `.github/workflows/ip-f14-two-corpse-modes-restore-debt-source-20261106.yml` pins/inspects Core source, preserves source changes scoped to four paths; `docs/F14_TWO_CORPSE_MODES_RESTORE_DEBT_2026-11-06.md` and this register append. NO owner Core/IP runtime, Playerbots, Naxx, Character Services, SQL/schema/config/DBC/client/host mutation.
- **Required behaviour / risk:** a positively recorded *hypothetical* F14 suppression acquires prior-hidden debt on combat stop/death; stale viewer login and recycled creature identity cannot discharge it. Original #103 source-tagged session send API does not prove actual client display, so no packet/link/timeout/test can silently clear it. New pre-death `IsAlive()` negative gate only blocks NEW hide; it cannot restore an old one. Verify safe timely same-current-map lifecycle restore **before** either corpse-removal path and an owner-approved completion/reconciliation policy before implementing positive hiding. Source and C++ pure model are NOT real gameplay/client evidence.
- **Status, decision, rollback:** isolated DRAFT/OFF, source-only check results to be verified against exact CI run before marking PASS. F14/paid switches remain OFF and no positive hide listener. Close/reject the child to roll back; there is no live modification. Complete one coherent owner-approved offline in-game test only after normal-human combat/quest/loot rights, selected headless BE/Draenei RandomBot-only identity, installed-source inventory and restorable backups.

### F14 existing synchronous corpse-ready pre-removal refresh path source-contract audit (6 November 2026; CS01 CI-only DRAFT/OFF)
- **Owner/intent:** CosmicCuddle; use the existing Core F14 corpse-ready lifecycle callback before either actual corpse-removal mode to consider a **future** same-current-map, exact per-viewer previously hidden object restoration, rather than adding a duplicate hook or relying on a possibly missed later `OnUnitUpdate`. No active hide or client proof.
- **Dependencies/source pins:** original #56 [attack/corpse Core prototype](https://github.com/CosmicCuddle/mod-individual-progression/blob/6cf528c0f1728ed3ec8fdd11e020f07ec23f3af5/tests/core_patches/f14_attack_corpse_event_bridge_prototype.patch), original #77 [after-event default-FALSE visibility request](https://github.com/CosmicCuddle/mod-individual-progression/blob/6182893d18e0ab2bb1d581900910346c1c0819b2/tests/core_patches/f14_event_visibility_refresh_request_prototype.patch), original pinned Grim Core `0d754d1921261dfd939f91060ebc022eae280f71`, current unchanged IP `IndividualProgressionF14LifecycleScript.cpp`; #112 pinned full Worldserver native GREEN; #113 Alive-only negative prequery and #114 two-corpse-mode restore protocol tests kept intact.
- **Source/changes:** `tests/test_ip_f14_corpse_ready_immediate_handoff_source.py` with exact ordering and mutation fail tests, `.github/workflows/ip-f14-corpse-ready-immediate-handoff-source-20261106.yml` with exact source SHA and four-path diff guard, `docs/F14_CORPSE_READY_IMMEDIATE_HANDOFF_2026-11-06.md` and this register entry. No runtime Core/IP/Playerbots/Naxx/Services code, SQL/schema/config/DBC/client/host edits or CI overlays altering the production fork; paid/F14 defaults OFF.
- **Established source contract (not a real client test):** the original prototype places `Unit::setDeathState(Corpse)` BEFORE `OnF14CreatureCorpseReady` BEFORE optional default-FALSE `ShouldF14RefreshCreatureVisibility` → `UpdateObjectVisibility(true)`. `DisappearAndDie` calls death transition BEFORE immediate corpse removal; normal compatibility mode Corpse→Dead/destroy and dynamic mode AddObjectToRemoveList may leave no subsequent unit tick. IP `RetireIncarnation` marks `refreshPending` before zeroing the old stamp and the opt-in refresh consumer consumes the flag after lock release. This provides an earlier candidate handoff, NOT proof of owning-map exclusivity, exact prior-hidden humans, complete rights, actual client CREATE/targetability/loot sparkle or a later reappearance.
  - **Original Core server delivery route now also audited:** pinned `WorldObject::UpdateObjectVisibility` calls `VisibleChangesNotifier` + `Cell::VisitObjects`; `VisibleChangesNotifier::Visit(PlayerMapType&)` invokes `Player::UpdateVisibilityOf` (including shared-vision observers), whose direct branch conditionally `SendUpdateToPlayer(this)`/links when no existing client link and ordinary Core `CanSeeOrDetect` holds. This is a conditional server-side CREATE/link route, NOT a guarantee of exact previously-hidden human viewer delivery or WoW client ACK. Three extra source/mutation tests now guard notifier/direct path in #115. NO positive hide or production code.

- **Risks/tests/status/rollback:** CI source contract result pending explicit run verification. The original Claude #85 prior-hidden ledger, #94 per-viewer restore protocol and #103 send-attempt adapter remain PURE/UNWIRED and cannot be cleared from a server send-call. Future positive hide needs per-viewer current login/creature-incarnation ledger integration, stable normal Vanilla viewer rights and 3.3.5a client observed reappearance before owner approves one combined test. Source-only DRAFT; reject/close this PR to roll back with no live effect.

### F14 exact previously-hidden human viewer/creature normal Core recheck planner (6 November 2026; CS01 PURE/unwired DRAFT, OFF)
- **Intended behaviour/owner:** CosmicCuddle. Supply a *candidate* current owning-map **standard Core** visibility recheck only for an **exact original Claude #94 F14-positive hidden record** of (viewer GUID + login epoch, creature map + instance + full GUID + incarnation) whose prior hiding has ALREADY been revoked on combat stop/rights/death/feature OFF. The live session must be a positively verified normal-account human/nonheadless viewer and current viewer/creature/map/incarnation must match; no stale or cross-instance pointers or packet overrides. Current Vanilla/feature OFF state cannot strand existing restore debt. This code grants **no positive hide and no client ACK**.
- **Files and version:** child of [#115](https://github.com/CosmicCuddle/mod-individual-progression/pull/115) exact `6c56f4691b193285dd7d31431c0e72d57a98a3ba`. New unused PURE header `src/IndividualProgressionF14ExactViewerRestoreRecheckPlan.h`, test `tests/f14_exact_viewer_restore_recheck_plan.cpp`, source workflow `.github/workflows/ip-f14-exact-viewer-restore-recheck-20261106.yml`, design `docs/F14_EXACT_VIEWER_RESTORE_RECHECK_2026-11-06.md`, this register append. The original Claude #85/#94/#103 headers, runtime `IndividualProgressionF14LifecycleScript.cpp`, Playerbots/Naxx/Services, Core, SQL/schema/config/DBC/client unchanged. F14/paid defaults OFF.
- **Dependencies/test evidence:** original #94 `Protocol::Find`, `NeedsRestore` and source-tagged lifecycle link evidence; original #85 private non-evicting ledger. The model enumerates **65,536** current session/identity/epoch/map/instance/ownership/feature/era combinations in each of GCC/Clang C++17/20 normal/NDEBUG (eight runs), plus relink/server-only and frozen debt tests. CI result must be independently verified. Prior pinned Worldserver-native #113 [run 42264907312](https://github.com/CosmicCuddle/mod-individual-progression/actions/runs/42264907312) compiled successfully; this unused NEW planner is only a pure source/test candidate.
- **Risks/unresolved:** the original #94 ledger has **no bounded public exact previously-hidden pair enumeration**; the caller must provide exact saved keys, never fabricate a new hide from generic link loss. `currentOwningMapThreadProven` and current normal-human account evidence are external inputs, not proven by the planner; existing #108 synchronous map-frame alone is insufficient exclusive owning-map proof. Missing session, stale epoch/removed/recycled creature/map mismatch => no unsafe Core dispatch and debt remains. An already observed Core relink/sent CREATE is still **NOT actual WoW 3.3.5a client presentation**: never clear prior hidden debt on server evidence/timeout. Design approved reconnect/removed-creature resolution, complete quest/tap/loot/pet/DoT/group/assist rights and actual F01–F20 client tests before real F14.
- **Status/live decision/rollback:** source-only DRAFT, **unwired and not enabled**, no production/owner-host modifications. Reject this child to roll back. Real deployment and a single complete offline test still require inventory, proven backups, compatibility/regression tests, and CosmicCuddle's explicit approval.

### F14 original Claude #94 read-only snapshot of exact pending restoration pairs (6 Nov 2026; CS01 DRAFT/OFF)
- **Owner/intended behaviour:** CosmicCuddle. Expose bounded, value-only **read-only enumeration** of positively F14-attributed original (viewer full GUID + login epoch, creature map + instance + full GUID + incarnation) records that still owe restoration. Never infer historical F14 hiding from generic Core visibility/WHO/out-of-range; never remove or acknowledge a pair due server relink/send/timeout. Enables a future safe bounded review of existing obligations, NOT hiding or packet sending.
- **Owning component and protected source:** explicitly additive const API ONLY to existing Claude [#94](https://github.com/CosmicCuddle/mod-individual-progression/pull/94) `src/IndividualProgressionF14ViewerRestoreProtocol.h` while **byte-preserving all previous #94 code**; original #85 ledger and #103 tagged Core send bridge remain untouched, as do all live `IndividualProgressionF14LifecycleScript.cpp`, IP, pinned Core, PB, Naxx, Character Services runtime files. Stacks on source-green [#116](https://github.com/CosmicCuddle/mod-individual-progression/pull/116) head `f9b3a5d1f6f16fad0174da1e81920db1ace9894d`. Other review files: `tests/f14_original_protocol_readonly_owed_snapshot.cpp`, `tests/f14_snapshot_to_exact_recheck_no_packet.cpp`, `.github/workflows/ip-f14-original-protocol-readonly-snapshot-20261106.yml`, `docs/F14_ORIGINAL_READONLY_PENDING_PAIR_SNAPSHOT_2026-11-06.md` and register append; 6-path total.
- **Proof/scope:** `CopyExactPendingRestores` filters only exact original F14 source-attributed `UnlinkedByF14` or `CreateWithheldByF14` with genuine private `_ledger.NeedsRestore`. Two-pass copy **must fail atomically** on insufficient fixed caller array: no partial output, `count=0`, explicit required capacity; no evictions, truncation, allocations, pointers, packet calls, hiding or completion. Returns a distinct **known subset with unattributed risk** state on original protocol poison or ledger/record discrepancy. Original #94 never cleared; a future caller must hold a verified owner/mutex through copy and release it BEFORE any Core visibility callback.
- **Tests/dependencies:** strict source-diff CI asserts original Claude #94 **byte-for-byte unchanged outside the additive const method**, no original #85/#103/runtime SQL/config edits, F14/paid defaults OFF, and executable pure regression in 8 GCC/Clang C++17/C++20 normal/NDEBUG modes for multiple independent viewer epochs, creatures/incarnations, direct/batch, no-copy under capacity shortfall, global freeze, server-only relink and risk warning, plus a second 8-mode executable composing these exact owed pairs with the #116 old-human viewer/session/map-incarnation/owning-map negative recheck (never sends packets or clears debt). **CI result remains unverified until actual job logs**. No Worldserver launch or real 3.3.5a client restoration.
- **Known risks/decisions/rollback/live:** snapshot is a historical list ONLY, not automatically the correct current human, safe same owning-map thread, current bot attacker or complete quest/loot/tap/group/DoT/pet/assist rights. Real client lacks per-object display ACK; a global un-attributed hide risk means copied known pairs may be an incomplete set. Original #116 pair recheck and #115 corpse-ready source path are PURE/CI-only, neither integrated into runtime. Owner approval, installed source/config/SQL/DB/DBC/client inventory, restorable backups, complete candidate and real F01–F20 tests remain mandatory before any feature activation. No production changes. Reject isolated DRAFT to roll back this additive API safely.

### F14 stale exact previous-hide snapshot fail-closed revalidation (6 November 2026; CS01 PURE DRAFT/OFF)
- **Owner/intent:** CosmicCuddle. Prevent a #117 copied list of previously F14-hidden human viewer+creature-incarnation records from becoming an implicitly valid later Core dispatch after a second creature dies, F14 config is disabled, a previous object was relinked, a player relogs, map/instance changes, or unattributed risk appears. An OLD list must never imply all old viewers were restored or that a Core packet was delivered.
- **Source and references:** Source-green [#117](https://github.com/CosmicCuddle/mod-individual-progression/pull/117) head `03332da2fbc3e0968a6fe490b67d80a9514bb8f1`, original unchanged #85/#94/#103 ledger/protocol/send-attempt and #116 exact one-pair pure planner; no new Core or Playerbots API. New UNUSED `src/IndividualProgressionF14StaleSnapshotRecheckGuard.h`, `tests/f14_stale_snapshot_recheck_model.cpp`, `.github/workflows/ip-f14-stale-snapshot-recheck-20261106.yml`, `docs/F14_STALE_SNAPSHOT_RECHECK_2026-11-06.md`, this register append. No other source, SQL/schema/config/DBC/client/host change.
- **Intended checks:** fresh owner-protected `CopyExactPendingRestores` into distinct fixed scratch, compare entire snapshot count, exact source-attributed pairs, viewer epochs, creature map/incarnation, server-only relink, global freeze and unattributed-risk status; then recompute #116 exact current viewer/session/map/creature/matched-incarnation on live facts. Reject stale list, alias, insufficient capacity, missing purported owner access and any wrong session/map. Global unattributed risk permits only a **known-pair candidate** (not global all-clear). Candidate is NOT actual Core CREATE, client ACK, ledger clear or new suppression.
- **Tests and compatibility:** pure model source CI enumerates 65,536 live current-fact cases per eight GCC/Clang C++17/20 normal/NDEBUG modes, plus new owed pair after snapshot, feature OFF, server relink, unattributed hide, capacity/alias and stale login/owner/map. CI status to be verified before claiming PASS; previous #113 exact 1,900/1,900 native Worldserver passed for earlier OFF-only Core stack, but this header is UNWIRED and has no new Worldserver/native or real 3.3.5a client proof. F14/paid options OFF.
- **Risk/decision/rollback:** the future caller must genuinely establish serialised owning-map thread/session/creature lifetime, hold #94 protocol ownership only through value-only rechecks, release locks before Core visibility calls and prevent races before actual callback. The model's caller-supplied owner boolean does NOT prove this. No auto reconciliation or client ACK exists; do not clear original Claude prior-hidden records after Core link/send/timeout. Real BE/Draenei selected headless RNDBOT, all normal human/Altbot combat/quest/tap/loot/pet/DoT/group rights, backup/inventory, client tests F01–F20 and owner approval remain blocked. DRAFT OFF, rollback by rejecting the child with no live server modifications.

### F14 pinned MapUpdater worker vs coordinator DelayedUpdate/removal phase audit (6 Nov 2026; CS01 source-only DRAFT/OFF)
- **Owner/intended behaviour:** CosmicCuddle; prevent future exact per-previously-hidden-human F14 restoration from treating a `Map::DelayedUpdate`/object delete event as if it were inside the same `Map::Update` invocation or on the same MapUpdater worker. Never authorise normal Core Player visibility, prior-hide cleanup or new positive hide based on the #108 F14 map-frame TLS marker when that frame is absent. Normal Core remains unchanged.
- **Owning components/version:** pinned `Grimfeather/azerothcore-wotlk@0d754d1921261dfd939f91060ebc022eae280f71` `World.cpp`, `MapMgr.cpp`, `MapUpdater.cpp`, `MapInstanced.cpp`, `Map.cpp`, `Creature.cpp`; original #108 F14 disposable Map::Update scoped marker and #110 F14 pre-positive-policy fail-visible negative gate. Stacked on [#118](https://github.com/CosmicCuddle/mod-individual-progression/pull/118) exact head `8e3708d2226686fd1424db0b5c14cd706ecf9531`.
- **Affected files only:** `tests/test_ip_f14_map_worker_delayed_removal_phase_source.py`, `.github/workflows/ip-f14-map-worker-delayed-remove-source-20261106.yml`, `docs/F14_MAP_WORKER_VS_DELAYED_REMOVE_2026-11-06.md`, this register append. No IP/Core/Playerbots/Naxx/Services production/runtime code, configuration, SQL/schema, DBC/client/host files.
- **Source proof/test scope:** actual World→MapMgr scheduling; shared MapUpdater worker `MapUpdateRequest::call()`→`Map::Update`→worker completion; `m_updater.wait()` then coordinator `Map::DelayedUpdate`; child `MapInstanced::Update` independently schedules instance updates and `MapInstanced::DelayedUpdate` walks child delayed removal; `Map::DelayedUpdate` calls `RemoveAllObjectsInRemoveList` which deletes creature objects; original #108 TLS frame is scoped only to `Map::Update`, not delayed removal, and #110 gate fails VISIBLE when absent. Source tests include deliberate mutation of barrier, nested scheduling, delayed queue removal and F14 marker. **CI outcome must be checked before claiming PASS.**
- **Risks/dependencies/live status:** a real future handler still needs authoritative map-thread/serialization across each original #94 snapshot and #116/#118 fresh recheck through Core visibility action, no locks or cross-thread raw Player/Creature pointers, exact positively verified headless BE/Draenei RNDBOT-only attacker, all real-human/Altbot quest/tap/loot/pet/DoT/group/assist rights, actual 3.3.5a client restoration and owner-approved no-object-ACK reconciliation. A current Map::Update frame **does not independently prove exclusive map ownership**. F14/paid OFF, no positive hide listener, no merges or owner-host changes. Rollback reject source-only draft; client and DB unaffected.

### F14 opt-in Core AllMapScript::OnMapUpdate frame-observer diagnostic (6 November 2026; CS01 DRAFT/OFF)
- **Owner/intent:** CosmicCuddle. Confirm that the existing pinned Core `AllMapScript` map-update hook can deliver a strictly **read-only** observer within the same `Map::Update` current-map frame, with first-only aggregate counters and fail-closed unknown/null map. This is NOT exclusive owning-map authority, safe per-viewer restoration, positive hiding or client-display proof.
- **Owning code and dependencies:** Existing `src/IndividualProgressionF14LifecycleScript.cpp` gains a single compile-guarded `IndividualProgressionF14MapUpdateFrameObserver : AllMapScript` and guarded registration, **only if** `COSMIC_IP_F14_MAP_UPDATE_FRAME_OBSERVER >= 1` at build. Depends on original pinned `Grimfeather/azerothcore-wotlk@0d754d1921261dfd939f91060ebc022eae280f71` `AllMapScript.h/.cpp`, `Map::Update` and disposable existing #108 `Map::IsWithinF14MapUpdateInvocation()` Core-only diagnostic. Built on #119 exact `4f3799f5dc8c7749fea1dfd0b5a775579ed7f762`. No new Core hook or SQL, no config switch; stock compile excludes observer.
- **Files:** Existing lifecycle source + new `tests/test_ip_f14_allmap_update_frame_observer_source.py`, source-only and native combined workflows `.github/workflows/ip-f14-allmap-observer-source-20261106.yml` and `.github/workflows/ip-f14-allmap-observer-native-20261106.yml`, `docs/F14_ALLMAP_UPDATE_FRAME_OBSERVER_2026-11-06.md`, this register append; six paths total. Verify exact staged diff and stable prior-custom source, default IP F14 and paid configs OFF.
- **Test/status and risk:** Source CI pinned to Core `AllMapScript` dispatch and map source verifies opt-in guard, single aggregate log, no Player/Creature session/packet/visibility/ledger or hiding action, and deliberate mutation failures. A separate combined native Worldserver CI explicitly compiles the optional observer and checks its object symbols against the exact previously native-green Core/IP/Playerbots/Naxx/Services pins. Results **PENDING until actual jobs/logs**. A compile/link cannot prove that map update ran, that the map/thread was exclusively owned, that a short-lived corpse can be restored, or a WoW 3.3.5a client saw its object.
- **Decisions/live/rollback:** Original Claude #85/#94/#103 and #116–#119 pure restoration safeguards, current humanoid/Altbot quest/tap/loot/pet/DoT/group/assist requirements, unapproved paid/expansion and selected BE/Draenei headless RNDBOT policy all preserved. F14/paid remains disabled; no host/DB/client action. Reject isolated DRAFT for rollback; owner approves only after installed source/DB/DBC/client inventory, backups and one full offline gameplay test.

## F14 current verified RandomBot publication: WHO and Player actor policy parity — 8 Nov 2026 (UNWIRED)
- **Owner / source:** CosmicCuddle Individual Progression fork, isolated six-path test/docs only child of [IP #120](https://github.com/CosmicCuddle/mod-individual-progression/pull/120) exact `38d6844af45eb1d89679299c9a8d466ae64375d5`. All paid, Hunter, IP stage-floor/group/login and other F14 runtime source files are byte-identical; original Claude #94/#103/#104 not changed or repurposed.
- **Purpose:** define one hypothetical producer-owned, revocable `Publication` containing positively authenticated genuine headless BE/Draenei RandomBot login identity, exact full GUID, account, race, nonzero login epoch and confirmed active/not-retired/current; common normal-human observer with stable effective earned Vanilla stage0–7, no GM, headless or self. A live Player actor must match *its own* full GUID/session epoch/account/race; cached WHO only has GUID/race and therefore needs a producer lease still-current and properly revoked at logout/reuse. Headless+races are not proof of RNDBOT; old IP WHO PlayerScript hook is not automatically Core6's WorldObjectScript API.
- **Paths:** new `src/IndividualProgressionF14ActorWhoPublicationContract.h`, `tests/f14_actor_who_unified_publication.cpp`, `tests/test_ip_f14_actor_who_unified_publication_source.py`, one CI workflow, dedicated design memo, this append-only register. No SQL/config/DB/DBC/client changes, no actual runtime class/hooks or actor/WHO/creature responses.
- **Safety:** synthetic pure model can have an all-proofs-true prequery result; three hard `AuthorizesRuntime...()` functions always FALSE. No new stage8, paid grant, WHO filter, NPC suppress, player hide, packet or quest/loot/interact modifications. A current producer publication and revocation atomicity, actual map/thread authority, human rights/visibility restoration and owner-approved real 3.3.5a client game tests are REQUIRED before any positive listener; never infer them from a C++ pure model or low GUID cache.
- **Tests / rollback:** GCC+Clang C++17/20 normal/NDEBUG pure model 128 masks + stale human/Altbot/epoch/race/account/GM cases and Python source contracts, exact-parent/six-path CI. CI outcome must be separately verified. Discard review-only child to roll back. Before future deployment inventory installed module SHAs, binary/client/DBC/config DB snapshots and backup all tracked/untracked/ignored custom SQL cleanup/migrations; require owner approval + proved restore.

## Core6 F14 actual runtime ABI adapter (two false-only callbacks; default-OFF) — 8 Nov 2026

- **Owner/component/parent:** CosmicCuddle Individual Progression, isolated child of [IP #127](https://github.com/CosmicCuddle/mod-individual-progression/pull/127) exact `40665dffc717d32666da38c89e8d692be57e5138`; Core [#6](https://github.com/CosmicCuddle/azerothcore-wotlk/pull/6) expected at exact `6a0c1dba53617c77353718eb4338fda634fca5eb`, PB10/IP/Naxx/Services full native link separately required. Original IP127 pure publication model and IP120 stage/paid/group/login logic preserved.
- **Intent:** add one production-module compilation-unit `WorldObjectScript` class that uses exact Core5 `OnF14ShouldExcludeWhoEntryForViewer(viewer,guid,race)` and Core6 `OnF14ShouldSuppressPlayerForViewer(viewer,actor)` signatures and registers only under the otherwise undefined `COSMIC_IP_F14_CORE6_ACTOR_WHO_NEGATIVE_ADAPTER_EXPERIMENT >= 1` build macro. **Both overrides always return FALSE even if compiled ON, so not a positive hide provider.** New Core actor/WHO caller macros remain OFF independently. The historic IP observer uses TRUE=ALLOW while the new hooks use TRUE=EXCLUDE/SUPPRESS; the bridge never forwards old bool responses.
- **Paths/behaviour:** `src/IndividualProgressionPlayer.cpp` gains only the guarded class and registration, with a new exact-source regression file, dedicated CI workflow, review note and append to original register. No new runtime config, SQL/DB, DBC/MPQ/client, character/quest/paid write, phase, combat, map or global visibility change. Normal owner builds compile no class or new ABI reference.
- **Evidence boundaries:** source-only CI verifies hard default-OFF, exact signatures and return FALSE. An explicit new native five-owner compile/link with this macro ON must verify the class/vtable and Core6 ABI **without activating any player/WHO/creature suppression**. It still cannot authenticate PB identity, perform full map human rights, restore previous-hidden clients, demonstrate client reappearance or make F14 playable; positive listeners require separate owner-reviewed design and gameplay testing.
- **Rollback:** discard this development child. Never enable at owner PC or merge until owner approval, protect all tracked/untracked/**ignored custom SQL cleanup/migration** files, installed binaries/config/all modules/client/DBC/DB and verified backup+restore. Effective `Playerbots.DeleteRandomBotAccounts=0` required before separately approved isolated database test.

## F14 current verified RandomBot actor publication snapshot — 8 Nov 2026 (OFF / source-only)

- **Owner / base:** CosmicCuddle IP fork, isolated review child of [IP #128](https://github.com/CosmicCuddle/mod-individual-progression/pull/128) exact `2ef6154536e0c8febcd745a3bd928f3b4a73009a`. Original IP120 positive login check, stage-floor/group/paid/WHO observer, IP127 parity model, IP128 Core6 false-only ABI adapter, Claude frozen work and all owner custom code preserved.
- **Purpose:** address actual identity-correlation gap: prior `_f14VerifiedRandomBotGroupCache` and `_f14VerifiedRandomBotLoginEpoch` stored only low-GUID + Boolean + epoch; WHO's cache race/GUID is not a live bot login. This opt-in source records **full ObjectGuid, accountId, race and the same current login epoch** only on an already-verified Playerbots login and only if headless, player in world, bot account, selected race, non-GM and nonzero account. It is revoked at the SAME `_f14GroupCacheLock` boundary on every login/logout (including failed verification or exhausted epoch); cannot resurrect retired records.
- **Guard & safety:** additional map code and publication write compile ONLY with undefined-by-default `COSMIC_IP_F14_VERIFIED_ACTOR_PUBLICATION_EXPERIMENT >= 1`. New `TryReadF14VerifiedActorPublication(ObjectGuid, out)` returns false and clears out when macro OFF; with macro ON it obtains one shared lock and matches *full* GUID, current positive group cache, epoch, nonzero account and selected race. No cross-thread Player*, WorldObject, mutable Playerbots, database/SQL/DBC/client, group or paid changes. A copied snapshot can become stale *after unlocking*; it is never sufficient to send a hide packet and there is **no positive visibility/WHO/NPC callback**. The IP128 adapter remains literal FALSE even when compiled ON. The login producer proof is exactly existing `IsRandomBot` at login; the new map does **not** prove a truly newborn orphan-free durable stage8 receipt or verify all human interaction rights.
- **Scope/dependencies:** original `IndividualProgression.{h,cpp}`, append-only original Custom Modifications Register, new tests/workflow/memo. Requires exact owner Core6/PB10/IP128+new change/Naxx292/Services16 native build with macro ON to verify symbol and ABI; all Core per-viewer caller macros OFF. Future genuine positive policy must use revocable trusted current identity, observer effective Vanilla stage, epoch-safe checks through client send and previously-hidden restore; current code does not do those.
- **Status/rollback:** review DRAFT, no owner host, DB, config or client changes. Source tests/pinned native CI to be verified independently. Drop this child to restore IP128. Preserve all tracked/untracked/ignored custom SQL cleanup/migrations and owner-installed source/DB/DBC/client/binary/config, with backups + proven restore and CosmicCuddle approval before any real installation/test.

## F14 disabled-IP re-login stale identity invalidation — 8 Nov 2026 (DRAFT/OFF)
- **Owner/base:** CosmicCuddle IP fork, isolated child of [IP #129](https://github.com/CosmicCuddle/mod-individual-progression/pull/129) `b7d4c5602d4222b4b3d9a93b13dd79a04f408ca3`. Older paid/floor/group/Hunter and IP128 false-only actor/WHO adapter preserved. No SQL/DB/DBC/client/config/caller macro changes.
- **Defect:** existing `IndividualPlayerProgression::OnPlayerLogin` returned early on `!enabled` **before** forgetting old verified RandomBot epoch; when IP is disabled or Player not yet in world, stale per-GUID positive group/epoch/opt-in actor-publication memory could survive the replacement login. No evidence of occurrence on owner PC.
- **Minimal correction:** for non-null login Player, call existing `ForgetF14VerifiedRandomBotGroupIdentity` FIRST, then retain the original fail-closed `!enabled || !IsInWorld` early return. This invokes the existing revoke under the identity mutex and expiry of prior attack evidence, never generates a new positive unless original Playerbots verified-login branch succeeds. Logout still forgets without an IP enabled guard. IP129 optional `TryReadF14VerifiedActorPublication` additionally returns false and clears output whenever IP runtime `enabled` is false. Macro still undefined/OFF by default; no positive hide, no stage8/paid writes, no user action/quest/loot changes.
- **Scope and tests:** `IndividualProgressionPlayer.cpp`, `IndividualProgression.cpp`, original Custom Modifications Register and new CI+source regression+design memo. Tests validate forget before both early returns, source producer unchanged, logout forget, optional reader disallow disabled IP, and no WHO/player actual positive suppression. Exact five-owner native compilation needed separately for changes, not a client proof.
- **Risk and rollback:** a previously cached identity will now be invalidated on a disabled or not-in-world login instead of surviving it, an intentional fail-visible safety improvement. No live/host operations, code merge, config activation or SQL applied. Revert child to IP129 if declined. Protect tracked/untracked/**ignored custom SQL cleanups/migrations** and full installed module/config/DB/DBC/client/binaries with tested backups before approved deployment.

## F14 optional actor-publication config reload atomic barrier — 8 Nov 2026 (DRAFT/OFF)
- **Owner/parent:** CosmicCuddle IP fork, isolated review child of [IP #130](https://github.com/CosmicCuddle/mod-individual-progression/pull/130) exact `fb689e84b2cc6f42b8625940d06edda7beaaac4b`; no previous paid, group, stage or WHO/player/NPC visibility behaviour rewritten. All 3 new F14 Core suppression listeners remain FALSE, original IP130 login eviction preserved.
- **Defect addressed:** existing IP130's opt-in `TryReadF14VerifiedActorPublication` read the **ordinary non-atomic** `IndividualProgression::enabled` from potential WHO/visibility worker threads, while existing WorldScript `LoadConfig` writes that field on .reload. The same publication map could survive disable/enable without a fresh login and appear live again. No owner-host occurrence observed.
- **Minimal fix:** only when **otherwise-undefined** `COSMIC_IP_F14_VERIFIED_ACTOR_PUBLICATION_EXPERIMENT >= 1`, store a separate atomic, publication-only `_f14ActorPublicationEnabled` initially FALSE. WorldScript `LoadConfig` calls `BeginF14ActorPublicationConfigReload` before reading settings (exclusive original identity mutex, atomic OFF and clear only the *new* actor publication map), then `FinishF14ActorPublicationConfigReload` after complete load (atomic set to new IP enabled). Existing low-GUID group/epoch caches, stage/paid config and other owner features untouched. Actor snapshot read uses acquire atomic before lock and rechecks while holding the original shared lock; source login writer tests atomic **under its existing unique lock** before publishing. Re-enabling without a new positively verified login cannot resurrect the old publication. No active runtime hide/denial, SQL, DB, DBC, client, config or paid/stage8 write.
- **Paths/evidence:** `src/IndividualProgression.{h,cpp}`, append-only register, new Python source/mutation regression, one CI workflow and decision memo. New optional code has no ordinary build effect. CI source checks must pass; real owner five-repository native compilation with this exact SHA and macro ON required separately before any use. Atomic safety is LIMITED to this new publication; it does not certify the legacy IP config flags/other paths as synchronized, does not establish a live per-send identity lease, and provides no user/client/gameplay acceptance.
- **Rollback/owner safety:** discard only this child, no host modifications. All tracked/untracked/**ignored custom SQL cleanup/migration** files and installed source/config/extra modules/DB/DBC/client/binaries require owner-approved backup+restore proof before an actual offline test/deploy. `Playerbots.DeleteRandomBotAccounts=0` effective before any test DB launch.

## F14 opt-in actor publication — reject pre-reload in-flight login writer (8 Nov 2026; DRAFT/OFF)
- **Owner/parent:** CosmicCuddle IP fork, isolated child of [IP #133](https://github.com/CosmicCuddle/mod-individual-progression/pull/133) immutable head `b4c2eb8073bb7178a4fbac8e744cb456f6b8eaf2` (itself child of IP132). Existing original group/epoch, gameplay progression, paid entitlements, false-only player/WHO/NPC callbacks and all old source/tests preserved.
- **Intended behaviour:** no stale new full-GUID RandomBot identity may be republished by a verified login operation that started BEFORE or DURING a config reload, even if it obtains the existing identity mutex only AFTER the reload sets the opt-in publication switch ON again. Source race found by read-only concurrency reasoning, **not observed on owner host**.
- **Files/source change:** optional `src/IndividualProgression.{h,cpp}` producer/reload path plus guarded login-entry capture in `src/IndividualProgressionPlayer.cpp`, two new isolated tests, the inherited group floor verified RandomBot source contract, one CI workflow, decision memo and this append-only register (**nine paths**). Existing `COSMIC_IP_F14_VERIFIED_ACTOR_PUBLICATION_EXPERIMENT` remains undefined/OFF in ordinary builds; no other module, Core caller, config, SQL/DB/DBC/client patch or stage8 code changed.
- **Guard:** capture atomic reload generation AND publication-enabled at the start of `OnPlayerLogin`, **before** `Forget`, `isBotAccount` or the real `IsRandomBot` check; pass this same lease to `Remember`. Under existing unique lock require original `canPublishActor`, current enabled, entry enabled and generation equality before `emplace`. Capturing only when entering `Remember` would miss a verification already paused before that function call. Reload begins under same lock, turns optional publication OFF, bumps generation and clears only optional publication map. On `uint64_t` generation exhaustion, keep the actor publisher permanently OFF and refuse wraparound; no impact on established group/epoch cache.
- **Tests/dependencies:** original IP133 and inherited IP132 source tests, new exact producer generation source/mutation tests and GCC/Clang C++17/C++20 normal/NDEBUG pure interleaving model. Hosted success must be verified; these are NOT a module runtime compile, owner-five native Worldserver link, real SQL or 3.3.5a client test. Future build must verify Core6/PB10/this exact IP/Naxx292/Services16 and preserve real rights/restoration duties. No WHO/player/creature positive listener or birth stage8, paid grant, quest/loot/corpse behaviour.
- **Rollback/owner authority:** discard only this DRAFT child to restore #133; no merge, enablement, database operation or production install authorised. Preserve all tracked, untracked and **ignored local custom SQL cleanup/migration files** plus source, modules, client, config, DB and backups with proven restore before any owner-approved offline test.

- **Review refinement — atomic pair consistency:** The first nine-path branch had a torn-snapshot window: `CaptureF14ActorPublicationLoginLease()` could read the newly incremented reload generation while publication was OFF, then observe enabled ON only after `FinishReload`. Such a pair might look like a legitimate post-reload login despite starting inside reload. The same isolated branch now uses the **existing `_f14GroupCacheLock` in shared mode** for the two-value lease capture, exclusive for both `BeginF14ActorPublicationConfigReload` and `FinishF14ActorPublicationConfigReload`. The original verified producer keeps its exclusive writer lock and exact `IsRandomBot` predicate. The lease getter is non-const for the existing non-mutable lock. Changes are restricted to the same nine paths and original tests are retained; previous green runs are not automatically evidence for this newer SHA. Default F14 macro remains undefined, no gameplay effect, no positive hide or stage8.

### F14 IP134 nested login-lease declaration compile repair (8 November 2026, review-only)

- **Owner / purpose:** CosmicCuddle; CS01 Maintenance. Preserve IP #134's captured pre-verified-identity reload lease and original F14 RandomBot-only policy. Fix a demonstrated GCC/Clang *real five-repository native compilation failure* at `src/IndividualProgression.h:497` without changing game mechanics.
- **Affected source:** `src/IndividualProgression.h` only. Replace the invalid `F14ActorPublicationLoginLease sourceLease = {}` default argument for a nested struct with an explicit three-argument method and a tiny two-argument inline forwarding overload that passes a disabled/default-constructed lease. The existing verified RandomBot login still supplies its captured third argument; the original `ForgetF14VerifiedRandomBotGroupIdentity` two-argument cleanup remains legal.
- **Parent:** IP DRAFT #134 at `3a0d5e6fea676ac22601f82648de72ce20fa5e1b`. **Child branch:** `fix/cs01-ip134-nested-lease-default-arg-native-20261108`. Parent untouched; no new Core, Playerbots, Naxx or Character Services implementation. Review against original #134 branch.
- **Test/CI:** `tests/test_ip_f14_nested_lease_header_compile.py` extracts the **actual original/new IP header declarations**, requires old native GCC/Clang C++17/20 compile RED for the correct nested-aggregate error, and requires new two-/three-argument declarations GREEN with opt-in macro OFF/ON. A separate workflow reruns existing original actor publication, reload, login, Core6 FALSE-only guards and pure C++ model; it is *not* itself a full AzerothCore compile or in-game proof. Full pinned owner-five native Worldserver must still pass independently before integration.
- **Data/config/client/dependencies:** no SQL/schema/DB/DBC/client config, quest/stage/paid logic, hide-authorisation, Playerbots identity predicates or custom-modification removal. F14 actor/WHO/creature callbacks remain FALSE/OFF. Owner-installed modules and actual backups remain unverified; protect all tracked/untracked/**ignored** custom SQL cleanup and migration files.
- **Status / rollback:** review-only unmerged development candidate. Reject/revert the isolated child commit(s) to restore exact IP #134 parent; do not enable or deploy. Actual native compilation and gameplay S5/S6 gates remain independently required and need owner permission.

### F14 opt-in actor-publication login eligibility fix (8 November 2026 — development only)

- **Owner / component:** CosmicCuddle; CS01 Maintenance; Individual Progression. Child of [IP DRAFT #135](https://github.com/CosmicCuddle/mod-individual-progression/pull/135) at `73e2748e0ab5bd3078cdb045a8f93f57605dd286` on `fix/cs01-ip135-opt-in-verified-login-publication-gate-20261108`. Parent, Claude E1 work, Core6, Playerbots10, Naxx292 and Services runtime untouched.
- **Existing gap:** the standalone compile-opted `CaptureF14ActorPublicationLoginLease()` can return an enabled lease after IP config is loaded, but the old producer call in `IndividualProgressionPlayer.cpp::OnPlayerLogin` only runs if one of **four separately OFF F14 pilots** is true. Thus the optional diagnostic publisher cannot receive a verified login under its *own* opt-in alone, despite the correct shared-lock/generation staleness protection and successful native IP135 build.
- **Intended behavior:** add `f14SourceLease.publicationWasEnabled ||` to **only** the original four-option login-identity predicate, before unchanged positive `isBotAccount`, race10/11, session/headless and historical `sRandomPlayerbotMgr.IsRandomBot(full GUID counter)` verification. Source lease is **always false in ordinary builds**, preserving the previous predicate; opt-in diagnostic build may now publish only fresh verified IDs. `Remember` itself still checks actual `verified`, account, race, session, in-world, epoch, same reload generation and independent atomic gate. It is NOT a hide/WHO/NPC provider, stage8/quest writer or paid exemption.
- **Files / tests:** `src/IndividualProgressionPlayer.cpp` one narrowly scoped condition + explanatory comment; `tests/test_ip_f14_optin_publication_login_predicate.py` compiles and runs the **extracted actual original/current C++ source expression and writer call** in GCC/Clang C++17/20. The pristine IP135 behavior must compile and execute RED for the independent lease-only positive scenario (not an API compile failure), while the child must execute GREEN, preserving eight negative/legacy cases. New isolated CI workflow reruns existing inherited F14 full-actor, group-floor, atomic reload/lease, Core6 FALSE-only and pure interleaving models. A source-only test is NOT native Worldserver compilation or client/gameplay proof.
- **Data/config/dependencies:** no SQL, schema, DBC/client patch, quest progress, Playerbots or Core run-time change, no distributed F14/paid switch modified. Original production-adjacent visibility callbacks still FALSE; enabled actor-publication diagnostic only under explicit C++ compile macro. Actual owner-installed modules, backup/restore and effective flags remain UNKNOWN.
- **Status / rollback:** DRAFT unmerged child; drop its commits to return to exact IP135. Obtain new exact five-owner native Worldserver test and separately approved real 3.3.5a F14 gameplay/restore before any integration. No production/source install, owner-host, account or database action authorised.

### F14 invalid/unknown progression cap cannot authorise TBC-stage arithmetic (8 November 2026 — DRAFT)

- **Owner:** CosmicCuddle; component Individual Progression; CS01 Maintenance. Child of immutable [IP #136](https://github.com/CosmicCuddle/mod-individual-progression/pull/136) at `29fa9a179039ebf292ee137005cbdd112407581a`, never a modification of the parent or Claude's E1 assignment.
- **Existing defect:** `IndividualProgressionF14LoginPolicy::CanSetVerifiedTbcRaceStage` accepted **all nonpositive** `progressionLimit` values as no IP cap. `0` alone means uncapped in the owner's current policy; `-1`, `-2` or other negatives represent unknown/invalid. Values above final supported stage18 must also be refused. The helper participates in the **default-OFF** level-based TBC stage-floor branch, not independent positive proof of first birth or TBC world access.
- **Correction:** in `src/IndividualProgressionF14LoginPolicy.h`, refuse saved-stage>18, cap<0 or cap>18, otherwise preserve exactly the historical `cap==0` (uncapped *numeric policy only*) or `DesiredVerifiedTbcRaceStage<=cap` arithmetic. Pure compile-time function; no other source file, config, database, SQL, client, DBC or server code modified.
- **Evidence/tests:** `tests/test_ip_f14_stage8_invalid_cap_native.py` obtains the *exact original IP136 header from immutable history* and compiles and **executes** old and new C++ harnesses on GCC/Clang C++17/20 normal/NDEBUG. The old header MUST compile then FAIL logically for -1/-2/19, whereas new MUST pass, alongside valid 0/7/8/13/18 and invalid saved stage cases. Separate strict scoped CI checks original paid/F14 defaults and prior F14 login regressions. New exact five-owner Worldserver link would be required before implementation or acceptance.
- **Remaining blocker:** `ProgressionLimit=0` is valid numeric uncapped but does NOT attest that actual world TBC is eligible, this bot is genuinely newborn with no historical GUID-linked SQL, or paid entitlement/owner exception exists. So the **positive stage8 login feature must stay OFF** until the separately approved durable PB/DB/IP trust bridge and human combat/WHO/actor/restore rules are proven. This tiny arithmetic correction does not solve stage0–7 migration or Playerbots `ResetQuests`.
- **Risk/rollback/live:** development-only, no user-host access/merge/deploy. Drop this child to return to IP136; retain every owner tracked, untracked and ignored SQL/patch/DBC/client asset. Any deployment requires separate owner approval, backup/restore and actual gameplay tests.

**Historical test compatibility note (8 November 2026):** Inherited `tests/test_ip_f19_login_floor_source.py` was originally a strict *F19-only source-diff* test. On the unmodified modern IP136 parent it reports two known RED assertions because numerous later F14 source files and the dual-pilot login gate are present: `test_f19_original_source_scope_and_reviewed_child_ownership` and `test_original_level_write_unchanged`. IP137's first focused hosted source check passed but the overall run failed when its new workflow attempted absent historical test filenames; the second attempt's native old-RED/new-GREEN invalid-cap test passed, but inherited F19 reported those two REDs. The third workflow compares the **unchanged exact frozen IP136 parent** and candidate for the same two historical failures, requiring both runs to have identical failure names/count and no errors; no source regression tests are modified/removed or described as GREEN. This distinction must be kept in future CI/merge reviews.

## IP F14 Core6 opt-in positive-only verified RNDbot actor/WHO policy (9 Nov 2026; DRAFT / DISABLED)

- **Owner / parent:** CosmicCuddle, CS01 Server-Side-Maintenance; immutable parent IP137 `7ca897e2397216405f910f46e6a12e5b4e0b987b`. Reuses the owner-selected verified-RandomBot/Vanilla-observer outcome from independent Naxx #295 research without changing any Claude work, and leaves IP's old true-means-ALLOW observer unmodified.
- **Intended behavior:** in a separate intentionally opt-in development build, Core6 new TRUE-means-HIDE actor and WHO callbacks can consult IP's **current login-verified actor publication** (full GUID, nonzero account, matching race10/11 and login epoch), ordinary in-world human non-GM non-headless observer with effective Vanilla stage 0–7 (including paid entitlement calculation), and true no-self identity. Actor checks current headless non-GM WorldSession and same account; WHO only the current revocable publication vs cached GUID/race, never dereferences target Player/guesses WHO cached account. Missing, stale, unknown, human, Altbot, SelfBot, other race or TBC+ observer => FALSE/no hide.
- **Changed paths:** `src/IndividualProgressionF14Core6PositiveRndbotViewerPolicy.h`; NEW, separately opted `src/IndividualProgressionF14Core6PositiveRndbotAdapter.h`; two tiny guarded include/registration edits to `src/IndividualProgressionPlayer.cpp` (original negative class byte-identical); `tests/f14_core6_positive_rndbot_viewer_policy.cpp`; `tests/test_ip_f14_core6_positive_rndbot_adapter_source.py`; one scoped `.github/workflows/ip-f14-core6-positive-rndbot-policy-off-20261109.yml`; `docs/F14_CORE6_POSITIVE_RNDBOT_POLICY_20261109.md`; append-only register. No config, SQL/DB/schema, DBC/client/MPQ, Core/PB/Naxx/Services, character, quest, paid or owner-host source changed.
- **Enabled status:** ordinary build returns EXACT original FALSE from both Core6 callbacks. Experimental positive macro `COSMIC_IP_F14_CORE6_POSITIVE_RNDBOT_VIEWER_POLICY_EXPERIMENT>=1` is absent by default and requires BOTH existing opt-in `COSMIC_IP_F14_VERIFIED_ACTOR_PUBLICATION_EXPERIMENT>=1` and existing Core6 ABI compile macro. The existing `IndividualProgression.F14.ExperimentalRndbotPlayerVisibility=0` and IP config's real Core visibility-refresh version requirement remain unchanged/force OFF. Neither a ready Core refresh hook nor true NPC restoration/combat safety exists.
- **Risks / dependencies:** IP legacy config/entitlement/observer state is not proven thread-safe during concurrent reload/map/WHO work. Cached WHO lacks account/epoch; use IP's current revocable publication only. No current human client send token, creature/actor restoration debt clearing, auto stage8 birth, old E1 replay fix, pet/tap/quest/loot/DoT/assist safeguards, installed extra modules/dirty SQL/DB/DBC/client backups/restore or owner S6 gameplay. NEVER enable via partial Core refresh/version macro or rely on this pure model as runtime/cross-thread proof.
- **Tests / live / rollback:** require exact seven-path parent diff and byte-restoration source contract, actual new pure policy GCC/Clang C++17/20 + inherited IP137 gates at exact hosted head, then separate five-owner native link with intentional positive compile ABI but flags OFF. No native link or gameplay claimed for this child until separately proven. Live status DRAFT/unmerged/not installed/not activated. Rollback discard this child and retain frozen IP137/established custom source and owner's SQL/data.

**9 Nov inherited CI compatibility correction:** First isolated #138 Actions #42622923884 focused pure C++ and new source tests succeeded, but the unchanged inherited strict `test_ip_f14_optin_publication_login_predicate` identified an old negative-class rewrite and a publisher-macro reference in Player.cpp. The positive-only class was moved into a separate opt-in header and original negative adapter body restored byte-for-byte. No inherited test was weakened; exact eight-path CI will prove old-PASS/new-PASS. Native five-owner compile and 3.3.5a gameplay still pending.

## IP F14 administrative observer security fallback (9 Nov 2026; opt-in Core6 policy OFF)

- **Owner/baseline:** CosmicCuddle, CS01 Maintenance, immutable green source [IP138 #138](https://github.com/CosmicCuddle/mod-individual-progression/pull/138) exact `a8d92ce4c867e53e6337765783956ce4f65e7022`; this is an isolated smaller DRAFT child, not a release. It changes **no** existing Core6 negative-only adapter or login, progression, paid, character, SQL, DB, config, client, DBC, other module or live source.
- **Problem proven from owner Core/IP source:** [`Player::IsGameMaster()`](https://github.com/CosmicCuddle/azerothcore-wotlk/blob/6a0c1dba53617c77353718eb4338fda634fca5eb/src/server/game/Entities/Player/Player.h#L1178) is a toggled GM-mode flag, not an assertion that a WorldSession has normal player security. IP [`isNormalAccount`](https://github.com/CosmicCuddle/mod-individual-progression/blob/a8d92ce4c867e53e6337765783956ce4f65e7022/src/IndividualProgression.cpp#L541-L549) excludes only excluded/bot accounts, not GM accounts. Thus a non-GM-mode administration character can pass the original IP138 source viewer test and receive a hypothetical F14 hide in an *explicitly experimental* build, contrary to owner rule. Not reported observed live.
- **Minimal fix:** source-only conditional positive adapter `src/IndividualProgressionF14Core6PositiveRndbotAdapter.h` checks BOTH the authenticated `AccountMgr::IsPlayerAccount(viewer->GetSession()->GetSecurity())` and existing IP `isGMAccount(ordinaryViewer)` **before** computing effective progression or passing `confirmedNonGM=true`. Missing/elevated security, IP GM classification or GM mode => fail visible, independently of race/bot proof. Preserves the prior `isNormalAccount` and paid-aware stage rule. The original IP138 positive pure policy header remains byte-identical.
- **Changed paths:** that optional header, existing `tests/test_ip_f14_core6_positive_rndbot_adapter_source.py` (original IP138 missing both checks OLD RED, child NEW GREEN, original source/ABI protection), separate new `.github/workflows/ip-f14-core6-gm-account-viewer-exclusion-off-20261109.yml` exact four-path native-pure/source CI and append-only register. **No `src/IndividualProgressionPlayer.cpp` edits**.
- **Acceptance risks:** no actual Worldserver compile or GM/Altbot runtime test in this dedicated child; account security may change in real sessions and per-viewer admin state must be sampled safely by a future Core owner with proper thread guarantees. Real visibility refresh, complete NPC/combat/quest/loot/pet/DoT restoration, paid/WHO and E1 pass-end fix remain NOT ACCEPTED. All F14 experimental/paid flags stay OFF, no branch merge or production approval. **Rollback:** discard this isolated review branch, preserve the green original IP138 and owner's historic files/SQL.

## F14 Core6 viewer cache-only normal-account classification, no Auth DB fallback (9 Nov 2026; DRAFT/OFF)

- **Owner/parent:** CosmicCuddle; CS01 Maintenance. Isolated child of immutable [IP139](https://github.com/CosmicCuddle/mod-individual-progression/pull/139) `e9ed33511a66bfe3207c7badfc4905c58b6c6f65`. Exact positive Core6 actor/WHO adapter remains extra compile-gated; actual F14/paid visibility still OFF without genuine Core immediate refresh.
- **Source hazard:** parent IP139 optional viewer called IP `isGMAccount` and `isNormalAccount`, both of which may reach `GetAccountMatch` and its blocking `AccountMgr::GetName/GetSecurity` Auth/login queries **on a cache miss** during Core viewer/WHO callback. No such live callback was enabled or observed. Ordinary IP login already populates its account cache for accepted in-world players; config reload may clear it.
- **Narrow behavior:** add opt-in-only `TryReadF14CachedNormalHumanAccount(accountId)` to `src/IndividualProgression.h/.cpp`; shared-lock read of established `_accountMatchCache` with **no missed-cache fallback**. Zero, missing, excluded, bot, GM or invalidated entry returns FALSE/no concealment. New positive-only `src/IndividualProgressionF14Core6PositiveRndbotAdapter.h` uses both current WorldSession `AccountMgr::IsPlayerAccount` and cached human classification, before effective stage, preserving older GM mode, headless, self, verified login GUID/account/race/epoch and stage rules. **No direct DB/Auth lookup, cache mutation or new runtime configuration** in positive viewer callback.
- **Affected eight paths:** `src/IndividualProgression.h`, `src/IndividualProgression.cpp`, opt-in positive adapter header, `tests/test_ip_f14_core6_positive_rndbot_adapter_source.py`, `tests/test_ip_f14_cached_account_reader_native.py`, `.github/workflows/ip-f14-core6-cache-only-account-off-20261109.yml`, `docs/F14_CORE6_VIEWER_CACHED_ACCOUNT_NO_AUTH_DB_20261109.md`, this append-only register. Actual IP139 `src/IndividualProgressionPlayer.cpp`, all other paid/login/group/quest scripts, old `GetAccountMatch`, Core/PB/Naxx/Services, configs, SQL/DB, DBC/client and owner host untouched.
- **Tests:** preserve exact eight-path diff, reconstitute old IP139/IP137 `IndividualProgression.cpp` byte for byte after removing only guarded new method, source old-IP139 implicit DB-fallback RED/new cache-only GREEN, actual extracted C++ method native GCC/Clang C++17/20 normal/NDEBUG with cache absent/normal/excluded/bot/GM/reload/reclassification and concurrent reads/writes. Run old opt-in publisher/group/stage tests unchanged; require hosted exact-head terminal status before PASS claim. No real Worldserver/client/owner data tested by this child.
- **Risks/rollback:** source cache can be emptied by config reload or incomplete login; this safely fails visible, may defer eventual concealment. Other callback reads (IP enabled/pilot/paid-effective stage), actual map/WHO thread and cross-client restoration remain unaccepted. Claude E1, true Core provenance/direct refresh, NPC rights, S5 installed extras/SQL+backup/restore and S6 in-game remain BLOCKED. Do not fake Core refresh/version, enable pilots, merge or deploy. **Rollback:** abandon this branch; retain intact IP139 and historical custom files/SQL.


## IP-F14-VIEWER-RAW-STAGE-NO-AUTHDB-20261110 — avoid paid/Auth DB from Core6 viewer query (DRAFT, OFF)

| Field | Record |
| --- | --- |
| Owner / review | CosmicCuddle; CS01 Maintenance. Independent Grok/CS02-IP finding [coordination #11](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6744352777), especially P0-1; source supersedes only positive F14 observer path in [IP #140](https://github.com/CosmicCuddle/mod-individual-progression/pull/140), not the separate legacy dormant observer P0-2. |
| Intended behaviour | A Core6 actor/WHO Vanilla-observer decision must not block a map/session worker by re-entering Auth DB after concurrent IP account-cache invalidation. Missing cached normal-human/GM evidence stays VISIBLE. Real human/Altbot targets never hidden by race alone. |
| Owning component, source | `CosmicCuddle/mod-individual-progression`, isolated `fix/cs01-f14-viewer-raw-stage-no-authdb-20261110`, frozen baseline IP #140 `428c3c46e225095cbebd3a08022be504d8fbfb10`; single guarded `src/IndividualProgressionF14Core6PositiveRndbotAdapter.h` raw-quest stage predicate. Existing cached normal-human account reader, publication and ordinary Core6 negative adapter untouched. |
| Test / CI files | `tests/test_ip_f14_core6_positive_rndbot_adapter_source.py`; `tests/test_ip_f14_raw_stage_equivalence_native.py` (actual pure paid policy header across all raw 0–255, 16 entitlement/account combinations and four start-stage values); `.github/workflows/ip-f14-viewer-raw-stage-no-authdb-20261110.yml` (strict child scope). |
| Equivalence rationale | `GetEffectiveProgression` can only cap unpaid raw stage 13 to 12, both beyond Vanilla. For Vanilla observer `effective < 8` is identical to `raw < 8` in actual `IndividualProgressionExpansionPolicy::EffectiveStage`. New path reads rewarded quest stage in memory and **never calls** paid entitlement/normal account cache again after the initial guarded positive cache read. |
| Config / SQL / DBC / client | None. Existing F14 visibility flag forced OFF without real Core refresh ABI; all paid options stay OFF. No MySQL, character marker, quest or account migration. |
| Known risks / limits | IP pilot config plain booleans, current login epoch and target identity still require global concurrency/refresh review. The **legacy separate `COSMIC_F14_OBSERVER_HOOK_VERSION` class** is still dormant and must be addressed before enabling any such Core macro. It does not fix NPC restore/attack/DoT/loot/pet/assist/tap/group rights or real Core direct visibility path. Raw stage lookup still depends on thread-safe established in-memory Player access and is not an executable five-owner runtime test. |
| Evidence | Source proof and exact paid-policy native equivalence tests prepared, no PASS claimed until original exact-head GitHub Actions terminal result. New Core9/PB15/IP child + Naxx/Services full Worldserver link and owner-installed source/SQL/DBC/client + backup/game validation remain separate gates. |
| Merge / live / rollback | Isolated DRAFT only; no merge, config enable, deployment or owner host operation. Abandon child branch/PR and preserve frozen IP140 and all custom code/data. Owner approval, restorable backups, full composite native and actual two-human 3.3.5a game tests remain mandatory before any live use. |

## IP-F14-E1-IP142-COMPOSITION-CS01-20261111 — safe model-only source union (DRAFT/OFF)

| Field | Record |
| --- | --- |
| Owner / decision | CosmicCuddle, final approval. CS01 integration prepares a separate reviewable IP142 child; original CS02-IP/Grok IP143 model remains FROZEN and untouched. |
| Intended behavior | Preserve IP142's cache-only vanilla-viewer/paid safeguards while adding the independently reviewed IP143 E1 pure correlation header and native tests. This is a source union, **not** Core14 hookup, visibility enablement or a live listener. |
| Owning component / source | `CosmicCuddle/mod-individual-progression` branch `integrate/cs01-ip142-e1-pure-correlation-off-20261111`; baseline IP142 `f259c8593f7a8ac5521bee343c40d5a2a35fd76b`; imported E1 header from frozen IP143 `e92f6e0e4ecc81d0656d5e66e468a9b13c467478` exact blob `4410ece8b9a80b5823c18aee214949e78fb16113`. |
| Paths | Add `src/IndividualProgressionF14SendAttemptCorrelation.h`, `tests/f14_send_attempt_correlation.cpp`, `tests/test_ip142_e1_pure_composition_source.py`, `docs/F14_SEND_ATTEMPT_CORRELATION_2026-11-08.md`, focused workflow; append-only this register. No edits to existing IP runtime, protocol/ledger, conf or SQL. |
| Config / SQL / DBC / client | NONE. Existing IP F14 visibility and paid flags stay OFF. No account, character, quest, restore-debt, database or client patch changes. |
| Dependencies and risks | IP142's `ViewerRestoreProtocol.h` has an extra read-only snapshot vs IP143, but common E1 methods are unchanged. Native pure model must compile at this exact tuple; a synthetically correlated send is NOT an authenticated human login epoch, cause, incarnation, true Core packet placement or client receipt. IP E1 still has no runtime listener; R2 #94 unacknowledgeable client restore, L1 cross-map debt handoff and positive rights remain unresolved. Separate Core14 real guarded OUT source is **not** an enabled IP producer. |
| Tests and evidence | Focused GCC/Clang C++17/20 native pure E1 correlation, original #94 Protocol/adapter tests, source/registration and strict six-path GitHub CI. Do not claim success until exact hosted Action run is terminal GREEN. Full five-owner Worldserver compatibility and actual gameplay are separate. |
| Live / decisions / rollback | DRAFT/UNMERGED/OFF; no install/host/database. Abandon this independent child without changing the source fork, core, custom SQL or live server. Requires independent reviewer, S5 actual owner-host inventories + restorable offline backups and owner-approved 3.3.5a S6 before release. |

## IP-F14-E1-N1-RIGHTS-ERA-TOMBSTONE-20261112 — same-epoch replay fence (DRAFT/OFF)

| Field | Record |
| --- | --- |
| Owner / source | CosmicCuddle; CS01 isolated child of IP145 `65d0110ec7b34a6d284833e235cb0a98f2e50f55`. Grok's [N1 review](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6820076182) confirmed model replay gap. |
| Intended behavior | Rights/era invalidation closes the observed current pass, drops that viewer's candidates and keeps its tombstone and poison. No same-epoch reopening or capacity reset; authentic new login epoch replacement and explicit logout rules preserved. |
| Paths / dependencies | Pure correlation header, original native correlation test, existing exact-source test and workflow, append-only register. Original #94/#85, IP142 runtime, other modules and config/SQL/client unchanged. |
| Limits / risks | Unknown viewer events cannot establish a local last token; a future authenticated consumer must check actual Core pass, login epoch and map ownership generation on every callback. Logout revocation, global retention and atomic reservation, R2 and L1 runtime remain unimplemented. No client ACK or authority to conceal. |
| Tests | Focused exact old-header executable RED and corrected full native suite GCC/Clang C++17/20 normal/NDEBUG; no PASS until hosted evidence. Existing source-composition tests verify frozen header provenance and exact method-only correction. |
| Live / rollback | DRAFT/OFF. Preserve IP145/IP143 and original model/protocol. No install, merge, DB, client or deployment; abandon child if needed. |


## IP-F14-L1-RESERVATION-GATE-20261112 — bounded reservation accounting (DRAFT/OFF)

| Field | Record |
| --- | --- |
| Owner / source | CosmicCuddle; CS01. [IP #149](https://github.com/CosmicCuddle/mod-individual-progression/pull/149) exact `30ef8f13dda33d2117aa48674c9f1d400a10ec05`, child of IP146 `0392fc48`. |
| Intended behavior | Bound active/retained shard slots, serialize positive reservation against sticky fence closure, reject stale generation/token and preserve retained obligations including in-flight state. No actual payload or runtime admission authority. |
| Paths / dependencies | `src/IndividualProgressionF14ReservationGate.h`, `tests/f14_reservation_gate_test.cpp`, `.github/workflows/f14-reservation-gate-model.yml`; standard C++ mutex/array only. No existing runtime, config, SQL, DBC or client changes. |
| Risks / limits | Caller preallocation/clean/quiescence inputs are external; shard count is not creature pair capacity or actual byte bound. No R2 clear or client ACK. A single process-lifetime owner and actual payload ownership are required before runtime wiring. |
| Tests / live / rollback | [Exact hosted run 43200708031](https://github.com/CosmicCuddle/mod-individual-progression/actions/runs/43200708031) four jobs SUCCESS (GCC/Clang C++17/20 normal and NDEBUG; 256 concurrent reservation/fence trials per execution). DRAFT/unmerged/OFF; no Worldserver or gameplay claim; abandon child. |

## IP-F14-L1-OWNED-RESTORE-SHARDS-20261112 — whole-protocol ownership (DRAFT/OFF)

| Field | Record |
| --- | --- |
| Owner / source | CosmicCuddle; CS01 isolated child of IP149 `30ef8f13dda33d2117aa48674c9f1d400a10ec05`, branch `feature/cs01-ip149-f14-owned-retention-model-20261112`. |
| Intended behavior | Preallocate actual bounded `Protocol<Pairs>` payload before admission; bind reservation to exact map/instance/viewer epoch/creature/incarnation; preserve entire prior-hidden ledger, suppression/restore packet evidence and pending identity by moving exclusive ownership to immutable retained storage on seal. No allocation on seal, no mutable alias, no eviction or debt completion. |
| Paths / dependencies | `src/IndividualProgressionF14OwnedRestoreShards.h`, focused native test and workflow, append-only register. Reuses unchanged IP149 accounting and original #94/#85 protocol/ledger; no existing runtime, config, SQL, DBC or client changes. |
| Limits / risks | Pure model; one future process-lifetime owner required, actual map generation/epoch, positive Core decision attribution, quiescence and no-effect cancellation facts are external. Compile-time shard/pair budget is not approved production sizing; allocator overhead not included in MaxPayloadBytes. No runtime E1, existing-hide read routing, actual callback placement, R2 policy, client ACK, map handoff or shutdown guarantee. Invalid/uncertain positive effects fence globally; no permission to conceal. |
| Tests / live / rollback | Focused GCC/Clang C++17/20 normal/NDEBUG native model and inherited accounting tests, exact retained evidence, capacity, stale/uncertain identity, pre-effect cancellation, nonquiescent seal. No PASS until exact hosted run. DRAFT/unmerged/OFF; preserve IP149 and IP146, abandon independent child. S5/S6 and owner approval before any installation. |


## IP-F14-HUMAN-EPOCH-PRELOGOUT-20261112 — observer identity revocation (DRAFT/OFF)

Owner CosmicCuddle; CS01 isolated child of IP150 `300b747a9e59e4e1bdb75224e32209e260e43186`. Pinned Core15 `ee13e1edfdbccd56895f3adefc2b32df94ef19e9` calls OnPlayerBeforeLogout unconditionally for a current player, after pending transfers and before loot/death teardown; later OnPlayerLogout is skipped for redirecting logout. Existing opt-in human viewer epoch script now clears the same stamp in both callbacks through a shared helper. No new registration, macros, packet/ledger changes, SQL/config/DBC/client dependencies or concealment authority. Source regression verifies exact parent replacement and pinned Core dispatcher/order. Actual opt-in native compilation, runtime lifecycle and map-transfer fencing remain separate; prelogout is NOT a substitute for pre-map-removal fence. No runtime activation, deployment or merge. Roll back by abandoning child. Existing default-OFF observer and other custom behaviors preserved.


## IP-F14-L1-REVIEW-UNCERTAINTY-20261112 — explicit uncertain evidence (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP151 `ea4bceb540ed523f3fa23ab0e731f17d3a8a6d1f`. [Grok L1/L2 review](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/11#issuecomment-6821251893): only explicit Unused settles without debt; invalid enum fences. Store ReadEvidence returns Missing/Known/Uncertain plus unchanged value evidence; pending/uncertain metadata and sticky global unknown-effect risk cannot look like a clean missing record. Unmatched positive commits and uncertain seals mark global unknown risk; old Protocol/ledger evidence preserved. Added invalid-enum witness and 256 Store admission/other-map retirement race trials, rerunning prior accounting tests. Allocation remains serialized until provisional storage budget exists; moving outside lock naively would violate the shard cap. Six changed paths including workflow and register; no runtime, SQL/config/DBC/client, feature activation, merge or deployment. Exact focused native CI and independent review required; production sizing, authenticated runtime, R2, S5/S6 outstanding. Abandon child to roll back.


## IP-F14-CURRENT-CORE-VIEWER-LIFECYCLE-20261112 — current Core observer (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP152 `870865a7ff1abfd58dd365a4094dd9f03f1b482b`. New independent current-Core observer under `COSMIC_IP_F14_CURRENT_CORE_LIFECYCLE_OBSERVER_EXPERIMENT`; requires Core16 pre-removal and current notifier-pass hooks; rejects legacy tagged observer macro. Existing legacy observer and prior custom code preserved. Session marker stores only observer-owned values in Player CustomData, binds normal non-headless non-GM human on actual login, assigns distinct monotonic map generation on initial/next map entry, revokes before source removal and at both logout callbacks. Initial map insertion may precede login and normal visibility runs before OnPlayerEnterMap; no observer identity until entry/login facts are valid. Wrong-map/duplicate/reused generations fail closed. Current pass-begin observer only samples current identity; no query, packet, ledger, restoration storage consumer, rights proof or positive concealment. New header, cpp, focused model test/workflow, existing module entry registration and append-only register; no config/SQL/DBC/client changes. Default-OFF standalone compile and state tests; actual macro-ON native combined compile pending. Per-player state locks do not establish Core pointer lifetime/thread safety; still require authenticated event generation, source map lifecycle and R2 acceptance before actual positive wiring. Rollback abandon child; no merge/deploy, F14/Paid OFF.


## IP-F14-CURRENT-CORE-DEPARTURE-STORAGE-BRIDGE-20261112 — negative lifecycle integration (DRAFT/OFF)

Owner CosmicCuddle; CS01 isolated child of IP154 `9af3dbb0ef9d15295d20dd77238ca901cbdd5e60`. Current Core16/IP153 observer adds a single process-lifetime experimental Store<8,64> owner under the existing opt-in observer macro. Real pre-map-removal and both logout callbacks invoke BeforeViewerDeparture before clearing session/map identity. No runtime Open/Reserve/Commit, no allocation of Protocol payload from these callbacks, no positive query, no packet or visibility calls. Negative-only full raw viewer GUID fanout finds records across active shards/all epochs; closes sticky admission fence before revoking matching records or invalidating pending reservation. Unknown identity/attribution conservatively freezes affected active shards and marks global uncertainty; sealed retained data remains immutable; no map sealed merely because one viewer leaves. New #94 read-only HasRecordedViewer seam; exact source test verifies all original protocol logic unchanged. No runtime positive authorization, source map generation authentication or client ACK inferred. Experimental capacity is not owner-approved production sizing; all viewer departures scan bounded slots/records under Store mutex; assess real workload and process lifetime before activation. Existing #85 unchanged. Tests cover known/unknown departures, unrelated viewers, multi-map and multi-epoch records, pending reservations and original model regressions; full macro-ON combined compile still separate from frozen Services56. No config/SQL/DBC/client dependencies or changes; F14/Paid OFF. R2 #42, map retirement ownership, rights/incarnation/E1 admission and restoration dispatch, final sync, S5/S6 remain outstanding. No merge, deployment or owner host work. Roll back by abandoning child.


## IP-F14-CURRENT-COMBAT-OWNERSHIP-20261112 — current verified RandomBot target ownership observer (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP156 `8eeede539f64bc07589a940540060ffe3b04c740`. Adds a separately compiled `COSMIC_IP_F14_CURRENT_COMBAT_OWNERSHIP_EXPERIMENT` inside the existing current-Core lifecycle observer. It requires the existing login-thread verified actor publication and never calls mutable Playerbots from map/update hooks. A fixed-capacity pure tracker stores value-only actor GUID/login epoch/map generation to creature GUID/incarnation/map relations, supports multiple verified attackers on one creature, replaces current target on a newer map generation or login epoch, rejects stale callbacks, and fails visible on contradictory same-generation identity or capacity exhaustion.

Runtime observation uses Player enter-combat plus `Player::GetVictim()` reconciliation on Player update; leave-combat, player death, prelogout/logout and pre-map-removal retire the actor relation. Unit death and existing `AllCreatureScript::OnCreatureRemoveWorld` retire the exact creature incarnation; the per-Creature CustomData token is cleared so a respawn/reused object receives a new incarnation on the next observed attack. Eligibility requires current published Blood Elf/Draenei RandomBot full GUID, nonzero login epoch/account, matching live headless non-GM session account/race and same live map pointer.

No Store `Open`/`Reserve`/`Commit`, suppression query, packet, `UpdateObjectVisibility`, `DestroyForPlayer`, client ACK, debt clear or restoration success occurs here. Existing current viewer/departure source is insertion-only preserved; old lifecycle registry remains untouched. New pure GCC/Clang C++17/20 normal/NDEBUG tests cover multiple attackers, target/map change, relog stale rejection, exact death incarnation retirement and fail-visible poison. Full macro-ON combined Worldserver link and gameplay remain separate gates; R2 coordination Issue #42 still blocks restoration acceptance. Experimental capacities are not production sizing. F14/Paid remain OFF; no config/SQL/DBC/client/host change. Rollback: abandon this child branch.

## IP-F14-SESSION-REBIND-20261112 — authenticated reconnect viewer-epoch reset (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP157 `394b3017820a39bf3b7c543602cfc2cd3dc1a9fc`, paired with Core17 reconnect hook. Addresses CS02/Grok M1: AzerothCore can attach a new WorldSession to the same in-world Player when login-after-disconnect is enabled, bypassing ordinary login/logout/map hooks. Under separate `COSMIC_IP_F14_SESSION_REBIND_OBSERVER_EXPERIMENT` (which requires Core `COSMIC_F14_SESSION_REBIND_EXPERIMENT`), the current viewer observer consumes that boundary by calling negative `BeforeDeparture` before identity teardown, revoking the old current viewer epoch, rechecking the new session's human/normal-account eligibility, issuing a fresh non-reused login epoch and fresh map generation, then allowing later visibility-pass observation to use only the new client identity. The legacy diagnostic human epoch observer also revokes/reissues its stamp on the Core reconnect hook.

This deliberately does not clear restoration debt from the old client; `BeforeDeparture` may fence future admission and retains unresolved evidence. No Store Open/Reserve/Commit, suppression query, packet, visibility refresh, client ACK claim or debt retirement is introduced. Current and legacy epochs remain separate and consumers must not mix them. No config/SQL/DB/DBC/client/host change. Full macro-ON Core17/IP158 Worldserver link and gameplay remain separate gates. R2 Coordination #42 remains blocked. Rollback: abandon Core17/IP158 children.

## IP-F14-CURRENT-PASS-IDENTITY-20261112 — notifier token to current viewer identity correlation (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP158 `d72cb188ce763181b43ceced79fdae9c69b88829`. Adds separately compiled `COSMIC_IP_F14_CURRENT_PASS_IDENTITY_EXPERIMENT`, requiring the reconnect-safe current viewer observer. A fixed-capacity pure tracker binds a genuine Core notifier pass token to the exact current normal-human viewer tuple `{full GUID, login epoch, map generation, map ID, instance ID}` at pass begin. Batch-send observation and pass end must present the same tuple; mismatched identity, duplicate/nested active pass for the same viewer or capacity exhaustion poison the tracker so any future consumer must fail visible. Invalid/missing begin facts are refused rather than invented.

Runtime wiring is observer-only through the existing notifier begin/batch-send/end callbacks. Separate negative lifecycle consumers revoke active token bindings by raw viewer GUID on prelogout/logout, Core17 session rebound and pre-map-removal, preventing a token from crossing authenticated-client or map generations. The established CurrentViewerPass class remains byte-exact. No suppression query, Store Open/Reserve/Commit, packet, visibility refresh, prior-hidden ledger write, client ACK claim or debt retirement is added. The current creature suppression query still has no explicit token parameter, so this correlation alone does NOT authorize positive concealment; a future admission path must prove it is executing inside the exact active token and carry that provenance through reservation/settlement/end.

New pure tests cover exact begin/batch/end, multiple viewers, nested/duplicate fail-visible poison, stale generation mismatch, lifecycle revocation, relog with a new epoch, invalid input refusal and capacity exhaustion. Full macro-ON Core17/IP159 Worldserver link remains separate. R2 Coordination #42 and complete pair-rights proof remain blockers. F14/Paid runtime settings remain OFF; no config/SQL/DB/DBC/client/host change. Rollback: abandon this child.

## IP-F14-TOKEN-BOUND-INITIAL-OUT-OBSERVER-20261112 — Core18 nomination evidence bridge, forced visible (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP159 `013a2e0e63e41bbd7b21ddf31c6fa4f6fc8ea554`, paired with Core18 token-bearing initial OUT query. Adds separately compiled `COSMIC_IP_F14_TOKEN_BOUND_INITIAL_OUT_OBSERVER_EXPERIMENT`, hard-requiring IP159 current pass identity, IP157 current combat ownership and Core18 `COSMIC_F14_TOKEN_BOUND_CREATURE_OUT_QUERY_EXPERIMENT`. The new WorldObjectScript receives the genuine initial batched OUT pass token and synchronously requires: exact active IP159 token/viewer `{GUID, login epoch, map generation, map/instance}` identity; a live same-map Creature; an existing observer incarnation; and at least one current verified RandomBot attack owner in the IP157 tracker.

This bridge is deliberately NOT a policy provider. Even when every currently available fact matches, it logs the first observation and returns FALSE unconditionally. It contains no Store Open/Reserve/Commit, prior-hidden ledger mutation, suppression record, packet call, visibility refresh, client ACK claim or restoration-debt retirement. Complete participant/rights proof, observer interaction exclusions, entitlement and R2 restoration acceptance remain absent. The purpose is to prove Core18 token provenance can meet current viewer and combat evidence at the exact nomination callback without granting concealment.

Focused source CI locks the forced-visible invariant and reruns pass-identity/combat/viewer/departure/shard models across GCC/Clang C++17/C++20 normal/NDEBUG. Full Core18/IP160 macro-ON Worldserver compile remains a separate gate. F14/Paid runtime settings remain OFF; no config/SQL/DB/DBC/client/host change. Rollback: abandon this child.

## IP-F14-COMBAT-SCRIPT-NAME-COLLISION-20261112 — macro-ON compiler correction (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP160 `390040f57551e16ec016c12058c10c9c229922a7`. Services #57's real macro-ON Worldserver build exposed a C++ identifier collision in `IndividualProgressionF14CurrentCoreLifecycle.cpp`: the existing helper function `CurrentCombatCreature(Player const*, Unit*)` and the `AllCreatureScript` class `CurrentCombatCreature` occupied the same identifier namespace, causing registration `new CurrentCombatCreature()` to fail with `expected type-specifier` when `COSMIC_IP_F14_CURRENT_COMBAT_OWNERSHIP_EXPERIMENT=1`.

The correction renames only the script C++ type to `CurrentCombatCreatureRemoval` and updates its constructor plus `new` registration. The helper function is unchanged, the runtime ScriptObject name string remains exactly `IndividualProgression_F14CurrentCombatCreature`, and no gameplay semantics, hook list, state model, config, SQL, DB, DBC, client or host behavior changes. Exact source regression requires precisely three removed identifier lines and three corresponding additions; any broader runtime delta fails.

This issue was invisible to default-OFF/pure tests because the conflicting script class is compiled only in the macro-ON integration build. Services #57 is retained as the diagnostic evidence that found it; later pre-fix Services children inherit the same defect and are superseded for acceptance by a new corrected full-stack build. F14/Paid runtime settings remain OFF. Rollback: abandon this correction child.

## IP-F14-COMBAT-SLOT-RELEASE-20261112 — session-lifetime actor slot reuse + poisoned inspection fail-visible (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP161 `cfed841d56f7a528112c665079cea18266b0a4a0`, responding to CosmicScript02/Grok IP157 M1 and L3. `Tracker::ReleaseActor` now frees a combat actor slot only when the supplied full `{GUID, login epoch, combat map generation, map/instance}` key still exactly matches that slot. `EndCombatActorSession` retires the active target then releases that exact slot before clearing per-Player marker state. Combat leave/target change and map handoff do not release the slot, preserving same-session stale-event protection. A stale old actor key cannot release a slot already reused by a newer login/generation. Sticky poison remains sticky; release never clears uncertainty.

`InspectActor` now returns empty state while the tracker is poisoned, matching `ActiveAttackers` fail-visible behavior so no future consumer can bypass poison through the diagnostic API. New native tests cover capacity fill → session release → distinct actor reuse without poison, stale old-key refusal after same-GUID reuse, and poisoned `InspectActor` refusal.

Scope clarification: this tracker proves only the current `Unit::Attack` / `Player::GetVictim()` auto-attack target of a verified BE/Draenei RandomBot. It is not damage, spell, tap, threat, quest or loot ownership; caster-only activity that never establishes `GetVictim()` is intentionally under-attributed and therefore remains visible. The combat map-generation issuer is a private combat-marker domain and must never be numerically compared or joined with the human-viewer map-generation domain; cross-component checks use concrete map/instance identity. Process-wide tracker contention remains a known performance item to measure before any positive consumer; this correction does not mix optimisation with correctness.

No positive concealment, Store Open/Reserve/Commit, packet, client ACK, restoration debt change, config, SQL, DB, DBC, client or host action. IP160's token-bound callback remains hard-FALSE. R2 Coordination #42 and the sticky departure admission fence remain blockers. Full macro-ON descendant Worldserver compilation and gameplay remain separate gates.

## IP-F14-CURRENT-RIGHTS-REFRESH-20261112 — current-lineage rights/combat change -> owning-map visibility reevaluation (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP163 `efe91f3fbd9b12643e903bbbf25f9b59e8c2b624`. This is the current-Core replacement for the old legacy attack-event refresh prototype; it does **not** revive `COSMIC_F14_ATTACK_EVENT_HOOK_VERSION`. New compile-time `COSMIC_IP_F14_CURRENT_RIGHTS_REFRESH_EXPERIMENT` requires current combat ownership and is absent from existing release/default builds.

An already-observed combat creature's `CombatCreatureMarker` gains an atomic coalescing pending-reason word. Current Core standard UnitScript events (damage, periodic/spell damage, heal/assist, aura apply/remove, combat/evade/death) may only OR a pending reason; they never call visibility. Bot target stop/switch, map departure and session teardown resolve the prior exact creature from full raw GUID + map/instance + current incarnation before marking it. Creature retirement marks pending before the combat incarnation is retired. No Core pointer is retained across callbacks.

The sole visibility action is in the tracked creature's later `OnUnitUpdate`: it atomically consumes pending reasons, holds no combat/restoration mutex, verifies the Creature is still in world, then calls ordinary `Creature::UpdateObjectVisibility(true)`. This requests a normal owning-map reevaluation only. It is not a client CREATE ACK, restoration success, debt discharge or concealment permission. On `OnCreatureRemoveWorld`, pending work is discarded because the object can no longer service Unit::Update and ordinary Core removal handles unlink.

IP160's `CurrentTokenBoundInitialOutObserver` is source-guarded byte-identical and continues to return FALSE unconditionally. This component does not prove complete participant/quest/loot/tap/pet/spell/assist rights; it only supplies a refresh route when observable interaction state changes. Unknown or missed rights must therefore still remain visible. No Store Open/Reserve/Commit, packet, direct destroy, phase mutation, config, SQL, DB, DBC, client or host action. R2 #42 and sticky departure-fence recovery remain blockers before any positive suppression. Full macro-ON Core18/IP164 Worldserver compile and gameplay are separate gates.

## IP-F14-SESSION-DISCONNECT-20261112 — revoke human viewer identity when client socket is gone but Player remains in world (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP164 `2b46cc76a23d97a0de66274b4a496a30a57c810f`, paired with Core20. Responds to CosmicScript02/Grok IP158 L1. Directly reading `WorldSession::IsSocketClosed()` from map-worker visibility callbacks was rejected because Core mutates the session's socket ownership on the world/session thread; instead Core20 publishes an explicit guarded world-thread callback only when `HandleSocketClosed()` accepts the keep-Player-in-world reconnect case.

Under `COSMIC_IP_F14_SESSION_DISCONNECT_OBSERVER_EXPERIMENT` (requiring Core `COSMIC_F14_SESSION_DISCONNECT_EXPERIMENT`), a separate current-lineage PlayerScript handles that callback in strict negative order: `BeforeDeparture(player)` preserves/fences unresolved restoration obligations; when current pass identity correlation is compiled, `RevokePassViewer(player)` invalidates all active notifier-token bindings for that raw viewer GUID; then `Logout(player)` invalidates the current human viewer login epoch/map identity. No new epoch/map generation is issued until the ordinary login or Core17 session-rebind path authenticates a returning client. Current pass identity now compile-time requires both reconnect-safe and disconnect-safe viewer identity.

No `IsSocketClosed()` read is added to IP map-thread code. Headless RandomBot combat identity is unaffected and remains on its separate publication/marker path. No Store Open/Reserve/Commit, suppression TRUE, packet, visibility refresh, client ACK claim, restoration debt retirement, config, SQL, DB, DBC, client or host change. IP160 remains hard-visible; R2 #42 and sticky departure-fence recovery remain blockers before positive use. Full Core20/IP165 macro-ON Worldserver compilation and gameplay are separate gates.

## IP-F14-PASS-END-INVALID-CLEANUP-20261112 — release exact pass slot when End identity disappears (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP165 `246b638161d10be74e2a9b9046c04c68850b4bdf`, responding to CosmicScript02/Grok IP159 L1. `CurrentPassIdentity::Tracker::End` previously refused an empty/invalid viewer identity before looking up the supplied non-zero token. In the hypothetical case where current viewer identity disappeared during one synchronous notifier pass, that left the exact active slot allocated; a later pass for the same GUID could then hit duplicate-viewer protection and poison the tracker for the wrong immediate reason.

IP166 keeps the conservative fail-visible policy: zero tokens are still refused; for a real active token, an invalid or changed identity is now treated as a correlation mismatch. The exact slot is cleared first, then `MismatchLocked()` increments the mismatch count and leaves the process-wide poison sticky. Uncertainty is therefore **not** forgiven and cannot authorize concealment, but no stale pass slot survives the failed End. A pure regression proves Begin -> End with empty identity -> active slot count zero -> later Begin remains poisoned rather than colliding with retained state.

The historical IP159 source-contract workflow is also made descendant-safe by running the original IP159 source guard against immutable reviewed head `013a2e0e63e41bbd7b21ddf31c6fa4f6fc8ea554` in a detached worktree, while current descendant models compile from the current checkout. This is CI evidence hygiene only.

No Store Open/Reserve/Commit, positive suppression, packet, visibility refresh, client ACK, debt retirement, config, SQL, DB, DBC, client or host change. IP160 remains hard-FALSE. R2 #42 and sticky restoration-fence recovery remain blockers before positive use. Full macro-ON descendant Worldserver compilation and gameplay remain separate gates. Rollback: abandon this child.


### IP-F14 current combat actor session-release liveness correction (12 Nov 2026; DRAFT)

| Field | Record |
| --- | --- |
| Owner/component | CosmicCuddle; Server-Side-Maintenance child of IP #166 after CosmicScript02/Grok review of IP #163. |
| Intended behaviour | Preserve the current fail-visible combat ownership tracker while ensuring a verified RandomBot actor slot can still be released when map-leave invalidation clears the exact map-generation key before logout. |
| Source changes | Adds an exact `{full GUID, verified login epoch}` session-release path to `IndividualProgressionF14CurrentCombatOwnership.h`. `CombatActorMarker` retains separate release-only GUID/epoch fields across map leave; session end consumes them and clears them. Existing exact `ActorKey` release, target retirement, map invalidation and sticky poison remain unchanged. |
| Safety boundary | Session release requires an exact login epoch match. A stale older logout cannot release a slot already reused by a newer login epoch. No positive concealment, Store Reserve/Commit, packet action, restoration completion, fence reset, SQL/config/client/host action. IP160 positive suppression remains hard-FALSE and R2 #42 remains a blocker. |
| Tests | Pure tracker regression covers combat sample -> target end/map-key loss model -> session release -> capacity reuse without poison, plus stale old-epoch refusal against a newer session. Source contract requires the release-only identity to survive map leave and be cleared only at session end. Full Worldserver macro-ON link remains a separate Services gate. |
| Rollback | Revert this child branch/PR. No migration or live-state rollback is required because the feature remains experimental/OFF and no production action is authorised. |


## IP-F14-RIGHTS-REFRESH-PERFORMANCE-20261112 — coalesced visibility + hot-path key hardening (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP167 `b4a0ee2a6adf1a6ee391d2226f70fa1bc72136bd`, responding to CosmicScript02/Grok IP164 M1/L1/L2. Current Core's `Unit::UpdateObjectVisibility(false)` is verified to call `AddToNotify(NOTIFY_VISIBILITY_CHANGED)`; that method deduplicates an already-pending visibility flag and schedules Core's existing delayed Unit relocation/visibility path. IP168 therefore changes the rights-refresh consumer from immediate `UpdateObjectVisibility(true)` to the coalesced `false` path.

The three DataMap marker keys are converted from `const char*` literals passed through implicit temporary `std::string` construction to process-lifetime `std::string const` objects. This removes the temporary key construction/allocation from the global Unit update lookup path. The calculation-only `ModifySpellDamageTaken` and `ModifyHealReceived` callbacks are removed because they may run during estimates/bonus calculations without an applied damage/heal event. Applied direct damage/heal, periodic damage, aura changes, combat/evade/death, verified bot target changes and map/session teardown remain refresh sources.

This is performance and spurious-work hardening only. The token-bound initial-OUT observer remains byte-identical and hard-FALSE. No Store Open/Reserve/Commit, packet/direct destroy, phase change, client ACK, restoration debt completion or fence reset is added. F14/Paid remain OFF. R2 Coordination #42 and global restoration recovery remain blockers before any positive concealment. Rollback: abandon/revert this child; no migration or live-state rollback is required.


## IP-F14-CURRENT-PAIR-RIGHTS-RISK-20261112 — historical human-rights vetoes preserved as pure current-line risk evidence (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP168 `455597329f2578c634091b8c3a79d83b31181d40`. This current-line **pure/unwired** model preserves the established negative-only evidence developed in historical IP #99–#102 without reviving their disposable Core patchers or granting concealment.

The value-only model can require ordinary visibility for: invalid/out-of-world/wrong-map pairs; GM viewer or dead creature; direct viewer target/combat; player-owned pet/charm/guardian interaction; viewer/group loot interest; any grouped viewer; bounded aura overflow/unknown evidence or any player-cast aura; missing active quest template; active incomplete NPC/KillCredit objective; and per-player quest loot interest.

The terminal clean result is deliberately named `NoKnownVeto_NotAuthority`. It does **not** prove complete rights and cannot be converted into a positive listener. Pending spells/missiles, complete shared group rewards, all controlled-unit sources, skinning/scripted rewards, encounter reach and any unrepresented rights remain unresolved and therefore still require a separate independent authority. `IsConcealmentAuthorized` is permanently FALSE.

No Core pointers/headers, Playerbots lookup, DB, packets, Store Reserve/Commit, visibility mutation, config, SQL, client or host behavior. Existing `IndividualProgressionF14ViewerRightsGate.h` remains byte-identical and still requires an independent full human-pair-rights proof before even returning its hypothetical model result. Focused GCC/Clang C++17/C++20 normal/NDEBUG tests are separate from full Worldserver/gameplay acceptance. Rollback: abandon/revert this pure child; no live-state rollback is required.


## IP-F14-PAIR-RIGHTS-COMPLETENESS-20261112 — omitted veto evidence fails visible before any adapter (DRAFT/OFF)

Owner CosmicCuddle; CS01 child of IP171 `5ed525802273178a721f4eec9f4fb05bdac59964`, responding to CosmicScript02/Grok review comment `6828936771`.

IP171 was independently PASSed as pure, unwired and permanently unable to authorize concealment. The review nevertheless identified a latent pre-adapter hazard: represented veto facts defaulted FALSE, so a future adapter that forgot or could not compute one family could reach `NoKnownVeto_NotAuthority` without proving that family had been examined. IP172 preserves the negative-only architecture and makes that omission fail visible.

The value-only `Facts` model now requires explicit evidence-complete proofs for viewer eligibility, creature eligibility, direct interaction, owned-unit interaction, creature ownership/vehicle role, group/loot, aura, pending-spell/channel, service/escort, scripted/reward and quest families. Every completeness bit defaults FALSE. After all known vetoes are checked, any missing family returns `EvidenceIncomplete`; only an explicitly complete clean snapshot may reach `NoKnownVeto_NotAuthority`, which still is not concealment authority. `IsConcealmentAuthorized` remains unconditional FALSE.

The review's omitted negative categories are also represented explicitly: viewer and owned-unit threat/combat references; player-owned/summoned creature or vehicle/passenger state; creature-cast aura on the viewer; pending spell/channel targeting; gossip/vendor/trainer/flight/quest-giver/escort service interaction; skinning/scripted rewards and encounter/scripted interaction. These are conservative veto facts only.

No Core pointers/headers, runtime adapter, hook registration, Playerbots lookup, Store Open/Reserve/Commit, packet action, visibility mutation, restoration completion, config, SQL, DB, DBC, client, host or deployment behavior is added. The existing joint viewer-rights gate remains byte-identical to IP171. IP168 remains the active runtime candidate; IP172 is evidence hardening only. F14/Paid remain OFF and R2 Coordination #42/global restoration recovery remain blockers before any positive concealment.

Focused native tests require every completeness family independently, exercise the new threat/ownership/service/aura/spell/reward vetoes, preserve lifecycle/quest/group cases and prove no combination can authorize concealment. Full Worldserver/gameplay evidence is intentionally not claimed for this unwired pure model. Rollback: abandon/revert this child; no migration or live-state rollback is required.


## IP-F14-SOCIAL-ISOLATION-20261113 — F14 safer social isolation for verified BE/Draenei RandomBots (DRAFT/OFF) — CS03-IP

- **Previously titled:** "13 November 2026 — F14 safer social isolation for verified BE/Draenei RandomBots (default OFF) — CS03-IP". The content is unchanged apart from the additions below.
- **Intended behaviour:** with `IndividualProgression.F14.RandomBotSocialIsolation = 1`, a login-verified headless Blood Elf/Draenei RandomBot declines whisper, trade, group invite and group accept with an ordinary human still below stage 8, in both directions. In Core builds with the F14 /who query, it is also left out of that human's /who list and count. When the human starts the interaction, the bot answers once with a configurable in-character whisper, rate-limited per pair. The restriction lifts as soon as the human reaches stage 8. Nobody is hidden in the world.
- **Owning component/source:** CosmicCuddle/mod-individual-progression, DRAFT branch `feature/cs03-ip-f14-social-isolation-20261113`, child of #172 `aed05a92`.
  - New: `src/IndividualProgressionF14SocialIsolationPolicy.h` (pure) and `src/IndividualProgressionF14SocialIsolationScript.cpp` (separate PlayerScript plus a /who-only WorldObjectScript).
  - Changed: additive config members and load, plus one AddSC call (`src/IndividualProgression.h/.cpp`); one OR-reason in the login identity gate (`src/IndividualProgressionPlayer.cpp`); three default-safe keys (`conf/individualProgression.conf.dist`).
  - Tests, a dispatch-only workflow and `docs/F14_SOCIAL_ISOLATION_2026-11-13.md`.
- **Affected paths** (exactly 15 vs `aed05a92`; pinned by the workflow scope step):
  - `.github/workflows/f14-social-isolation.yml`
  - `conf/individualProgression.conf.dist`
  - `docs/CUSTOM_MODIFICATIONS_REGISTER.md`
  - `docs/F14_SOCIAL_ISOLATION_2026-11-13.md`
  - `docs/F14_SOCIAL_ISOLATION_PLAYERBOTS_DISPATCH_DESIGN_2026-11-13.md` (design only; no Playerbots edit)
  - `docs/F14_SOCIAL_ISOLATION_RUNTIME_TEST_PLAN_2026-11-13.md`
  - `src/IndividualProgression.cpp`
  - `src/IndividualProgression.h`
  - `src/IndividualProgressionF14SocialIsolationPolicy.h`
  - `src/IndividualProgressionF14SocialIsolationScript.cpp`
  - `src/IndividualProgressionPlayer.cpp`
  - `tests/core_patches/apply_f14_guild_invite_hook.py` (owner-approved Core patch, applied by the Core lane)
  - `tests/f14_social_isolation_policy_test.cpp`
  - `tests/test_f14_guild_invite_hook_patch.py`
  - `tests/test_f14_social_isolation_source.py`
- **Protection:**
  - Identity is never race alone: verified cache, headless and not GM. Humans, Altbots, SelfBots, GMs and unknown characters are never restricted.
  - Existing IP hooks (including `EnforceGroupRules`) are unchanged.
  - No world-visibility query, stage, quest, DB, Playerbots-manager or group-sync change.
  - The reply is a packet to the human's own session only. Forced OFF without the Playerbots API.
- **Dependencies:** Core25 social hooks (stock) and its F14 /who query (`COSMIC_F14_WHO_GUID_QUERY_EXPERIMENT` builds only); IP's verified RandomBot cache. No SQL, DBC or client change.
- **Group accept:** the human is refused when the leader **or any other current, resolvable member** is a restricted bot (CS01 decision 6857686419). Offline or unresolved members are skipped, never guessed from race.
- **Thread safety (T1, CS01 review 6860967009):** client-initiated attempts run on the world thread. When Playerbots AI starts an attempt, it runs on a map thread; a pair is read there only if both player pointers are in the map this thread owns in the current world tick. Otherwise it is allowed (stock; owner decision). Two evidence-only hooks were added: `WORLDHOOK_ON_UPDATE` (world-thread and tick marker) and `PLAYERHOOK_ON_BEFORE_UPDATE` (per-thread owned map).
- **Known gaps:**
  - guild invite until the Core hook patch is landed;
  - mail to an offline bot not seen since the last restart (unknown, not restricted);
  - later-era isolation beyond Vanilla/TBC;
  - battleground matching keeps the two kinds apart at the matcher; a group invited from a different queue type into the same instance is covered by (a) once inside.
- **Dungeon Finder (owner decision 13 Nov 2026):** a still-Vanilla human who queues is never matched into one group with a restricted RandomBot; TBC/Wrath humans are stock. Facts are recorded at queue join (world thread). The `GlobalScript::CanCreateLfgProposal` veto is value-only: GUIDs plus the recorded facts, no `Player`.
- **Battlegrounds (owner decision 13 Nov 2026, option (c)):**
  - **(b)** a restricted bot's solo queue join is quietly refused while a still-Vanilla human (re-validated live) waits in a matching queue and bracket;
  - **(a)** its "enter battle" is refused when it's invited to an instance that holds a still-Vanilla human (value-only roster; ownership-proven bot reads only).
  - Leaving a queue is never refused; TBC/Wrath humans are stock.
- **Bot-started group invite (CS01 6865093100, CHANGES REQUIRED):** Playerbots calls thread-unsafe Core handlers directly from bot AI, so Core's own name lookup runs on a map thread before any hook. IP no longer adds a global lookup there. The cross-repository fix (queue the packet, or use a world-thread `PlayerbotOperation`) was accepted by CS01 (6866003156) as an isolated Playerbots candidate in the CS01/Codex lane. The owner also chose option B: Playerbots refuses adopting RandomBot characters as a player's bots, keyed on RandomBot account membership plus any active RandomBot signal (CS01 6875873942). No IP change is needed for either.
- **Guild invite (owner-approved Core change):** a new `OnPlayerCanGuildInvite` Core hook, delivered as an additive patch script for the Core lane; the module refuses a restricted pair through it and is compiled out against an unpatched Core.
- **Duel and mail:** a duel request between a restricted pair fails through the global `AllSpellScript::OnSpellCheckCast` (no DB row). Mail is refused for a restricted pair when the receiver is online (`OnPlayerCanSendMail`, world thread). The owner explicitly approved both the duel and online-mail blocks on 14 Nov 2026.
- **Battleground matcher (option (d), owner-approved 13 Nov 2026):** `AllBattlegroundScript::CanAddGroupToMatchingPool` (an existing Core25 hook, so **no Core change**) refuses a candidate group that would put a still-Vanilla human and a restricted bot in one match, whichever came first. It is read-only and runs on the world thread.
- **Guild policy, Core #28 consumer (owner Option B, 14 Nov 2026; isolated candidate `feature/cs03-ip-f14-guild-core28-consumer-20261114` from the accepted social tree):** compiled only with Core #28 (`COSMIC_F14_GUILD_POLICY_HOOK_VERSION`). Admission veto before persistence for a restricted RandomBot joining beside an online still-Vanilla human; per-recipient guild/officer chat suppression between such a pair (addon always delivered; off-world fails open); join/login remediation removes restricted bots via stock-flag `DeleteMember` after re-proving guild, membership, at least two members and the human's membership. No bulk sweep; humans never removed. Evidence: source/native/contract/mutation only; not built into a server, not played. Details: `docs/F14_GUILD_POLICY_CORE28_CONSUMER_2026-11-14.md`.
- **Integration audit (14 Nov 2026, source only):** `docs/F14_SOCIAL_ISOLATION_INTEGRATION_AUDIT_2026-11-14.md` covers the end-to-end event matrix with Playerbots PR #21 `0737ed3e`, stale-state cases, cache lifetimes, default-OFF, the closed Dungeon Finder party-change proof (one role-check window UNKNOWN), cluster-GUID dependency, the guild hook against candidate Core `240f6250`, regression list, Information #10 variants (BLOCKED) and the composition manifest. Findings F-1 to F-4 await classification; no runtime change.
- **Hardening F-2 and F-3 (CS01 6876353502/6876355779, 14 Nov 2026; existing surfaces only):** F-2 adds a `GroupScript` (`GROUPHOOK_ON_ADD_MEMBER`, `GROUPHOOK_ON_DISBAND`): a member added to an IP-tracked Dungeon Finder party during Core's role check is recorded (world thread, option ON); disband drops the party record (also OFF). F-3 forgets the offline-mail GUID at character create/delete (`PLAYERHOOK_ON_CREATE`/`PLAYERHOOK_ON_DELETE`, also OFF), so cluster-GUID reuse is no longer a dependency. F-1 is closed in Playerbots PR #21 (`c5b9d6c3`+ preflight; an ordinary-grouping gap, not social). F-4 is classification only. Information #10 is resolved by the owner (verified RandomBots only; Altbots never changed); this branch wires no floor. Evidence: source/native/contract/mutation only; not built into a server, not tested in game.
- **Tests:**
  - native policy tests (GCC/Clang, C++17/20, with and without NDEBUG);
  - source contracts;
  - local mutation checks;
  - a local Core25 header syntax check.

  Hosted CI is milestone-only. No Worldserver link or gameplay test.
- **Live status/approval/rollback:** NOT MERGED, NOT DEPLOYED, OFF by default; owner approval required. Rollback: keep the option `0`, or close the DRAFT; no host, DB, config or client was touched.


## Dynamic Aqual Quintessence — Molten Core (development, not deployed)

| Field | Record |
| --- | --- |
| Owner / decision | CosmicCuddle; 5 December 2026 request, shared workload [#52](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/52#issuecomment-7441911557). |
| Intended behavior | Seven logical uses across real raid participants, headless Playerbots excluded, own item required, no item stacking bypass, no allocation reset on removal/rejoin; successful distinct rune douses only. |
| Owning component | IP `src/vanillaScripts/instance_molten_core.cpp` and `AqualQuintessencePolicy.h`; config distribution file; one world spell-script binding SQL update; existing instance data extension. |
| Source / status | [Draft #196](https://github.com/CosmicCuddle/mod-individual-progression/pull/196); native draft through 22317992061898ae655868d34a9b6266442ce0bf; baseline fa8609ba; not compiled or deployed. |
| Dependencies | Core c748fe78 SpellScript Open Lock effect and native save extensions; player headless session flag; existing seven physical item charges remain untouched. |
| Known risks / decisions | Fixed roster at first successful douse, observing connected real group members at entry/boss completion/use; unknown offline participants and later entrants not fully resolved. Shared Aqual/Eternal pool and ascending GUID ordering are draft choices; no new late-join allocation. Legacy progressed saves retain old behavior. Existing async instance save does not establish crash durability. Native DBC/effect and active IP instance binding must be verified. |
| Tests | Prior reported 22,580 standalone policy checks; 12 source anchor checks on initial native draft. Native compile, actual spell use, bot detection, restart, lockout reset, config toggle and Majordomo gameplay pending. |
| Rollback | Default OFF; enable on a fresh lockout only after acceptance. Disable during stopped-server config update. No physical charge changes, new tables or production SQL applied. If reverting code, preserve instance backups and remove only the new spell binding; do not remove other bindings. |

## Character Services alt progression — receipt reconciliation (2026-12-16)

| Field | Record |
|---|---|
| Intended behaviour | Preserve existing per-character expansion receipt and safely audit before new alt progression services. |
| Owning component | IP; pure `IndividualProgressionPaidPurchaseState.h`, `tools/ip_paid_receipt_*`, receipt test sources. |
| Source / status | Exact historical IP #184 head 51f3deaf992586a6b92d481abcf37421d9e84cb3, copied to isolated branch from current master b7d1eaf2260b05266b29f7c30e2c5f87e87821d0. No runtime call sites; no deployed changes. |
| Dependencies | Existing eight-slot receipt policy unchanged; actual Core settings/persistence ordering, installed configuration and DB audit must be verified. |
| Risks | Multiple-worker save ordering, stale login, ambiguous commit, commissioning and legacy dispositions remain unresolved. See [reconciliation report](ALT_PROGRESSION_PAID_RECEIPT_RECONCILIATION_2026-12-16.md). No DBC changes. |
| Tests | Imported test sources only; not compiled/run on current branch. No native compilation authorized. |
| Rollback | Before merge, abandon isolated branch; no SQL updates or migrations applied; preserve #184 and all existing data. |

## Character Services alt progression — travel and tariff policy (2026-12-16)

| Field | Record |
|---|---|
| Intended behaviour | 50g per-character travel visibility for five approved entries only, verified reference raw6+; Vanilla next/complete tariff through raw7, +15% for >=2 steps, standalone 2500g/7500g expansion prices. |
| Owning component | IP pure `IndividualProgressionAltTravelPolicy.h` and `IndividualProgressionAltTariffPolicy.h`; deferred test sources. |
| Dependencies | Trusted IP reference and provenance, confirmed per-viewer receipt, checked native faction/visibility, quote/transaction contract. Core personal cap and quest reward parity pending. |
| Status | Isolated source only. No runtime callers, no schema/config/DBC changes; no tests compiled/run. See [integration checkpoint](ALT_PROGRESSION_TRAVEL_AND_XP_2026-12-16.md). |
| Risks / rollback | Do not reuse catch-up-only reference filter for travel; do not override shared scripts or learned taxi masks. Preserve confirmed reads when sales disabled. Abandon branch before merge; no live data affected. |

## Character Services alt progression — personal XP award cap (2026-12-16)

| Field | Record |
|---|---|
| Intended behaviour | Restrict each XP award to existing effective-stage 60/70 ceiling or configured bot ceiling; never raise global/trial max. |
| Owning components | IP IndividualProgressionPlayer.cpp and conf/individualProgression.conf.dist; matched [Core branch](https://github.com/CosmicCuddle/azerothcore-wotlk/tree/feature/alt-progression-personal-xp-cap-20261216) head f15ab98d7aec3290840680be441517baf75a6892. |
| Dependencies | COSMIC_PLAYER_XP_AWARD_CAP_API_VERSION >=1; optional IP adapter, IndividualProgression.PersonalXPAwardCap.Enable defaults OFF; old IP XP and quest compensation untouched. |
| Decisions/risks | Preserve existing excluded/bot/GM/race stage semantics. Reduced path discards overflow at cap, breaks veto/zero threshold; review XP log/rest/RaF consumption and quest gold/pet parity before enabling. No global cap change, no direct GiveLevel policy change. Old Core builds omit optional adapter. |
| Evidence | Eight read-back source checks passed; no compilation or executable gameplay tests. I07 remains mandatory. |
| Rollback | Keep flag OFF, preserve all confirmed entitlements and levels; abandon isolated branches or revert matched builds after approved release. No SQL/DBC changes. |

## Character Services alt progression — common purchase contract (2026-12-16)

| Field | Record |
|---|---|
| Intended behaviour | Server-generated versioned quote; revalidate eligibility and exact copper; one outstanding operation per character across all new services; only reconciled complete commit reports success. |
| Owning component | IP `IndividualProgressionAltPurchaseContract.h` and `tests/alt_purchase_contract.cpp`; pure contract with no runtime call sites. |
| Dependencies | Authoritative eligibility, provenance, session/reference versions; ordered persistence and admission fence; durable operation record, immutable purchase history, existing eight-slot expansion receipt. |
| Risks | Boolean proof fields are obligations of a future persistence adapter, not evidence. Do not manufacture proof from an async callback or raw quest marker. Process-local state does not survive restart; durable recovery mandatory. No terminal slot recycling implemented. |
| Tests | Deferred cases for stale quote, insufficient gold, duplicate, partial effects, wrong owner, unknown result, verified commit/no-effect, and no expansion raw-stage grant. Not compiled/run. |
| Rollback | No money, quest, settings, schema, DBC or live config writes; abandon isolated code before merge. |

## Character Services alt progression — purchase readback and schema candidate (2026-12-16)

| Field | Record |
|---|---|
| Intended behaviour | Exact purchase-owned effect comparison before acknowledgement; durable unresolved-operation slot and immutable evidence. |
| Owning component | IP IndividualProgressionAltPurchaseReadback.h, tests/alt_purchase_readback.cpp and disposable tests/db_harness/alt_purchase_schema_candidate.sql. |
| Dependencies | Core ordered admission/writer fence, exact write-log, authoritative provenance, canonical expansion receipt, quest and memory reconciliation. |
| Risks / status | No actual DB adapter or runtime calls; SaveToDB early return and dirty-list consumption verified on checkout. Schema is provisional, non-updater and unexecuted. No native tests. See [persistence checkpoint](ALT_PROGRESSION_PURCHASE_PERSISTENCE_2026-12-16.md). |
| Rollback | No live changes; abandon isolated branch, retain previous branches and actual records. |

## Character Services alt progression — disposable transaction harness (2026-12-16)

| Field | Record |
|---|---|
| Intended behaviour | Test real Core DB transaction assembly for exact paid effects, stale preimage refusal, rollback and lost acknowledgement. |
| Owning component | IP tests/db_harness/alt_purchase_transaction_builder.h, alt_purchase_transaction_harness.cpp, alt_purchase_assertions.sql, alt_purchase_fixtures.sql, recovered #184 keyed prototype. |
| Dependencies | Fresh disposable MySQL8 with enforced CHECK, source-matched Core DB libraries, proposed six-table schema and seeded fixtures. Historical prototype not a production writer fence. |
| Status | Source-only, no compile/DB execution; 8/8 historical blobs identical. Four new integration cases written, not passed. See [checkpoint](ALT_PROGRESSION_TRANSACTION_HARNESS_2026-12-16.md). |
| Risks / rollback | No live writer/admission/memory coverage, no actual resolution/slot release. Never run on owner DB or backup. No auto-updater SQL; abandon isolated branch if rejected. |

## Character Services alt progression — durable lease fixture (2026-12-16)

| Field | Record |
|---|---|
| Intended behaviour | Durable unique session epoch, exact owner claim/retirement, immutable purchase reservation tied to lease; no repeat or reconnect while unresolved. |
| Owning component | IP tests/db_harness/alt_session_lease_*.sql/.h/.cpp and alt_session_purchase_reservation.h. |
| Dependencies | Disposable MySQL8 enforced CHECK, real Core DB API, existing fixture schemas, verified eligibility, future writer/admission fence. |
| Status / risks | Unexecuted test source, no production callers; active-slot recovery and exact effect/lease binding outstanding. Core retry/BEGIN/COMMIT check review documented. |
| Rollback | No live state; abandon isolated fixture. Never apply to owner DB. See [checkpoint](ALT_PROGRESSION_DURABLE_LEASE_FIXTURE_2026-12-16.md). |

## Character Services alt progression — leased effect and resolution fixture (2026-12-16)

| Field | Record |
|---|---|
| Intended behaviour | One lease revision serializes exact purchase effect, journal and resolution; stale effects cannot charge after verified no-effect recovery. |
| Owning component | IP tests/db_harness/alt_leased_*; previous lease, reservation and purchase-effect candidates. |
| Dependencies | Disposable MySQL8, real Core DB API, exclusive fixture writers, candidate schemas and fixture data. |
| Status / risks | Source only, four scenarios written not executed; simulated memory proof, no production lease/writer/transaction integration. See [checkpoint](ALT_PROGRESSION_LEASED_PURCHASE_LIFECYCLE_2026-12-16.md). |
| Rollback | Isolated test source; no live state. Never apply fixture to owner DB. |

## Character Services alt progression — durable restart readback (2026-12-16)

| Field | Record |
|---|---|
| Intended behaviour | Retain exact reservation fence and reconstruct pending operation after process exit; no repeated charge or implicit clearance. |
| Owning component | IP tests/db_harness/alt_leased_restart_* and immutable harness_alt_reserved_fence; existing lease/lifecycle harnesses. |
| Dependencies | Matched Core checked transaction branch b5eb7d8a, disposable MySQL8 schemas, exclusive fixture ownership. |
| Status / risks | Source only, no native execution; simulated memory proof, no production takeover, actual crash or writer coverage. See [checkpoint](ALT_PROGRESSION_RESTART_READBACK_2026-12-16.md). |
| Rollback | Isolated fixture only, no deployed changes. |

## Character Services alt progression — interrupted recovery fixture (2026-12-16)

| Field | Record |
|---|---|
| Intended behaviour | Recover exact resolved operation and retired lease after interruption; never infer success from absent pending row or replay payment. |
| Owning component | IP tests/db_harness/alt_resolved_restart_readback.h, shared decoder and restart harness. |
| Dependencies | Checked Core transaction API, disposable lease/effect schema, exclusive harness owner. |
| Status / risks | Source only; no production takeover or live memory proof, no native tests. See [checkpoint](ALT_PROGRESSION_INTERRUPTED_RECOVERY_2026-12-16.md). |
| Rollback | Isolated fixture, no live state. |


## Character Services alt progression — Part 05 runtime consumers and tariff validation (2026-12-17)

| Field | Record |
|---|---|
| Intended behaviour | Normal-human milestone evidence only; exact settled 50g travel entitlement unphases five approved flight masters for the purchaser; TBC/Wrath settlement delivery is one-shot, checks live postimage and never charges again; runtime eligibility enforces 2500g/7500g in new mode. |
| Owning component | IP IndividualProgression.cpp, IndividualProgressionPlayer.cpp, IndividualProgressionAwareness.cpp, IndividualProgressionExpansion.cpp/.h, IndividualProgressionExpansionPurchasePreparation.h; alt_purchase_contract.cpp regression cases. |
| Source | f8811d0b, 044a461b, 8a7f2c32 on feature/alt-progression-reconcile-20261216. |
| Dependencies | Matching Core managed attachment, canonical receipt and ordered purchase coordinator; candidate disposable MySQL schema; exact taxi node and faction checks; default-OFF feature flags. |
| Status | Development source only; latest revisions untested. No normal admission/purchase caller; verified earned/legacy provenance, all conflicting writers, final save/recovery, travel immediate settlement and acceptance outstanding. |
| Rollback | No live changes. Preserve current stable and candidate branch; do not enable or apply candidate schema to live DB. Retain existing normal progression and all identity services. |
