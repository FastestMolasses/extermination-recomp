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
    words to both cores; the fork reads core 1's back exchanged. The console's decode is unknown:
    the stage carries both (EmSpu2Core.core1_diff_exchanged; the Original default is as written,
    pending the user's review), and this test selects the fork's.
A second window, AREA11 (tools/capture_sound_original.py g02_area11 0 250 --spu --iop-ticks
--events --stages --fx; decomp build/sndpics/orig/g02_area11/spu_fx_r0_250, kept), has core 0's
effect sending (the SFX of core 0's voices) and one EVOL write inside it: 0x16 sets 0x1999 then
0x3FFF on both cores at tap samples 198,614 and 198,615 (the event log). Set before the sample
the log names, both effects' memory equals the original's at all 247 reads and the output on all
395,598 samples (cursor 14097, right channel next at tap sample 1), with EVOL applied as the
stage mixes the return (em_spu2_reverb_return): set one sample later ('evol-late') the output
differs. So an EVOL write takes effect from its event-log sample, on the return mixed there.
Not proven: saturation of the effect's write words beyond the all-pass, other modes, MVOL writes
(none in either window).

Needs the captures and assets/spu2/effects.emrv; native arm64 macOS, about 5 s.
  python3 tools/test_spu2_core_gameplay_reference.py
"""
import json
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ORIG = ROOT.parent / 'extermination-decomp/build/sndpics/orig'
BIN = ROOT / 'build/spu2_core_gameplay'
EFFECTS = ROOT / 'assets/spu2/effects.emrv'
FIRST_ROW = 3
# name, capture, cursor and channel at tap sample 1 (the docstring), EVOL at the start, its writes
WINDOWS = (
    ('area18', ORIG / 'g42_area18_area14/spu_fx_r0_130', 739, 1, 0x1999, ()),
    ('area11', ORIG / 'g02_area11/spu_fx_r0_250', 14097, 1, 0x1999, ((198614, 0x1999), (198615, 0x3FFF))),
)
LINE = re.compile(r'effect memory: (\d+) of (\d+) reads differ; out: (\d+) of (\d+) samples differ')
COLUMNS = ((0, 'voices_dry'), (0, 'voices_wet'), (1, 'voices_dry'), (1, 'voices_wet'),
           (1, 'out'), (0, 'out'), (1, 'fx_out'), (0, 'fx_out'))


def table(capture, name):
    schema = json.loads((capture / f'{name}.json').read_text())
    data = (capture / name).read_bytes()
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


def sample_of(capture, ee):
    marks = (capture / 'tap.wav.marks').read_bytes()
    iop0 = struct.unpack_from('<Q', marks, 16)[0]
    recs = [struct.unpack_from('<IIQQQ', marks, 32 + 32 * i) for i in range((len(marks) - 32) // 32)]
    for a, b in zip(recs, recs[1:]):
        if a[2] <= ee < b[2]:
            return (a[3] + (ee - a[2]) * (b[3] - a[3]) / (b[2] - a[2]) - iop0) / 768
    return None


def columns(capture, path):
    """The fork's stage taps as the test's 16 int32 columns per sample."""
    meta = json.loads((capture / 'tap.wav.stages.json').read_text())
    raw = (capture / 'tap.wav.stages').read_bytes()[meta['header_bytes']:]
    rec = meta['record_bytes']
    offset = {(f['core'], f['stage']): f['offset'] for f in meta['fields']}
    picks = [offset[c] + 4 * side for c in COLUMNS for side in (0, 1)]
    out = bytearray()
    for base in range(0, len(raw) - rec + 1, rec):
        out += b''.join(raw[base + p:base + p + 4] for p in picks)
    path.write_bytes(out)


def prepare(name, capture, writes, late=0):
    """The window's columns, rows file and EVOL schedule under BIN/name."""
    out = BIN / name
    out.mkdir(parents=True, exist_ok=True)
    columns(capture, out / 'columns.bin')
    lines = []
    for r, row in enumerate(table(capture, 'fx.tbl')):
        n = sample_of(capture, row['ee_cycle'])
        if n is None:
            continue
        areas = []
        for c in (0, 1):
            area = out / f'fx{c}_{r}.bin'
            area.write_bytes(row[f'fx{c}'])
            areas.append(str(area))
        lines.append(f'{r} {int(n) - 1} {areas[0]} {areas[1]}')
    (out / 'rows.txt').write_text('\n'.join(lines) + '\n')
    for suffix, shift in (('', 0), ('_late', 1)):
        (out / f'evol{suffix}.txt').write_text(''.join(f'{s + shift} {v}\n' for s, v in writes))
    return out


def build(name, flags=()):
    out = BIN / name
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off', *flags,
                    '-Isrc', 'tests/spu2_core_gameplay.c', 'src/game/em_spu2_core.c',
                    'src/game/em_spu2_effects.c', 'src/game/em_spu2_reverb.c', 'src/game/em_spu2_dsp.c',
                    '-o', str(out)], cwd=ROOT, check=True)
    return out


def main():
    for _, capture, *_ in WINDOWS:
        for need in (EFFECTS, capture / 'fx.tbl', capture / 'tap.wav.stages'):
            if not need.exists():
                sys.exit(f'FAIL: {need} missing (see the docstring)')
    BIN.mkdir(parents=True, exist_ok=True)
    binaries = {name: build(f'spu2_core_gameplay_{name}', flags) for name, flags in (
        ('model', []), ('apf-saturate', ['-DEM_SPU2_MUTATE_APF_SATURATE']),
        ('up-center', ['-DEM_SPU2_MUTATE_UP_CENTER']), ('core1-diff', ['-DEM_SPU2_MUTATE_CORE1_DIFF']))}
    failures = []
    for window, capture, cursor, channel, evol, writes in WINDOWS:
        out = prepare(window, capture, writes)
        runs = [(name, binary, 'evol.txt') for name, binary in binaries.items()]
        if writes:
            runs.append(('evol-late', binaries['model'], 'evol_late.txt'))
        for name, binary, schedule in runs:
            args = [str(EFFECTS), str(out / 'columns.bin'), str(out / 'rows.txt'), str(cursor), str(channel),
                    hex(evol), str(FIRST_ROW), str(out / schedule)]
            res = subprocess.run([str(binary), *args], cwd=ROOT, capture_output=True, text=True)
            m = LINE.search(res.stdout)
            print(f'{window} {name}: ' + (m.group(0) if m else (res.stdout + res.stderr).strip()[-300:]))
            if not m or int(m.group(2)) < 120 or int(m.group(4)) < 200000:
                failures.append(f'{window} {name}: no result')
                continue
            mem, diff = int(m.group(1)), int(m.group(3))
            if name == 'model' and (mem or diff):
                failures.append(f'{window}: the stage differs from the original')
            if window == 'area18' and name == 'apf-saturate' and not (mem and diff):
                failures.append('the saturated all-pass pass-through was not caught')
            if window == 'area18' and name == 'up-center' and not diff:
                failures.append('the exact doubled centre tap was not caught')
            if window == 'area18' and name == 'core1-diff' and not mem:
                failures.append('core 1 decoded as core 0 was not caught')
            if name == 'evol-late' and not diff:
                failures.append('EVOL set one sample late was not caught')
    if failures:
        print('FAIL: ' + '; '.join(failures))
        return 1
    print('PASS: the two-core stage equals the original over AREA18 and AREA11 (effect memory of both '
          'cores at every read, the output on every sample, EVOL from its write\'s sample)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
