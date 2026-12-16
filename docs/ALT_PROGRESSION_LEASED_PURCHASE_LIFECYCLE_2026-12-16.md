# Leased purchase effects and resolution fixture — 2026-12-16

Owner CosmicCuddle. Coordination #61. Planner v3.9 shared purchase contract. Disposable-only source development; no native build or database execution authorized.

## Concrete integration
The preceding reservation fixture is connected to the real Core transaction API in alt_leased_purchase_lifecycle.h. A single active lease row acts as the fixture's serialization point, with monotonic revision and exact account, GUID, epoch and claim token. Apply increments the reserved revision with immediate ROW_COUNT=1 assertion, verifies immutable operation/preimage, uses the existing purchase effect builder (gold, canonical receipt or milestone/travel effect), validates exact newly purchased provenance, and appends an immutable effect journal row in the same transaction. Failure after journal insertion must roll everything back. This new fixture does not also use the historical keyed dispatcher: there must be one lock/ordering authority.

ResolveFixture uses a compare-and-set of the same lease revision to prevent an older delayed effect from applying. Commit requires exact effect journal and expected postimage; no-effect requires absent journal and exact original purchase-owned state. Incorrect outcome or inconsistent data leaves the unresolved slot. It records immutable resolution and deletes only the exact active slot in the same transaction, conditional on simulated owner-state recovery. A rejected operation's write_sequence represents the recovery revision, not a fabricated successful effect. All claims here are intended behavior, not executed results. Actual production proof requires current session/owner state and complete writer coverage.

## Deferred regression scenarios
- TBC purchase: 2,500g deducted, canonical receipt updated, raw stage7 unchanged; discard the acknowledgement and resolve from durable evidence (not actual network loss).
- Travel purchase: injected failure after effect journal; gold, receipt, entitlement and lease revision remain at preimage; verify no-effect and reject a late effect attempt.
- Complete Vanilla catch-up: 3,622g50s deducted, all seven exact new milestone/provenance records granted, no unrelated receipt changes.
- Travel race: concurrent effect and no-effect recovery contend for revision2; exactly one wins. Commit winner requires exact resolution; rejection winner prevents later effects. Check actual DB evidence separately from returned acknowledgement.
- Common checks: stale revision, wrong outcome, absent owner recovery, unresolved retirement, immutable resolution, late effect, final lease retirement.

New files: alt_leased_effect_schema.sql, alt_leased_purchase_lifecycle.h, alt_leased_purchase_fixtures.sql and alt_leased_purchase_lifecycle_harness.cpp, all tests/db_harness. Fresh disposable ip_paid_harness only; prior historical fixture/setup and candidate schemas required. No production updater. No compiled or executed tests.

## Limits and next gates
The fixture has no online Player or independent unkeyed writers, and uses caller-provided simulated memory proof. No production admission, lease takeover after restart, quote provenance authority, exact complete quest state, runtime writer routing or production slot release. Existing preimage comparisons cover purchase-owned fields, not full character state. Enforced CHECK/ROW_COUNT and actual transaction behavior must be tested in disposable MySQL. Existing Core checked transaction/retry gaps remain unresolved; never interpret a callback as proof. Next implement opt-in checked transaction execution and review safe rollback/quarantine and restart recovery before any live consumer. No SQL/config/DBC changes, stable merge or deployment. All REP and other custom work preserved.

Rollback: isolated test files only, no live state to revert.
