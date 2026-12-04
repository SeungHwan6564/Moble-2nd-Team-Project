#!/usr/bin/env bash
# Read-only audit. Writes a local report, not database records.
set -euo pipefail
umask 077

audit_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
audit_sql="$audit_dir/check.sql"
[[ -r "$audit_sql" ]] || { printf 'ERROR: check.sql is missing.\n' >&2; exit 1; }

sudo -v
[[ "$(sudo docker inspect --format '{{.State.Running}}' component-mysql)" == true ]] || {
  printf 'ERROR: component-mysql is not running. No service was started.\n' >&2
  exit 1
}
sudo docker exec component-mysql test -r /run/secrets/mysql-root-password

audit_report="$(mktemp "$HOME/component_db_audit_20261021_XXXXXX.txt")"
{
  printf 'Component inspection DB audit / READ ONLY\n'
  printf 'UTC started: %s\n' "$(date -u '+%Y-%m-%dT%H:%M:%SZ')"
  printf 'Container: component-mysql\n'
  printf '\nPublished Docker ports (configuration, not a PC reachability test):\n'
  sudo docker port component-mysql
  printf '\nSQL audit results:\n'
} > "$audit_report"

if sudo docker exec -i component-mysql bash -c '
  exec mysql --defaults-extra-file=<(printf "[client]\npassword=%s\n" "$(cat /run/secrets/mysql-root-password)") \
    -u root --default-character-set=utf8mb4 --batch --raw --database=component_inspection
' < "$audit_sql" >> "$audit_report" 2>&1; then
  printf '\nUTC finished: %s\nSQL execution: COMPLETE\n' "$(date -u '+%Y-%m-%dT%H:%M:%SZ')" >> "$audit_report"
  printf '\nSQL audit finished. This does not mean all checks passed.\n'
  printf 'REPORT: %s\n' "$audit_report"
  printf 'Database/schema/data/accounts/privileges were not changed.\n'
  printf 'Send this report for review; do not send credential files.\n'
else
  printf '\nSQL execution: INCOMPLETE\n' >> "$audit_report"
  printf 'ERROR: SQL audit stopped. Partial report: %s\n' "$audit_report" >&2
  tail -n 8 "$audit_report" >&2
  exit 1
fi
