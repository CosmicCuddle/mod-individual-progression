# REP Balance & Gates — native policy draft

Owner: CosmicCuddle. Scope: isolated development only. Requires exact Core #301 API.
No registration or loader change: no gameplay activation. No native compilation authorised.

The policy distinguishes Block from Review. Review is not an approved live denial.
Resolve every affected source and special faction before registration. Keep the
mandatory gates independent of the two temporary balance settings. Trial values
can be supplied explicitly for tests or read together through the configured adapter.
The native adapter reads effective recipient access, caps by server progression
limit, and binds supplied proof to the original context, recipient and reward leg.
A resolver must produce evidence; no production evidence rows have been certified.
The Core primary veto already prevents all derived effects from a denied positive
primary; verify absolute and cap-only cases in native tests. Preserve independent
losses and legitimate rivalries. Existing account-sharing and administrative
provenance and command feedback require review; no permission change.

Required tests before registration:
- all 41 expansion faction IDs; boundaries 7/8, 9/10, 11/12, 12/13, 14/15, 15/16;
- early own-city exact race, source, authorization, and prerequisites;
- cap, paid entitlement, out-of-world bot factory, recipient versus group access;
- 75% direct city quests/kills, 50% eligible grey Vanilla city quests (not stacked);
- zero positive city spillover, explicit non-city/umbrella review;
- both negative rivalry pairs, denied positive primary, independent losses;
- absolute assignments compare against current standing, do not multiply targets;
- mismatch of each proof field, unknown sources, missing spawn and duplicate rules;
- temporary options loading and removal, no IP-disabled changes;
- FAP and existing source/rank hooks, native compilation and gameplay after approval.

One-time character migration is separate and not implemented here.

## First native source resolver — direct instance kills

Requires Core #301 at 25790056bdc45e70fcd9a049a3c0a8319ffeaf82 or a later explicitly compatible revision, with creature InstanceId. The resolver covers only four owner-approved instance routes (534/990, 564/1012, 585/1077, 631/1156). It checks live spawn ID, exact base entry, original and destination faction, map, instance, difficulty mask, phase, positive team-appropriate reward slot, and existing Hyjal/BT attunements. Effective stage and cap remain independently evaluated by the policy. No wildcard or automatic proof for redirected, secondary, dynamic, multispawn, alternate difficulty-template, quest or spell sources. Missing evidence remains unresolved; the policy is still unregistered. The offline 954-spawn inventory is a review record, not a hard-coded allowlist or certification. Validate actual spawn/phase/instance semantics, safe cache read lifetime across reloads, and native reward routing before registration. No native compilation approved.

## Early own-city quest evidence pilot

Reviewed exact starting-chain quest IDs 8325, 8326, 8327 (Blood Elf/Silvermoon) and 9279, 9280 (Draenei/Exodar) against supplied quest template and addon rows. Native resolver checks direct quest context, exact live quest identity, zone/sort, race mask, level, first reputation reward slot/index, current completion and known chain predecessor, own starting area and race. Only the existing zero race-unlock-threshold configuration is covered by this pilot; nonzero thresholds and other creation exceptions require a separately verified authorization path. No assumption that all map 530 is eligible. Core PlayerQuest.cpp calls RewardReputation before clearing quest status; native scripted/automatic reward paths and actual quest-area behavior still need testing. Not a complete allowlist: cloth, class, later starting-zone, spell, mixed-map and other sources remain unresolved. Do not activate this partial policy. No new config options, registration or gameplay writes.

### Starter-chain objective fingerprint expansion

The pilot now contains 30 exact quest rows (16 Blood Elf, 14 Draenei) extracted from the supplied world snapshot, including six class-specific Solanian introductions. Checks match minimum level, required class mask, predecessor, all six item and four NPC/gameobject objective slots and counts. The recipient must meet the class and minimum level requirements. Completion and own-race/area checks remain. No broad zone or race permission, no change to quest completion. Corrected the source inventory: area 3521 is Zangarmarsh, not a Draenei starting zone (Core AreaDefines.h at 2579005). Thirteen Exodar candidates reclassified, 199 own-zone candidates remain. These 30 are draft candidates, not a complete live allowlist; actual objective acquisition, scripted reward routes, nonzero race-unlock thresholds and native validation remain outstanding. Cloth and repeatable donation rules remain separate. Do not activate partial evidence.

## Temporary trial configuration

Exactly two approved options are now present in the isolated distribution template and existing IP LoadConfig path: IndividualProgression.Reputation.Balance.Enabled (default 1) and IndividualProgression.Reputation.CityQuestRate (default 0.75). The configured adapter reads a mutex-protected pair snapshot; invalid/non-finite rates outside [0,1] use 0.75 with a warning. Disabling trial balancing returns ordinary positive city quest/kill rates to native values; gates and city spillover policy remain independent. Fixed 0.50 grey eligible Vanilla and 0.75 city-kill rates apply when trial balancing is enabled, never as independently tunable options. No actual server config edited. The loader registration file is unchanged, configured reward entry point has no runtime callers yet. Remove both options and their loader/adapter state after owner acceptance; retest final fixed policy. No native build or activation approved.

## Cloth donation evidence

The supplied world snapshot contains 50 method-0, level-60 city donation quests: four one-time donations plus one repeatable runecloth donation per city. Ten exact city records bind IDs, reward indices and overrides, faction/race mask, map/zone, minimum level, predecessor and item objectives. Original-eight donations are classified as Vanilla-style city rewards; Silvermoon and Exodar are TBC sources, with own-race zero-unlock-threshold exception candidates only. Normal faction stage rules still apply. No cross-race early unlock. Native reward processing consumes required items before reputation and method-0 rewards need not be in COMPLETE status; do not require either at this point. This resolver does not grant quest access. Quest-giver identity, actual turn-in locations, original quest-era classification and scripted call paths require integrated review; no live allowlist activation. Existing modifiers/rounding retained; level-60 cloth quests are not grey at the current level-60 cap. No config or SQL/DBC changes.

## Scalable grey city quest provenance candidate

IP's existing Vanilla reputation restoration SQL (Git blob 98e0da725d27f7b169883ec315830d7fbfccb50c) contains 2946 unique per-quest override updates, of which 1704 contain a positive override (1895 positive slots before empty-faction cleanup). Generated a sorted exact source table and a read-only verification script. This is IP's documented restoration source, not independent historical quest-era proof or a claim that all 1704 award capital reputation. Native resolver is limited to direct grey rewards for the original eight capitals, actual live quest level 1–60, exact all-five override fingerprint (zero expected for empty faction slots), and one unambiguous positive slot for the destination. No map/ID-range guesses, no expansion city exception, no rate multiplication on absolute standing, no quest access changes. Ordinary non-grey city quests already use the normal trial rate. Live mismatches and lookup-only/unlisted grey sources remain unresolved, and later-era grey sources must be explicitly classified. Review source-era exceptions, including custom quests and any restoration SQL entries that are not truly Vanilla, before registration. No native build or activation. Source table verification script must pass on repository bytes before release.

## Spell effect and casting item provenance transport

Requires Core #301 at ce1de941dcc86bf561b673c088cbd750a4c09732 or later compatible revision. The native spell context now retains zero-based effect index (255 means absent), casting item entry if present, and whether immediate and original caster both equal recipient. Proof matching includes all three fields. These are identity facts, not evidence that the item was legitimately acquired or the source meets progression, and no spell allowlist or new reward policy has been activated. Audit all original and SQL spell definitions, item acquisition routes, triggered/script casts, actual effect and cast-item lifetime semantics before permitting restricted positive spell rewards. Native spell amount and negative effect handling unchanged. No native compile approved.
