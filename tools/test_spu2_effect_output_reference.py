#!/usr/bin/env python3
"""The SPU2 effect's whole loop against the ORIGINAL: its effect memory and its mixed output
(docs/SPU2_OUTPUT.md "Step 3: the output path"; FINISH_LINE.md section 33).

Capture: tools/capture_spu2_voice.py title_cursor (decomp build/fork_refs/spu2_voice/
title_cursor): core 0's effect work area at every main-loop top (fx.tbl), the fork's audio tap,
the cursor sound (two voices, effect send on) alone on the title.

tests/spu2_effect_output.c runs the core stage em_spu2_core (configured as the original's
initialization leaves it: MMIX 0x0FF0 / 0x0FFC, ATTR bit 7, AVOL 0x7FFF, masters 0x3FFF; both
effects in mode 4 from assets/spu2/effects.emrv) with core 0's effect resumed from fx row 192's
memory (cursor 468, found by the zero-input search
of tools/spu2_effect_input.py) with the voices' wet bus as test_spu2_voice_reference.py proves
it, for 165,768 frames (fx rows 192..399, 3.45 s: the whole sound, its end and the effect's decay;
row 400 is past the tap):
  - the effect memory must equal the original's at each later row word for word, after one of
    frames n - 1 .. n + 2 where n is the read's tap distance from row 192's (the fork mixes
    lazily, and on odd frames it reads between the two channels of a step: a frame off by one
    differs in that channel's four writes);
  - the tap must equal core 0's dry voices plus the effect return (one sample later than the
    call's input), clamped, through core 0's master, core 1's AVOL and core 1's master, on every
    sample of both sides from frame 40 on.
The return volume is EVOL 0x5998 on both sides: the title menu's initialization writes it
(decomp src/func_001AC480.c state 0: 0x16 on cores 0 and 1), before this capture's window;
fitted alone against the tap it is the only value that fits.

Mutations that must fail: the upsampler flooring its summed products (the model before;
EM_SPU2_MUTATE_UPSAMPLE) and the return mixed with its own sample (EM_SPU2_MUTATE_SAME_SAMPLE)
on the tap, and the downsampler flooring its summed products (EM_SPU2_MUTATE_DOWNSAMPLE) on the
memory.

What it proves (the fork is the emulator, not the console): the reverb's input downsampler,
both reflections, the combs, both all-pass stages, the output upsampler, EVOL and the return's
place in core 0's mix, for the game's mode 4 at levels up to ~5,000. Not proven: saturation
inside the effect (never reached here), other modes, core 1's effect (its area stays zero).

Needs the capture and assets/spu2/effects.emrv; native arm64 macOS, about 3 s.
  python3 tools/test_spu2_effect_output_reference.py
"""
import json
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import spu2_effect_input as E  # noqa: E402
import test_spu2_voice_reference as ref  # noqa: E402

EFFECTS = ROOT / 'assets/spu2/effects.emrv'
EVOL = 0x5998          # decomp src/func_001AC480.c state 0 (the title menu), cores 0 and 1
ROWS = range(192, 400)   # row 400 is past the tap's end
LINE = re.compile(r'effect memory: (\d+) of (\d+) reads differ; tap: (\d+) of (\d+) samples differ')


def build(name, flags=()):
    out = ref.BIN / name
    ref.BIN.mkdir(parents=True, exist_ok=True)
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off', *flags,
                    '-Isrc', 'tests/spu2_effect_output.c', 'src/game/em_spu2_core.c', 'src/game/em_spu2_effects.c',
                    'src/game/em_spu2_reverb.c', 'src/game/em_spu2_dsp.c', '-o', str(out)], cwd=ROOT, check=True)
    return out


def main():
    for need in (EFFECTS, ref.CAPTURE / 'fx.tbl', ref.CAPTURE / 'tap.wav'):
        if not need.exists():
            sys.exit(f'FAIL: {need} missing (see the docstring)')
    schema = json.loads((ref.CAPTURE / 'fx.tbl.json').read_text())
    data = (ref.CAPTURE / 'fx.tbl').read_bytes()
    span = next(s for s in schema['spans'] if s['name'] == 'fx0')
    rows = ref.table('fx.tbl')
    s0 = ref.sample_of(rows[ROWS[0]]['ee_cycle'])
    args = []
    ref.BIN.mkdir(parents=True, exist_ok=True)       # a fresh checkout: test_spu2_voice has not run yet
    for r in ROWS:
        path = ref.BIN / f'fx_row{r}.bin'
        base = 256 + r * schema['row_size'] + span['offset']
        path.write_bytes(data[base:base + 2 * E.AREA])
        if r != ROWS[0]:
            args += [str(int(ref.sample_of(rows[r]['ee_cycle']) - s0)), str(path)]
    frames = int(args[-2]) + 3
    # the wet bus and the key-on sample, as test_spu2_voice_reference.py finds them
    ee, voices, p = ref.last_key_on()
    wake = next(x['ee_cycle'] for x in ref.table('iop_tick.tbl') if x['ee_cycle'] > ee)
    first = int(ref.sample_of(wake))
    bus = ref.BIN / 'bus.bin'
    out = subprocess.run([str(ref.build('spu2_voice_capture')), str(ref.CAPTURE / 'spu2_ram_T0.bin'),
                          str(ref.CAPTURE / 'tap.wav'), str(first), str(first + 16), str(ref.COUNT),
                          hex(p[0][5][0]), hex(p[0][6][0]), hex(p[0][3][0]), hex(p[0][3][1]),
                          hex(p[0][1][0]), hex(p[0][1][1]), str(len(voices))],
                         cwd=ROOT, env={'EM_SPU2_BUS_OUT': str(bus)}, capture_output=True, text=True).stdout
    key_on = int(ref.LINE.search(out).group(1))
    common = [str(EFFECTS), str(ref.BIN / f'fx_row{ROWS[0]}.bin'), str(bus), str(ref.CAPTURE / 'tap.wav'),
              str(key_on), str(E.CURSOR), str(E.OFFSET), hex(EVOL), str(frames), *args]
    failures = []
    for name, flags in (('model', []), ('upsample', ['-DEM_SPU2_MUTATE_UPSAMPLE']),
                        ('downsample', ['-DEM_SPU2_MUTATE_DOWNSAMPLE']),
                        ('same-sample', ['-DEM_SPU2_MUTATE_SAME_SAMPLE'])):
        res = subprocess.run([str(build(f'spu2_effect_output_{name}', flags)), *common], cwd=ROOT,
                             capture_output=True, text=True)
        m = LINE.search(res.stdout)
        print(f'{name}: ' + (m.group(0) if m else (res.stdout + res.stderr).strip()[-300:]))
        if not m or int(m.group(2)) != len(ROWS) - 1:
            failures.append(f'{name}: no result')
            continue
        mem, taps = int(m.group(1)), int(m.group(3))
        if name == 'model' and (mem or taps or int(m.group(4)) < 36000):
            failures.append('the model differs from the original')
        if name == 'upsample' and not taps:
            failures.append('the floored upsampler was not caught')
        if name == 'downsample' and not mem:
            failures.append('the floored downsampler was not caught')
        if name == 'same-sample' and not taps:
            failures.append('the return without its one-sample latency was not caught')
    # The live SFX producer: the registry exporter's decode of the capture's sample, rendered by
    # the port's own driver into the stage's buses (em_sfx_driver_render_bus), must be the
    # model's bus, so the stage above runs on what the live path would feed it.
    ram = (ref.CAPTURE / 'spu2_ram_T0.bin').read_bytes()
    ssa = p[0][5][0]
    end = ssa
    while not ram[end + 1] & 1:
        end += 16
    import export_sfx_registry as registry
    decoded = registry.sample_pcm(ram[ssa:end + 16], None)[0]
    pcm = ref.BIN / 'live.pcm'
    pcm.write_bytes(struct.pack(f'<{len(decoded)}h', *decoded))
    live_bus = ref.BIN / 'live_bus.bin'
    binary = ref.BIN / 'spu2_live_bus'
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off',
                    '-fsanitize=address,undefined', '-Isrc', 'tests/spu2_live_bus.c', 'src/game/em_sfx_bank.c',
                    '-o', str(binary)], cwd=ROOT, check=True)
    eon = sum(1 << v for v in voices)
    res = subprocess.run([str(binary), str(pcm), str(live_bus), str(bus.stat().st_size // 4), hex(p[0][6][0]),
                          hex(p[0][3][0]), hex(p[0][3][1]), hex(p[0][1][0]), hex(p[0][1][1]),
                          hex(eon & 0xFFFFFF), hex(eon >> 24), *map(str, voices)],
                         cwd=ROOT, capture_output=True, text=True)
    print('live: ' + (res.stdout + res.stderr).strip()[-200:])
    if res.returncode:
        failures.append('the live buses route wrongly')
    elif live_bus.read_bytes() != bus.read_bytes():
        a, b = live_bus.read_bytes(), bus.read_bytes()
        first = next(i for i in range(0, min(len(a), len(b)), 4) if a[i:i + 4] != b[i:i + 4]) // 4
        failures.append(f'the live SFX bus differs from the model\'s (first frame {first})')
    else:
        print(f'live: the SFX driver\'s core 0 bus equals the model\'s on all {bus.stat().st_size // 4} frames')
    if failures:
        print('FAIL: ' + '; '.join(failures))
        return 1
    print(f'PASS: the effect (mode 4, EVOL {EVOL:#x}) equals the original\'s effect memory at {len(ROWS) - 1} '
          f'reads and its mixed output over {frames} frames')
    return 0


if __name__ == '__main__':
    sys.exit(main())
