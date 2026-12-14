#!/bin/bash
# ArkOS / PortMaster launcher for 3D Billiards.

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

[ -f "$controlfolder/control.txt" ] && source "$controlfolder/control.txt"
[ -f "$controlfolder/device_info.txt" ] && source "$controlfolder/device_info.txt"
[ -f "${controlfolder}/mod_${CFW_NAME:-}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
command -v get_controls >/dev/null 2>&1 && get_controls

if [ -n "${directory:-}" ]; then
  GAMEDIR="/$directory/ports/billiards3d"
else
  GAMEDIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)/billiards3d"
fi

cd "$GAMEDIR" || exit 1

ARCH="${DEVICE_ARCH:-aarch64}"
export SDL_GAMECONTROLLERCONFIG="${sdl_controllerconfig:-}"
export R36S_FULLSCREEN=1

chmod +x "./billiards3d.${ARCH}" 2>/dev/null || true
"./billiards3d.${ARCH}" "$@"
