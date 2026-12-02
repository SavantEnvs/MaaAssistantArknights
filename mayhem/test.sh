#!/usr/bin/env bash
# mayhem/test.sh — known-answer checks of MaaCore's C API on the shipped resources (built by build.sh):
# valid copilot / SSS copilot / custom infrast files are accepted, missing or malformed ones are
# rejected, task-list bookkeeping is right. Each check is asserted from the runner's output.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SRC:=/mayhem}"
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

RUNNER="$SRC/mayhem/build-fuzz/maa_selftest"
EXPECTED=(version_nonempty copilot_valid_file_accepted copilot_missing_file_rejected
  copilot_without_filename_rejected unknown_task_type_rejected malformed_params_json_rejected
  fight_task_accepted set_task_params_on_existing_task set_task_params_on_unknown_id_rejected
  infrast_custom_plan_accepted infrast_custom_without_filename_rejected sss_copilot_valid_file_accepted
  tasks_list_counts_accepted_tasks stop_clears_tasks)
if [ ! -x "$RUNNER" ]; then
  echo "missing $RUNNER — run mayhem/build.sh first" >&2
  emit_ctrf maa-selftest 0 "${#EXPECTED[@]}"; exit 1
fi

out="$(TMPDIR="${TMPDIR:-/tmp}" "$RUNNER" "$SRC" 2>/dev/null)"; rc=$?
echo "$out" | grep -E '^(PASS|FAIL|SUMMARY) '
passed=0; failed=0
for t in "${EXPECTED[@]}"; do
  if grep -qx "PASS $t" <<<"$out"; then passed=$((passed+1)); else echo "FAILED: $t"; failed=$((failed+1)); fi
done
[ "$rc" -eq 0 ] || echo "runner exit code $rc"
[ "$rc" -eq 0 ] || [ "$failed" -gt 0 ] || failed=1
emit_ctrf maa-selftest "$passed" "$failed"
