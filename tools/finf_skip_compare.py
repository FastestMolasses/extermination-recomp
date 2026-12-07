#!/usr/bin/env python3
"""Lane FIN-F: an original skip capture (decomp build/fork_refs/finf/<job>/, tools/finf_skip_capture.py)
against the port skipping the same scene (tools/finf_skip_finder.py's run: a guided chain from a start
card with the cutscene-skip fixture).

Both are aligned on the promotion (the first row with 0x70003B91 == 2). Compared on every row the
fixture samples (2 rows before the promotion to 8 after control): 3B91, 3B8D, the transition substate,
the player's +4 / +5 / +1F0 / +20C / +2F3 / +34 / +204, D_008101E4, the position and the facing (bits);
control's row after the promotion; the event flags D_00810758..760 and the counters D_008107D8..7E7 at
control and at the run's end (control + EM_SKIP_RUN); and from the promotion to the run's end the
chain trace's position (0.01), facing, health and rand() word against the capture's rows at the same
distance from the promotion (both sides go on with the take's pad after the press).

Usage (port root, native arm64 macOS):
  ../extermination-decomp/.venv/bin/python tools/finf_skip_compare.py <job> --chain <chain> --scene N --delay D
      [--until TAKE] [--steer TAKE] [--run R] [--no-run] [--capture-rands]
  ../extermination-decomp/.venv/bin/python tools/finf_skip_compare.py <job> --card <start card> --scene N --delay D [--run R]
      (a LOAD GAME of the card with a neutral pad: the capture's `reload` jobs)
  (--delay is the port fixture's EM_SKIP_DELAY: for a `skip` job with lead 3 the capture's delay - 1,
   measured on k6_g73_a20_arrival_10; --capture-rands needs a first run's chain.rands in the same folder)
"""
import json, re, struct, subprocess, sys
from pathlib import Path
PORT = Path(__file__).resolve().parents[1]
CAP = PORT.parent / 'extermination-decomp/build/fork_refs/finf'


def opt(name, default=None, cast=str):
    return cast(sys.argv[sys.argv.index(name) + 1]) if name in sys.argv else default


def bits(f):
    return struct.unpack('<I', struct.pack('<f', f))[0]


def main():
    job = sys.argv[1]
    chain, scene, delay = opt('--chain'), opt('--scene', 1, int), opt('--delay', 13, int)
    run_after, until = opt('--run', 300, int), opt('--until')
    name = f'finf_cmp_{job}'
    card = opt('--card')
    if card and '--no-run' not in sys.argv:
        # a LOAD GAME of the start card (the boot title's, EM_START_AT), a neutral pad script
        import os, time
        work = PORT / 'build/guided_chain' / name
        work.mkdir(parents=True, exist_ok=True)
        (work / 'pad.ema').write_text(f'EMA1 1 6000 1\n0 0 128 128\n')
        env = {k: v for k, v in os.environ.items() if not k.startswith('EM_')}
        env.update(EM_HEADLESS='1', EM_UNCAPPED='1', EM_MUTE='1', EM_NO_RENDER='1', EM_START_AT=card,
                   EM_START_AT_PAD=str(work / 'pad.ema'), EM_START_AT_TRACE=str(work / 'trace.jsonl'),
                   EM_SKIP_SCENE=str(scene), EM_SKIP_DELAY=str(delay), EM_SKIP_RUN=str(run_after))
        with open(work / 'run.log', 'w') as lf:
            pr = subprocess.Popen([str(PORT / 'build/extermination')], cwd=PORT, env=env, stdout=lf, stderr=subprocess.STDOUT)
            try:
                pr.wait(600)
            except subprocess.TimeoutExpired:
                pr.terminate()
                pr.wait(10)
    elif '--no-run' not in sys.argv:
        extra = []
        if '--capture-rands' in sys.argv:
            # the capture's own rand() words (FIN-B2's trap: the chain reseeds every frame from the
            # unskipped take's words, which part from a skipped game's after the landing). The chain's
            # frames are matched to the capture's rows on a run of equal words before the scene; needs a
            # previous run's chain.rands in the same folder.
            work = PORT / 'build/guided_chain' / name
            take = [l.split() for l in (work / 'chain.rands').read_text().split('\n') if l]
            words = {int(a): int(b, 16) for a, b in take}
            cap = json.loads((CAP / job / 'rows.json').read_text())
            r0 = json.loads((CAP / job / 'capture.json').read_text())['accept_row'] - 40
            off = next(t - r0 for t, w in sorted(words.items()) if w == cap[r0]['rand'] and
                       all(words.get(t + k) == cap[r0 + k]['rand'] for k in range(1, 20)))
            for r in range(r0, len(cap)):
                words[r + off] = cap[r]['rand']
            (work / 'capture.rands').write_text(''.join(f'{t} {w:08x}\n' for t, w in sorted(words.items())))
            extra = ['--set', f'EM_START_AT_RANDS={work / "capture.rands"}']
            print(f'  the capture\'s rand() words from chain frame {r0 + off} (row offset {off})')
        args = [sys.executable, str(PORT / 'tools/guided_chain.py'), chain, '--name', name, *extra,
                '--set', f'EM_SKIP_SCENE={scene}', '--set', f'EM_SKIP_DELAY={delay}', '--set', f'EM_SKIP_RUN={run_after}']
        if until:
            args += ['--until', until]
        if '--steer' in sys.argv:
            args += ['--steer', opt('--steer')]
        subprocess.run(args, cwd=PORT, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    work = PORT / 'build/guided_chain' / name
    log = (work / 'run.log').read_text(errors='replace').splitlines()
    orig = json.loads((CAP / job / 'rows.json').read_text())
    meta = json.loads((CAP / job / 'capture.json').read_text())
    po, co = meta['promotion_row'], meta['control_row']
    samples = {}
    for ln in log:
        m = re.match(r'skip sample: scene=\d+ rel=(-?\d+) frame=(\d+) (.*)', ln)
        if m:
            samples[int(m.group(1))] = dict(kv.split('=') for kv in m.group(3).split())
    states = {m.group(1): m for ln in log for m in [re.match(r'skip state: scene=\d+ at=(\w+) frame=(\d+) flags=(\w+) story=(\w+)', ln)] if m}
    passed = [ln for ln in log if 'cutscene skip test: PASS' in ln]
    faults = [ln for ln in log if 'fault' in ln.lower() and 'block ' not in ln]
    problems = []
    if not passed:
        problems.append('the port did not pass the fixture: ' + '; '.join(l for l in log if 'cutscene skip' in l)[-300:])
    pc = next((r for r in sorted(samples) if r >= 0 and samples[r]['b3B91'] == '0' and samples[r]['b3B8D'] == '0'
               and samples[r]['p4'] == '1'), None)
    print(f'{job}: original promotion row {po}, control +{co - po}; port control +{pc}; {len(samples)} port samples')
    if pc != co - po:
        problems.append(f'control at promotion + {pc} in the port, + {co - po} in the original')
    same = 0
    for rel in sorted(samples):
        s, o = samples[rel], orig[po + rel]
        want = dict(b3B91=o['b3B91'], b3B8D=o['b3B8D'], fade=o['fade'], p4=o['p4'], p5=o['p5'], m1F0=o['m1F0'],
                    clip=o['clip'], b2F3=o['b2F3'], cam=o['cam'],
                    w34=f"{struct.unpack('<I', bytes.fromhex(o['w34']))[0]:08x}",
                    w204=f"{struct.unpack('<I', bytes.fromhex(o['w204']))[0]:08x}",
                    pos=','.join(f'{x:08x}' for x in struct.unpack('<3I', bytes.fromhex(o['pos']))),
                    yaw=f"{struct.unpack('<I', bytes.fromhex(o['yaw']))[0]:08x}")
        diff = [f'{k} port {s.get(k)} original {v}' for k, v in want.items() if str(s.get(k)) != str(v)]
        if diff:
            problems.append(f'rel {rel}: ' + ', '.join(diff))
        else:
            same += 1
    print(f'  skip fields: {same} of {len(samples)} sampled rows equal')
    for at, rel in (('control', co - po), ('end', co - po + run_after)):
        m = states.get(at)
        if not m or po + rel >= len(orig):
            print(f'  story bytes at {at}: not compared (port {bool(m)}, capture rows {len(orig) - po})')
            continue
        o = orig[po + rel]
        of, os_ = o['flags'][16:34], o['story']
        if (m.group(3), m.group(4)) != (of, os_):
            problems.append(f'story at {at}: port flags {m.group(3)} story {m.group(4)}, original {of} {os_}')
        else:
            print(f'  story bytes at {at} (promotion + {rel}): equal')
    # the chain trace (one row per script frame, sampled at the frame's start as the take's rows are)
    # against the capture's rows: matched on a run of equal rand() words 40 rows before the accepting
    # row (the take's rows are the capture's rows), compared from the accepting row to the trace's end
    trace = {}
    for line in open(work / 'trace.jsonl'):
        if line.startswith('{'):
            row = json.loads(line)
            trace[row['t']] = row
    r0 = meta['accept_row'] - 40
    off = next((t - r0 for t in sorted(trace) if trace[t]['rand'] == orig[r0]['rand'] and
                all(trace.get(t + k, {}).get('rand') == orig[r0 + k]['rand'] for k in range(1, 20))), None)
    if off is None:
        print('  trace: no run of the capture\'s rand() words before the scene (a LOAD GAME: the disc at host '
              'speed); compared from control on position only')
        tc = max((k for k in sorted(trace) if trace[k].get('s8d') == 0 and trace.get(k - 1, {}).get('s8d')), default=None)
        same = sum(1 for k in sorted(trace) if tc is not None and k >= tc and co + k - tc < len(orig) and
                   all(abs(a - b) <= 0.01 for a, b in zip(trace[k]['pos'], struct.unpack('<3f', bytes.fromhex(orig[co + k - tc]['pos'])))))
        print(f'  position after control: {same} rows equal')
    else:
        counts, firsts, n = dict(pos=0, yaw=0, hp=0, rand=0), {}, 0
        for r in range(meta['accept_row'], len(orig)):
            t = trace.get(r + off)
            if t is None:
                continue
            o, n = orig[r], n + 1
            diff = dict(pos=any(abs(a - b) > 0.01 for a, b in zip(t['pos'], struct.unpack('<3f', bytes.fromhex(o['pos'])))),
                        yaw=abs(t['yaw'] - struct.unpack('<f', bytes.fromhex(o['yaw']))[0]) > 1e-5,
                        hp=abs(t['hp'] - o['hp']) > 1e-3, rand=t['rand'] != o['rand'])
            for k, v in diff.items():
                if v:
                    counts[k] += 1
                    firsts.setdefault(k, r)
        print(f'  trace rows {meta["accept_row"]}..: {n} compared (to control + {n - (co - meta["accept_row"]) - 1}); '
              f'differences {counts}' + (f', first {firsts}' if firsts else ''))
        if any(counts.values()):
            problems.append(f'trace: {counts} (first {firsts})')
    print(f'  faults: {len(faults)}', *faults[:3], sep='\n    ')
    print(f'  {"EQUAL" if not problems else "DIFFERENT"}: {len(problems)} problem(s)')
    for p in problems[:12]:
        print('   ', p)
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
