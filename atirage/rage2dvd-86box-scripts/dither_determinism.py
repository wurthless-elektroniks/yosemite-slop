"""Is the card's 5-bit output a function of the pre-dither colour and the pixel's position in an
N x M cell? Prints the fraction of pixels that disagree with the majority for their key.
Usage: dither_determinism.py DUMP   (filters to 555 with DITHER_EN and SCALE_DITHER set)
Input: a --dump file from the macrun suite built with analysis-hooks-*.patch: one record per
final 16 bpp pixel drawn by the 3D engine without texture or blend (ci, surface offset, x, y,
the 86Box interpolator values r/g/b as S.8.16, SCALE_3D_CNTL, the card's and 86Box's pixel).
"""
import numpy as np, sys
dt = np.dtype([('ci','<u4'),('off','<u4'),('x','<i2'),('y','<i2'),('hx','<i2'),('hy','<i2'),
               ('r','<i4'),('g','<i4'),('b','<i4'),('cntl','<u4'),('card','<u2'),('emu','<u2'),('code','u1'),('pad','3u1')])
d = np.fromfile(sys.argv[1], dtype=dt)
print(len(d), 'records; cntl', {hex(c): int((d['cntl'] == c).sum()) for c in np.unique(d['cntl'])}, 'codes', np.unique(d['code']))
print('hook xy == surface xy:', bool((d['x'] == d['hx']).all() and (d['y'] == d['hy']).all()))
d = d[(d["code"] == 3) & ((d["cntl"] & 6) == 6)]
def inconsistent(key, q):
    pair = key * 32 + q
    up, cnt = np.unique(pair, return_counts=True)
    k = up // 32
    # majority count per key
    order = np.lexsort((-cnt, k))
    k2, c2 = k[order], cnt[order]
    first = np.r_[True, k2[1:] != k2[:-1]]
    return 1 - c2[first].sum() / len(q), first.sum()
for name, shift in (('r', 10), ('g', 5), ('b', 0)):
    fix = d[name].astype(np.int64) & 0x1ffffff
    v = (fix >> 16) & 0x1ff
    ok = v < 256
    fix, v = fix[ok], v[ok]
    q = ((d['card'][ok] >> shift) & 31).astype(np.int64)
    qe = ((d['emu'][ok] >> shift) & 31).astype(np.int64)
    x, y = d['x'][ok].astype(np.int64), d['y'][ok].astype(np.int64)
    print(f'--- {name}: {len(v)} px; card==v>>3 {np.mean(q == v >> 3):.3f}; 86Box match {np.mean(q==qe):.3f}; card-(v>>3) in', np.unique(q - (v >> 3), return_counts=True))
    for vbits in (8, 12, 16):
        vv = (fix >> (24 - vbits)) & ((1 << vbits) - 1)
        for N, M in ((1,1),(2,2),(4,4),(8,8),(16,16),(32,32)):
            key = (vv * 64 + (x % N)) * 64 + (y % M)
            bad, nk = inconsistent(key, q)
            print(f'   v{vbits:2d} cell {N:2d}x{M:<2d}: keys {nk:8d}, inconsistent {bad:.4f}')
