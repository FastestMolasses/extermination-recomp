#!/usr/bin/env python3
"""A ~30 s guard on state the port carries through an area it re-enters: the AREA11
return of Claude's guided run (chain g11 from card g49, through g50's area change).

The title chain (watch_takes.py --check --root ../extermination-decomp/build/guided_play
g01_title_newgame) takes ~50 minutes, and a port-only latch set on the AREA11 return
showed there only 11 takes later (2026-11-20, lane TITLEFIX, FINISH_LINE.md section 27:
the opening runtime re-requested at every AREA11 visit after the opening held
D_008106B3, so g60's START was refused). This replays g49 (AREA11 entry 3 -> AREA01)
and g50 (-> AREA02) from card g49 with guided_chain.py and requires:
  - no fault line (the area build fail-stops on a stale opening request:
    em_opening_runtime_stale);
  - no opening request: card g49's progress has the opening's event byte 0xFF, so its
    controller never starts the script ("opening: original AREA11 controller" absent);
  - every compared row of both takes on the row, and the port at the last row.

Usage (native arm64 macOS; build/extermination and the start card g49 first):

  python3 tools/test_area11_return.py

Output: build/guided_chain/area11_return/ (derived from the disc: never committed).
"""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    cmd = [sys.executable, str(ROOT / 'tools/guided_chain.py'), 'g11', '--until', 'g50', '--name', 'area11_return']
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    out = proc.stdout + proc.stderr
    problems = []
    if proc.returncode != 0:
        problems.append(f'guided_chain exit {proc.returncode}')
    problems += [ln.strip() for ln in out.splitlines() if ln.strip().startswith('stopped:')]
    log = ROOT / 'build/guided_chain/area11_return/run.log'
    text = log.read_text(errors='replace') if log.exists() else ''
    if not text:
        problems.append(f'no run log at {log.relative_to(ROOT)}')
    if 'opening: original AREA11 controller' in text:
        problems.append('the opening runtime was requested on the AREA11 return (its event byte is 0xFF)')
    takes = re.findall(r'^(g\d+\w*): (\d+) rows, (\d+) compared, (\d+) on the row, the port reached row (\d+)',
                       out, re.M)
    if [t[0][:3] for t in takes] != ['g49', 'g50']:
        problems.append(f'takes compared: {[t[0] for t in takes]} (want g49, g50)')
    for name, rows, compared, on_row, reached in takes:
        if compared != on_row or int(compared) == 0:
            problems.append(f'{name}: {on_row} of {compared} compared rows on the row')
        if int(reached) != int(rows) - 1:
            problems.append(f'{name}: the port reached row {reached} of {int(rows) - 1}')
    for name, rows, compared, on_row, reached in takes:
        print(f'  {name}: {on_row} / {compared} on the row, row {reached} of {int(rows) - 1}')
    if problems:
        for p in problems:
            print(f'test_area11_return: FAIL: {p}')
        return 1
    print('test_area11_return: PASS (g49 + g50 on the row, no opening request, no fault)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
