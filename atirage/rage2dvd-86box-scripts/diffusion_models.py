"""One-dimensional error-diffusion models against the card (SCALE_DITHER clear).
Input: an --events file from the macrun suite built with analysis-hooks-*.patch: per case the
spans the 3D engine drew (trapezoid, y, first, end, lead direction, DST_CNTL, SCALE_3D_CNTL) and
every pixel write in order (VRAM address, r/g/b S.8.16, x, y, span; untextured/unblended flag),
with the card's and 86Box's final pixel and whether this write is the last one there.
Models: scan direction (x+, x-, lead edge, DST_CNTL bit 14), error reset (per span, per
trapezoid, never), error rule (against q<<3, bit-replicated, scaled to 255, none = truncation,
centred truncation error, half of it), input with 0 or 4 fraction bits.
Usage: diffusion_models.py EVENTS [CASES]   (slow: pure Python, use 1-3 cases)
"""
import numpy as np, sys, itertools
SP = np.dtype([('trap','<u4'),('y','<i2'),('first','<i2'),('end','<i2'),('lead','<i2'),('dst_cntl','<u4'),('cntl','<u4')])
EV = np.dtype([('addr','<u4'),('r','<i4'),('g','<i4'),('b','<i4'),('x','<i2'),('y','<i2'),('span','<u4'),('card','<u2'),('emu','<u2'),('final','u1'),('pad','3u1')])
def cases(path, limit):
    f = open(path, 'rb')
    for _ in range(limit):
        h = np.fromfile(f, '<u4', 3)
        if len(h) < 3: return
        sp = np.fromfile(f, SP, h[1]); ev = np.fromfile(f, EV, h[2])
        yield h[0], sp, ev
CH = (('r', 10), ('g', 5), ('b', 0))
def recon(q, kind):
    if kind == 'q<<3': return q << 3
    if kind == 'rep': return (q << 3) | (q >> 2)
    return (q * 255 + 15) // 31
def run(sp, ev, direction, init, rk, frac):
    """predicted 5-bit values per event per channel"""
    pred = np.zeros((len(ev), 3), dtype=np.int64)
    span = ev['span'] & 0x7fffffff
    order = np.argsort(span, kind='stable')
    bounds = np.flatnonzero(np.r_[True, span[order][1:] != span[order][:-1], True])
    err = [0, 0, 0]; prev_trap = None
    vals = [((ev[n].astype(np.int64) & 0x1ffffff) >> (16 - frac)) for n, _ in CH]
    for s0, s1 in zip(bounds[:-1], bounds[1:]):
        idx = order[s0:s1]
        s = sp[span[idx[0]]]
        idx = idx[np.argsort(ev['x'][idx])]
        rev = (direction == 'lead' and s['lead'] < 0) or (direction == 'fill' and not (s['dst_cntl'] & (1 << 14))) or direction == 'x-'
        if rev: idx = idx[::-1]
        if init == 'span' or (init == 'trap' and s['trap'] != prev_trap): err = [0, 0, 0]
        prev_trap = s['trap']
        for c in range(3):
            v = vals[c][idx]; e = err[c]; out = np.empty(len(idx), dtype=np.int64)
            one = 1 << frac
            for i in range(len(idx)):
                a = v[i] + e
                a = min(max(a, 0), 255 * one + one - 1)
                q = min(a >> (3 + frac), 31)
                if rk == 'trunc':
                    e = 0
                elif rk == 'centred':
                    e = (a & (8 * one - 1)) - 4 * one
                elif rk == 'centred_half':
                    e = ((a & (8 * one - 1)) - 4 * one) // 2
                else:
                    e = a - recon(q, rk) * one
                out[i] = q
            err[c] = e; pred[idx, c] = out
    return pred
limit = int(sys.argv[2]) if len(sys.argv) > 2 else 3
data = list(cases(sys.argv[1], limit))
results = {}
for direction, init, rk, frac in itertools.product(('x+', 'x-', 'lead', 'fill'), ('span', 'trap', 'none'), ('q<<3', 'rep', 'scaled', 'trunc', 'centred', 'centred_half'), (0, 4)):
    hit = tot = 0
    for ci, sp, ev in data:
        keep = (ev['final'] == 1) & ((ev['span'] & 0x80000000) == 0)
        if not keep.any(): continue
        p = run(sp, ev, direction, init, rk, frac)
        for c, (n, sh) in enumerate(CH):
            q = (ev['card'][keep] >> sh) & 31
            hit += (p[keep, c] == q).sum(); tot += keep.sum()
    results[(direction, init, rk, frac)] = hit / tot
    print(f'{direction:5s} {init:5s} {rk:7s} frac{frac}: {hit / tot:.4f}', flush=True)
