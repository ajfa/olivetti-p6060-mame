#!/bin/bash
# Inventory of the P6060 floppies: IBM label, datasets and library catalog of each image
set -u
: "${P6060_FLOPPIES:?set P6060_FLOPPIES to the folder with the .IMD images}"
SRC=$P6060_FLOPPIES
T=$(cd "$(dirname "$0")" && pwd)
: "${P6060_DTHIERBACH:?set P6060_DTHIERBACH to a clone of github.com/dthierbach/olivetti-p6060}"
D=$P6060_DTHIERBACH/tools
OUT=${P6060_INVENTORY:-inventory}
mkdir -p "$OUT" /tmp/p6inv
for f in "$SRC"/*.IMD; do
  b=$(basename "$f" .IMD)
  python3 "$T/imd.py" raw "$f" "/tmp/p6inv/$b.img" > /dev/null 2>&1 || { echo "$b: unreadable" > "$OUT/$b.txt"; continue; }
  {
    echo "== $b"
    python3 "$T/imd.py" vtoc "$f" 2>&1 | head -40
    echo "-- catalog"
    python3 "$D/catalog.py" "/tmp/p6inv/$b.img" 2>&1 | head -200
  } > "$OUT/$b.txt"
done
ls "$OUT" | wc -l
