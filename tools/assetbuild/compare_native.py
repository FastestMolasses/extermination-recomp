#!/usr/bin/env python3
"""compare_native.py - prove native asset steps against the Python recipe's output.

    python3 tools/assetbuild/compare_native.py --steps startup_screens,movie_intro
    python3 tools/assetbuild/compare_native.py --all-native
    python3 tools/assetbuild/compare_native.py --check-table

Runs build/em_assets (make em-assets) for the given steps into a scratch tree, with --ref pointing
at a finished assets/ tree (the main checkout's, made by tools/setup_assets.py) so a step can read
the files earlier steps made, then compares every file each step wrote with the reference tree:
binaries and text byte for byte, JSON byte for byte or, when only fields the Python run records
about captures/verification differ, as "json-meta" with the differing keys named (docs/DISC_ONLY.md;
docs/NATIVE_ASSETS.md says which per file class). Exit 1 on any other difference.

--python first runs each step's Python command in THIS checkout (its assets/ must be its own
copy: `cp -cR ../extermination-recomp/assets assets` clones it copy-on-write on APFS; decomp-side
steps get their ../extermination-recomp/ paths pointed here) and compares against that fresh output:
the proof for steps whose files a later step edits in place (the reference tree holds only the
final edit).

--check-table checks src/assetbuild/ab_steps.c's step names against tools/asset_recipe.json.
"""
from __future__ import annotations

import argparse
import json
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DECOMP = ROOT.parent / 'extermination-decomp'
DEFAULT_REF = ROOT.parent / 'extermination-recomp' / 'assets'
DEFAULT_ISO = DECOMP / 'Extermination-rebuilt.iso'
DEFAULT_ELF = DECOMP / 'config' / 'SCUS_971.12'
SCRATCH = ROOT / 'build' / 'native_assets'


def table_names() -> list[str]:
    src = (ROOT / 'src/assetbuild/ab_steps.c').read_text()
    body = src[src.index('ab_step_names[] = {'):]
    body = body[:body.index('};')]
    return re.findall(r'"([^"]+)"', body)


def native_names() -> list[str]:
    src = (ROOT / 'src/assetbuild/ab_step_list.h').read_text()
    return [n for n in re.findall(r'BIND\("([^"]+)"', src) if not n.startswith('check:')]


def check_table() -> int:
    recipe = [s['name'] for s in json.loads((ROOT / 'tools/asset_recipe.json').read_text())['steps']]
    names = table_names()
    if names != recipe:
        print('ab_steps.c differs from tools/asset_recipe.json:')
        for i, (a, b) in enumerate(zip(names, recipe)):
            if a != b:
                print(f'  step {i + 1}: {a} != {b}')
                break
        print(f'  {len(names)} vs {len(recipe)} steps')
        return 1
    unknown = [n for n in native_names() if n not in recipe and not n.startswith('check:')]
    if unknown:
        print('ab_step_list.h binds unknown steps:', unknown)
        return 1
    print(f'step table matches the recipe ({len(recipe)} steps, {len(native_names())} native)')
    return 0


def json_diff(a, b, path='') -> list[str]:
    if type(a) != type(b):
        return [path or '/']
    if isinstance(a, dict):
        out = []
        for k in list(a) + [k for k in b if k not in a]:
            if k not in a or k not in b:
                out.append(f'{path}/{k}')
            else:
                out += json_diff(a[k], b[k], f'{path}/{k}')
        if not out and list(a) != list(b):
            out.append(f'{path} (key order)')
        return out
    if isinstance(a, list):
        if len(a) != len(b):
            return [path or '/']
        out = []
        for i, (x, y) in enumerate(zip(a, b)):
            out += json_diff(x, y, f'{path}[{i}]')
        return out
    return [] if a == b else [path or '/']


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--steps', help='comma-separated step names')
    ap.add_argument('--all-native', action='store_true')
    ap.add_argument('--check-table', action='store_true')
    ap.add_argument('--ref', type=Path, default=DEFAULT_REF)
    ap.add_argument('--iso', type=Path, default=DEFAULT_ISO)
    ap.add_argument('--elf', type=Path, default=DEFAULT_ELF)
    ap.add_argument('--out', type=Path, default=SCRATCH / 'out')
    ap.add_argument('--keep', action='store_true', help='keep the scratch tree')
    ap.add_argument('--python', action='store_true', help='compare with a fresh Python run here')
    a = ap.parse_args(argv)
    if a.check_table:
        return check_table()
    steps = native_names() if a.all_native else (a.steps or '').split(',')
    steps = [s for s in steps if s]
    if not steps:
        ap.error('give --steps or --all-native')
    if subprocess.run(['make', '-s', 'em-assets'], cwd=ROOT).returncode:
        return 1
    if a.python:
        local = ROOT / 'assets'
        if not local.is_dir() or local.is_symlink():
            ap.error('--python needs this checkout\'s own assets/ copy (see the docstring)')
        recipe = {x['name']: x for x in json.loads((ROOT / 'tools/asset_recipe.json').read_text())['steps']}
        py = DECOMP / '.venv' / 'bin' / 'python'
        for name in steps:
            st = recipe[name]
            cwd = DECOMP if st.get('cwd') == 'decomp' else ROOT
            cmd = [str(py) if c in ('python3', '.venv/bin/python', '../extermination-decomp/.venv/bin/python') else
                   (c.replace('../extermination-recomp/', str(ROOT) + '/') if st.get('cwd') == 'decomp' else c)
                   for c in st['cmd']]
            r = subprocess.run(cmd, cwd=cwd, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
            if r.returncode:
                print(f'python {name} failed:\n{r.stderr[-2000:]}')
                return 1
        a.ref = local
    if a.out.exists():
        shutil.rmtree(a.out)
    a.out.mkdir(parents=True)
    log = a.out.parent / 'log.tsv'
    cmd = [str(ROOT / 'build/em_assets'), '--disc', str(a.iso), '--out', str(a.out), '--ref', str(a.ref),
           '--log', str(log), '--only', ','.join(steps)]
    if a.elf:
        cmd += ['--elf', str(a.elf)]
    t0 = time.time()
    rc = subprocess.run(cmd, stdout=subprocess.DEVNULL).returncode
    dt = time.time() - t0
    if rc not in (0, 4):
        print(f'em_assets failed (rc {rc})')
        return 1
    rows = [line.split('\t') for line in log.read_text().splitlines() if line]
    bad = 0
    per_step: dict[str, list[str]] = {}
    for step, rel, _size in rows:
        mine, ref = a.out / rel, a.ref / rel
        if not ref.exists():
            verdict = 'no-reference'
            bad += 1
        elif mine.read_bytes() == ref.read_bytes():
            verdict = 'identical'
        elif rel.endswith('.json'):
            try:
                keys = json_diff(json.loads(mine.read_text()), json.loads(ref.read_text()))
            except ValueError:
                keys = ['(not JSON)']
            verdict = 'json-meta ' + ' '.join(keys[:6]) + (' ...' if len(keys) > 6 else '')
            bad += 1
        else:
            verdict = 'DIFFERENT'
            bad += 1
        per_step.setdefault(step, []).append(f'{verdict:12} {rel}')
    for step in steps:
        lines = per_step.get(step, [])
        same = sum(1 for l in lines if l.startswith('identical'))
        print(f'{step}: {same}/{len(lines)} identical')
        for l in lines:
            if not l.startswith('identical'):
                print('   ', l)
    print(f'native run {dt:.1f} s; {len(rows)} files, {bad} not identical')
    if not a.keep:
        shutil.rmtree(a.out)
        # the scratch trees a step wrote beside the default output folder ("../build/...")
        if a.out == SCRATCH / 'out' and (SCRATCH / 'build').is_dir():
            shutil.rmtree(SCRATCH / 'build')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
