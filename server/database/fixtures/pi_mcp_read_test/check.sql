-- Return one TSV row: <actual passage ID> <1 if all expected details match>.
SET @read_test_id = (
  SELECT id FROM passages WHERE request_id='sim-api-mfc-mcp-20261020-passage-v1'
);
SELECT @read_test_id,
  (@read_test_id IS NOT NULL
   AND (SELECT COUNT(*) FROM passages p JOIN work_orders w ON w.id=p.work_order_id
        WHERE p.id=@read_test_id AND p.component_type='MCP3008' AND p.final_judgment='NG'
          AND p.finalization_source='SIMULATOR'
          AND w.request_id='sim-api-mfc-mcp-20261020-order-v1' AND w.status='COMPLETED')=1
   AND (SELECT COUNT(*) FROM inspection_results WHERE passage_id=@read_test_id)=3
   AND (SELECT COUNT(*) FROM inspection_results WHERE passage_id=@read_test_id
        AND position='TOP' AND inspection_item='COMPONENT_CLASSIFICATION' AND judgment='OK'
        AND source='SIMULATOR' AND image_path IS NULL)=1
   AND (SELECT COUNT(*) FROM inspection_results WHERE passage_id=@read_test_id
        AND position='LEFT' AND inspection_item='MISSING_CHECK' AND judgment='NG'
        AND source='SIMULATOR' AND image_path IS NULL)=1
   AND (SELECT COUNT(*) FROM inspection_results WHERE passage_id=@read_test_id
        AND position='RIGHT' AND inspection_item='MISSING_CHECK' AND judgment='OK'
        AND source='SIMULATOR' AND image_path IS NULL)=1
   AND (SELECT COUNT(*) FROM defect_details d JOIN inspection_results i ON i.id=d.inspection_result_id
        WHERE i.passage_id=@read_test_id)=2
   AND (SELECT COUNT(DISTINCT d.pin_number) FROM defect_details d
        JOIN inspection_results i ON i.id=d.inspection_result_id
        WHERE i.passage_id=@read_test_id AND i.position='LEFT'
          AND d.defect_type='PIN_MISSING' AND d.pin_number IN (3,6))=2
  ) AS fixture_matches;
