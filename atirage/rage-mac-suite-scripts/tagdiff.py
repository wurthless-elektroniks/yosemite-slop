import sys, collections, json
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from m64 import *

MODE = [0x1FC, 0x14C, 0x150, 0x374, 0x370, 0x2D0, 0x2D4, 0x2D8, 0x308, 0x300, 0x304, 0x2C4, 0x2C0,
        0x2C8, 0x2A8, 0x2B4, 0x288, 0x280, 0x284, 0x704, 0x330, 0x100, 0x148, 0x1B4, 0x180, 0x37C, 0x33C]
MODE += list(range(0x1C0, 0x1EC, 4))

def sig(st, kreg, code, opname):
    d = {}
    for a in MODE:
        if a in st: d[a] = st[a]
    # DST_CNTL bits other than per-trapezoid direction
    if 0x130 in st: d[0x130] = st[0x130] & ~0x6001  # drop bits 0,13,14 (direction)
    if code < 0x304 and opname == 'DrawTriTexture':
        pass
    return d

def case_sigs(rec):
    out = {}  # key: ('G'|'T', n) -> sig
    nG = nT = 0
    seen = set()
    for pi, p, a, v, st, since in replay(rec, KICKS_TRI):
        op = p['op']
        if op in ('DrawTriTexture',):
            kind = 'T'
        elif op in ('Flush', 'RenderEnd'):
            kind = 'F'
        elif op == 'DrawTriGouraud':
            kind = 'G'
        else:
            kind = op
        k = (kind, pi)
        if k in seen: continue
        seen.add(k)
        out[k] = sig(st, a, rec['code'], op)
    return out

def main(fn, codes=None, only=None):
    per = collections.defaultdict(list)
    for r in load(fn):
        if codes and r['code'] not in codes: continue
        per[r['code']].append(r)
    for code, recs in sorted(per.items()):
        # baseline: per kind-index, most common signature
        allsig = collections.defaultdict(collections.Counter)
        cs = {}
        for r in recs:
            s = case_sigs(r)
            cs[r['id']] = s
            for k, d in s.items():
                allsig[(k[0], sorted(s).index(k))][json.dumps(sorted(d.items()))] += 1
        base = {k: dict(json.loads(c.most_common(1)[0][0])) for k, c in allsig.items()}
        base = {k: {int(a): v for a, v in d.items()} for k, d in base.items()}
        print('=' * 20, hex(code), chip_label(code), len(recs), 'cases')
        for k in sorted(base):
            print('  baseline', k, ' '.join('%s=%08X' % (name(a), v) for a, v in sorted(base[k].items())))
        for r in recs:
            tagid = r['id'].split('/')[2]
            if only and not any(tagid.startswith(o) for o in only): continue
            s = cs[r['id']]
            diffs = []
            for k, d in sorted(s.items()):
                bk = (k[0], sorted(s).index(k))
                b = base.get(bk, {})
                dd = ['%s %X->%X' % (name(a), b.get(a, -1) & 0xFFFFFFFF, d.get(a, -1) & 0xFFFFFFFF)
                      for a in sorted(set(b) | set(d)) if b.get(a) != d.get(a)]
                if dd: diffs.append('%s%d: %s' % (k[0], bk[1], ', '.join(dd)))
            gi = [p['ret'] for p in r['phases'] if p['op'] in ('GetInt', 'GetFloat')]
            nk = len(s)
            if diffs or (gi and r['params'].get('value') not in gi):
                print('  %-22s get=%s kicks=%d | %s' % (tagid, gi, nk, ' || '.join(diffs)[:900]))

if __name__ == '__main__':
    fn = sys.argv[1]
    codes = [int(x, 16) for x in sys.argv[2].split(',')] if len(sys.argv) > 2 and sys.argv[2] else None
    only = sys.argv[3].split(',') if len(sys.argv) > 3 else None
    main(fn, codes, only)
