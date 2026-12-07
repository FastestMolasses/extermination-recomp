#!/usr/bin/env python3
"""The port's stream voices against the ORIGINAL's core 0 voice sum on the fork
(docs/SPU2_OUTPUT.md "Core 0's stream voices"; FINISH_LINE.md section 33 step 4).

Capture: tools/capture_sound_original.py g42_area18_area14 0 130 --spu --iop-ticks --events
--stages --spu-ram 0x5010:0x8000 (decomp build/sndpics/orig/g42_area18_area14/spu_stream_r0_130;
a kept recording): 2.15 s of AREA18 play from the take's start, the same machine and tap as
spu_fx_r0_130 (byte-identical tap and event log). Core 0 is silent until the window's key-on of
the music stream's two voices (core 0 voices 0 and 1, tap sample 14,816), so every voice it sums
is keyed inside the window. The stream's data is not in the event log: the driver DMAs it into
SPU2 memory (word 0x2808..0x6808: each voice's two 0x1000-word halves) through core 1's transfer
address, and spuram.tbl holds that span at every vsync.

Each DMA (a TSA write, then ATTR's transfer bits back to 0) is applied as one command at the
sample its transfer ends, with the 0x2000 bytes at its address from the first vsync row after
that sample. The rebuild is checked first: every change between two rows must lie in a DMA's
span, and each span must hold the same bytes from that row until the next DMA to it, so no
voice can read a byte the rebuild places at the wrong time.

tests/spu2_stream_voices.c then drives the stream backend's own voices (em_iop_stream.c
spu_key_on, spu_sample_bus, the libsd model's register fields) with the window's register state, the
event log's VOL writes and key-ons and the DMAs, one frame per tap sample, and the frame must
equal core 0's voices_dry on every sample. Core 0's voices_wet is 0 on every sample: its VMIXEL/R
(0xFFF0) keep voices 0..3 out of the effect, so the streams play dry only.

Mutations that must fail (the port before 2026-12-07): the truncating ADPCM prediction
(EM_IOP_MUTATE_TRUNCATE) and the decoded sample played as it is, without the Gaussian
(EM_IOP_MUTATE_NO_GAUSS). The envelope's step order (EM_IOP_MUTATE_ENV_LATE, stepping after the
sample it scales) is NOT seen here: the stream's first 1,635 samples after the key-on are silent
data, and its exponential attack (ADSR1 0x8080) and fast exponential sustain increase (ADSR2
0x808A) reach 32,767 inside them; the step-first rule is the SFX voices' measured one
(tools/test_spu2_sfx_voices_reference.py), the same SPU2 envelope.

What it proves (the fork is the emulator, not the console): the stream voices' ADPCM decode,
Gaussian at pitch 0x1000, block walk across both halves and the loop back to the start, the
attack and the volumes, over a real stream. Not here: the backend's own disc reads, buffer fills
and tick timing (the DMA's bytes and the key-on's sample come from the capture), and volume
sweeps.

Needs the capture; native arm64 macOS, about 3 s.
  python3 tools/test_spu2_stream_voices_reference.py
"""
import json
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CAPTURE = ROOT.parent / 'extermination-decomp/build/sndpics/orig/g42_area18_area14/spu_stream_r0_130'
BIN = ROOT / 'build/spu2_stream_voices'
SPAN = (0x5010, 0x8000)          # spuram.tbl's span (bytes)
DMA_BYTES = 0x2000               # one 0x1000-word half per transfer
LINE = re.compile(r'voices: (\d+) of (\d+) samples differ \(first -?\d+\); (\d+) sounding')
COLUMNS = ((0, 'voices_dry'), (0, 'voices_wet'), (1, 'voices_dry'), (1, 'voices_wet'),
           (1, 'out'), (0, 'out'), (1, 'fx_return'), (0, 'fx_return'))
WRITE, KEY_ON, KEY_OFF, VSYNC = 0, 2, 3, 7
SOURCES = ('tests/spu2_stream_voices.c', 'src/game/em_stream_lanes_original.c', 'src/game/em_sfx_bank.c',
           'src/game/em_spu2_voice.c', 'src/game/em_spu2_dsp.c')


def events():
    data = (CAPTURE / 'tap.wav.events').read_bytes()
    return list(struct.iter_unpack('<IIBBBBHH', data[64:64 + (len(data) - 64) // 16 * 16]))


def word(regs, offset):
    return struct.unpack_from('<H', regs, offset)[0]


def snapshot_rows():
    meta = json.loads((CAPTURE / 'spuram.tbl.json').read_text())
    data = (CAPTURE / 'spuram.tbl').read_bytes()
    span = meta['spans'][0]
    assert int(span['addr'], 16) == SPAN[0] and span['len'] == SPAN[1]
    size, rows = meta['row_size'], {}
    for base in range(meta['header_size'], len(data) - size + 1, size):
        vsync = struct.unpack_from('<I', data, base + 4)[0]
        rows[vsync] = data[base + span['offset']:base + span['offset'] + span['len']]
    return rows


def dmas(evs, vsync_sample, rows):
    """[(end sample, byte address, bytes)] from the TSA writes and ATTR's transfer bits."""
    out, pending = [], {}
    tsa = {}
    for sample, _, kind, _, _, _, reg, value in evs:
        if kind != WRITE or reg >> 10 > 1:
            continue
        core, low = reg >> 10, reg & 0x3FF
        if low == 0x1A8:
            tsa[core] = (value << 16) | (tsa.get(core, 0) & 0xFFFF)
        elif low == 0x1AA:
            tsa[core] = (tsa.get(core, 0) & 0xFFFF0000) | value
        elif low == 0x19A:
            if value & 0x30:
                pending[core] = tsa.get(core, 0) * 2
            elif core in pending:
                out.append((sample, pending.pop(core)))
    order = sorted(vsync_sample.items(), key=lambda kv: kv[1])
    result = []
    for end, address in out:
        if not SPAN[0] <= address <= SPAN[0] + SPAN[1] - DMA_BYTES:
            continue
        row = next((v for v, s in order if s > end), None)
        if row is None or row not in rows:
            sys.exit(f'FAIL: no vsync row after the DMA ending at {end}')
        lo = address - SPAN[0]
        result.append((end, address, row, rows[row][lo:lo + DMA_BYTES]))
    return result


def check_rebuild(transfers, rows, ram):
    """Every byte change between rows inside a transfer's span; each span stable until the next."""
    vs = sorted(rows)
    prev = ram[SPAN[0]:SPAN[0] + SPAN[1]]
    covered = {}
    for end, address, row, data in transfers:
        covered.setdefault(row, []).append(address - SPAN[0])
    for v in vs:
        cur = rows[v]
        if cur != prev:
            spans = covered.get(v, [])
            for i in range(0, SPAN[1], 2):
                if cur[i:i + 2] != prev[i:i + 2] and not any(lo <= i < lo + DMA_BYTES for lo in spans):
                    sys.exit(f'FAIL: SPU2 byte 0x{SPAN[0] + i:X} changes at vsync {v} outside every DMA')
        prev = cur
    for k, (end, address, row, data) in enumerate(transfers):
        nxt = next((t[2] for t in transfers[k + 1:] if t[1] == address), max(vs) + 1)
        lo = address - SPAN[0]
        for v in vs:
            if row <= v < nxt and rows[v][lo:lo + DMA_BYTES] != data:
                sys.exit(f'FAIL: the DMA to 0x{address:X} changes again at vsync {v}')


def prepare():
    evs = events()
    ram = (CAPTURE / 'spu2_ram_R0.bin').read_bytes()
    regs = (CAPTURE / 'spu2_regs_R0.bin').read_bytes()
    rows = snapshot_rows()
    vsync_sample = {reg: sample for sample, _, kind, _, _, _, reg, _ in evs if kind == VSYNC}
    transfers = dmas(evs, vsync_sample, rows)
    check_rebuild(transfers, rows, ram)
    commands, vol = [], {}
    for v in range(24):            # core 0's voices as the window starts
        b = v * 0x10
        vol[v] = [word(regs, b), word(regs, b + 2)]
        ssa = (word(regs, 0x1C0 + v * 0xC) << 16 | word(regs, 0x1C2 + v * 0xC)) * 2
        commands += [(0, 1, v, *vol[v]), (0, 3, v, word(regs, b + 6), word(regs, b + 8)),
                     (0, 5, v, ssa, 0), (0, 6, v, word(regs, b + 4), 0)]
    keys = 0
    for sample, _, kind, core, voice, _, reg, value in evs:
        if kind == WRITE and reg < 0x180 and reg & 0xF in (0, 2):
            vol[reg >> 4][(reg & 0xF) >> 1] = value
            commands.append((sample, 1, reg >> 4, *vol[reg >> 4]))
        elif kind == WRITE and reg < 0x180 and reg & 0xF in (4, 6, 8):
            sys.exit(f'FAIL: a core 0 voice PITCH/ADSR write at {sample} (not rebuilt)')
        elif kind == WRITE and 0x1C0 <= reg < 0x1C0 + 24 * 0xC:
            sys.exit(f'FAIL: a core 0 voice address write at {sample} (not rebuilt)')
        elif kind in (KEY_ON, KEY_OFF) and core == 0:
            commands.append((sample, 0xA if kind == KEY_ON else 0xB, voice, 0, 0))
            keys += 1
    blob = bytearray()
    for end, address, _, data in transfers:
        commands.append((end, 0x20, 0, address, DMA_BYTES))
        blob += data
    # register writes and DMAs first, then the sample's key-off, then its key-on (the fork's order)
    order = {1: 0, 3: 0, 5: 0, 6: 0, 0x20: 0, 0xB: 1, 0xA: 2}
    commands.sort(key=lambda c: (c[0], order[c[1]]))
    (BIN / 'commands.txt').write_text(''.join(' '.join(map(str, c)) + '\n' for c in commands))
    (BIN / 'spans.bin').write_bytes(blob)
    (BIN / 'ram.bin').write_bytes(ram)
    meta = json.loads((CAPTURE / 'tap.wav.stages.json').read_text())
    raw = (CAPTURE / 'tap.wav.stages').read_bytes()[meta['header_bytes']:]
    rec = meta['record_bytes']
    offset = {(f['core'], f['stage']): f['offset'] for f in meta['fields']}
    picks = [offset[c] + 4 * side for c in COLUMNS for side in (0, 1)]
    cols = bytearray()
    for base in range(0, len(raw) - rec + 1, rec):
        cols += b''.join(raw[base + p:base + p + 4] for p in picks)
    (BIN / 'columns.bin').write_bytes(cols)
    # core 0's VMIXEL/R (0xFFF0) leave voices 0..3 out of the effect: the streams are dry only
    if any(struct.unpack_from('<2i', cols, i + 8) != (0, 0) for i in range(0, len(cols), 64)):
        sys.exit('FAIL: core 0\'s wet voice sum is not silent (the streams are not dry only)')
    if (word(regs, 0x18C), word(regs, 0x194)) != (0xFFF0, 0xFFF0):
        sys.exit('FAIL: core 0\'s VMIXEL/R are not 0xFFF0 at the window\'s start')
    return len(transfers), keys


def build(name, flags=()):
    out = BIN / name
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off', *flags,
                    '-Isrc', *SOURCES, '-o', str(out)], cwd=ROOT, check=True)
    return out


def main():
    for need in ('tap.wav.events', 'tap.wav.stages', 'spu2_ram_R0.bin', 'spu2_regs_R0.bin', 'spuram.tbl'):
        if not (CAPTURE / need).exists():
            sys.exit(f'FAIL: {CAPTURE / need} missing (see the docstring)')
    BIN.mkdir(parents=True, exist_ok=True)
    transfers, keys = prepare()
    print(f'rebuild: {transfers} DMAs, {keys} keys')
    args = [str(BIN / 'ram.bin'), str(BIN / 'commands.txt'), str(BIN / 'spans.bin'), str(BIN / 'columns.bin')]
    failures = []
    for name, flags in (('model', []), ('truncate', ['-DEM_IOP_MUTATE_TRUNCATE']),
                        ('no-gauss', ['-DEM_IOP_MUTATE_NO_GAUSS'])):
        res = subprocess.run([str(build(f'spu2_stream_voices_{name}', flags)), *args], cwd=ROOT,
                             capture_output=True, text=True)
        m = LINE.search(res.stdout)
        print(f'{name}: ' + (m.group(0) if m else (res.stdout + res.stderr).strip()[-300:]))
        if not m or int(m.group(2)) < 100000 or int(m.group(3)) < 80000:
            failures.append(f'{name}: no result')
            continue
        if name == 'model' and int(m.group(1)):
            failures.append('the stream voices differ from the original')
        if name != 'model' and not int(m.group(1)):
            failures.append(f'the {name} mutation was not caught')
    if failures:
        print('FAIL: ' + '; '.join(failures))
        return 1
    print('PASS: the port\'s stream voices equal core 0\'s voice sum over AREA18')
    return 0


if __name__ == '__main__':
    sys.exit(main())
