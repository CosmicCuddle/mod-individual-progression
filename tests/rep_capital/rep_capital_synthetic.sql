-- DEVELOPMENT DRAFT v2 ONLY — DO NOT RUN ON THE LIVE SERVER.
-- Requires a matching tested capital release, stopped worldserver and bots,
-- verified backup, final offline preview and explicit owner approval.
-- MySQL 8 stored procedure draft. No CALL statements are supplied.
-- Keep OUTSIDE automatic SQL update directories.
USE `rep_capital_synthetic`;
CREATE TABLE IF NOT EXISTS `naxx_rep_capital_correction_marker` (
    `migration_id` varchar(64) NOT NULL,
    `state` enum('applied','rolled_back') NOT NULL,
    `affected_rows` bigint unsigned NOT NULL,
    `points_removed` bigint NOT NULL,
    `candidate_digest` char(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
    `applied_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (`migration_id`)
) ENGINE=InnoDB;
CREATE TABLE IF NOT EXISTS `naxx_rep_capital_correction_backup` (
    `migration_id` varchar(64) NOT NULL,
    `guid` int unsigned NOT NULL,
    `faction` smallint unsigned NOT NULL,
    `old_standing` int NOT NULL,
    `new_standing` int NOT NULL,
    `old_flags` smallint unsigned NOT NULL,
    PRIMARY KEY (`migration_id`,`guid`,`faction`)
) ENGINE=InnoDB;

DELIMITER $$
CREATE PROCEDURE `naxx_rep_capital_correction_apply_v2` (
    IN p_approval varchar(64), IN p_expected_rows bigint unsigned,
    IN p_expected_removed bigint, IN p_expected_later_characters bigint unsigned,
    IN p_expected_digest char(64))
BEGIN
    DECLARE v_rows bigint unsigned DEFAULT 0;
    DECLARE v_bytes bigint unsigned DEFAULT NULL;
    DECLARE v_digest char(64) DEFAULT NULL;
    DECLARE v_old_concat bigint unsigned DEFAULT NULL;
    DECLARE v_removed bigint DEFAULT 0;
    DECLARE v_later bigint unsigned DEFAULT 0;
    DECLARE v_lock int DEFAULT 0;
    DECLARE v_lock_name varchar(64) DEFAULT 'naxx_rep_capital_correction_v1';
    DECLARE v_id varchar(64) DEFAULT 'capital_city_correction_20261216_v1';
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        IF v_old_concat IS NOT NULL THEN SET SESSION group_concat_max_len = v_old_concat; END IF;
        IF v_lock = 1 THEN DO RELEASE_LOCK(v_lock_name); END IF;
        RESIGNAL;
    END;
    IF NOT (p_approval <=> 'OWNER_APPROVED_OFFLINE_CORRECTION_V1') OR
        p_expected_rows IS NULL OR p_expected_rows = 0 OR p_expected_removed IS NULL OR
        p_expected_later_characters IS NULL OR p_expected_digest IS NULL OR
        NOT REGEXP_LIKE(p_expected_digest,'^[0-9a-f]{64}$','c') THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Approval and refreshed offline preview required';
    END IF;
    SELECT GET_LOCK(v_lock_name,0) INTO v_lock;
    IF NOT (v_lock <=> 1) THEN SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Correction lock unavailable'; END IF;
    START TRANSACTION;
    IF (SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE() AND
        TABLE_NAME IN ('characters','character_reputation','character_queststatus_rewarded',
          'naxx_rep_capital_correction_marker','naxx_rep_capital_correction_backup') AND ENGINE='InnoDB') <> 5 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'All five tables must be InnoDB';
    END IF;
    IF EXISTS (SELECT 1 FROM `characters` WHERE `online` <> 0) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Online characters remain; stop worldserver and bots';
    END IF;
    IF EXISTS (SELECT 1 FROM `naxx_rep_capital_correction_marker` WHERE `migration_id`=v_id) OR
       EXISTS (SELECT 1 FROM `naxx_rep_capital_correction_backup` WHERE `migration_id`=v_id) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Correction already recorded or backup exists';
    END IF;
    IF (SELECT COUNT(*) FROM `characters` WHERE `account`<>0 AND COALESCE(`deleteDate`,0)=0 AND
        ((`guid`=101 AND LOWER(`name`)='fixturealpha') OR (`guid`=102 AND LOWER(`name`)='fixturebeta'))) <> 2 OR
       (SELECT COUNT(*) FROM `characters` WHERE LOWER(`name`) IN ('fixturebeta','fixturealpha')) <> 2 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Protected identities do not match verified GUIDs';
    END IF;
    SELECT COUNT(DISTINCT c.`guid`) INTO v_later FROM `characters` c
      JOIN `character_queststatus_rewarded` p ON p.`guid`=c.`guid`
      WHERE c.`account`<>0 AND COALESCE(c.`deleteDate`,0)=0 AND p.`quest` BETWEEN 66008 AND 66018;
    IF v_later<>p_expected_later_characters THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Recorded later-stage count changed';
    END IF;
    INSERT INTO `naxx_rep_capital_correction_backup`
      (`migration_id`,`guid`,`faction`,`old_standing`,`new_standing`,`old_flags`)
    SELECT v_id,r.`guid`,r.`faction`,r.`standing`,
      CASE WHEN r.`faction` IN (911,930) THEN 0 ELSE FLOOR(r.`standing`/2) END,r.`flags`
    FROM `character_reputation` r JOIN `characters` c ON c.`guid`=r.`guid`
    WHERE c.`account`<>0 AND COALESCE(c.`deleteDate`,0)=0
      AND NOT EXISTS (SELECT 1 FROM `character_queststatus_rewarded` p WHERE p.`guid`=r.`guid` AND p.`quest` BETWEEN 66008 AND 66018)
      AND ((r.`faction` IN (47,54,68,69,72,76,81,530) AND r.`standing`>0 AND r.`guid` NOT IN (101,102))
           OR (r.`faction` IN (911,930) AND r.`standing`<>0));
    SELECT COUNT(*),COALESCE(SUM(`old_standing`-`new_standing`),0) INTO v_rows,v_removed
      FROM `naxx_rep_capital_correction_backup` WHERE `migration_id`=v_id;
    IF v_rows<>p_expected_rows OR v_removed<>p_expected_removed THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Offline preview totals changed; review again';
    END IF;
    IF v_rows=0 OR v_rows*64 > LEAST(16777216,@@SESSION.max_allowed_packet) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Candidate digest exceeds safe packet budget';
    END IF;
    SET v_old_concat = @@SESSION.group_concat_max_len;
    SET SESSION group_concat_max_len = 16777216;
    SELECT LENGTH(GROUP_CONCAT(SHA2(CONCAT_WS(':',`guid`,`faction`,`old_standing`,`new_standing`,`old_flags`),256) ORDER BY `guid`,`faction` SEPARATOR '')), SHA2(GROUP_CONCAT(SHA2(CONCAT_WS(':',`guid`,`faction`,`old_standing`,`new_standing`,`old_flags`),256) ORDER BY `guid`,`faction` SEPARATOR ''),256)
      INTO v_bytes,v_digest
      FROM `naxx_rep_capital_correction_backup` WHERE `migration_id`=v_id;
    SET SESSION group_concat_max_len = v_old_concat;
    SET v_old_concat = NULL;
    IF NOT (v_bytes <=> v_rows*64) OR v_digest IS NULL OR NOT (BINARY v_digest <=> BINARY p_expected_digest) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Exact candidate fingerprint differs or is incomplete';
    END IF;
    IF EXISTS (SELECT 1 FROM `naxx_rep_capital_correction_backup` WHERE `migration_id`=v_id AND `old_standing`<0) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Negative offset detected; separate review required';
    END IF;
    UPDATE `character_reputation` r JOIN `naxx_rep_capital_correction_backup` b
       ON b.`guid`=r.`guid` AND b.`faction`=r.`faction` AND b.`migration_id`=v_id
    SET r.`standing`=b.`new_standing`
    WHERE r.`standing`=b.`old_standing` AND r.`flags`=b.`old_flags`;
    IF ROW_COUNT()<>v_rows THEN SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Changed row count mismatch'; END IF;
    IF EXISTS (SELECT 1 FROM `naxx_rep_capital_correction_backup` b LEFT JOIN `character_reputation` r
       ON r.`guid`=b.`guid` AND r.`faction`=b.`faction` WHERE b.`migration_id`=v_id
       AND (r.`guid` IS NULL OR r.`standing`<>b.`new_standing` OR r.`flags`<>b.`old_flags`)) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Post-update verification failed';
    END IF;
    INSERT INTO `naxx_rep_capital_correction_marker` (`migration_id`,`state`,`affected_rows`,`points_removed`,`candidate_digest`)
      VALUES (v_id,'applied',v_rows,v_removed,v_digest);
    COMMIT;
    DO RELEASE_LOCK(v_lock_name);
    SELECT v_rows AS corrected_rows,v_removed AS removed_points,v_digest AS candidate_digest;
END$$

CREATE PROCEDURE `naxx_rep_capital_correction_rollback_v2` (IN p_approval varchar(64))
BEGIN
    DECLARE v_rows bigint unsigned DEFAULT 0;
    DECLARE v_bytes bigint unsigned DEFAULT NULL;
    DECLARE v_digest char(64) DEFAULT NULL;
    DECLARE v_old_concat bigint unsigned DEFAULT NULL;
    DECLARE v_lock int DEFAULT 0;
    DECLARE v_lock_name varchar(64) DEFAULT 'naxx_rep_capital_correction_v1';
    DECLARE v_id varchar(64) DEFAULT 'capital_city_correction_20261216_v1';
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        IF v_old_concat IS NOT NULL THEN SET SESSION group_concat_max_len = v_old_concat; END IF;
        IF v_lock=1 THEN DO RELEASE_LOCK(v_lock_name); END IF;
        RESIGNAL;
    END;
    IF NOT (p_approval <=> 'OWNER_APPROVED_OFFLINE_ROLLBACK_V1') THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Rollback requires separate approval';
    END IF;
    SELECT GET_LOCK(v_lock_name,0) INTO v_lock;
    IF NOT (v_lock <=> 1) THEN SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Correction lock unavailable'; END IF;
    START TRANSACTION;
    IF (SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA=DATABASE() AND
        TABLE_NAME IN ('characters','character_reputation','naxx_rep_capital_correction_marker',
          'naxx_rep_capital_correction_backup') AND ENGINE='InnoDB') <> 4 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'All rollback tables must be InnoDB';
    END IF;
    IF EXISTS (SELECT 1 FROM `characters` WHERE `online`<>0) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Online characters remain';
    END IF;
    IF NOT EXISTS (SELECT 1 FROM `naxx_rep_capital_correction_marker` WHERE `migration_id`=v_id AND `state`='applied') THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'No applied correction to roll back';
    END IF;
    SELECT `affected_rows` INTO v_rows FROM `naxx_rep_capital_correction_marker` WHERE `migration_id`=v_id;
    IF v_rows<>(SELECT COUNT(*) FROM `naxx_rep_capital_correction_backup` WHERE `migration_id`=v_id) OR
       EXISTS (SELECT 1 FROM `naxx_rep_capital_correction_backup` b LEFT JOIN `character_reputation` r
          ON r.`guid`=b.`guid` AND r.`faction`=b.`faction` WHERE b.`migration_id`=v_id AND
          (r.`guid` IS NULL OR r.`standing`<>b.`new_standing` OR r.`flags`<>b.`old_flags`)) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Backup or current reputation changed; manual recovery required';
    END IF;
    IF v_rows=0 OR v_rows*64 > LEAST(16777216,@@SESSION.max_allowed_packet) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Candidate digest exceeds safe packet budget';
    END IF;
    SET v_old_concat = @@SESSION.group_concat_max_len;
    SET SESSION group_concat_max_len = 16777216;
    SELECT LENGTH(GROUP_CONCAT(SHA2(CONCAT_WS(':',`guid`,`faction`,`old_standing`,`new_standing`,`old_flags`),256) ORDER BY `guid`,`faction` SEPARATOR '')), SHA2(GROUP_CONCAT(SHA2(CONCAT_WS(':',`guid`,`faction`,`old_standing`,`new_standing`,`old_flags`),256) ORDER BY `guid`,`faction` SEPARATOR ''),256)
      INTO v_bytes,v_digest
      FROM `naxx_rep_capital_correction_backup` WHERE `migration_id`=v_id;
    SET SESSION group_concat_max_len = v_old_concat;
    SET v_old_concat = NULL;
    IF NOT (v_bytes <=> v_rows*64) OR v_digest IS NULL OR NOT (BINARY v_digest <=> BINARY (SELECT `candidate_digest` FROM `naxx_rep_capital_correction_marker` WHERE `migration_id`=v_id)) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Exact candidate fingerprint differs or is incomplete';
    END IF;
    UPDATE `character_reputation` r JOIN `naxx_rep_capital_correction_backup` b
       ON b.`guid`=r.`guid` AND b.`faction`=r.`faction` AND b.`migration_id`=v_id
    SET r.`standing`=b.`old_standing`;
    IF ROW_COUNT()<>v_rows THEN SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Rollback row count mismatch'; END IF;
    IF EXISTS (SELECT 1 FROM `naxx_rep_capital_correction_backup` b LEFT JOIN `character_reputation` r
       ON r.`guid`=b.`guid` AND r.`faction`=b.`faction` WHERE b.`migration_id`=v_id
       AND (r.`guid` IS NULL OR r.`standing`<>b.`old_standing` OR r.`flags`<>b.`old_flags`)) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Rollback verification failed';
    END IF;
    UPDATE `naxx_rep_capital_correction_marker` SET `state`='rolled_back' WHERE `migration_id`=v_id;
    COMMIT;
    DO RELEASE_LOCK(v_lock_name);
    SELECT v_rows AS restored_rows;
END$$
DELIMITER ;
-- No invocation. Never auto-run this migration. Retain backup and marker even after rollback.
