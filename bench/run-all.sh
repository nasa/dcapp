#!/usr/bin/env bash
# Run every bench scene with bench/run.sh into one results folder.
#
#   bench/run-all.sh [--frames N] [--runs N]
#
# Writes bench/results/<commit>-<date>/ with metadata.txt, summary.txt and a folder per scene.
set -e

BENCH_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DCAPP_HOME="$(cd "$BENCH_DIR/.." && pwd)"

COMMIT="$(git -C "$DCAPP_HOME" rev-parse --short HEAD)"
if [ -n "$(git -C "$DCAPP_HOME" status --porcelain --untracked-files=no)" ]; then COMMIT="$COMMIT-dirty"; fi
OUT="$BENCH_DIR/results/$COMMIT-$(date +%Y-%m-%d-%H%M)"
mkdir -p "$OUT"

# frequency scaling adds noise; say so rather than refuse to run
GOVERNOR="$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null || echo unknown)"
if [ "$GOVERNOR" != "performance" ]; then
    echo "warning: cpu governor is '$GOVERNOR', not 'performance'" >&2
fi

{
    echo "date:        $(date -Iseconds)"
    echo "dcapp:       $COMMIT"
    echo "pilotlight:  $(git -C "$DCAPP_HOME/pilotlight" rev-parse --short HEAD)"
    echo "build:       $(ls "$DCAPP_HOME"/pilotlight/out/.pilotlight-*.stamp 2>/dev/null | sed 's/.*\.pilotlight-\(.*\)\.stamp/\1/' | tr '\n' ' ')"
    echo "arguments:   ${*:-(defaults)}"
    echo "os:          $(. /etc/os-release 2>/dev/null && echo "$PRETTY_NAME")"
    echo "kernel:      $(uname -r)"
    echo "cpu:         $(lscpu 2>/dev/null | sed -n 's/^Model name: *//p' | head -1)"
    echo "governor:    $GOVERNOR"
    echo "gpu:"
    if command -v vulkaninfo > /dev/null; then
        vulkaninfo --summary 2>/dev/null | grep -E "deviceName|driverName|driverInfo" | sed 's/^ */    /'
    else
        lspci 2>/dev/null | grep -iE "vga|3d|display" | sed 's/^/    /'
    fi
} > "$OUT/metadata.txt"

FAILED=()
for scene in "$BENCH_DIR"/scenes/*/scene.xml; do
    "$BENCH_DIR/run.sh" "$scene" --out "$OUT" "$@" || FAILED+=("$(basename "$(dirname "$scene")")")
done

# one file with every scene's table
for summary in "$OUT"/*/summary.txt; do
    echo "== $(basename "$(dirname "$summary")")"
    cat "$summary"
    echo
done > "$OUT/summary.txt"

echo
echo "results: $OUT"
if [ ${#FAILED[@]} -gt 0 ]; then
    echo "failed: ${FAILED[*]}" >&2
    exit 1
fi
