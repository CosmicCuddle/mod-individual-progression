-- DISPOSABLE HARNESS SCHEMA CANDIDATE ONLY. Not an updater migration.
-- Do not execute on live acore_characters, a production backup or any
-- shared DB. No CREATE IF NOT EXISTS: schema collisions must fail.
-- Source: planner v3.9 p81; names/widths are provisional.
-- The Core ordering lease and exact write-log must be supplied separately.

CREATE TABLE ip_alt_reference (
    buyer_guid INT UNSIGNED PRIMARY KEY,
    mode TINYINT UNSIGNED NOT NULL,
    reference_guid INT UNSIGNED NULL,
    revision BIGINT UNSIGNED NOT NULL,
    CHECK (mode IN (0,1,2)),
    CHECK (revision > 0),
    CHECK ((mode = 1 AND reference_guid IS NOT NULL AND reference_guid <> 0 AND reference_guid <> buyer_guid)
        OR (mode IN (0,2) AND reference_guid IS NULL))
) ENGINE=InnoDB;

-- Immutable quote and pre-image for an operation. No expansion access bit
-- is stored here; the existing ip_paid_expansion row remains authoritative.
CREATE TABLE ip_alt_operation (
    operation_id BIGINT UNSIGNED PRIMARY KEY,
    buyer_guid INT UNSIGNED NOT NULL,
    buyer_account INT UNSIGNED NOT NULL,
    session_epoch BIGINT UNSIGNED NOT NULL,
    service TINYINT UNSIGNED NOT NULL,
    start_stage TINYINT UNSIGNED NOT NULL,
    target_stage TINYINT UNSIGNED NOT NULL,
    ceiling_stage TINYINT UNSIGNED NOT NULL,
    reference_guid INT UNSIGNED NOT NULL,
    reference_revision BIGINT UNSIGNED NOT NULL,
    state_revision BIGINT UNSIGNED NOT NULL,
    policy_revision BIGINT UNSIGNED NOT NULL,
    charge_copper INT UNSIGNED NOT NULL,
    before_money INT UNSIGNED NOT NULL,
    before_rewarded_mask INT UNSIGNED NOT NULL,
    before_purchased_mask INT UNSIGNED NOT NULL,
    before_travel_operation BIGINT UNSIGNED NOT NULL,
    before_expansion_raw VARBINARY(128) NULL,
    purchase_epoch INT UNSIGNED NOT NULL,
    UNIQUE KEY operation_owner (buyer_guid, operation_id),
    CHECK (operation_id > 0 AND buyer_guid > 0 AND buyer_account > 0 AND session_epoch > 0),
    CHECK (service BETWEEN 0 AND 4),
    CHECK (start_stage <= 18 AND target_stage <= 18 AND ceiling_stage <= 18),
    CHECK (charge_copper > 0 AND before_money >= charge_copper),
    CHECK (before_rewarded_mask <= 262143 AND before_purchased_mask <= 262143),
    CHECK ((before_purchased_mask & before_rewarded_mask) = before_purchased_mask),
    CHECK (state_revision > 0 AND policy_revision > 0 AND purchase_epoch > 0)
) ENGINE=InnoDB;

-- One unresolved operation per character across all services. No
-- auto-expiry. Slot deletion requires verified resolution + memory recovery.
CREATE TABLE ip_alt_active_operation (
    buyer_guid INT UNSIGNED PRIMARY KEY,
    operation_id BIGINT UNSIGNED NOT NULL UNIQUE,
    CONSTRAINT ip_alt_active_owner FOREIGN KEY (buyer_guid,operation_id)
        REFERENCES ip_alt_operation(buyer_guid,operation_id)
) ENGINE=InnoDB;

-- Exact Core write identity is required. Outcome is written only after
-- proof; this row is a reconciliation record, not an entitlement.
CREATE TABLE ip_alt_resolution (
    operation_id BIGINT UNSIGNED PRIMARY KEY,
    buyer_guid INT UNSIGNED NOT NULL,
    outcome TINYINT UNSIGNED NOT NULL,
    write_sequence BIGINT UNSIGNED NOT NULL,
    write_fence BIGINT UNSIGNED NOT NULL,
    write_token VARBINARY(64) NOT NULL,
    CONSTRAINT ip_alt_resolution_owner FOREIGN KEY (buyer_guid,operation_id)
        REFERENCES ip_alt_operation(buyer_guid,operation_id),
    CHECK (outcome IN (1,2)),
    CHECK (write_fence > 0 AND OCTET_LENGTH(write_token) > 0)
) ENGINE=InnoDB;

CREATE TABLE ip_alt_travel (
    buyer_guid INT UNSIGNED PRIMARY KEY,
    operation_id BIGINT UNSIGNED NOT NULL UNIQUE,
    version INT UNSIGNED NOT NULL,
    CONSTRAINT ip_alt_travel_owner FOREIGN KEY (buyer_guid,operation_id)
        REFERENCES ip_alt_operation(buyer_guid,operation_id),
    CHECK (version = 1)
) ENGINE=InnoDB;

-- Separate provenance evidence. Natural and audited legacy evidence
-- require their own reviewed authoritative writer; no backfill from raw
-- rewarded markers alone. Purchased evidence binds the exact operation.
-- No FK to characters: retain history through lifecycle review; do not
-- silently transfer ownership or make deleted GUIDs eligible.
CREATE TABLE ip_alt_purchased_milestone (
    buyer_guid INT UNSIGNED NOT NULL,
    stage TINYINT UNSIGNED NOT NULL,
    operation_id BIGINT UNSIGNED NOT NULL,
    PRIMARY KEY (buyer_guid,stage),
    CONSTRAINT ip_alt_milestone_owner FOREIGN KEY (buyer_guid,operation_id)
        REFERENCES ip_alt_operation(buyer_guid,operation_id),
    CHECK (stage BETWEEN 1 AND 7)
) ENGINE=InnoDB;

-- Explicit owner-approved legacy baseline. No automatic population.
-- This is NOT current IP progression or a purchase entitlement.
-- ceiling is independently reviewed reference eligibility; earned_final_mask
-- is separate proof of actual final boss completion (1=Vanilla, 2=TBC).
-- Reference approval alone never implies either earned final milestone.
CREATE TABLE ip_alt_legacy_authorization (
    character_guid INT UNSIGNED PRIMARY KEY,
    account_id INT UNSIGNED NOT NULL,
    ceiling TINYINT UNSIGNED NOT NULL,
    earned_final_mask TINYINT UNSIGNED NOT NULL DEFAULT 0,
    audit_reference VARBINARY(128) NOT NULL,
    revision BIGINT UNSIGNED NOT NULL,
    approved_at BIGINT UNSIGNED NOT NULL,
    revoked TINYINT UNSIGNED NOT NULL DEFAULT 0,
    CHECK (character_guid > 0 AND account_id > 0),
    CHECK (ceiling BETWEEN 1 AND 18 AND earned_final_mask BETWEEN 0 AND 3),
    CHECK ((earned_final_mask & 1) = 0 OR ceiling >= 7),
    CHECK ((earned_final_mask & 2) = 0 OR ceiling >= 13),
    CHECK (OCTET_LENGTH(audit_reference) BETWEEN 1 AND 128),
    CHECK (revision > 0 AND approved_at > 0 AND revoked IN (0,1))
) ENGINE=InnoDB;

-- Fresh observed events saved with the normal character transaction.
-- Diagnostic evidence ONLY: do not use these rows as earned authority until
-- event origin, GM intervention and lifecycle verification are reviewed.
-- No import from existing hidden markers or v1 observation settings.
CREATE TABLE ip_alt_event_observation (
    character_guid INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    stage TINYINT UNSIGNED NOT NULL,
    event_kind TINYINT UNSIGNED NOT NULL,
    event_id INT UNSIGNED NOT NULL,
    observed_at BIGINT UNSIGNED NOT NULL,
    PRIMARY KEY (character_guid,account_id,stage,event_kind,event_id),
    CHECK (character_guid>0 AND account_id>0 AND stage BETWEEN 1 AND 18),
    CHECK (event_kind IN (0,1) AND event_id>0 AND observed_at>0)
) ENGINE=InnoDB;
