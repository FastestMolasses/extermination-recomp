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

Lane FIN-CAPS (2026-12-07): the whole guided run. `--takes STITCHED PLAYED [HOST]` reads tools/watch_takes.py's
own files for the chain g01..g80 (its stitched.rec: the original's rows; its played.rec: the port's log, one row
per main-loop step with the recorded segment it plays): every load segment (phase L, em_replay.c's rule: the
load-busy byte D_00275BD8 or the game task's +9 == 5) of the original against the port's ticks in the same
segment. PLAYED is a run with the recorded drive timing (watch_takes' default: equal counts mean the load's
code-driven frames are the original's); HOST, when given, a run with the drive switch off (--no-drive-replay
--no-bank-replay --env EM_PS2_DISC_DRIVE_TIMING=0, the Original profile's host-speed disc): its shortfall per
load is the disc's time, which the 2026-09-27 decision leaves out.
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


def rec_rows(path):
    cols = None
    for ln in open(path):
        if ln.startswith('#cols'):
            cols = ln.split()[1:]
        elif not ln.startswith('#'):
            yield dict(zip(cols, ln.split()))


def take_loads(stitched, played, host=None):
    """[(segment, original ticks, port ticks, host ticks or None, place before, place after)] for every L segment."""
    segs, last = [], None
    for r in rec_rows(stitched):
        if r['mv'] == '1':
            continue            # a movie step of the recording (em_replay.c keeps it out of the segments)
        if r['ph'] != last:
            segs.append([r['ph'], 0, f"{int(r['area']):02X}.{r['sub']}.{r['entry']}"])
            last = r['ph']
        segs[-1][1] += 1

    def counts(path):
        n = {}
        for r in rec_rows(path):
            if r['mv'] != '1' and r['ph'] == 'L' and int(r['seg']) >= 0:
                n[int(r['seg'])] = n.get(int(r['seg']), 0) + 1
        return n
    port, hst = counts(played), counts(host) if host else {}
    out = []
    for i, (ph, n, place) in enumerate(segs):
        if ph == 'L':
            after = segs[i + 1][2] if i + 1 < len(segs) else '-'
            before = segs[i - 1][2] if i else '-'
            out.append((i, n, port.get(i, 0), hst.get(i) if host else None, before, after))
    return out


def main_takes(argv):
    rows = take_loads(*argv)
    eq = sum(o == p for _, o, p, _, _, _ in rows)
    area = [r for r in rows if r[4] != r[5]]
    for i, o, p, h, a0, a1 in rows:
        mark = '' if o == p else f'  DIFF {p - o:+d}'
        host = '' if h is None else f'  host {h:4d} (disc {o - h:+d})'
        print(f'  seg {i:5d}  {a0:>9} -> {a1:<9} original {o:4d}  port {p:4d}{host}{mark}')
    print(f'{eq} of {len(rows)} load segments take the original frame count with the recorded drive timing '
          f'({sum(o == p for _, o, p, _, a0, a1 in area)} of {len(area)} where the place changes)')
    hosted = [r for r in rows if r[3] is not None]
    if hosted:
        # a host-speed run of a chain recorded under the PS2's drive leaves the recording at the first scene whose
        # length the disc sets (the pad was timed to the original's scene): only the loads it reached count
        print(f'host speed: {len(hosted)} of {len(rows)} loads reached; original {sum(r[1] for r in hosted)} load '
              f'frames, port {sum(r[3] for r in hosted)}; {sum(r[3] > r[1] for r in hosted)} loads longer than the '
              f'original\'s; the shortest host load {min(r[3] for r in hosted)} frames')
    return 0 if eq == len(rows) else 1


def main(argv):
    if argv[:1] == ['--takes']:
        return main_takes(argv[1:])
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
