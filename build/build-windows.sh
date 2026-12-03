#!/bin/bash
# Build p6060.exe for Windows with MSYS2 MinGW64, from a MAME tree prepared by build-linux.sh and
# copied with copy-tree.sh (the generated layouts come from the Linux build).
# Run from an MSYS2 bash with MSYSTEM=MINGW64:
#   MAME_WIN_DIR=/c/path/to/mame-win PYTHON_EXECUTABLE=/c/path/to/python.exe bash build/build-windows.sh
# The executable needs only system DLLs. A full build with one job takes about 45 minutes.
set -u
SRC=$(cd "$(dirname "$0")/.." && pwd)
cd "${MAME_WIN_DIR:?set MAME_WIN_DIR to the Windows copy of the MAME tree}" || exit 1
cp "$SRC"/src/devices/cpu/puce/* src/devices/cpu/puce/
cp "$SRC"/src/mame/olivetti/p6060*.cpp "$SRC"/src/mame/olivetti/p6060*.h src/mame/olivetti/
export OS=Windows_NT
PY=${PYTHON_EXECUTABLE:?set PYTHON_EXECUTABLE to a Windows python.exe}
MINGW=${MINGW64:-C:/msys64/mingw64}
# generated layouts copied from the Linux build must be newer than complay.py, or they get rebuilt
find build/generated -type f -exec touch {} +
JOBS=${JOBS:-1}
make SUBTARGET=p6060 SOURCES=src/mame/olivetti/p6060.cpp,src/mame/olivetti/p6060_fdc.cpp \
	TOOLS=0 NOWERROR=1 REGENIE=1 PTR64=1 \
	MINGW64="$MINGW" TOOLCHAIN="$MINGW/bin/" \
	PYTHON_EXECUTABLE="$PY" -j"$JOBS" > build-windows.log 2>&1
rc=$?
echo "rc=$rc"
# some MinGW libraries carry debug info with the absolute build path: drop it
[ $rc -eq 0 ] && "$MINGW/bin/strip" --strip-debug p6060.exe
tail -30 build-windows.log
ls -la p6060.exe 2>/dev/null
