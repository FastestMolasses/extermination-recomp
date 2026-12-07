#!/usr/bin/env python3
"""check_foundations.py - prove the native builder's shared models against the Python ones.

    python3 tools/assetbuild/check_foundations.py [restab ...]

Runs build/em_assets with the named "check:" self-checks (src/assetbuild/checks/), each of which
writes checks/<name>.json, and compares it with the same model computed by the Python tools:

  restab   the resource table D_0028A490 (export_disc_textures_gs.ResourceTable) for the New Game
           load of every area/sub and for every pinned cursor in tools/disc_cursors.json: words,
           the New Game D_0028A73C and the (sector, base, size) of every load.
"""
from __future__ import annotations

import json
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1].parent
DECOMP = ROOT.parent / 'extermination-decomp'
ISO = DECOMP / 'Extermination-rebuilt.iso'
ELF = DECOMP / 'config' / 'SCUS_971.12'
SCRATCH = ROOT / 'build' / 'native_checks'


def python_restab(native: dict) -> dict:
    sys.path.insert(0, str(ROOT / 'tools'))
    import export_disc_textures_gs as G
    disc = G.Disc(ISO, None)
    cursors = json.loads((ROOT / 'tools/disc_cursors.json').read_text())['areas']
    out = {}
    for key in native:
        area_sub, _, profile = key.partition('/')
        area, sub = (int(x) for x in area_sub.split('.'))
        cursor = int(cursors[area_sub][profile]['cursor73c'], 16) if profile else None
        t = G.ResourceTable(disc, area, sub, cursor)
        out[key] = {'words': t.words, 'new_game_73c': t.new_game_73c,
                    'loads': [[sector, base, size] for _c, sector, base, size, _s in t.loads]}
    return out


CHECKS = {'restab': python_restab}


def main(argv: list[str]) -> int:
    names = argv or list(CHECKS)
    if subprocess.run(['make', '-s', 'em-assets'], cwd=ROOT).returncode:
        return 1
    if SCRATCH.exists():
        shutil.rmtree(SCRATCH)
    SCRATCH.mkdir(parents=True)
    rc = subprocess.run([str(ROOT / 'build/em_assets'), '--disc', str(ISO), '--elf', str(ELF),
                         '--out', str(SCRATCH), '--only', ','.join(f'check:{n}' for n in names)],
                        stdout=subprocess.DEVNULL).returncode
    if rc:
        print(f'em_assets failed (rc {rc})')
        return 1
    bad = 0
    for n in names:
        native = json.loads((SCRATCH / 'checks' / f'{n}.json').read_text())
        ref = CHECKS[n](native)
        diff = [k for k in native if native[k] != ref[k]]
        print(f'{n}: {len(native) - len(diff)}/{len(native)} cases identical' +
              (f'; differ: {", ".join(diff[:8])}' if diff else ''))
        bad += len(diff)
    shutil.rmtree(SCRATCH)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
