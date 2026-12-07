#!/usr/bin/env python3
"""The boot's card check reaching its two screens in the live port (docs/SAVE_GAME.md section 6.9).

Two headless runs of build/extermination with EM_STARTUP_TEST=cardscreen, each on its own
empty host card folder under build/card_check_screens/:

  nocard  EM_TEST_CARD_OUT=1: both cards out from the boot, so 0022A460 reaches the no-card
          screen 00229C90;
  full    EM_TEST_CARD_FREE_KIB=40: two empty cards on a host volume with 40 KiB free (under
          the 18 + 70 KiB a new directory needs), so it reaches the cards-full screen 0022A020.

Each screen is drawn through the boot binding's page stream (the boot module 0x28's window and
font, step 0x28 of status_pages.emsp) and captured on its 20th frame (card_screen.bmp); Cross on
its 41st frame, on the first choice (as the fork capture decomp build/fork_refs/boot_card/nocard
and full pressed it), sets the record's state to 3 and the check returns 1 on the next call, as
on the original. Pass: both runs print the frontend's PASS line (the screen drawn on 41 calls,
ended by the press) and write the capture; the nocard run makes no slot folder.

The screens' code itself is test-card-screen-reference's (every callee entry against the
original). Native arm64 macOS, about 10 s.

  python3 tools/test_card_check_screens.py
"""
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / 'build' / 'extermination'
OUT = ROOT / 'build' / 'card_check_screens'
RUNS = {'nocard': {'EM_TEST_CARD_OUT': '1'}, 'full': {'EM_TEST_CARD_FREE_KIB': '40'}}
LINE = re.compile(r'card screen test: (PASS|FAIL[^:]*): (\d+) calls, (\d+) drew the screen, record (.*)')


def main():
    if not BIN.exists():
        sys.exit(f'FAIL: {BIN} missing; run make all')
    if OUT.exists():
        shutil.rmtree(OUT)
    failures = []
    for name, extra in RUNS.items():
        run = OUT / name
        (run / 'cards').mkdir(parents=True)
        (run / 'shot').mkdir()
        env = dict(os.environ, EM_HEADLESS='1', EM_STARTUP_TEST='cardscreen',
                   EM_TEST_MEMCARD_ROOT=str(run / 'cards'), EM_STARTUP_CAPTURE_DIR=str(run / 'shot'), **extra)
        for k in ('EM_NEW_GAME', 'EM_SKIP_STARTUP', 'EM_START_AT', 'EM_INPUT_PLAY', 'EM_TEST_CARD_FRESH'):
            env.pop(k, None)
        p = subprocess.run([str(BIN)], cwd=ROOT, env=env, capture_output=True, text=True, timeout=120)
        out = p.stdout + p.stderr
        (run / 'log.txt').write_text(out)
        m = LINE.search(out)
        if p.returncode != 0 or not m or m.group(1) != 'PASS':
            failures.append(f'{name}: exit {p.returncode}, ' + (m.group(0) if m else out[-600:]))
            continue
        if not (run / 'shot' / 'card_screen.bmp').exists():
            failures.append(f'{name}: no capture of the screen')
        made = sorted(x.name for x in (run / 'cards').iterdir())
        if name == 'nocard' and made:
            failures.append(f'nocard: the boot made {made} with both cards out')
        print(f'card check screens: {name}: {m.group(2)} calls, {m.group(3)} drew the screen, record {m.group(4)}')
    if failures:
        for f in failures:
            print('FAIL: ' + f)
        sys.exit(1)
    print('card check screens: PASS (no-card and cards-full screens drawn, Cross on the first choice ends the check)')


if __name__ == '__main__':
    main()
