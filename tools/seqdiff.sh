#!/bin/bash
P6060_TOOLS=${P6060_TOOLS:-$(cd "$(dirname "$0")" && pwd)}
# 360 instruction sequences (opcode PC) of two BASIC programs; shows where they diverge
cd ~/p6060/work || exit 1
run() {
  cp disks/122.IMD disks/122w.IMD
  P6060_OP_AT=1 P6060_NAT="$1" P6060_NAT_AT=7 bash $P6060_TOOLS/run.sh 30 -flop1 disks/122w.IMD -debug -debugger none -autoboot_script $P6060_TOOLS/trace360.lua >/dev/null
  grep "^I " error.log | grep -v "^I 47\|^I 93\|^I 4E\|^I 21\|^I 4D\|^I 80 1207" > "$2"
}
run "$1" /tmp/seqA.txt
run "$2" /tmp/seqB.txt
python3 - <<'PY'
import difflib
a=[l.split()[1]+' '+l.split()[2] for l in open('/tmp/seqA.txt')]
b=[l.split()[1]+' '+l.split()[2] for l in open('/tmp/seqB.txt')]
la=open('/tmp/seqA.txt').read().splitlines(); lb=open('/tmp/seqB.txt').read().splitlines()
sm=difflib.SequenceMatcher(None,a,b,autojunk=False)
ops=[o for o in sm.get_opcodes() if o[0]!='equal']
print(len(a),len(b),'diff blocks',len(ops))
for tag,i1,i2,j1,j2 in ops[:6]:
    print('==',tag,i1,i2,j1,j2)
    for l in la[i1:min(i2,i1+12)]: print('A',l[:60])
    for l in lb[j1:min(j2,j1+40)]: print('B',l[:60])
PY
