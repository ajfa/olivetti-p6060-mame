#!/usr/bin/env python3
"""EX with SS2 (MVO, AM, SM), SS (MVC) and SI (MVI, CLI) targets: R1 low byte ORed into byte 1."""
import random, subprocess, sys, os
sys.path.insert(0, os.path.dirname(__file__))
from asm360 import assemble
os.environ.setdefault('P6060_TOOLS', os.path.dirname(os.path.abspath(__file__)))

rnd = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 1)
n = int(sys.argv[2]) if len(sys.argv) > 2 else 60
ORG = 0x8000


def mvo(a, b):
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


def arith(op, a, b):
    l1, l2 = len(a), len(b)
    m = 1 << (8 * l1)
    x, y = int.from_bytes(a, 'big'), int.from_bytes(b, 'big')
    if b[0] & 0x80:
        y -= 1 << (8 * l2)
    r = x + y if op == 'AM' else x - y
    return (r % m).to_bytes(l1, 'big')


OPC = {'MVO': 0xF1, 'AM': 0xFA, 'SM': 0xF3, 'MVC': 0xD2, 'MVI': 0x92, 'CLI': 0x95}
src = ['BALR 12,0', 'LA 11,2048(0,12)', 'LA 11,2048(0,11)']
data = []
cases = []
for i in range(n):
    op = rnd.choice(list(OPC))
    if op in ('MVO', 'AM', 'SM'):
        l1 = rnd.randint(1, 8); l2 = rnd.randint(1, 8) if op == 'MVO' else rnd.randint(1, l1)
        a = bytes(rnd.randrange(256) for _ in range(l1)); b = bytes(rnd.randrange(256) for _ in range(l2))
        r = ((l1 - 1) << 4) | (l2 - 1)
    elif op == 'MVC':
        l1 = rnd.randint(1, 16); l2 = l1
        a = bytes(rnd.randrange(256) for _ in range(l1)); b = bytes(rnd.randrange(256) for _ in range(l1))
        r = l1 - 1
    else:
        a = bytes([rnd.randrange(256)]); b = b''
        r = rnd.randrange(256)
    cases.append((op, a, b, r))
    src += ['LA 1,%d(0,0)' % r, 'EX 1,X%d' % i, 'BC 8,Z%d' % i, 'BC 4,O%d' % i, 'BC 2,T%d' % i, 'LA 5,3(0,0)',
            'BC 15,S%d' % i, 'Z%d: LA 5,0(0,0)' % i, 'BC 15,S%d' % i, 'O%d: LA 5,1(0,0)' % i, 'BC 15,S%d' % i,
            'T%d: LA 5,2(0,0)' % i, 'S%d: STC 5,C%d' % (i, i)]
    if op in ('MVO', 'AM', 'SM'):
        data += ['X%d: %s A%d(1),B%d(1)' % (i, op, i, i)]
    elif op == 'MVC':
        data += ['X%d: MVC A%d(1),B%d' % (i, i, i)]
    else:
        data += ["X%d: %s A%d,X'00'" % (i, op, i)]
    data += ["A%d: DC X'%s'" % (i, a.hex()), "C%d: DC X'FF'" % i]
    if b:
        data += ["B%d: DC X'%s'" % (i, b.hex())]
    data += ['ALIGN']
src += ['DONE: BC 15,DONE', 'ALIGN'] + data
code, labels = assemble('\n'.join(src), ORG)
cmd = ('cd ~/p6060/work && P6060_T360_AT=8 P6060_T360_RUN=1 P6060_T360_ORG=%x P6060_T360_HEX=%s '
       'P6060_T360_DUMP=%x,%x bash $P6060_TOOLS/run.sh 10 -flop1 disks/122.IMD '
       '-debug -debugger none -autoboot_script $P6060_TOOLS/t360.lua >/dev/null; '
       'grep "^DUMP" mame.out') % (ORG, code.hex(), ORG, len(code))
out = subprocess.run(['wsl', '-d', 'Ubuntu-22.04', '-e', 'bash', '-lc', cmd], capture_output=True, text=True).stdout
dump = bytes.fromhex([l for l in out.splitlines() if l.startswith('DUMP')][0].split()[1])
bad = 0
for i, (op, a, b, r) in enumerate(cases):
    o = labels['A%d' % i] - ORG
    got = dump[o:o + len(a)]
    gcc = dump[labels['C%d' % i] - ORG]
    ecc = None
    if op == 'MVO':
        exp = mvo(a, b)
    elif op in ('AM', 'SM'):
        exp = arith(op, a, b)
    elif op == 'MVC':
        exp = b
    elif op == 'MVI':
        exp = bytes([r])
    else:
        exp = a
        ecc = 0 if a[0] == r else 1 if a[0] < r else 2
    if got != exp or (ecc is not None and gcc != ecc):
        bad += 1
        print('FAIL EX %-3s r=%02X a=%s b=%s -> %s cc %d, expected %s cc %s' % (op, r, a.hex(), b.hex(), got.hex(), gcc, exp.hex(), ecc))
print('%d cases, %d failures' % (n, bad))
