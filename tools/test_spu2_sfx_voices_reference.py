#!/usr/bin/env python3
"""The port's SFX voices against the ORIGINAL's per-core voice sums and envelopes on the fork
(docs/SPU2_OUTPUT.md "The envelope steps first", "Loops, releases and the sustain"; FINISH_LINE.md
section 33 step 4).

Captures (tools/capture_sound_original.py <take> R0 R1 --spu --iop-ticks --events --event-reads
--stages; decomp build/sndpics/orig/..., kept recordings):
  - g02_area11 rows 0..1500 (spu_reads_r0_1500): 25 s of AREA11 play from the take's start, both
    cores (its first 250 rows are the earlier spu_reads_r0_250);
  - g46_area17_ramp rows 230..600 (spu_reads_r230_600): AREA17 after its bank loads (rows 0..230
    DMA the banks into SPU2 memory, so the window starts after them: its spu2_ram_R0.bin holds the
    samples it plays), with three looping samples and 20 key-offs;
  - g42_area18_area14 rows 200..600 (spu_reads_r200_600, lane SOUND-7): AREA18, its ENVX reads only
    (core 0 carries the music and core 1 two loops keyed before the window, so neither sum is ever
    free of voices the model cannot know): five rate-14 releases (ADSR2 0x5FCE, a step every 8
    samples) and six SFX voices that play on past their loop ends (the fork's endx events).
The event log (--event-reads) names every register write, key and ENVX read.

tests/spu2_sfx_voices.c drives the port's SFX driver (em_sfx_driver_apply, the SPU2 side of the
live SFX producer) with the commands the event log rebuilds (VOL 1, ADSR 3, the sample 5 at SSA,
PITCH 6, KON 0xA, KOFF 0xB, EON 0xC from VMIXEL; each from the tap sample it takes effect in), over
the samples the registry exporter decodes from the capture's SPU2 memory, and renders the core
buses (em_sfx_driver_render_bus) one frame per tap sample. Each core's dry and wet sums must equal
the fork's voices_dry / voices_wet, and every voice's envelope the driver's ENVX reads (each the
state after the sample before the read). Left out: core 0's stream voices 0..3 (the stream
backend's; test_spu2_stream_voices_reference.py) and voices sounding from before the window: a
core's sum is compared only where each of them is known silent (from a zero ENVX read to its next
key-on), and their reads are dropped.

Mutations that must fail: the envelope stepping after the sample it scales
(EM_SFX_MUTATE_ENV_LATE, the port before 2026-12-07's lane SOUND-5); the rate counter emptied at
the decay-to-sustain change (EM_SFX_MUTATE_SUSTAIN_FRESH, the port before lane SOUND-6): the first
rate-0x7F sustain step then comes 32,768 samples after the sustain starts, not 30,720; the rate
counter kept at a key-off (EM_SFX_MUTATE_KOFF_CARRY; only AREA18's slow releases can see it, so
each mutation must be caught by some window, not by every one).

What it proves (the fork is the emulator, not the console): the ADPCM decode, Gaussian, ADSR
(exponential attack, exponential decay, the rate-0x7F sustain steps, linear releases), the
non-loop end, volumes, the EON changes and the per-core buses, for 17 + 11 samples at 15 + 13
pitch values.
Not here: a looping voice playing past its loop end (no voice in either window reaches it), the
command timing (compare_sound_ticks.py and the IOP tick phase).

Needs the captures; native arm64 macOS, about 3 s.
  python3 tools/test_spu2_sfx_voices_reference.py
  SFX_VOICES_DEBUG=1 on the binary prints its first differences
"""
import json
import re
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import export_sfx_registry as registry  # noqa: E402

ORIG = ROOT.parent / 'extermination-decomp/build/sndpics/orig'
# (title, capture, what it compares): 'samples' = both cores' voice sums and every ENVX read;
# 'reads' = the ENVX reads only (a window whose cores are never free of voices the model cannot know:
# AREA18's music on core 0 and two loops on core 1 keyed before the window).
WINDOWS = (('g02 rows 0..1500 (AREA11)', ORIG / 'g02_area11/spu_reads_r0_1500', 'samples'),
           ('g46 rows 230..600 (AREA17)', ORIG / 'g46_area17_ramp/spu_reads_r230_600', 'samples'),
           # AREA18's rate-14 releases (ADSR2 0x5FCE: a step every 8 samples, five key-offs) and six
           # SFX voices playing on past their loop ends
           ('g42 rows 200..600 (AREA18)', ORIG / 'g42_area18_area14/spu_reads_r200_600', 'reads'))
BIN = ROOT / 'build/spu2_sfx_voices'
LINE = re.compile(r'voices: (\d+) of (\d+) samples differ \(first -?\d+\); envx: (\d+) of (\d+) reads differ'
                  r'.*; core 0 (\d+) of (\d+), core 1 (\d+) of (\d+)')
COLUMNS = ((0, 'voices_dry'), (0, 'voices_wet'), (1, 'voices_dry'), (1, 'voices_wet'),
           (1, 'out'), (0, 'out'), (1, 'fx_return'), (0, 'fx_return'))
WRITE, READ, KEY_ON, KEY_OFF = 0, 1, 2, 3
FIELDS = {0: 'VOLL', 2: 'VOLR', 4: 'PITCH', 6: 'ADSR1', 8: 'ADSR2'}


def events(capture):
    data = (capture / 'tap.wav.events').read_bytes()
    return list(struct.iter_unpack('<IIBBBBHH', data[64:64 + (len(data) - 64) // 16 * 16]))


def voice_register(reg):
    """(core, voice, field) of a voice register write (SPU2 offsets), else None."""
    core, low = reg >> 10, reg & 0x3FF
    if core > 1:
        return None
    if low < 0x180 and low & 0xF in FIELDS:
        return core, low >> 4, FIELDS[low & 0xF]
    if 0x1C0 <= low < 0x1C0 + 24 * 0xC and (low - 0x1C0) % 0xC in (0, 2):
        return core, (low - 0x1C0) // 0xC, 'SSAH' if (low - 0x1C0) % 0xC == 0 else 'SSAL'
    return None


def decode(ram, address):
    """The sample at SPU2 word address: (pcm, loop start frame or None, body)."""
    base, blocks, loop = address * 2, 0, None
    while True:
        flags = ram[base + 16 * blocks + 1]
        if flags & 4 and loop is None:
            loop = blocks
        blocks += 1
        if flags & 1:
            break
    repeat = ram[base + 16 * (blocks - 1) + 1] & 2
    pcm, body = registry.sample_pcm(ram[base:base + 16 * blocks], loop if repeat else None)
    return pcm, (loop * 28 if repeat else None), body or []


STREAM_VOICES = range(4)               # core 0's voices 0..3: the stream backend's (IOP_STREAM.md)
VMIX = {0x188: ('L', 0, 0), 0x18A: ('L', 0, 16), 0x190: ('R', 0, 0), 0x192: ('R', 0, 16),
        0x18C: ('EL', 0, 0), 0x18E: ('EL', 0, 16), 0x194: ('ER', 0, 0), 0x196: ('ER', 0, 16)}


def vmix(reg):
    """(kind, core, shift) of a VMIX register write, else None."""
    hit = VMIX.get(reg & 0x3FF) if reg >> 10 <= 1 else None
    return (hit[0], reg >> 10, hit[2]) if hit else None


def prepare(capture):
    """The window's commands, ENVX reads, samples and columns into BIN; returns its coverage."""
    ram = (capture / 'spu2_ram_R0.bin').read_bytes()
    regs = (capture / 'spu2_regs_R0.bin').read_bytes()
    mix = {}
    for reg in VMIX:
        for core in (0, 1):
            kind, _, shift = vmix(reg | core << 10)
            mix[kind, core] = mix.get((kind, core), 0) | struct.unpack_from('<H', regs, reg | core << 10)[0] << shift
    for core in (0, 1):                 # the driver sums every voice dry
        sfx = 0xFFFFFF & ~(0xF if core == 0 else 0)
        if mix['L', core] & sfx != sfx or mix['R', core] & sfx != sfx:
            sys.exit(f'FAIL: core {core} VMIXL/R {mix["L", core]:06X}/{mix["R", core]:06X}: not every SFX voice dry')

    def eon():
        return (mix['EL', 0] | mix['EL', 1] << 24) & ~0xF

    state, samples, commands, reads = {}, {}, [(0, 0xC, 0, eon() & 0xFFFFFF, eon() >> 24)], []
    first_read, keyed, zero_reads, stream_keys = {}, set(), {}, []
    for sample, _, kind, core, voice, _, reg, value in events(capture):
        if kind == WRITE:
            hit = vmix(reg)
            if hit:
                k, c, shift = hit
                mix[k, c] = mix[k, c] & ~(0xFFFF << shift) | value << shift
                if k == 'EL':
                    commands.append((sample, 0xC, 0, eon() & 0xFFFFFF, eon() >> 24))
                continue
            hit = voice_register(reg)
            if not hit or hit[0] == 0 and hit[1] in STREAM_VOICES:
                continue
            c, v, field = hit
            st, index = state.setdefault((c, v), {}), 24 * c + v
            st[field] = value
            if field in ('VOLL', 'VOLR'):
                commands.append((sample, 1, index, st.get('VOLL', 0), st.get('VOLR', 0)))
            elif field in ('ADSR1', 'ADSR2'):
                commands.append((sample, 3, index, st.get('ADSR1', 0), st.get('ADSR2', 0)))
            elif field == 'PITCH':
                commands.append((sample, 6, index, value, 0))
            elif field == 'SSAL':           # the game writes the high word, then the low
                address = st.get('SSAH', 0) << 16 | value
                if address not in samples:
                    samples[address] = (len(samples), *decode(ram, address))
                commands.append((sample, 5, index, samples[address][0], 0))
        elif kind in (KEY_ON, KEY_OFF) and core <= 1:
            index = 24 * core + voice
            if core == 0 and voice in STREAM_VOICES:
                if kind == KEY_ON:
                    stream_keys.append(sample)
                continue
            if kind == KEY_ON:
                keyed.add(index)
            mask = 1 << index
            commands.append((sample, 0xA if kind == KEY_ON else 0xB, 0, mask & 0xFFFFFF, mask >> 24))
        elif kind == READ and reg >> 10 <= 1 and reg & 0x3FF < 0x180 and reg & 0xF == 0xA:
            index = 24 * (reg >> 10) + ((reg & 0x3FF) >> 4)
            first_read.setdefault(index, (sample, value, index in keyed))
            if value == 0:
                zero_reads.setdefault(index, []).append(sample)
            reads.append((sample, index, value))
    # The voices the model cannot know: the stream voices, and voices sounding at the window's
    # start (their first ENVX read nonzero before any key-on). A core's sum is compared only
    # where each of them is known silent: from a zero read until the next key-on.
    foreign = {index for index, (_, value, was_keyed) in first_read.items() if value and not was_keyed}
    blocked = {0: [], 1: []}
    for index in sorted(foreign | {v for v in STREAM_VOICES}):
        zeros = zero_reads.get(index, [])
        silent = next((z for z in zeros), None)
        blocked[index // 24].append((0, silent if silent is not None else 1 << 40))
        if index in STREAM_VOICES:
            for key in stream_keys:
                after = next((z for z in zeros if z > key), None)
                blocked[0].append((key, after if after is not None else 1 << 40))
    meta = json.loads((capture / 'tap.wav.stages.json').read_text())
    rec = meta['record_bytes']
    stages = (capture / 'tap.wav.stages').read_bytes()[meta['header_bytes']:]
    count = len(stages) // rec
    offset = {(f['core'], f['stage']): f['offset'] for f in meta['fields']}
    table = np.frombuffer(stages, dtype=np.uint8, count=count * rec).reshape(count, rec)
    picks = [offset[c] + 4 * side + byte for c in COLUMNS for side in (0, 1) for byte in range(4)]
    (BIN / 'columns.bin').write_bytes(np.ascontiguousarray(table[:, picks]).tobytes())
    ranges = []
    for core in (0, 1):
        at = 0
        for a, b in sorted(blocked[core]) + [(count, count)]:
            if a > at:
                ranges.append((core, at, min(a, count)))
            at = max(at, b)
    # a voice sounding from before the window is never compared: its reads go too
    reads = [r for r in reads if r[1] not in foreign and r[1] not in STREAM_VOICES]
    # register writes first, then the sample's KOFF, then its KON (the fork's order)
    order = {1: 0, 3: 0, 5: 0, 6: 0, 0xC: 0, 0xB: 1, 0xA: 2}
    commands.sort(key=lambda c: (c[0], order[c[1]]))
    (BIN / 'commands.txt').write_text(''.join(' '.join(map(str, c)) + '\n' for c in commands))
    (BIN / 'reads.txt').write_text(''.join(f'{s} {v} {x}\n' for s, v, x in reads))
    (BIN / 'ranges.txt').write_text(''.join(f'{c} {a} {b}\n' for c, a, b in ranges))
    out = bytearray(struct.pack('<I', len(samples)))
    for _, pcm, loop, body in sorted(samples.values()):
        out += struct.pack('<III', len(pcm), 0xFFFFFFFF if loop is None else loop, len(pcm) + len(body))
        out += struct.pack(f'<{len(pcm) + len(body)}h', *pcm, *body)
    (BIN / 'samples.bin').write_bytes(out)
    keys = [c for c in commands if c[1] in (0xA, 0xB)]
    return dict(samples=len(samples), loops=sum(1 for _, _, loop, _ in samples.values() if loop is not None),
                pitches=len({c[3] for c in commands if c[1] == 6}),
                key_ons=sum(1 for c in keys if c[1] == 0xA), key_offs=sum(1 for c in keys if c[1] == 0xB),
                foreign=sorted(foreign), ranges=ranges)


MUTATIONS = (('model', []), ('env-late', ['-DEM_SFX_MUTATE_ENV_LATE']),
             ('sustain-fresh', ['-DEM_SFX_MUTATE_SUSTAIN_FRESH']),
             ('koff-carry', ['-DEM_SFX_MUTATE_KOFF_CARRY']))


def build(name, flags=()):
    out = BIN / name
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off', *flags,
                    '-Isrc', 'tests/spu2_sfx_voices.c', 'src/game/em_sfx_bank.c', '-o', str(out)],
                   cwd=ROOT, check=True)
    return out


def main():
    for _, capture, _ in WINDOWS:
        for need in ('tap.wav.events', 'tap.wav.stages', 'spu2_ram_R0.bin', 'spu2_regs_R0.bin'):
            if not (capture / need).exists():
                sys.exit(f'FAIL: {capture / need} missing (see the docstring)')
    BIN.mkdir(parents=True, exist_ok=True)
    binaries = {name: build(f'spu2_sfx_voices_{name}', flags) for name, flags in MUTATIONS}
    failures, caught = [], set()
    for title, capture, kind in WINDOWS:
        cover = prepare(capture)
        print(f'{title}: {cover["samples"]} samples ({cover["loops"]} looping), {cover["pitches"]} pitches, '
              f'{cover["key_ons"]} key-ons, {cover["key_offs"]} key-offs; left out: voices {cover["foreign"]}')
        args = [str(BIN / 'samples.bin'), str(BIN / 'commands.txt'), str(BIN / 'columns.bin'),
                str(BIN / 'ranges.txt'), str(BIN / 'reads.txt')]
        for name, _ in MUTATIONS:
            res = subprocess.run([str(binaries[name]), *args], cwd=ROOT, capture_output=True, text=True)
            m = LINE.search(res.stdout)
            print(f'  {name}: ' + (m.group(0) if m else (res.stdout + res.stderr).strip()[-300:]))
            if not m or int(m.group(2)) < (400000 if kind == 'samples' else 0) or int(m.group(4)) < 20000:
                failures.append(f'{title} {name}: no result')
                continue
            differ = int(m.group(1)) + int(m.group(3))
            if name == 'model' and differ:
                failures.append(f'{title}: the SFX voices differ from the original')
            if name != 'model' and differ:
                caught.add(name)
    # every mutation must be caught by some window (koff-carry only by AREA18's slow releases)
    failures += [f'{name} was caught by no window' for name, _ in MUTATIONS[1:] if name not in caught]
    if failures:
        print('FAIL: ' + '; '.join(failures))
        return 1
    print('PASS: the port\'s SFX voices equal both cores\' voice sums and envelopes over AREA11 and AREA17, '
          'and every envelope read over AREA18 (slow releases, loop passes); every mutation caught')
    return 0


if __name__ == '__main__':
    sys.exit(main())
