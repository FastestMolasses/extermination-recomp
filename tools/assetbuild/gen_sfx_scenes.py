#!/usr/bin/env python3
"""gen_sfx_scenes.py - the sound-id lists export_sfx_registry.py takes from the decomp's
tools/gen_sfx_registry.py, as a committed table for the native builder.

    python3 tools/assetbuild/gen_sfx_scenes.py          # write tools/sfx_registry_scenes.json
    python3 tools/assetbuild/gen_sfx_scenes.py --check  # exit 1 if it is out of date

export_sfx_registry.scene_ids() reads gen_sfx_registry.SCENES (each preset scene's area, overlay,
placement-table address and id list) and census_ids() reads FIRST_LEVEL_AREA and
first_level_ids(). Those are committed constants of the decomp repository (no disc bytes); the
native builder carries them through tools/assetbuild/gen_data.py. The door ids each scene adds
come from the disc (the overlay's placement table and the ELF's D_0024DB80 pairs) and are read
natively, not stored here.
"""
from __future__ import annotations

import importlib.util
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DECOMP = ROOT.parent / 'extermination-decomp'
OUT = ROOT / 'tools/sfx_registry_scenes.json'


def render() -> str:
    spec = importlib.util.spec_from_file_location('gen_sfx_registry', DECOMP / 'tools/gen_sfx_registry.py')
    reg = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(reg)
    table = dict(
        what='tools/gen_sfx_registry.py (decomp) SCENES and the first-level census ids, in the order '
             'export_sfx_registry.scene_ids() / census_ids() read them; written by '
             'tools/assetbuild/gen_sfx_scenes.py',
        scenes=[dict(name=name, area=s['area'], overlay=s['overlay'], table_vaddr=s['table_vaddr'],
                     ids=list(s['ids'])) for name, s in reg.SCENES.items()],
        first_level_area=reg.FIRST_LEVEL_AREA,
        first_level_ids=list(reg.first_level_ids()))
    return json.dumps(table, indent=1) + '\n'


def main() -> int:
    text = render()
    if '--check' in sys.argv[1:]:
        ok = OUT.is_file() and OUT.read_text() == text
        print('sfx_registry_scenes.json: ' + ('up to date' if ok else 'OUT OF DATE (run tools/assetbuild/gen_sfx_scenes.py)'))
        return 0 if ok else 1
    OUT.write_text(text)
    print(f'wrote {OUT.relative_to(ROOT)}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
