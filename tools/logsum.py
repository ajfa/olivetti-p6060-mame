#!/usr/bin/env python3
"""Summarize error.log from time T: drop noise, collapse repeated 2-line patterns. usage: logsum.py log T [max]"""
import re, sys
log, t0 = sys.argv[1], float(sys.argv[2])
mx = int(sys.argv[3]) if len(sys.argv) > 3 else 200
noise = re.compile(r'status 02 \(cyl|byte .: expected|COM C1$|sel 00$|console out')
on, out = False, []
for l in open(log, errors='replace'):
    l = l.rstrip()
    m = re.match(r'\[:fdc\d?\] ([0-9.]+) ', l)
    if m and float(m.group(1)) >= t0:
        on = True
    if not on or noise.search(l):
        continue
    out.append(l)
key = lambda l: re.sub(r'[0-9]+\.[0-9]+ |\(cyl \d+ pos \d+\)', '', l)
i, res = 0, []
while i < len(out):
    for w in (1, 2, 3):
        n = 1
        while out[i + n*w:i + (n+1)*w] and [key(x) for x in out[i + n*w:i + (n+1)*w]] == [key(x) for x in out[i:i+w]]:
            n += 1
        if n > 2:
            res.append('%dx { %s }' % (n, ' | '.join(out[i:i+w]))); i += n*w; break
    else:
        res.append(out[i]); i += 1
print('\n'.join(res[:mx]))
