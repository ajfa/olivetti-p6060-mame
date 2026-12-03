#!/usr/bin/env python3
"""Tiny two-pass assembler for 360-style test programs run on the P6060 firmware.

Program lines: "label: OP operands" or "OP operands"; ';' starts a comment.
Base register 12 is set by the first instruction (BALR 12,0) and addresses
are resolved as displacement(12).  DC X'..' / DC F'n' / DC H'n' / DS n.
"""
import re, struct, sys

RR = {'BALR': 0x05, 'BCR': 0x07, 'LPR': 0x10, 'LNR': 0x11, 'LTR': 0x12, 'LCR': 0x13,
      'NR': 0x14, 'CLR': 0x15, 'OR': 0x16, 'XR': 0x17, 'LR': 0x18, 'CR': 0x19,
      'AR': 0x1A, 'SR': 0x1B, 'ALR': 0x1E, 'SLR': 0x1F, 'MLR': 0x26}
RX = {'MLH': 0x83, 'EX': 0x44, 'STH': 0x40, 'LA': 0x41, 'STC': 0x42, 'IC': 0x43, 'BAL': 0x45, 'BCT': 0x46,
      'BC': 0x47, 'LH': 0x48, 'CH': 0x49, 'AH': 0x4A, 'SH': 0x4B, 'ST': 0x50,
      'N': 0x54, 'CL': 0x55, 'O': 0x56, 'X': 0x57, 'L': 0x58, 'C': 0x59, 'A': 0x5A,
      'S': 0x5B, 'AL': 0x5E, 'SL': 0x5F, 'LC': 0x53, 'LN': 0x51, 'LT': 0x52}
SS2 = {'SES': 0xF7, 'SESM': 0xF0, 'DIS': 0xF8, 'AM': 0xFA, 'ALM': 0xFB, 'SM': 0xF3, 'SLM': 0xF4, 'CM': 0xF9, 'CLM': 0xF5, 'MVO': 0xF1, 'CSBH': 0xF6}
RS = {'DM': 0x85, 'STM': 0x90, 'LM': 0x98, 'BXH': 0x86, 'BXLE': 0x87}
SI = {'INIO': 0x93, 'LIE': 0x99, 'LINE': 0x9B, 'TM': 0x91, 'MVI': 0x92, 'NI': 0x94, 'CLI': 0x95, 'OI': 0x96, 'XI': 0x97}
SS = {'MVC': 0xD2, 'NC': 0xD4, 'CLC': 0xD5, 'OC': 0xD6, 'XC': 0xD7, 'TR': 0xDC, 'TRT': 0xDD,
      'MVN': 0xD1, 'MVZ': 0xD3, 'CBS': 0xDB}


def num(s, labels):
    s = s.strip()
    if s in labels:
        return labels[s]
    m = re.match(r'(\w+)\+(\d+)$', s)
    if m and m.group(1) in labels:
        return labels[m.group(1)] + int(m.group(2))
    if s.upper().startswith("X'"):
        return int(s[2:-1], 16)
    return int(s, 0)


def assemble(src, origin):
    lines = []
    for raw in src.splitlines():
        line = raw.split(';')[0].rstrip()
        if not line.strip():
            continue
        label = None
        m = re.match(r'\s*(\w+):\s*(.*)$', line)
        if m:
            label, line = m.group(1), m.group(2)
        parts = line.split(None, 1)
        op = parts[0].upper() if parts else ''
        arg = parts[1] if len(parts) > 1 else ''
        lines.append((label, op, arg))

    def size(op, arg):
        if op in RR: return 2
        if op in RX or op in SI or op in RS: return 4
        if op in SS or op in SS2: return 6
        if op == 'DC':
            t = arg[0].upper()
            if t == 'X': return len(arg[2:-1]) // 2
            if t == 'F': return 4
            if t == 'H': return 2
        if op == 'DS': return int(arg, 0)
        if op == 'ALIGN': return 0
        raise ValueError(op)

    labels, pc = {}, origin
    for label, op, arg in lines:
        if op == 'ALIGN':
            pc = (pc + 3) & ~3
        if label:
            labels[label] = pc
        pc += size(op, arg)
    base = origin + 2   # BALR 12,0 is the first instruction

    def dbd(expr):
        # D(X,B) explicit or label -> (x, b, d)
        m = re.match(r'(.+)\((\d+)(?:,(\d+))?\)$', expr.strip())
        if m:
            d = num(m.group(1), labels)
            if m.group(3) is not None:
                return int(m.group(2)), int(m.group(3)), d
            return 0, int(m.group(2)), d
        a = num(expr, labels)
        if a - base >= 4096:     # second 4K page: R11 = R12 + 4096
            return 0, 11, a - base - 4096
        return 0, 12, a - base

    out, pc = bytearray(), origin
    for label, op, arg in lines:
        if op == 'ALIGN':
            while (origin + len(out)) & 3:
                out.append(0)
            continue
        a = [x.strip() for x in re.split(r',(?![^(]*\))', arg)] if arg else []
        if op in RR:
            out += bytes([RR[op], (num(a[0], labels) << 4) | num(a[1], labels)])
        elif op in RX:
            x, b, d = dbd(a[1])
            assert 0 <= d < 4096, (op, arg, d)
            out += bytes([RX[op], (num(a[0], labels) << 4) | x, (b << 4) | (d >> 8), d & 0xff])
        elif op in RS:
            x, b, d = dbd(a[2])
            out += bytes([RS[op], (num(a[0], labels) << 4) | num(a[1], labels), (b << 4) | (d >> 8), d & 0xff])
        elif op in SI:
            x, b, d = dbd(a[0])
            out += bytes([SI[op], num(a[1], labels) & 0xff, (b << 4) | (d >> 8), d & 0xff])
        elif op in SS:
            m = re.match(r'(.+)\((\d+)\)$', a[0])
            l = int(m.group(2)) - 1
            _, b1, d1 = dbd(m.group(1))
            _, b2, d2 = dbd(a[1])
            out += bytes([SS[op], l, (b1 << 4) | (d1 >> 8), d1 & 0xff, (b2 << 4) | (d2 >> 8), d2 & 0xff])
        elif op in SS2:
            m1 = re.match(r'(.+)\((\d+)\)$', a[0]); m2 = re.match(r'(.+)\((\d+)\)$', a[1])
            l1, l2 = int(m1.group(2)) - 1, int(m2.group(2)) - 1
            _, b1, d1 = dbd(m1.group(1)); _, b2, d2 = dbd(m2.group(1))
            out += bytes([SS2[op], (l1 << 4) | l2, (b1 << 4) | (d1 >> 8), d1 & 0xff, (b2 << 4) | (d2 >> 8), d2 & 0xff])
        elif op == 'DC':
            t = arg[0].upper()
            if t == 'X': out += bytes.fromhex(arg[2:-1])
            elif t == 'F': out += struct.pack('>i', int(arg[2:-1], 0))
            elif t == 'H': out += struct.pack('>h', int(arg[2:-1], 0))
        elif op == 'DS':
            out += bytes(int(arg, 0))
        else:
            raise ValueError(op)
    return bytes(out), labels


if __name__ == '__main__':
    code, labels = assemble(open(sys.argv[1]).read(), int(sys.argv[2], 0))
    print(code.hex())
    for k, v in sorted(labels.items(), key=lambda kv: kv[1]):
        print('%s %04x' % (k, v))
