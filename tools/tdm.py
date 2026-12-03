#!/usr/bin/env python3
"""Random DM (divide memory) tests: R2 (32 bits) / R1 low halfword -> quotient, remainder halfwords."""
import random, subprocess, sys, os
sys.path.insert(0, os.path.dirname(__file__))
from asm360 import assemble
os.environ.setdefault('P6060_TOOLS', os.path.dirname(os.path.abspath(__file__)))
rnd = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 1)
n = int(sys.argv[2]) if len(sys.argv) > 2 else 80
ORG = 0x8000
src = ['BALR 12,0', 'LA 11,2048(0,12)', 'LA 11,2048(0,11)']; data = []; cases = []
for i in range(n):
    d = rnd.choice([rnd.randrange(1, 0x10000), rnd.randrange(1, 0x100), rnd.choice([1, 2, 3, 7, 10, 100, 0x8000, 0xffff, 0x7fff])])
    q = rnd.choice([rnd.randrange(0, 0x10000), rnd.randrange(0, 0x100)])
    r = rnd.randrange(0, d)
    a = q * d + r
    if rnd.random() < 0.2:
        a = rnd.randrange(0, 0x10000)
    cases.append((a, d))
    src += ['L 2,A%d' % i, 'L 1,D%d' % i, 'DM 1,2,O%d' % i]
    data += ["A%d: DC X'%08X'" % (i, a), "D%d: DC X'%08X'" % (i, d), 'O%d: DS 4' % i]
src += ['DONE: BC 15,DONE', 'ALIGN'] + data
code, labels = assemble('\n'.join(src), ORG)
cmd = ('cd ~/p6060/work && P6060_T360_AT=8 P6060_T360_RUN=1 P6060_T360_ORG=%x P6060_T360_HEX=%s '
       'P6060_T360_DUMP=%x,%x bash $P6060_TOOLS/run.sh 10 -flop1 disks/122.IMD '
       '-debug -debugger none -autoboot_script $P6060_TOOLS/t360.lua >/dev/null; '
       'grep "^DUMP" mame.out') % (ORG, code.hex(), ORG, len(code))
out = subprocess.run(['wsl', '-d', 'Ubuntu-22.04', '-e', 'bash', '-lc', cmd], capture_output=True, text=True).stdout
dump = bytes.fromhex([l for l in out.splitlines() if l.startswith('DUMP')][0].split()[1])
bad = 0
for i, (a, d) in enumerate(cases):
    o = labels['O%d' % i] - ORG
    gq, gr = int.from_bytes(dump[o:o + 2], 'big'), int.from_bytes(dump[o + 2:o + 4], 'big')
    eq, er = (a & 0xffff) // d, (a & 0xffff) % d
    if (gq, gr) != (eq, er):
        bad += 1
        print('FAIL %08X / %04X -> q %04X r %04X, expected q %04X r %04X (true q %X)' % (a, d, gq, gr, eq, er, a // d))
print('%d cases, %d failures' % (n, bad))
