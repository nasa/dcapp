# sourced by the bin/ launchers with the library they're about to run:
#   source scripts/asan-preload.sh <library>
# a `make asan` build links it against AddressSanitizer, whose runtime has to load before
# anything else. pilot_light itself isn't built with it, so preload the runtime here.
# does nothing for other builds.

_dcapp_asan_runtime="$(ldd "$1" 2>/dev/null | awk '/libasan/ { print $3 }')"
if [ -n "$_dcapp_asan_runtime" ]; then
    export LD_PRELOAD="$_dcapp_asan_runtime${LD_PRELOAD:+:$LD_PRELOAD}"
    # GPU drivers leave allocations behind at exit; set ASAN_OPTIONS yourself to check leaks
    export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}"
    echo "AddressSanitizer build: preloading $_dcapp_asan_runtime"
fi
unset _dcapp_asan_runtime
