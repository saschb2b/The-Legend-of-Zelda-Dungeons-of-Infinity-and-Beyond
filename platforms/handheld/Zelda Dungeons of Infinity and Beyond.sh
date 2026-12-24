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

source $controlfolder/control.txt
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/zeldadoi-beyond"
LAUNCHER="$(readlink -f "${BASH_SOURCE[0]}")"

# The updater of versions up to 2.2.4 brought this file here. If the device went off in the middle of it, its own script puts the
# old version back, which has a launcher of its own.
WORK="${GAMEDIR%/*}/.zeldadoi-beyond-update"
if [ -f "$WORK/transaction.json" ]; then
  python3 "$WORK/recovery.py" recover --game-dir "$GAMEDIR" || exit 1
  [ ! -f "$GAMEDIR/gmloadernext.aarch64" ] || exec bash "$LAUNCHER"
fi
rm -rf "$WORK" "$GAMEDIR/gmloader.json" "$GAMEDIR/patch-version.txt"

cd "$GAMEDIR" || exit 1
$ESUDO chmod +x beyond.aarch64

# PortMaster knows the controllers by the names that Linux itself gives them.
export SDL_JOYSTICK_HIDAPI=0
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
# Buttons go by their place, not by their letter. PortMaster names A and B by the letter on handhelds with Nintendo's layout.
if grep -qi '# nintendo layout' <<< "$sdl_controllerconfig"; then
  SDL_GAMECONTROLLERCONFIG="$(sed -e 's/,a:/,@:/g' -e 's/,b:/,a:/g' -e 's/,@:/,b:/g' <<< "$sdl_controllerconfig")"
fi
# A file with other names for the buttons would count more than the line above.
unset SDL_GAMECONTROLLERCONFIG_FILE
# What log.txt and Options > About say about the device.
export CFW_NAME CFW_VERSION DEVICE_NAME

$GPTOKEYB "beyond.aarch64" &
pm_platform_helper "$GAMEDIR/beyond.aarch64"
./beyond.aarch64
pm_finish
