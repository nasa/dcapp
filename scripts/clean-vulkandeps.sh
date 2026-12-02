#!/usr/bin/env bash
# remove every vulkandeps version scripts/get-vulkan.sh installed (~/.local/share/dcapp/vulkandeps,
# or under $XDG_DATA_HOME if set). the next make downloads the pinned version again.
# doesn't touch a VULKAN_SDK you installed yourself.
set -euo pipefail

ROOT="${XDG_DATA_HOME:-$HOME/.local/share}/dcapp/vulkandeps"

if [ ! -d "$ROOT" ]; then
    echo "clean-vulkandeps: nothing installed in $ROOT"
    exit 0
fi

for dir in "$ROOT"/*/; do
    [ -d "$dir" ] && echo "removing $dir"
done
rm -rf "$ROOT"
rmdir "$(dirname "$ROOT")" 2>/dev/null || true # the dcapp folder, if nothing else is in it
