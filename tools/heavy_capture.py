#!/usr/bin/env python3
"""Lane HEAVY: ORIGINAL captures BRANCHED from a guided take (docs/FINISH_LINE.md section 30; K22, K23).

Some states sit behind a long continuous play no card start reproduces (a LOAD GAME of card g78 has no
second form on the deck; the Gatling seat is reached only by the tower, the zip line and the mount). The
guided run reached them: each kept take (decomp build/guided_play/<take>/) starts from an exact fork state
and its input log replays exactly (record_guided_run verify). So a job here:

  1. starts the fork from the take's start state with the take's card (record_guided_run.GuidedSession,
     'replay' mode: hidden, the run lock build/.pcsx2.lock), checks the start machine against start.json;
  2. replays the take's own input log up to the job's vsync `at` (input_timeline, as game_census.py);
  3. from there plays the job's `steps` (appended to the same timeline, one entry per step) (pad only: no memory is written, played, not constructed),
     logging the job's records (+0 / +4 / +5 / +6, HP) and the player's action byte;
  4. keeps the session's input log, rows and movie tables (record_original_play's layout, so take.rec is
     written by its write_rec) and the 'fa' / 'cr' tables (find_capture's, the job's records), and
     trace.json: the run as a beat in capture_from_take's layout (rows, inputs at f = tick - 2).

The port then plays the same thing: tools/guided_chain.py <chain> --until <take> --branch <job> plays the
chain's takes from its card and, for the job's take, this capture's beat (its pad: the take's to `at`, the
job's after), and compares every row (position, heading, area, rand(); the port's own rand() after `at`).
tools/heavy_capture.py --compare <job> then compares the job's records per row with the port's trace
(EM_START_AT_TRACE kinds; the port's script frame minus the take's chain start = the take's row).

Steps (one tuple each): ('hold', buttons, lx, ly, n) n ticks; ('idle', n); ('until', n, test) neutral until
test(s) or n ticks; ('fn', name, n[, kwargs]): a closed-loop policy of Player for n ticks ('aimfire').

Output decomp build/fork_refs/heavy/<job>/ (kept forever; disc-derived: never committed).
Usage (port root, native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv):
  ../extermination-decomp/.venv/bin/python tools/heavy_capture.py <job>
  ../extermination-decomp/.venv/bin/python tools/heavy_capture.py --list
  ../extermination-decomp/.venv/bin/python tools/heavy_capture.py --compare <job>   (after guided_chain --branch)
"""
import json, math, os, shutil, struct, sys, time
from pathlib import Path
PORT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PORT / 'tools'))
import fina2_capture as fa2  # noqa: E402
import find_capture as fc  # noqa: E402
rgr, rop = fa2.rgr, fa2.rop
DECOMP = fa2.DECOMP
GP = __import__('reference_root').tree('guided_play')
OUT = DECOMP / 'build/fork_refs/heavy'
POOL, REC = fc.POOL, fc.REC
P = 0x8102B0
SQUARE, CROSS = 0x8000, 0x4000
PAD_LAG = 2

JOBS = {
    # K22: Origin's second form 00151590 [118] (2000 HP) from g77's end (take g78's start: the player on the deck
    # at (84.5, 35, 221) after the phase-2 scene). The guided take walked back to the Gatling seat (y >= 75, the
    # form's st+0x58 = 1); here he stands on the deck (y 35), so when the form turns at its z bound 80 (about 140
    # away) its turn 00151E50 ends in state 2 (00152040)
    'h_g78_deck': dict(take='g78_area21_phase2', at=0, records=(118,), span=(0x1F0, 0x80), kinds='151590',
                       steps=[('idle', 6000)]),
    # K23 / L08: the Gatling [60] (0x8297C0) from the seat (take g77: mounted at 4356, the gun ready ~61 ticks
    # later): SQUARE held until the heat +0x22C passes 900 (+1 a tick held, -0.5 released): the overheat (+5 2,
    # 0x829F10 once, 0x829F40 each cool-down tick, +0x22C 1800 down to 0); then neutral
    # (held at the creature [8], 0014EC00: the stream of hits knocks it under before a leap's top, so no blob spray
    # throws the player off the seat; a fire held without aim was thrown at +782, heat ~780)
    'h_g77_overheat': dict(take='g77_area21_phase1', at=4450, records=(60, 8), span=(0x1F0, 0x60),
                           kinds='8297c0,14ec00', gun=60, target=8,
                           steps=[('fn', 'aimfire', 1000, dict(fire='always')), ('idle', 2200)]),
    # lane FIN-CAPS round 13, K23 (constructed): h_g77_overheat's play (the same branch and aim, so the same ticks up to the
    # first knock-under's end) with the mailbox write of `sinkend` (Player.sinkend) armed: the sink then ends in
    # 001504D0 (+5 1) instead of the rise. The port side: tools/guided_chain.py g20 --until g77 --branch <job> with the
    # FINB_POKES build (tools/finb_poke.patch's prh_ field; the write keyed on the chain frame, t<n>)
    'h_g77_sinkshot': dict(take='g77_area21_phase1', at=4450, records=(60, 8), span=(0x1F0, 0x60),
                           kinds='8297c0,14ec00', gun=60, target=8,
                           steps=[('arm', 'sinkend', dict(rec=8, value=0x8032)),
                                  ('fn', 'aimfire', 1000, dict(fire='always')), ('idle', 1200)]),
    # lane FIN-CAPS round 17, K7 00222580 (constructed): take g39 (the AREA14 face climb) replayed to vsync 600, where the
    # player climbs the 0x33 face (+4 1 +5 0xE, 00168050), then the stick released; once he is in 0xE a pending hit
    # (+0x224 = 5) is written: 00168050's 00181180(self, 0) sees it and enters +4 2 +5 5 (00222580). The port side:
    # tools/guided_chain.py g39 --until g39 --branch h_k7_g39_facehit with the FINB_POKES build
    'h_k7_g39_facehit': dict(take='g39_area14_face', at=600, records=(), kinds='0',
                             steps=[('arm', 'pendhit', dict(p5=0x0E, value=5.0, wait=20)), ('idle', 900)]),
}


def records_live(s, kinds):
    raw = s.read(POOL, 0x100 * REC)
    return [(j, hex(struct.unpack_from('<I', raw, j * REC + 0x10)[0]), raw[j * REC:j * REC + 8].hex())
            for j in range(0x100) if raw[j * REC] and struct.unpack_from('<I', raw, j * REC + 0x10)[0] in kinds]


class Player:
    """The job's steps, one pad row per tick; logs the records' and the player's state changes."""

    def __init__(self, spec):
        self.spec, self.i, self.n, self.events, self.last = spec, 0, 0, [], {}

    def log(self, s, k):
        h = s.read(P, 8)
        a = s.read(P + 0x1F0, 4)[0]
        hp = struct.unpack('<f', s.read(0x00810858, 4))[0]
        key = (h[4], h[5], a, round(hp))
        if self.last.get('p') != key:
            self.last['p'] = key
            self.events.append((k, 'p', h[4], h[5], hex(a), round(hp, 1)))
            print(f'  tick {k}: player +4 {h[4]} +5 {h[5]} action {a:#x} health {hp:.1f}', flush=True)
        for i in self.spec['records']:
            b = s.read(POOL + i * REC, 0x38)
            key = (b[0], b[4], b[5], b[6])
            if self.last.get(i) != key:
                self.last[i] = key
                hpi = struct.unpack_from('<h', b, 0x34)[0]
                self.events.append((k, i, b[0], b[4], b[5], b[6], hpi))
                print(f'  tick {k}: [{i}] +0 {b[0]} +4 {b[4]} +5 {b[5]} +6 {b[6]} HP {hpi}', flush=True)

    def row(self, s, k):
        self.log(s, k)
        self.pending = []
        arm = getattr(self, 'armed', None)
        if arm is not None and getattr(self, arm[0])(s, k, **arm[1]):
            self.armed = None
        steps = self.spec['steps']
        while self.i < len(steps):
            st = steps[self.i]
            if st[0] == 'arm':   # lane FIN-CAPS round 13: ('arm', test, kwargs): from here on, before each tick, the test
                self.armed = (st[1], st[2])   # method may queue writes (self.pending); it returns True once done
                self.i += 1
                continue
            if st[0] in ('hold', 'idle'):
                if self.n >= st[-1]:
                    self.i, self.n = self.i + 1, 0
                    continue
                self.n += 1
                return st[1:4] if st[0] == 'hold' else (0, 0x7F, 0x7F)
            if st[0] == 'until':
                if self.n >= st[1] or st[2](s):
                    self.i, self.n = self.i + 1, 0
                    continue
                self.n += 1
                return (0, 0x7F, 0x7F)
            if st[0] == 'fn':
                if self.n >= st[2]:
                    self.i, self.n = self.i + 1, 0
                    continue
                self.n += 1
                return getattr(self, st[1])(s, k, **(st[3] if len(st) > 3 else {}))
            raise ValueError(st)
        return (0, 0x7F, 0x7F)

    def sinkend(self, s, k, rec=8, value=0x8032):
        """K23 (constructed, FINISH_LINE section 69): the first form's knock-under ends in 00150260's state 1 on the tick
        its clip-end flag (+0x1F0 word & 0x1000) comes with its origin y (+0xB4) at -130 or lower; 001513B0 (the tally)
        clears the mailbox +0x36 after it every tick, so a hit's bit 0x8000 decides that tick only if it was stored after
        the creature's previous tick. Here, between two ticks, when the record still sinks (+4 2 +5 0 +6 1) with the
        flag set and y <= -130 (the next tick is the end), the mailbox is written as a hit with bit 0x8000 leaves it
        (001B41F0's flagged branch: p5 | p6 * 5 | 0x8000; 0x8032 is the Gatling's (0, 10) on such a hull part)."""
        a = POOL + rec * REC
        h = s.read(a, 8)
        flag = struct.unpack('<I', s.read(a + 0x1F0, 4))[0]
        y = struct.unpack('<f', s.read(a + 0xB4, 4))[0]
        if h[0] and h[4] == 2 and h[5] == 0 and h[6] == 1 and flag & 0x1000 and y <= -130.0:
            self.pending.append((a + 0x36, '<H', value, f'prh_{rec:x}_36'))
            self.events.append((k, 'write', rec, hex(value), round(y, 2)))
            print(f'  tick {k}: [{rec}] sink end next tick (y {y:.2f}): mailbox +0x36 = {value:#x}', flush=True)
            return True
        return False

    def pendhit(self, s, k, p5=0x0E, value=5.0, wait=0):
        """K7 (constructed, lane FIN-CAPS round 17): once the player has been in +4 1 +5 `p5` for `wait` ticks, his
        pending health damage +0x224 is written `value` (a hit the next damage stage takes), before the tick."""
        h = s.read(P, 8)
        if h[4] == 1 and h[5] == p5:
            self.pend_n = getattr(self, 'pend_n', 0) + 1
            if self.pend_n > wait:
                self.pending.append((P + 0x224, '<f', value, 'pend_hp'))
                self.events.append((k, 'write', 'pend_hp', value))
                print(f'  tick {k}: player +4 1 +5 {p5:#x}: pending hit +0x224 = {value}', flush=True)
                return True
        if k % 50 == 0:
            print(f'  tick {k}: player +4 {h[4]} +5 {h[5]:#x} +6 {h[6]}', flush=True)
        return False

    def aimfire(self, s, k, fire='always', aim_dy=0.0, lead=1.0, tol=0.03):
        """The Gatling's aim at the job's `target` record (scouts.g79_track's rule, decomp tools/guided_run: yaw =
        bearing - pi, pitch from the rounds' source (40, 77, 205), the target led by its velocity over the rounds'
        flight at 7 a tick; the sticks bang-bang: lx 0x00 raises the yaw, ly 0xFF raises the barrel, released once
        the error is within the coast); SQUARE held (fire 'always') or only on target ('aimed')."""
        gun = POOL + self.spec['gun'] * REC
        b = s.read(gun + 0x70, 0x1C0)
        yaw = struct.unpack_from('<f', b, 0xC4 - 0x70)[0]
        pitch = math.asin(max(-1.0, min(1.0, struct.unpack_from('<f', b, 0x74 - 0x70)[0])))
        t = POOL + self.spec['target'] * REC
        x, y, z = struct.unpack('<3f', s.read(t + 0xB0, 12))
        prev = getattr(self, 'tprev', None)
        v = tuple(a - c for a, c in zip((x, y, z), prev)) if prev else (0.0, 0.0, 0.0)
        self.tprev = (x, y, z)
        src = (40.0, 77.0, 205.0)
        q = (x, y + aim_dy, z)
        for _ in range(3):
            tt = math.dist(q, src) / 7.0
            q = (x + lead * v[0] * tt, y + aim_dy + lead * v[1] * tt, z + lead * v[2] * tt)
        wy = (math.atan2(q[0] - src[0], q[2] - src[2]) - math.pi + math.pi) % (2 * math.pi) - math.pi
        wp = math.atan2(q[1] - src[1], math.hypot(q[0] - src[0], q[2] - src[2])) if y > 10 else 0.0
        ey = (wy - yaw + math.pi) % (2 * math.pi) - math.pi
        ep = wp - pitch
        g = getattr(self, 'gprev', None)
        vy = ((yaw - g[0] + math.pi) % (2 * math.pi) - math.pi) if g else 0.0
        vp = (pitch - g[1]) if g else 0.0
        self.gprev = (yaw, pitch)

        def bang(err, vel, dz=0.003):
            if abs(err) <= dz or (err * vel > 0 and abs(err) <= 2.6 * abs(vel) + dz):
                return 0
            return 1 if err > 0 else -1
        sy, sp = bang(ey, vy), bang(ep, vp)
        lx = 0x7F if sy == 0 else (0x00 if sy > 0 else 0xFF)
        ly = 0x7F if sp == 0 else (0xFF if sp > 0 else 0x00)
        on = fire == 'always' or (fire == 'aimed' and abs(ey) < tol and abs(ep) < tol)
        if k % 60 == 0:
            heat = struct.unpack_from('<f', b, 0x22C - 0x70)[0]
            print(f'  tick {k}: heat {heat:.1f} target ({x:.0f}, {y:.0f}, {z:.0f}) err {ey:.2f} / {ep:.2f}', flush=True)
        return (SQUARE if on else 0, lx, ly)


def beat(out: Path, take: str):
    """take.rec (record_original_play.write_rec) and trace.json (capture_from_take's beat rows and inputs)."""
    import capture_from_take as cft
    rop.write_rec(out, '')
    rec = [r for r in cft.rec_rows(out / 'take.rec') if r['mv'] == '0']
    tbl = cft.table(out / 'rows.tbl')
    assert len(tbl) == len(rec), (len(tbl), len(rec))
    rows, inputs, sent = [], [], None
    for k, (r, t) in enumerate(zip(rec, tbl)):
        rows.append({'f': k, 'counter': int(r['counter']), 'pos': [float(r['x']), float(r['y']), float(r['z'])],
                     'yaw': float(r['yaw']), 'area4': t['area'].hex(), 'ph': r['ph'], 'rand': r['rand'],
                     'clock': int(r['clock'])})
        pad = (int(r['btn'], 16), int(r['lx']), int(r['ly']))
        if pad != sent:
            inputs.append({'f': max(k - PAD_LAG, 0), 'k': k, 'buttons': pad[0], 'lx': pad[1], 'ly': pad[2]})
            sent = pad
    src = json.loads((GP / take / 'start.json').read_text())
    trace = {'what': f'lane HEAVY branch of guided take {take} (tools/heavy_capture.py)', 'source': 'heavy',
             'emulator': 'fork', 'source_state': src['state_abs'], 'first_counter': rows[0]['counter'],
             'last_counter': rows[-1]['counter'], 'frames': len(rows) - 1, 'inputs': inputs, 'teleports': [],
             'rows': rows}
    (out / 'trace.json').write_text(json.dumps(trace) + '\n')
    return rows


def run(job):
    spec = dict(JOBS[job])
    take = GP / spec['take']
    start = json.loads((take / 'start.json').read_text())
    scout = os.environ.get('HEAVY_SCOUT')
    out = Path(scout) / job if scout else OUT / job
    if out.exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    out.mkdir(parents=True)
    scratch = out / 'session'
    scratch.mkdir()
    t0 = time.time()
    meta = dict(what='lane HEAVY original capture: a guided take replayed to `at`, then the job\'s pad '
                     '(tools/heavy_capture.py)', job=job, spec={k: v for k, v in spec.items() if k != 'steps'},
                steps=[[x if not callable(x) else x.__name__ for x in st] for st in spec['steps']],
                state=start['state_abs'], writes=[])
    pl = Player(spec)
    try:
        with rgr.GuidedSession(Path(start['state_abs']), scratch, take / 'card_start.ps2', 'replay',
                               blocks=rgr.blocks_of(start)) as s:
            c = s._client
            if {k: s.start_machine[k] for k in ('vsync', 'hashes')} != {k: start[k] for k in ('vsync', 'hashes')}:
                raise RuntimeError('the start machine differs from the take\'s start.json')
            c.call('table_add', name='fa', path='fa.tbl', trigger='tick', spans=fa2.FA)
            c.call('table_add', name='cr', path='cr.tbl', trigger='tick',
                   spans=fc.cr_spans(spec['records'], spec.get('span')))
            try:
                if spec['at']:
                    # the take's input log as an input_timeline (record_guided_run.replay's rule: exact), ending
                    # at `at`; then the timeline must give the pad back for the job's steps
                    recs = [r for r in rop.records(take) if r[0] - start['vsync'] + rgr.SHIFT < spec['at']]
                    ent = rgr.timeline(recs, start['vsync'], rgr.SHIFT)
                    c.call('input_timeline', entries=ent, index='vsync', mode='replace')
                    c.call('run', timeout=86400 + 60, until={'vsyncs': spec['at']}, timeout_s=86400)
                    # the timeline keeps the pad (a clear does not give it back to pad_set): the job's rows are
                    # appended to it instead, one per step (offset o is applied during step o, as the replay's)
                    meta['pad'] = 'input_timeline append, one entry per step'
                tick0 = c.call('state').get('tick')
                meta['branch_tick'] = tick0
                print(f'{job}: replayed {spec["take"]} to vsync {spec["at"]} (tick {tick0}); '
                      f'live {records_live(s, {0x14EC00, 0x151590, 0x8297C0, 0x828700})}', flush=True)
                k = 0
                total = sum(st[2] if st[0] == 'fn' else st[1] if st[0] == 'until' else st[-1] for st in spec['steps']
                            if st[0] != 'arm')
                while k < total:
                    b, lx, ly = pl.row(s, k)
                    for addr, fmt, value, field in pl.pending:   # lane FIN-CAPS round 13: the step's writes, before
                        data = struct.pack(fmt, value).hex()       # its tick (find their row: the take's row at + k)
                        c.call('write_memory', cpu='ee', address=hex(addr), data=data)
                        meta['writes'].append(dict(k=k, row=spec['at'] + k, field=field, addr=hex(addr), bytes=data,
                                                   value=value, counter=s.u32(0x70003B64)))
                    if spec['at']:
                        c.call('input_timeline', entries=[[spec['at'] + k, b, lx, ly, 0x7F, 0x7F]], index='vsync',
                               mode='append')
                        s.step(1)
                    else:
                        s.step(1, buttons=b, lx=lx, ly=ly)
                    k += 1
            except BaseException as e:
                meta['error'] = f'{type(e).__name__}: {e}'
                print('  ERROR', meta['error'], flush=True)
            meta['events'] = pl.events
            for t in ('fa', 'cr'):
                c.call('table_remove', name=t)
            rop.disarm(c, s.root, out)
            for t in ('fa', 'cr'):
                for ext in ('.tbl', '.tbl.json'):
                    shutil.copyfile(s.root / f'{t}{ext}', out / f'{t}{ext}')
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    rows = beat(out, spec['take'])
    meta['rows'] = len(rows)
    meta['seconds'] = round(time.time() - t0, 1)
    (out / 'capture.json').write_text(json.dumps(meta, indent=1) + '\n')
    # the replayed part must be the take's own rows
    import reference_root as refs, mid_route_beats as mrb  # noqa: E401,E402
    kept = json.loads((refs.capture(mrb.G20_ROUTE) / spec['take'] / 'trace.json').read_text())['rows']
    same = sum(1 for a, b in zip(rows[:spec['at']], kept) if a['counter'] == b['counter'] and a['pos'] == b['pos']
               and a['rand'] == b['rand'])
    print(f'{job} done in {meta["seconds"]} s -> {out}; rows {len(rows)}; the replayed {spec["at"]} rows equal the '
          f'take\'s: {same}', flush=True)


def compare(job):
    """The job's records per tick against the port's branch run (build/guided_chain/heavy_<job>/trace.jsonl)."""
    from pcsx2dbg.tables import Table  # noqa: E402  (find_compare's path)
    spec = JOBS[job]
    cap = OUT / job
    cr = Table(cap / 'cr.tbl').numpy()
    fa = Table(cap / 'fa.tbl').numpy()
    orig = {}
    for r, q in zip(fa, cr):
        cnt = struct.unpack('<I', r['counter'].tobytes())[0]
        recs = {}
        for i in spec['records']:
            h = q[f'r{i}h'].tobytes()
            recs[i] = dict(st=(h[4], h[5], h[6]), hp=struct.unpack_from('<h', q[f'r{i}hp'].tobytes(), 0)[0],
                           pos=struct.unpack('<3f', q[f'r{i}p'].tobytes()), alloc=h[0],
                           x=q[f'r{i}x'].tobytes().hex() if spec.get('span') else None)
        orig[cnt] = recs
    port = {}
    run_dir = PORT / 'build/guided_chain' / f'heavy_{job}'
    base = json.loads((run_dir / 'branch.json').read_text())['start']   # the chain frame of the take's row 0
    orig = {k: v for k, v in enumerate(orig.values())}                   # capture row k = the take's row k
    for line in open(run_dir / 'trace.jsonl'):
        try:
            j = json.loads(line)
        except ValueError:
            continue
        if 'n' in j:
            port[j['t'] - base] = {n[0]: dict(st=(n[2], n[3], n[4]), hp=n[8], pos=tuple(n[5:8]),
                                       x=n[10] if len(n) > 10 else None) for n in j['n']}
    rshift = int(sys.argv[sys.argv.index('--rshift') + 1]) if '--rshift' in sys.argv else 0
    n = diff = missing = 0
    first, states = {}, {i: [] for i in spec['records']}
    for cnt in sorted(orig):
        p = port.get(cnt + rshift)
        if p is None:
            continue
        n += 1
        for i, o in orig[cnt].items():
            if o['alloc'] and (not states[i] or states[i][-1][1] != o['st']):
                states[i].append((cnt, o['st']))
            q = p.get(i)
            if q is None:
                missing += bool(o['alloc'])
                continue
            d = o['st'] != q['st'] or o['hp'] != q['hp'] or any(abs(a - b) > 0.01 for a, b in zip(o['pos'], q['pos'])) \
                or (o['x'] is not None and q['x'] is not None and o['x'] != q['x'])
            if d:
                diff += 1
                first.setdefault(i, (cnt, o, q))
    print(f'{job}: {n} rows paired (port script frame = row + {rshift}), record samples different {diff}, without a port row {missing}')
    for i, (cnt, o, q) in first.items():
        print(f'  first [{i}] difference at row {cnt}:\n    original {o}\n    port     {q}')
    for i, ss in states.items():
        print(f'  [{i}] states (row, +4/+5/+6): {ss[:40]}')


if __name__ == '__main__':
    if sys.argv[1:] == ['--list']:
        for k_, v in JOBS.items():
            print(k_, v)
        sys.exit(0)
    if sys.argv[1] == '--compare':
        sys.path.insert(0, str(PORT.parent / 'extermination-decomp/tools')); __import__('pcsx2_session').fork_python()   # the fork's client via the decomp's settings (PCSX2_AGENT_REPO)
        compare(sys.argv[2])
        sys.exit(0)
    for j_ in sys.argv[1:]:
        run(j_)
