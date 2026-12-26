#!/bin/bash

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

source "$controlfolder/control.txt"
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/dungeonsofinfinityandbeyond"
cd "$GAMEDIR" || exit 1

# The game has a log.txt of its own. This one says why it did not start.
> start.txt && exec > >(tee start.txt) 2>&1

$ESUDO chmod +x beyond.aarch64
# For a device that it does not know PortMaster gives its whole list. No program starts with so long a variable. SDL then has the list from
# SDL_GAMECONTROLLERCONFIG_FILE.
[ ${#sdl_controllerconfig} -gt 100000 ] || export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
# For Options > About and the game's log
export CFW_NAME CFW_VERSION DEVICE_NAME

$GPTOKEYB "beyond.aarch64" &
pm_platform_helper "$GAMEDIR/beyond.aarch64"
./beyond.aarch64 --data "$GAMEDIR"
pm_finish
