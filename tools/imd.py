#!/usr/bin/env python3
"""IMD reader for P6060 8" IBM 3740 floppies (77 tracks x 26 sectors x 128 bytes, FM).

  imd.py vtoc  <file.imd>...           list label, datasets and bad sectors
  imd.py raw   <file.imd> <out.img>    write a flat 256256-byte image
  imd.py extract <file.imd> <outdir>   write every dataset (BOE..EOD-1)
"""
import os
import sys

TRACKS, SECTORS, SSIZE = 77, 26, 128


def read_imd(path):
    data = open(path, 'rb').read()
    p = data.index(b'\x1a')
    comment = data[:p].decode('latin-1')
    p += 1
    secs = {}
    bad = []
    while p < len(data):
        mode, cyl, head, nsec, sizecode = data[p:p + 5]
        p += 5
        smap = data[p:p + nsec]
        p += nsec
        if head & 0x80:
            p += nsec
        if head & 0x40:
            p += nsec
        size = 128 << sizecode
        for s in smap:
            t = data[p]
            p += 1
            if t == 0:
                bad.append((cyl, s, 'missing'))
                continue
            if t in (2, 4, 6, 8):
                buf = bytes([data[p]]) * size
                p += 1
            else:
                buf = data[p:p + size]
                p += size
            if t in (5, 6, 7, 8):
                bad.append((cyl, s, 'crc'))
            secs[(cyl, head & 0x0f, s)] = buf
    return comment, secs, bad


def flat(secs):
    out = bytearray()
    for c in range(TRACKS):
        for s in range(1, SECTORS + 1):
            out += secs.get((c, 0, s), b'\0' * SSIZE)[:SSIZE].ljust(SSIZE, b'\0')
    return bytes(out)


def lba(addr):
    # IBM 3740 address "TTHSS": track, head, sector
    t, s = int(addr[0:2]), int(addr[3:5])
    return t * SECTORS + (s - 1)


def vtoc(img):
    vol = img[lba('00007') * SSIZE:][:SSIZE]
    label = vol[4:10].decode('ascii', 'replace') if vol[:4] == b'VOL1' else None
    files = []
    for s in range(8, 27):
        r = img[(s - 1) * SSIZE:][:SSIZE]
        if r[:4] != b'HDR1' or r[5:6] in (b' ', b'\0'):
            continue
        name = r[5:22].decode('ascii', 'replace').strip()
        boe, eoe, eod = (r[28:33].decode(), r[34:39].decode(), r[74:79].decode())
        created = r[47:53].decode('ascii', 'replace')
        files.append((name, boe, eoe, eod, created))
    return label, files


def main():
    cmd = sys.argv[1]
    if cmd == 'vtoc':
        for f in sys.argv[2:]:
            comment, secs, bad = read_imd(f)
            img = flat(secs)
            label, files = vtoc(img)
            print(f'== {os.path.basename(f)} label={label!r} bad={len(bad)}')
            for n, b, e, d, c in files:
                print(f'   {n:17s} {b}-{e} eod={d} created={c}')
    elif cmd == 'raw':
        _, secs, bad = read_imd(sys.argv[2])
        open(sys.argv[3], 'wb').write(flat(secs))
        print('bad sectors:', bad)
    elif cmd == 'extract':
        _, secs, bad = read_imd(sys.argv[2])
        img = flat(secs)
        os.makedirs(sys.argv[3], exist_ok=True)
        for n, b, e, d, c in vtoc(img)[1]:
            end = lba(d) if d.strip() and d.isdigit() else lba(e) + 1
            open(os.path.join(sys.argv[3], n), 'wb').write(img[lba(b) * SSIZE:end * SSIZE])
            print(n, (end - lba(b)) * SSIZE)
        if bad:
            print('bad sectors:', bad)


if __name__ == '__main__':
    main()
