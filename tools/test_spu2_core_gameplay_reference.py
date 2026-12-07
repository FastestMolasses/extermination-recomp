#!/usr/bin/env python3
"""The two-core SPU2 stage over a gameplay window against the ORIGINAL on the fork
(docs/SPU2_OUTPUT.md "Step 4: the core stage"; FINISH_LINE.md section 33).

Capture: tools/capture_sound_original.py g42_area18_area14 0 130 --spu --iop-ticks --events
--stages --fx (decomp build/sndpics/orig/g42_area18_area14/spu_fx_r0_130; a kept recording):
AREA18 gameplay, 2.15 s of the guided take with core 1's voices sending to its effect (EON) and
core 0's dry; both cores' effect work areas at every main-loop top (fx.tbl), the audio tap with
the fork's per-core stage taps (pcsx2-agent 0.12: voices_dry, voices_wet, out, fx_return) and its
event log (no effect, volume or mode register is written inside the window; MVOL, EVOL 0x1999,
AVOL and the mode hold on every sample).

tests/spu2_core_gameplay.c runs em_spu2_core from tap sample 1 on the fork's per-core voice sums,
both effects resumed from fx row 1's memory at cursor 739, right channel next (found by the
memory search of the scratch harness this test replaced: the only cursor and channel that make
rows 3..129 equal). At each later row the effect memory of both cores must equal the original's
after one of samples n - 2 .. n + 2 (n: the read's tap sample; the fork mixes lazily), and is
then reset to it; from row 3 on (row 2 holds the first interval's warm-up: the input filter has
no history before the tap) core 1's out, the output, must equal the fork's on every sample of
both sides.

What it proves (the fork is the emulator, not the console): for the game's mode 4 at the
gameplay levels (half-rate outputs past 16,384), core 1's effect: both reflections, the combs,
both all-pass stages, the up- and downsamplers, EVOL, and the whole two-core mix (core 0's dry
through AVOL into core 1, both masters). Three rules this window settled, each with a mutation
that must fail:
  - the all-pass stage passes on the unsaturated difference (the memory word saturates):
    EM_SPU2_MUTATE_APF_SATURATE (memory and output);
  - the upsampler's doubled taps are 16-bit, the centre's 2 x 16384 saturating to 32767:
    EM_SPU2_MUTATE_UP_CENTER (output);
  - core 1 applies its DIFF source pair (0x724, 0x728) to the opposite channels from core 0:
    EM_SPU2_MUTATE_CORE1_DIFF (memory). A cold boot's event log shows the game writing the same
    words to both cores; the fork reads core 1's back exchanged. The console's decode is unknown.
Not proven: saturation of the effect's write words beyond the all-pass, other modes.

Needs the capture and assets/spu2/effects.emrv; native arm64 macOS, about 3 s.
  python3 tools/test_spu2_core_gameplay_reference.py
"""
import json
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CAPTURE = ROOT.parent / 'extermination-decomp/build/sndpics/orig/g42_area18_area14/spu_fx_r0_130'
BIN = ROOT / 'build/spu2_core_gameplay'
EFFECTS = ROOT / 'assets/spu2/effects.emrv'
CURSOR, CHANNEL = 739, 1   # both effects at tap sample 1 (the docstring)
EVOL = 0x1999              # the stage tap's evol on every sample of the window
FIRST_ROW = 3
LINE = re.compile(r'effect memory: (\d+) of (\d+) reads differ; out: (\d+) of (\d+) samples differ')
COLUMNS = ((0, 'voices_dry'), (0, 'voices_wet'), (1, 'voices_dry'), (1, 'voices_wet'),
           (1, 'out'), (0, 'out'), (1, 'fx_return'), (0, 'fx_return'))


def table(name):
    schema = json.loads((CAPTURE / f'{name}.json').read_text())
    data = (CAPTURE / name).read_bytes()
    size, rows = schema['row_size'], struct.unpack_from('<Q', data, 48)[0]
    fields = {f['name']: f for f in schema['row_header'] + schema['spans']}
    out = []
    for r in range(rows):
        base = 256 + r * size
        row = {'ee_cycle': struct.unpack_from('<Q', data, base + fields['ee_cycle']['offset'])[0]}
        for s in schema['spans']:
            row[s['name']] = data[base + s['offset']:base + s['offset'] + s['len']]
        out.append(row)
    return out


def sample_of(ee):
    marks = (CAPTURE / 'tap.wav.marks').read_bytes()
    iop0 = struct.unpack_from('<Q', marks, 16)[0]
    recs = [struct.unpack_from('<IIQQQ', marks, 32 + 32 * i) for i in range((len(marks) - 32) // 32)]
    for a, b in zip(recs, recs[1:]):
        if a[2] <= ee < b[2]:
            return (a[3] + (ee - a[2]) * (b[3] - a[3]) / (b[2] - a[2]) - iop0) / 768
    return None


def columns(path):
    """The fork's stage taps as the test's 16 int32 columns per sample."""
    meta = json.loads((CAPTURE / 'tap.wav.stages.json').read_text())
    raw = (CAPTURE / 'tap.wav.stages').read_bytes()[meta['header_bytes']:]
    rec = meta['record_bytes']
    offset = {(f['core'], f['stage']): f['offset'] for f in meta['fields']}
    picks = [offset[c] + 4 * side for c in COLUMNS for side in (0, 1)]
    out = bytearray()
    for base in range(0, len(raw) - rec + 1, rec):
        out += b''.join(raw[base + p:base + p + 4] for p in picks)
    path.write_bytes(out)


def build(name, flags=()):
    out = BIN / name
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off', *flags,
                    '-Isrc', 'tests/spu2_core_gameplay.c', 'src/game/em_spu2_core.c',
                    'src/game/em_spu2_effects.c', 'src/game/em_spu2_reverb.c', 'src/game/em_spu2_dsp.c',
                    '-o', str(out)], cwd=ROOT, check=True)
    return out


def main():
    for need in (EFFECTS, CAPTURE / 'fx.tbl', CAPTURE / 'tap.wav.stages'):
        if not need.exists():
            sys.exit(f'FAIL: {need} missing (see the docstring)')
    BIN.mkdir(parents=True, exist_ok=True)
    cols = BIN / 'columns.bin'
    columns(cols)
    lines = []
    for r, row in enumerate(table('fx.tbl')):
        n = sample_of(row['ee_cycle'])
        if n is None:
            continue
        areas = []
        for c in (0, 1):
            area = BIN / f'fx{c}_{r}.bin'
            area.write_bytes(row[f'fx{c}'])
            areas.append(str(area))
        lines.append(f'{r} {int(n) - 1} {areas[0]} {areas[1]}')
    rows = BIN / 'rows.txt'
    rows.write_text('\n'.join(lines) + '\n')
    args = [str(EFFECTS), str(cols), str(rows), str(CURSOR), str(CHANNEL), hex(EVOL), str(FIRST_ROW)]
    failures = []
    for name, flags in (('model', []), ('apf-saturate', ['-DEM_SPU2_MUTATE_APF_SATURATE']),
                        ('up-center', ['-DEM_SPU2_MUTATE_UP_CENTER']),
                        ('core1-diff', ['-DEM_SPU2_MUTATE_CORE1_DIFF'])):
        res = subprocess.run([str(build(f'spu2_core_gameplay_{name}', flags)), *args], cwd=ROOT,
                             capture_output=True, text=True)
        m = LINE.search(res.stdout)
        print(f'{name}: ' + (m.group(0) if m else (res.stdout + res.stderr).strip()[-300:]))
        if not m or int(m.group(2)) < 120 or int(m.group(4)) < 200000:
            failures.append(f'{name}: no result')
            continue
        mem, out = int(m.group(1)), int(m.group(3))
        if name == 'model' and (mem or out):
            failures.append('the stage differs from the original')
        if name == 'apf-saturate' and not (mem and out):
            failures.append('the saturated all-pass pass-through was not caught')
        if name == 'up-center' and not out:
            failures.append('the exact doubled centre tap was not caught')
        if name == 'core1-diff' and not mem:
            failures.append('core 1 decoded as core 0 was not caught')
    if failures:
        print('FAIL: ' + '; '.join(failures))
        return 1
    print('PASS: the two-core stage equals the original on AREA18 gameplay (effect memory of both cores '
          'at every read, the output on every sample)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
