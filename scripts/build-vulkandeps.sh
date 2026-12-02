#!/usr/bin/env bash
# build the vulkan sdk pieces dcapp needs on linux from source, with whatever toolchain is on
# this machine: Vulkan-Headers, Vulkan-Loader, shaderc (+ glslang, SPIRV-Tools, SPIRV-Headers),
# SPIRV-Cross, and the validation layers, at the tags pinned in scripts/vulkandeps.txt
#
#   scripts/build-vulkandeps.sh            build, then package into build/vulkandeps/
#   scripts/build-vulkandeps.sh --install  also install into ~/.local/share/dcapp/vulkandeps/<version>
#
# needs: git, cmake >= 3.22, a C++17 compiler, python3, xz, X11/xcb/wayland dev headers,
# and ninja (optional). set CC/CXX to pick a compiler, PYTHON to pick a python.
#
# the result runs on this machine's glibc and newer, and its static libs link with this
# machine's compiler and newer. the published 1.4.350.0 release was a one-off assembled on
# rocky 8 instead: shaderc/glslang/SPIRV-Tools/SPIRV-Cross built with stock GCC 8.5 (so rhel8
# can link them), the loader and validation layers with gcc-toolset-14 (they don't build
# with GCC 8). its BUILDINFO.txt has the details.
set -euo pipefail

DCAPP_HOME="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PIN="$DCAPP_HOME/scripts/vulkandeps.txt"
VERSION="$(awk '$1=="version"{print $2}' "$PIN")"
SHADERC_TAG="$(awk '$1=="shaderc"{print $2}' "$PIN")"
TAG="vulkan-sdk-$VERSION"
NAME="vulkandeps-$VERSION-linux-x86_64"

WORK="$DCAPP_HOME/build/vulkandeps"
SRC="$WORK/src"
PREFIX="$WORK/$VERSION/x86_64"
JOBS="$(nproc)"
CXX="${CXX:-c++}"
PYTHON="$(command -v "${PYTHON:-python3}" || true)"

INSTALL=0
[ "${1:-}" = "--install" ] && INSTALL=1

missing=()
for tool in git cmake "$CXX" xz tar; do
    command -v "$tool" >/dev/null || missing+=("$tool")
done
[ -n "$PYTHON" ] || missing+=("${PYTHON:-python3}")
if [ ${#missing[@]} -ne 0 ]; then
    echo "build-vulkandeps: missing ${missing[*]}" >&2
    exit 1
fi
INSTALL_ROOT="${XDG_DATA_HOME:-$HOME/.local/share}/dcapp/vulkandeps"
if [ "$INSTALL" = 1 ] && [ -e "$INSTALL_ROOT/$VERSION" ]; then
    echo "build-vulkandeps: $INSTALL_ROOT/$VERSION already exists; remove it first to reinstall" >&2
    exit 1
fi

GENERATOR=()
command -v ninja >/dev/null && GENERATOR=(-G Ninja)
COMMON=("${GENERATOR[@]}" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX"
        -DCMAKE_PREFIX_PATH="$PREFIX" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_POSITION_INDEPENDENT_CODE=ON
        -DPython3_EXECUTABLE="$PYTHON")

echo "=== vulkandeps $VERSION: $("$CXX" --version | awk 'NR==1'), $(cmake --version | awk 'NR==1'), $("$PYTHON" --version)"
rm -rf "$WORK"
mkdir -p "$SRC"
cd "$SRC"

# clone a tag, note its commit for BUILDINFO.txt, and keep its license files
COMPONENTS=()
clone() {
    git clone -q --depth 1 --branch "$2" "https://github.com/$1" "$3"
    COMPONENTS+=("$(printf '  %-38s %-22s %s' "$1" "$2" "$(git -C "$3" rev-parse HEAD)")")
    mkdir -p "$PREFIX/share/licenses/${1#*/}"
    cp -r "$3"/LICENSE* "$3"/COPYING* "$PREFIX/share/licenses/${1#*/}/" 2>/dev/null || true
}
build() {
    cmake -S "$1" -B "$1/_b" "${COMMON[@]}" "${@:2}"
    cmake --build "$1/_b" -j"$JOBS"
    cmake --install "$1/_b"
}

echo "=== Vulkan-Headers"
clone KhronosGroup/Vulkan-Headers "$TAG" headers
build headers

echo "=== Vulkan-Loader"
WAYLAND=ON
if ! pkg-config --exists wayland-client 2>/dev/null; then
    echo "no wayland-client dev headers; building without wayland support (pilotlight uses xcb)"
    WAYLAND=OFF
fi
clone KhronosGroup/Vulkan-Loader "$TAG" loader
build loader -DUPDATE_DEPS=OFF -DBUILD_TESTS=OFF -DBUILD_WSI_WAYLAND_SUPPORT=$WAYLAND

echo "=== shaderc"
clone google/shaderc "$SHADERC_TAG" shaderc
clone KhronosGroup/glslang "$TAG" shaderc/third_party/glslang
clone KhronosGroup/SPIRV-Tools "$TAG" shaderc/third_party/spirv-tools
clone KhronosGroup/SPIRV-Headers "$TAG" shaderc/third_party/spirv-headers
build shaderc -DSHADERC_SKIP_TESTS=ON -DSHADERC_SKIP_EXAMPLES=ON -DSHADERC_SKIP_COPYRIGHT_CHECK=ON \
    -DSPIRV_SKIP_TESTS=ON -DGLSLANG_TESTS=OFF

echo "=== SPIRV-Cross"
clone KhronosGroup/SPIRV-Cross "$TAG" spirv-cross
build spirv-cross -DSPIRV_CROSS_SHARED=OFF -DSPIRV_CROSS_STATIC=ON -DSPIRV_CROSS_CLI=OFF \
    -DSPIRV_CROSS_ENABLE_TESTS=OFF

echo "=== Vulkan-ValidationLayers"
clone KhronosGroup/Vulkan-ValidationLayers "$TAG" vvl
build vvl -DUPDATE_DEPS=ON -DBUILD_TESTS=OFF -DBUILD_WERROR=OFF -DBUILD_WSI_WAYLAND_SUPPORT=$WAYLAND

# the validation layers statically link deps their update_deps.py fetched into vvl/external/
for f in $(find vvl -mindepth 2 -maxdepth 6 \( -name 'LICENSE*' -o -name 'COPYING*' \) -not -path '*/CMakeFiles/*'); do
    rel="${f#vvl/}"
    mkdir -p "$PREFIX/share/licenses/Vulkan-ValidationLayers/${rel%/*}"
    cp -r "$f" "$PREFIX/share/licenses/Vulkan-ValidationLayers/${rel%/*}/"
done
find "$PREFIX/share/licenses" -type d -empty -delete

echo "=== package"
GLIBC="$(ldd --version | awk 'NR==1{print $NF}')"
cat > "$PREFIX/BUILDINFO.txt" <<EOF
vulkandeps $VERSION (linux x86_64)

built on:   $(. /etc/os-release && echo "$PRETTY_NAME"), glibc $GLIBC
compiler:   $("$CXX" --version | awk 'NR==1'), $(cmake --version | awk 'NR==1')
built:      $(date -u +%Y-%m-%d)
runs on:    glibc >= $GLIBC
linking:    the static libs (shaderc_combined, spirv-cross-*) need a compiler at least as new
            as the one above to link (RHEL8: dnf install gcc-toolset-14)

components:
$(printf '%s\n' "${COMPONENTS[@]}")
  (validation layer deps: scripts/known_good.json in Vulkan-ValidationLayers at the tag above)

licenses:   share/licenses/
EOF

tar -C "$WORK" -cJf "$WORK/$NAME.tar.xz" "$VERSION"
cp "$PREFIX/BUILDINFO.txt" "$WORK/$NAME-BUILDINFO.txt"
(cd "$WORK" && sha256sum "$NAME.tar.xz" > "$NAME.tar.xz.sha256")

if [ "$INSTALL" = 1 ]; then
    mkdir -p "$INSTALL_ROOT"
    cp -r "$WORK/$VERSION" "$INSTALL_ROOT/$VERSION"
    echo "installed $INSTALL_ROOT/$VERSION/x86_64"
fi

SHA="$(cut -d' ' -f1 "$WORK/$NAME.tar.xz.sha256")"
cat <<EOF

=== release
tag:    vulkandeps-$VERSION
title:  vulkandeps $VERSION (linux x86_64)
files:  $WORK/$NAME.tar.xz
        $WORK/$NAME.tar.xz.sha256
        $WORK/$NAME-BUILDINFO.txt
then put sha256 $SHA into scripts/vulkandeps.txt

--- description ---
EOF
cat "$PREFIX/BUILDINFO.txt"
