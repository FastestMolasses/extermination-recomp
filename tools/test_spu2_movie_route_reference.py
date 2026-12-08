#!/usr/bin/env python3
"""The movie's sound through the port's two-core stage against the ORIGINAL's output on the fork
(docs/SPU2_OUTPUT.md "The startup and movie routing"; FINISH_LINE.md section 33 step 4).

Capture: tools/capture_spu2_voice.py boot_movie (decomp build/fork_refs/spu2_voice/boot_movie; a
kept recording): a cold boot on the fork with the audio tap, pcsx2-agent 0.12's event log and
per-core stage taps from the first step: the initialization (both masters 0), the attract E900
movie played out (160.5 s), the master mute at its tail and the restore, then the interactive
title, 187.4 s in all.

What the capture shows (checked here, not assumed):
  - the movie's sound is core 1's sound data input (its ADMA, 0x1B0 bit 1 on core 1, BVOL 0x7FFF;
    MMIX 0xFFCC on both cores from the movie wrapper on: MIN dry, not MINE, so no reverb), core 0
    and every voice silent until the title;
  - the input as the tap shows it before BVOL is the port's decoded PCM (build/movie_test --pcm
    over assets/startup/intro.mov) times 0x7FFF, floored, frame k at one tap sample + k, except
    the PCM's first 6,144 frames (12 x 512), which the original plays as zeros;
  - both masters go 0 -> 0x3FFF as the movie starts, 0 at its tail (the wrapper's mute, 4,093
    samples before the ADMA stops) and 0x3FFF again before the title; each MVOL write lands from
    its own event-log sample.

tests/spu2_movie_route.c runs em_spu2_core (em_spu2_core_step_input) from tap sample 0 with the
event log's MMIX, ATTR, MVOL, EVOL, AVOL, BVOL and ADMA writes, no voices, and the movie's PCM on
core 1's input while its ADMA runs, up to the title's first key-on; its output must equal the
fork's core 1 out (the tap.wav) on every sample.

The 0x7FFF is the sound driver's record volume (its channel-1 callback mixes the PCM into the
input; docs/IOP_STREAM.md "The PCM input path", proven on this capture by make
test-iop-pcm-input), so the stage takes the input as the records mix it (x 0x7FFF, floored).

Mutations that must fail: the decoder's PCM on the input as it is (unscaled: the stage applying
no 0x7FFF of its own, as since lane SOUND-10) and the masters held at 0x3FFF through the tail's
mute (no-mute).

Needs the capture and assets/startup/intro.mov; native arm64 macOS, about 30 s (the stage file
is 2.7 GB; its columns are cached in build/spu2_movie_route/).
  python3 tools/test_spu2_movie_route_reference.py
"""
import re
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
CAPTURE = ROOT.parent / 'extermination-decomp/build/fork_refs/spu2_voice/boot_movie'
MOVIE = ROOT / 'assets/startup/intro.mov'
EFFECTS = ROOT / 'assets/spu2/effects.emrv'
BIN = ROOT / 'build/spu2_movie_route'
LINE = re.compile(r'movie: (\d+) of (\d+) samples differ \(first -?\d+\); (\d+) sounding')
WRITE, KEY_ON = 0, 2
STAGES = ('input_raw', 'input', 'ext', 'voices_dry', 'voices_wet', 'dry', 'fx_in', 'fx_down', 'fx_half_in',
          'fx_half_out', 'fx_out', 'fx_return', 'out_pre', 'out', 'mvol', 'evol', 'avol', 'bvol', 'mode')


def events():
    data = (CAPTURE / 'tap.wav.events').read_bytes()
    dt = np.dtype([('s', '<u4'), ('cyc', '<u4'), ('k', 'u1'), ('c', 'u1'), ('v', 'u1'), ('p', 'u1'),
                   ('reg', '<u2'), ('val', '<u2')])
    return np.frombuffer(data[64:64 + (len(data) - 64) // 16 * 16], dtype=dt)


def modeled(reg):
    low = reg & 0x3FF if reg < 0x760 else None
    if low in (0x198, 0x19A, 0x1B0):
        return True
    return 0x760 <= reg < 0x7B0 and (reg - 0x760) % 0x28 < 0x10


def columns(end):
    """Core 1's input_raw and out, core 0's out and voices, cached (int32 per side)."""
    cache = BIN / 'columns.npy'
    if cache.exists() and np.load(cache, mmap_mode='r').shape[0] == end:
        return np.load(cache)
    a = np.memmap(CAPTURE / 'tap.wav.stages', dtype='<i4', mode='r', offset=64).reshape(-1, 76)
    pick = []
    for core, stage in ((1, 'input_raw'), (1, 'out'), (0, 'out'), (0, 'voices_dry'), (1, 'voices_dry')):
        k = core * 38 + STAGES.index(stage) * 2
        pick += [k, k + 1]
    cols = np.ascontiguousarray(a[:end, pick])
    np.save(cache, cols)
    return cols


def pcm_frames():
    out = BIN / 'intro_pcm.raw'
    tool = ROOT / 'build/movie_test'
    subprocess.run(['cc', '-Wall', '-Wextra', '-Werror', '-Isrc', 'tests/movie_test.m',
                    'src/platform/mac/em_movie_mac.m', '-framework', 'Foundation', '-framework', 'AVFoundation',
                    '-framework', 'CoreMedia', '-framework', 'CoreVideo', '-o', str(tool)], cwd=ROOT, check=True)
    subprocess.run([str(tool), '--pcm', str(MOVIE), '0', str(out)], cwd=ROOT, check=True)
    return np.fromfile(out, dtype='<i2').reshape(-1, 2).astype(np.int64)


def build(name, flags=()):
    out = BIN / name
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off', *flags, '-Isrc',
                    'tests/spu2_movie_route.c', 'src/game/em_spu2_core.c', 'src/game/em_spu2_reverb.c',
                    'src/game/em_spu2_effects.c', 'src/game/em_spu2_dsp.c', '-o', str(out)], cwd=ROOT, check=True)
    return out


def main():
    for need in (CAPTURE / 'tap.wav.events', CAPTURE / 'tap.wav.stages', MOVIE, EFFECTS):
        if not need.exists():
            sys.exit(f'FAIL: {need} missing (see the docstring)')
    BIN.mkdir(parents=True, exist_ok=True)
    ev = events()
    end = int(ev['s'][ev['k'] == KEY_ON][0])          # the title's first key-on
    cols = columns(end)
    if np.any(cols[:, 4:]):
        sys.exit('FAIL: core 0 or a voice sounds before the title (not a movie-only window)')
    raw = cols[:, 0:2].astype(np.int64)
    pcm = pcm_frames()
    scaled = (pcm * 0x7FFF) >> 15
    # the PCM's place: the first nonzero input sample, then a 32-frame match further on
    s1 = int(np.nonzero(np.any(raw != 0, axis=1))[0][0])
    probe = raw[s1 + 64:s1 + 96]
    hits = [j for j in np.nonzero(scaled[:, 0] == probe[0, 0])[0]
            if j + 32 <= len(scaled) and np.array_equal(scaled[j:j + 32], probe)]
    if len(hits) != 1:
        sys.exit(f'FAIL: the movie PCM is not found once in core 1\'s input ({len(hits)} places)')
    first = s1 + 64 - int(hits[0])
    silent = s1 - first
    writes = [(int(e['s']), int(e['reg']), int(e['val'])) for e in ev
              if e['k'] == WRITE and int(e['s']) < end and modeled(int(e['reg']))]
    adma = [(s, v) for s, r, v in writes if r == 0x5B0]
    on, off = adma[0][0], adma[-1][0]
    if [v for _, v in adma] != [2, 0]:
        sys.exit(f'FAIL: core 1\'s ADMA is not one start and one stop: {adma}')
    k = np.arange(len(raw)) - first
    want = np.zeros_like(raw)
    live = (k >= silent) & (k < len(pcm)) & (np.arange(len(raw)) >= on) & (np.arange(len(raw)) < off)
    want[live] = scaled[k[live]]
    bad = int(np.count_nonzero(np.any(want != raw, axis=1)))
    print(f'input: the movie PCM x 0x7FFF from tap sample {first} (frame 0), the first {silent} frames '
          f'silent, ADMA {on}..{off}: {bad} samples differ')
    if bad:
        sys.exit('FAIL: core 1\'s input is not the movie PCM as stated')
    scaled.astype('<i2').tofile(BIN / 'intro_input.raw')     # the records' mix (x 0x7FFF, floored)
    (BIN / 'writes.txt').write_text(''.join(f'{s} {r:x} {v:x}\n' for s, r, v in writes))
    (BIN / 'writes_no_mute.txt').write_text(''.join(
        f'{s} {r:x} {v:x}\n' for s, r, v in writes
        if not (0x760 <= r < 0x7B0 and (r - 0x760) % 0x28 < 4 and v == 0 and s > on)))
    cols[:, 2:4].astype('<i4').tofile(BIN / 'out.bin')
    failures = []
    stage = build('spu2_movie_route')
    for name, ifile, wfile in (('model', 'intro_input.raw', 'writes.txt'),
                               ('unscaled', 'intro_pcm.raw', 'writes.txt'),
                               ('no-mute', 'intro_input.raw', 'writes_no_mute.txt')):
        res = subprocess.run([str(stage), str(EFFECTS), str(BIN / ifile),
                              str(BIN / wfile), str(first), str(silent), str(BIN / 'out.bin')],
                             cwd=ROOT, capture_output=True, text=True)
        m = LINE.search(res.stdout)
        print(f'{name}: ' + (m.group(0) if m else (res.stdout + res.stderr).strip()[-300:]))
        if not m or int(m.group(2)) < 8_000_000 or int(m.group(3)) < 7_000_000:
            failures.append(f'{name}: no result')
            continue
        if name == 'model' and int(m.group(1)):
            failures.append('the movie route differs from the original')
        if name != 'model' and not int(m.group(1)):
            failures.append(f'the {name} mutation was not caught')
    if failures:
        print('FAIL: ' + '; '.join(failures))
        return 1
    print('PASS: the movie\'s sound through the stage equals the original\'s output over the E900 boot')
    return 0


if __name__ == '__main__':
    sys.exit(main())
