-- DISPOSABLE ip_paid_harness database only, after alt_purchase_schema_candidate.sql.
-- MySQL 8.0.16+ enforced CHECK constraints required. No updater path.
CREATE TABLE harness_alt_assertion (
    operation_id BIGINT UNSIGNED NOT NULL,
    phase TINYINT UNSIGNED NOT NULL,
    ok TINYINT UNSIGNED NOT NULL,
    PRIMARY KEY (operation_id, phase),
    CHECK (ok = 1)
) ENGINE=InnoDB;
