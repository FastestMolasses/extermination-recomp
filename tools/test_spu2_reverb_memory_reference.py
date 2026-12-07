#!/usr/bin/env python3
"""The reverb model against the ORIGINAL's effect memory (docs/SPU2_OUTPUT.md "Step 3: the
effect memory"; FINISH_LINE.md section 33 step 3).

The fork writes the SPU2's effect work area in its local memory (tools/capture_spu2_ram.py:
decomp build/fork_refs/spu2_regs/boot_ram, a cold boot read at ticks 2000, 2001 and 2002 of
the title, when no voice sounds and core 0's effect is running on what it holds). For each
interval tests/spu2_reverb_memory.c runs the model (em_spu2_reverb with the original's mode-4
settings from tools/export_spu2_effects.py) over the first read's core 0 area with a zero
input, searching the cursor and the channel phase (the fork's cursor is not readable), and
the area must equal the next read word for word. The chain is checked too: 802 frames
(401 steps) from cursor 3908 on the left channel end the first interval at cursor 4309 on
the left channel, where the second interval's 801 frames start (the fork mixes 799..802
samples per vsync: its agent/docs/EXACTNESS.md AUD-02).

What it proves: on this data every word of the area is -1, 0 or 1 (the decayed tail's
rounding cycle), so the match proves the effect's addresses relative to the cursor, the
half-rate alternation and the rounding (signs and floors) of its products and sums as the
original's settings drive it, not the coefficients' magnitudes or saturation. Not proven here: the input path (the downsampling filter and
vLIN / vRIN, the input being zero), the output path (the upsampling filter, EVOL) and the
mix around it. The fork is the emulator, not the console.

Needs assets/spu2/effects.emrv (python3 tools/export_spu2_effects.py) and the capture; native
arm64 macOS, about 6 s.
  python3 tools/test_spu2_reverb_memory_reference.py
"""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CAPTURE = ROOT.parent / 'extermination-decomp/build/fork_refs/spu2_regs/boot_ram'
EFFECTS = ROOT / 'assets/spu2/effects.emrv'
BIN = ROOT / 'build/spu2_reverb_memory/spu2_reverb_memory'
INTERVALS = ((2000, 2001, 802, 3908), (2001, 2002, 801, 3908 + 401))
LINE = re.compile(r'(\d+) words changed in the original; model (\d+) frames from cursor (\d+) phase (\d+): (\d+) differ')


def main():
    for need in (EFFECTS, CAPTURE / 'spu2_ram_02000.bin'):
        if not need.exists():
            sys.exit(f'FAIL: {need} missing (see the docstring)')
    BIN.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off', '-Isrc',
                    'tests/spu2_reverb_memory.c', 'src/game/em_spu2_effects.c', 'src/game/em_spu2_reverb.c',
                    'src/game/em_spu2_dsp.c', '-o', str(BIN)], cwd=ROOT, check=True)
    failures = []
    for a, b, frames, cursor in INTERVALS:
        out = subprocess.run([str(BIN), str(EFFECTS), str(CAPTURE / f'spu2_ram_{a:05d}.bin'),
                              str(CAPTURE / f'spu2_ram_{b:05d}.bin'), str(frames)],
                             cwd=ROOT, capture_output=True, text=True)
        m = LINE.search(out.stdout)
        print(f'ticks {a}->{b}: ' + (out.stdout.strip() or out.stderr.strip()))
        if out.returncode or not m:
            failures.append(f'{a}->{b}: no result')
        elif int(m.group(5)) != 0 or int(m.group(1)) == 0:
            failures.append(f'{a}->{b}: {m.group(5)} words differ')
        elif int(m.group(3)) != cursor or int(m.group(4)) != 0:
            failures.append(f'{a}->{b}: cursor {m.group(3)} phase {m.group(4)}, expected {cursor} phase 0')
    if failures:
        for f in failures:
            print('FAIL: ' + f)
        sys.exit(1)
    print('spu2 reverb memory: PASS (the model equals the original\'s core 0 effect memory word for word '
          'over two title intervals)')


if __name__ == '__main__':
    main()
