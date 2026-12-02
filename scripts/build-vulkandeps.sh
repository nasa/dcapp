#!/usr/bin/env bash
# build the vulkan sdk pieces dcapp needs from source, with whatever toolchain is on this machine,
# at the tags pinned in scripts/vulkandeps.txt:
#   linux: Vulkan-Headers, Vulkan-Loader, shaderc (+ glslang, SPIRV-Tools, SPIRV-Headers),
#          SPIRV-Cross, and the validation layers
#   macos: the same minus the validation layers (dcapp renders with metal), as universal
#          arm64 + x86_64 libraries for macos 11 and newer
#
#   scripts/build-vulkandeps.sh            build, then package into build/vulkandeps/
#   scripts/build-vulkandeps.sh --install  also install into ~/.local/share/dcapp/vulkandeps/<version>
#
# needs: git, cmake >= 3.22, a C++17 compiler, python3, and ninja (optional); on linux also xz
# and X11/xcb/wayland dev headers, on macos the xcode command line tools. set CC/CXX to pick a
# compiler, PYTHON to pick a python.
#
# the result runs on this machine's glibc/macos and newer, and its static libs link with this
# machine's compiler and newer. the published linux 1.4.350.0 release was a one-off assembled on
# rocky 8 instead: shaderc/glslang/SPIRV-Tools/SPIRV-Cross built with stock GCC 8.5 (so rhel8
# can link them), the loader and validation layers with gcc-toolset-14 (they don't build
# with GCC 8). its BUILDINFO.txt has the details.
set -euo pipefail

DCAPP_HOME="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PIN="$DCAPP_HOME/scripts/vulkandeps.txt"
VERSION="$(awk '$1=="version"{print $2}' "$PIN")"
SHADERC_TAG="$(awk '$1=="shaderc"{print $2}' "$PIN")"
TAG="vulkan-sdk-$VERSION"

# the folder inside the archive matches LunarG's sdk layout for each platform
case "$(uname -s)" in
    Linux)  PLATFORM=linux-x86_64;    SUBDIR=x86_64 ;;
    Darwin) PLATFORM=macos-universal; SUBDIR=macOS ;;
    *)      echo "build-vulkandeps: only linux and macos are supported" >&2; exit 1 ;;
esac
NAME="vulkandeps-$VERSION-$PLATFORM"

WORK="$DCAPP_HOME/build/vulkandeps"
SRC="$WORK/src"
PREFIX="$WORK/$VERSION/$SUBDIR"
JOBS="$(getconf _NPROCESSORS_ONLN)"
CXX="${CXX:-c++}"
PYTHON="$(command -v "${PYTHON:-python3}" || true)"

INSTALL=0
[ "${1:-}" = "--install" ] && INSTALL=1

TOOLS=(git cmake "$CXX" tar)
[ "$PLATFORM" = linux-x86_64 ] && TOOLS+=(xz) # macos tar handles xz itself
missing=()
for tool in "${TOOLS[@]}"; do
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
# one library for apple silicon and intel; a low minimum keeps it linkable on older macs
[ "$PLATFORM" = macos-universal ] && COMMON+=("-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0)
# apple clang searches /usr/local/include before -isystem dirs, so a LunarG sdk installed
# system-wide would shadow the headers built here; -I comes before both
[ "$PLATFORM" = macos-universal ] && COMMON+=(-DCMAKE_C_FLAGS="-I$PREFIX/include" -DCMAKE_CXX_FLAGS="-I$PREFIX/include")

echo "=== vulkandeps $VERSION ($PLATFORM): $("$CXX" --version | awk 'NR==1'), $(cmake --version | awk 'NR==1'), $("$PYTHON" --version)"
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
LOADER_ARGS=(-DUPDATE_DEPS=OFF -DBUILD_TESTS=OFF)
WAYLAND=ON
if [ "$PLATFORM" = linux-x86_64 ] && ! pkg-config --exists wayland-client 2>/dev/null; then
    echo "no wayland-client dev headers; building without wayland support (pilotlight uses xcb)"
    WAYLAND=OFF
fi
[ "$PLATFORM" = linux-x86_64 ] && LOADER_ARGS+=(-DBUILD_WSI_WAYLAND_SUPPORT=$WAYLAND)
clone KhronosGroup/Vulkan-Loader "$TAG" loader
build loader "${LOADER_ARGS[@]}"

echo "=== shaderc"
clone google/shaderc "$SHADERC_TAG" shaderc
clone KhronosGroup/glslang "$TAG" shaderc/third_party/glslang
clone KhronosGroup/SPIRV-Tools "$TAG" shaderc/third_party/spirv-tools
clone KhronosGroup/SPIRV-Headers "$TAG" shaderc/third_party/spirv-headers
build shaderc -DSHADERC_SKIP_TESTS=ON -DSHADERC_SKIP_EXAMPLES=ON -DSHADERC_SKIP_COPYRIGHT_CHECK=ON \
    -DSPIRV_SKIP_TESTS=ON -DGLSLANG_TESTS=OFF

echo "=== SPIRV-Cross"
clone KhronosGroup/SPIRV-Cross "$TAG" spirv-cross
# pilotlight's macos debug build script names spirv-cross-c-shared and shaderc_shared (as LunarG's
# macos sdk ships them); linux only uses the static libs
SPIRV_CROSS_SHARED=OFF
[ "$PLATFORM" = macos-universal ] && SPIRV_CROSS_SHARED=ON
build spirv-cross -DSPIRV_CROSS_SHARED=$SPIRV_CROSS_SHARED -DSPIRV_CROSS_STATIC=ON -DSPIRV_CROSS_CLI=OFF \
    -DSPIRV_CROSS_ENABLE_TESTS=OFF

if [ "$PLATFORM" = linux-x86_64 ]; then
    echo "=== Vulkan-ValidationLayers"
    clone KhronosGroup/Vulkan-ValidationLayers "$TAG" vvl
    build vvl -DUPDATE_DEPS=ON -DBUILD_TESTS=OFF -DBUILD_WERROR=OFF -DBUILD_WSI_WAYLAND_SUPPORT=$WAYLAND

    # the validation layers statically link deps their update_deps.py fetched into vvl/external/
    for f in $(find vvl -mindepth 2 -maxdepth 6 \( -name 'LICENSE*' -o -name 'COPYING*' \) -not -path '*/CMakeFiles/*'); do
        rel="${f#vvl/}"
        mkdir -p "$PREFIX/share/licenses/Vulkan-ValidationLayers/${rel%/*}"
        cp -r "$f" "$PREFIX/share/licenses/Vulkan-ValidationLayers/${rel%/*}/"
    done
else
    # no command line tools on macos: unsigned executables are the only thing gatekeeper would object to
    rm -rf "$PREFIX/bin"
fi
find "$PREFIX/share/licenses" -type d -empty -delete

echo "=== package"
if [ "$PLATFORM" = linux-x86_64 ]; then
    GLIBC="$(ldd --version | awk 'NR==1{print $NF}')"
    BUILT_ON="$(. /etc/os-release && echo "$PRETTY_NAME"), glibc $GLIBC"
    RUNS_ON="glibc >= $GLIBC"
else
    XCODE="$(xcodebuild -version 2>/dev/null | awk 'NR==1' || true)"
    BUILT_ON="macOS $(sw_vers -productVersion), ${XCODE:-command line tools}"
    RUNS_ON="macOS >= 11.0, arm64 + x86_64"
fi
cat > "$PREFIX/BUILDINFO.txt" <<EOF
vulkandeps $VERSION ($PLATFORM)

built on:   $BUILT_ON
compiler:   $("$CXX" --version | awk 'NR==1'), $(cmake --version | awk 'NR==1')
built:      $(date -u +%Y-%m-%d)
runs on:    $RUNS_ON
linking:    the static libs (shaderc_combined, spirv-cross-*) need a compiler at least as new
            as the one above to link

components:
$(printf '%s\n' "${COMPONENTS[@]}")
EOF
[ "$PLATFORM" = linux-x86_64 ] && echo "  (validation layer deps: scripts/known_good.json in Vulkan-ValidationLayers at the tag above)" >> "$PREFIX/BUILDINFO.txt"
printf '\nlicenses:   share/licenses/\n' >> "$PREFIX/BUILDINFO.txt"

tar -C "$WORK" -cJf "$WORK/$NAME.tar.xz" "$VERSION"
cp "$PREFIX/BUILDINFO.txt" "$WORK/$NAME-BUILDINFO.txt"
if command -v sha256sum >/dev/null; then
    (cd "$WORK" && sha256sum "$NAME.tar.xz" > "$NAME.tar.xz.sha256")
else
    (cd "$WORK" && shasum -a 256 "$NAME.tar.xz" > "$NAME.tar.xz.sha256") # macos
fi

if [ "$INSTALL" = 1 ]; then
    mkdir -p "$INSTALL_ROOT"
    cp -r "$WORK/$VERSION" "$INSTALL_ROOT/$VERSION"
    echo "installed $INSTALL_ROOT/$VERSION/$SUBDIR"
fi

SHA="$(cut -d' ' -f1 "$WORK/$NAME.tar.xz.sha256")"
cat <<EOF

=== release
tag:    vulkandeps-$VERSION
title:  vulkandeps $VERSION
files:  $WORK/$NAME.tar.xz
        $WORK/$NAME.tar.xz.sha256
        $WORK/$NAME-BUILDINFO.txt
then put $SHA on the "sha256 $PLATFORM" line of scripts/vulkandeps.txt

--- description ---
EOF
cat "$PREFIX/BUILDINFO.txt"
