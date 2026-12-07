#!/usr/bin/env python3
"""Lane LASTSTATES: a checkpoint search over a creatures_capture job's policy parameters on the ORIGINAL
(docs/FINISH_LINE.md section 31; K17 .. K20).

creatures_capture.py plays one job straight from the title (LOAD GAME of the port's start card, control,
the closed-loop policy). Some states need the policy's moment or distances tuned (the heavy beast's jump
aside needs the beast within 15 units while the player runs away at gait 3): this tool opens the same
session once, saves a fork checkpoint at control (checkpoint_save; DebugServer 0.4.0 canonical blocks: a
restore then a run equals the straight run, decomp docs/PCSX2_FORK.md), and for each candidate restores
it, plays the job's policy with the candidate's overrides with the job loop's exact pad timing
(creatures_capture.run: row f set before step f - shift), and stops when `goal` holds for a record
(+4 / +5 values) or after `play` ticks. A found candidate is then made a creatures_capture job (its
parameters in the job) and captured straight; that capture, not this search, is the evidence.

Scratch only: nothing is kept (no tables); the session's folder is under the port's build/laststates/.

Usage (port root; native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv):
  ../extermination-decomp/.venv/bin/python tools/laststates_scout.py <job> '<json list of override dicts>' \
      [--goal +5=7] [--play N]
"""
import json, os, shutil, struct, sys, tempfile, time
from pathlib import Path
PORT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PORT / 'tools'))
import creatures_capture as cc  # noqa: E402
fa2, rgr = cc.fa2, cc.rgr
POOL, REC = cc.POOL, cc.REC


def main():
    job, cands = sys.argv[1], json.loads(sys.argv[2])
    goal = sys.argv[sys.argv.index('--goal') + 1] if '--goal' in sys.argv else '+5=7'
    dead = goal == 'dead'               # a record at +4 2 with HP +0x34 0 (a death)
    goff, gval = (4, 2) if dead else (int(goal[1:].split('=')[0], 0), int(goal.split('=')[1], 0))
    base = dict(cc.JOBS[job])
    if '--play' in sys.argv:
        base['play'] = int(sys.argv[sys.argv.index('--play') + 1])
    work = PORT / 'build/laststates/scout'
    work.mkdir(parents=True, exist_ok=True)
    tmp = Path(tempfile.mkdtemp(prefix='ls_', dir=work))
    card = fa2.card_for(base['card'], tmp)
    scratch = tmp / 'session'
    scratch.mkdir()
    results = []
    every = int(os.environ.get('LS_EVERY', '0'))
    try:
        with rgr.GuidedSession(rgr.TITLE, scratch, card, 'replay', blocks='canonical') as s:
            c = s._client
            r = fa2.Run(s, tmp)
            r.boot_load()
            c.call('checkpoint_save', name='ctl', timeout=60)
            print(f'control at tick {c.call("state").get("tick")}', flush=True)
            for ci, ov in enumerate(cands):
                if ci:
                    c.call('checkpoint_restore', name='ctl', timeout=60)
                spec = dict(base, **ov)
                pol = cc.POLICIES[spec['policy']](spec)
                shift = fa2.LATENCY - 1 - spec.get('delay', 0)
                hit, t0, k, mins = None, time.time(), 0, {}
                for k in range(spec['play'] + shift):
                    f = k + shift
                    if 0 <= f < spec['play']:
                        b, lx, ly = pol.row(s, f)
                    else:
                        b, lx, ly = 0, 128, 128
                    s.step(1, buttons=b, lx=0x7F if lx == 128 else lx, ly=0x7F if ly == 128 else ly)
                    if every and k % every == 0:
                        ph = s.read(cc.P, 8)
                        px, py, pz = cc.f3(s, 0x00810350)
                        near = []
                        for i in spec['records']:
                            h = s.read(POOL + i * REC, 8)
                            x, y, z = cc.f3(s, POOL + i * REC + 0xB0)
                            near.append((i, h[0], h[4], h[5], h[6], round(((x - px) ** 2 + (z - pz) ** 2) ** 0.5, 1),
                                         struct.unpack('<h', s.read(POOL + i * REC + 0x34, 4)[:2])[0]))
                        print(f'    k {k}: pad {b:#x} {lx} {ly} player +4 {ph[4]} +5 {ph[5]} '
                              f'({px:.1f}, {py:.1f}, {pz:.1f}) gait {s.read(cc.GAIT, 4)[0]} '
                              f'hp {struct.unpack("<f", s.read(0x008104D0, 4))[0]:.0f} '
                              f'inf {struct.unpack("<f", s.read(0x008104D8, 4))[0]:.0f} {near}', flush=True)
                    g = s.read(cc.GAIT, 4)[0]
                    for i in spec['records']:
                        h = s.read(POOL + i * REC, 8)
                        if h[5] == 2 and h[0]:     # the stalk (K17): the closest approach, and at gait 3
                            dd = struct.unpack('<f', s.read(POOL + i * REC + 0x1F0 + 0x5C, 4))[0]
                            mins['stalk'] = min(mins.get('stalk', 1e9), round(dd, 1))
                            if g == 3:
                                mins['gait3'] = min(mins.get('gait3', 1e9), round(dd, 1))
                                if dd <= 15.0:
                                    import math
                                    ex, _, ez = cc.f3(s, POOL + i * REC + 0xB0)
                                    eh = struct.unpack('<f', s.read(POOL + i * REC + 0xC4, 4))[0]
                                    px, _, pz = cc.f3(s, 0x00810360)
                                    ph_ = struct.unpack('<f', s.read(0x00810374, 4))[0]
                                    brg = math.atan2(px - ex, pz - ez)
                                    w = lambda a: round(math.degrees((a + math.pi) % (2 * math.pi) - math.pi), 1)
                                    print(f'    G3 k {k} [{i}] +6 {h[6]} d {dd:.1f} cone {w(brg - eh)} '
                                          f'heading diff {w(ph_ - eh)} 7F {s.read(POOL + i * REC + 0x1F0 + 0x7C, 4)[3]}',
                                          flush=True)
                        if h[0] and h[goff] == gval and (not dead or s.read(POOL + i * REC + 0x34, 4)[:2] == b'\0\0'):
                            hit = (k, i)
                            break
                    if hit or struct.unpack('<f', s.read(0x008104D0, 4))[0] <= 0.0:
                        break
                hp = struct.unpack('<f', s.read(0x008104D0, 4))[0]
                res = dict(cand=ov, hit=hit, ticks=k, health=round(hp, 1), mins=mins, secs=round(time.time() - t0, 1))
                results.append(res)
                print('RESULT', json.dumps(res), flush=True)
                if hit and '--all' not in sys.argv:
                    break
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print('SUMMARY', json.dumps(results), flush=True)


if __name__ == '__main__':
    main()
