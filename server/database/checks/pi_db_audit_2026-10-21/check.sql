-- Read-only transaction; no table/data/account/privilege changes.
SET SESSION TRANSACTION ISOLATION LEVEL REPEATABLE READ;
START TRANSACTION WITH CONSISTENT SNAPSHOT, READ ONLY;
SELECT 'START / all table counts are exact snapshot counts' AS audit_section;
-- MySQL 8.x: SELECT-only review. No schema/data/user changes.
-- Run against the confirmed server. All nine business tables must already exist.
-- Candidate rows require review, not automatic correction or deletion.

-- 1. Server identity (container hostname is not the external endpoint).
SELECT 'CHECK 1' AS audit_section;
SELECT VERSION() AS mysql_version, @@hostname AS server_hostname,
       @@port AS mysql_port, DATABASE() AS selected_database, CURRENT_USER() AS authenticated_account;

-- 2. Actual tables and columns. Expected business schema: 9 tables / 105 columns.
SELECT 'CHECK 2' AS audit_section;
SELECT TABLE_NAME, TABLE_TYPE, ENGINE, TABLE_COLLATION
FROM information_schema.TABLES WHERE TABLE_SCHEMA = 'component_inspection'
ORDER BY TABLE_NAME;
SELECT COUNT(DISTINCT TABLE_NAME) AS table_count, COUNT(*) AS column_count
FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = 'component_inspection';

-- 3. Constraints / indexes to compare with schema.sql; names alone do not prove equality.
SELECT 'CHECK 3' AS audit_section;
SELECT TABLE_NAME, CONSTRAINT_NAME, CONSTRAINT_TYPE
FROM information_schema.TABLE_CONSTRAINTS WHERE CONSTRAINT_SCHEMA = 'component_inspection'
ORDER BY TABLE_NAME, CONSTRAINT_NAME;
SELECT TABLE_NAME, INDEX_NAME, NON_UNIQUE, SEQ_IN_INDEX, COLUMN_NAME
FROM information_schema.STATISTICS WHERE TABLE_SCHEMA = 'component_inspection'
ORDER BY TABLE_NAME, INDEX_NAME, SEQ_IN_INDEX;

-- 4. Exact row counts. Zero is valid, not an error.
SELECT 'CHECK 4' AS audit_section;
SELECT 'work_orders' AS table_name, COUNT(*) AS row_count FROM component_inspection.work_orders
UNION ALL SELECT 'passages', COUNT(*) FROM component_inspection.passages
UNION ALL SELECT 'inspection_results', COUNT(*) FROM component_inspection.inspection_results
UNION ALL SELECT 'defect_details', COUNT(*) FROM component_inspection.defect_details
UNION ALL SELECT 'sort_results', COUNT(*) FROM component_inspection.sort_results
UNION ALL SELECT 'equipment_events', COUNT(*) FROM component_inspection.equipment_events
UNION ALL SELECT 'alert_rules', COUNT(*) FROM component_inspection.alert_rules
UNION ALL SELECT 'alerts', COUNT(*) FROM component_inspection.alerts
UNION ALL SELECT 'alert_actions', COUNT(*) FROM component_inspection.alert_actions;

-- 5. Broken relationships. Expected zero for all counts with valid foreign keys.
SELECT 'CHECK 5' AS audit_section;
SELECT 'passages.work_order_id' AS relationship, COUNT(*) AS orphan_count
FROM component_inspection.passages p WHERE NOT EXISTS (SELECT 1 FROM component_inspection.work_orders w WHERE w.id=p.work_order_id)
UNION ALL SELECT 'inspection_results.passage_id', COUNT(*) FROM component_inspection.inspection_results i
WHERE NOT EXISTS (SELECT 1 FROM component_inspection.passages p WHERE p.id=i.passage_id)
UNION ALL SELECT 'defect_details.inspection_result_id', COUNT(*) FROM component_inspection.defect_details d
WHERE NOT EXISTS (SELECT 1 FROM component_inspection.inspection_results i WHERE i.id=d.inspection_result_id)
UNION ALL SELECT 'sort_results.passage_id', COUNT(*) FROM component_inspection.sort_results s
WHERE NOT EXISTS (SELECT 1 FROM component_inspection.passages p WHERE p.id=s.passage_id)
UNION ALL SELECT 'alerts.rule_id', COUNT(*) FROM component_inspection.alerts a
WHERE NOT EXISTS (SELECT 1 FROM component_inspection.alert_rules r WHERE r.id=a.rule_id)
UNION ALL SELECT 'alert_actions.alert_id', COUNT(*) FROM component_inspection.alert_actions x
WHERE NOT EXISTS (SELECT 1 FROM component_inspection.alerts a WHERE a.id=x.alert_id);

-- 6. Multiple results for one camera: possible retests/items, NOT automatically duplicates.
SELECT 'CHECK 6' AS audit_section;
SELECT passage_id, position, COUNT(*) AS result_count
FROM component_inspection.inspection_results
GROUP BY passage_id, position HAVING COUNT(*) > 1
ORDER BY passage_id DESC LIMIT 100;

-- 7. Repeated defect details: review semantics before deciding whether erroneous.
SELECT 'CHECK 7' AS audit_section;
SELECT inspection_result_id, defect_type, location, pin_number, COUNT(*) AS detail_count
FROM component_inspection.defect_details
GROUP BY inspection_result_id, defect_type, location, pin_number HAVING COUNT(*) > 1
LIMIT 100;

-- 8. Final OK with observed NG: candidate inconsistency; reinspection policy matters.
SELECT 'CHECK 8' AS audit_section;
SELECT p.id AS passage_id, p.component_type, i.id AS result_id, i.position, i.judgment
FROM component_inspection.passages p JOIN component_inspection.inspection_results i ON i.passage_id=p.id
WHERE p.final_judgment='OK' AND i.judgment='NG' ORDER BY p.id DESC LIMIT 100;

-- 9. Metadata candidates. Lifecycle requirements must be agreed before enforcing.
SELECT 'CHECK 9' AS audit_section;
SELECT id, status, started_at, ended_at, recipe_version
FROM component_inspection.work_orders
WHERE (status='COMPLETED' AND ended_at IS NULL) OR recipe_version IS NULL
LIMIT 100;
SELECT id, final_judgment, finalized_at, finalization_source, final_policy_version
FROM component_inspection.passages
WHERE final_judgment IS NOT NULL AND
      (finalized_at IS NULL OR finalization_source IS NULL OR final_policy_version IS NULL)
ORDER BY id DESC LIMIT 100;

-- 10. Inventory of actual vocabulary and data sources; no normalization here.
SELECT 'CHECK 10' AS audit_section;
SELECT component_type, COUNT(*) AS passage_count FROM component_inspection.passages GROUP BY component_type;
SELECT position, inspection_item, judgment, source, COUNT(*) AS result_count
FROM component_inspection.inspection_results GROUP BY position, inspection_item, judgment, source;
SELECT defect_type, COUNT(*) AS detail_count FROM component_inspection.defect_details GROUP BY defect_type;

-- 11. Image metadata inventory. A nonempty path does NOT prove the file exists.
SELECT 'CHECK 11' AS audit_section;
SELECT COUNT(*) AS result_count,
       COALESCE(SUM(image_path IS NULL OR image_path=''), 0) AS no_image_path_count
FROM component_inspection.inspection_results;

-- 12. Confirmed discharge requires an actual route; route is not physical evidence.
SELECT 'CHECK 12' AS audit_section;
SELECT id, passage_id, target_route, actual_route, discharge_confirmed
FROM component_inspection.sort_results
WHERE discharge_confirmed=1 AND (actual_route IS NULL OR actual_route='') LIMIT 100;

-- 13. Alert lifecycle candidates, not automatic repairs.
SELECT 'CHECK 13' AS audit_section;
SELECT id, status, active_rule_key, acknowledged_at, resolved_at
FROM component_inspection.alerts
WHERE (status='RESOLVED' AND resolved_at IS NULL)
   OR (status='ACKNOWLEDGED' AND acknowledged_at IS NULL)
   OR (status IN ('OPEN','ACKNOWLEDGED') AND active_rule_key IS NULL)
LIMIT 100;


SELECT '14 / full column metadata' AS audit_section;
SELECT TABLE_NAME, ORDINAL_POSITION, COLUMN_NAME, COLUMN_TYPE, IS_NULLABLE,
       COLUMN_DEFAULT, EXTRA, CHARACTER_SET_NAME, COLLATION_NAME
FROM information_schema.COLUMNS
WHERE TABLE_SCHEMA='component_inspection'
ORDER BY TABLE_NAME, ORDINAL_POSITION;

SELECT '15 / foreign key targets and actions; expected six FKs' AS audit_section;
SELECT k.TABLE_NAME, k.CONSTRAINT_NAME, k.COLUMN_NAME,
       k.REFERENCED_TABLE_NAME, k.REFERENCED_COLUMN_NAME,
       r.UPDATE_RULE, r.DELETE_RULE
FROM information_schema.KEY_COLUMN_USAGE k
JOIN information_schema.REFERENTIAL_CONSTRAINTS r
  ON r.CONSTRAINT_SCHEMA=k.CONSTRAINT_SCHEMA
 AND r.TABLE_NAME=k.TABLE_NAME AND r.CONSTRAINT_NAME=k.CONSTRAINT_NAME
WHERE k.CONSTRAINT_SCHEMA='component_inspection'
  AND k.REFERENCED_TABLE_NAME IS NOT NULL
ORDER BY k.TABLE_NAME, k.CONSTRAINT_NAME, k.ORDINAL_POSITION;

SELECT '16 / full CHECK definitions' AS audit_section;
SELECT t.TABLE_NAME, c.CONSTRAINT_NAME, c.CHECK_CLAUSE, t.ENFORCED
FROM information_schema.CHECK_CONSTRAINTS c
JOIN information_schema.TABLE_CONSTRAINTS t
  ON t.CONSTRAINT_SCHEMA=c.CONSTRAINT_SCHEMA AND t.CONSTRAINT_NAME=c.CONSTRAINT_NAME
WHERE c.CONSTRAINT_SCHEMA='component_inspection'
ORDER BY t.TABLE_NAME, c.CONSTRAINT_NAME;

SELECT '17 / account identity and actual grants; no passwords or hashes' AS audit_section;
SELECT User, Host, account_locked, plugin
FROM mysql.user
WHERE User IN ('root','inspection_test','inspection_api')
ORDER BY User, Host;
SHOW GRANTS FOR 'inspection_api'@'%';
SHOW GRANTS FOR 'inspection_test'@'%';

SELECT '18 / original comparison fixture; not production data' AS audit_section;
SELECT id, work_order_id, component_type, final_judgment,
       finalization_source, created_at, finalized_at
FROM component_inspection.passages WHERE id=1;
SELECT i.id AS inspection_result_id, i.position, i.inspection_item,
       i.judgment, i.source, i.image_path,
       d.defect_type, d.pin_number
FROM component_inspection.inspection_results i
LEFT JOIN component_inspection.defect_details d ON d.inspection_result_id=i.id
WHERE i.passage_id=1
ORDER BY FIELD(i.position,'TOP','LEFT','RIGHT'), i.id, d.pin_number, d.id;

SELECT '19 / incomplete passages and server timezone settings' AS audit_section;
SELECT COUNT(*) AS passage_count,
       COALESCE(SUM(final_judgment IS NULL),0) AS unfinalized_count
FROM component_inspection.passages;
SELECT @@global.time_zone AS global_time_zone,
       @@session.time_zone AS session_time_zone,
       @@system_time_zone AS system_time_zone;
-- Settings alone do not prove the timezone of stored DATETIME values.

COMMIT;
SELECT 'END / read-only SQL completed; review findings separately' AS audit_section;