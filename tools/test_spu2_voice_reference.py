#!/usr/bin/env python3
"""The SPU2 voice path against the ORIGINAL's mixed output (docs/SPU2_OUTPUT.md "Voice path";
FINISH_LINE.md section 33).

The capture (tools/capture_spu2_voice.py title_cursor: decomp build/fork_refs/spu2_voice/
title_cursor) holds the fork's audio tap over the title while the cursor sound plays alone
(the fork's `activity`: 0 voices before, 2 during, 0 after), the commands every RPC 0x64
exchange sent (xchg.tbl), the driver's wakes (iop_tick.tbl) and the SPU2 local memory before
the key-on. The test takes the last key-on's voices and their pitch, ADSR, volume and start
address from the exchange, places the driver wake that applied it on the tap's sample axis
(the marks: EE : IOP cycles 8 : 1, 768 IOP cycles per sample) and runs tests/spu2_voice_capture.c
(em_spu2_voice over the memory image, the voices summed into core 0's bus, core 0's master
volume, core 1's AVOL and master volume), searching the key-on sample in the 16 samples after
the wake. Every sample of both sides must equal the tap over the window before the sound's
own effect return arrives (1,900 samples).

Mutations that must fail: the ADPCM prediction without its rounding (the port's exporters'
rule), and the interpolation window one sample earlier (samples i-1..i+2).

What it proves (the fork is the emulator, not the console): the ADPCM decode, the Gaussian
interpolation and its window, the voice volume, the voice sum and the master / AVOL / master
chain with their floors, as the fork mixes them, for one non-looping voice at pitch 0xEB3 with
an envelope that is at full level from the first sounding sample. Not proven: the envelope's
curves (the attack ends inside the sample's silent first block), the non-loop end, loops,
sweeps, other pitches, the effect path.

Needs the capture; native arm64 macOS, about 2 s.
  python3 tools/test_spu2_voice_reference.py
"""
import json
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CAPTURE = ROOT.parent / 'extermination-decomp/build/fork_refs/spu2_voice/title_cursor'
BIN = ROOT / 'build/spu2_voice'
COUNT = 1900
LINE = re.compile(r'key-on at tap sample (\d+), (\d+) samples x 2 sides, (\d+) differ')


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


def last_key_on():
    params, found = {}, None
    for row in table('xchg.tbl'):
        bank, count = struct.unpack_from('<ii', row['lib'], 0x3C)
        q = row['queue'][bank * 0x1000:]
        for k in range(max(0, min(count, 255))):
            c, v, a, b = struct.unpack_from('<4I', q, 16 * k)
            if c in (1, 3, 5, 6):
                params.setdefault(v, {})[c] = (a, b)
            elif c == 0xA:
                mask = (a & 0xFFFFFF) | (b & 0xFFFFFF) << 24
                voices = [i for i in range(48) if mask >> i & 1]
                found = (row['ee_cycle'], voices, [dict(params[i]) for i in voices])
    return found


def sample_of(ee):
    marks = (CAPTURE / 'tap.wav.marks').read_bytes()
    iop0 = struct.unpack_from('<Q', marks, 16)[0]
    recs = [struct.unpack_from('<IIQQQ', marks, 32 + 32 * i) for i in range((len(marks) - 32) // 32)]
    for a, b in zip(recs, recs[1:]):
        if a[2] <= ee < b[2]:
            iop = a[3] + (ee - a[2]) * (b[3] - a[3]) / (b[2] - a[2])
            return (iop - iop0) / 768
    raise ValueError('outside the tap')


def build(name, flags=()):
    out = BIN / name
    BIN.mkdir(parents=True, exist_ok=True)
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off',
                    '-fsanitize=address,undefined', *flags, '-Isrc', 'tests/spu2_voice_capture.c',
                    'src/game/em_spu2_voice.c', 'src/game/em_spu2_dsp.c', '-o', str(out)], cwd=ROOT, check=True)
    return out


def run(binary, args):
    out = subprocess.run([str(binary), *args], cwd=ROOT, capture_output=True, text=True)
    m = LINE.search(out.stdout)
    return (out.stdout.strip() or out.stderr.strip()), m


def main():
    for need in ('spu2_ram_T0.bin', 'tap.wav', 'tap.wav.marks', 'xchg.tbl', 'iop_tick.tbl'):
        if not (CAPTURE / need).exists():
            sys.exit(f'FAIL: {CAPTURE / need} missing (tools/capture_spu2_voice.py title_cursor)')
    ee, voices, p = last_key_on()
    if any(q != p[0] for q in p):
        sys.exit(f'FAIL: the key-on\'s voices {voices} differ: {p}')
    wake = next(r['ee_cycle'] for r in table('iop_tick.tbl') if r['ee_cycle'] > ee)
    first = int(sample_of(wake))
    pitch, vol, ssa, adsr = p[0][6][0], p[0][1], p[0][5][0], p[0][3]
    args = [str(CAPTURE / 'spu2_ram_T0.bin'), str(CAPTURE / 'tap.wav'), str(first), str(first + 16), str(COUNT),
            hex(ssa), hex(pitch), hex(adsr[0]), hex(adsr[1]), hex(vol[0]), hex(vol[1]), str(len(voices))]
    print(f'key-on of voices {voices} applied by the driver wake at tap sample {first}')
    text, m = run(build('spu2_voice_capture'), args)
    print('model:', text)
    failures = []
    if not m or int(m.group(3)) != 0:
        failures.append('the model differs from the tap')
    for name, flag in (('round', '-DEM_SPU2_MUTATE_ADPCM_ROUND'), ('window', '-DEM_SPU2_MUTATE_WINDOW')):
        text, m = run(build(f'spu2_voice_capture_{name}', [flag]), args)
        print(f'mutation {name}:', text)
        if not m or int(m.group(3)) == 0:
            failures.append(f'mutation {name} was not caught')
    # The live SFX path: the registry exporter's decode of the same sample from the capture's
    # memory, rendered by the port's own driver (em_sfx_driver_render), plus the core chain.
    ram = (CAPTURE / 'spu2_ram_T0.bin').read_bytes()
    end = ssa
    while not ram[end + 1] & 1:
        end += 16
    raw = ram[ssa:end + 16]
    sys.path.insert(0, str(ROOT / 'tools'))
    import export_sfx_registry as registry
    live = build_live()
    for name, decoded in (('live', registry.sample_pcm(raw, None)[0]), ('live, truncating decode', truncated(raw))):
        pcm = BIN / ('live.pcm' if name == 'live' else 'live_truncated.pcm')
        pcm.write_bytes(struct.pack(f'<{len(decoded)}h', *decoded))
        text, m = run(live, [str(pcm), *args[1:5], *args[6:]])
        print(f'{name}:', text)
        if name == 'live' and (not m or int(m.group(3)) != 0):
            failures.append('the live SFX path differs from the tap')
        if name != 'live' and (not m or int(m.group(3)) == 0):
            failures.append('the truncating decode was not caught on the live path')
    if failures:
        print('FAIL: ' + '; '.join(failures))
        return 1
    print('PASS: spu2 voice path and the live SFX path equal the original\'s mixed output over the isolated voice')
    return 0


def truncated(raw):
    """Mutation: the decode the exporters used until 2026-12-07 (the prediction truncated)."""
    coefs = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))
    h1 = h2 = 0
    out = []
    for at in range(0, len(raw), 16):
        shift, (c1, c2) = raw[at] & 15, coefs[raw[at] >> 4]
        for i in range(28):
            nib = raw[at + 2 + (i >> 1)] >> (4 * (i & 1)) & 15
            nib -= 16 if nib > 7 else 0
            v = max(-32768, min(32767, (nib << (12 - shift)) + ((h1 * c1 + h2 * c2) >> 6)))
            h2, h1 = h1, v
            out.append(v)
    return out


def build_live():
    out = BIN / 'spu2_live_capture'
    BIN.mkdir(parents=True, exist_ok=True)
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off',
                    '-fsanitize=address,undefined', '-Isrc', 'tests/spu2_live_capture.c',
                    'src/game/em_sfx_bank.c', '-o', str(out)], cwd=ROOT, check=True)
    return out


if __name__ == '__main__':
    sys.exit(main())
