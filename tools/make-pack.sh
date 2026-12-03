#!/bin/bash
# Assemble the Windows release: dist/Olivetti P6060/ and dist/olivetti-p6060-mame-windows-x64.zip
#   P6060_EXE=.../p6060.exe P6060_ROM=.../romca.bin P6060_FLOPPIES=.../floppies bash tools/make-pack.sh
# P6060_FLOPPIES is the folder with the 144 .IMD images (and their index PDF) from z80ne.com.
# Needs 7z and zip, and the Linux build for the system disk (make-system-disk.sh).
set -eu
REPO=$(cd "$(dirname "$0")/.." && pwd)
: "${P6060_EXE:?set P6060_EXE to the Windows p6060.exe}"
: "${P6060_ROM:?set P6060_ROM to romca.bin}"
: "${P6060_FLOPPIES:?set P6060_FLOPPIES to the folder with the .IMD images}"
DIST=${P6060_DIST:-$REPO/dist}
P="$DIST/Olivetti P6060"
[ -e "$P" ] && { echo "$P already exists"; exit 1; }
mkdir -p "$P/roms/p6060" "$P/ini" "$P/disks"
cp "$REPO/pack/README.txt" "$REPO/pack/demo.lua" "$P/"
cp "$REPO/pack/ini/ui.ini" "$P/ini/"
for b in start demo; do sed 's/\r*$/\r/' "$REPO/pack/$b.bat" > "$P/$b.bat"; done
sed -i 's/\r*$/\r/' "$P/README.txt" "$P/ini/ui.ini"
cp "$P6060_EXE" "$P/p6060.exe"
cp "$P6060_ROM" "$P/roms/p6060/romca.bin"
cp "$P6060_FLOPPIES/001.IMD" "$P/disks/demo-original.imd"
bash "$REPO/tools/make-system-disk.sh" "$P/disks/system.imd"
: > "$P/printer.txt"
(cd "$P6060_FLOPPIES" && 7z a -bd -mx=9 "$P/original-disks.7z" ./* > /dev/null)
(cd "$DIST" && zip -qr -X olivetti-p6060-mame-windows-x64.zip "Olivetti P6060")
ls -la "$DIST"
