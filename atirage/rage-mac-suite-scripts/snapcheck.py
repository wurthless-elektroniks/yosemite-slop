#!/usr/bin/env python3
"""Tie rule of the quarter-pixel snap. For every drawn triangle of the snap group, test which rounding of
4x (when it lands exactly on .5) reproduces the chip's values:
  trapezoid chips: lead/trail edge INC/DEC (and ERR, except on 3D RAGE whose ERR is pre-stepped in software)
  Pro family:      the X_Y burst words (round(4x), no bias)
Usage: snapcheck.py snap.jsonl.gz"""
import sys, os, math, collections, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from m64 import load, chip_label
from edgecheck2 import err_formula, s32

def f32(x): return struct.unpack('<f', struct.pack('<f', x))[0]
MODES = {
    'half_even': lambda v: round(v),
    'half_up': lambda v: math.floor(v + 0.5),
    'half_down': lambda v: math.ceil(v - 0.5),
    'half_away': lambda v: int(math.copysign(math.floor(abs(v) + 0.5), v)),
    'half_to_zero': lambda v: int(math.copysign(math.ceil(abs(v) - 0.5), v)),
}

def edges(tri, rnd, bias):
    pts = sorted([(rnd(4 * f32(v[0])) + bias, rnd(4 * f32(v[1])) + bias) for v in tri], key=lambda p: (p[1], p[0]))
    return [(pts[i], pts[j]) for i in range(3) for j in range(3) if i != j and pts[i][1] < pts[j][1]]

def main(fn):
    res = collections.defaultdict(collections.Counter)
    for r in load(fn):
        code = r['code']
        for p in r['phases']:
            if p['op'] != 'DrawTriGouraud': continue
            tri = p['args'][0]
            st = {}
            for a, v, h in p['writes']:
                st[a] = v & 0xFFFFFFFF
                if a == 0x120:
                    for e, i, d in ((0x124, 0x128, 0x12C), (0x138, 0x13C, 0x140)):
                        if e not in st: continue
                        E, I, D = s32(st[e]), s32(st[i]), s32(st[d])
                        for m, rnd in MODES.items():
                            ok = any(4 * abs(b[0] - a_[0]) == I and -4 * (b[1] - a_[1]) == D and
                                     (code == 0x102 or err_formula(a_[0], a_[1], b[0], b[1]) == E)
                                     for a_, b in edges(tri, rnd, 1))
                            res[code][m] += ok
                        res[code]['edges'] += 1
                if a == 0x700:
                    got = []
                    for k in range(3):
                        xy = st.get(0x6F4 + 4 * k, 0)
                        x, y = s32(xy) >> 16, ((xy & 0xFFFF) ^ 0x8000) - 0x8000
                        got.append((x, y))
                    for m, rnd in MODES.items():
                        want = sorted((rnd(4 * f32(v[0])), rnd(4 * f32(v[1]))) for v in tri)
                        res[code][m] += sorted(got) == want
                    res[code]['tris'] += 1
    for code, c in sorted(res.items()):
        n = c.pop('edges', 0) or c.pop('tris', 0)
        print('%s %-12s %s of %d: %s' % (hex(code), chip_label(code), 'edges' if code < 0x304 else 'triangles', n,
                                         ', '.join('%s %d' % (m, c[m]) for m in MODES)))

if __name__ == '__main__':
    main(sys.argv[1])
