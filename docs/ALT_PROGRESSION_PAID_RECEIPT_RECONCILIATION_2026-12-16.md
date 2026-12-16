# Character Services alt progression — paid receipt reconciliation, 16 December 2026

Owner: CosmicCuddle. Coordination #61; approved planner v3.9 and owner amendments (Chronomancer Vezrath; automatic highest eligible reference, optional manual alternative). Isolated branch; no native compilation, stable merge, production changes or feature enablement authorized.

## Source identity
- Current IP master: b7d1eaf2260b05266b29f7c30e2c5f87e87821d0
- Historical PR #184 head: 51f3deaf992586a6b92d481abcf37421d9e84cb3
- Common ancestor: 05ff032b625f6e8abb6b2b5be496bb8a3ee65c96
- Historical PR is 18 commits ahead / 37 behind current master.
- Expansion.cpp, ExpansionPolicy.h and ReceiptPolicy.h stable blobs are unchanged since the ancestor. Main IP cpp/h, conf and register changed on both branches. Stable-only player, raid and SQL changes must survive. No wholesale merge.

## This package
Seven files copied from exact #184 head: pure PaidPurchaseState header, three SELECT-only receipt audits, offline Python classifier, decoder CLI and audit test source. No call sites, no configuration changes, no schema migration. ReceiptPolicy.h unchanged (9ef84c779415e3884f05f2379da41498d125e21f). Audit output is private; use only one coherent backup/replica. Prior developer test claims are historical, not test results for this branch. Tests not compiled or run. Existing live services untouched. Rollback before any merge: abandon isolated branch, retain historical PR and data.

## Critical boundary
The imported purchase-state header is a historical pure component, not a complete persistence implementation. Its logout/reload comments describe API v2, not an approved ordering guarantee. Review #184 docs/CORE_PER_CHARACTER_WRITE_ORDERING_DESIGN_2026-11-15.md (revision 2 supersedes timer-only barrier). Multiple workers can cause a stale login snapshot or older write to overwrite a confirmed purchase. A callback is not proof of durable ordering. One-worker config is an interim mitigation only. Do not enable purchase, missing receipt commissioning or link this header into live purchase logic until source-matched review and safe reconciliation of pending/uncertain outcomes. Do not infer the approved global 80 cap or change any live cap.

Next: reconcile actual installed tuple, determine current Core save/holder/XP paths and ordering design, adapt only required IP API changes and preserve existing custom rules. Need owner disposition for commissioning and historical anomalies at release, actual running-session I01–I09, restore proof and separate production approval. Keep feature flags OFF. No native build initiated.
