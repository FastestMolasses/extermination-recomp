#!/usr/bin/env python3
"""ORIGINAL capture of the SPU2's local memory during the title (docs/SPU2_OUTPUT.md "Step 2";
FINISH_LINE.md section 33).

A cold boot of the disc on the fork (fixed RTC, hidden, under the run lock build/.pcsx2.lock,
slot 1 holding the port's start save g74 as in tools/boot_card_capture.py `one`), read at the
ticks in `AT`: the fork's `spu2_ram` (2 MiB) and `spu2_regs` (64 KiB at iop 0x1F900000) regions
(the fork's agent/docs/API.md "Memory"), the IOP hardware page, and `activity`'s SPU2 voices.
What the 2026-12-07 run showed: `spu2_regs` reads zero at every tick (also after a state
load), so the fork gives no register values; in local memory the areas of Sony's SPU2
Overview manual (version 6.0) section 2.3 hold only core 1's SIN(L/R) (core 0's output),
static over the read ticks, and MEMOUT, voice 1 / 3 and MEMIN stay zero; core 0's effect work
area (ESA..EEA of the original initialization) is live, changing from tick to tick.

Output decomp build/fork_refs/spu2_regs/boot_ram/ (kept forever; disc-derived sound memory:
never committed): spu2_ram_<tick>.bin, spu2_regs64k_<tick>.bin, probe.json.

`tap`: the same boot with the fork's audio tap (agent/docs/FORMATS.md section 5: the mixed
48 kHz output after the master volume, with a sample index at every vsync) from tick 1990 to
2010 and local memory read at ticks 2000..2002, into spu2_regs/boot_tap/ (tap.wav,
tap.wav.marks, spu2_ram_<tick>.bin, probe.json).

Usage (port root, native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv):
  ../extermination-decomp/.venv/bin/python tools/capture_spu2_ram.py [tap]
"""
import json
import shutil
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fina2_capture as f2  # noqa: E402

session = f2.rgr.session
OUT = f2.DECOMP / 'build/fork_refs/spu2_regs/boot_ram'
AT = (1000, 2000, 2001, 2002)


def nonzero_words(data, lo=0, hi=None):
    return sum(1 for i in range(lo, len(data) if hi is None else hi, 2) if data[i:i + 2] != b'\0\0')


def boot_cards():
    tmp = Path(tempfile.mkdtemp(prefix='spu2ram_'))
    cards = tmp / 'cards'
    cards.mkdir()
    shutil.copyfile(f2.card_for('g74', tmp), cards / 'Mcd001.ps2')
    return tmp, {'Folders': {'MemoryCards': str(cards)},
                 'MemoryCards': {'Slot1_Enable': 'true', 'Slot2_Enable': 'false', 'Slot1_Filename': 'Mcd001.ps2'}}


def tap():
    out = OUT.parent / 'boot_tap'
    if out.exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    out.mkdir(parents=True)
    tmp, over = boot_cards()
    info = {}
    with session.ForkSession(None, log_dir=out / 'session', boundary_timeout=900.0, ini_overrides=over,
                             label='capture_spu2_tap') as s:
        c = s._client
        for n in range(2011):
            if n == 1990:
                info['start'] = c.call('audio_tap', action='start', path='spu2tap/tap.wav')
            if n in (2000, 2001, 2002):
                (out / f'spu2_ram_{n:05d}.bin').write_bytes(c.read(0, 0x200000, space='spu2'))
                info[f'activity_{n}'] = c.call('activity')
            s.step(1)
        info['stop'] = c.call('audio_tap', action='stop')
        for name in ('tap.wav', 'tap.wav.marks'):
            shutil.move(str(s.root / 'spu2tap' / name), out / name)
    shutil.rmtree(tmp)
    (out / 'probe.json').write_text(json.dumps(info, indent=1, default=str))
    print(json.dumps(info['stop']))


def main():
    if sys.argv[1:] == ['tap']:
        return tap()
    if OUT.exists():
        sys.exit(f'{OUT} exists (a capture is never overwritten)')
    OUT.mkdir(parents=True)
    tmp, over = boot_cards()
    info = {}
    with session.ForkSession(None, log_dir=OUT / 'session', boundary_timeout=900.0, ini_overrides=over,
                             label='capture_spu2_ram') as s:
        c = s._client
        for n in range(max(AT) + 1):
            if n in AT:
                regs = c.read(0x1F900000, 0x10000, space='iop')
                ram = c.read(0, 0x200000, space='spu2')
                hw = c.read(0x1F800000, 0x10000, space='iop')
                (OUT / f'spu2_ram_{n:05d}.bin').write_bytes(ram)
                (OUT / f'spu2_regs64k_{n:05d}.bin').write_bytes(regs)
                info[n] = dict(regs_nonzero=nonzero_words(regs), iop_hw_nonzero=nonzero_words(hw),
                               ram_nonzero_out_area=nonzero_words(ram, 0x800, 0x4000),
                               ram_nonzero_total=sum(1 for i in range(0, len(ram), 4096)
                                                     if ram[i:i + 4096] != bytes(4096)),
                               activity=c.call('activity'))
            s.step(1)
    shutil.rmtree(tmp)
    (OUT / 'probe.json').write_text(json.dumps(info, indent=1, default=str))
    print(json.dumps({k: {kk: vv for kk, vv in v.items() if kk != 'activity'} for k, v in info.items()}))


if __name__ == '__main__':
    main()
