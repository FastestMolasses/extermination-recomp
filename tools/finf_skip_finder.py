#!/usr/bin/env python3
"""Lane FIN-F: the port-side fail-stop finder for skipping story scenes with START (docs/FINISH_LINE.md
C08). A discovery tool, not evidence.

Each case plays ONE kept guided take from its own start card (tools/guided_chain.py's machinery: the
take's pad, rand() words, clocks, drive / loader / bank replay; the chain is registered here as
`finf_<take>`), headless, with the cutscene-skip fixture (src/game/em_opening_control_test.c):
EM_SKIP_SCENE=N presses START EM_SKIP_DELAY frames after the N-th rise of 0x70003B91 to 1 after the
load accepts a skip (3B91 == 1 and the transition substate 0, 001AE6B0's rule), and the run quits
EM_SKIP_RUN frames after control returns (the take's pad goes on after the skip; it no longer fits the
skipped game, so the frames after control are a fault check, not a route). Per case the log's
fixture lines (every rise, the press, the promotion, control, the story bytes at control and at the
end, PASS / FAIL) and every fault line.

Usage (port root, native arm64 macOS; build/extermination first):
  python3 tools/finf_skip_finder.py <take> <scene> <delay>[,<delay>...] [--run N]
  python3 tools/finf_skip_finder.py g46_area17_ramp 1 10,60,200
  python3 tools/finf_skip_finder.py --cards g46,g74 1 10,100   # LOAD GAME of each card, a neutral pad
Output: build/guided_chain/finf_<take>_<scene>_<delay>/ (run.log; disc-derived: never committed).
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import guided_chain as gc  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]


def chain_for(take):
    """(card, route) of a take: its own start card gNN and the route set its chain uses."""
    for _card, route, takes in gc.CHAINS.values():
        if take in takes:
            return take.split('_')[0], gc.take_route(route, take)
    sys.exit(f'finf_skip_finder: {take} is in no chain of tools/guided_chain.py')


def case(take, scene, delay, run_after):
    card, route = chain_for(take)
    name = f'finf_{take}_{scene}_{delay}'
    gc.CHAINS[name] = (card, route, (take,))
    args = [name, '--name', name, '--set', f'EM_SKIP_SCENE={scene}', '--set', f'EM_SKIP_DELAY={delay}',
            '--set', f'EM_SKIP_RUN={run_after}']
    try:
        gc.main(args)
    except SystemExit:
        pass
    log = (gc.OUT / name / 'run.log').read_text(errors='replace').splitlines()
    keep = [ln for ln in log if ln.startswith(('cutscene skip', 'skip state')) or
            gc.mrb.FAULT.search(ln) and 'block ' not in ln]
    verdict = 'PASS' if any('cutscene skip test: PASS' in ln for ln in log) else \
        'FAIL' if any('FAIL' in ln for ln in keep) else 'NO-PRESS'
    return name, verdict, keep


def card_case(card, scene, delay, run_after, frames=3000):
    """A LOAD GAME of the start card <card> with a neutral pad: the scene the load starts (an arrival)
    or none. Returns (name, verdict, fixture and fault lines)."""
    import os, subprocess
    name = f'finf_card_{card}_{scene}_{delay}'
    work = gc.OUT / name
    work.mkdir(parents=True, exist_ok=True)
    (work / 'pad.ema').write_text(f'EMA1 1 {frames} 1\n0 0 128 128\n')
    env = {k: v for k, v in os.environ.items() if not k.startswith('EM_')}
    env.update(gc.mrb.HOST)
    env.update(EM_START_AT=card, EM_START_AT_PAD=str(work / 'pad.ema'), EM_SKIP_SCENE=str(scene),
               EM_SKIP_DELAY=str(delay), EM_SKIP_RUN=str(run_after))
    import time
    t0 = time.time()
    with open(work / 'run.log', 'w') as lf:
        pr = subprocess.Popen([str(gc.mrb.BIN)], cwd=ROOT, env=env, stdout=lf, stderr=subprocess.STDOUT)
        try:
            # the port keeps running after its pad script ends: stop it there (or at a fault, or 10 min)
            while pr.poll() is None:
                time.sleep(0.5)
                text = (work / 'run.log').read_text(errors='replace')
                if 'block at the pad end' in text or 'cutscene skip test:' in text or \
                        gc.mrb.FAULT.search(text) or time.time() - t0 > 600:
                    time.sleep(0.5)
                    break
        finally:
            if pr.poll() is None:
                pr.terminate()
                pr.wait(10)
    log = (work / 'run.log').read_text(errors='replace').splitlines()
    keep = [ln for ln in log if ln.startswith(('cutscene skip', 'skip state')) or
            gc.mrb.FAULT.search(ln) and 'block ' not in ln]
    verdict = 'PASS' if any('cutscene skip test: PASS' in ln for ln in log) else \
        'FAIL' if any('FAIL' in ln or gc.mrb.FAULT.search(ln) for ln in keep) else 'NO-PRESS'
    return name, verdict, keep


def main(argv):
    if argv[:1] == ['--cards']:
        # --cards c1,c2,... scene delay[,delay]: LOAD GAME of each card, a neutral pad
        from concurrent.futures import ThreadPoolExecutor
        cards, scene, delays = argv[1].split(','), int(argv[2]), [int(d) for d in argv[3].split(',')]
        jobs = [(c, d) for c in cards for d in delays]
        with ThreadPoolExecutor(max_workers=4) as pool:
            for name, verdict, keep in pool.map(lambda j: card_case(j[0], scene, j[1], 300), jobs):
                rises = sum('begins at frame' in ln for ln in keep)
                ctrl = next((ln.split('control at frame')[1].split(',')[0] for ln in keep if 'control at frame' in ln), '')
                print(f'== {name}: {verdict} (rises {rises}{", control" + ctrl if ctrl else ""})', flush=True)
                for ln in keep:
                    if verdict == 'FAIL' and not ln.startswith('skip sample'):
                        print('   ', re.sub(r'\s+', ' ', ln)[:220])
        return 0
    pos = [a for a in argv if not a.startswith('--')]
    run_after = int(argv[argv.index('--run') + 1]) if '--run' in argv else 600
    if '--run' in argv:
        pos.remove(str(run_after))
    take, scene, delays = pos[0], int(pos[1]), [int(d) for d in pos[2].split(',')]
    for d in delays:
        name, verdict, keep = case(take, scene, d, run_after)
        print(f'== {name}: {verdict}')
        for ln in keep:
            if not ln.startswith('skip sample'):
                print('   ', re.sub(r'\s+', ' ', ln)[:220])
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
