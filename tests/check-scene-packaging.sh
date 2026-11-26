#!/usr/bin/env bash
# Checks native scene packaging with and without a local editor draft.
# Usage: tests/check-scene-packaging.sh [DRAFT] (defaults to a legacy fixture).
# Set MPPC_ROOT to the console checkout if it is not beside the disc or above mppcdiscs/.
set -euo pipefail

DISC_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ -z "${MPPC_ROOT:-}" ]]; then
    if [[ "$DISC_DIR" == */mppcdiscs/* ]]; then
        MPPC_ROOT="${DISC_DIR%/mppcdiscs/*}"
    else
        MPPC_ROOT="$DISC_DIR/../3dmppc-polymer"
    fi
fi
BAKERS="$MPPC_ROOT/build-dev/pconsole"
INSPECTOR="$BAKERS/mppcinspector"
BURNER="$BAKERS/mppcburner"
WANT=$'factory.scene.toml\nhome.scene.toml\nstreet.scene.toml'

for tool in "$INSPECTOR" "$BURNER"; do
    if [[ ! -x "$tool" ]]; then
        echo "FAIL: missing $tool (check MPPC_ROOT)" >&2
        exit 1
    fi
done

TMP="$(mktemp -d "$DISC_DIR/.scene-packaging.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT

check_packaging() {
    local variant="$1" disc="$2"
    local image="$TMP/$variant.mppcdisc" log="$TMP/$variant.log" got
    local failed=0

    if "$INSPECTOR" "$disc" >"$log" 2>&1 && grep -qE '^0 error\(s\),' "$log"; then
        echo "PASS [$variant]: mppcinspector reports 0 errors"
    else
        echo "FAIL [$variant]: mppcinspector must report 0 errors" >&2
        cat "$log" >&2
        failed=1
    fi

    if ! "$BURNER" build "$disc" -o "$image" --baker "$BAKERS" >"$log" 2>&1 || [[ ! -s "$image" ]]; then
        echo "FAIL [$variant]: mppcburner must create a native .mppcdisc" >&2
        cat "$log" >&2
        return 1
    fi
    if ! "$BURNER" inspect "$image" >"$log"; then
        echo "FAIL [$variant]: mppcburner cannot read the native image" >&2
        return 1
    fi

    got="$(awk -F '\t' '/^\[entries\]$/ { entries = 1; next } /^\[/ { entries = 0 } entries && $1 ~ /\.scene\.toml$/ { print $1 }' "$log" | LC_ALL=C sort)"
    if [[ "$got" != "$WANT" ]]; then
        echo "FAIL [$variant]: expected exactly the three gameplay scenes in the native image" >&2
        diff -u <(printf '%s\n' "$WANT") <(printf '%s\n' "$got") >&2 || true
        return 1
    fi
    echo "PASS [$variant]: native .mppcdisc contains exactly factory, home and street"
    return "$failed"
}

mkdir "$TMP/clean"
cp -R "$DISC_DIR"/{disc.toml,assets,data,scenes,scripts,src} "$TMP/clean/"
rm -f "$TMP/clean/scenes/main.scene.toml"
cp -R "$TMP/clean" "$TMP/with-draft"
if [[ $# -gt 0 ]]; then
    cp "$1" "$TMP/with-draft/scenes/main.scene.toml"
else
    cat >"$TMP/with-draft/scenes/main.scene.toml" <<'DRAFT'
[scene]
format = 1

[[object]]
id = "00000001"
name = "Draft camera"
kind = "camera"
position = [0, 0, 0]
DRAFT
fi

check_packaging clean "$TMP/clean"
check_packaging with-draft "$TMP/with-draft"
