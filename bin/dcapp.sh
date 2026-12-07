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

# Make path-valued options absolute, since pilot_light runs from RUN_DIR
ARGS=()
while [ $# -gt 0 ]; do
    ARGS+=("$1")
    case "$1" in
        --preprocessed|--bench-out)
            if [ $# -gt 1 ]; then
                shift
                if [[ "$1" = /* ]]; then ARGS+=("$1"); else ARGS+=("$PWD/$1"); fi
            fi
            ;;
    esac
    shift
done

source "$DCAPP_HOME/scripts/env.sh"
source "$DCAPP_HOME/scripts/asan-preload.sh" "$RUN_DIR/libdcapp.so"

cd "$RUN_DIR"
pwd
echo "./pilot_light -a dcapp $CONFIG_REL ${ARGS[*]}"
exec ./pilot_light -a dcapp "$CONFIG_REL" "${ARGS[@]}"
