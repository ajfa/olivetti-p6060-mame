#!/bin/bash
P6060_TOOLS=${P6060_TOOLS:-$(cd "$(dirname "$0")" && pwd)}
# Opcode histograms of two BASIC programs (P6060_NAT format) during RUN; prints opcodes whose count differs
cd ~/p6060/work || exit 1
hist() {
  cp disks/122.IMD disks/122w.IMD
  P6060_OP_AT=$3 P6060_NAT="$1" P6060_NAT_AT=7 bash $P6060_TOOLS/run.sh $4 -flop1 disks/122w.IMD -debug -debugger none -autoboot_script $P6060_TOOLS/ophist.lua >/dev/null
  grep "^OP" error.log | cut -d" " -f2 | sort | uniq -c | awk '{print $2, $1}' > "$2"
}
hist "$1" /tmp/opA.txt "$3" "$4"
hist "$2" /tmp/opB.txt "$3" "$4"
join -a1 -a2 -e0 -o 0,1.2,2.2 /tmp/opA.txt /tmp/opB.txt | awk '$2 != $3 {print $1, $2, $3, $3-$2}' | sort -k4 -n -r | head -30
