# Consolidated test-only drafts and transition proposal for obsolete assertions

**Status:** DRAFT, test-only and docs-only. Do not merge or deploy. This is not native, gameplay or release evidence.

**Request:** CS01, [Coordination #80 7651324465](https://github.com/CosmicCuddle/Naxxramas-Server-Coordination/issues/80#issuecomment-7651324465).

## What this branch is

- **Base:** the exact head of #199, `22be15423509413eaecabd58891c9d22fd0613f9`. That head is #197 `17e81f27` plus #199's test and docs commits.
- **Then:** #200 `e8598fb5` and #201 `cbb17902`, cherry-picked with `-x`. Their files are byte-identical to the originals.

**File collisions:** none.
- #199 changes the Molten Core runtime, its conf, `docs/AQUAL_QUINTESSENCE_CHARGES.md`, `tests/aqual/*` and `tests/test_aqual_save_state.py`.
- #200 adds only `tests/ip_login_group_behaviour_harness.cpp` and `tests/test_ip_login_group_behaviour.py`.
- #201 adds only `tests/ip_paid_expansion_behaviour_harness.cpp`, `tests/test_ip_paid_expansion_behaviour.py` and `docs/IP_PAID_EXPANSION_BEHAVIOUR_TESTS.md`.
- No two drafts touch the same path.
- At source level, #197 changes only Molten Core files, and none of them are extracted by the #200 or #201 harnesses.

**What is preserved:**
- `git diff 22be1542 HEAD -- src conf data .github` is empty, so #197's runtime is unchanged.
- #199's files are unchanged.
- The three original drafts (#199, #200 and #201) are left open and untouched.

## Standalone regressions on the combined source (actual)

### Passing

| Suite | Builds | Result |
| --- | --- | --- |
| `test_ip_paid_expansion_behaviour.py` (#201) | GCC 13.3 / Clang 18 × C++17 / C++20 | OK: 565,746 checks per build, 0 failures |
| `test_ip_login_group_behaviour.py` (#200) | 2 compilers × 2 standards × 3 build modes | OK: 0 failures |
| `test_aqual_save_state.py` (#199) | as defined by the test | OK |
| `tests/aqual/test_aqual.cpp` | 8 builds | 5,645 checks each, pass |
| `tests/aqual/test_physical_charge.cpp` | 8 builds | 3,716 checks each, pass |
| `tests/aqual/test_save_size.cpp` | 8 builds | 15,718 checks each, pass; maximum encoded instance length 247 bytes |
| `tests/aqual/test_eternal_exemption.cpp` | 8 builds | 1,542,409 checks each, pass |
| `expansion_purchase_policy.cpp` | GCC / Clang × C++17 / C++20 | 364/364 |
| `group_expansion_policy.cpp` | GCC / Clang × C++17 / C++20 | 3,681/3,681 |
| `receipt_ledger_policy.cpp` | GCC / Clang × C++17 / C++20 | 55 |
| `paid_receipt_full_slot_model.cpp` | GCC / Clang × C++17 / C++20 | 28/28 |
| `check_group_expansion_source.py` | — | PASS |
| `check_hunter_autocast_source.py` | — | PASS (needs `origin/develop/cosmic-ip` fetched) |

**Aqual C++ builds:** `-O1 -Wall -Wextra -Werror -pedantic`. GCC also ran with UBSan no-recover. Clang ran without UBSan, because this container's Clang has no UBSan runtime library.

### The whole Python suite

All 70 `tests/test_*.py` files were run one at a time with `unittest`. The same run was made on IP master `b7d1eaf2` and on #197 `17e81f27`.

| Tree | Files | Passing | Failing |
| --- | --- | --- | --- |
| IP master `b7d1eaf2` | 67 | 31 | 36 |
| #197 `17e81f27` | 67 | 31 | 36 |
| This head | 70 | 34 | 36 |

- **On this head:** the 34 passing files are the same 31 plus #199's save-state test and the two new behaviour suites.
- **Failing files:** the same 36 files fail on all three trees, with identical failure and error counts. The consolidation adds no failure and hides none.
- **Nothing is waived:** no test is skipped, deleted, marked as an expected failure or edited.

## The 36 failing files, classified (60 failing test ids)

Each failure was classified from its own assertion and message, not from its file name.

| Class | Ids | Files | Meaning |
| --- | --- | --- | --- |
| Review-history pin | 43 | 29 | A frozen changed-path list, a byte-identical file or body, or a blob pin against a reviewed parent. The pin records what was reviewed then. Later reviewed work moved `HEAD` past it. |
| Development-stage pin | 5 | 4 | Asserts that a prototype is still unwired or absent, or that an exact hook set exists. Later reviewed integration wired it in. |
| Behaviour by text, replaced by #200 | 2 | 2 | F19 `:121` level write; C3/F14 `:58` anchor |
| Behaviour by text, replaced by #201 | 2 | 1 | Paid forced update; paid Player.cpp reads |
| Behaviour by text, partly covered by #200 | 1 | 1 | F14 identity capture: the OR-ed reasons grew from 4 to 5 when `f14RandomBotSocialIsolation` was added |
| Wiring check by text, not covered | 1 | 1 | The departure bridge: the `OnPlayerLogout` body no longer has exactly one `BeforeDeparture(player);` in the extracted range. Cause not resolved here. |
| Behaviour test, stale stand-in | 4 | 1 | `test_ip_f14_optin_publication_login_predicate.py`: its stand-in `struct IP` lacks `f14RandomBotSocialIsolation`, so a real old-red/new-green behaviour test no longer compiles |
| Needs pinned Core checkout | 2 | 2 | `F14_PINNED_CORE_ROOT` / `F14_PINNED_MAP_PHASE_CORE_ROOT` were not supplied. These tests refuse to skip, as they were designed to. They were not run here. |

**14 modules abort at import:** 12 frozen path-scope modules, `test_f14_prelogout_epoch_source.py` and the departure bridge. When a module aborts, **none of its tests run**, including any behaviour checks inside it. Those checks are currently invisible, not passing.

### Per id

| File | Test | Class |
| --- | --- | --- |
| `test_f14_combat_script_name_collision_source.py` | `(module aborts at import)` | Review-history pin |
| `test_f14_combat_session_release_source.py` | `(module aborts at import)` | Review-history pin |
| `test_f14_combat_slot_release_source.py` | `(module aborts at import)` | Review-history pin |
| `test_f14_current_combat_ownership_source.py` | `(module aborts at import)` | Review-history pin |
| `test_f14_current_pair_rights_risk_source.py` | `(module aborts at import)` | Review-history pin |
| `test_f14_current_pass_identity_source.py` | `(module aborts at import)` | Review-history pin |
| `test_f14_current_rights_refresh_source.py` | `(module aborts at import)` | Review-history pin |
| `test_f14_departure_storage_bridge_source.py` | `(module aborts at import)` | Wiring check by text: not covered |
| `test_f14_pass_end_invalid_cleanup_source.py` | `(module aborts at import)` | Review-history pin |
| `test_f14_prelogout_epoch_source.py` | `(module aborts at import)` | Review-history pin |
| `test_f14_rights_refresh_performance_source.py` | `(module aborts at import)` | Review-history pin |
| `test_f14_session_disconnect_observer_source.py` | `(module aborts at import)` | Review-history pin |
| `test_f14_session_rebind_observer_source.py` | `(module aborts at import)` | Review-history pin |
| `test_f14_social_isolation_source.py` | `test_every_other_parent_file_is_byte_identical` | Review-history pin |
| `test_f14_social_isolation_source.py` | `test_player_cpp_one_or_reason` | Review-history pin |
| `test_f14_token_bound_initial_out_observer_source.py` | `(module aborts at import)` | Review-history pin |
| `test_ip142_e1_pure_composition_source.py` | `test_exact_six_paths_and_register_append_only` | Review-history pin |
| `test_ip142_e1_pure_composition_source.py` | `test_original_debt_header_preserved_and_snapshot_stays_readonly` | Review-history pin |
| `test_ip142_e1_pure_composition_source.py` | `test_unchanged_ip142_runtime_protocol_ledger_and_configs` | Review-history pin |
| `test_ip_combined_c3_f14_partial_login.py` | `(module aborts at import)` | Behaviour by text: replaced by #200 |
| `test_ip_f14_allmap_update_frame_observer_source.py` | `MapUpdateFrameObserver` | Needs pinned Core checkout |
| `test_ip_f14_combined_pure_protocol_source.py` | `test_child_adds_only_its_seven_reviewable_paths` | Review-history pin |
| `test_ip_f14_combined_pure_protocol_source.py` | `test_flags_off_and_no_full_ready_or_positive_core_listener` | Development-stage pin |
| `test_ip_f14_combined_pure_protocol_source.py` | `test_pure_protocol_unwired_and_absent_from_normal_build` | Development-stage pin |
| `test_ip_f14_core6_positive_rndbot_adapter_source.py` | `test_off_default_and_original_refresh_gate_unchanged` | Review-history pin |
| `test_ip_f14_core6_positive_rndbot_adapter_source.py` | `test_original_negative_class_and_player_cpp_byte_recoverable` | Review-history pin |
| `test_ip_f14_core_active_quest_veto_source.py` | `test_six_path_child_does_not_modify_gameplay_config_sql_or_old_guard` | Review-history pin |
| `test_ip_f14_core_group_aura_veto_source.py` | `test_exact_six_new_review_paths_no_core_module_runtime_edits` | Review-history pin |
| `test_ip_f14_core_quest_loot_veto_source.py` | `test_exact_additive_six_paths_parent_patches_immutable` | Review-history pin |
| `test_ip_f14_guid_send_attempt_evidence_source.py` | `test_exact_six_paths_and_original_protocol_immutable` | Review-history pin |
| `test_ip_f14_human_viewer_session_epoch_source.py` | `test_exact_seven_paths_preserve_core_paid_original_claude` | Review-history pin |
| `test_ip_f14_human_viewer_session_epoch_source.py` | `test_reversing_only_new_epoch_code_yields_exact_original_104_lifecycle` | Review-history pin |
| `test_ip_f14_lifecycle_source.py` | `test_registry_flag_alone_enables_positive_identity_capture` | Behaviour by text: partly covered by #200 |
| `test_ip_f14_map_worker_delayed_removal_phase_source.py` | `MapPhaseSourceAudit` | Needs pinned Core checkout |
| `test_ip_f14_optin_publication_login_predicate.py` | `test_actual_old_red_new_green_runtime_behavior (compiler='g++', std='c++17')` | Behaviour test, stale stand-in |
| `test_ip_f14_optin_publication_login_predicate.py` | `test_actual_old_red_new_green_runtime_behavior (compiler='g++', std='c++20')` | Behaviour test, stale stand-in |
| `test_ip_f14_optin_publication_login_predicate.py` | `test_actual_old_red_new_green_runtime_behavior (compiler='clang++', std='c++17')` | Behaviour test, stale stand-in |
| `test_ip_f14_optin_publication_login_predicate.py` | `test_actual_old_red_new_green_runtime_behavior (compiler='clang++', std='c++20')` | Behaviour test, stale stand-in |
| `test_ip_f14_preunlink_source_attribution.py` | `test_exact_six_paths_and_original_claude_preserved` | Review-history pin |
| `test_ip_f14_preunlink_source_attribution.py` | `test_previous_actual_ip_runtime_outside_new_observer_unchanged` | Review-history pin |
| `test_ip_f14_real_core_guid_observer_source.py` | `test_exact_core_hooks_but_no_positive_policies_or_ledger_mutations` | Development-stage pin |
| `test_ip_f14_real_core_guid_observer_source.py` | `test_five_paths_and_immutable_old_protocol_and_paid_source` | Review-history pin |
| `test_ip_f14_real_core_guid_observer_source.py` | `test_original_gameplay_source_byte_for_byte_after_unapplying_observer` | Review-history pin |
| `test_ip_f14_source_decision_creature_snapshot.py` | `test_exact_seven_paths_original_claude_ledger_and_paid_not_edited` | Review-history pin |
| `test_ip_f14_source_decision_creature_snapshot.py` | `test_original_105_lifecycle_reconstructs_byte_identical` | Review-history pin |
| `test_ip_f14_source_decision_creature_snapshot.py` | `test_real_core_positive_attribution_only_not_generic_link (expected='_sourceDecisionSnapshots.fetch_add(1, std::memory_order_relaxed)')` | Development-stage pin |
| `test_ip_f14_viewer_rights_gate_source.py` | `test_exact_six_path_child_and_immutable_integrated_runtime` | Review-history pin |
| `test_ip_f14_viewer_suppression_attribution.py` | `test_ip_runtime_remains_unwired` | Development-stage pin |
| `test_ip_f19_login_floor_source.py` | `test_f19_original_source_scope_and_reviewed_child_ownership` | Review-history pin |
| `test_ip_f19_login_floor_source.py` | `test_original_level_write_unchanged` | Behaviour by text: replaced by #200 |
| `test_ip_grim_20261104_source_preservation.py` | `test_no_extra_source_sql_or_conf_paths` | Review-history pin |
| `test_ip_grim_20261104_source_preservation.py` | `test_upstream_only_files_match_byte_for_byte (path='src/naxx40Scripts/custom_gameobjects_40.cpp')` | Review-history pin |
| `test_ip_grim_20261104_source_preservation.py` | `test_upstream_only_files_match_byte_for_byte (path='src/vanillaScripts/instance_onyxias_lair.cpp')` | Review-history pin |
| `test_ip_grim_20261104_source_preservation.py` | `test_custom_gm_command_bodies_exactly_preserved` | Review-history pin |
| `test_ip_paid_expansion_source.py` | `test_force_update_is_unchanged` | Behaviour by text: replaced by #201 |
| `test_ip_paid_expansion_source.py` | `test_only_documented_player_cpp_changes` | Behaviour by text: replaced by #201 |
| `test_ip_paid_expansion_source.py` | `test_no_sql_or_data_or_script_dir_change` | Review-history pin |
| `test_ip_paid_expansion_source.py` | `test_protected_files_unchanged (path='src/IndividualProgressionSpells.cpp')` | Review-history pin |
| `test_ip_paid_expansion_source.py` | `test_protected_files_unchanged (path='src/IndividualProgression_loader.cpp')` | Review-history pin |
| `test_ip_paid_expansion_source.py` | `test_protected_files_unchanged` | Review-history pin |

## Proposed transition (reviewable; nothing here is applied)

Ground rules for every step:
- No failing assertion is skipped, deleted, weakened or marked as an expected failure without a replacement that has been shown to catch the regression it guarded (old-red/new-green or mutation).
- Each step is its own test-only draft on the chosen head. It reports the before and after counts for the whole suite.
- CS01 decides each step. Review-history facts are kept, not erased.

**Step 1. Restore the silent behaviour test (proven in scratch, not applied).**
- In `test_ip_f14_optin_publication_login_predicate.py`, add one line to the stand-in: `bool f14RandomBotSocialIsolation = false;` in `struct IP`.
- In a throwaway worktree of this head, that alone made its 2 tests pass, including the old-red/new-green check.
- No assertion changes. It is held back only because CS01 asked that existing test files stay unchanged until review.

**Step 2. Retire the four text checks that have behaviour replacements, together with those replacements.**
- The four checks are the F19 `:121` write, the C3/F14 `:58` module, the paid forced update and the paid Player.cpp reads.
- In the same draft, add #200 and #201 to the workflows that ran the old checks.
- Then remove only those assertions. Do not remove their files' other tests.
- The mutation evidence for #200 (14 controls, 13 caught; the 14th is unreachable from those hooks) and for #201 (26 of 26 caught) is the justification.

**Step 3. Write behaviour tests before touching the partly covered or uncovered checks.**
- F14 identity capture: test that each of the five reasons alone captures identity, and that bot, race and headless stay AND-ed. Today #200 covers only the group-floor reason.
- The departure bridge: test that logout and before-logout both route a departure exactly once, before identity teardown.
- The GM `.ip` command bodies that `test_ip_grim_20261104_source_preservation.py` freezes byte-for-byte: test what the commands do.

**Step 4. Convert review-history pins so they stay true without blocking reviewed work.**
- Today a pin compares `HEAD` with a reviewed parent.
- Proposed: each pin asserts facts about the **reviewed commit itself**:
  - that commit is an ancestor of `HEAD`;
  - `git show <reviewed>:<path>` has the recorded blob;
  - the reviewed child changed exactly the recorded paths relative to its own parent.
- These are historical facts. They stay true and still catch a rewritten or force-pushed history.
- Put them in one provenance suite and workflow job, labelled as provenance, separate from the gameplay suite.
- When the owner chooses the release tuple, add a single tuple-freeze check: exact SHAs and blobs for the release. This replaces the per-feature `HEAD` freezes.

**Step 5. Development-stage pins.**
- For each "remains unwired" or "no positive listener" pin, CS01 confirms that the integration which wired it was reviewed.
- Then replace the pin with its gameplay meaning: the feature flag defaults to OFF in conf, and with it OFF the path has no effect, shown by a behaviour test.
- Until then, the pins stay failing.

**Step 6. Pinned-Core tests.**
- Run them only in CI or a disposable checkout, with the owner-chosen Core tuple supplied through their environment variables.
- They need the tuple decision. Do not run them against an arbitrary Core.

## Remaining gaps

- No native compile, Worldserver, DB, config or gameplay test. Every result here is standalone.
- The two pinned-Core tests were not run.
- The 14 aborting modules hide whatever behaviour checks they contain. Steps 3–4 must open them before anyone can say what they cover.
- Hosted CI on this head will fail the same 36 files where its workflows run them. This is expected, and must not be read as a pass or as a waiver.
- `GetAccountEffectiveProgression` (#201) is not covered. Neither are the sync paths for login epochs and actor publication (#200).
