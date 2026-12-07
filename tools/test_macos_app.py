#!/usr/bin/env python3
"""test_macos_app.py - headless checks of build/Extermination.app (make test-app).

Never opens a window and never touches the real ~/Library: every launch runs the
bundle's executable with HOME set to a scratch folder under build/test_app/, so the
app's data folder is <scratch>/Library/Application Support/Extermination.

  1. no game data: the app finds itself in a bundle (USER data root), makes the data
     folder, logs to extermination.log there, says the data is missing and exits 1
     (a headless run cannot show the setup window);
  2. the setup without a window (EM_SETUP_DISC) installs the data and stamps it: the
     native builder (the default) makes the whole tree from the disc image (about 40 s,
     3.2 GB); an app built with ASSETBUILD=stub takes the stub builder's dry run instead
     (EM_ASSETS_STUB_DRY=1: lists the recipe, copies this checkout's assets/ as an APFS
     clone); the New Game control test then passes from the data folder in the same launch
     (30 input ticks, 9.599849);
  3. a second launch finds the data (no setup) and stops at once (EM_SETUP_SNAPSHOT
     draws the setup window into a PNG and quits; nothing is shown);
  4. "Rebuild Game Data…" (EM_APP_REBUILD_ON_EXIT=1 stands for the menu item): the
     game runs (the title's OPTIONS test) and quits, the app starts itself again with
     EM_SETUP_REBUILD=1, the setup runs over the good data and the game runs again;
     the rebuild form of the setup window is drawn offscreen;
  5. an outdated stamp and a missing required file are each reported, exit 1;
  6. while another process holds the data folder's lock (.em_lock), a launch is
     refused (exit 1, the holder's pid named, the log untouched); the step-4 relaunch
     shows the lock is released across exec.
Needs the decomp's disc image and pinned ELF (../extermination-decomp); skips 2-5
without them. About 100 s with the native builder (two whole setups), 25 s with the stub.
"""
from __future__ import annotations

import argparse
import fcntl
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DECOMP = ROOT.parent / 'extermination-decomp'
ISO = DECOMP / 'Extermination-rebuilt.iso'
ELF = DECOMP / 'config' / 'SCUS_971.12'


def run(exe: Path, home: Path, extra: dict, timeout=120) -> subprocess.CompletedProcess:
    env = {k: v for k, v in os.environ.items() if not k.startswith('EM_')}
    env.update(HOME=str(home), EM_HEADLESS='1')
    env.update(extra)
    return subprocess.run([str(exe)], cwd='/', env=env, capture_output=True, text=True, timeout=timeout)


def check(cond: bool, what: str, detail: str = '') -> None:
    print(f"{'PASS' if cond else 'FAIL'} {what}")
    if not cond:
        if detail:
            print(detail[-3000:])
        sys.exit(1)


def remove_scratch(path: Path) -> None:
    path = path.resolve()
    if path.is_absolute() and (ROOT / 'build' / 'test_app') in path.parents:
        shutil.rmtree(path)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--app', type=Path, default=ROOT / 'build' / 'Extermination.app')
    ap.add_argument('--keep', action='store_true', help='keep the scratch home')
    a = ap.parse_args()
    exe = a.app.resolve() / 'Contents' / 'MacOS' / 'Extermination'
    check(exe.is_file(), f'{exe} exists')
    scratch = ROOT / 'build' / 'test_app' / time.strftime('%Y%m%d-%H%M%S')
    home = scratch / 'home'
    home.mkdir(parents=True)
    data = home / 'Library' / 'Application Support' / 'Extermination'
    log = data / 'extermination.log'

    r = run(exe, home, {})
    text = log.read_text(errors='replace') if log.is_file() else ''
    check(r.returncode == 1 and data.is_dir(), '1. no data: exit 1, data folder made in Application Support',
          r.stdout + r.stderr)
    check('No game data has been made yet' in text and str(data) in text,
          '1. the log in the data folder says the data is missing', text + r.stderr)

    if not (ISO.is_file() and ELF.is_file()):
        print('SKIP 2-5: no disc image / pinned ELF in ../extermination-decomp')
        return 0

    r = run(exe, home, {'EM_SETUP_DISC': str(ISO), 'EM_DISC_ELF': str(ELF), 'EM_ASSETS_STUB_DRY': '1',
                        'EM_ASSETS_STUB_CHECKOUT': str(ROOT), 'EM_STARTUP_TEST': 'newgame-control'}, timeout=300)
    text = log.read_text(errors='replace')
    stamp = data / 'assets' / '.em_assets_stamp'
    check(r.returncode == 0 and 'setup: done' in text and stamp.is_file(),
          '2. headless setup installed and stamped the data', text[-3000:] + r.stderr)
    check('newgame control test: PASS' in text and 'displacement=9.599849' in text,
          '2. New Game control test from the data folder', text[-3000:])
    check(not (data / 'assets.building').exists() and not (data / 'assets.old').exists(),
          '2. no staging folders left')

    png = scratch / 'setup.png'
    r = run(exe, home, {'EM_SETUP_SNAPSHOT': str(png)})
    text = log.read_text(errors='replace')
    check(r.returncode == 0 and png.is_file() and 'No game data' not in text and 'setup: disc' not in text,
          '3. second launch: data found, no setup (window drawn offscreen only)', text + r.stderr)

    # 4. "Rebuild Game Data…": the game quits, the app starts itself again with
    # EM_SETUP_REBUILD=1 and the setup runs over data that checks out. The title's
    # OPTIONS test is the short game run on both sides.
    dry = {'EM_SETUP_DISC': str(ISO), 'EM_DISC_ELF': str(ELF), 'EM_ASSETS_STUB_DRY': '1',
           'EM_ASSETS_STUB_CHECKOUT': str(ROOT), 'EM_STARTUP_TEST': 'options'}
    r = run(exe, home, dict(dry, EM_APP_REBUILD_ON_EXIT='1'), timeout=300)
    prev = (data / 'extermination.prev.log').read_text(errors='replace')
    text = log.read_text(errors='replace') + r.stdout
    ok = 'startup test: options PASS'
    check(r.returncode == 0 and ok in prev and 'starting again to rebuild' in prev,
          '4. rebuild: the game ran, then the app started itself again', prev[-3000:] + r.stderr)
    check('rebuild requested' in text and 'setup: done' in text and ok in text and stamp.is_file(),
          '4. rebuild: the setup ran over good data, then the game ran again', text[-3000:])
    check(not (data / 'assets.building').exists() and not (data / 'assets.old').exists(),
          '4. rebuild: no staging folders left')
    png = scratch / 'setup_rebuild.png'
    r = run(exe, home, {'EM_SETUP_SNAPSHOT': str(png), 'EM_SETUP_REBUILD': '1'})
    text = log.read_text(errors='replace')
    check(r.returncode == 0 and png.is_file() and 'rebuild requested' in text,
          '4. rebuild: the setup window in its rebuild form (drawn offscreen only)', text + r.stderr)

    first = stamp.read_text()
    stamp.write_text(first.replace('format ', 'format 9', 1))
    r = run(exe, home, {})
    text = log.read_text(errors='replace')
    check(r.returncode == 1 and 'another version of this app' in text, '5. outdated stamp reported', text)
    stamp.write_text(first)

    req = [l.strip() for l in (ROOT / 'tools' / 'asset_required.txt').read_text().splitlines()
           if l.startswith('assets/')]
    victim = data / req[0]
    if victim.is_symlink() or victim.is_file():
        victim.unlink()          # a clone (or a link) in the scratch copy only
    r = run(exe, home, {})
    text = log.read_text(errors='replace')
    check(r.returncode == 1 and 'incomplete' in text and req[0] in text, '5. missing required file reported', text)

    # 6. one copy per data folder: while another process holds the folder's
    # lock, a launch says so and exits 1 without touching the data or the log.
    with open(data / '.em_lock', 'r+') as held:
        fcntl.flock(held, fcntl.LOCK_EX | fcntl.LOCK_NB)
        held.seek(0); held.truncate(); held.write('424242\n'); held.flush()
        before = log.read_text(errors='replace')
        r = run(exe, home, {})
        check(r.returncode == 1 and 'in use by another copy' in r.stderr and 'pid 424242' in r.stderr
              and log.read_text(errors='replace') == before,
              '6. a second copy on the same data folder is refused (the log untouched)', r.stdout + r.stderr)
    r = run(exe, home, {'EM_SETUP_SNAPSHOT': str(scratch / 'after_lock.png')})
    check(r.returncode == 0, '6. the lock is gone with its holder: the next launch runs', r.stderr)

    if not a.keep:
        remove_scratch(scratch)
    print('PASS test-app')
    return 0


if __name__ == '__main__':
    sys.exit(main())
