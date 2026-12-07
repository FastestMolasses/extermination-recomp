#!/usr/bin/env python3
"""Lane MISSILE: an original capture (decomp build/fork_refs/missile/<job>/, tools/missile_capture.py)
against the port playing the same job: EM_START_AT=x_missile_<base> (EM_START_AT_DIR build/finc/cards)
with the capture's pad script (EM_START_AT_PAD), headless, EM_RELOAD_TRACE (the capture's 'fa' fields per
engine frame), EM_ARSENAL_TRACE (the missile record per frame: em_aim_fire_runtime_missile_view) and
EM_START_AT_TRACE (the creature records the job names).

Both sides are aligned on their own control row after the load (find_compare.py's rule; the port's
row + SHIFT pairs with the original's) and compared tick by tick: the missile record (which record,
+4 state, +0x0D kind, +0x1F0 track byte, +0x20 trail, +0x28 timer, +0x34 blast damage, +0xB0..+0xB8
and +0x70..+0x78 as bit patterns), D_00810CB6, the missile counter D_00810CB0, the count of live
001E4CE0 nodes (the blast 0x8000006A), each named creature record's +4 / +5 / +6, HP halfword and
position (0.01), the player's health and rand(). --capture-rands D feeds the capture's rand() words
to the port (a test aid: the load's frame count parts the streams; comparison only), as find_compare.

Usage (port root, native arm64 macOS; the decomp's venv for the table reader):
  ../extermination-decomp/.venv/bin/python tools/missile_compare.py <job> [--no-run] [--shift N] [--capture-rands D]
"""
import json, os, struct, subprocess, sys, time
from pathlib import Path
PORT = Path(__file__).resolve().parents[1]
ROOT = PORT.parent
sys.path.insert(0, str(ROOT / 'extermination-decomp/tools')); __import__('pcsx2_session').fork_python()   # the fork's table reader (decomp settings)
from pcsx2dbg.tables import Table  # noqa: E402
sys.path.insert(0, str(PORT / 'tools'))
import missile_capture as mc  # noqa: E402

args = [a for a in sys.argv[1:] if not a.startswith('--') and not a.lstrip('-').isdigit()]
job = args[0]
spec = mc.JOBS[job]
SHIFT = int(sys.argv[sys.argv.index('--shift') + 1]) if '--shift' in sys.argv else 1
# the creature rows (EM_START_AT_TRACE, written at the script step) joined on the engine counter + RSHIFT
# (0 here: the m_g50 creature [15] then equals the original row for row; find_compare's default is 1)
RSHIFT = int(sys.argv[sys.argv.index('--rshift') + 1]) if '--rshift' in sys.argv else 0
cap = mc.OUT / job
work = PORT / 'build/missile_compare' / job
CREATURES = spec.get('creatures', (15,))
KINDS = spec.get('kinds', '1383c0,147390')
MISSILE, BLAST = 0x0018B3E0, 0x001E4CE0


def run_port():
    work.mkdir(parents=True, exist_ok=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith('EM_')}
    env.update(EM_HEADLESS='1', EM_UNCAPPED='1', EM_MUTE='1', EM_NO_RENDER='1',
               EM_START_AT=f"x_missile_{spec['base']}", EM_START_AT_DIR=str(PORT / 'build/finc/cards'),
               EM_START_AT_PAD=str(cap / 'pad.ema'), EM_RELOAD_TRACE=str(work / 'reload.jsonl'),
               EM_ARSENAL_TRACE=str(work / 'arsenal.jsonl'), EM_START_AT_TRACE=str(work / 'trace.jsonl'),
               EM_START_AT_TRACE_KINDS=KINDS)
    if '--capture-rands' in sys.argv:
        d = int(sys.argv[sys.argv.index('--capture-rands') + 1])
        o = orig_rows()
        co = control(o)
        (work / 'capture.rands').write_text(''.join(f'{k + d} {o[co + k]["rand"]:08x}\n'
                                                    for k in range(len(o) - co) if k + d >= 0))
        env['EM_START_AT_RANDS'] = str(work / 'capture.rands')
    log = work / 'run.log'
    t0 = time.time()
    with open(log, 'w') as lf:
        p = subprocess.Popen([str(PORT / 'build/extermination')], cwd=PORT, env=env, stdout=lf, stderr=subprocess.STDOUT)
        try:
            while p.poll() is None:
                time.sleep(0.5)
                text = log.read_text(errors='replace')
                if 'EM_START_AT_PAD: the script ended' in text or 'fault' in text.lower() or time.time() - t0 > 600:
                    time.sleep(1.0)
                    break
        finally:
            if p.poll() is None:
                p.terminate()
                p.wait(10)
    faults = [ln for ln in log.read_text(errors='replace').splitlines() if 'fault' in ln.lower()]
    print(f'port run {time.time() - t0:.0f}s, fault lines {len(faults)}', *faults[:3], sep='\n  ')


def u32(b, o):
    return struct.unpack_from('<I', b, o)[0]


def orig_rows():
    fa = Table(cap / 'fa.tbl').numpy()
    ms = Table(cap / 'ms.tbl').numpy()
    out = []
    for r, q in zip(fa, ms):
        b = lambda k: r[k].tobytes()  # noqa: E731
        task, head = b('task'), b('head')
        heads = [q[f'h{i}'].tobytes() for i in range(256)]
        live = [i for i in range(256) if heads[i][0] and u32(heads[i], 0x10) == MISSILE]
        m = None
        if live:
            i = live[0]
            full = q[f'r{i}'].tobytes() if f'r{i}' in q.dtype.names else None
            m = dict(address=mc.POOL + i * mc.REC, state=heads[i][4], kind=heads[i][0xD])
            if full:
                m.update(track=full[0x1F0], timer=struct.unpack_from('<H', full, 0x28)[0],
                         blast=struct.unpack_from('<H', full, 0x34)[0], trail=u32(full, 0x20),
                         pos=' '.join(f'{u32(full, 0xB0 + 4 * k):08x}' for k in range(3)),
                         vel=' '.join(f'{u32(full, 0x70 + 4 * k):08x}' for k in range(3)))
        ca = q['ca4'].tobytes()
        recs = {}
        for i in CREATURES:
            full = q[f'r{i}'].tobytes()
            recs[i] = dict(st=(full[4], full[5], full[6]), hp=struct.unpack_from('<h', full, 0x34)[0],
                           pos=struct.unpack_from('<3f', full, 0xB0), alloc=full[0])
        out.append(dict(c=u32(b('counter'), 0), t8=task[0], tb=task[3], pl=(head[0], head[4], head[5]),
                        hp=struct.unpack_from('<f', b('hp'), 0)[0], rand=u32(b('rand'), 0), s8d=b('spad')[1],
                        m=m, cb6=ca[0x12], cb0=struct.unpack_from('<h', ca, 0xC)[0],
                        blasts=sum(1 for h in heads if h[0] and u32(h, 0x10) == BLAST), recs=recs))
    return out


def port_rows():
    ars, recs = {}, {}
    for line in open(work / 'arsenal.jsonl'):
        try:
            j = json.loads(line)
        except ValueError:
            continue
        ars[j['e']] = j
    if (work / 'trace.jsonl').exists():
        for line in open(work / 'trace.jsonl'):
            try:
                j = json.loads(line)
            except ValueError:
                continue
            recs[j['c']] = {n[0]: dict(st=(n[2], n[3], n[4]), hp=n[8], pos=tuple(n[5:8])) for n in j['n']}
    out = []
    for line in open(work / 'reload.jsonl'):
        j = json.loads(line)
        if 'block' in j:
            continue
        task = bytes.fromhex(j['task'])
        a = ars.get(j['e'])
        m = None
        if a and a.get('m'):
            v = a['m']
            m = dict(address=v[0], state=v[1], kind=v[2], track=v[3], timer=v[4], blast=v[5], trail=v[6],
                     pos=v[7], vel=v[8])
        out.append(dict(c=j['e'], t8=task[0], tb=task[3], pl=tuple(j.get('pl', (0, 0, 0))), hp=j['hp'],
                        rand=j['rand'], s8d=j['s8d'], m=m, cb6=a['cb6'] if a else None,
                        cb0=a['ammo'][4] if a else None, blasts=a['blasts'] if a else None,
                        recs=recs.get(j['e'] + RSHIFT)))
    return out


def control(rows):
    for k, r in enumerate(rows):
        if r['s8d'] == 0 and r['t8'] == 3 and r['tb'] == 1 and r['pl'][1] == 1:
            return k
    return None


def main():
    if '--no-run' not in sys.argv:
        run_port()
    orig, port = orig_rows(), port_rows()
    co, cp = control(orig), control(port)
    print(f'{job}: original {len(orig)} rows (control at {co}), port {len(port)} rows (control at {cp}, '
          f'compared from +{SHIFT})')
    cp += SHIFT
    span = min(len(orig) - co, len(port) - cp)
    fields = ['missile', 'cb6', 'cb0', 'blasts', 'hp', 'rand'] + [f'r{i}' for i in CREATURES]
    counts, firsts, ticks_m = {f: 0 for f in fields}, {}, 0
    for k in range(span):
        o, p = orig[co + k], port[cp + k]
        for f in fields:
            if f == 'missile':
                om, pm = o['m'], p['m']
                if om or pm:
                    ticks_m += 1
                if om and pm:
                    d = any(om[x] != pm[x] for x in om)
                else:
                    d = bool(om) != bool(pm)
                ov, pv = om, pm
            elif f[0] == 'r' and f[1:].isdigit():
                i = int(f[1:])
                ov, pv = o['recs'][i], (p['recs'] or {}).get(i)
                d = pv is not None and (ov['st'] != pv['st'] or ov['hp'] != pv['hp'] or
                                        any(abs(a - b) > 0.01 for a, b in zip(ov['pos'], pv['pos'])))
            elif f == 'hp':
                ov, pv = o['hp'], p['hp']
                d = abs(ov - pv) > 1e-3
            else:
                ov, pv = o[f], p[f]
                d = ov != pv
            if d:
                counts[f] += 1
                firsts.setdefault(f, (k, ov, pv))
    print(f'  {span} ticks from control ({ticks_m} with a missile on either side): ' +
          (', '.join(f'{f} {c}' for f, c in counts.items() if c) or 'all equal'))
    for f, (k, o, p) in sorted(firsts.items(), key=lambda x: x[1][0]):
        print(f'  first {f} at +{k}:\n    original {o}\n    port     {p}')

    def events(rows, start):
        ev, last = [], None
        for k in range(start, start + span):
            m = rows[k]['m']
            s = (m['address'], m['state']) if m else None, rows[k]['cb6'], rows[k]['blasts']
            if s != last:
                ev.append((k - start, s))
                last = s
        return ev
    print('  missile (record, state) / D_00810CB6 / blasts: original', events(orig, co)[:14])
    print('                                                 port    ', events(port, cp)[:14])


if __name__ == '__main__':
    main()
