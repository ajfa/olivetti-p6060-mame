#!/usr/bin/env python3
"""Random tests of P6060 storage-to-storage moves and logic (MVO MVN MVZ NC OC XC TR MVC CLC, CM/CLM CC)
against IBM 360 semantics.  usage: tmem2.py [seed] [n]"""
import random, subprocess, sys, os
sys.path.insert(0, os.path.dirname(__file__))
from asm360 import assemble
os.environ.setdefault('P6060_TOOLS', os.path.dirname(os.path.abspath(__file__)))

seed = int(sys.argv[1]) if len(sys.argv) > 1 else 1
n = int(sys.argv[2]) if len(sys.argv) > 2 else 80
rnd = random.Random(seed)
ORG = 0x8000


def mvo(a, b):
    # IBM MVO: op2 nibbles shifted left one nibble into op1; op1's rightmost nibble kept; zero fill
    l1 = len(a)
    nib = [x for byte in b for x in (byte >> 4, byte & 15)]
    res = [0] * (2 * l1)
    res[-1] = a[-1] & 15
    j = 2 * l1 - 2
    for x in reversed(nib):
        if j < 0:
            break
        res[j] = x
        j -= 1
    return bytes((res[2 * i] << 4) | res[2 * i + 1] for i in range(l1))


def ref(op, a, b, tab):
    if op == 'MVO': return mvo(a, b), None
    if op == 'MVN': return bytes((x & 0xf0) | (y & 0x0f) for x, y in zip(a, b)), None
    if op == 'MVZ': return bytes((x & 0x0f) | (y & 0xf0) for x, y in zip(a, b)), None
    if op == 'NC': r = bytes(x & y for x, y in zip(a, b)); return r, 0 if not any(r) else 1
    if op == 'OC': r = bytes(x | y for x, y in zip(a, b)); return r, 0 if not any(r) else 1
    if op == 'XC': r = bytes(x ^ y for x, y in zip(a, b)); return r, 0 if not any(r) else 1
    if op == 'TR': return bytes(tab[x] for x in a), None
    if op == 'CLC': return a, 0 if a == b else 1 if a < b else 2
    if op in ('CM', 'CLM'):
        x = int.from_bytes(a, 'big'); y = int.from_bytes(b, 'big')
        if op == 'CM':
            if a[0] & 0x80: x -= 1 << (8 * len(a))
            if b[0] & 0x80: y -= 1 << (8 * len(b))
        return a, 0 if x == y else 1 if x < y else 2
    raise ValueError(op)


OPS = ['MVO', 'MVN', 'MVZ', 'NC', 'OC', 'XC', 'TR', 'CLC', 'CM', 'CLM']
tab = bytes(rnd.randrange(256) for _ in range(256))
src = ['BALR 12,0', 'LA 11,2048(0,12)', 'LA 11,2048(0,11)']
data = ["TAB: DC X'%s'" % tab.hex()]
cases = []
for i in range(n):
    op = rnd.choice(OPS)
    if op in ('MVO', 'CM', 'CLM'):
        l1 = rnd.randint(1, 16); l2 = rnd.randint(1, 16) if op == 'MVO' else rnd.randint(1, l1)
    else:
        l1 = rnd.randint(1, 40); l2 = l1
    def val(l):
        if rnd.random() < 0.3:
            return bytes(rnd.choice([0, 0xff, 0x0f, 0xf0, 0x99, 0x80]) for _ in range(l))
        return bytes(rnd.randrange(256) for _ in range(l))
    a, b = val(l1), val(l2)
    if op == 'CLC' and rnd.random() < 0.3:
        b = a
    cases.append((op, a, b))
    if op in ('MVO', 'CM', 'CLM'):
        src.append('%s A%d(%d),B%d(%d)' % (op, i, l1, i, l2))
    elif op == 'TR':
        src.append('TR A%d(%d),TAB' % (i, l1))
    else:
        src.append('%s A%d(%d),B%d' % (op, i, l1, i))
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
for i, (op, a, b) in enumerate(cases):
    o = labels['A%d' % i] - ORG
    got = dump[o:o + len(a)]
    gcc = dump[labels['C%d' % i] - ORG]
    er, ecc = ref(op, a, b, tab)
    if got != er or (ecc is not None and gcc != ecc):
        bad += 1
        print('FAIL %-3s %s , %s -> %s cc %d, expected %s cc %s' % (op, a.hex(), b.hex(), got.hex(), gcc, er.hex(), ecc))
print('%d cases, %d failures' % (n, bad))
