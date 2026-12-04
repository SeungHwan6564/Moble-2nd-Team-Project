-- Synthetic read-only API/MFC test fixture, not real production/detection data.
-- Run through load.sh: guarded, transactional INSERT into the existing 9 tables.
-- No DDL, DELETE, UPDATE, GRANT or fixed numeric primary keys.
SET NAMES utf8mb4;
SET time_zone = '+00:00';
USE component_inspection;
START TRANSACTION;
SET @test_time = UTC_TIMESTAMP(6) - INTERVAL 5 SECOND;

INSERT INTO work_orders
  (name, recipe_version, started_at, created_at, ended_at, status, request_id, payload_hash)
VALUES
  ('[가상] MCP3008 API·MFC 조회 시험 / 실제 생산 아님', 'simulation-read-test-v1',
   @test_time, @test_time, @test_time + INTERVAL 5 SECOND, 'COMPLETED',
   'sim-api-mfc-mcp-20261020-order-v1', SHA2('sim-api-mfc-mcp-20261020-order-v1', 256));
SET @test_order_id = LAST_INSERT_ID();

INSERT INTO passages
  (work_order_id, component_type, created_at, final_judgment, final_policy_version,
   finalization_source, finalized_at, finalization_request_id, finalization_payload_hash,
   request_id, payload_hash)
VALUES
  (@test_order_id, 'MCP3008', @test_time, 'NG', 'simulation-read-test-v1', 'SIMULATOR',
   @test_time + INTERVAL 4 SECOND, 'sim-api-mfc-mcp-20261020-final-v1',
   SHA2('sim-api-mfc-mcp-20261020-final-v1', 256),
   'sim-api-mfc-mcp-20261020-passage-v1', SHA2('sim-api-mfc-mcp-20261020-passage-v1', 256));
SET @test_passage_id = LAST_INSERT_ID();

INSERT INTO inspection_results
  (passage_id, position, inspection_item, judgment, criteria_version, source,
   confidence, measurements, image_path, inspected_at, received_at, request_id, payload_hash)
VALUES
  (@test_passage_id, 'TOP', 'COMPONENT_CLASSIFICATION', 'OK', 'simulation-read-test-v1', 'SIMULATOR',
   NULL, '{"simulated":true,"test_case":"api-mfc-read-left-pins-3-6","planned_method":"YOLO","predicted_component":"MCP3008"}',
   NULL, @test_time + INTERVAL 1 SECOND, @test_time + INTERVAL 1 SECOND,
   'sim-api-mfc-mcp-20261020-top-v1', SHA2('sim-api-mfc-mcp-20261020-top-v1', 256));

INSERT INTO inspection_results
  (passage_id, position, inspection_item, judgment, criteria_version, source,
   confidence, measurements, image_path, inspected_at, received_at, request_id, payload_hash)
VALUES
  (@test_passage_id, 'LEFT', 'MISSING_CHECK', 'NG', 'simulation-read-test-v1', 'SIMULATOR',
   NULL, '{"simulated":true,"test_case":"api-mfc-read-left-pins-3-6","planned_method":"OpenCV"}',
   NULL, @test_time + INTERVAL 2 SECOND, @test_time + INTERVAL 2 SECOND,
   'sim-api-mfc-mcp-20261020-left-v1', SHA2('sim-api-mfc-mcp-20261020-left-v1', 256));
SET @test_left_id = LAST_INSERT_ID();

INSERT INTO inspection_results
  (passage_id, position, inspection_item, judgment, criteria_version, source,
   confidence, measurements, image_path, inspected_at, received_at, request_id, payload_hash)
VALUES
  (@test_passage_id, 'RIGHT', 'MISSING_CHECK', 'OK', 'simulation-read-test-v1', 'SIMULATOR',
   NULL, '{"simulated":true,"test_case":"api-mfc-read-left-pins-3-6","planned_method":"OpenCV"}',
   NULL, @test_time + INTERVAL 3 SECOND, @test_time + INTERVAL 3 SECOND,
   'sim-api-mfc-mcp-20261020-right-v1', SHA2('sim-api-mfc-mcp-20261020-right-v1', 256));

INSERT INTO defect_details
  (inspection_result_id, defect_type, location, pin_number, measurements)
VALUES
  (@test_left_id, 'PIN_MISSING', '[가상] LEFT', 3, '{"simulated":true,"test_case":"api-mfc-read-left-pins-3-6"}'),
  (@test_left_id, 'PIN_MISSING', '[가상] LEFT', 6, '{"simulated":true,"test_case":"api-mfc-read-left-pins-3-6"}');

COMMIT;
