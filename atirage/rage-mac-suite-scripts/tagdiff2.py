#!/usr/bin/env python3
"""Tag -> register diff for macrun suite results (tags or combos groups).

For every case, the register state is replayed and snapshotted at every triangle/line kick
(0x120 DST_BRES_LNTH, 0x700 ONE_OVER_AREA_UC) and every 2D blit kick. Snapshots are grouped by
phase (DrawTriGouraud, DrawTriTexture, Flush, RenderEnd...). The per-chip baseline is the most
common value of each register at each (phase index, kick index) position. A case is printed with
the registers that differ from the baseline, collapsed per phase.

  tagdiff2.py tags.jsonl.gz [codes] [id-prefixes] [--regs 1FC,14C] [--all]
    codes        comma-separated chip codes in hex (e.g. 206,406); empty = all
    id-prefixes  comma-separated case-id suffix prefixes (e.g. int27,float1003)
    --regs       only report these registers
    --all        also print cases that match the baseline
"""
import sys, os, collections, argparse
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from m64 import load, name, chip_label

KICKS = {0x120, 0x700, 0x118, 0x2EC, 0x11C, 0x114}
SKIP_PHASES = {'TtRegister', 'DrawPrivateNew', 'TextureNew'}
# registers whose per-trapezoid values carry no state information
DIR_MASK = {0x130: ~0x6001}


def snapshots(rec):
    """[(phase_key, op, [snapshot dict per kick])] for every phase, state carried across phases.
    phase_key is the n-th occurrence of that op (Set*/Get* calls get their own count), so cases with
    different numbers of setup calls still line up draw for draw."""
    st = {}
    out = []
    seen = collections.Counter()
    for p in rec['phases']:
        seen[p['op']] += 1
        pi = seen[p['op']] - 1
        snaps = []
        for a, v, h in p['writes']:
            st[a] = v & 0xFFFFFFFF
            if a in KICKS:
                s = dict(st)
                for r, m in DIR_MASK.items():
                    if r in s: s[r] &= m & 0xFFFFFFFF
                snaps.append(s)
        out.append((pi, p['op'], snaps))
    return out


def baseline(recs):
    pos = collections.defaultdict(lambda: collections.defaultdict(collections.Counter))
    npos = collections.Counter()
    nk = collections.defaultdict(collections.Counter)
    for r in recs:
        for pi, op, snaps in snapshots(r):
            nk[(pi, op)][len(snaps)] += 1
            for ki, s in enumerate(snaps):
                npos[(pi, op, ki)] += 1
                for a, v in s.items():
                    pos[(pi, op, ki)][a][v] += 1
    base = {}
    for k, regs in pos.items():
        b = {}
        for a, c in regs.items():
            v, n = c.most_common(1)[0]
            if n >= npos[k] - sum(c.values()):      # a register never written counts as its own value
                b[a] = v
        base[k] = b
    kicks = {k: c.most_common(1)[0][0] for k, c in nk.items()}
    return base, kicks


def diff_case(r, base, kicks, regs=None):
    parts = []
    for pi, op, snaps in snapshots(r):
        if op in SKIP_PHASES: continue
        ch = collections.OrderedDict()
        for ki, s in enumerate(snaps):
            b = base.get((pi, op, ki))
            if b is None: continue
            for a in sorted(set(s) | set(b)):
                if regs and a not in regs: continue
                if s.get(a) != b.get(a):
                    ch.setdefault(a, set()).add((b.get(a), s.get(a)))
        nb = kicks.get((pi, op), 0)
        txt = []
        if len(snaps) != nb: txt.append('kicks %d->%d' % (nb, len(snaps)))
        for a, s in ch.items():
            txt.append('%s %s' % (name(a), ','.join('%s->%s' % ('-' if x is None else '%X' % x, '-' if y is None else '%X' % y)
                                                    for x, y in sorted(s, key=lambda t: (t[0] or 0, t[1] or 0)))))
        if txt: parts.append('%d:%s[%s]' % (pi, op, '; '.join(txt)))
    return parts


def fmtget(g):
    if isinstance(g, float): return '%g' % g
    return '%x' % g if isinstance(g, int) else str(g)


def effect(r, base, kicks, regs=None):
    """Phase-independent summary: distinct register changes, and kick-count changes per phase op."""
    ch = collections.OrderedDict(); kk = []
    for pi, op, snaps in snapshots(r):
        if op in SKIP_PHASES: continue
        nb = kicks.get((pi, op), 0)
        if len(snaps) != nb: kk.append('%s kicks %d->%d' % (op, nb, len(snaps)))
        for ki, s in enumerate(snaps):
            b = base.get((pi, op, ki))
            if b is None: continue
            for a in sorted(set(s) | set(b)):
                if regs and a not in regs: continue
                if s.get(a) != b.get(a): ch.setdefault(a, set()).add((b.get(a), s.get(a)))
    f = lambda x: '-' if x is None else '%X' % x
    out = kk + ['%s %s' % (name(a), ','.join('%s->%s' % (f(x), f(y)) for x, y in sorted(v, key=lambda t: (t[0] or 0, t[1] or 0))))
                for a, v in ch.items()]
    return '; '.join(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('file'); ap.add_argument('codes', nargs='?', default='')
    ap.add_argument('only', nargs='?', default='')
    ap.add_argument('--regs', default=''); ap.add_argument('--all', action='store_true')
    ap.add_argument('--group', action='store_true', help='one line per tag and distinct effect, listing the values')
    a = ap.parse_args()
    codes = {int(x, 16) for x in a.codes.split(',') if x}
    only = [x for x in a.only.split(',') if x]
    regs = {int(x, 16) for x in a.regs.split(',') if x} or None
    per = collections.defaultdict(list)
    for r in load(a.file):
        if codes and r['code'] not in codes: continue
        per[r['code']].append(r)
    for code, recs in sorted(per.items()):
        base, kicks = baseline(recs)
        print('=' * 20, hex(code), chip_label(code), len(recs), 'cases')
        ops = [(pi, op, kicks[(pi, op)]) for (pi, op) in sorted(kicks, key=lambda k: (k[1], k[0]))]
        print('  phases (occurrence:op:kicks):', ' '.join('%d:%s:%d' % o for o in ops if o[2]))
        if a.group:
            groups = collections.OrderedDict()
            for r in recs:
                tid = r['id'].split('/', 2)[2]
                if only and not any(tid.startswith(o) for o in only): continue
                tag, _, val = tid.partition('=')
                eff = effect(r, base, kicks, regs)
                gets = [p['ret'] for p in r['phases'] if p['op'] in ('GetInt', 'GetFloat')]
                g = groups.setdefault(tag, collections.OrderedDict()).setdefault(eff, [])
                g.append(val + ('' if not gets or str(gets[0]) == val or gets[0] == val else '(get %s)' % fmtget(gets[0])))
            for tag, effs in groups.items():
                for eff, vals in effs.items():
                    if eff or a.all:
                        print('  %-9s %-28s %s' % (tag, ','.join(vals), eff or '(no change)'))
            continue
        for r in recs:
            tid = r['id'].split('/', 2)[2]
            if only and not any(tid.startswith(o) for o in only): continue
            parts = diff_case(r, base, kicks, regs)
            gets = [p['ret'] for p in r['phases'] if p['op'] in ('GetInt', 'GetFloat')]
            if parts or a.all:
                g = ' get=%s' % gets if gets else ''
                print('  %-20s%s | %s' % (tid, g, ' || '.join(parts)))


if __name__ == '__main__':
    main()
