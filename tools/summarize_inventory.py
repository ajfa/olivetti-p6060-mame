#!/usr/bin/env python3
"""Summarize inventory/*.txt: one line per disk (label, system version, datasets, live library files)."""
import glob, os, re, sys
rows = []
for p in sorted(glob.glob(os.path.join(sys.argv[1], '*.txt'))):
    t = open(p, encoding='latin-1').read()
    disk = os.path.basename(p)[:-4]
    m = re.search(r"label='([^']*)'", t)
    label = m.group(1).strip() if m else '?'
    ds = re.findall(r"^   (\S+)\s+\S*\s+(\d{5})-(\d{5})", t, re.M)
    dsn = [d[0] for d in ds]
    sysv = next((d[4:] for d in dsn if d.startswith('P6FWR')), '')
    files = re.findall(r"^[0-9a-f]{6}  (\S+)\s+([A-Z])\s+\d+\s+\d+\s+\d+\s+(\d{6})?", t, re.M)
    names = ['%s(%s)' % (f[0], f[1]) for f in files]
    dates = sorted({f[2][4:6] + f[2][2:4] + f[2][0:2] for f in files if f[2]})
    yrs = sorted({'19' + d[0:2] for d in dates})
    rows.append((disk, label, sysv, ' '.join(dsn), len(files), '-'.join(yrs[:1] + yrs[-1:]) if yrs else '', ' '.join(names)))
for r in rows:
    print('%s | %s | sys %s | %s | %d files %s | %s' % (r[0], r[1], r[2] or '-', r[3], r[4], r[5], r[6][:300]))
