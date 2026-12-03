#!/usr/bin/env python3
"""Disassemble P6060 360-like code. usage: dis360.py <opc.h> <image> <file_offset> <word_addr> <nwords>"""
import re, sys
opc_h, img, off, wa, n = sys.argv[1], sys.argv[2], int(sys.argv[3], 0), int(sys.argv[4], 0), int(sys.argv[5], 0)
ops = {}
for m in re.finditer(r'\{\s*"([^"]+)"\s*,\s*(0x[0-9A-Fa-f]+|\d+)\s*,\s*(\w+)\s*,\s*(\w+)', open(opc_h).read()):
    name, code, mask, fmt = m.groups()
    code = int(code, 0)
    if mask in ('MASK_BC', 'MASK_BCR'):
        continue
    ops.setdefault(code, (name, fmt))
data = open(img, 'rb').read()[off:]
p = 0
end = n * 2
while p + 6 <= len(data) and p < end:
    op = data[p]
    name, fmt = ops.get(op, ('??%02x' % op, 'INSTR_RR_RR'))
    if op in (0x47,):
        name, fmt = 'bc', 'INSTR_RX_MRRD'
    if op == 0x07:
        name, fmt = 'bcr', 'INSTR_RR_MR'
    size = 2 if fmt.startswith('INSTR_RR') else 6 if fmt.startswith('INSTR_SS') else 4
    b = data[p:p + size]
    if fmt.startswith('INSTR_RR'):
        args = 'r%d,r%d' % (b[1] >> 4, b[1] & 15) if 'U' not in fmt else '%d,%d' % (b[1] >> 4, b[1] & 15)
    elif fmt.startswith('INSTR_RX') or fmt.startswith('INSTR_RS'):
        args = '%d,%03X(%d,%d)' % (b[1] >> 4, ((b[2] & 15) << 8) | b[3], b[1] & 15, b[2] >> 4)
    elif fmt.startswith('INSTR_SI'):
        args = '%03X(%d),X\'%02X\'' % (((b[2] & 15) << 8) | b[3], b[2] >> 4, b[1])
    elif len(b) == 6:
        args = 'L=%02X %03X(%d),%03X(%d)' % (b[1], ((b[2] & 15) << 8) | b[3], b[2] >> 4, ((b[4] & 15) << 8) | b[5], b[4] >> 4)
    else:
        args = '(%s) %s' % (fmt, b.hex())
    print('%04X: %-12s %-6s %s' % (wa + p // 2, b.hex(), name, args))
    p += size
