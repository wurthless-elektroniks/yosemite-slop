#!/usr/bin/env python3
"""Rage Pro family: match every setup-engine burst vertex back to the RAVE input vertex it came from.

Yields one dict per burst vertex with the input floats and the burst values, plus the mode state
(SCALE_3D_CNTL, ALPHA_TST_CNTL, TEX_CNTL, DP_FRGD_CLR) in effect at the kick. Matching is by
XY: burst X_Y = round(4x), round(4y) (quarter pixels). Deferred triangles are matched against all
vertices given to deferred draw calls in the same case.

  progather.py file.jsonl.gz [group-filter]   prints a summary; import gather() for analysis.
"""
import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from m64 import load

PRO = (0x304, 0x406, 0x415)
DRAWS = ('DrawTriGouraud', 'DrawTriTexture', 'DrawVGouraud', 'DrawVTexture', 'DrawTriMeshGouraud',
         'DrawTriMeshTexture', 'SubmitVerticesGouraud', 'SubmitVerticesTexture')


def f32(u): return struct.unpack('<f', struct.pack('<I', u & 0xFFFFFFFF))[0]
def q(v): return round(4 * struct.unpack('<f', struct.pack('<f', v))[0])


def input_verts(p):
    """Vertex lists given to a draw phase (as stored in args)."""
    op, args = p['op'], p['args']
    if op in ('DrawTriGouraud', 'DrawTriTexture'): return list(args[0])
    if op in ('DrawVGouraud', 'DrawVTexture'): return list(args[1])
    if op in ('SubmitVerticesGouraud', 'SubmitVerticesTexture'): return list(args[0])
    return []


def gather(fn, codes=PRO):
    for r in load(fn):
        if r['code'] not in codes: continue
        st = {}
        pending = []          # vertices given to draw calls (any could be drawn later)
        for pi, p in enumerate(r['phases']):
            iv = input_verts(p)
            if p['op'] in DRAWS and not any(w[0] == 0x700 for w in p['writes']):
                pending += iv          # nothing reached the chip: the engine queued it
            for a, v, h in p['writes']:
                st[a] = v & 0xFFFFFFFF
                if a != 0x700: continue
                cand = iv if p['op'] in DRAWS else pending
                for k in range(3):
                    xy = st.get(0x6F4 + 4 * k)
                    if xy is None: continue
                    bx, by = xy >> 16, xy & 0xFFFF
                    if bx & 0x8000: bx -= 0x10000
                    if by & 0x8000: by -= 0x10000
                    m = [u for u in cand if (q(u[0]), q(u[1])) == (bx, by)]
                    # textured (SCALE_3D_CNTL fcn 2) vs Gouraud (fcn 3); textured inputs have 16 floats
                    textured = (st.get(0x1FC, 0) >> 6) & 3 == 2
                    m = [u for u in m if (len(u) > 8) == textured] or m
                    if textured and len(m) > 1:
                        wb = st.get(0x6AC + 12 * k + 8)
                        mw = [u for u in m if wb is not None and abs(f32(wb) - u[3]) < 1e-6]
                        m = mw or m
                    if len(m) > 1 and all(u == m[0] for u in m): m = m[:1]
                    rec = {'id': r['id'], 'code': r['code'], 'params': r['params'], 'phase': p['op'], 'pi': pi,
                           'k': k, 'input': m[0] if m else None, 'nmatch': len(m),
                           'spec': st.get(0x6D0 + 4 * k), 'z': st.get(0x6DC + 4 * k), 'argb': st.get(0x6E8 + 4 * k),
                           'stw': [f32(st.get(0x6AC + 12 * k + 4 * j, 0)) for j in range(3)],
                           's3d': st.get(0x1FC, 0), 'atst': st.get(0x150, 0), 'texcntl': st.get(0x374, 0),
                           'fogclr': st.get(0x2C4, 0), 'area': f32(v)}
                    yield rec


if __name__ == '__main__':
    import collections
    n = collections.Counter()
    for rec in gather(sys.argv[1]):
        n[(rec['phase'], rec['nmatch'] > 0)] += 1
    for k, v in sorted(n.items()): print(k, v)
