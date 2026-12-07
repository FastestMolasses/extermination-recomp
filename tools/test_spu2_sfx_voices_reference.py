#!/usr/bin/env python3
"""The port's SFX voices against the ORIGINAL's per-core voice sums and envelopes on the fork
(docs/SPU2_OUTPUT.md "The envelope steps first"; FINISH_LINE.md section 33 step 4).

Capture: tools/capture_sound_original.py g02_area11 0 250 --spu --iop-ticks --events
--event-reads --stages (decomp build/sndpics/orig/g02_area11/spu_reads_r0_250; a kept
recording): 4.15 s of AREA11 play from the take's start. Core 1 is silent until the window's
two key-ons there (one voice at tap sample 122,667, two at 143,365), so every voice it sums is
keyed inside the window: the event log names each one's registers, keys and samples.

tests/spu2_sfx_voices.c drives the port's SFX driver (em_sfx_driver_apply, the SPU2 side of the
live SFX producer) with the commands the event log's writes and keys rebuild (VOL 1, ADSR 3,
the sample 5 at SSA, PITCH 6, KON 0xA, KOFF 0xB; each from the tap sample it takes effect in),
over the samples the registry exporter decodes from the capture's SPU2 memory, and renders the
core buses (em_sfx_driver_render_bus) one frame per tap sample. Core 1's dry and wet sums must
equal the fork's voices_dry / voices_wet on all 199,402 samples, and the 24 voices' envelopes the
driver's 24,528 ENVX reads (each the state after the sample before the read).

Mutation that must fail: the envelope stepping after the sample it scales
(EM_SFX_MUTATE_ENV_LATE, the port before 2026-12-07): voice 24's fast exponential attack (ADSR1
0x80C0) then decays one sample late, 44 ENVX reads and about 1,060 samples one LSB high.

What it proves (the fork is the emulator, not the console): the port's ADPCM decode, Gaussian,
ADSR (exponential attack, exponential decay; the sustain holds), the non-loop end, volumes and
the per-core bus
routing for these three samples and their pitches, at the sample level. Not here: the command timing
(compare_sound_ticks.py and the IOP tick phase), core 0 (its stream voices sound from before the
window), loops and releases.

Needs the capture; native arm64 macOS, about 2 s.
  python3 tools/test_spu2_sfx_voices_reference.py
"""
import json
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import export_sfx_registry as registry  # noqa: E402

CAPTURE = ROOT.parent / 'extermination-decomp/build/sndpics/orig/g02_area11/spu_reads_r0_250'
BIN = ROOT / 'build/spu2_sfx_voices'
CORE = 1
LINE = re.compile(r'voices: (\d+) of (\d+) samples differ \(first -?\d+\); envx: (\d+) of (\d+) reads differ')
COLUMNS = ((0, 'voices_dry'), (0, 'voices_wet'), (1, 'voices_dry'), (1, 'voices_wet'),
           (1, 'out'), (0, 'out'), (1, 'fx_return'), (0, 'fx_return'))
WRITE, READ, KEY_ON, KEY_OFF = 0, 1, 2, 3
FIELDS = {0: 'VOLL', 2: 'VOLR', 4: 'PITCH', 6: 'ADSR1', 8: 'ADSR2'}


def events():
    data = (CAPTURE / 'tap.wav.events').read_bytes()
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


def prepare():
    ram = (CAPTURE / 'spu2_ram_R0.bin').read_bytes()
    state, samples, commands, reads = {}, {}, [], []
    for sample, _, kind, core, voice, _, reg, value in events():
        if kind == WRITE:
            hit = voice_register(reg)
            if not hit or hit[0] != CORE:
                continue
            _, v, field = hit
            st, index = state.setdefault(v, {}), 24 * CORE + v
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
        elif kind in (KEY_ON, KEY_OFF) and core == CORE:
            mask = 1 << (24 * CORE + voice)
            commands.append((sample, 0xA if kind == KEY_ON else 0xB, 0, mask & 0xFFFFFF, mask >> 24))
        elif kind == READ and reg >> 10 == CORE and reg & 0x3FF < 0x180 and reg & 0xF == 0xA:
            reads.append((sample, 24 * CORE + ((reg & 0x3FF) >> 4), value))
    # register writes first, then the sample's KOFF, then its KON (the fork's order)
    order = {1: 0, 3: 0, 5: 0, 6: 0, 0xB: 1, 0xA: 2}
    commands.sort(key=lambda c: (c[0], order[c[1]]))
    (BIN / 'commands.txt').write_text(''.join(' '.join(map(str, c)) + '\n' for c in commands))
    (BIN / 'reads.txt').write_text(''.join(f'{s} {v} {x}\n' for s, v, x in reads))
    out = bytearray(struct.pack('<I', len(samples)))
    for _, pcm, loop, body in sorted(samples.values()):
        out += struct.pack('<III', len(pcm), 0xFFFFFFFF if loop is None else loop, len(pcm) + len(body))
        out += struct.pack(f'<{len(pcm) + len(body)}h', *pcm, *body)
    (BIN / 'samples.bin').write_bytes(out)
    meta = json.loads((CAPTURE / 'tap.wav.stages.json').read_text())
    raw = (CAPTURE / 'tap.wav.stages').read_bytes()[meta['header_bytes']:]
    rec = meta['record_bytes']
    offset = {(f['core'], f['stage']): f['offset'] for f in meta['fields']}
    picks = [offset[c] + 4 * side for c in COLUMNS for side in (0, 1)]
    cols = bytearray()
    for base in range(0, len(raw) - rec + 1, rec):
        cols += b''.join(raw[base + p:base + p + 4] for p in picks)
    (BIN / 'columns.bin').write_bytes(cols)
    return len(commands), len(reads)


def build(name, flags=()):
    out = BIN / name
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off', *flags,
                    '-Isrc', 'tests/spu2_sfx_voices.c', 'src/game/em_sfx_bank.c', '-o', str(out)],
                   cwd=ROOT, check=True)
    return out


def main():
    for need in ('tap.wav.events', 'tap.wav.stages', 'spu2_ram_R0.bin'):
        if not (CAPTURE / need).exists():
            sys.exit(f'FAIL: {CAPTURE / need} missing (see the docstring)')
    BIN.mkdir(parents=True, exist_ok=True)
    prepare()
    args = [str(BIN / 'samples.bin'), str(BIN / 'commands.txt'), str(BIN / 'columns.bin'), str(CORE),
            str(BIN / 'reads.txt')]
    failures = []
    for name, flags in (('model', []), ('env-late', ['-DEM_SFX_MUTATE_ENV_LATE'])):
        res = subprocess.run([str(build(f'spu2_sfx_voices_{name}', flags)), *args], cwd=ROOT,
                             capture_output=True, text=True)
        m = LINE.search(res.stdout)
        print(f'{name}: ' + (m.group(0) if m else (res.stdout + res.stderr).strip()[-300:]))
        if not m or int(m.group(2)) < 190000 or int(m.group(4)) < 2000:
            failures.append(f'{name}: no result')
            continue
        if name == 'model' and (int(m.group(1)) or int(m.group(3))):
            failures.append('the SFX voices differ from the original')
        if name == 'env-late' and not (int(m.group(1)) and int(m.group(3))):
            failures.append('the late envelope step was not caught')
    if failures:
        print('FAIL: ' + '; '.join(failures))
        return 1
    print('PASS: the port\'s SFX voices equal core 1\'s voice sums and envelopes over AREA11')
    return 0


if __name__ == '__main__':
    sys.exit(main())
