#!/usr/bin/env python3
"""Lane FLYER: ORIGINAL captures of the flyer 001383C0's dodge dash 001399F0 (behaviour 3) and its other
states no recording reached (docs/FINISH_LINE.md H1, C10; capture K8), Claude driving the original with a
closed-loop pad.

The session is find_capture.py's (tools/fina2_capture.py's card_for and boot_load: the title's LOAD GAME
of the save the port's EM_START_AT=<card> loads, the card screen's slot-0 Yes policy, control; the run
lock build/.pcsx2.lock, hidden). From control the job's policy reads the original's memory after every
tick (the player's position 0x00810350 and heading +0xC4, the flyer records' +4 / +5 / +6, position
+0xB0 and shot timer +0x1F0 +0x32) and chooses the pad row; the rows it played are written as the EMA1
script pad.ema (the port's EM_START_AT_PAD format), so tools/find_compare.py replays the same rows in the
port (the job's `dir` 'flyer'). Pad timing as find_capture.py (row f set before step f - LATENCY + 1 -
delay; delay 3). The policy only presses buttons: no memory is written (played, not constructed).

Policy 'dodge' (001399F0 needs, in behaviour 2 state 1: the player 50..100 units away (planar), the
flyer facing him within 10 degrees, the laser on it (+0xA bit 7, 00185760) and its shot timer +0x32
clear): from tick `wait` on, the flyer in behaviour 2 nearest to 75 units within 45..105 with the timer
clear is the target; without R1 the stick turns the player toward it (the stick is camera-relative: up =
the planar direction from the camera's eye D_008105D0 to its target D_008105E0, right 90 degrees
clockwise of it; a held stick turns the heading at once and walks); within 6 degrees R1 is held, and in the
aim stance the stick steers the gun's yaw and pitch (inverted: down aims up) toward the target until the
laser's lock D_008106E0 is set (0017AF70 then steers), R1 let go when the body is off by more than 45
degrees or no target is left. Policy 'kill': the same aim at the nearest live flyer (+4 1, within 150
units, any behaviour; the same flyer while it lives), and with the lock or the gun within 4 degrees of it
CIRCLE (the trigger) two ticks in every eight.

Comparison: `find_compare.py <job>` (no rand feed): on this card the port's rand() stream and its control
row pair with the original's without the + 1 shift (the job's `shift` 0; measured on the dodge job: every
field equal on all 2199 ticks).

Tables as find_capture.py ('fa' and 'cr', with the records' span +0x1F0 .. +0x26F: the behaviour block,
whose +0x32 / +0x44 / +0x48 / +0x58 the dash writes). Output decomp build/fork_refs/flyer/<job>/ (kept
forever; disc-derived: never committed); FLYER_SCOUT=<dir> writes a scouting run there instead (no
tables kept; scratch).

Usage (port root, native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv):
  ../extermination-decomp/.venv/bin/python tools/flyer_capture.py <job> [<job> ...]
  ../extermination-decomp/.venv/bin/python tools/flyer_capture.py --list
  ../extermination-decomp/.venv/bin/python tools/find_compare.py <job> [--capture-rands 1]
"""
import json, math, os, shutil, struct, sys, tempfile, time
from pathlib import Path
PORT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PORT / 'tools'))
import fina2_capture as fa2  # noqa: E402
import find_capture as fc  # noqa: E402
rgr, rop = fa2.rgr, fa2.rop
DECOMP = fa2.DECOMP
OUT = DECOMP / 'build/fork_refs/flyer'
POOL, REC = fc.POOL, fc.REC
P = 0x8102B0
R1 = 0x0800          # EM_PAD_R1 (the session's libpad mask is the port's EM_PAD_* order)
CIRCLE = 0x2000      # EM_PAD_CIRCLE: the trigger

JOBS = {
    # AREA19 sub 0 (card a19c_02): the three flyers [25] .. [27] about 100 units off, 90 above
    'fl_a19c02_dodge': dict(dir='flyer', card='a19c_02', pad='policy', policy='dodge', play=2200,
                            records=(25, 26, 27), kinds='1383c0', span=(0x1F0, 0x80), delay=3, wait=100,
                            shift=0),
    # the same card, policy 'kill': aim at the nearest live flyer (any behaviour, within 150 units) and,
    # with the laser's lock, fire (CIRCLE two ticks in eight): the hit 0013B420, the flinch 0013B5B0,
    # the fall 0013B790 and the free 0013B9A0 (C10)
    'fl_a19c02_kill': dict(dir='flyer', card='a19c_02', pad='policy', policy='kill', play=6000,
                           records=(25, 26, 27), kinds='1383c0', span=(0x1F0, 0x80), delay=3, wait=100,
                           shift=0),}


def wrap(a):
    return (a + 180.0) % 360.0 - 180.0


class Dodge:
    """The 'dodge' policy (module docstring). state(): the original's memory after the last tick."""

    def __init__(self, spec):
        self.spec, self.r1, self.target, self.events = spec, False, None, []
        self.kill, self.last4 = spec['policy'] == 'kill', {}

    def row(self, s, k):
        """The pad row (buttons, lx, ly) for script frame k from the state of the original now."""
        if k < self.spec['wait']:
            return (0, 128, 128)
        f3 = lambda a: struct.unpack('<3f', s.read(a, 12))  # noqa: E731
        px, py, pz = f3(0x00810350)
        yaw = math.degrees(struct.unpack('<f', s.read(P + 0xC4, 4))[0])
        cands = {}
        for i in self.spec['records']:
            a = POOL + i * REC
            head = s.read(a, 8)
            x, y, z = f3(a + 0xB0)
            timer = struct.unpack('<H', s.read(a + 0x1F0 + 0x30, 4)[2:])[0]   # Pine reads are word-aligned
            if head[5] == 3 and (i, head[6]) not in [e[1:3] for e in self.events]:
                self.events.append((k, i, head[6]))
                print(f'  frame {k}: flyer [{i}] in behaviour 3, +6 {head[6]}', flush=True)
            if self.kill and self.last4.get(i) != (head[0], head[4], head[5]):
                self.last4[i] = (head[0], head[4], head[5])
                self.events.append((k, i, head[4], head[5]))
                print(f'  frame {k}: flyer [{i}] +0 {head[0]} +4 {head[4]} +5 {head[5]}', flush=True)
            d = math.hypot(x - px, z - pz)
            if self.kill:
                if head[0] and head[4] == 1 and d <= 150.0:
                    cands[i] = (d, i, math.degrees(math.atan2(x - px, z - pz)), (x, y, z))
                continue
            if not head[0] or head[5] != 2 or timer:
                continue
            if 45.0 <= d <= 105.0:
                cands[i] = (abs(d - 75.0), i, math.degrees(math.atan2(x - px, z - pz)), (x, y, z))
        if not cands:
            self.r1, self.target = False, None
            return (0, 128, 128)
        best = cands.get(self.target) or min(cands.values())
        self.target = best[1]
        delta = wrap(best[2] - yaw)
        if not self.r1:
            if abs(delta) <= 6.0:
                self.r1 = True
                return (R1, 128, 128)
            # the stick is camera-relative: up = the camera's forward (D_008105E0 - D_008105D0, planar),
            # right = 90 degrees clockwise of it (measured: forward +z gives right = -x)
            ex, _, ez = f3(0x008105D0)
            tx_, _, tz_ = f3(0x008105E0)
            cam = math.degrees(math.atan2(tx_ - ex, tz_ - ez))
            b = math.radians(best[2] - cam)   # stick (sx, sy) = (-sin b, -cos b) relative to the camera
            if k % 10 == 0 and os.environ.get('FLYER_DEBUG'):
                print(f'  frame {k}: snap to [{best[1]}] heading {yaw:.1f} bearing {best[2]:.1f} '
                      f'at ({px:.1f}, {pz:.1f}) camera {cam:.1f}', flush=True)
            return (0, max(0, min(255, round(128 - 127 * math.sin(b)))),
                    max(0, min(255, round(128 - 127 * math.cos(b)))))
        if abs(delta) > 45.0:              # the body is far off: let go, snap again
            self.r1 = False
            return (0, 128, 128)
        e0 = struct.unpack('<I', s.read(0x008106E0, 4))[0]
        if e0:                             # the laser's lock: 0017AF70 steers the gun
            if k % 10 == 0 and os.environ.get('FLYER_DEBUG'):
                a = POOL + best[1] * REC
                head = s.read(a + 8, 4)
                fy = math.degrees(struct.unpack('<f', s.read(a + 0xC4, 4))[0])
                back = math.degrees(math.atan2(px - best[3][0], pz - best[3][2]))
                print(f'  frame {k}: lock {e0:08x} target [{best[1]}] {POOL + best[1] * REC:08x} +0xA '
                      f'{head[2]:02x} facing off {wrap(back - fy):.1f}', flush=True)
            if self.kill and k % 8 < 2:
                return (R1 | CIRCLE, 128, 128)
            return (R1, 128, 128)
        gun = struct.unpack('<I', s.read(P + 0x20, 4))[0]
        mx, my, mz = f3(gun + 0xA0)
        dx, dy, dz = f3(gun + 0xC0)
        tx, ty, tz = best[3]
        dyaw = wrap(math.degrees(math.atan2(tx - mx, tz - mz) - math.atan2(dx, dz)))
        dpitch = math.degrees(math.atan2(ty - my, math.hypot(tx - mx, tz - mz))
                              - math.atan2(dy, math.hypot(dx, dz)))
        if k % 10 == 0:
            print(f'  frame {k}: aim [{best[1]}] body {delta:.1f} gun yaw {dyaw:.1f} pitch {dpitch:.1f} '
                  f'(dir y {dy:.2f})', flush=True)
        # R1 + stick: left turns the aim toward +yaw; the pitch is inverted (stick down aims up)
        g = lambda e: max(-127, min(127, round(e * 127 / 10.0)))  # noqa: E731
        fire = CIRCLE if self.kill and abs(dyaw) < 4.0 and abs(dpitch) < 4.0 and k % 8 < 2 else 0
        return (R1 | fire, 128 - g(dyaw), 128 + g(dpitch))


def write_ema1(rows, path):
    lines, last = [f'EMA1 1 {len(rows)} 1'], None
    for f, r in enumerate(rows):
        if r != last:
            lines.append(f'{f} {r[0]:x} {r[1]} {r[2]}')
            last = r
    Path(path).write_text('\n'.join(lines) + '\n')


def run(job):
    spec = dict(JOBS[job])
    if os.environ.get('FLYER_PLAY'):          # scouting only: a shorter run
        spec['play'] = int(os.environ['FLYER_PLAY'])
    scout = os.environ.get('FLYER_SCOUT')
    out = Path(scout) / job if scout else OUT / job
    if out.exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    out.mkdir(parents=True)
    tmp = Path(tempfile.mkdtemp(prefix='flyer_'))
    card = fa2.card_for(spec['card'], tmp)
    scratch = out / 'session'
    scratch.mkdir()
    t0 = time.time()
    meta = dict(what='lane FLYER original capture (title, LOAD GAME of the port\'s start card, a closed-loop '
                     'pad: tools/flyer_capture.py)', job=job, spec=spec, state=str(rgr.TITLE), writes=[],
                latency=fa2.LATENCY)
    policy = Dodge(spec)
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
    write_ema1(rows, out / 'pad.ema')
    meta['seconds'] = round(time.time() - t0, 1)
    (out / 'capture.json').write_text(json.dumps(meta, indent=1) + '\n')
    print(job, 'done in', meta['seconds'], 's ->', out, 'events', policy.events, flush=True)


if __name__ == '__main__':
    if sys.argv[1:] == ['--list']:
        for k, v in JOBS.items():
            print(k, v)
        sys.exit(0)
    for j in sys.argv[1:]:
        run(j)
