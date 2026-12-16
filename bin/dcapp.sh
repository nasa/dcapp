#!/usr/bin/env bash
set -e

DCAPP_HOME="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
RUN_DIR="$DCAPP_HOME/pilotlight/out"

if [ $# -eq 0 ]; then
    CONFIG="$DCAPP_HOME/samples/welcome/welcome.xml"
else
    CONFIG="$1"
    shift
fi

# Get absolute path of config (works on both Linux and macOS)
CONFIG_ABS="$(cd "$(dirname "$CONFIG")" && pwd)/$(basename "$CONFIG")"

# Get relative path using only bash
get_relative_path() {
    local source="$1"
    local target="$2"

    local common_part="$source"
    local result=""

    while [[ "${target#"$common_part"}" == "${target}" ]]; do
        common_part="$(dirname "$common_part")"
        result="../$result"
    done

    if [[ "$common_part" == "/" ]]; then
        result="$result${target:1}"
    else
        result="$result${target#"$common_part"/}"
    fi

    echo "$result"
}

CONFIG_REL="$(get_relative_path "$RUN_DIR" "$CONFIG_ABS")"

# use the pinned vulkan sdk's loader and validation layers if get-vulkan.sh installed it;
# otherwise whatever the environment has (LunarG's setup-env.sh, or the system loader)
VK_VERSION="$(awk '$1=="version"{print $2}' "$DCAPP_HOME/scripts/vulkandeps.txt")"
VK_SDK="$HOME/vulkansdk/$VK_VERSION/x86_64"
if [ "$(uname -s)" = Linux ] && [ -d "$VK_SDK/lib" ]; then
    export LD_LIBRARY_PATH="$VK_SDK/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    export VK_ADD_LAYER_PATH="$VK_SDK/share/vulkan/explicit_layer.d${VK_ADD_LAYER_PATH:+:$VK_ADD_LAYER_PATH}"
fi

cd "$RUN_DIR"
pwd
cmd="./pilot_light -a dcapp $CONFIG_REL $*"
echo "$cmd"
exec $cmd
