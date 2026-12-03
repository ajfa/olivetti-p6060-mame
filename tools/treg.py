#!/usr/bin/env python3
"""Random tests of P6060 register instructions against IBM 360 semantics (result and CC).
usage: treg.py [seed] [n]"""
import random, subprocess, sys, os
sys.path.insert(0, os.path.dirname(__file__))
from asm360 import assemble
os.environ.setdefault('P6060_TOOLS', os.path.dirname(os.path.abspath(__file__)))

seed = int(sys.argv[1]) if len(sys.argv) > 1 else 1
n = int(sys.argv[2]) if len(sys.argv) > 2 else 100
rnd = random.Random(seed)
ORG = 0x8000
M = 0xffffffff


def s32(v):
    v &= M
    return v - (1 << 32) if v & 0x80000000 else v


def cc_arith(r, ovf=False):
    if ovf:
        return 3
    r = s32(r)
    return 0 if r == 0 else 1 if r < 0 else 2


def ref(op, a, b, k):
    sa, sb = s32(a), s32(b)
    if op == 'AR':
        r = sa + sb; return r & M, cc_arith(r, not -2**31 <= r < 2**31)
    if op == 'SR':
        r = sa - sb; return r & M, cc_arith(r, not -2**31 <= r < 2**31)
    if op == 'ALR':
        r = a + b; return r & M, (1 if r & M else 0) + (2 if r >> 32 else 0)
    if op == 'SLR':
        r = a + (~b & M) + 1; return r & M, (1 if r & M else 0) + (2 if r >> 32 else 0)
    if op == 'CR':
        return a, 0 if sa == sb else 1 if sa < sb else 2
    if op == 'CLR':
        return a, 0 if a == b else 1 if a < b else 2
    if op == 'LCR':
        r = -sb; return r & M, cc_arith(r, sb == -2**31)
    if op == 'LPR':
        r = abs(sb); return r & M, cc_arith(r, sb == -2**31)
    if op == 'LNR':
        r = -abs(sb); return r & M, cc_arith(r)
    if op == 'LTR':
        return b, cc_arith(b)
    if op == 'NR':
        r = a & b; return r, 0 if r == 0 else 1
    if op == 'OR':
        r = a | b; return r, 0 if r == 0 else 1
    if op == 'XR':
        r = a ^ b; return r, 0 if r == 0 else 1
    if op == 'MLR':
        return (a * b) & M, None
    if op == 'SRL':
        return a >> (k + 1), None
    if op == 'SLL':
        return (a << (k + 1)) & M, None
    if op == 'SRA':
        r = sa >> (k + 1); return r & M, cc_arith(r)
    if op == 'SLA':
        r = sa << (k + 1)
        ovf = not -2**31 <= r < 2**31
        r2 = (sa & 0x80000000 and -1 or 0)
        return None, None   # overflow form differs; result checked only when no overflow
    raise ValueError(op)


OPS = ['AR', 'SR', 'ALR', 'SLR', 'CR', 'CLR', 'LCR', 'LPR', 'LNR', 'LTR', 'NR', 'OR', 'XR', 'MLR', 'SRL', 'SLL', 'SRA']
SH = {'SRL': 0x08, 'SLL': 0x04, 'SRA': 0x03, 'SLA': 0x02}
src = ['BALR 12,0', 'LA 11,2048(0,12)', 'LA 11,2048(0,11)']
data = []
cases = []


def rv():
    c = rnd.random()
    if c < 0.25:
        return rnd.choice([0, 1, M, 0x80000000, 0x7fffffff, 0xffff, 0x10000, 0x8000, 0xff, 0x100])
    if c < 0.5:
        return rnd.randrange(0, 0x20000)
    return rnd.randrange(0, 1 << 32)


for i in range(n):
    op = rnd.choice(OPS)
    a, b, k = rv(), rv(), rnd.randrange(0, 16)
    if op == 'MLR' and rnd.random() < 0.6:
        a, b = rnd.randrange(0, 0x10000), rnd.randrange(0, 0x10000)
    cases.append((op, a, b, k))
    src += ['L 1,A%d' % i, 'L 2,B%d' % i]
    if op in SH:
        src.append("DC X'%02X%X1'" % (SH[op], k))
    else:
        src.append('%s 1,2' % op)
    src += ['ST 1,R%d' % i, 'BC 8,Z%d' % i, 'BC 4,O%d' % i, 'BC 2,T%d' % i, 'LA 5,3(0,0)', 'BC 15,S%d' % i,
            'Z%d: LA 5,0(0,0)' % i, 'BC 15,S%d' % i, 'O%d: LA 5,1(0,0)' % i, 'BC 15,S%d' % i,
            'T%d: LA 5,2(0,0)' % i, 'S%d: STC 5,C%d' % (i, i)]
    data += ["A%d: DC X'%08X'" % (i, a), "B%d: DC X'%08X'" % (i, b), "R%d: DS 4" % i, "C%d: DC X'FF'" % i, 'ALIGN']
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
for i, (op, a, b, k) in enumerate(cases):
    got = int.from_bytes(dump[labels['R%d' % i] - ORG:labels['R%d' % i] - ORG + 4], 'big')
    gcc = dump[labels['C%d' % i] - ORG]
    er, ecc = ref(op, a, b, k)
    okr = er is None or got == er
    okc = ecc is None or gcc == ecc
    if not (okr and okc):
        bad += 1
        print('FAIL %-4s a=%08X b=%08X k=%d -> %08X cc %d, expected %s cc %s' % (op, a, b, k, got, gcc, '%08X' % er if er is not None else '-', ecc))
print('%d cases, %d failures' % (n, bad))
