#!/bin/bash
# Make the pack's system floppy: a copy of disk 122 (Release 2.0) on which OPTIONS MAT,STR,PLO has been
# typed, so matrices, strings and the printer plotter work from the start. Needs the Linux build.
#   P6060_ROM=.../romca.bin P6060_FLOPPIES=.../floppies bash tools/make-system-disk.sh out/system.imd
set -u
P6060_TOOLS=${P6060_TOOLS:-$(cd "$(dirname "$0")" && pwd)}
OUTF=${1:?usage: make-system-disk.sh <output.imd>}
: "${P6060_FLOPPIES:?set P6060_FLOPPIES to the folder with the .IMD images}"
W=${P6060_WORK:-$HOME/p6060/work}
mkdir -p "$W/disks"
snap=snap-system-disk-$(date +%s)
cp "$P6060_FLOPPIES/122.IMD" "$W/disks/system-opt.IMD"
P6060_NAT="opt mat,str,plo|" P6060_NAT_AT=10 P6060_SNAP_AT=6 P6060_SNAP_END=40 P6060_SNAP_STEP=2 \
  bash "$P6060_TOOLS/run.sh" 41 -flop1 disks/system-opt.IMD -prin /dev/null -snapshot_directory "$snap" \
  -autoboot_script "$P6060_TOOLS/press.lua"
# the restart after OPTIONS must end at READY
python3 "$P6060_TOOLS/snapdec.py" "$W/$snap/p6060" "$P6060_TOOLS/p6060font.json" | tail -1 | grep -q READY \
  || { echo "OPTIONS did not end at READY"; exit 1; }
cp "$W/disks/system-opt.IMD" "$OUTF"
echo "system disk: $OUTF"
