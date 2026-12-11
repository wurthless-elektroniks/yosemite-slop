"""Exact-match rate of candidate ordered-dither formulas against the card (Rage Pro rank table
with its scaled M(v), plain truncation, 86Box's Bayer stand-in, ...).
Usage: dither_models.py DUMP
Input: a --dump file from the macrun suite built with analysis-hooks-*.patch: one record per
final 16 bpp pixel drawn by the 3D engine without texture or blend (ci, surface offset, x, y,
the 86Box interpolator values r/g/b as S.8.16, SCALE_3D_CNTL, the card's and 86Box's pixel).
"""
import numpy as np, sys
dt = np.dtype([('ci','<u4'),('off','<u4'),('x','<i2'),('y','<i2'),('hx','<i2'),('hy','<i2'),
               ('r','<i4'),('g','<i4'),('b','<i4'),('cntl','<u4'),('card','<u2'),('emu','<u2'),('code','u1'),('pad','3u1')])
d = np.fromfile(sys.argv[1], dtype=dt)
d = d[(d['code'] == 3) & ((d['cntl'] & 6) == 6)]
d = d[d['ci'] == d['ci'][0]]
RANK = np.array([[15,7,13,5],[3,11,1,9],[12,4,14,6],[0,8,2,10],[13,5,15,7],[1,9,3,11],[14,6,12,4],[2,10,0,8]])
for name, shift in (('r', 10), ('g', 5), ('b', 0)):
    fix = (d[name].astype(np.int64) & 0x1ffffff)
    v = (fix >> 16) & 0x1ff
    ok = v < 256
    q = ((d['card'] >> shift) & 31).astype(np.int64)
    ok &= np.abs(q - (v >> 3)) <= 1
    fix, v, q = fix[ok], v[ok], q[ok]
    x, y = d['x'][ok].astype(int), d['y'][ok].astype(int)
    rank = RANK[y & 7, x & 3]
    M = 2 * v - (v >> 4) + (v >> 7)
    Mg = M - ((v >> 3) & ~(v >> 6) & 1)
    models = {
        'Pro M(v8)': (M + rank) >> 4,
        'Pro green M': (Mg + rank) >> 4,
        'trunc v8*2': (2 * v + rank) >> 4,
        'trunc with fraction (fix>>15)': ((fix >> 15) + rank) >> 4,
        'scaled with fraction': ((fix * 31 // 255 >> 15) + rank) >> 4,
        'rank in 8-bit units v+rank/2': (v + rank // 2) >> 3,
        'v + rank*7/15': (v + (rank * 7 + 7) // 15) >> 3,
        '86Box bayer4 (emu)': ((d['emu'][ok] >> shift) & 31).astype(np.int64),
    }
    print(f'--- {name}: {len(q)} px')
    for k, p in models.items():
        p = np.minimum(p, 31)
        print(f'   {k:32s} {np.mean(p == q):.4f}   (card higher {np.mean(q > p):.4f}, lower {np.mean(q < p):.4f})')
