#!/usr/bin/env bash
# Checks that the disc burns and its manifest carries [touch_pad] with exactly the groups face, menu, sticks, triggers.
#
#   tests/check-touch-pad.sh [DISC_DIR]   default DISC_DIR: the repo above tests/
#
# The burn runs on a copy in a temp dir, so the disc stays clean; the temp dir is removed on exit.
# Environment: MPPC_ROOT, the console checkout. Default: if the disc is reached through a console's
# mppcdiscs/ shelf, the checkout above that shelf; otherwise the sibling ../3dmppc-polymer of the disc.
set -euo pipefail

TEST_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DISC_DIR="$(cd "${1:-$TEST_DIR/..}" && pwd)"
WANT="face menu sticks triggers"

if [[ -z "${MPPC_ROOT:-}" ]]; then
    if [[ "$DISC_DIR" == */mppcdiscs/* ]]; then
        MPPC_ROOT="${DISC_DIR%/mppcdiscs/*}"
    else
        MPPC_ROOT="$DISC_DIR/../3dmppc-polymer"
    fi
fi
if [[ ! -d "$MPPC_ROOT" ]]; then
    echo "FAIL: console checkout not found: $MPPC_ROOT (set MPPC_ROOT)"
    exit 1
fi
MPPC_ROOT="$(cd "$MPPC_ROOT" && pwd)"

BURNER="$MPPC_ROOT/build-dev/pconsole/mppcburner"
BAKERS="$MPPC_ROOT/build-dev/pconsole"
if [[ ! -x "$BURNER" ]]; then
    echo "FAIL: burner not found: $BURNER"
    exit 1
fi

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

mkdir "$TMP/disc"
(cd "$DISC_DIR" && tar --exclude=./.git --exclude=./build --exclude=./.claude -cf - .) | (cd "$TMP/disc" && tar -xf -)

if ! "$BURNER" build "$TMP/disc" -o "$TMP/disc.mppcdisc" --baker "$BAKERS" >"$TMP/build.log" 2>&1; then
    echo "FAIL: mppcburner build failed"
    cat "$TMP/build.log"
    exit 1
fi

if ! "$BURNER" inspect "$TMP/disc.mppcdisc" >"$TMP/inspect.txt" 2>"$TMP/inspect.err"; then
    echo "FAIL: mppcburner inspect failed"
    cat "$TMP/inspect.err"
    exit 1
fi

# The section runs from its header to the next header at column 0.
SECTION="$(awk '/^\[touch_pad\]$/ {f = 1; next} /^\[/ {f = 0} f' "$TMP/inspect.txt")"

if ! grep -q '^\[touch_pad\]$' "$TMP/inspect.txt"; then
    echo "FAIL: no [touch_pad] section in inspect output"
    echo "section headers in the manifest:"
    grep -n '^\[' "$TMP/inspect.txt" || echo "(none)"
    exit 1
fi

if ! printf '%s\n' "$SECTION" | grep -q '^show = \['; then
    echo "FAIL: [touch_pad] has no show list"
    printf '%s\n' "$SECTION"
    exit 1
fi

GOT="$(printf '%s\n' "$SECTION" | { grep -o '"[^"]*"' || true; } | tr -d '"' | sort | paste -sd' ' -)"
if [ "$GOT" != "$WANT" ]; then
    echo "FAIL: [touch_pad] show is '$GOT', want '$WANT'"
    printf '%s\n' "$SECTION"
    exit 1
fi

echo "PASS: [touch_pad] show = $GOT"
