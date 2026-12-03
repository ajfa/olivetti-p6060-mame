#!/usr/bin/env python3
"""Read the 224 display columns (bit r = row r, bit 7 = pointer) from a p6060 snapshot PNG.
usage: dispcols.py snap.png [font.bin]  -> prints hex columns, and text if a font map is given"""
import sys, json
from PIL import Image
im = Image.open(sys.argv[1]).convert('RGB')
cols = []
for c in range(224):
    v = 0
    for r in range(8):
        x, y = 8 + c * 3, 8 + r * 4 + (2 if r == 7 else 0)
        p = im.getpixel((x, y))
        if p[0] > 0x80:
            v |= 1 << r
    cols.append(v)
print(' '.join('%02x' % v for v in cols))
if len(sys.argv) > 2:
    font = json.load(open(sys.argv[2]))   # "hex5cols" -> char
    s = ''
    for i in range(32):
        g = ''.join('%02x' % (v & 0x7f) for v in cols[i * 7 + 2:i * 7 + 7])
        s += font.get(g, '?' if g != '0000000000' else ' ')
    print('[' + s + ']')
