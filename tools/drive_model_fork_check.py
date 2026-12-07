#!/usr/bin/env python3
"""The PS2 disc-drive timing switch's model against the debugging fork.

IOP_STREAM.md "Drive model" was measured on PCSX2 v2.6.3 (the C7 stream
capture). This re-derives its classes from the fork's own per-read tables,
the guided takes' drive replays (decomp build/drive_replay_guided/<take>/:
`<take>.reads` = counter sector count seek-fields per lane read, `<take>.loader`
= the module loader's reads), and scores the port's model on every lane read
whose drive position is known:

  - position = the sector after the previous lane read; a module-loader read
    in between puts the read in the "after loader" class (the model's 17
    fields whatever the distance; loader sectors are file-relative, so no
    distance is computed for it);
  - the model: em_iop_stream_drive_seek_fields (the measured range nearest
    to d), mirrored below from src/game/em_iop_stream.c k_drive_measured.

Reads only recorded data; starts no emulator.
  python3 tools/drive_model_fork_check.py [--json out.json]
"""
import argparse
import collections
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TABLES = ROOT.parent / 'extermination-decomp' / 'build' / 'drive_replay_guided'
AFTER_LOADER = 17   # EM_IOP_SEEK_AFTER_LOADER_READ
MEASURED = [(-89445, -72124, 6), (-1604, -23, 2), (0, 0, 0), (14, 14, 0), (23, 1604, 2), (72124, 89445, 6)]


def model(d):
    return min(MEASURED, key=lambda r: (r[0] - d) if d < r[0] else (d - r[1]) if d > r[1] else 0)[2]


def distance_class(d):
    a = abs(d)
    if d == 0:
        return 'd=0'
    if a <= 22:
        return '|d| 1..22'
    if a <= 1604:
        return 'fast |d| 23..1604'
    if a < 72124:
        return 'unmeasured |d| 1605..72123'
    if a <= 89445:
        return 'full |d| 72124..89445'
    return 'unmeasured |d| > 89445'


def events(take):
    ev = []
    for line in (take / f'{take.name}.reads').read_text().splitlines():
        if line.strip() and not line.startswith('#'):
            c, s, n, f = map(int, line.split()[:4])
            ev.append((c, 1, 'R', s, n, f))
    loader = take / f'{take.name}.loader'
    if loader.exists():
        for line in loader.read_text().splitlines():
            if line.startswith('L '):
                c = int(line.split()[1])
                ev.append((c, 0, 'L', 0, 0, 0))
    return sorted(ev)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--json', type=Path)
    a = ap.parse_args()
    takes = sorted(p for p in TABLES.iterdir() if p.is_dir() and (p / f'{p.name}.reads').exists())
    fields = collections.defaultdict(collections.Counter)
    score = collections.Counter()
    off = collections.defaultdict(collections.Counter)
    for take in takes:
        pos, after = None, False
        for c, _, kind, s, n, f in events(take):
            if kind == 'L':
                after = True
                continue
            if pos is not None or after:
                key = 'after a loader read' if after else distance_class(s - pos)
                want = AFTER_LOADER if after else model(s - pos)
                fields[key][f] += 1
                score[(key, want == f)] += 1
                if want != f:
                    off[key][f'{want}->{f}'] += 1
            pos, after = s + n, False
    total = sum(score.values())
    same = sum(v for (k, ok), v in score.items() if ok)
    print(f'{len(takes)} fork takes, {total} lane reads with a known position; model = fork on {same} '
          f'({100 * same / total:.2f}%)')
    for key in sorted(fields):
        print(f'  {key:28s} fields {dict(sorted(fields[key].items()))}  model differs {dict(off[key])}')
    if a.json:
        a.json.write_text(json.dumps({'takes': len(takes), 'reads': total, 'model_equal': same,
                                      'fields': {k: dict(v) for k, v in fields.items()},
                                      'model_differs': {k: dict(v) for k, v in off.items()}}, indent=1))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
