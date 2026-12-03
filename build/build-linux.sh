#!/bin/bash
# Copies the P6060 sources into a MAME 0.289 tree, registers them once, and builds the p6060 subtarget.
# usage: MAME_DIR=/path/to/mame bash build/build-linux.sh
set -u
SRC=$(cd "$(dirname "$0")/.." && pwd)
MAME=${MAME_DIR:?set MAME_DIR to a MAME 0.289 source tree}
cd "$MAME" || exit 1
mkdir -p src/devices/cpu/puce
cp "$SRC"/src/devices/cpu/puce/* src/devices/cpu/puce/
cp "$SRC"/src/mame/olivetti/p6060*.cpp "$SRC"/src/mame/olivetti/p6060*.h src/mame/olivetti/
if ! grep -q 'cpu/puce/puce.h' scripts/src/cpu.lua; then
  cat >> scripts/src/cpu.lua <<'EOF'

--------------------------------------------------
-- Olivetti PUCE
--@src/devices/cpu/puce/puce.h,CPUS["PUCE"] = true
--------------------------------------------------

if CPUS["PUCE"] then
	files {
		MAME_DIR .. "src/devices/cpu/puce/puce.cpp",
		MAME_DIR .. "src/devices/cpu/puce/puce.h",
	}
end

if opt_tool(CPUS, "PUCE") then
	table.insert(disasm_files , MAME_DIR .. "src/devices/cpu/puce/pucedasm.cpp")
	table.insert(disasm_files , MAME_DIR .. "src/devices/cpu/puce/pucedasm.h")
end
EOF
fi
# honour skip_warnings from ui.ini even on a first launch (no cfg history yet)
sed -i 's/^	bool show_warnings = true;$/	bool show_warnings = !options().skip_warnings();/' src/frontend/mame/ui/ui.cpp
if ! grep -q 'olivetti/p6060.cpp' src/mame/mame.lst; then
  printf '\n@source:olivetti/p6060.cpp\np6060\n' >> src/mame/mame.lst
fi
jobs=$(awk -v cpus="$(nproc)" '/MemAvailable/ { j = int($2 / 2621440); if (j < 1) j = 1; if (j > cpus) j = cpus; if (j > 3) j = 3; print j }' /proc/meminfo)
echo "jobs=$jobs"
make SUBTARGET=p6060 SOURCES=src/mame/olivetti/p6060.cpp,src/mame/olivetti/p6060_fdc.cpp NO_USE_QTDEBUG=1 NO_USE_PIPEWIRE=1 NO_USE_PULSEAUDIO=1 TOOLS=0 NOWERROR=1 REGENIE=1 -j"$jobs" > "$MAME/build-p6060.log" 2>&1
rc=$?
echo "rc=$rc"
tail -30 "$MAME/build-p6060.log"
ls -la "$MAME"/p6060 2>/dev/null
