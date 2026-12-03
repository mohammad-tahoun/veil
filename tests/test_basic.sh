#!/usr/bin/env bash
set -euo pipefail

BIN="${1:-./veil}"

"$BIN" --help | grep -q "Usage: veil"
"$BIN" --version | grep -q "veil 0.1.0"

set +e
"$BIN" --unknown-flag >/dev/null 2>&1
rc_unknown=$?
"$BIN" >/dev/null 2>&1
rc_nocmd=$?
set -e

if [[ "$rc_unknown" -ne 2 ]]; then
    echo "FAIL: expected exit code 2 for unknown flag, got $rc_unknown" >&2
    exit 1
fi

if [[ "$rc_nocmd" -ne 2 ]]; then
    echo "FAIL: expected exit code 2 when no command given, got $rc_nocmd" >&2
    exit 1
fi

echo "Milestone 1 CLI tests passed."
