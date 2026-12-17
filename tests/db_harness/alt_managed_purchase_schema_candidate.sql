-- DEVELOPMENT CANDIDATE ONLY. Requires existing ip_alt candidate schema and Core managed ownership candidate.
-- Disposable MySQL, strict mode, InnoDB and enforced CHECK constraints. Not an updater migration.
CREATE TABLE ip_alt_managed_assertion (
    operation_id BIGINT UNSIGNED NOT NULL,
    phase TINYINT UNSIGNED NOT NULL,
    ok TINYINT UNSIGNED NOT NULL,
    PRIMARY KEY (operation_id, phase),
    CHECK (ok = 1)
) ENGINE=InnoDB;

CREATE TABLE ip_alt_managed_reserved_fence (
    operation_id BIGINT UNSIGNED NOT NULL PRIMARY KEY,
    buyer_guid INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    lease_epoch BIGINT UNSIGNED NOT NULL,
    reserved_revision BIGINT UNSIGNED NOT NULL,
    claim_token BINARY(16) NOT NULL,
    CONSTRAINT ip_alt_managed_reserved_operation FOREIGN KEY (buyer_guid,operation_id)
        REFERENCES ip_alt_operation(buyer_guid,operation_id),
    CONSTRAINT ip_alt_managed_reserved_epoch FOREIGN KEY (buyer_guid,account_id,lease_epoch)
        REFERENCES cosmic_character_owner_epoch(guid,account_id,epoch),
    CHECK (reserved_revision > 1)
) ENGINE=InnoDB;

-- Positive proof that an unreserved operation was cancelled at its original
-- lease revision. Separate from a reserved purchase's resolution journal.
CREATE TABLE ip_alt_managed_cancel (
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
    CONSTRAINT ip_alt_managed_cancel_epoch FOREIGN KEY (buyer_guid,account_id,lease_epoch)
        REFERENCES cosmic_character_owner_epoch(guid,account_id,epoch),
    CHECK (original_revision > 0 AND cancelled_revision = original_revision + 1)
) ENGINE=InnoDB;

CREATE TABLE ip_alt_managed_effect (
    operation_id BIGINT UNSIGNED NOT NULL PRIMARY KEY,
    buyer_guid INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    lease_epoch BIGINT UNSIGNED NOT NULL,
    reserved_revision BIGINT UNSIGNED NOT NULL,
    effect_revision BIGINT UNSIGNED NOT NULL,
    claim_token BINARY(16) NOT NULL,
    CONSTRAINT ip_alt_managed_effect_operation FOREIGN KEY (buyer_guid,operation_id)
        REFERENCES ip_alt_operation(buyer_guid,operation_id),
    CONSTRAINT ip_alt_managed_effect_epoch FOREIGN KEY (buyer_guid,account_id,lease_epoch)
        REFERENCES cosmic_character_owner_epoch(guid,account_id,epoch),
    CHECK (reserved_revision > 0 AND effect_revision = reserved_revision + 1)
) ENGINE=InnoDB;
