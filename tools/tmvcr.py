#!/usr/bin/env python3
"""Random MVCR tests: move R0 bytes from op2 to op1, overlap-safe (memmove)."""
import random, subprocess, sys, os
sys.path.insert(0, os.path.dirname(__file__))
from asm360 import assemble
os.environ.setdefault('P6060_TOOLS', os.path.dirname(os.path.abspath(__file__)))
rnd = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 1)
n = int(sys.argv[2]) if len(sys.argv) > 2 else 40
ORG = 0x8000; W = 64
src = ['BALR 12,0', 'LA 11,2048(0,12)', 'LA 11,2048(0,11)']; data = []; cases = []
for i in range(n):
    buf = bytes(rnd.randrange(256) for _ in range(W))
    ln = rnd.choice([0, 1, 2, 3, rnd.randrange(0, 40)])
    s = rnd.randrange(0, W - ln + 1); d = rnd.randrange(0, W - ln + 1)
    if rnd.random() < 0.5:
        d = max(0, min(W - ln, s + rnd.choice([-3, -1, 1, 2, 5])))
    cases.append((buf, ln, s, d))
    src += ['LA 0,%d(0,0)' % ln, 'LA 7,M%d+%d' % (i, s), 'LA 8,M%d+%d' % (i, d), "DC X'F200800070000'"[:0] or "DC X'F2008000'", "DC X'7000'"]
    data += ["M%d: DC X'%s'" % (i, buf.hex())]
src += ['DONE: BC 15,DONE', 'ALIGN'] + data
code, labels = assemble('\n'.join(src), ORG)
cmd = ('cd ~/p6060/work && P6060_T360_AT=8 P6060_T360_RUN=1 P6060_T360_ORG=%x P6060_T360_HEX=%s '
       'P6060_T360_DUMP=%x,%x bash $P6060_TOOLS/run.sh 10 -flop1 disks/122.IMD '
       '-debug -debugger none -autoboot_script $P6060_TOOLS/t360.lua >/dev/null; '
       'grep "^DUMP" mame.out') % (ORG, code.hex(), ORG, len(code))
out = subprocess.run(['wsl', '-d', 'Ubuntu-22.04', '-e', 'bash', '-lc', cmd], capture_output=True, text=True).stdout
dump = bytes.fromhex([l for l in out.splitlines() if l.startswith('DUMP')][0].split()[1])
bad = 0
for i, (buf, ln, s, d) in enumerate(cases):
    o = labels['M%d' % i] - ORG
    got = dump[o:o + W]
    e = bytearray(buf); e[d:d + ln] = buf[s:s + ln]
    if got != bytes(e):
        bad += 1
        print('FAIL len %d src %d dst %d\n  got %s\n  exp %s' % (ln, s, d, got.hex(), bytes(e).hex()))
print('%d cases, %d failures' % (n, bad))
