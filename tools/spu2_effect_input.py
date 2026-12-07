#!/usr/bin/env python3
"""The SPU2 effect's input path solved from the ORIGINAL's effect memory (docs/SPU2_OUTPUT.md
"Step 3: the input path"; FINISH_LINE.md section 33). By default a pass/fail test of the C
downsampler (em_spu2_reverb.c filter_down, tests/spu2_effect_input.c) against the bounds of
every step over seven tick intervals (make test-spu2-effect-input, about 15 s, no numpy);
--fit adds the original single-interval measurement below (needs numpy).

Capture: tools/capture_spu2_voice.py title_cursor (decomp build/fork_refs/spu2_voice/
title_cursor): core 0's effect work area at every main-loop top (fx.tbl), the cursor sound
(two voices with their effect send on, EON) alone on the title.

Over the tick interval that contains the key-on (fx rows A -> B), every word the effect writes
at the same-side and the cross reflections has a known previous word and a known reflected
word (read from row A: written more than one interval before), so each step's input
Lin = vLIN x (the downsampled wet bus) is bounded by the reflection formula of the model
(em_spu2_reverb.c `reflection`, with the original's mode-4 vIIR / vWALL). The two reflections
bound Lin independently. The tool prints:
  - how many steps of each channel the two reflections agree on (the formula and the
    addresses: a wrong vIIR, vWALL, address or rounding breaks the agreement);
  - the least-squares filter from the model's wet bus (tests/spu2_voice_capture.c with
    EM_SPU2_BUS_OUT: the voices as test_spu2_voice_reference.py proves them) to the solved
    -Lin, 64 taps, against the model's 39-tap half-band FIR;
  - the model's own downsampler (floor) against the bounds, per error size.

Needs the capture, assets/spu2/effects.emrv's numbers (printed by the model's loader are not
read here: the mode-4 values are the constants below, from tools/export_spu2_effects.py) and
numpy (the decomp's .venv). Native arm64 macOS, ~10 s:
  ../extermination-decomp/.venv/bin/python tools/spu2_effect_input.py
"""
import collections
import json
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import test_spu2_voice_reference as ref  # noqa: E402

AREA = 0x100000 - 0x0FC810            # core 0's area, short words (original initialization)
# mode 4 (tools/export_spu2_effects.py; assets/spu2/effects.json): area-relative offsets
SAME_W, SAME_R, DIFF_W, DIFF_R = (14316, 11616), (11620, 9064), (9060, 6052), (6056, 3188)
IIR, WALL = 28512, -22912
FIR = [-1, 0, 2, 0, -10, 0, 35, 0, -103, 0, 266, 0, -616, 0, 1332, 0, -2960, 0, 10246, 16384,
       10246, 0, -2960, 0, 1332, 0, -616, 0, 266, 0, -103, 0, 35, 0, -10, 0, 2, 0, -1]
ROWS = (192, 193)       # fx rows around the key-on (tick 1599 -> 1600)
CURSOR, OFFSET = 468, 16  # the effect cursor at row A, and the bus's first sample's frame
STEPS = 380


def bounds(m0, m1, k, write, read):
    p = CURSOR + k
    w = (p + write) % AREA
    value, prev = m1[w], m1[(w - 1) % AREA]
    refl = (m0[(p + read) % AREA] * WALL) >> 15
    ok = [x for x in range(-33000, 33000) if ((x + refl - prev) * IIR >> 15) + prev == value]
    return (ok[0], ok[-1]) if ok else (None, None)


INTERVALS = range(192, 199)   # fx rows A -> A+1: the key-on interval and the six after it


def bounds_exact(m0, m1, cur, k, write, read):
    """The inputs x the reflection formula allows at step k from cursor cur (closed form)."""
    import math
    w = (cur + k + write) % AREA
    value, prev = m1[w], m1[(w - 1) % AREA]
    refl = (m0[(cur + k + read) % AREA] * WALL) >> 15
    t = value - prev
    lo = math.ceil(t * 32768 / IIR) - refl + prev
    hi = (((t + 1) * 32768 - 1) // IIR) - refl + prev
    return (lo, hi) if lo <= hi else None


def check(bus_file, area_of, sample_of_row):
    """The multi-interval proof: every step whose two reflections bound its input, over
    INTERVALS, against the C downsampler (tests/spu2_effect_input.c). The cursor of each later
    interval is its tap distance from row 192's (two frames a step), confirmed by the two
    reflections agreeing on every step. Returns (steps, inside, mutant inside)."""
    s192 = sample_of_row(192)
    rows = []
    for a in INTERVALS:
        m0, m1 = area_of(a), area_of(a + 1)
        steps = int((sample_of_row(a + 1) - sample_of_row(a)) / 2) - 2
        guess = CURSOR + round((sample_of_row(a) - s192) / 2)
        cur = max(sorted(range(guess - 4, guess + 5), key=lambda c: abs(c - guess)),
                  key=lambda c: sum(bounds_exact(m0, m1, c, k, SAME_W[ch], SAME_R[ch])
                                    == bounds_exact(m0, m1, c, k, DIFF_W[ch], DIFF_R[ch])
                                    for k in range(steps) for ch in (0, 1)))
        for k in range(steps):
            for ch in (0, 1):
                x, y = (bounds_exact(m0, m1, cur, k, SAME_W[ch], SAME_R[ch]),
                        bounds_exact(m0, m1, cur, k, DIFF_W[ch], DIFF_R[ch]))
                if x and y and max(x[0], y[0]) <= min(x[1], y[1]):
                    frame = 2 * (cur - CURSOR) + 2 * k + ch - OFFSET
                    rows.append(struct.pack('<4i', frame, ch, max(x[0], y[0]), min(x[1], y[1])))
    targets = ref.BIN / 'effect_input_targets.bin'
    targets.write_bytes(b''.join(rows))
    found = []
    for name, flags in (('spu2_effect_input', []), ('spu2_effect_input_mutant', ['-DEM_SPU2_MUTATE_DOWNSAMPLE'])):
        binary = ref.BIN / name
        subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off', *flags,
                        '-Isrc', 'tests/spu2_effect_input.c', '-o', str(binary)], cwd=ROOT, check=True)
        out = subprocess.run([str(binary), str(bus_file), str(targets)], cwd=ROOT, check=True,
                             capture_output=True, text=True).stdout
        found.append(int(out.split(':')[1].split()[0]))
    return len(rows), found[0], found[1]


def main():
    schema = json.loads((ref.CAPTURE / 'fx.tbl.json').read_text())
    data = (ref.CAPTURE / 'fx.tbl').read_bytes()
    span = next(s for s in schema['spans'] if s['name'] == 'fx0')
    area = [struct.unpack_from(f'<{AREA}h', data, 256 + r * schema['row_size'] + span['offset']) for r in ROWS]
    bus_file = ref.BIN / 'bus.bin'
    ee, voices, p = ref.last_key_on()
    wake = next(r['ee_cycle'] for r in ref.table('iop_tick.tbl') if r['ee_cycle'] > ee)
    first = int(ref.sample_of(wake))
    args = [str(ref.CAPTURE / 'spu2_ram_T0.bin'), str(ref.CAPTURE / 'tap.wav'), str(first), str(first + 16),
            str(ref.COUNT), hex(p[0][5][0]), hex(p[0][6][0]), hex(p[0][3][0]), hex(p[0][3][1]),
            hex(p[0][1][0]), hex(p[0][1][1]), str(len(voices))]
    binary = ref.build('spu2_voice_capture')
    subprocess.run([str(binary), *args], cwd=ROOT, check=True, env={'EM_SPU2_BUS_OUT': str(bus_file)},
                   capture_output=True)

    def area_of(r):
        return struct.unpack_from(f'<{AREA}h', data, 256 + r * schema['row_size'] + span['offset'])

    rows_fx = ref.table('fx.tbl')
    steps, inside, mutant = check(bus_file, area_of, lambda r: ref.sample_of(rows_fx[r]['ee_cycle']))
    print(f'downsampler (each product rounded half up): {inside} of {steps} bounded steps over fx rows '
          f'{INTERVALS.start}..{INTERVALS.stop}; the summed products floored: {mutant}')
    if '--fit' not in sys.argv:
        ok = steps > 5000 and inside == steps and mutant < steps // 2
        print('PASS' if ok else 'FAIL', ': the effect input downsampler against the original\'s effect memory')
        return 0 if ok else 1
    raw = bus_file.read_bytes()
    bus = struct.unpack(f'<{len(raw) // 2}h', raw)[0::2]

    def inp(f):
        k = f - OFFSET
        return bus[k] if 0 <= k < len(bus) else 0

    target, agree = {}, collections.Counter()
    for k in range(STEPS):
        for ch in (0, 1):
            a = bounds(area[0], area[1], k, SAME_W[ch], SAME_R[ch])
            b = bounds(area[0], area[1], k, DIFF_W[ch], DIFF_R[ch])
            agree[(ch, a == b)] += 1
            target[(k, ch)] = (max(a[0], b[0]), min(a[1], b[1]))
    print('reflections agree (channel, same bounds): ' + ', '.join(f'{k}: {v}' for k, v in sorted(agree.items())))
    rows, y = [], []
    for (k, ch), (lo, hi) in target.items():
        if lo is not None and lo == hi:
            rows.append([inp(2 * k + ch - i) for i in range(64)])
            y.append(-lo)
    import numpy as np
    h, *_ = np.linalg.lstsq(np.array(rows, float), np.array(y, float), rcond=None)
    fit = np.round(h * 32768).astype(int)
    print(f'least squares over {len(y)} exact steps, taps x 32768 (model FIR beside):')
    for i in range(0, 40, 2):
        print(f'  tap {i:2d}: {fit[i]:6d} ({FIR[i]:6d})   tap {i + 1:2d}: {fit[i + 1]:6d} '
              f'({FIR[i + 1] if i + 1 < 39 else 0:6d})')
    errors = collections.Counter()
    for (k, ch), (lo, hi) in target.items():
        s = sum(FIR[i] * inp(2 * k + ch - i) for i in range(39))
        lin = -(s >> 15)
        errors[0 if lo <= lin <= hi else (lin - lo if lin < lo else lin - hi)] += 1
    print('model downsampler (floor) against the bounds, error: count  ' +
          '  '.join(f'{e:+d}: {c}' for e, c in sorted(errors.items())))
    return 0


if __name__ == '__main__':
    sys.exit(main())
