#!/usr/bin/env python3
"""build_asset_recipe.py - write tools/asset_recipe.json, the ordered list tools/setup_assets.py runs.

    python3 tools/build_asset_recipe.py          # write it
    python3 tools/build_asset_recipe.py --check  # exit 1 if the committed file is out of date

The recipe is composed from two committed sources, never edited by hand:
  1. tools/asset_recipe_first_level.json: the first level from an empty assets/ (startup, New Game,
     AREA11 through its exit), with its exact commands and the steps asset_exporters.json lacks
     (decomp-side steps, movies, the scene manifest); proven from the disc alone (docs/DISC_ONLY.md
     "disc-scene"). It runs first, in its own order.
  2. tools/asset_exporters.json: every other export step, in its order, plus the producer steps
     PRODUCERS lists (each split step reads the files its producers write; docs/DISC_ONLY.md
     "disc-areas-b"), the reorders in MOVE_BEFORE and MOVE_AFTER, and the hand-run steps in EXTRA.
A step of (2) whose outputs a step of (1) also writes is an error: one file, one writer.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FIRST = ROOT / 'tools' / 'asset_recipe_first_level.json'
MAP = ROOT / 'tools' / 'asset_exporters.json'
OUT = ROOT / 'tools' / 'asset_recipe.json'

# split step -> the producer scripts that must run just before it (no arguments, port side)
PRODUCERS = {
    split: [f'tools/export_area{fam}_{kind}.py' for kind in ('level', 'tables', 'sfx')]
    for split, fam in (('area03x_split', '03x'), ('area13x_split', '13x'), ('area15_split', '15'),
                       ('area19s1_split', '19s1'), ('area19x_split', '19x'))
}
# step -> the step it must precede (with its producers): 19x's sub1.json is the reference 19s1's
# split compares with (same_as_sub0)
MOVE_BEFORE = {'area19x_split': 'area19s1_split'}
# steps neither source has: files a whole playthrough opens (the open() log of the guided run) whose
# writers were only run by hand (docs/STARTUP.md rows, area docs); (after step, step)
_MOVIES = ('E006S1', 'E007', 'E008S4', 'E010', 'E39S2', 'E46S4', 'E64S5')
_NPC_SHADOWS = ('2a', '2b', '2c', '2d', '2f', '30', '31', '33', '34')
# step -> steps that run just before it (and after its PRODUCERS): area03x_split copies whatever
# build/area03x/assets/tree/ holds, so the textures (world textures, shadow receivers, player
# texture packets of AREA03 subs 1/2 and AREA04 sub 1) must be there first
EXTRA_BEFORE = {
    'area03x_split': [{'name': f'area03x_textures@{prof}', 'cwd': 'port',
                       'cmd': ['python3', 'tools/export_area03x_textures.py', '--profile', prof],
                       'outputs': []} for prof in ('03x', '04x')],
}
# step -> the step it must follow, moved with the producers and EXTRA_BEFORE steps just before it.
# area03x_split compares each side file with the area's own export (AREA04's tables), and the AREA21
# ending background writes into assets/area21/sub0/, which second_half_all makes (its area21.json
# then does not list the ending file, as on the installed tree)
MOVE_AFTER = {'area03x_split': 'area04_tables', 'area21_ending_background': 'second_half_all'}
# outputs a step writes that asset_exporters.json does not list yet
_TEXTURE_FILES = (['player_texture_variants.json', 'world_texture_catalog.json']
                  + [f'world_textures_mode{m}_costume{c}.emot' for m in (0, 1) for c in (0, 1, 2)]
                  + ['world_textures_mode2_costume0.emot'])
EXTRA_OUTPUTS = {
    'area03x_split': [f'assets/levels/{a}/sub{s}/shadow_receivers.{e}'
                      for a, s in (('03', 1), ('03', 2), ('04', 1)) for e in ('emsr', 'json')]
                     # the three subs' texture files (area03x_textures@*, copied by the split)
                     + [f'assets/levels/{a}/sub{s}/{f}' for a, s in (('03', 1), ('03', 2), ('04', 1))
                        for f in _TEXTURE_FILES],
}
EXTRA = [
    ('game_over', {'name': 'ending_screens', 'cwd': 'port',
                   'cmd': ['python3', 'tools/export_game_over.py', '--module', '0x37'],
                   'outputs': [f'assets/startup/ending_{i}.{e}' for i in (0, 1) for e in ('emui', 'json')]}),
    (None, [{'name': f'movie_{m.lower()}', 'cwd': 'port',
             'cmd': ['python3', 'tools/export_movie.py', '--iso', '../extermination-decomp/Extermination-rebuilt.iso',
                     '--disc-path', f'/MOVIE/{m}.PSS', '--out', f'assets/movies/{m.lower()}.mov'],
             'outputs': [f'assets/movies/{m.lower()}.mov']} for m in _MOVIES]),
    (None, [{'name': f'npc{k}_shadow', 'cwd': 'decomp',
             'cmd': ['python3', 'tools/export_shadow_proxy.py', '--kind', f'0x{k.upper()}', '--player-emdl',
                     '../extermination-recomp/assets/player.emdl',
                     '--out', f'../extermination-recomp/assets/npc{k}_shadow.emdl'],
             'outputs': [f'assets/npc{k}_shadow.emdl']} for k in _NPC_SHADOWS]),
]


def compose() -> dict:
    first = json.loads(FIRST.read_text())['steps']
    steps_map = json.loads(MAP.read_text())['steps']
    have = {s['name'] for s in first}
    first_outputs = {o for s in first for o in s.get('outputs', [])}
    rest = []
    for name, s in steps_map.items():
        if name in have:
            continue
        clash = first_outputs.intersection(s.get('outputs', []))
        if clash:
            raise SystemExit(f'{name} writes {sorted(clash)[0]}, which a first-level step also writes')
        rest.append({'name': name, 'cwd': s.get('cwd', 'port'), 'cmd': s['cmd'],
                     'outputs': s.get('outputs', [])})
    names = [s['name'] for s in rest]
    for step, before in MOVE_BEFORE.items():
        moved = rest.pop(names.index(step))
        names.remove(step)
        rest.insert(names.index(before), moved)
        names.insert(names.index(before), step)
    out = []
    for s in rest:
        for script in PRODUCERS.get(s['name'], []):
            if not (ROOT / script).is_file():
                raise SystemExit(f'{script} (a producer of {s["name"]}) is missing')
            pname = Path(script).stem.removeprefix('export_')
            if pname in names:
                raise SystemExit(f'producer {pname} is already a step')
            out.append({'name': pname, 'cwd': 'port', 'cmd': ['python3', script], 'outputs': []})
        out.extend(EXTRA_BEFORE.get(s['name'], []))
        s['outputs'] = s['outputs'] + [o for o in EXTRA_OUTPUTS.get(s['name'], []) if o not in s['outputs']]
        out.append(s)
        for after, extra in EXTRA:
            if after == s['name']:
                out.extend(extra if isinstance(extra, list) else [extra])
    for after, extra in EXTRA:
        if after is None:
            out.extend(extra if isinstance(extra, list) else [extra])
        elif after not in names:
            raise SystemExit(f'EXTRA anchor {after} is not a step')
    for step, after in MOVE_AFTER.items():
        at = [s['name'] for s in out].index(step)
        lead = {f'{Path(x).stem.removeprefix("export_")}' for x in PRODUCERS.get(step, [])}
        lead |= {s['name'] for s in EXTRA_BEFORE.get(step, [])}
        start = at
        while start > 0 and out[start - 1]['name'] in lead:
            start -= 1
        block = out[start:at + 1]
        del out[start:at + 1]
        out[[s['name'] for s in out].index(after) + 1:0] = block
    steps = first + out
    # The last step: every world texture catalog an earlier step wrote becomes an index over one
    # store of distinct texels (tools/emot_store.py, docs/PERFORMANCE.md P36)
    import emot_store
    catalogs = sorted({o for s in steps for o in s.get('outputs', [])
                       if o.endswith('.emot') and o.removeprefix('assets/') not in emot_store.EXCLUDED})
    steps.append({'name': 'texture_store', 'cwd': 'port', 'cmd': ['python3', 'tools/emot_store.py'],
                  'outputs': [f'assets/{emot_store.STORE}'] + catalogs})
    seen = set()
    for s in steps:
        if s['name'] in seen:
            raise SystemExit(f'step {s["name"]} appears twice')
        seen.add(s['name'])
    return {'what': 'Every export step, in order, from the disc alone: run by tools/setup_assets.py. '
                    'Generated by tools/build_asset_recipe.py from asset_recipe_first_level.json and '
                    'asset_exporters.json; do not edit.',
            'steps': steps}


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--check', action='store_true')
    a = ap.parse_args(argv)
    text = json.dumps(compose(), indent=1) + '\n'
    if a.check:
        ok = OUT.is_file() and OUT.read_text() == text
        print('asset_recipe.json: ' + ('up to date' if ok else 'OUT OF DATE (run tools/build_asset_recipe.py)'))
        return 0 if ok else 1
    OUT.write_text(text)
    print(f'wrote {OUT.relative_to(ROOT)}: {len(json.loads(text)["steps"])} steps')
    return 0


if __name__ == '__main__':
    sys.exit(main())
