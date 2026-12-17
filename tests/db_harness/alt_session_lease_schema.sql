-- DISPOSABLE TEST SCHEMA ONLY, after alt_purchase_schema_candidate.sql.
-- Not an updater migration. Never run on a live or owner backup DB.
-- MySQL 8.0.16+ enforced CHECK constraints; no automatic takeover/expiry.
CREATE TABLE harness_alt_lease_epoch (
    epoch BIGINT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,
    guid INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    claim_token BINARY(16) NOT NULL UNIQUE,
    UNIQUE KEY owner_epoch (guid,account_id,epoch),
    CHECK (guid > 0 AND account_id > 0)
) ENGINE=InnoDB;

CREATE TABLE harness_alt_lease_active (
    guid INT UNSIGNED NOT NULL PRIMARY KEY,
    account_id INT UNSIGNED NOT NULL,
    epoch BIGINT UNSIGNED NOT NULL UNIQUE,
    revision BIGINT UNSIGNED NOT NULL,
    CONSTRAINT harness_alt_lease_epoch_owner FOREIGN KEY (guid,account_id,epoch)
        REFERENCES harness_alt_lease_epoch(guid,account_id,epoch),
    CHECK (revision > 0)
) ENGINE=InnoDB;

CREATE TABLE harness_alt_lease_release (
    epoch BIGINT UNSIGNED NOT NULL PRIMARY KEY,
    guid INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    final_revision BIGINT UNSIGNED NOT NULL,
    CONSTRAINT harness_alt_release_epoch_owner FOREIGN KEY (guid,account_id,epoch)
        REFERENCES harness_alt_lease_epoch(guid,account_id,epoch),
    CHECK (final_revision > 0)
) ENGINE=InnoDB;
-- Durable assertion rows cannot be confused with purchase operation IDs.
CREATE TABLE harness_alt_lease_assertion (
    claim_token BINARY(16) NOT NULL,
    phase TINYINT UNSIGNED NOT NULL,
    ok TINYINT UNSIGNED NOT NULL,
    PRIMARY KEY (claim_token,phase),
    CHECK (ok = 1)
) ENGINE=InnoDB;

-- Immutable reservation fence, persisted before purchase effects. Recovery
-- cannot infer the reserved revision from a mutable active lease row.
CREATE TABLE harness_alt_reserved_fence (
    operation_id BIGINT UNSIGNED NOT NULL PRIMARY KEY,
    buyer_guid INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    lease_epoch BIGINT UNSIGNED NOT NULL,
    reserved_revision BIGINT UNSIGNED NOT NULL,
    claim_token BINARY(16) NOT NULL,
    CONSTRAINT harness_alt_reserved_operation FOREIGN KEY (buyer_guid,operation_id)
        REFERENCES ip_alt_operation(buyer_guid,operation_id),
    CONSTRAINT harness_alt_reserved_epoch FOREIGN KEY (buyer_guid,account_id,lease_epoch)
        REFERENCES harness_alt_lease_epoch(guid,account_id,epoch),
    CHECK (reserved_revision > 1)
) ENGINE=InnoDB;

-- Positive proof that an unreserved operation was cancelled at its original
-- lease revision. Separate from a reserved purchase's resolution journal.
CREATE TABLE harness_alt_reservation_cancel (
    operation_id BIGINT UNSIGNED NOT NULL PRIMARY KEY,
    buyer_guid INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    lease_epoch BIGINT UNSIGNED NOT NULL,
    original_revision BIGINT UNSIGNED NOT NULL,
    cancelled_revision BIGINT UNSIGNED NOT NULL,
    claim_token BINARY(16) NOT NULL,
    before_money INT UNSIGNED NOT NULL,
    before_rewarded_mask INT UNSIGNED NOT NULL,
    before_purchased_mask INT UNSIGNED NOT NULL,
    before_travel_operation BIGINT UNSIGNED NOT NULL,
    before_expansion_raw BLOB NULL,
    CONSTRAINT harness_alt_cancel_epoch FOREIGN KEY (buyer_guid,account_id,lease_epoch)
        REFERENCES harness_alt_lease_epoch(guid,account_id,epoch),
    CHECK (original_revision > 0 AND cancelled_revision = original_revision + 1)
) ENGINE=InnoDB;
