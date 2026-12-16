# Alt purchase transaction harness — checkpoint 2026-12-16

Owner CosmicCuddle. Coordination #61; planner v3.9 pp58,80–83. Isolated tests only; no native build or DB execution approved.

## Recovered historical evidence
Eight exact files from IP #184 head 51f3deaf992586a6b92d481abcf37421d9e84cb3 were preserved on the current reconciliation branch: keyed dispatcher prototype, keyed harness, original fixture setup, COMMIT-loss proxy, mutation tool, and three ordering design/audit documents. Git tree blob comparison: 8/8 identical. These are historical evidence and single-owner-thread, harness-only source, not a production Core queue. Historical runner scripts that drop a database and change global MySQL settings were deliberately not copied. Historical reported checks are not fresh tests.

## New executable-source harness candidate
- `tests/db_harness/alt_purchase_assertions.sql`: disposable transaction assertion table with enforced CHECK (MySQL 8.0.16+).
- `alt_purchase_transaction_builder.h`: real Core CharacterDatabaseTransaction and CHAR_UDP_CHAR_MONEY / CHAR_REP_CHAR_SETTINGS statements, strict purchase fixture reservation/preimage assertion, exact stage insert and per-stage purchased provenance, independent travel row or canonical expansion receipt, postimage assertion and optional injected failure. No generic quest rewards, no live Player calls, no raw8/14 grants. Uses numeric and hex interpolation only. Historical keyed prototype provides its own marker/log/journal in the same transaction.
- `alt_purchase_fixtures.sql`: four synthetic operations in fresh disposable schema. No deletion/reset, non-force client required; never run on live or copied owner data.
- `alt_purchase_transaction_harness.cpp`: rejects non-local/non-harness connection strings, requires fixture marker, runs four scenarios using real Core DB API with 2 workers. Checks exact intended effects or unchanged preimage, exact linked journal/log, assertion rollback and active slot retention.

Cases (expected, not executed): 0->7 bundle 36,225,000c, 7 marker/provenance inserts, gold 3,775,000c from 40,000,000c; injected tail failure rolls everything back; changed money before submission refuses operation and preserves actual newer value; simulated lost acknowledgement for TBC raw7 25,000,000c reconciles committed journal and exact receipt, raw stage unchanged. No final resolution or release of active slot: real session and memory proof still absent. No new SQL updater.

## Remaining gates
No production adapter yet. The test transaction assumes exclusive disposable writer ownership and pre-seeded reservation; does not demonstrate actual online player/session fencing, reference validation, active quest semantics beyond fixture, provenance source, ordinary/multi-key writer coverage, restart resolution, or safe in-memory application. Need dedicated real Core writer/admission design, avoid blind port. Add additional cases for travel, Wrath, partial proof, duplicate, actual lost network COMMIT, restart and later saves. Review CHECK enforcement and historical prototype API with exact Core. Never compile until approved; never connect to live DB. No changes to stable branches, REP workstream, DBC or installed configuration.
