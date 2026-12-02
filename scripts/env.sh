# source this to build or run pilotlight/dcapp by hand with the vulkan sdk the build uses:
#   source scripts/env.sh
# picks the sdk the same way the build does (scripts/get-vulkan.sh --find): your VULKAN_SDK
# if it's usable, else ~/.local/share/dcapp/vulkandeps/<pinned version>, and sets VULKAN_SDK.
# on linux it also sets the loader and validation layer paths; macos finds its libraries
# through the build's rpath. on windows LunarG's installer does this.
#
# the bin/ launchers source this too. if no sdk is found it changes nothing, so they run with
# whatever the environment has (LunarG's setup-env.sh, or the system loader)

# this file's own path: bash has BASH_SOURCE, zsh (the macos default shell) has %x
if [ -n "${BASH_SOURCE:-}" ]; then
    _dcapp_home="${BASH_SOURCE[0]}"
elif [ -n "${ZSH_VERSION:-}" ]; then
    eval '_dcapp_home="${(%):-%x}"'
else
    echo "scripts/env.sh: source it from bash or zsh" >&2
    return 1
fi
_dcapp_home="$(cd "$(dirname "$_dcapp_home")/.." && pwd)"

case "$(uname -s)" in
    Linux|Darwin)
        if _dcapp_vk_sdk="$(bash "$_dcapp_home/scripts/get-vulkan.sh" --find 2>/dev/null)"; then
            export VULKAN_SDK="$_dcapp_vk_sdk"
            if [ "$(uname -s)" = Linux ]; then
                export LD_LIBRARY_PATH="$VULKAN_SDK/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
                export VK_ADD_LAYER_PATH="$VULKAN_SDK/share/vulkan/explicit_layer.d${VK_ADD_LAYER_PATH:+:$VK_ADD_LAYER_PATH}"
            fi
        fi
        ;;
esac

unset _dcapp_home _dcapp_vk_sdk
