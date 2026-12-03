#!/usr/bin/env bash
set -euo pipefail

BIN="$(realpath "${1:-./veil}")"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

# 1. CLI flags & exit codes
"$BIN" --help | grep -q "Usage: veil"
"$BIN" --version | grep -q "veil 0.1.0"

set +e
"$BIN" --unknown-flag >/dev/null 2>&1
rc_unknown=$?
"$BIN" >/dev/null 2>&1
rc_nocmd=$?
"$BIN" -d "$WORK" sh -c 'exit 42' >/dev/null 2>&1
rc_exit=$?
set -e

[[ "$rc_unknown" -eq 2 ]]
[[ "$rc_nocmd" -eq 2 ]]
[[ "$rc_exit" -eq 42 ]]

# 2. Dry-run discards changes
echo "keep me" > "$WORK/keep.txt"
"$BIN" -d "$WORK" --dry-run rm -f "$WORK/keep.txt" >/dev/null
[[ -f "$WORK/keep.txt" ]]

# 3. Create + Modify + Nested dirs + Symlink with --yes
"$BIN" -d "$WORK" --yes sh -c '
    echo "new content" > created.txt
    echo "updated" > keep.txt
    mkdir -p sub/nested
    echo "inside" > sub/nested/file.txt
    ln -s created.txt link.txt
' >/dev/null

[[ -f "$WORK/created.txt" ]]
[[ "$(cat "$WORK/keep.txt")" == "updated" ]]
[[ "$(cat "$WORK/sub/nested/file.txt")" == "inside" ]]
[[ -L "$WORK/link.txt" ]]

# 4. Replace directory (opaque dir) + delete file
"$BIN" -d "$WORK" --yes sh -c '
    rm -rf sub
    mkdir sub
    echo "fresh" > sub/new.txt
    rm -f created.txt
' >/dev/null

[[ ! -e "$WORK/created.txt" ]]
[[ ! -e "$WORK/sub/nested" ]]
[[ "$(cat "$WORK/sub/new.txt")" == "fresh" ]]

echo "All veil integration tests passed!"
