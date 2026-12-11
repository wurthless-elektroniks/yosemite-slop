"""Mean "lift" per cell: output level minus the exact pre-dither level (v/8). For an ordered
table, cell lift - min lift, x16, is the table's rank; a constant iterator bias cancels.
Usage: dither_cells.py DUMP MODE   (MODE = SCALE_3D_CNTL & 6: 6 ordered, 4 error diffusion)
Input: a --dump file from the macrun suite built with analysis-hooks-*.patch: one record per
final 16 bpp pixel drawn by the 3D engine without texture or blend (ci, surface offset, x, y,
the 86Box interpolator values r/g/b as S.8.16, SCALE_3D_CNTL, the card's and 86Box's pixel).
"""
import numpy as np, sys
dt = np.dtype([('ci','<u4'),('off','<u4'),('x','<i2'),('y','<i2'),('hx','<i2'),('hy','<i2'),
               ('r','<i4'),('g','<i4'),('b','<i4'),('cntl','<u4'),('card','<u2'),('emu','<u2'),('code','u1'),('pad','3u1')])
d = np.fromfile(sys.argv[1], dtype=dt)
want = int(sys.argv[2], 0)
d = d[(d['code'] == 3) & ((d['cntl'] & 6) == want)]
if want == 6: d = d[d['ci'] == d['ci'][0]]
for name, shift in (('r', 10), ('g', 5), ('b', 0)):
    fix = (d[name].astype(np.int64) & 0x1ffffff)
    ok = ((fix >> 16) & 0x1ff) < 248          # keep away from the clamp at 31
    q = ((d['card'] >> shift) & 31).astype(np.int64)
    ok &= np.abs(q - (fix >> 19)) <= 1
    res = q[ok] - fix[ok] / 2 ** 19            # output level minus true level, in output steps
    x, y = d['x'][ok].astype(int), d['y'][ok].astype(int)
    print(f'--- {name}: {ok.sum()} px, mean lift {res.mean():+.3f}')
    for N in (2, 4, 8):
        m = np.array([[res[(x % N == cx) & (y % N == cy)].mean() for cx in range(N)] for cy in range(N)])
        # as a threshold in 1/16 of an output step, relative to the smallest
        print(f'  {N}x{N} mean lift - min, x16 (row = y):')
        for row in (m - m.min()) * 16: print('    ', ' '.join(f'{v:5.1f}' for v in row))
