#!/usr/bin/env python3
"""Lane FIN-C: the port-side fail-stop finder for the arsenal (docs/FINISH_LINE.md C05, C06, C07,
L05). A discovery tool, never evidence.

Cards. `inventory` lists what each start card (build/start_saves/*) holds: the items D_00810C64..C72
(the SPR4 pages' flags: C64..C68 the LOWER U.R.S. units, C69 / C6A the UPPER U.R.S. rail, C6B..C6D the
SCOPE MOUNT, C6E..C72 the MULTIPLE ATTACHMENT items 0x0A..0x0E), the fitted equipment
D_00810CA4..CA7 and the counters D_00810CA8..CB0. `cards` builds the constructed test cards
x_<variant>_<base> (tools/build_start_saves.py's CONSTRUCTED mechanism, written into
build/finc/cards, loaded through EM_START_AT_DIR): the base start point's own state with every arsenal item
owned (C64..C72 = 1), the counters filled and the variant's CA4..CA7 as the SPR4 pages commit them
(00218D90 LOWER, 00217090 UPPER, 00218640 SCOPE MOUNT, 002177B0 MULTIPLE ATTACHMENT: a CA4 item
clears the rails, CA4 = 2 clears CA6 too). Every byte written is listed in the card's start.json.

Runs. `run` loads each card (EM_START_AT=x_<variant>_<base>, headless, EM_UNCAPPED, EM_MUTE, drawn
unless --norender) and plays one pad script from control (R1 held, Square held 30 frames, Circle
taps with the stick turning, Circle held, R2 with Circle taps and L1 / L2, Cross, L3, Square
again, Circle, R1 released). Per run: every fault line, and from EM_ARSENAL_TRACE the sub-weapons
+0x275 took, the shots (counter decrements), and the pool counts of the marker 0018ABA0, the
projectiles 0018AF50 / 0018B3E0 and the flame burst 001E3630.

Usage (port root, native arm64 macOS; build/extermination first):
  python3 tools/finc_arsenal.py inventory
  python3 tools/finc_arsenal.py cards [--bases g49,g72] [--variants flame,missile]
  python3 tools/finc_arsenal.py run [--bases ...] [--variants ...] [--norender] [-j 4] [--pad missile]
(--pad missile: the missile script, pad_rows_missile.)
Output: build/finc/arsenal/<card>/ (run.log, arsenal.jsonl, pad.ema; disc-derived: never committed).
"""
import json
import os
import struct
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
CARDS = ROOT / 'build' / 'start_saves'
XCARDS = ROOT / 'build' / 'finc' / 'cards'      # the x_ cards (EM_START_AT_DIR)
OUT = ROOT / 'build' / 'finc' / 'arsenal'
BIN = ROOT / 'build' / 'extermination'

# The guided run's cards that hold the late arsenal (its items from g40 on), one per area and the
# AREA11 return (g49, C07); a01v_02's AREA22 (nine class-2 entries) via sight_missile_a22's state.
BASES = ['g49', 'g72', 'g73', 'g74', 'g76', 'g79', 'g60', 'g43', 'g56', 'g63', 'g42', 'g46', 'g50', 'g52',
         'g53', 'g51', 'g61', 'g57', 'g58']

# CA4..CA7 per variant (what the SPR4 pages leave): CA4 0xFF with the three rails, or a MULTIPLE
# ATTACHMENT item 0 / 1 (CA5 = CA7 = 0xFF, CA6 kept) or 2 (the missile launcher, CA5..CA7 = 0xFF).
VARIANTS = {
    'shot': (0xFF, 0x05, 0x01, 0x07),     # LOWER 1: sub 3 (the shotgun unit, D_00810CA8)
    'gl1': (0xFF, 0x06, 0x02, 0x08),      # LOWER 2: sub 1 (D_00810CAA); the radar; the zoom scope
    'gl2': (0xFF, 0x05, 0x03, 0x09),      # LOWER 3: sub 2 (D_00810CAA); the night vision scope
    'flame': (0xFF, 0x06, 0x04, 0x07),    # LOWER 4: sub 4 (fuel D_00810CAE, tanks CAC); the radar
    'light': (0xFF, 0x05, 0x00, 0x09),    # LOWER 0: the gun light; the night vision scope
    'delta': (0x00, 0xFF, 0x04, 0xFF),    # MULTIPLE 0x0A: the DELTA auto sight, the flamethrower
    'icpt': (0x01, 0xFF, 0x02, 0xFF),     # MULTIPLE 0x0B: the interceptor unit, sub 1
    'missile': (0x02, 0xFF, 0xFF, 0xFF),  # MULTIPLE 0x0C..0x0E: the missile launcher, sub 5 (CB0)
}
# The counters: CA8 shells 20, CAA grenades 18, CAC fuel tanks 5, CAE fuel 0 (the first fire loads a
# tank, 00171E90 state 0), CB0 missiles 6.
COUNTERS = struct.pack('<5h', 20, 18, 5, 0, 6)

R1, CI, SQ, CR, R2, L1, L2, L3 = 0x800, 0x2000, 0x8000, 0x4000, 0x200, 0x400, 0x100, 0x2


def pad_rows():
    """(frame, buttons, lx, ly) change rows; frame 0 = control."""
    rows = [(0, 0, 128, 128), (100, R1, 128, 128), (130, R1 | SQ, 128, 128), (160, R1, 128, 128)]
    for i, f in enumerate(range(170, 400, 24)):            # Circle taps, the stick turning
        lx = 200 if i < 5 else 60
        rows += [(f, R1 | CI, lx, 128), (f + 4, R1, lx, 128)]
    rows += [(400, R1 | CI, 128, 128), (520, R1, 128, 128), (540, R1 | R2, 128, 128)]
    for f in range(560, 620, 15):
        rows += [(f, R1 | R2 | CI, 128, 128), (f + 4, R1 | R2, 128, 128)]
    rows += [(620, R1 | R2 | L1, 128, 128), (660, R1 | R2, 128, 128), (680, R1 | R2 | L2, 128, 128),
             (700, R1 | R2, 128, 128), (720, R1 | R2 | CI, 160, 128), (800, R1, 128, 128),
             (820, R1 | CR, 128, 128), (824, R1, 128, 128)]
    for f in (840, 860, 880):
        rows += [(f, R1 | CI, 128, 128), (f + 4, R1, 128, 128)]
    rows += [(920, R1 | L3, 128, 128), (924, R1, 128, 128), (940, R1 | SQ, 128, 128), (980, R1, 128, 128),
             (1000, R1 | CI, 128, 128), (1010, R1, 128, 128), (1050, 0, 128, 128)]
    return rows, 1300


def pad_rows_missile():
    """The missile script (lane MISSILE, --pad missile), from frame 200 (some start points' player is
    still in a move of its own, +5 = 0x1C, when control comes: AREA07, AREA08, AREA18): R1, Square to
    sub 5, a missile detonated by Square (taps 20 and 46 frames after launch: the mask D_70003B74, the
    pad word's Square, sets D_00810CB6 1 -> 2 once the fire machine 001723D0 is in its state 12), Square
    again and a second missile left to fly (it hits or its timer ends); R1 released."""
    rows = [(0, 0, 128, 128), (200, R1, 128, 128), (230, R1 | SQ, 128, 128), (260, R1, 128, 128),
            (290, R1 | CI, 128, 128), (294, R1, 128, 128), (314, R1 | SQ, 128, 128), (318, R1, 128, 128),
            (340, R1 | SQ, 128, 128), (344, R1, 128, 128),
            (560, R1 | SQ, 128, 128), (590, R1, 128, 128), (620, R1 | CI, 128, 128), (624, R1, 128, 128),
            (1000, 0, 128, 128)]
    return rows, 1100


PAD = 'arsenal'


def write_pad(path):
    rows, last = (pad_rows_missile if PAD == 'missile' else pad_rows)()
    path.write_text('\n'.join([f'EMA1 1 {last} 1'] + [f'{f} {b:x} {x} {y}' for f, b, x, y in rows]) + '\n')


def block(card):
    return (CARDS / card / 'slot1' / 'BASCUS-97112-DS00-00' / 'EX_DATA.00').read_bytes()


def inventory(_argv):
    for d in sorted(p for p in CARDS.iterdir() if (p / 'start.json').is_file()):
        try:
            b = block(d.name)
        except OSError:
            continue
        own = ''.join('1' if x else '.' for x in b[0x564:0x573])
        print(f'{d.name:20s} area {b[:3].hex()} own C64..C72 {own} CA4..7 {b[0x5A4:0x5A8].hex()} '
              f'CA8..CB0 {struct.unpack("<5h", b[0x5A8:0x5B2])} mag {b[0x562]} res {struct.unpack("<h", b[0x5B4:0x5B6])[0]}')
    return 0


def opt(argv, name, default):
    if name in argv:
        return argv[argv.index(name) + 1].split(',')
    return default


def constructed(bases, variants):
    import build_start_saves as bss
    names = []
    for base in bases:
        src = json.loads((CARDS / base / 'start.json').read_text())['source']
        state = src.split('fork_refs/', 1)[1]
        area = block(base)[0]
        for v in variants:
            ca = VARIANTS[v]
            name = f'x_{v}_{base}'
            bss.CONSTRUCTED[name] = {'state': state, 'area': area, 'check_area00_sub': False, 'patches': [
                (0x810C64, bytes([1] * 15), 'items C64..C72 owned: every LOWER / UPPER / SCOPE / MULTIPLE unit '
                 '(a test aid: the arsenal at once)'),
                (0x810CA4, bytes(ca), f'CA4..CA7 = {bytes(ca).hex()}: variant {v} as the SPR4 pages commit it'),
                (0x810CA8, COUNTERS, 'CA8..CB0 = 20 shells, 18 grenades, 5 fuel tanks, 0 fuel, 6 missiles')]}
            names.append(name)
    return bss, names


def cards(argv):
    bss, names = constructed(opt(argv, '--bases', BASES), opt(argv, '--variants', list(VARIANTS)))
    todo = [n for n in names if not (XCARDS / n / 'start.json').is_file() or '--force' in argv]
    if todo:
        XCARDS.mkdir(parents=True, exist_ok=True)
        res = bss.build(todo, out=XCARDS)
        for n, (status, folder, _c) in res.items():
            print(f'{n}: {status}')
    return 0


FAULT = None


def run_one(card, render):
    import mid_route_beats as mrb
    out = OUT / card
    out.mkdir(parents=True, exist_ok=True)
    write_pad(out / 'pad.ema')
    trace = out / 'arsenal.jsonl'
    env = {k: v for k, v in os.environ.items() if not k.startswith('EM_')}
    env.update(EM_HEADLESS='1', EM_UNCAPPED='1', EM_MUTE='1', EM_START_AT=card, EM_START_AT_DIR=str(XCARDS), EM_START_AT_PAD=str(out / 'pad.ema'),
               EM_ARSENAL_TRACE=str(trace))
    if not render:
        env['EM_NO_RENDER'] = '1'
    t0 = time.time()
    lines = []
    with open(out / 'run.log', 'w') as lf:
        p = subprocess.Popen([str(BIN)], cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        try:
            for line in p.stdout:
                lf.write(line)
                lines.append(line.rstrip('\n'))
                if 'EM_START_AT_PAD: the script ended' in line or 'block at the pad end' in line or \
                        mrb.FAULT.search(line) or time.time() - t0 > 900:
                    break
        finally:
            if p.poll() is None:
                p.kill()
            p.wait()
    faults = [ln for ln in lines if mrb.FAULT.search(ln) and 'block ' not in ln]
    rows = []
    if trace.exists():
        for ln in trace.read_text().splitlines():
            try:
                rows.append(json.loads(ln))
            except ValueError:
                pass
    ended = any('EM_START_AT_PAD: the script ended' in ln or 'block at the pad end' in ln for ln in lines)
    subs = sorted({r['pl'][6] for r in rows})
    shots = [0] * 5
    for a, b in zip(rows, rows[1:]):
        for i in range(5):
            if b['ammo'][i] < a['ammo'][i]:
                shots[i] += a['ammo'][i] - b['ammo'][i]
    rounds = sum(max(0, a['mag'] - b['mag']) for a, b in zip(rows, rows[1:]))
    peak = [max((r['n'][i] for r in rows), default=0) for i in range(4)]
    return dict(card=card, faults=faults, ended=ended, subs=subs, shots=shots, peak=peak,
                mag=rounds, secs=round(time.time() - t0),
                hp=(rows[-1]['hp'] if rows else None))


def run(argv):
    bases, variants = opt(argv, '--bases', BASES), opt(argv, '--variants', list(VARIANTS))
    names = [f'x_{v}_{b}' for b in bases for v in variants]
    missing = [n for n in names if not (XCARDS / n / 'start.json').is_file()]
    if missing:
        print(f'finc_arsenal: build the cards first (missing {len(missing)}: {missing[:4]}...)')
        return 2
    jobs = int(opt(argv, '-j', ['4'])[0])
    global PAD
    PAD = opt(argv, '--pad', ['arsenal'])[0]
    render = '--norender' not in argv
    results = []
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for r in pool.map(lambda n: run_one(n, render), names):
            results.append(r)
            verdict = 'FAULT' if r['faults'] else ('ok' if r['ended'] else 'NO-END')
            print(f"== {r['card']}: {verdict} subs {r['subs']} shots CA8..CB0 {r['shots']} rounds {r['mag']} "
                  f"peak marker/18AF50/18B3E0/1E3630 {r['peak']} hp {r['hp']} ({r['secs']} s)", flush=True)
            for ln in r['faults'][:4]:
                print('    ', ln[:240])
    (OUT / 'summary.json').write_text(json.dumps(results, indent=1) + '\n')
    return 0


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    return {'inventory': inventory, 'cards': cards, 'run': run}[argv[0]](argv[1:])


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
