# Durable restart readback and checked transaction binding — 2026-12-16

Owner CosmicCuddle; Coordination #61. Disposable-only source development. No native compile or SQL execution approved.

## Matched Core interface
Core feature/alt-progression-keyed-ordering-20261216 head b5eb7d8a7fbae3427e4868fe829e6505752c0a12 exposes AsyncCommitTransactionOnce. The session lease and leased purchase lifecycle harnesses now call that API for every submitted transaction, including concurrency cases. The new restart harness uses the same interface. Source readback confirmed no legacy AsyncCommitTransaction calls in these three harnesses; historical prototypes remain unchanged. Core bool acknowledgement is not a durable purchase proof.

## Immutable reservation fence
Previous fixture stored only mutable active revision before an effect. Add harness_alt_reserved_fence to the disposable lease schema: operation, buyer/account, lease epoch, original reserved revision, claim token. Reserve inserts it atomically with the immutable quote and active slot. Apply and ResolveFixture require exact matching reservation fence. Guard revision headroom; stale effect test now uses a valid but incorrect revision. A restart no longer guesses the original reservation revision from current lease state. No updater SQL.

## Recovery source
alt_leased_restart_readback.h reconstructs the exact immutable quote, preimage, owner, original revision and purchase epoch from joined operation/active/fence/epoch/character rows. Reject missing, duplicate, NULL, inconsistent or invalid records. ObservePending compares the exact journal, lease, new provenance and postimage or absent journal + original preimage; ambiguous observations are Unknown. Finalization rechecks under compare-and-set lease transaction, not just the read result. No automatic reapplication of purchase, refund or local-state-based clearance.

alt_leased_restart_harness.cpp and alt_leased_restart_fixtures.sql define separate seed/recover invocations: one paid travel effect with acknowledgement ignored, one reserved but never submitted. Seed exits with both operations pending; recover reads only persistent records, refuses a wrong original revision, resolves exact effects or no effect, blocks delayed old write, retires old lease and admits fresh larger epoch. Fixture uses simulated memory proof and assumes prior exclusive harness process has exited. This is not an actual crash/network failure, cross-process production ownership proof, takeover, or player-state reconciliation. No tests compiled/run.

## Remaining blockers
Before native testing: review exact Core SQL error/connection cleanup and schema assumptions, arrange isolated build/test package (no live data). Actual network fault injection, ambiguous resolution/retirement acknowledgement, interrupted recovery after slot removal, safe restart takeover, actual Player mutation/reconciliation, session and all writer routing still missing. No production service enabled, no live database/config/DBC, stable merge or deployment. Preserve all existing branches and other workstreams.

Rollback: disposable files only; no live state changed.
