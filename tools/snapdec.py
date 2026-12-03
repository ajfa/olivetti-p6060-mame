#!/usr/bin/env python3
"""Decode a directory of p6060 snapshots, print changes: snapdec.py <dir> <font.json>"""
import sys, glob, json, os
from PIL import Image
font = json.load(open(sys.argv[2]))
last = None
for p in sorted(glob.glob(os.path.join(sys.argv[1], '*.png'))):
    im = Image.open(p).convert('RGB')
    cols = []
    for c in range(224):
        v = 0
        for r in range(8):
            if im.getpixel((8 + c * 3, 8 + r * 4 + (2 if r == 7 else 0)))[0] > 0x80:
                v |= 1 << r
        cols.append(v)
    s = ''.join(font.get(''.join('%02x' % (v & 0x7f) for v in cols[i*7+2:i*7+7]), '?') for i in range(32))
    lamps = ''.join('1' if im.getpixel((8 + i * 20 + 4, 55))[0] > 0xc0 else '0' for i in range(16))
    if (s, lamps) != last:
        print(os.path.basename(p), '[' + s + ']', lamps)
        last = (s, lamps)
