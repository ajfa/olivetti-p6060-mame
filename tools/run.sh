#!/bin/bash
# Headless run of the p6060 driver. usage: bash run.sh <seconds> [extra mame args...]
set -u
secs=${1:-5}; shift || true
W=${P6060_WORK:-$HOME/p6060/work}
MAME_DIR=${MAME_DIR:-$HOME/mame}
: "${P6060_ROM:?set P6060_ROM to the path of romca.bin}"
mkdir -p "$W/roms/p6060" "$W/ini"
cp -u "$P6060_ROM" "$W/roms/p6060/romca.bin"
printf '[ui]\nskip_warnings 1\n' > "$W/ini/ui.ini"
cd "$W" || exit 1
rm -f error.log
env -u DISPLAY -u WAYLAND_DISPLAY -u XDG_SESSION_TYPE SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  timeout $((${secs%.*} + 60)) "$MAME_DIR/p6060" p6060 -rompath roms -inipath ini \
  -video none -sound none -skip_gameinfo -seconds_to_run "$secs" -log -verbose "$@" > mame.out 2>&1
echo "rc=$?"
grep -m1 'Current Videodriver' mame.out
