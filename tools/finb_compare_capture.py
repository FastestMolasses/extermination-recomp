#!/usr/bin/env python3
"""FIN-B: compare an original constructed capture (decomp build/fork_refs/finb/<name>/t.tbl) with a port
trace (EM_START_AT_TRACE jsonl), aligned on an event (first row matching a predicate), tick by tick:
health, infection, height (and x/z drift), for N ticks after the event. Also lists the PC-table hits."""
import json, struct, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'extermination-decomp/tools')); __import__('pcsx2_session').fork_python()   # the fork's table reader (decomp settings)
from pcsx2dbg.tables import Table
name, port_trace, event, n = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
d = ROOT / 'extermination-decomp/build/fork_refs/finb' / name
t = Table(d / 't.tbl').numpy()
def u(r, k, fmt): return struct.unpack(fmt, r[k].tobytes())
orig = []
for r in t:
    v = u(r, 'vit', '<6f')
    h = r['head'].tobytes()
    orig.append(dict(c=u(r, 'counter', '<I')[0], hp=v[0], inf=v[2], latch=r['vit'].tobytes()[0x14], pos=u(r, 'pos', '<3f'),
                     st=(h[4], h[5], h[6]), c2fc=u(r, 'c2fc', '<hhhh')[0], tb=r['task0'].tobytes()[0xB]))
port = [json.loads(l) for l in open(port_trace)]
pred = {'latch': lambda r: r['inf'] >= 100.0, 'hp0': lambda r: r['hp'] <= 0.0,
        'up': lambda r: r['pos'][1] > 200.0, 'down': lambda r: r['pos'][1] < -200.0}[event]
oi = next(i for i, r in enumerate(orig) if pred(r)); pi = next(i for i, r in enumerate(port) if pred(r))
print(f'{name}: original event row {oi} (counter {orig[oi]["c"]}), port row {pi} (t {port[pi]["t"]}); {len(orig)} / {len(port)} rows')
diffs = 0; first = None; changes = []
for k in range(-3, n):
    if oi + k >= len(orig) or pi + k >= len(port): print(f'  ran out at +{k}'); break
    o, p = orig[oi + k], port[pi + k]
    same = abs(o['hp'] - p['hp']) < 1e-3 and abs(o['inf'] - p['inf']) < 1e-3 and abs(o['pos'][1] - p['pos'][1]) < 0.01
    if o['tb'] == 1 or k < 0:
        if not same:
            diffs += 1
            if first is None: first = (k, o, p)
    if k >= 0 and (k == 0 or (orig[oi+k-1]['hp'], orig[oi+k-1]['st'], orig[oi+k-1]['tb']) != (o['hp'], o['st'], o['tb'])):
        changes.append((k, round(o['hp'], 2), round(p['hp'], 2), o['st'], o['tb'], p['tb'], round(o['pos'][1], 2), round(p['pos'][1], 2)))
print(f'  rows with health/infection/height differing (play frames): {diffs}')
if first:
    k, o, p = first
    print(f'  first at +{k}: original hp {o["hp"]:.3f} inf {o["inf"]:.2f} y {o["pos"][1]:.3f} st {o["st"]} tb {o["tb"]}; '
          f'port hp {p["hp"]:.3f} inf {p["inf"]:.2f} y {p["pos"][1]:.3f} tb {p["tb"]}')
print('  changes (+k, hp orig, hp port, orig +4/+5/+6, orig tb, port tb, y orig, y port):')
for c in changes[:40]: print('   ', c)
for f in sorted(d.glob('p*.tbl')):
    try:
        rows = Table(f).numpy()
    except Exception as e:
        continue
    if len(rows):
        cs = [struct.unpack('<I', r['counter'].tobytes())[0] - orig[oi]['c'] for r in rows]
        print(f'  {f.stem}: {len(rows)} hits, ticks from the event {cs[:12]}')
