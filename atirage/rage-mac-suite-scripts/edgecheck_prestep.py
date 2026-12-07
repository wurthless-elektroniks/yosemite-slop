"""Check RAGE II trapezoid ERR/INC/DEC against the formula from the Windows notes, for every drawn trapezoid
whose input triangle is known (immediate draws) on trapezoid-engine chips."""
import sys, collections
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from m64 import *

def s32(v): return v - (1 << 32) if v & 0x80000000 else v

def q(x): return int(round(4 * x)) + 1   # quarter-pixel with +1 bias (Windows notes)

def err_formula(x0, y0, x1, y1):
    dx, dy = x1 - x0, y1 - y0
    if dx >= 0:
        return abs(dx) * (3 - (y0 & 3)) - dy * (3 - (x0 & 3))
    return abs(dx) * (3 - (y0 & 3)) - dy * ((x0 & 3) + 1) + 1

def prestep(e, D):
    while e > 0: e += D
    return e

def edges(tri):
    pts = sorted([(q(v[0]), q(v[1])) for v in tri], key=lambda p: (p[1], p[0]))
    out = []
    for i in range(3):
        for j in range(3):
            if i != j and pts[i][1] < pts[j][1]:
                out.append((pts[i], pts[j]))
    return out

def check(fn, codes, ops=('DrawTriGouraud', 'DrawTriTexture')):
    res = collections.defaultdict(collections.Counter)
    bad = []
    for r in load(fn):
        if r['code'] not in codes: continue
        for pi, p in enumerate(r['phases']):
            if p['op'] not in ops: continue
            tri = p['args'][0]
            st = {}
            for w in p['writes']:
                st[w[0]] = w[1]
                if w[0] != 0x120: continue
                for side, (e, i, d) in (('lead', (0x124, 0x128, 0x12C)), ('trail', (0x138, 0x13C, 0x140))):
                    if e not in st: continue
                    E, I, D = s32(st[e]), s32(st[i]), s32(st[d])
                    cands = [(a, b) for a, b in edges(tri) if 4 * abs(b[0] - a[0]) == I and -4 * (b[1] - a[1]) == D]
                    if not cands:
                        res[r['code']][(side, 'no-edge-match')] += 1
                        if len(bad) < 6: bad.append((r['id'], side, E, I, D, [[round(c, 2) for c in v[:2]] for v in tri]))
                        continue
                    ok = any(prestep(err_formula(a[0], a[1], b[0], b[1]), D) == E for a, b in cands)
                    res[r['code']][(side, 'ok' if ok else 'ERR-mismatch')] += 1
                    if not ok and len(bad) < 12:
                        a, b = cands[0]
                        bad.append((r['id'], side, 'E=%d want %d' % (E, err_formula(a[0], a[1], b[0], b[1])), a, b))
    for c, v in sorted(res.items()):
        print(hex(c), chip_label(c), dict(v))
    for b in bad: print('   ', b)

if __name__ == '__main__':
    check(sys.argv[1], [int(x, 16) for x in sys.argv[2].split(',')])
