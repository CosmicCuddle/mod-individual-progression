-- Fresh disposable ip_paid_harness only. Not an updater migration.
-- Requires alt_purchase_schema_candidate.sql and alt_session_lease_schema.sql.
-- Exact effect journal: no entitlement is derived from this table alone.
CREATE TABLE harness_alt_effect (
    operation_id BIGINT UNSIGNED NOT NULL PRIMARY KEY,
    buyer_guid INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    lease_epoch BIGINT UNSIGNED NOT NULL,
    reserved_revision BIGINT UNSIGNED NOT NULL,
    effect_revision BIGINT UNSIGNED NOT NULL,
    claim_token BINARY(16) NOT NULL,
    CONSTRAINT harness_alt_effect_operation FOREIGN KEY (buyer_guid,operation_id)
        REFERENCES ip_alt_operation(buyer_guid,operation_id),
    CONSTRAINT harness_alt_effect_epoch FOREIGN KEY (buyer_guid,account_id,lease_epoch)
        REFERENCES harness_alt_lease_epoch(guid,account_id,epoch),
    CHECK (reserved_revision > 0 AND effect_revision = reserved_revision + 1)
) ENGINE=InnoDB;
