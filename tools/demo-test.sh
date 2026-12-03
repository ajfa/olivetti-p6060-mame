#!/bin/bash
# Headless test of the demo (disk 001) with the pack's demo.lua: about 9 emulated minutes. Prints the display
# changes near the end and the printer line count. The run passes when the demo has gone back to its first
# question ("PAUSE DESCRITTIVE") without printing the results.
#   P6060_ROM=.../romca.bin P6060_FLOPPIES=.../floppies bash tools/demo-test.sh system.imd
set -u
P6060_TOOLS=${P6060_TOOLS:-$(cd "$(dirname "$0")" && pwd)}
SYS=${1:?usage: demo-test.sh <system disk with OPTIONS MAT,STR,PLO>}
: "${P6060_FLOPPIES:?set P6060_FLOPPIES to the folder with the .IMD images}"
W=${P6060_WORK:-$HOME/p6060/work}
id=demo$(date +%s)
mkdir -p "$W/disks"
cp "$SYS" "$W/disks/s_$id.IMD"
cp "$P6060_FLOPPIES/001.IMD" "$W/disks/d_$id.IMD"
f=$W/prn_$id.txt; : > "$f"
DEMO_LUA="$(cd "$P6060_TOOLS/../pack" && pwd)/demo.lua" END=${END:-560} \
  bash "$P6060_TOOLS/run.sh" "${END:-560}" -flop1 "disks/s_$id.IMD" -flop2 "disks/d_$id.IMD" -prin "$f" \
  -snapshot_directory "snap_$id" -autoboot_script "$P6060_TOOLS/demo-test.lua"
out=$(python3 "$P6060_TOOLS/snapdec.py" "$W/snap_$id/p6060" "$P6060_TOOLS/p6060font.json")
echo "$out" | cut -c1-70 | tail -6
echo "printer: $(wc -l < "$f") lines, results printed: $(grep -c REAZIONI "$f")"
echo "$out" | tail -1 | grep -q "PAUSE DESCRITTIVE" && ! grep -q REAZIONI "$f" && echo PASS || echo FAIL
