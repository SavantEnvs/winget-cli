#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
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

# Known-answer suites built by build.sh with normal flags, ported from upstream's Catch2 cases:
#   pure_selftest     — src/AppInstallerCLITests/Archive.cpp (pure zip scan verdicts)
#   versions_selftest — src/AppInstallerCLITests/Versions.cpp (version ordering / parts)
#   msi_selftest      — src/AppInstallerCLITests/MsiExecArguments.cpp (msiexec switch parsing)
#   yaml_selftest     — YAML::Load known answers (mapping, sequence, alias, BOM/encodings, errors)
# Each case prints PASS/FAIL with the expected vs actual value; a neutered binary prints nothing,
# so its expected cases count as failed.
OUTDIR="$SRC/mayhem/out"
total_pass=0; total_fail=0

# run_suite <expected cases> <runner> [args...]
run_suite() {
  local expected="$1" runner="$2"; shift 2
  local out rc passed failed missing
  if [ ! -x "$runner" ]; then
    echo "test.sh: $runner missing — run mayhem/build.sh first" >&2
    total_fail=$(( total_fail + expected )); return
  fi
  out="$("$runner" "$@" 2>&1)"; rc=$?
  echo "$out"
  passed=$(printf '%s\n' "$out" | grep -c '^PASS ' || true)
  failed=$(printf '%s\n' "$out" | grep -c '^FAIL ' || true)
  missing=$(( expected - passed - failed ))
  [ "$missing" -gt 0 ] && failed=$(( failed + missing ))
  [ "$rc" -ne 0 ] && [ "$failed" -eq 0 ] && failed=1
  total_pass=$(( total_pass + passed )); total_fail=$(( total_fail + failed ))
}

run_suite 7 "$OUTDIR/pure_selftest" "$SRC/src/AppInstallerCLITests/TestData/TestZip.zip" \
    "$SRC/mayhem/pure_zip/testsuite/deflated.zip" "$SRC/mayhem/pure_zip/testsuite/stored2.zip"
run_suite 21 "$OUTDIR/versions_selftest"
run_suite 9 "$OUTDIR/yaml_selftest"
run_suite 23 "$OUTDIR/msi_selftest"

emit_ctrf "winget-selftests" "$total_pass" "$total_fail" 0
