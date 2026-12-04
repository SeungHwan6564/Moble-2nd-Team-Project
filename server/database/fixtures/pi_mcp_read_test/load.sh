#!/usr/bin/env bash
# Creates only one synthetic MCP passage (7 rows); leaves schema/users unchanged.
set -Eeuo pipefail
trap 'printf "STOP: failed at line %s. Send the error; do not delete/reset existing records. A committed fixture may already exist and can be verified by re-running this script.\n" "$LINENO" >&2' ERR
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
sha256sum --check --status checksums.txt
sudo -v
stop() { printf 'STOP: %s\n' "$*" >&2; exit 1; }
client_file="$HOME/.config/component-inspection/inspection-test.cnf"
[[ -s "$client_file" ]] || stop 'The existing inspection_test client file is missing.'
exec 9> "$HOME/.config/component-inspection/mcp-read-test.lock"
flock -n 9 || stop 'Another copy of this loader is running.'

admin() {
  sudo docker exec -i component-mysql bash -c '
    exec mysql --defaults-extra-file=<(printf "[client]\npassword=%s\n" "$(cat /run/secrets/mysql-root-password)") \
      -u root --default-character-set=utf8mb4 --database=component_inspection "$@"
  ' bash "$@"
}
scalar() { admin --batch --skip-column-names --execute "$1"; }
reader() {
  sudo docker run --rm -i --network host \
    --mount "type=bind,source=$client_file,target=/run/secrets/inspection-test.cnf,readonly" \
    mysql:8.4 mysql --defaults-extra-file=/run/secrets/inspection-test.cnf \
      --default-character-set=utf8mb4 "$@"
}

[[ "$(sudo docker port component-mysql 3306)" == '127.0.0.1:3306' ]] || stop 'Unexpected DB publication address/port.'
[[ "$(scalar 'SELECT VERSION();')" == 8.4.* ]] || stop 'Expected the installed MySQL 8.4.'
tables=(alert_actions alert_rules alerts defect_details equipment_events inspection_results passages sort_results work_orders)
actual="$(scalar "SELECT table_name FROM information_schema.tables WHERE table_schema=DATABASE() ORDER BY table_name;")"
[[ "$actual" == "$(printf '%s\n' "${tables[@]}")" ]] || stop 'Expected exactly the existing nine tables.'
[[ "$(scalar 'SELECT COUNT(*) FROM information_schema.columns WHERE table_schema=DATABASE();')" == 105 ]] || stop 'Expected 105 columns.'
# Confirm the dedicated read account works before writing the fixture.
[[ "$(reader --batch --skip-column-names --execute 'SELECT 1;')" == 1 ]] || stop 'Read-account connection failed.'

existing="$(scalar "SELECT COUNT(*) FROM passages WHERE request_id='sim-api-mfc-mcp-20261020-passage-v1';")"
if [[ "$existing" == 0 ]]; then
  # This initial read test was authorized for the empty Pi DB. Refuse to mix it
  # into records that may have arrived since the previous user confirmation.
  for table in "${tables[@]}"; do
    [[ "$(scalar "SELECT COUNT(*) FROM \`$table\`;")" == 0 ]] || stop 'Other records exist. Nothing was added, updated or deleted.'
  done
  printf 'Adding one clearly marked simulated MCP3008 passage...\n'
  admin < fixture.sql
else
  [[ "$existing" == 1 ]] || stop 'Unexpected duplicate fixture marker.'
  printf 'The test passage already exists; verifying without inserting again.\n'
fi

verification="$(reader --batch --skip-column-names < check.sql)"
[[ "$verification" =~ ^[0-9]+$'\t'1$ ]] || stop 'Read-account verification did not match the agreed MCP test case.'
passage_id="${verification%%$'\t'*}"

{
  printf 'SIMULATION ONLY - not actual detection/production data.\n'
  reader --batch --execute "SELECT CURRENT_USER() AS read_account, VERSION() AS mysql_version, DATABASE() AS database_name;
    SELECT id AS passage_id, component_type, final_judgment, finalization_source FROM passages WHERE id=$passage_id;
    SELECT i.position, i.inspection_item, i.judgment,
           COALESCE(GROUP_CONCAT(d.pin_number ORDER BY d.pin_number SEPARATOR ','), '-') AS missing_pins,
           i.source, i.image_path
    FROM inspection_results i LEFT JOIN defect_details d ON d.inspection_result_id=i.id
    WHERE i.passage_id=$passage_id
    GROUP BY i.id, i.position, i.inspection_item, i.judgment, i.source, i.image_path
    ORDER BY FIELD(i.position,'TOP','LEFT','RIGHT');"
  printf '\nSUCCESS: MCP read-test fixture verified through inspection_test TCP connection.\n'
  printf 'PASSAGE_ID=%s\n' "$passage_id"
  printf 'Expected: MCP3008; TOP OK; LEFT NG (pins 3,6); RIGHT OK; final NG.\n'
  printf 'Fixture rows: work_orders 1 + passages 1 + inspection_results 3 + defect_details 2 = 7 rows.\n'
  printf 'Tables/schema/users/privileges were not changed; inspection_test remains SELECT-only.\n'
  printf 'Images are not prepared; image_path is NULL.\n'
  printf 'API next: GET /api/v1/database/health\n'
  printf 'API next: GET /api/v1/passages/%s\n' "$passage_id"
  printf 'API next: GET /api/v1/mfc/inspections/%s\n' "$passage_id"
  printf 'API and MFC responses have not been tested by this loader.\n'
} | tee result.txt
