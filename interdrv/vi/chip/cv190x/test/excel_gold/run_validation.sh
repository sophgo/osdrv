#!/bin/bash
# run_validation.sh — End-to-end C-test vs Excel-gold comparison
#
# Usage: ./run_validation.sh [input_config.json]
#
# Runs the C test (vi_tile_calc_test) and the Excel reader (excel_reader.py)
# with the SAME input config, then diffs the JSON outputs module-by-module.
# Exit 0 if all match, 1 if any mismatch.
set -e
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
TEST_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
SDK_TOP="$(cd "$TEST_DIR/../../.." && pwd)"
export SDK_TOP

CONFIG="${1:-$SCRIPT_DIR/default_config.json}"

echo "=== Build C test ==="
cd "$TEST_DIR"
make 2>&1 | grep -iE 'error' || true

echo "=== Run C test (--dump-json) ==="
"$TEST_DIR/vi_tile_calc_test" --config "$CONFIG" --dump-json /tmp/c_result.json

echo "=== Run Excel reader ==="
python3 "$SCRIPT_DIR/excel_reader.py" --config "$CONFIG" --output /tmp/xl_result.json 2>&1 | grep -v 'it/s'

echo "=== Compare (module-by-module) ==="
python3 "$SCRIPT_DIR/compare.py" --c /tmp/c_result.json --xl /tmp/xl_result.json
RC=$?
exit $RC
