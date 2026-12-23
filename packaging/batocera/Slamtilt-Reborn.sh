#!/bin/bash
# Starts Slamtilt Reborn from the Ports menu of Batocera. The first start imports the original files from
# /userdata/roms/ports/slamtilt-data. Neither the game files nor the program are part of this script.
set -eu
SLAMTILT_HOME="${SLAMTILT_HOME:-/userdata/system/slamtilt-reborn}"
SLAMTILT_DATA="${SLAMTILT_DATA-/userdata/roms/ports/slamtilt-data}"
export XDG_DATA_HOME="${XDG_DATA_HOME:-/userdata/saves}"
saves="$XDG_DATA_HOME/SlamTiltNative/SlamTilt"
marker="$saves/batocera-imported"

program="$SLAMTILT_HOME/bin/slamtilt-reborn"
if [ ! -x "$program" ]; then
    echo "Slamtilt: there is no program $program" >&2
    exit 2
fi

# More mappings for gamepads that SDL does not know.
if [ -z "${SDL_GAMECONTROLLERCONFIG_FILE:-}" ] && [ -r "$SLAMTILT_HOME/gamecontrollerdb.txt" ]; then
    export SDL_GAMECONTROLLERCONFIG_FILE="$SLAMTILT_HOME/gamecontrollerdb.txt"
fi

imported=''
if [ -f "$marker" ]; then
    IFS= read -r imported < "$marker" || true
fi
if [ -n "$SLAMTILT_DATA" ] && [ -d "$SLAMTILT_DATA" ] &&
   { [ "${SLAMTILT_REIMPORT:-0}" = 1 ] || [ ! -s "$saves/frontend.json" ] ||
     { [ -n "$imported" ] && [ "$imported" != "$SLAMTILT_DATA" ]; }; }; then
    # The marker is only written after a good import, so that a failed one is repeated next time.
    if "$program" --import-only "$SLAMTILT_DATA"; then
        printf '%s\n' "$SLAMTILT_DATA" > "$marker"
    fi
fi
exec "$program" --fullscreen "$@"
