#!/usr/bin/env python3
"""Random tests of the P6060 memory arithmetic (AM/SM/ALM/SLM/CM/CLM) against a Python reference.
usage: tmem.py [seed] [n]   (runs MAME in WSL through t360.lua)"""
import random, subprocess, sys, os
sys.path.insert(0, os.path.dirname(__file__))
from asm360 import assemble
os.environ.setdefault('P6060_TOOLS', os.path.dirname(os.path.abspath(__file__)))

seed = int(sys.argv[1]) if len(sys.argv) > 1 else 1
n = int(sys.argv[2]) if len(sys.argv) > 2 else 60
rnd = random.Random(seed)
ORG = 0x8000
OPS = ['AM', 'SM', 'ALM', 'SLM']


def ref(op, a, b, l1, l2):
    m = 1 << (8 * l1)
    x = int.from_bytes(a, 'big')
    y = int.from_bytes(b, 'big')
    if op in ('AM', 'SM') and b[0] & 0x80:      # second operand sign-extended
        y -= 1 << (8 * l2)
    r = x + y if op in ('AM', 'ALM') else x - y
    res = (r % m).to_bytes(l1, 'big')
    if op in ('ALM', 'SLM'):
        carry = (x + (y % m) >= m) if op == 'ALM' else (x >= y % m)
        cc = (2 if carry else 0) + (1 if r % m else 0)
    else:
        sx = x - m if x >= m // 2 else x
        sy = (y % m) - m if (y % m) >= m // 2 else (y % m)
        t = sx + sy if op == 'AM' else sx - sy
        cc = 3 if not -m // 2 <= t < m // 2 else 0 if t == 0 else 1 if t < 0 else 2
    return res, cc


cases = []
src = ['BALR 12,0', 'LA 11,2048(0,12)', 'LA 11,2048(0,11)']
data = []
for i in range(n):
    op = rnd.choice(OPS)
    l1 = rnd.randint(1, int(os.environ.get('TMEM_MAXL', '8')))
    l2 = rnd.randint(1, l1)
    kind = rnd.random()
    def val(l):
        if kind < 0.3:
            return bytes(rnd.choice([0x00, 0xff, 0x01, 0x80, 0x7f, 0x99, 0x09, 0x90]) for _ in range(l))
        return bytes(rnd.randrange(256) for _ in range(l))
    a, b = val(l1), val(l2)
    cases.append((op, a, b, l1, l2))
    src.append('%s A%d(%d),B%d(%d)' % (op, i, l1, i, l2))
    src += ['BC 8,Z%d' % i, 'BC 4,O%d' % i, 'BC 2,T%d' % i, 'LA 5,3(0,0)', 'BC 15,S%d' % i,
            'Z%d: LA 5,0(0,0)' % i, 'BC 15,S%d' % i, 'O%d: LA 5,1(0,0)' % i, 'BC 15,S%d' % i,
            'T%d: LA 5,2(0,0)' % i, 'S%d: STC 5,C%d' % (i, i)]
    data += ["A%d: DC X'%s'" % (i, a.hex()), "B%d: DC X'%s'" % (i, b.hex()), "C%d: DC X'FF'" % i]
src += ['DONE: BC 15,DONE', 'ALIGN'] + data
code, labels = assemble('\n'.join(src), ORG)
cmd = ('cd ~/p6060/work && P6060_T360_AT=8 P6060_T360_RUN=1 P6060_T360_ORG=%x P6060_T360_HEX=%s '
       'P6060_T360_DUMP=%x,%x bash $P6060_TOOLS/run.sh 10 -flop1 disks/122.IMD '
       '-debug -debugger none -autoboot_script $P6060_TOOLS/t360.lua >/dev/null; '
       'grep "^DUMP" mame.out') % (ORG, code.hex(), ORG, len(code))
out = subprocess.run(['wsl', '-d', 'Ubuntu-22.04', '-e', 'bash', '-lc', cmd], capture_output=True, text=True).stdout
dump = None
for line in out.splitlines():
    if line.startswith('DUMP'):
        dump = bytes.fromhex(line.split()[1])
if dump is None:
    print('no output', out); sys.exit(1)
bad = 0
for i, (op, a, b, l1, l2) in enumerate(cases):
    off = labels['A%d' % i] - ORG
    got = dump[off:off + l1]
    gcc = dump[labels['C%d' % i] - ORG]
    exp, ecc = ref(op, a, b, l1, l2)
    if got != exp or gcc != ecc:
        bad += 1
        print('FAIL %-3s L1=%d L2=%d  %s , %s  -> %s cc %d expected %s cc %d' % (op, l1, l2, a.hex(), b.hex(), got.hex(), gcc, exp.hex(), ecc))
print('%d cases, %d failures' % (n, bad))
