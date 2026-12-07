#!/usr/bin/env python3
"""ORIGINAL capture of a controller pulled out and put back (docs/FINISH_LINE.md
section 3, the Mac controller's disconnect): what libpad answers the game's pad
step 001B57E0 -> 001B5F40 each frame, read from the pad block D_00810E40 that
001B5F40 keeps (+0xC the scePadGetState word 00110B80 answered this frame,
+0x10 the negotiation phase, +0x11 the actuator flag, +0x12, +0x14 the mode id
00110E58 answered, +0x1E the actuator bytes, +0x2A the mode id the read saw)
and the six output halfwords D_00810E70..7A.

The fork has no command that unplugs a pad, so the pad's absence is its
configuration: a state launched with `[Pad1] Type=None` has no controller in
port 1 from the load on.

  present  the guided take g02's end state as recorded (a DualShock 2 in port 1):
           the reference rows
  absent   the same state with `[Pad1] Type=None`: the frames with the pad
           pulled out; the last frame saved (absent/end/, the fork's snapshot)
  back     absent/end/state.p2s launched with the pad configured again: the
           frames after it is put back, through libpad's negotiation

Hidden, the software renderer, the run lock build/.pcsx2.lock; only this
tool's own session. Output decomp build/fork_refs/pad_pull/<job>/ (kept
forever; disc-derived: never committed): ticks.json, capture.json.

Usage (port root; the decomp's venv):
  ../extermination-decomp/.venv/bin/python tools/pad_pull_capture.py present absent back
"""
import json
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fina2_capture as f2  # noqa: E402
session = f2.rgr.session
DECOMP = f2.DECOMP
OUT = DECOMP / 'build/fork_refs/pad_pull'
STATE = DECOMP / 'build/guided_play/g02_area11/end.p2s'
PAD, OUTW = 0x810E40, 0x810E70
JOBS = {
    'present': dict(state=STATE, ini={}, ticks=60),
    'absent': dict(state=STATE, ini={'Pad1': {'Type': 'None'}}, ticks=120, snap=True),
    'back': dict(state=OUT / 'absent/end/state.p2s', ini={}, ticks=240),
}


def row_of(s, n):
    blk = s.read(PAD, 0x40)
    out = s.read(OUTW, 0x0C)
    return dict(tick=n, counter=s.u32(session.FRAME_COUNTER), block=blk.hex(),
                state=struct.unpack_from('<i', blk, 0xC)[0], phase=blk[0x10], act=blk[0x11], b12=blk[0x12],
                mode=struct.unpack_from('<H', blk, 0x14)[0], mode_read=struct.unpack_from('<H', blk, 0x2A)[0],
                out=out.hex())


def run(job):
    spec = JOBS[job]
    out = OUT / job
    if out.exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    if not Path(spec['state']).exists():
        sys.exit(f'{spec["state"]} is missing')
    out.mkdir(parents=True)
    t0 = time.time()
    meta = dict(what='original capture: libpad answers with the controller pulled out / put back', job=job,
                state=str(spec['state']), ini=spec['ini'])
    ticks = []
    try:
        with session.ForkSession(str(spec['state']), log_dir=out / 'session', ini_overrides=spec['ini'] or None,
                                 label='pad_pull_capture') as s:
            meta['identity'] = s.identity
            try:
                cfg = s._client.call('config')['config']['keys']
                meta['pad_config'] = {k: v for k, v in cfg.items() if 'pad' in k.lower()}
            except Exception as e:  # noqa: BLE001  a record, not a failure
                meta['pad_config'] = dict(error=str(e))
            for n in range(spec['ticks']):
                ticks.append(row_of(s, n))
                s.step(1)
            ticks.append(row_of(s, spec['ticks']))
            if spec.get('snap'):
                meta['snapshot'] = s.snapshot(out / 'end')
            meta['ticks'] = len(ticks)
    except BaseException as e:  # noqa: BLE001  a failed job is a record
        meta['error'] = f'{type(e).__name__}: {e}'
        print('  ERROR', meta['error'], flush=True)
    meta['seconds'] = round(time.time() - t0, 1)
    (out / 'ticks.json').write_text(json.dumps(ticks, indent=0) + '\n')
    (out / 'capture.json').write_text(json.dumps(meta, indent=1, default=str) + '\n')
    print(job, 'done in', meta['seconds'], 's ->', out, flush=True)


if __name__ == '__main__':
    for j in sys.argv[1:]:
        run(j)
