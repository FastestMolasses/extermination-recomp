#!/usr/bin/env python3
"""ORIGINAL capture of isolated title voices for the SPU2 voice and core stages
(docs/SPU2_OUTPUT.md "Step 3", FINISH_LINE.md section 33 S01 and L09 item 8).

A cold boot of the disc on the fork (fixed RTC, hidden, under the run lock build/.pcsx2.lock,
slot 1 holding the port's start save g74, as tools/capture_spu2_ram.py), stepped to the
interactive title (fina2_capture's test: task +8 == 2, +9 == 2, no fade). During the title no
voice sounds (0 voices on), so a menu sound played there is the only voice in the mix. The job
presses `presses` (pad word, tick from the interactive title) and records, from tick T0 to T1:

- the fork's audio tap (tap.wav, tap.wav.marks: the mixed 48 kHz output after the master
  volume, with the EE and IOP cycle and sample index at every vsync; agent/docs/FORMATS.md 5);
- `fx`, a watch table at every main-loop top: both cores' effect work areas (core 0 short
  words 0x0FC810..0x0FFFFF, core 1 0x0CC810..0x0CFFFF: the original initialization's ESA/EEA),
  the EE reply block D_002817C0 (0x200: the driver's status as the EE sees it);
- `xchg`, at 001152D8's call of the RPC 0x64 exchange (0x001157B4): both EE queue banks
  D_0027F7C0 (the commands {command, voice, a, b} the exchange sends) and the library block;
- `iop_tick`, at the driver thread's per-wake routine SNDN2DRV +0x328 (IOP_STREAM.md "What was
  read"): the ring (+0x66C0, 0x1000), its counts (+0x3490..+0x34AF) and the status block
  (+0x44B0, 0x200: the previous wake's ENVX & 0x7FFF per voice, then the cursors). The row's
  EE cycle places each wake on the tap's sample axis through the marks (EE : IOP = 8 : 1,
  768 IOP cycles per sample);
- the whole SPU2 local memory at T0 and T1 (spu2_ram_T0.bin / _T1.bin: the voices' ADPCM),
  and the fork's `activity` (voices on per core) at every tick (probe.json).

The `boot` job (boot_movie) instead taps from the session's first step, with pcsx2-agent 0.12's
event log and per-core stage taps (tap.wav.events, tap.wav.stages), no effect-area table, and
the registers as last written at T1 (spu2_regs_T1.bin); T0 is the interactive title.

Output decomp build/fork_refs/spu2_voice/<job>/ (kept forever; disc-derived sound memory and
audio: never committed). A capture is never overwritten.

Usage (port root, native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv):
  ../extermination-decomp/.venv/bin/python tools/capture_spu2_voice.py <job>
  ../extermination-decomp/.venv/bin/python tools/capture_spu2_voice.py --list
"""
import json
import os
import shutil
import struct
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fina2_capture as f2  # noqa: E402

session = f2.rgr.session
OUT = f2.DECOMP / 'build/fork_refs/spu2_voice'
EXCHANGE_PC = 0x001157B4
IRX = 0x56330
IOP_TICK_PC = IRX + 0x328
FX_SPANS = [dict(name='fx0', src='spu2', addr=hex(0x0FC810 * 2), len=(0x100000 - 0x0FC810) * 2),
            dict(name='fx1', src='spu2', addr=hex(0x0CC810 * 2), len=(0x0D0000 - 0x0CC810) * 2),
            dict(name='counter', src='ee', addr='0x70003B64', len=4),
            dict(name='reply', src='ee', addr='0x002817C0', len=0x200)]
XCHG_SPANS = [dict(name='counter', src='ee', addr='0x70003B64', len=4),
              dict(name='lib', src='ee', addr='0x0027F740', len=0x50),
              dict(name='queue', src='ee', addr='0x0027F7C0', len=0x2000)]
IOP_SPANS = [dict(name='counts', src='iop', addr=hex(IRX + 0x3490), len=0x20),
             dict(name='ring', src='iop', addr=hex(IRX + 0x66C0), len=0x1000),
             dict(name='status', src='iop', addr=hex(IRX + 0x44B0), len=0x200)]

# job: (T0, T1, [(tick, button), ...]) with ticks from the interactive title
JOBS = {
    # DOWN to LOAD GAME, then UP back to NEW GAME: two cursor sounds, 180 ticks apart
    'title_cursor': dict(t0=60, t1=460, presses=[(70, 'DOWN'), (250, 'UP')]),
    # the boot itself, tap from the session's first step (pcsx2-agent 0.12 event log and stage
    # taps): the initialization, the Sony / Deep Space screens' startup sounds, the attract E900
    # movie played out (no press) with its sound and the wrapper's master mute / restore, then
    # the interactive title for t1 ticks (SPU2_OUTPUT.md "The startup and movie routing")
    'boot_movie': dict(boot=True, t0=0, t1=120, presses=[]),
}
EVENTS = ['write', 'key_on', 'key_off', 'endx', 'env_zero', 'end', 'vsync']


def run(job):
    spec = JOBS[job]
    out = OUT / job
    if out.exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    out.mkdir(parents=True)
    tmp, over = boot_cards()
    info = dict(job=job, spec=spec, activity={})
    press = {t: b for t, b in spec['presses']}
    with session.ForkSession(None, log_dir=out / 'session', boundary_timeout=900.0, ini_overrides=over,
                             label='capture_spu2_voice') as s:
        c = s._client
        r = f2.Run(s, out)
        r.look()
        if spec.get('boot'):
            info['tap_start'] = c.call('audio_tap', action='start', path='spu2voice/tap.wav',
                                       events=EVENTS, stages=True)
            c.call('table_add', name='xchg', path='spu2voice/xchg.tbl',
                   trigger={'pc': EXCHANGE_PC, 'cpu': 'ee'}, spans=XCHG_SPANS)
            c.call('table_add', name='iop_tick', path='spu2voice/iop_tick.tbl',
                   trigger={'pc': IOP_TICK_PC, 'cpu': 'iop'}, spans=IOP_SPANS)
        r.wait(r.title, 'the boot title (interactive)')
        info['title_step'] = r.n
        t = 0
        hold = 0
        while t <= spec['t1']:
            if t == spec['t0'] and not spec.get('boot'):
                (out / f'spu2_ram_T0.bin').write_bytes(c.read(0, 0x200000, space='spu2'))
                info['tap_start'] = c.call('audio_tap', action='start', path='spu2voice/tap.wav')
                c.call('table_add', name='fx', path='spu2voice/fx.tbl', trigger='tick', spans=FX_SPANS)
                c.call('table_add', name='xchg', path='spu2voice/xchg.tbl',
                       trigger={'pc': EXCHANGE_PC, 'cpu': 'ee'}, spans=XCHG_SPANS)
                c.call('table_add', name='iop_tick', path='spu2voice/iop_tick.tbl',
                       trigger={'pc': IOP_TICK_PC, 'cpu': 'iop'}, spans=IOP_SPANS)
            if t in press:
                hold = 2
                button = press[t]
            if spec['t0'] <= t:
                info['activity'][t] = c.call('activity').get('spu2')
            if hold:
                s.step(1, buttons=[button])
                hold -= 1
            else:
                s.step(1)
            t += 1
        info['tap_stop'] = c.call('audio_tap', action='stop')
        for name in (('xchg', 'iop_tick') if spec.get('boot') else ('fx', 'xchg', 'iop_tick')):
            c.call('table_remove', name=name)
        (out / 'spu2_ram_T1.bin').write_bytes(c.read(0, 0x200000, space='spu2'))
        (out / 'spu2_regs_T1.bin').write_bytes(c.read(0x1F900000, 0x800, space='iop'))
        for name in ('tap.wav', 'tap.wav.marks', 'tap.wav.events', 'tap.wav.stages', 'tap.wav.stages.json',
                     'fx.tbl', 'fx.tbl.json', 'xchg.tbl', 'xchg.tbl.json', 'iop_tick.tbl', 'iop_tick.tbl.json'):
            if (s.root / 'spu2voice' / name).exists():
                shutil.move(str(s.root / 'spu2voice' / name), out / name)
        info['identity'] = s.identity
    shutil.rmtree(tmp)
    (out / 'probe.json').write_text(json.dumps(info, indent=1, default=str))
    print(json.dumps(info['tap_stop']))


def boot_cards():
    tmp = Path(tempfile.mkdtemp(prefix='spu2voice_'))
    cards = tmp / 'cards'
    cards.mkdir()
    shutil.copyfile(f2.card_for('g74', tmp), cards / 'Mcd001.ps2')
    return tmp, {'Folders': {'MemoryCards': str(cards)},
                 'MemoryCards': {'Slot1_Enable': 'true', 'Slot2_Enable': 'false', 'Slot1_Filename': 'Mcd001.ps2'}}


def main(argv):
    if argv == ['--list']:
        for k, v in JOBS.items():
            print(k, v)
        return 0
    for job in argv:
        run(job)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
