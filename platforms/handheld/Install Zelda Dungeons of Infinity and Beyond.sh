#!/bin/bash
set -o pipefail

PORTS_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PAYLOAD="$PORTS_DIR/zeldadoi-beyond-installer"
XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

for controlfolder in "/opt/system/Tools/PortMaster" "/opt/tools/PortMaster" "$XDG_DATA_HOME/PortMaster" "/roms/ports/PortMaster"; do
  [ -f "$controlfolder/control.txt" ] && break
done
if [ ! -f "$controlfolder/control.txt" ]; then
  echo "Install PortMaster before running this installer."
  exit 1
fi
source "$controlfolder/control.txt"
get_controls
# An older PortMaster cannot show messages.
type pm_message > /dev/null 2>&1 || pm_message() { echo "$1"; }
type pm_message_end > /dev/null 2>&1 || pm_message_end() { :; }
type pm_show_error > /dev/null 2>&1 || pm_show_error() { echo "$1"; }

python3 -u "$PAYLOAD/install.py" --ports-dir "$PORTS_DIR" 2>&1 | tee "$PAYLOAD/install.log" | while IFS= read -r line; do
  pm_message "$line"
done
result=${PIPESTATUS[0]}
if [ "$result" -ne 0 ]; then
  pm_show_error "Installation failed. See zeldadoi-beyond-installer/install.log for details."
fi
pm_message_end
if [ "$result" -eq 0 ]; then
  exec bash "$PORTS_DIR/Zelda Dungeons of Infinity and Beyond.sh"
fi
exit "$result"
