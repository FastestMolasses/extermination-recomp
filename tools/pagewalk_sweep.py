#!/usr/bin/env python3
"""Lane PAGEWALK: the drawn card sweep (docs/FINISH_LINE.md L15, section 21). A discovery tool, never
evidence.

Almost every comparison run sets EM_NO_RENDER, so a fault only the drawing path can raise (the frame
close's chain page walk, the GS model, the owners' draw methods) stays hidden from them. This sweep
loads each start card (EM_START_AT, a LOAD GAME of build/start_saves/<card>) headless WITH the picture
drawn (no EM_NO_RENDER), plays a neutral pad for N frames (default 3000) from control and records how
the run ended: the pad's end, a fault line, an exit, or the time cap. Since lane PAGEWALK a fail-stop
in a headless run reports "em_scene: FAULT ... (fail-stop)" and exits with status 1 (em_scene_bindings,
main.c), so no case idles until the cap.

Usage (port root, native arm64 macOS; build/extermination first):
  python3 tools/pagewalk_sweep.py [--cards c1,c2,...] [--frames 3000] [-j 4]
Output: build/pagewalk/sweep/<card>/run.log and build/pagewalk/sweep/summary.json (disc-derived run
logs: never committed). Prints one line per card and a table of the fault messages.
"""
import json
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BIN = Path(os.environ.get('PAGEWALK_BIN', ROOT / 'build/extermination'))
CARDS = ROOT / 'build/start_saves'
OUT = ROOT / 'build/pagewalk/sweep'
CAP = 900
FAULT = re.compile(r'fault|FAULT|refused|fail-stop|cannot be|Assertion|no live worker|unbound', re.I)


def card_case(card, frames):
    work = OUT / card
    work.mkdir(parents=True, exist_ok=True)
    pad = work / 'pad.ema'
    pad.write_text(f'EMA1 1 {frames} 1\n0 0 128 128\n')
    env = {k: v for k, v in os.environ.items() if not k.startswith('EM_')}
    env.update(EM_HEADLESS='1', EM_UNCAPPED='1', EM_MUTE='1', EM_START_AT=card, EM_START_AT_PAD=str(pad))
    log = work / 'run.log'
    t0 = time.time()
    end = 'cap'
    with open(log, 'w') as lf:
        p = subprocess.Popen([str(BIN)], cwd=ROOT, env=env, stdout=lf, stderr=subprocess.STDOUT)
        try:
            while True:
                rc = p.poll()
                if rc is not None:
                    end = f'exit {rc}'
                    break
                time.sleep(0.5)
                text = log.read_text(errors='replace')
                if 'block at the pad end' in text:
                    end = 'pad end'
                    break
                if time.time() - t0 > CAP:
                    break
        finally:
            if p.poll() is None:
                p.terminate()
                try:
                    p.wait(10)
                except subprocess.TimeoutExpired:
                    p.kill()
                    p.wait()
    lines = log.read_text(errors='replace').splitlines()
    faults = [ln for ln in lines if FAULT.search(ln) and 'block ' not in ln and not ln.startswith('startup: EM_START_AT: pad')
              and not ln.startswith('memory card: ')]
    control = any('EM_START_AT: control' in ln for ln in lines)
    last = next((ln for ln in reversed(lines) if 'pad frame' in ln), '')
    m = re.search(r'pad frame (\d+)', last)
    return dict(card=card, end=end, control=control, last_pad_frame=int(m.group(1)) if m else None,
                seconds=round(time.time() - t0, 1), faults=faults[:12])


def main(argv):
    frames = int(argv[argv.index('--frames') + 1]) if '--frames' in argv else 3000
    jobs = int(argv[argv.index('-j') + 1]) if '-j' in argv else 4
    if '--cards' in argv:
        cards = argv[argv.index('--cards') + 1].split(',')
    else:
        cards = sorted(d.name for d in CARDS.iterdir() if (d / 'start.json').exists())
    OUT.mkdir(parents=True, exist_ok=True)
    results = []
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for r in pool.map(lambda c: card_case(c, frames), cards):
            results.append(r)
            verdict = 'NO-START' if not r['control'] else ('FAULT' if r['faults'] or r['end'] != 'pad end' else 'ok')
            print(f"{r['card']:12s} {verdict:10s} {r['end']:8s} pad {r['last_pad_frame']} {r['seconds']}s", flush=True)
            for ln in r['faults'][:4]:
                print('    ', re.sub(r'\s+', ' ', ln)[:200], flush=True)
    summary = OUT / ('summary.json' if '--cards' not in argv else 'summary_subset.json')
    summary.write_text(json.dumps(results, indent=1) + '\n')
    by = {}
    for r in results:
        for ln in r['faults']:
            key = re.sub(r'[0-9A-F]{8}', 'X', re.sub(r'\s+', ' ', ln))[:160]
            by.setdefault(key, []).append(r['card'])
    print('\nfault messages:')
    for k, v in sorted(by.items(), key=lambda kv: -len(kv[1])):
        print(f'  {len(v):3d}  {k}  [{", ".join(sorted(set(v))[:12])}]')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
