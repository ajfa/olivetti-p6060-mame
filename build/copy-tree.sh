#!/bin/bash
# Copy the Linux MAME tree (with the P6060 sources registered by build-linux.sh) to a folder the
# Windows build uses, keeping the generated files of the Linux build.
#   MAME_DIR=$HOME/mame MAME_WIN_DIR=/mnt/c/mame-win bash build/copy-tree.sh
set -u
SRC=${MAME_DIR:?set MAME_DIR to the Linux MAME tree}
DST=${MAME_WIN_DIR:?set MAME_WIN_DIR to the destination folder}
mkdir -p "$DST"
cd "$SRC" || exit 1
tar -cf - --exclude=./build --exclude=./p6060 --exclude=./.git . | tar -C "$DST" -xf -
mkdir -p "$DST/build"
cp -r "$SRC/build/generated" "$DST/build/"
echo "rc=$?"
