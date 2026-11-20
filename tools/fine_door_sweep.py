#!/usr/bin/env python3
"""Lane FIN-E: the door sweep (docs/FINISH_LINE.md L07). A fail-stop finder, never evidence.

For every door destination of the world graph (decomp docs/WORLD_GRAPH.md section 6, read from the
local `build/s87/census/world_graph.json` that `route_census.py graph` writes): the doors' area changes
and room moves, the overlays' and the boot's 001B0C60 requests. Each case loads a start card from
build/start_saves that stands in the door's source area (EM_START_AT, the original LOAD GAME), and at
control the test aid EM_DOOR_SWEEP (src/game/em_door_sweep_test.c) posts the request the door's commit
001BC150 (or the 001B0C60 caller) posts. The port then loads the destination and runs a few hundred
frames with a neutral pad. The aid ignores the door's lock and the story gate: a destination entered
from a card where the door is still locked is a test aid; any fault it finds needs its reachability
checked before it becomes a row.

Usage (port root, native arm64 macOS; build/extermination first):
  python3 tools/fine_door_sweep.py list                 # the cases
  python3 tools/fine_door_sweep.py run [--render] [--cards N] [-j 4] [-k <substring>] [--run 300]
Output: build/fine/door_sweep[_render]/<case>/run.log and summary.json (disc-derived: never committed).
--render draws (no EM_NO_RENDER; PORT-BUGS found a fault only visible with drawing on).
"""
import json
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import reference_root as refs  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / 'build/extermination'
BARE_MOVE = '--bare-move' in sys.argv
GRAPH = refs.BUILD / 's87/census/world_graph.json'
FAULT = re.compile(r'FAULT|faulted|fault:|the game task is stopped|refused|Assertion|(?<!Mkdir, )fail-stop|'
                   r'no verified catalog|no catalog|unbound worker|reached without port code: '
                   r'(?!001D1EF0|00200830|00199C50|001CB590)')


def card_index():
    """{(area, sub): [(card, entry), ...]} in route order (em_start_at.c's k_points order)."""
    order = re.findall(r'\{"([^"]+)", 0x[0-9A-Fa-f]+\}', (ROOT / 'src/game/em_start_at.c').read_text())
    rank = {n: i for i, n in enumerate(order)}
    out = {}
    for n in order:
        p = ROOT / 'build/start_saves' / n / 'start.json'
        if not p.exists():
            continue
        h = json.loads(p.read_text()).get('block_head', '')
        if len(h) < 8:
            continue
        b = bytes.fromhex(h[:8])
        out.setdefault((b[0], b[1]), []).append((n, b[2]))
    for v in out.values():
        v.sort(key=lambda c: rank[c[0]])
    return out


def pick(cards, n):
    """n cards spread over the list (first, last, then the middle)."""
    if len(cards) <= n:
        return [c for c, _e in cards]
    idx = [0, len(cards) - 1] + [len(cards) * k // n for k in range(1, n - 1)]
    return [cards[i][0] for i in sorted(set(idx))[:n]]


def cases(ncards=2):
    g = json.loads(GRAPH.read_text())
    cards = card_index()
    seen, out, nocard = set(), [], []

    def add(src_area, src_subs, area, sub, entry, move, why):
        pool = [c for s in src_subs for c in cards.get((src_area, s), [])]
        if not pool and not move:
            pool = [c for (a, _s), v in sorted(cards.items()) if a == src_area for c in v]
        if not pool:
            nocard.append(f'{why}: no card in AREA{src_area:02d} subs {src_subs}')
            return
        for card in pick(pool, ncards):
            sub_here = src_subs[0] if move else sub
            key = (area, sub_here, entry, move, card)
            if key in seen:
                continue
            seen.add(key)
            name = f'{"m" if move else "a"}{area:02d}s{sub_here if sub_here != 255 else "L"}e{entry}_{card}'
            out.append(dict(name=name, card=card, area=area, sub=sub_here, entry=entry, move=move, why=why))

    for an, a in sorted(g['areas'].items()):
        src = int(an[4:])
        for d in a['doors']:
            why = f'{an} s{d["subs"]}[{d["index"]}] {d["label"]} -> {d["dest"]}'
            m = re.match(r'AREA(\d+) e(\d+) s=(\d+|D_00810730\[\d+\])', d['dest'])
            if m:
                sub = int(m.group(3)) if m.group(3).isdigit() else 255
                add(src, d['subs'], int(m.group(1)), sub, int(m.group(2)), False, why)
                continue
            m = re.match(r'room move e(\d+) / e(\d+)', d['dest'])
            if m:
                for e in (int(m.group(1)), int(m.group(2))):
                    for s in d['subs']:
                        add(src, [s], src, s, e, True, why)
                continue
            nocard.append(f'{why}: destination not parsed')
        for c in a['changes']:
            if c.get('area') is None:
                continue
            why = f'{an} {hex(c["fn"])} ({c.get("owners")}) 001B0C60({c["area"]}, {c["sub"]}, {c["entry"]})'
            add(src, [int(x) for x in a['subs']] if isinstance(a['subs'], list) else [0], c['area'],
                c['sub'], c['entry'], False, why)
    # the boot's 001B0C60 callers (lifts and panels of AREA13 / AREA14 / AREA18 / AREA19)
    boot_src = {0x190f20: (14, 18), 0x193eb0: (19,), 0x196970: (13, 19)}
    for c in g['boot']['area_changes']:
        if c.get('area') is None and c['fn'] == 0x193eb0:
            c = dict(c, area=0x13)   # 00193EB0 (BM): every call is 001B0C60(0x13, 0, K)
        if c.get('area') is None:
            continue
        why = f'boot {hex(c["fn"])} 001B0C60({c["area"]}, {c["sub"]}, {c["entry"]})'
        srcs = [a for a in boot_src.get(c['fn'], ()) if a != c['area']] or list(boot_src.get(c['fn'], ()))
        for s in srcs[:1]:
            add(s, [0, 1], c['area'], c['sub'], c['entry'], False, why)
    return out, nocard


def run_case(c, out_root, render, run_frames):
    work = out_root / c['name']
    work.mkdir(parents=True, exist_ok=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith('EM_')}
    env.update(EM_HEADLESS='1', EM_UNCAPPED='1', EM_MUTE='1', EM_START_AT=c['card'],
               # a room move is posted as an area change into the same area and sub (a reload placing
               # the player at the entry): the aid's bare B8 = 2 has no door program holding the player,
               # and the port's takeover bookkeeping (em_player_pose_host) rightly refuses it
               # (--bare-move posts the bare room move anyway)
               EM_DOOR_SWEEP=f'{c["area"]},{c["sub"]},{c["entry"]}' + (',move' if c['move'] and BARE_MOVE else ''),
               EM_DOOR_SWEEP_RUN=str(run_frames))
    if not render:
        env['EM_NO_RENDER'] = '1'
    t0 = time.time()
    log = work / 'run.log'
    with open(log, 'w') as lf:
        pr = subprocess.Popen([str(BIN)], cwd=ROOT, env=env, stdout=lf, stderr=subprocess.STDOUT)
        try:
            while pr.poll() is None:
                time.sleep(0.5)
                text = log.read_text(errors='replace')
                if FAULT.search(text) or time.time() - t0 > 400:
                    time.sleep(1.0)
                    break
        finally:
            if pr.poll() is None:
                pr.terminate()
                try:
                    pr.wait(10)
                except subprocess.TimeoutExpired:
                    pr.kill()
                    pr.wait()
    lines = log.read_text(errors='replace').splitlines()
    sweep = [ln for ln in lines if ln.startswith('door sweep:')]
    faults = [re.sub(r'\s+', ' ', ln)[:240] for ln in lines if FAULT.search(ln) and not ln.startswith('door sweep:')]
    verdict = 'PASS' if any('door sweep: PASS' in ln for ln in sweep) and not faults else \
        'FAULT' if faults else 'FAIL' if any('FAIL' in ln for ln in sweep) else 'NONE'
    arr = next((ln for ln in sweep if 'arrived' in ln), '')
    ctl = next((ln for ln in sweep if 'arrival +' in ln), '')
    return dict(c, verdict=verdict, faults=faults[:6], sweep=sweep, seconds=round(time.time() - t0, 1),
                arrived=arr, control=ctl)


def main(argv):
    ncards = int(argv[argv.index('--cards') + 1]) if '--cards' in argv else 2
    cs, nocard = cases(ncards)
    if not argv or argv[0] == 'list':
        for c in cs:
            print(f'{c["name"]:28s} {c["why"]}')
        print(f'{len(cs)} cases')
        for n in nocard:
            print('  (skipped)', n)
        return 0
    if argv[0] == 'report':
        # one line per destination: every card's verdict, and whether a kept recording (a guided take's
        # location event or a start card's arrival) stood there (build/fine/visited.json, local)
        root = ROOT / ('build/fine/door_sweep_render' if '--render' in argv else 'build/fine/door_sweep')
        res = json.loads((root / 'summary.json').read_text())
        vis = json.loads((ROOT / 'build/fine/visited.json').read_text()) if (ROOT / 'build/fine/visited.json').exists() else {}
        by = {}
        for r in res:
            m = re.search(r'arrived area ([0-9a-f]+) sub (\d+) entry (\d+)', r['arrived'])
            key = (r['area'], int(m.group(2)) if m else r['sub'], r['entry'], r['move'])
            by.setdefault(key, []).append(r)
        for (a, s, e, mv), rs in sorted(by.items()):
            seen = vis.get(f'{a},{s},{e}', '')
            v = ' '.join(f'{r["card"]}:{r["verdict"]}' for r in rs)
            print(f'{"room" if mv else "area"} AREA{a:02d} sub {s} e{e:<3d} {seen[:22]:22s} {v}')
        return 0
    render = '--render' in argv
    jobs = int(argv[argv.index('-j') + 1]) if '-j' in argv else 4
    run_frames = int(argv[argv.index('--run') + 1]) if '--run' in argv else 300
    if '-k' in argv:
        ks = argv[argv.index('-k') + 1].split(',')   # substrings of the case name or its door; a comma list
        cs = [c for c in cs if any(k in c['name'] or k in c['why'] for k in ks)]
    out_root = ROOT / ('build/fine/door_sweep_render' if render else 'build/fine/door_sweep')
    out_root.mkdir(parents=True, exist_ok=True)
    results = []
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for r in pool.map(lambda c: run_case(c, out_root, render, run_frames), cs):
            results.append(r)
            print(f'{r["verdict"]:5s} {r["name"]:28s} {r["seconds"]:6.1f}s  {r["why"][:90]}', flush=True)
            for f in r['faults'][:3]:
                print('       ', f)
            if r['verdict'] in ('FAIL', 'NONE'):
                for ln in r['sweep'][-2:]:
                    print('       ', ln[:200])
    (out_root / 'summary.json').write_text(json.dumps(results, indent=1))
    from collections import Counter
    print(dict(Counter(r['verdict'] for r in results)), f'-> {out_root / "summary.json"}')
    for n in nocard:
        print('  (skipped)', n)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
