-- DISPOSABLE TEST CANDIDATE ONLY. NEVER EXECUTE ON PRODUCTION.
-- Separate certified natural evidence, CSA-COD-001 / MA2.
-- DEV-00 #61 comment 7874656099 authorizes isolated fresh hosted MySQL only.
-- Not a world/characters updater migration. No production fixture registration.
-- No backfill, runtime writer, authority grant or historical commissioning.
-- Requires matching strict InnoDB/CHECK support and reviewed producer proof.
--
-- One immutable original account binding per GUID. Retain through deletion;
-- exact active owner is independently checked by each future reader/writer.
-- No cascade from characters, and no cross-account migration in this release.
CREATE TABLE ip_alt_natural_authority (
    character_guid INT UNSIGNED NOT NULL PRIMARY KEY,
    account_id INT UNSIGNED NOT NULL,
    revision BIGINT UNSIGNED NOT NULL,
    revoked TINYINT UNSIGNED NOT NULL DEFAULT 0,
    UNIQUE KEY natural_owner (character_guid, account_id),
    CHECK (character_guid > 0 AND account_id > 0),
    CHECK (revision > 0 AND revoked IN (0,1))
) ENGINE=InnoDB;

-- Only certified origins, not generic observations. Ordinal is the immutable
-- per-character append sequence, separate from head authority revision.
-- Application must enforce contiguous ordinals, <=18 rows, exact canonical
-- mapping, positive owner/marker/source reward proof and revision CAS.
-- Distinct eligible recipients may share the same canonical encounter key.
CREATE TABLE ip_alt_natural_event (
    character_guid INT UNSIGNED NOT NULL,
    account_id INT UNSIGNED NOT NULL,
    ordinal BIGINT UNSIGNED NOT NULL,
    stage TINYINT UNSIGNED NOT NULL,
    event_kind TINYINT UNSIGNED NOT NULL,
    event_id INT UNSIGNED NOT NULL,
    origin_version INT UNSIGNED NOT NULL,
    origin_key VARBINARY(128) NOT NULL,
    observed_at BIGINT UNSIGNED NOT NULL,
    PRIMARY KEY (character_guid, ordinal),
    UNIQUE KEY natural_milestone (character_guid,stage,event_kind,event_id),
    UNIQUE KEY natural_origin (character_guid,origin_version,origin_key),
    CONSTRAINT ip_alt_natural_event_owner FOREIGN KEY (character_guid,account_id)
        REFERENCES ip_alt_natural_authority(character_guid,account_id),
    CHECK (ordinal BETWEEN 1 AND 18),
    CHECK (stage BETWEEN 1 AND 18 AND event_kind IN (0,1) AND event_id > 0),
    CHECK (origin_version > 0 AND OCTET_LENGTH(origin_key) BETWEEN 1 AND 128 AND observed_at > 0)
) ENGINE=InnoDB;
