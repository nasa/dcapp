#!/usr/bin/env bash
# find a usable vulkan sdk for the linux build and print its path (the dir holding include/ and lib/)
#
#   1. $VULKAN_SDK, if set and it has everything pilotlight links and the same vulkan major.minor
#   2. ~/.local/share/dcapp/vulkandeps/<version pinned in scripts/vulkandeps.txt> ($XDG_DATA_HOME if set)
#   3. download the pinned vulkandeps release into that same folder, checking its sha256
#
#   scripts/get-vulkan.sh [vulkandeps-<version>-linux-x86_64.tar.xz]
#       with an archive, install it instead of downloading (for machines without internet)
#   scripts/get-vulkan.sh --find
#       only steps 1 and 2, never downloads (scripts/env.sh uses this)
#
# messages go to stderr; only the path goes to stdout, so the Makefile can capture it
set -euo pipefail
FIND=0
ARCHIVE=""
if [ "${1:-}" = "--find" ]; then
    FIND=1
else
    ARCHIVE="${1:-}"
fi

DCAPP_HOME="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PIN="$DCAPP_HOME/scripts/vulkandeps.txt"
VERSION="$(awk '$1=="version"{print $2}' "$PIN")"
SHA256="$(awk '$1=="sha256"{print $2}' "$PIN")"
URL="$(awk '$1=="url"{print $2}' "$PIN")"
ROOT="${XDG_DATA_HOME:-$HOME/.local/share}/dcapp/vulkandeps"
DEFAULT="$ROOT/$VERSION/x86_64"

log() { echo "get-vulkan: $*" >&2; }

REQUIRED=(include/vulkan/vulkan_core.h include/shaderc/shaderc.h include/spirv_cross/spirv_cross_c.h
          lib/libvulkan.so lib/libshaderc_combined.a lib/libspirv-cross-c.a lib/libspirv-cross-core.a)

# prints the first file pilotlight needs that $1 is missing; empty if it has them all
missing() {
    for f in "${REQUIRED[@]}"; do
        [ -e "$1/$f" ] || { echo "$f"; return; }
    done
}

# "1.4" from VK_HEADER_VERSION_COMPLETE in $1's vulkan_core.h
api_version() {
    sed -n 's/^#define VK_HEADER_VERSION_COMPLETE VK_MAKE_API_VERSION(0, *\([0-9]*\), *\([0-9]*\),.*/\1.\2/p' \
        "$1/include/vulkan/vulkan_core.h"
}

# 1. the user's own sdk (LunarG's tarball has include/ and lib/ under x86_64/)
if [ -n "${VULKAN_SDK:-}" ] && [ -z "$ARCHIVE" ]; then
    have=""
    for dir in "$VULKAN_SDK" "$VULKAN_SDK/x86_64"; do
        [ -d "$dir" ] && [ -z "$(missing "$dir")" ] || continue
        want="${VERSION%.*.*}"
        have="$(api_version "$dir")"
        if [ "$have" = "$want" ]; then
            echo "$dir"
            exit 0
        fi
        log "ignoring VULKAN_SDK=$VULKAN_SDK: it's vulkan $have, dcapp needs $want"
        break
    done
    [ -n "$have" ] || log "ignoring VULKAN_SDK=$VULKAN_SDK: missing $(missing "$VULKAN_SDK")"
fi

# 2. the pinned version in its default location
if [ -d "$DEFAULT" ] && [ -z "$ARCHIVE" ]; then
    m="$(missing "$DEFAULT")"
    if [ -z "$m" ]; then
        echo "$DEFAULT"
        exit 0
    fi
    log "$DEFAULT is missing $m; remove it and rerun to download it again"
    exit 1
fi

if [ "$FIND" = 1 ]; then
    log "no usable vulkan sdk; run make or scripts/get-vulkan.sh to install vulkandeps $VERSION"
    exit 1
fi

# 3. download the pinned release (or install the archive given on the command line)
if [ -n "$ARCHIVE" ] && [ -e "$DEFAULT" ]; then
    log "$ROOT/$VERSION already exists; remove it first to reinstall"
    exit 1
fi
mkdir -p "$ROOT"
tmp="$(mktemp -d "$ROOT/.download.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT

if [ -n "$ARCHIVE" ]; then
    log "installing $ARCHIVE into $ROOT/$VERSION"
    cp "$ARCHIVE" "$tmp/vulkandeps.tar.xz"
else
    log "downloading vulkandeps $VERSION into $ROOT/$VERSION"
    if ! curl -fsSL --retry 3 --connect-timeout 15 -o "$tmp/vulkandeps.tar.xz" "$URL"; then
        cat >&2 <<EOF

error: couldn't download the Vulkan SDK dcapp needs (vulkandeps $VERSION)
       $URL

  without internet access, install it by hand:
    1. on a machine with internet, download the file above
    2. copy it to this machine and run:
         scripts/get-vulkan.sh <path to $(basename "$URL")>
    3. rerun make

  or use your own Vulkan ${VERSION%.*.*} SDK (https://vulkan.lunarg.com/sdk/home)
  by setting VULKAN_SDK to it.

EOF
        exit 1
    fi
fi

got="$(sha256sum "$tmp/vulkandeps.tar.xz" | awk '{print $1}')"
if [ "$got" != "$SHA256" ]; then
    log "sha256 mismatch for $URL"
    log "  expected $SHA256 (scripts/vulkandeps.txt)"
    log "  got      $got"
    exit 1
fi

tar -C "$tmp" -xJf "$tmp/vulkandeps.tar.xz"
m="$(missing "$tmp/$VERSION/x86_64")"
if [ -n "$m" ]; then
    log "downloaded archive is missing $m"
    exit 1
fi

# move into place last, so an interrupted download never leaves a half-extracted sdk behind
mv "$tmp/$VERSION" "$ROOT/$VERSION"
log "installed $DEFAULT"
echo "$DEFAULT"
