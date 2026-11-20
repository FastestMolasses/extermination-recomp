#!/usr/bin/env python3
"""Lane FIN-E (docs/FINISH_LINE.md L11): each area load's frame count in the port against the original.

Reads a guided chain's trace (tools/guided_chain.py: build/guided_chain/<chain>/trace.jsonl). A trace row
is one script frame `t` (a row of the original's recording: one original frame) with the port's engine
frame counter `c`. A load segment's rows (phase L) are not traced, and EM_START_AT_PHASES moves the
script to the recording's first row after the load when the port's load ends; so across a load the
step in `t` is the original's frame count from the last row before the load to the first after it,
and the step in `c` is the port's. Equal steps: the port's load chain took the original's frames (with
the recorded drive timing, guided_chain's default --drive-replay; at host speed the port is shorter,
as the user's decision of 2026-09-27 allows). Also lists every room move (an entry change with no load
gap) and the status-page steps are skipped.

Usage (port root, native arm64 macOS): python3 tools/fine_load_frames.py g16 g18 g20
"""
import json
import sys
from pathlib import Path

ROOT = Path.cwd()   # the port root the chains ran in


def loads(chain):
    rows = [json.loads(ln) for ln in open(ROOT / 'build/guided_chain' / chain / 'trace.jsonl')]
    out = []
    for p, r in zip(rows, rows[1:]):
        ending_start = r.get('t9') == 3 and p.get('t9') != 3 and r['c'] - p['c'] == r['t'] - p['t'] - 1
        if r['area'][:4] == p['area'][:4] and (r['t'] - p['t'] <= 8 or ending_start):
            # a status page's few frames; or the ending's first frames (001AD740 states 0 and 1's 0x30 wait
            # draw nothing: no hook steps; EM_START_AT_FRAMES counts them, lane ENDING, FINISH_LINE L13):
            # from a world frame's head row to the credits' first end-of-frame row, which stands for the
            # frame after its counter, so c steps one less than t there
            continue
        out.append((p['t'], r['t'], p['area'], r['area'], r['t'] - p['t'], r['c'] - p['c']))
    return out


def main(argv):
    total = equal = 0
    for chain in argv or ['g16', 'g18', 'g20']:
        print(f'== {chain}')
        for t0, t1, a0, a1, dt, dc in loads(chain):
            total += 1
            equal += dt == dc
            print(f'  t {t0:6d} -> {t1:6d}  area {a0} -> {a1}  original {dt:4d} frames, port {dc:4d}'
                  f'{"" if dt == dc else f"  DIFF {dc - dt:+d}"}')
    print(f'{equal} of {total} loads take the original frame count')
    return 0 if equal == total else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
