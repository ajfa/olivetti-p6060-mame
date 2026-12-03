#!/usr/bin/env python3
"""ISO (character class) for 20-7F and random MLH against the manual."""
import random, subprocess, sys, os
sys.path.insert(0, os.path.dirname(__file__))
from asm360 import assemble
os.environ.setdefault('P6060_TOOLS', os.path.dirname(os.path.abspath(__file__)))
rnd = random.Random(1)
ORG = 0x8000
src = ['BALR 12,0', 'LA 11,2048(0,12)', 'LA 11,2048(0,11)']; data = []; chk = []
for c in range(0x20, 0x80):
    i = len(chk)
    src += ["DC X'8200'", 'DC AL2(0)'[:0] or "DC X'0000'"]
    # ISO 0,CH(0,0) needs base: use explicit LA 1 then ISO 0(1)
    src = src[:-2]
    src += ['LA 1,CH%d' % i, "DC X'82001000'", 'BC 8,Z%d' % i, 'BC 4,O%d' % i, 'BC 2,T%d' % i, 'LA 5,3(0,0)', 'BC 15,S%d' % i,
            'Z%d: LA 5,0(0,0)' % i, 'BC 15,S%d' % i, 'O%d: LA 5,1(0,0)' % i, 'BC 15,S%d' % i,
            'T%d: LA 5,2(0,0)' % i, 'S%d: STC 5,C%d' % (i, i)]
    data += ["CH%d: DC X'%02X'" % (i, c), "C%d: DC X'FF'" % i]
    chk.append(('ISO', c))
for k in range(40):
    i = len(chk)
    a = rnd.choice([rnd.randrange(0, 0x10000), rnd.randrange(0, 1 << 32), rnd.randrange(0, 0x100)])
    h = rnd.choice([rnd.randrange(0, 0x10000), rnd.randrange(0, 0x100)])
    src += ['L 3,A%d' % i, 'MLH 3,H%d' % i, 'ST 3,R%d' % i]
    data += ['ALIGN', "A%d: DC X'%08X'" % (i, a), "R%d: DS 4" % i, "H%d: DC X'%04X'" % (i, h)]
    chk.append(('MLH', a, h))
src += ['DONE: BC 15,DONE', 'ALIGN'] + data
code, labels = assemble('\n'.join(src), ORG)
cmd = ('cd ~/p6060/work && P6060_T360_AT=8 P6060_T360_RUN=1 P6060_T360_ORG=%x P6060_T360_HEX=%s '
       'P6060_T360_DUMP=%x,%x bash $P6060_TOOLS/run.sh 10 -flop1 disks/122.IMD '
       '-debug -debugger none -autoboot_script $P6060_TOOLS/t360.lua >/dev/null; '
       'grep "^DUMP" mame.out') % (ORG, code.hex(), ORG, len(code))
out = subprocess.run(['wsl', '-d', 'Ubuntu-22.04', '-e', 'bash', '-lc', cmd], capture_output=True, text=True).stdout
dump = bytes.fromhex([l for l in out.splitlines() if l.startswith('DUMP')][0].split()[1])
bad = 0
for i, c in enumerate(chk):
    if c[0] == 'ISO':
        ch = c[1]; got = dump[labels['C%d' % i] - ORG]
        exp = 0 if 0x41 <= ch <= 0x5a else 1 if 0x30 <= ch <= 0x39 else 2 if chr(ch) in '+-*/^' else 3
        if got != exp:
            bad += 1; print('ISO %02X %r cc %d expected %d' % (ch, chr(ch), got, exp))
    else:
        _, a, h = c; o = labels['R%d' % i] - ORG
        got = int.from_bytes(dump[o:o + 4], 'big'); exp = (a * h) & 0xffffffff
        if got != exp:
            bad += 1; print('MLH %08X * %04X -> %08X expected %08X' % (a, h, got, exp))
print('%d checks, %d differences' % (len(chk), bad))
