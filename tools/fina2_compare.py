#!/usr/bin/env python3
"""Lane FIN-A2: an original capture (decomp build/fork_refs/fina2/<job>/fa.tbl, tools/fina2_capture.py)
against the port's EM_RELOAD_TRACE of the same job, segment by segment.

Both sides are cut at the same events, found by the same predicates on each side's own rows:
  C1 control in the first loaded area (0x70003B8D clear, task +8 == 3, +0xB == 1, player +4 == 1),
     and L1 the last row before it whose rand() word is 1 (the load's reseed; segments start there);
  D  the death reaction (player +4 == 2, +5 == 1), K1 only;
  T  the title interactive again (title task +8 == 2, +9 == 2, the fade clear; the port: its title
     state 2 / 2, the fade clear);
  S  the card screen up (+8 == 5, D_00810040 +0 == 1, the fade clear);
  C2 control again (as C1, after S), and L2 as L1.
Within each segment the rows are compared tick by tick from the segment's event: health, the player's
+0 / +4 / +5, the position (0.01), the rand() word, the area bytes, the game task's +8 / +9 / +0xB (in
play), the fade, the pad word and the frame index's parity; the length of each segment (event to
event) is listed for both. The loaded progress blocks (block_<n>.bin against the trace's) are compared
byte for byte.

The placement frame (the row before each control) is printed for both sides: the player's +0 / +4 / +5.

Usage: python3 tools/fina2_compare.py <job> <port trace.jsonl>   (FINA_LANE=fina3 for lane FIN-A3's captures)
"""
import json, os, struct, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'extermination-decomp/tools')); __import__('pcsx2_session').fork_python()   # the fork's table reader (decomp settings)
from pcsx2dbg.tables import Table  # noqa: E402

job, trace = sys.argv[1], sys.argv[2]
d = ROOT / 'extermination-decomp/build/fork_refs' / os.environ.get('FINA_LANE', 'fina2') / job   # FINA_LANE=fina3: K2


def orig_rows():
    out = []
    for r in Table(d / 'fa.tbl').numpy():
        b = lambda k: r[k].tobytes()  # noqa: E731
        task, head, fade = b('task'), b('head'), b('fade')
        out.append(dict(c=struct.unpack('<I', b('counter'))[0], t8=task[0], t9=task[1], tb=task[3],
                        mc=b('mc'), fd=(struct.unpack_from('<h', fade, 0)[0], struct.unpack_from('<h', fade, 4)[0]),
                        pl=(head[0], head[4], head[5]), pos=struct.unpack('<3f', b('pos')),
                        hp=struct.unpack_from('<f', b('hp'), 0)[0], rand=struct.unpack('<I', b('rand'))[0],
                        s8d=b('spad')[1], area=tuple(b('area')[:3]), pad=struct.unpack_from('<H', b('pad'), 0)[0],
                        e80=struct.unpack_from('<H', b('e80'), 0)[0], title=None))
    return out


def port_rows():
    out, blocks = [], []
    for line in open(trace):
        j = json.loads(line)
        if 'block' in j:
            blocks.append(bytes.fromhex(j['block']))
            continue
        task = bytes.fromhex(j['task'])
        out.append(dict(c=j['e'], t8=task[0], t9=task[1], tb=task[3], mc=bytes.fromhex(j['mc']), fd=tuple(j['fd']),
                        pl=tuple(j.get('pl', (0, 0, 0))), pos=tuple(j['pos']), hp=j['hp'], rand=j['rand'], s8d=j['s8d'],
                        area=tuple(j['area']), pad=j['pad'], e80=j['e80'], title=(j['tm'], j['tsub'])))
    return out, blocks


def control(r):
    return r['s8d'] == 0 and r['t8'] == 3 and r['tb'] == 1 and r['pl'][1] == 1


def title(r):
    if r['title'] is not None:
        return r['title'] == (2, 2) and r['fd'][0] == 0
    return r['t8'] == 2 and r['t9'] == 2 and r['fd'][0] == 0


def screen(r):
    t8 = r['title'][0] if r['title'] is not None else r['t8']
    return t8 == 5 and r['mc'][0] == 1 and r['fd'][0] == 0


def death(r):
    return r['pl'][1] == 2 and r['pl'][2] == 1


def events(rows):
    ev, i = {}, 0
    def find(pred, start, name):
        for k in range(start, len(rows)):
            if pred(rows[k]):
                ev[name] = k
                return k
        return None
    i = find(control, 0, 'C1')
    if i is None:
        return ev
    # L1 / L2: the last row before a control whose rand() word is 1 (the load's reseed): the loaded
    # game's frames are compared from there (the port's disc answers at host speed, so a load is
    # shorter in frames; the reseed is the loaded game's clock)
    def last_seed(c):
        for k in range(c, max(c - 400, 0), -1):
            if rows[k]['rand'] == 1:
                return k
        return None
    j = find(death, i, 'D')
    j2 = find(lambda r: not control(r) and not death(r) and r['s8d'] != 0 or r['t8'] != 3, i, 'leave')
    start = j if j is not None else (j2 if j2 is not None else i)
    k = find(title, start, 'T')
    if k is None:   # the options' Load row: its card screen inside the game task
        k = find(lambda r: r['mc'][0] == 1 and r['fd'][0] == 0, start, 'S')
    else:
        k = find(screen, k, 'S')
    if k is not None:
        find(control, k, 'C2')
    if 'C1' in ev and last_seed(ev['C1']) is not None:
        ev['L1'] = last_seed(ev['C1'])
    if 'C2' in ev:
        # the second load does not reseed: the port run seeds rand() at the end of its placement frame
        # (the row before C2) with EM_RELOAD_SEED2 = the original's word at its row C2 - 1; since
        # FIN-A3's C02 fix both sides show the player's +0 / +4 = 0 there and 1 from C2 on
        ev['L2'] = ev['C2'] - 1
    return ev


FIELDS = ['hp', 'pl', 'pos', 'rand', 'area', 'game', 'fd', 'pad', 'par']


def differ(o, p, field):
    if field == 'hp':
        return abs(o['hp'] - p['hp']) > 1e-3
    if field == 'pos':
        return any(abs(a - b) > 0.01 for a, b in zip(o['pos'], p['pos']))
    if field == 'game':
        return o['t8'] == 3 and (o['t8'], o['t9'], o['tb']) != (p['t8'], p['t9'], p['tb'])
    if field == 'par':
        return (o['e80'] & 1) != (p['e80'] & 1)
    return o[field] != p[field]


def main():
    orig = orig_rows()
    port, pblocks = port_rows()
    eo, ep = events(orig), events(port)
    print(f'{job}: original {len(orig)} rows, port {len(port)} rows')
    print('  events (row): original', eo, ' port', ep)
    for c in ('C1', 'C2'):
        if c in eo and c in ep:
            print(f'  the placement frame before {c} (+0 / +4 / +5): original {orig[eo[c] - 1]["pl"]}  port {port[ep[c] - 1]["pl"]}')
    names = [n for n in ('L1', 'D', 'T', 'S', 'L2') if n in eo and n in ep]
    for a, b in zip(names, names[1:]):
        print(f'  {a}->{b}: original {eo[b] - eo[a]} ticks, port {ep[b] - ep[a]} ticks')
    for idx, n in enumerate(names):
        oa, pa = eo[n], ep[n]
        nxt = names[idx + 1] if idx + 1 < len(names) else None
        span = min(eo[nxt] - oa, ep[nxt] - pa) if nxt else min(len(orig) - oa, len(port) - pa)
        firsts, counts = {}, {f: 0 for f in FIELDS}
        for k in range(span):
            o, p = orig[oa + k], port[pa + k]
            for f in FIELDS:
                if differ(o, p, f):
                    counts[f] += 1
                    firsts.setdefault(f, (k, o, p))
        print(f'  segment {n} (+{span} ticks): ' + (', '.join(f'{f} {c}' for f, c in counts.items() if c) or 'equal'))
        if counts['rand']:
            best = max(range(-3, 4), key=lambda sh: sum(1 for k in range(max(0, -sh), span - max(0, sh))
                                                         if orig[oa + k]['rand'] == port[pa + k + sh]['rand']))
            eq = sum(1 for k in range(max(0, -best), span - max(0, best)) if orig[oa + k]['rand'] == port[pa + k + best]['rand'])
            print(f'    rand with the port shifted {best:+d} rows: {eq} of {span - abs(best)} equal')
        for f, (k, o, p) in firsts.items():
            show = lambda r: {'hp': round(r['hp'], 3), 'pl': r['pl'], 'pos': tuple(round(x, 3) for x in r['pos']),  # noqa: E731
                              'rand': hex(r['rand']), 'area': r['area'], 'game': (r['t8'], r['t9'], r['tb']), 'fd': r['fd'],
                              'pad': hex(r['pad']), 'par': r['e80'] & 1}[f]
            print(f'    first {f} at +{k}: original {show(o)}  port {show(p)}')
    oblocks = sorted(d.glob('block_*.bin'))
    for i, (ob, pb) in enumerate(zip(oblocks, pblocks)):
        o = ob.read_bytes()
        diff = [k for k in range(min(len(o), len(pb))) if o[k] != pb[k]]
        print(f'  block {i + 1}: {len(diff)} bytes differ' + (': ' + ', '.join(f'D_{0x810700 + k:08X} {o[k]:02x}/{pb[k]:02x}' for k in diff[:24]) if diff else ''))


if __name__ == '__main__':
    main()
