-- CosmicCuddle: REVIEW CANDIDATE ONLY; fresh disposable synthetic MySQL 8.
-- DEV-00 #61 7876441987. Alternative to prior two-table candidate, NOT additive to it.
-- No live DDL, migration, backfill, seed rows, runtime writer or authority grant.
-- All mutations require reviewed typed CAS, protected transaction and exact readback.
CREATE TABLE ip_alt_trust_scope (
    scope_kind TINYINT UNSIGNED NOT NULL,
    scope_id INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    state TINYINT UNSIGNED NOT NULL,
    revision BIGINT UNSIGNED NOT NULL,
    natural_revision BIGINT UNSIGNED NOT NULL DEFAULT 0,
    allocation_domain BIGINT UNSIGNED NULL,
    audit_id VARBINARY(128) NOT NULL,
    reason VARBINARY(256) NOT NULL,
    changed_at BIGINT UNSIGNED NOT NULL,
    PRIMARY KEY (scope_kind,scope_id),
    UNIQUE KEY scope_owner (scope_kind,scope_id,account_id),
    CHECK ((scope_kind=0 AND scope_id=1 AND account_id=0 AND allocation_domain IS NOT NULL AND allocation_domain>0)
        OR (scope_kind=1 AND scope_id>0 AND account_id=scope_id AND allocation_domain IS NULL)
        OR (scope_kind=2 AND scope_id>0 AND account_id>0 AND allocation_domain IS NULL)),
    CHECK (scope_kind=2 OR natural_revision=0),
    CHECK (state IN (0,1) AND revision>0 AND changed_at>0),
    CHECK (OCTET_LENGTH(audit_id) BETWEEN 1 AND 128 AND OCTET_LENGTH(reason) BETWEEN 1 AND 256)
) ENGINE=InnoDB;

CREATE TABLE ip_alt_trust_generation (
    generation BIGINT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,
    character_guid INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    scope_kind TINYINT UNSIGNED NOT NULL DEFAULT 2,
    policy_version INT UNSIGNED NOT NULL,
    baseline_version INT UNSIGNED NOT NULL,
    baseline VARBINARY(2048) NOT NULL,
    commission_audit VARBINARY(128) NOT NULL,
    commissioned_at BIGINT UNSIGNED NOT NULL,
    state TINYINT UNSIGNED NOT NULL,
    revision BIGINT UNSIGNED NOT NULL,
    suspended_at BIGINT UNSIGNED NULL,
    suspend_audit VARBINARY(128) NULL,
    closed_at BIGINT UNSIGNED NULL,
    close_audit VARBINARY(128) NULL,
    live_guid INT UNSIGNED GENERATED ALWAYS AS (CASE WHEN state IN (0,1) THEN character_guid ELSE NULL END) STORED,
    UNIQUE KEY one_live_generation (live_guid),
    UNIQUE KEY generation_owner (character_guid,account_id,generation),
    UNIQUE KEY generation_policy (character_guid,account_id,generation,policy_version),
    CONSTRAINT trust_generation_scope FOREIGN KEY (scope_kind,character_guid,account_id)
        REFERENCES ip_alt_trust_scope(scope_kind,scope_id,account_id),
    CHECK (scope_kind=2 AND character_guid>0 AND account_id>0 AND policy_version>0 AND baseline_version>0),
    CHECK (OCTET_LENGTH(baseline) BETWEEN 1 AND 2048 AND OCTET_LENGTH(commission_audit) BETWEEN 1 AND 128),
    CHECK (commissioned_at>0 AND state IN (0,1,2) AND revision>0),
    CHECK ((suspended_at IS NULL AND suspend_audit IS NULL) OR
        (suspended_at IS NOT NULL AND suspended_at>=commissioned_at AND suspend_audit IS NOT NULL AND OCTET_LENGTH(suspend_audit)>0)),
    CHECK ((closed_at IS NULL AND close_audit IS NULL) OR
        (closed_at IS NOT NULL AND closed_at>=commissioned_at AND close_audit IS NOT NULL AND OCTET_LENGTH(close_audit)>0)),
    CHECK ((state=1 AND suspended_at IS NULL AND closed_at IS NULL)
        OR (state=0 AND suspended_at IS NOT NULL AND closed_at IS NULL)
        OR (state=2 AND closed_at IS NOT NULL AND (suspended_at IS NULL OR closed_at>=suspended_at)))
) ENGINE=InnoDB;

-- One occurrence per canonical fresh start, shared by eligible recipients.
-- The domain is explicitly audited outside the restored DB; sequence alone is NOT restore-safe.
-- request_key is stable trusted allocation/readback identity, not a client nonce.
CREATE TABLE ip_alt_trusted_occurrence (
    sequence_id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,
    allocation_domain BIGINT UNSIGNED NOT NULL,
    request_key VARBINARY(128) NOT NULL,
    policy_version INT UNSIGNED NOT NULL,
    stage TINYINT UNSIGNED NOT NULL,
    event_kind TINYINT UNSIGNED NOT NULL,
    event_id INT UNSIGNED NOT NULL,
    canonical_route INT UNSIGNED NOT NULL,
    canonical_start VARBINARY(1024) NOT NULL,
    realm_revision BIGINT UNSIGNED NOT NULL,
    started_at BIGINT UNSIGNED NOT NULL,
    state TINYINT UNSIGNED NOT NULL,
    revision BIGINT UNSIGNED NOT NULL,
    terminal_at BIGINT UNSIGNED NULL,
    completion_proof VARBINARY(2048) NULL,
    invalidate_audit VARBINARY(128) NULL,
    UNIQUE KEY occurrence_request (allocation_domain,request_key),
    UNIQUE KEY occurrence_start (allocation_domain,policy_version,stage,event_kind,event_id,canonical_route,canonical_start),
    UNIQUE KEY occurrence_identity (allocation_domain,sequence_id,policy_version,stage,event_kind,event_id),
    CHECK (allocation_domain>0 AND OCTET_LENGTH(request_key) BETWEEN 1 AND 128 AND policy_version>0),
    CHECK (stage BETWEEN 1 AND 18 AND event_kind IN (0,1) AND event_id>0 AND canonical_route>0),
    CHECK (OCTET_LENGTH(canonical_start) BETWEEN 1 AND 1024 AND realm_revision>0 AND started_at>0 AND revision>0),
    CHECK ((state=0 AND terminal_at IS NULL AND completion_proof IS NULL AND invalidate_audit IS NULL)
        OR (state=1 AND terminal_at IS NOT NULL AND terminal_at>=started_at AND completion_proof IS NOT NULL AND OCTET_LENGTH(completion_proof)>0 AND invalidate_audit IS NULL)
        OR (state=2 AND terminal_at IS NOT NULL AND terminal_at>=started_at AND completion_proof IS NULL AND invalidate_audit IS NOT NULL AND OCTET_LENGTH(invalidate_audit)>0))
) ENGINE=InnoDB;

-- Recipient attempt states: 0 started, 1 credited pending atomic save, 2 settled, 3 invalidated.
-- Original owner and occurrence/event mapping enforced by FKs; state transitions and
-- actual source proof are checked by the future protected writer, not inferred from DDL.
CREATE TABLE ip_alt_trusted_attempt (
    attempt_id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,
    character_guid INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    generation BIGINT UNSIGNED NOT NULL,
    policy_version INT UNSIGNED NOT NULL,
    allocation_domain BIGINT UNSIGNED NOT NULL,
    occurrence_sequence BIGINT UNSIGNED NOT NULL,
    stage TINYINT UNSIGNED NOT NULL,
    event_kind TINYINT UNSIGNED NOT NULL,
    event_id INT UNSIGNED NOT NULL,
    preparation_epoch BIGINT UNSIGNED NOT NULL,
    generation_revision BIGINT UNSIGNED NOT NULL,
    realm_revision BIGINT UNSIGNED NOT NULL,
    account_revision BIGINT UNSIGNED NOT NULL,
    character_revision BIGINT UNSIGNED NOT NULL,
    fresh_start VARBINARY(2048) NOT NULL,
    started_at BIGINT UNSIGNED NOT NULL,
    state TINYINT UNSIGNED NOT NULL,
    revision BIGINT UNSIGNED NOT NULL,
    credit_proof VARBINARY(2048) NULL,
    credited_at BIGINT UNSIGNED NULL,
    terminal_at BIGINT UNSIGNED NULL,
    invalidate_audit VARBINARY(128) NULL,
    UNIQUE KEY occurrence_recipient (allocation_domain,occurrence_sequence,character_guid),
    UNIQUE KEY attempt_binding (attempt_id,character_guid,account_id,generation,allocation_domain,occurrence_sequence,stage,event_kind,event_id),
    CONSTRAINT trust_attempt_generation FOREIGN KEY (character_guid,account_id,generation,policy_version)
        REFERENCES ip_alt_trust_generation(character_guid,account_id,generation,policy_version),
    CONSTRAINT trust_attempt_occurrence FOREIGN KEY (allocation_domain,occurrence_sequence,policy_version,stage,event_kind,event_id)
        REFERENCES ip_alt_trusted_occurrence(allocation_domain,sequence_id,policy_version,stage,event_kind,event_id),
    CHECK (preparation_epoch>0 AND generation_revision>0 AND realm_revision>0 AND account_revision>0 AND character_revision>0),
    CHECK (OCTET_LENGTH(fresh_start) BETWEEN 1 AND 2048 AND started_at>0 AND revision>0),
    CHECK ((credit_proof IS NULL AND credited_at IS NULL) OR
        (credit_proof IS NOT NULL AND OCTET_LENGTH(credit_proof)>0 AND credited_at IS NOT NULL AND credited_at>=started_at)),
    CHECK ((state=0 AND credit_proof IS NULL AND terminal_at IS NULL AND invalidate_audit IS NULL)
        OR (state=1 AND credit_proof IS NOT NULL AND terminal_at IS NULL AND invalidate_audit IS NULL)
        OR (state=2 AND credit_proof IS NOT NULL AND terminal_at IS NOT NULL AND terminal_at>=credited_at AND invalidate_audit IS NULL)
        OR (state=3 AND terminal_at IS NOT NULL AND terminal_at>=started_at AND (credited_at IS NULL OR terminal_at>=credited_at)
            AND invalidate_audit IS NOT NULL AND OCTET_LENGTH(invalidate_audit)>0))
) ENGINE=InnoDB;

CREATE TABLE ip_alt_natural_authority (
    character_guid INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    generation BIGINT UNSIGNED NOT NULL,
    revision BIGINT UNSIGNED NOT NULL,
    revoked TINYINT UNSIGNED NOT NULL,
    revoked_at BIGINT UNSIGNED NULL,
    revoke_audit VARBINARY(128) NULL,
    PRIMARY KEY (character_guid,generation),
    UNIQUE KEY natural_owner (character_guid,account_id,generation),
    CONSTRAINT natural_generation_owner FOREIGN KEY (character_guid,account_id,generation)
        REFERENCES ip_alt_trust_generation(character_guid,account_id,generation),
    CHECK (revision>0),
    CHECK ((revoked=0 AND revoked_at IS NULL AND revoke_audit IS NULL)
        OR (revoked=1 AND revoked_at IS NOT NULL AND revoked_at>0 AND revoke_audit IS NOT NULL AND OCTET_LENGTH(revoke_audit)>0))
) ENGINE=InnoDB;

CREATE TABLE ip_alt_natural_event (
    character_guid INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    generation BIGINT UNSIGNED NOT NULL,
    ordinal BIGINT UNSIGNED NOT NULL,
    stage TINYINT UNSIGNED NOT NULL,
    event_kind TINYINT UNSIGNED NOT NULL,
    event_id INT UNSIGNED NOT NULL,
    origin_version INT UNSIGNED NOT NULL,
    origin_key VARBINARY(128) NOT NULL,
    observed_at BIGINT UNSIGNED NOT NULL,
    attempt_id BIGINT UNSIGNED NOT NULL,
    allocation_domain BIGINT UNSIGNED NOT NULL,
    occurrence_sequence BIGINT UNSIGNED NOT NULL,
    PRIMARY KEY (character_guid,generation,ordinal),
    UNIQUE KEY natural_milestone (character_guid,generation,stage,event_kind,event_id),
    UNIQUE KEY natural_origin (character_guid,origin_version,origin_key),
    UNIQUE KEY natural_recipient_attempt (attempt_id),
    CONSTRAINT natural_event_owner FOREIGN KEY (character_guid,account_id,generation)
        REFERENCES ip_alt_natural_authority(character_guid,account_id,generation),
    CONSTRAINT natural_event_attempt FOREIGN KEY (attempt_id,character_guid,account_id,generation,allocation_domain,occurrence_sequence,stage,event_kind,event_id)
        REFERENCES ip_alt_trusted_attempt(attempt_id,character_guid,account_id,generation,allocation_domain,occurrence_sequence,stage,event_kind,event_id),
    CHECK (ordinal BETWEEN 1 AND 18 AND stage BETWEEN 1 AND 18 AND event_kind IN (0,1) AND event_id>0),
    CHECK (origin_version=1 AND observed_at>0 AND OCTET_LENGTH(origin_key)=26),
    CHECK (CAST(HEX(origin_key) AS BINARY)=CAST(CONCAT('49504E31',LPAD(HEX(allocation_domain),16,'0'),
        LPAD(HEX(occurrence_sequence),16,'0'),LPAD(HEX(event_kind),2,'0'),LPAD(HEX(stage),2,'0'),LPAD(HEX(event_id),8,'0')) AS BINARY))
) ENGINE=InnoDB;
