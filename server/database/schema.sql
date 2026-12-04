-- DB structure-only handoff / 2026-10-19 / MySQL 8.2 verified
-- Exactly 9 business tables, 105 columns. No internal tables, rows or credentials.
-- Draft. Create in an empty database. Existing tables are not dropped or overwritten.
SET NAMES utf8mb4;
SET time_zone = '+00:00';
CREATE DATABASE IF NOT EXISTS `component_inspection` /*!40100 DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci */ /*!80016 DEFAULT ENCRYPTION='N' */;
USE `component_inspection`;

-- 불량률 알림 규칙
CREATE TABLE `alert_rules` (
  `id` int NOT NULL AUTO_INCREMENT,
  `code` varchar(64) NOT NULL,
  `name` varchar(100) NOT NULL,
  `component_type` varchar(40) NOT NULL,
  `defect_type` varchar(40) NOT NULL,
  `window_minutes` int NOT NULL,
  `minimum_count` int NOT NULL,
  `threshold_percent` float NOT NULL,
  `undecidable_policy` varchar(16) NOT NULL,
  `enabled` tinyint(1) NOT NULL,
  `inspection_item` varchar(64) DEFAULT NULL,
  `position` varchar(8) DEFAULT NULL,
  `request_id` varchar(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `payload_hash` varchar(64) NOT NULL,
  PRIMARY KEY (`id`),
  UNIQUE KEY `uq_alert_rules_code` (`code`),
  UNIQUE KEY `uq_alert_rules_request_id` (`request_id`),
  CONSTRAINT `ck_alert_rules_policy` CHECK ((`undecidable_policy` in (_utf8mb4'include',_utf8mb4'exclude'))),
  CONSTRAINT `ck_alert_rules_position` CHECK (((`position` is null) or (`position` in (_utf8mb4'TOP',_utf8mb4'LEFT',_utf8mb4'RIGHT')))),
  CONSTRAINT `ck_alert_rules_positive_window` CHECK (((`window_minutes` > 0) and (`minimum_count` > 0))),
  CONSTRAINT `ck_alert_rules_threshold` CHECK (((`threshold_percent` >= 0) and (`threshold_percent` <= 100)))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- 설비 이벤트
CREATE TABLE `equipment_events` (
  `device` varchar(64) NOT NULL,
  `event_type` varchar(40) NOT NULL,
  `level` varchar(16) NOT NULL,
  `message` varchar(500) NOT NULL,
  `process_stage` varchar(64) DEFAULT NULL,
  `sensor_state` json DEFAULT NULL,
  `motor_state` json DEFAULT NULL,
  `servo_state` json DEFAULT NULL,
  `error_code` varchar(64) DEFAULT NULL,
  `occurred_at` datetime(6) NOT NULL,
  `source` varchar(64) NOT NULL,
  `id` int NOT NULL AUTO_INCREMENT,
  `request_id` varchar(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `payload_hash` varchar(64) NOT NULL,
  PRIMARY KEY (`id`),
  UNIQUE KEY `uq_equipment_events_request_id` (`request_id`),
  KEY `ix_equipment_events_occurred_at` (`occurred_at`),
  KEY `ix_equipment_events_type_occurred` (`event_type`,`occurred_at`),
  CONSTRAINT `ck_equipment_events_level` CHECK ((`level` in (_utf8mb4'INFO',_utf8mb4'WARNING',_utf8mb4'ERROR')))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- 생산 작업
CREATE TABLE `work_orders` (
  `name` varchar(100) NOT NULL,
  `recipe_version` varchar(64) DEFAULT NULL,
  `started_at` datetime(6) NOT NULL,
  `created_at` datetime(6) NOT NULL,
  `id` int NOT NULL AUTO_INCREMENT,
  `request_id` varchar(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `payload_hash` varchar(64) NOT NULL,
  `ended_at` datetime(6) DEFAULT NULL,
  `status` varchar(16) NOT NULL DEFAULT 'RUNNING',
  PRIMARY KEY (`id`),
  UNIQUE KEY `uq_work_orders_request_id` (`request_id`),
  KEY `ix_work_orders_created_at` (`created_at`),
  CONSTRAINT `ck_work_orders_status` CHECK ((`status` in (_utf8mb4'RUNNING',_utf8mb4'COMPLETED',_utf8mb4'CANCELLED'))),
  CONSTRAINT `ck_work_orders_time_order` CHECK (((`ended_at` is null) or (`ended_at` >= `started_at`)))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- 발생 알림
CREATE TABLE `alerts` (
  `id` int NOT NULL AUTO_INCREMENT,
  `rule_id` int NOT NULL,
  `title` varchar(150) NOT NULL,
  `message` varchar(500) NOT NULL,
  `check_guide` varchar(300) NOT NULL,
  `defect_count` int NOT NULL,
  `valid_count` int NOT NULL,
  `defect_rate_percent` float NOT NULL,
  `threshold_percent` float NOT NULL,
  `status` varchar(16) NOT NULL,
  `severity` varchar(16) NOT NULL,
  `window_start` datetime(6) NOT NULL,
  `window_end` datetime(6) NOT NULL,
  `occurred_at` datetime(6) NOT NULL,
  `source` varchar(64) NOT NULL,
  `active_rule_key` varchar(64) DEFAULT NULL,
  `rule_snapshot` json DEFAULT NULL,
  `acknowledged_at` datetime(6) DEFAULT NULL,
  `resolved_at` datetime(6) DEFAULT NULL,
  PRIMARY KEY (`id`),
  UNIQUE KEY `uq_alerts_active_rule_key` (`active_rule_key`),
  KEY `ix_alerts_occurred_at` (`occurred_at`),
  KEY `ix_alerts_rule_id` (`rule_id`),
  KEY `ix_alerts_status_occurred` (`status`,`occurred_at`),
  CONSTRAINT `fk_alerts_rule_id_alert_rules` FOREIGN KEY (`rule_id`) REFERENCES `alert_rules` (`id`) ON DELETE RESTRICT,
  CONSTRAINT `ck_alerts_counts` CHECK (((`defect_count` >= 0) and (`valid_count` >= `defect_count`))),
  CONSTRAINT `ck_alerts_percentages` CHECK (((`defect_rate_percent` >= 0) and (`defect_rate_percent` <= 100) and (`threshold_percent` >= 0) and (`threshold_percent` <= 100))),
  CONSTRAINT `ck_alerts_status` CHECK ((`status` in (_utf8mb4'OPEN',_utf8mb4'ACKNOWLEDGED',_utf8mb4'RESOLVED'))),
  CONSTRAINT `ck_alerts_time_order` CHECK ((`window_end` >= `window_start`))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- 소자 검사 회차
CREATE TABLE `passages` (
  `work_order_id` int NOT NULL,
  `component_type` varchar(40) NOT NULL,
  `created_at` datetime(6) NOT NULL,
  `final_judgment` varchar(16) DEFAULT NULL,
  `final_policy_version` varchar(64) DEFAULT NULL,
  `finalization_source` varchar(64) DEFAULT NULL,
  `finalized_at` datetime(6) DEFAULT NULL,
  `finalization_request_id` varchar(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin DEFAULT NULL,
  `finalization_payload_hash` varchar(64) DEFAULT NULL,
  `id` int NOT NULL AUTO_INCREMENT,
  `request_id` varchar(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `payload_hash` varchar(64) NOT NULL,
  PRIMARY KEY (`id`),
  UNIQUE KEY `uq_passages_request_id` (`request_id`),
  UNIQUE KEY `uq_passages_finalization_request_id` (`finalization_request_id`),
  KEY `ix_passages_component_created` (`component_type`,`created_at`),
  KEY `ix_passages_created_at` (`created_at`),
  KEY `ix_passages_work_order_id` (`work_order_id`),
  CONSTRAINT `fk_passages_work_order_id_work_orders` FOREIGN KEY (`work_order_id`) REFERENCES `work_orders` (`id`) ON DELETE RESTRICT,
  CONSTRAINT `ck_passages_judgment` CHECK (((`final_judgment` is null) or (`final_judgment` in (_utf8mb4'OK',_utf8mb4'NG',_utf8mb4'UNDECIDABLE'))))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- 알림 조치 이력
CREATE TABLE `alert_actions` (
  `alert_id` int NOT NULL,
  `action_type` varchar(16) NOT NULL,
  `actor` varchar(64) NOT NULL,
  `note` varchar(1000) NOT NULL,
  `created_at` datetime(6) NOT NULL,
  `id` int NOT NULL AUTO_INCREMENT,
  `request_id` varchar(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `payload_hash` varchar(64) NOT NULL,
  PRIMARY KEY (`id`),
  UNIQUE KEY `uq_alert_actions_request_id` (`request_id`),
  KEY `ix_alert_actions_alert_id` (`alert_id`),
  CONSTRAINT `fk_alert_actions_alert_id_alerts` FOREIGN KEY (`alert_id`) REFERENCES `alerts` (`id`) ON DELETE RESTRICT,
  CONSTRAINT `ck_alert_actions_action_type` CHECK ((`action_type` in (_utf8mb4'ACKNOWLEDGE',_utf8mb4'NOTE',_utf8mb4'RESOLVE')))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- 위치·항목별 결과
CREATE TABLE `inspection_results` (
  `passage_id` int NOT NULL,
  `position` varchar(8) NOT NULL,
  `inspection_item` varchar(64) NOT NULL,
  `judgment` varchar(16) NOT NULL,
  `criteria_version` varchar(64) NOT NULL,
  `source` varchar(64) NOT NULL,
  `confidence` float DEFAULT NULL,
  `measurements` json DEFAULT NULL,
  `image_path` varchar(1024) DEFAULT NULL,
  `inspected_at` datetime(6) NOT NULL,
  `received_at` datetime(6) NOT NULL,
  `id` int NOT NULL AUTO_INCREMENT,
  `request_id` varchar(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `payload_hash` varchar(64) NOT NULL,
  PRIMARY KEY (`id`),
  UNIQUE KEY `uq_inspection_results_request_id` (`request_id`),
  KEY `ix_inspection_results_inspected_at` (`inspected_at`),
  KEY `ix_inspection_results_passage_position` (`passage_id`,`position`),
  CONSTRAINT `fk_inspection_results_passage_id_passages` FOREIGN KEY (`passage_id`) REFERENCES `passages` (`id`) ON DELETE RESTRICT,
  CONSTRAINT `ck_inspection_results_confidence` CHECK (((`confidence` is null) or ((`confidence` >= 0) and (`confidence` <= 1)))),
  CONSTRAINT `ck_inspection_results_judgment` CHECK ((`judgment` in (_utf8mb4'OK',_utf8mb4'NG',_utf8mb4'UNDECIDABLE'))),
  CONSTRAINT `ck_inspection_results_position` CHECK ((`position` in (_utf8mb4'TOP',_utf8mb4'LEFT',_utf8mb4'RIGHT')))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- 분류·배출 결과
CREATE TABLE `sort_results` (
  `passage_id` int NOT NULL,
  `target_route` varchar(16) NOT NULL,
  `actual_route` varchar(16) DEFAULT NULL,
  `discharge_confirmed` tinyint(1) NOT NULL,
  `completed_at` datetime(6) NOT NULL,
  `source` varchar(64) NOT NULL,
  `id` int NOT NULL AUTO_INCREMENT,
  `request_id` varchar(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  `payload_hash` varchar(64) NOT NULL,
  PRIMARY KEY (`id`),
  UNIQUE KEY `uq_sort_results_request_id` (`request_id`),
  KEY `ix_sort_results_completed_at` (`completed_at`),
  KEY `ix_sort_results_passage_id` (`passage_id`),
  CONSTRAINT `fk_sort_results_passage_id_passages` FOREIGN KEY (`passage_id`) REFERENCES `passages` (`id`) ON DELETE RESTRICT,
  CONSTRAINT `ck_sort_results_confirmed_route` CHECK (((`discharge_confirmed` = 0) or (`actual_route` is not null)))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- 개별 불량 상세
CREATE TABLE `defect_details` (
  `id` int NOT NULL AUTO_INCREMENT,
  `inspection_result_id` int NOT NULL,
  `defect_type` varchar(40) NOT NULL,
  `location` varchar(100) DEFAULT NULL,
  `pin_number` int DEFAULT NULL,
  `measurements` json DEFAULT NULL,
  PRIMARY KEY (`id`),
  KEY `ix_defect_details_defect_type` (`defect_type`),
  KEY `ix_defect_details_inspection_result_id` (`inspection_result_id`),
  CONSTRAINT `fk_defect_details_inspection_result_id_inspection_results` FOREIGN KEY (`inspection_result_id`) REFERENCES `inspection_results` (`id`) ON DELETE RESTRICT,
  CONSTRAINT `ck_defect_details_pin_number` CHECK (((`pin_number` is null) or (`pin_number` > 0)))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
