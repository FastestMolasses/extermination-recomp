#!/usr/bin/env python3
"""Lane CREATURES: ORIGINAL captures of creature states no recording reached (docs/FINISH_LINE.md C09,
C10, L03; captures K7 / K8), Claude driving the original with a closed-loop pad.

The session is tools/flyer_capture.py's (tools/fina2_capture.py's card_for and boot_load: the title's
LOAD GAME of the save the port's EM_START_AT=<card> loads, the card screen's slot-0 Yes policy, control;
the run lock build/.pcsx2.lock, hidden). From control the job's policy reads the original's memory after
every tick and picks the pad row; the rows it played are the EMA1 script pad.ema (the port's
EM_START_AT_PAD format), so tools/find_compare.py replays the same rows in the port (the job's `dir`
'creatures'). Pad timing as find_capture.py (row f set before step f - LATENCY + 1 - delay; delay 3).
The policies only press buttons: no memory is written (played, not constructed).

Policies:
- 'flee' (C09: the heavy beast's jump aside 00144C20 / behaviour 7, which 001429D0 takes when the
  beast is within 15 units, the player in its 45-degree front cone, the player's heading within 45
  degrees of the beast's and the player's gait byte D_0081050C (= the player record +0x25C, the speed
  step 0017BC40 raises to 3 on a held stick; not a difficulty byte) == 3): stand still until the
  nearest live beast is within `near` units, then hold the stick fully away from it (camera-relative,
  as flyer_capture's snap) so the player runs from it at full gait while it follows.
- 'shoot': flyer_capture's 'kill' aim (snap the body to the target, R1, steer the gun's yaw / pitch,
  CIRCLE two ticks in eight when on target or locked) at the nearest live record of the job's list
  (+4 1, within `range` units); with `square` the fitted LOWER unit's sub-weapon is selected first
  (R1 + SQUARE held 30 ticks each time R1 is drawn: the shotgun, CA6 1 -> sub 3, on the guided cards).

Tables as find_capture.py ('fa' and 'cr', with the records' span when the job names one). Output decomp
build/fork_refs/creatures/<job>/ (kept forever; disc-derived: never committed); CREATURES_SCOUT=<dir>
writes a scouting run there instead (scratch), CREATURES_PLAY=<n> shortens it.

Usage (port root, native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv):
  ../Extermination/.venv/bin/python tools/creatures_capture.py <job> [<job> ...]
  ../Extermination/.venv/bin/python tools/creatures_capture.py --list
  ../Extermination/.venv/bin/python tools/find_compare.py <job>
"""
import json, math, os, shutil, struct, sys, tempfile, time
from pathlib import Path
PORT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PORT / 'tools'))
import fina2_capture as fa2  # noqa: E402
import find_capture as fc  # noqa: E402
import flyer_capture as fl  # noqa: E402
rgr, rop = fa2.rgr, fa2.rop
DECOMP = fa2.DECOMP
OUT = DECOMP / 'build/fork_refs/creatures'
POOL, REC = fc.POOL, fc.REC
P = 0x8102B0
R1, CIRCLE, SQUARE = 0x0800, 0x2000, 0x8000
GAIT = 0x0081050C   # the player record +0x25C

JOBS = {
    # C09: AREA14 entry 1 (card g43, FIN-D's d_g43_idle), the heavy beasts [16] / [17]: face away and walk
    # slowly (`creep` of a full stick) from `near` units, run at full stick from `burst`. Scouting only
    # (FINISH_LINE section 25): it reached behaviour 2 within 14 units and gait 3, never both at once
    'c_g43_flee': dict(dir='creatures', card='g43', pad='policy', policy='flee', play=2400,
                       records=(16, 17), kinds='141d20', near=60.0, far=1000.0, burst=16.0, creep=0.55,
                       delay=3, shift=1),
    # C10 / L03: AREA03 (card g55, FIN-D's d_g55_mash3), the leapers 0013D2D0 [6] .. [10]: the shotgun
    # (R1 + SQUARE, the fitted LOWER unit; 20 shells on the card) at the nearest: the stagger / death
    # states 001408D0 (+4 2 +5 1) and 00140A90 (+5 2), which 00141A30 picks by the hit's flags
    'c_g55_shoot': dict(dir='creatures', card='g55', pad='policy', policy='shoot', square=True, play=2400,
                        records=(6, 7, 8, 9, 10), kinds='13d2d0', range=150.0, delay=3, wait=20, shift=1),
    # C10: AREA01 sub 1 (card g50, FIN-D's d_g50_idle), the Gunners 00147390 [12] .. [15]: the shotgun
    # at the nearest: the stagger 0014A9A0 (+4 2 +5 1) of 0014BE20
    'c_g50_shoot': dict(dir='creatures', card='g50', pad='policy', policy='shoot', square=True, play=2400,
                        records=(12, 13, 14, 15), kinds='147390', range=150.0, delay=3, wait=20, shift=1),
    # C10: the flyer's death 0013B790 / 0013B9A0 (capture K14): lane FLYER's card and aim (AREA19 sub 0,
    # the flyers [25] .. [27], 40 HP, the handgun 5 a hit), the aim held on one flyer until it dies
    'c_a19c02_focus': dict(dir='creatures', card='a19c_02', pad='policy', policy='focus', play=9000,
                           records=(25, 26, 27), kinds='1383c0', span=(0x1F0, 0x80), delay=3, wait=100,
                           shift=0),
}


def f3(s, a):
    return struct.unpack('<3f', s.read(a, 12))


def stick_toward(s, bearing):
    """The stick row for a planar bearing (degrees, atan2(dx, dz)): camera-relative (flyer_capture)."""
    ex, _, ez = f3(s, 0x008105D0)
    tx, _, tz = f3(s, 0x008105E0)
    cam = math.degrees(math.atan2(tx - ex, tz - ez))
    b = math.radians(bearing - cam)
    return (max(0, min(255, round(128 - 127 * math.sin(b)))), max(0, min(255, round(128 - 127 * math.cos(b)))))


class Flee:
    def __init__(self, spec):
        self.spec, self.events, self.last, self.fleeing = spec, [], {}, False

    def row(self, s, k):
        px, _, pz = f3(s, 0x00810350)
        gait = s.read(GAIT, 4)[0]
        best = None
        for i in self.spec['records']:
            a = POOL + i * REC
            h = s.read(a, 8)
            x, _, z = f3(s, a + 0xB0)
            d = math.hypot(x - px, z - pz)
            key = (h[0], h[4], h[5])
            if self.last.get(i) != key:
                self.last[i] = key
                self.events.append((k, i, h[4], h[5], round(d, 1), gait))
                print(f'  frame {k}: [{i}] +0 {h[0]} +4 {h[4]} +5 {h[5]} dist {d:.1f} gait {gait}', flush=True)
            if h[0] and h[4] == 1 and (best is None or d < best[0]):
                best = (d, i, x, z)
        if self.last.get('gait') != gait:
            self.last['gait'] = gait
            print(f'  frame {k}: gait {gait}', flush=True)
        if best is None:
            return (0, 128, 128)
        # hysteresis: run from `near` until `far` (then stand: the beast comes back in behaviour 2)
        if self.fleeing and best[0] > self.spec.get('far', 1e9):
            self.fleeing = False
        if not self.fleeing and best[0] > self.spec['near']:
            return (0, 128, 128)
        self.fleeing = True
        lx, ly = stick_toward(s, math.degrees(math.atan2(px - best[2], pz - best[3])))
        if best[0] > self.spec.get('burst', 1e9):    # 'creep': walk away slowly until the beast is close
            m = self.spec.get('creep', 1.0)
            lx, ly = round(128 + (lx - 128) * m), round(128 + (ly - 128) * m)
        return (0, lx, ly)


class Shoot(fl.Dodge):
    """flyer_capture's 'kill' aim at the job's records, with the SQUARE prelude for a LOWER unit."""

    def __init__(self, spec):
        spec = dict(spec, policy='kill')
        super().__init__(spec)
        self.sq = 0

    def row(self, s, k):
        was = self.r1
        ammo = tuple(s.read(0x00810CA4, 8))
        if ammo != getattr(self, 'ammo', None):
            self.ammo = ammo
            print(f'  frame {k}: CA4..CAB {bytes(ammo).hex()}', flush=True)
        b, lx, ly = super().row(s, k)
        if not self.spec.get('square'):
            return (b, lx, ly)
        if (b & R1) and not was:
            self.sq = 50                 # R1 alone 20 ticks (the draw), then R1 + SQUARE 30 ticks
        if self.sq and (b & R1):
            self.sq -= 1
            return (R1 | SQUARE, 128, 128) if self.sq < 30 else (R1, 128, 128)
        return (b, lx, ly)


class Focus(fl.Dodge):
    """flyer_capture's 'kill' aim held on ONE record until it dies: the 'kill' policy re-targets whenever
    its flyer flinches (+4 2) or leaves the 150-unit range, which spread fl_a19c02_kill's six hits over
    three flyers (40 HP at 5 a hit: eight are needed on one)."""

    def __init__(self, spec):
        spec = dict(spec, policy='kill')
        super().__init__(spec)
        self.all, self.focus = tuple(spec['records']), None

    def row(self, s, k):
        if self.focus is not None:
            h = s.read(POOL + self.focus * REC, 8)
            if not h[0] or h[4] not in (1, 2):
                print(f'  frame {k}: focus [{self.focus}] ends: +0 {h[0]} +4 {h[4]} +5 {h[5]}', flush=True)
                self.events.append((k, self.focus, 'end', h[0], h[4], h[5]))
                self.focus = None
        self.spec['records'] = (self.focus,) if self.focus is not None else self.all
        try:
            r = super().row(s, k)
        finally:
            self.spec['records'] = self.all
        if self.focus is None and self.target is not None:
            self.focus = self.target
            print(f'  frame {k}: focus on [{self.focus}]', flush=True)
        return r


POLICIES = dict(flee=Flee, shoot=Shoot, focus=Focus)


def run(job):
    spec = dict(JOBS[job])
    if os.environ.get('CREATURES_PLAY'):
        spec['play'] = int(os.environ['CREATURES_PLAY'])
    for key in ('near', 'far', 'range', 'burst', 'creep'):             # scouting overrides
        if os.environ.get('CREATURES_' + key.upper()):
            spec[key] = float(os.environ['CREATURES_' + key.upper()])
    scout = os.environ.get('CREATURES_SCOUT')
    out = Path(scout) / job if scout else OUT / job
    if out.exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    out.mkdir(parents=True)
    tmp = Path(tempfile.mkdtemp(prefix='creatures_'))
    card = fa2.card_for(spec['card'], tmp)
    scratch = out / 'session'
    scratch.mkdir()
    t0 = time.time()
    meta = dict(what='lane CREATURES original capture (title, LOAD GAME of the port\'s start card, a '
                     'closed-loop pad: tools/creatures_capture.py)', job=job, spec=spec, state=str(rgr.TITLE),
                writes=[], latency=fa2.LATENCY)
    policy = POLICIES[spec['policy']](spec)
    rows = []
    try:
        with rgr.GuidedSession(rgr.TITLE, scratch, card, 'replay', blocks='canonical') as s:
            c = s._client
            c.call('table_add', name='fa', path='fa.tbl', trigger='tick', spans=fa2.FA)
            c.call('table_add', name='cr', path='cr.tbl', trigger='tick',
                   spans=fc.cr_spans(spec['records'], spec.get('span')))
            r = fa2.Run(s, out)
            try:
                r.boot_load()
                r.note('closed-loop pad from control')
                shift = fa2.LATENCY - 1 - spec.get('delay', 0)
                for k in range(spec['play'] + shift):
                    f = k + shift
                    if 0 <= f < spec['play']:
                        rows.append(policy.row(s, f))
                        b, lx, ly = rows[-1]
                    else:
                        b, lx, ly = 0, 128, 128
                    s.step(1, buttons=b, lx=0x7F if lx == 128 else lx, ly=0x7F if ly == 128 else ly)
                    r.n += 1
                    r.look()
                r.note('end')
            except BaseException as e:
                meta['error'] = f'{type(e).__name__}: {e}'
                print('  ERROR', meta['error'], flush=True)
            meta['steps'], meta['log'], meta['events'] = r.n, r.log, policy.events
            for t in ('fa', 'cr'):
                c.call('table_remove', name=t)
            rop.disarm(c, s.root, out)
            for t in ('fa', 'cr'):
                for ext in ('.tbl', '.tbl.json'):
                    shutil.copyfile(s.root / f'{t}{ext}', out / f'{t}{ext}')
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
        shutil.rmtree(scratch, ignore_errors=True)
    rows += [(0, 128, 128)] * (spec['play'] - len(rows))
    fl.write_ema1(rows, out / 'pad.ema')
    meta['seconds'] = round(time.time() - t0, 1)
    (out / 'capture.json').write_text(json.dumps(meta, indent=1) + '\n')
    print(job, 'done in', meta['seconds'], 's ->', out, flush=True)


if __name__ == '__main__':
    if sys.argv[1:] == ['--list']:
        for k, v in JOBS.items():
            print(k, v)
        sys.exit(0)
    for j in sys.argv[1:]:
        run(j)
