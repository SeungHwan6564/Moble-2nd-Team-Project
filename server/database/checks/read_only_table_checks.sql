-- MySQL 8.x: SELECT-only review. No schema/data/user changes.
-- Run against the confirmed server. All nine business tables must already exist.
-- Candidate rows require review, not automatic correction or deletion.

-- 1. Server identity (container hostname is not the external endpoint).
SELECT VERSION() AS mysql_version, @@hostname AS server_hostname,
       @@port AS mysql_port, DATABASE() AS selected_database, CURRENT_USER() AS authenticated_account;

-- 2. Actual tables and columns. Expected business schema: 9 tables / 105 columns.
SELECT TABLE_NAME, TABLE_TYPE, ENGINE, TABLE_COLLATION
FROM information_schema.TABLES WHERE TABLE_SCHEMA = 'component_inspection'
ORDER BY TABLE_NAME;
SELECT COUNT(DISTINCT TABLE_NAME) AS table_count, COUNT(*) AS column_count
FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = 'component_inspection';

-- 3. Constraints / indexes to compare with schema.sql; names alone do not prove equality.
SELECT TABLE_NAME, CONSTRAINT_NAME, CONSTRAINT_TYPE
FROM information_schema.TABLE_CONSTRAINTS WHERE CONSTRAINT_SCHEMA = 'component_inspection'
ORDER BY TABLE_NAME, CONSTRAINT_NAME;
SELECT TABLE_NAME, INDEX_NAME, NON_UNIQUE, SEQ_IN_INDEX, COLUMN_NAME
FROM information_schema.STATISTICS WHERE TABLE_SCHEMA = 'component_inspection'
ORDER BY TABLE_NAME, INDEX_NAME, SEQ_IN_INDEX;

-- 4. Exact row counts. Zero is valid, not an error.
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
SELECT passage_id, position, COUNT(*) AS result_count
FROM component_inspection.inspection_results
GROUP BY passage_id, position HAVING COUNT(*) > 1
ORDER BY passage_id DESC LIMIT 100;

-- 7. Repeated defect details: review semantics before deciding whether erroneous.
SELECT inspection_result_id, defect_type, location, pin_number, COUNT(*) AS detail_count
FROM component_inspection.defect_details
GROUP BY inspection_result_id, defect_type, location, pin_number HAVING COUNT(*) > 1
LIMIT 100;

-- 8. Final OK with observed NG: candidate inconsistency; reinspection policy matters.
SELECT p.id AS passage_id, p.component_type, i.id AS result_id, i.position, i.judgment
FROM component_inspection.passages p JOIN component_inspection.inspection_results i ON i.passage_id=p.id
WHERE p.final_judgment='OK' AND i.judgment='NG' ORDER BY p.id DESC LIMIT 100;

-- 9. Metadata candidates. Lifecycle requirements must be agreed before enforcing.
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
SELECT component_type, COUNT(*) AS passage_count FROM component_inspection.passages GROUP BY component_type;
SELECT position, inspection_item, judgment, source, COUNT(*) AS result_count
FROM component_inspection.inspection_results GROUP BY position, inspection_item, judgment, source;
SELECT defect_type, COUNT(*) AS detail_count FROM component_inspection.defect_details GROUP BY defect_type;

-- 11. Image metadata inventory. A nonempty path does NOT prove the file exists.
SELECT COUNT(*) AS result_count,
       COALESCE(SUM(image_path IS NULL OR image_path=''), 0) AS no_image_path_count
FROM component_inspection.inspection_results;

-- 12. Confirmed discharge requires an actual route; route is not physical evidence.
SELECT id, passage_id, target_route, actual_route, discharge_confirmed
FROM component_inspection.sort_results
WHERE discharge_confirmed=1 AND (actual_route IS NULL OR actual_route='') LIMIT 100;

-- 13. Alert lifecycle candidates, not automatic repairs.
SELECT id, status, active_rule_key, acknowledged_at, resolved_at
FROM component_inspection.alerts
WHERE (status='RESOLVED' AND resolved_at IS NULL)
   OR (status='ACKNOWLEDGED' AND acknowledged_at IS NULL)
   OR (status IN ('OPEN','ACKNOWLEDGED') AND active_rule_key IS NULL)
LIMIT 100;
