#!/usr/bin/env python3
"""check_exporter_pins.py - fail when a Python exporter changed after its native step was proven.

Every native step of src/assetbuild/ reproduces the files of one recipe step (tools/asset_recipe.json).
tools/assetbuild/exporter_pins.json records, per step, a digest of each Python script the step runs
(the `*.py` words of its command, in this checkout or the decomp beside it) as it was when the native
step was last proven. A script edited since then means the native step may no longer match it:

    python3 tools/assetbuild/check_exporter_pins.py            # check (make test-asset-parity)
    python3 tools/assetbuild/check_exporter_pins.py --update status_pages[,b,...]
                                                                # after proving those steps again

The digest is the first 16 hex digits of the script's SHA-256. Only the scripts a step runs are
pinned, not the modules they import (their closure is large and shared by most steps): an edit to a
shared module is caught by the next proof against a fresh Python run. Without the decomp checkout,
its scripts are skipped and said so. Runs in well under a second.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DECOMP = ROOT.parent / 'extermination-decomp'
RECIPE = ROOT / 'tools' / 'asset_recipe.json'
PINS = ROOT / 'tools' / 'assetbuild' / 'exporter_pins.json'


def scripts(step: dict) -> list[tuple[str, Path]]:
    """(name as recorded, file) for each script the step's command runs."""
    base = DECOMP if step.get('cwd') == 'decomp' else ROOT
    out = []
    for word in step['cmd']:
        if not word.endswith('.py'):
            continue
        path = (base / word).resolve()
        if path.is_relative_to(ROOT):
            name = path.relative_to(ROOT).as_posix()
        elif path.is_relative_to(DECOMP.resolve()):
            name = 'decomp:' + path.relative_to(DECOMP.resolve()).as_posix()
        else:
            name = word
        out.append((name, path))
    return out


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()[:16]


def current(step: dict) -> dict[str, str | None]:
    return {name: (digest(p) if p.is_file() else None) for name, p in scripts(step)}


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--update', help='comma-separated steps proven again: record their scripts as they are now')
    ap.add_argument('--update-all', action='store_true', help='record every step (only after a whole-build proof)')
    a = ap.parse_args(argv)
    steps = {s['name']: s for s in json.loads(RECIPE.read_text())['steps']}
    pins = json.loads(PINS.read_text()) if PINS.is_file() else {}

    if a.update or a.update_all:
        names = list(steps) if a.update_all else [n for n in a.update.split(',') if n]
        for n in names:
            if n not in steps:
                print(f'unknown step {n}')
                return 2
            now = current(steps[n])
            if None in now.values():
                print(f'{n}: a script is missing ({", ".join(k for k, v in now.items() if v is None)})')
                return 2
            pins[n] = now
        pins = {n: pins[n] for n in steps if n in pins}       # recipe order, retired steps dropped
        PINS.write_text(json.dumps(pins, indent=1) + '\n')
        print(f'pinned {len(names)} step(s); {len(pins)} in {PINS.relative_to(ROOT)}')
        return 0

    stale, unpinned, skipped = [], [], set()
    for n, st in steps.items():
        if n not in pins:
            unpinned.append(n)
            continue
        for name, path in scripts(st):
            if not path.is_file():
                if name.startswith('decomp:') and not DECOMP.is_dir():
                    skipped.add(name)
                    continue
                stale.append(f'{n}: {name} is missing')
            elif pins[n].get(name) != digest(path):
                stale.append(f'{n}: {name} changed since the native step was proven')
    for line in stale:
        print('STALE', line)
    for n in unpinned[:20]:
        print('UNPINNED', n)
    if len(unpinned) > 20:
        print(f'... and {len(unpinned) - 20} more unpinned steps')
    if skipped:
        print(f'skipped {len(skipped)} decomp script(s): no checkout at {DECOMP}')
    if stale or unpinned:
        print('FAIL: re-prove these steps (tools/assetbuild/compare_native.py --steps ... --python, '
              'docs/NATIVE_ASSETS.md "Proof"), then record them with --update')
        return 1
    print(f'PASS exporter pins: {len(steps)} steps, every script as proven')
    return 0


if __name__ == '__main__':
    sys.exit(main())
