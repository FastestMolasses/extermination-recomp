#!/usr/bin/env python3
"""The shared texture store (tools/emot_store.py) gives the game the same
textures as the version-1 catalogs (docs/PERFORMANCE.md P36).

Through the production parser (src/game/em_world_textures_live.c, compiled
with tests/level_texture_catalog_bridge.c):
  1. every (area, sub, mode, costume) the game can bind (areas 0..0x16, subs
     0..3, modes 0..3, costumes 0..3, through player_packet's rules and
     supported()) names catalogs that exist and load;
  2. each of those catalogs, and every other catalog the store holds, gives
     the same entries (TEX0, width, height, in order) with the same texels
     as the version-1 file: --old DIR's file (a tree from before the store),
     else the version-1 file rebuilt from the index (emot_store.read_v1);
  3. with --old, every catalog rebuilt from its index equals the old file
     byte for byte;
  4. an index with another store's id, an index without its store and a
     truncated index are refused.
Quick mode compares every requested catalog and a sample of the rest;
EM_TEST_FULL=1 (or --old) compares every catalog.

  python3 tools/test_texture_store.py [--new assets] [--old ../extermination-recomp/assets]
"""
from __future__ import annotations

import argparse
import ctypes as C
import json
import random
import subprocess
from pathlib import Path

import emot_store
import reference_mode as mode

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build' / 'texture_store'


def bridge():
    lib = OUT / 'parser.dylib'
    subprocess.run(['cc', '-O2', '-Wall', '-Wextra', '-Werror', '-shared', '-fPIC', '-Isrc', '-Wl,-dead_strip',
                    '-Wl,-exported_symbol,_level_texture_catalog_*', 'tests/level_texture_catalog_bridge.c',
                    '-o', str(lib)], cwd=ROOT, check=True)
    lib = C.CDLL(str(lib))
    lib.level_texture_catalog_paths.argtypes = [C.c_uint] * 4 + [C.c_char_p, C.c_uint]
    lib.level_texture_catalog_paths.restype = C.c_uint
    lib.level_texture_catalog_compare.argtypes = [C.c_char_p, C.c_char_p]
    lib.level_texture_catalog_compare.restype = C.c_longlong
    return lib


def requested(lib) -> dict:
    """{catalog path under assets/: [(area, sub, mode, costume)]}"""
    out: dict = {}
    buf = C.create_string_buffer(512)
    for area in range(0x17):
        for sub in range(4):
            for m in range(4):
                for c in range(4):
                    if lib.level_texture_catalog_paths(area, sub, m, c, buf, len(buf)):
                        for p in buf.value.decode().split('\n'):
                            if p:
                                out.setdefault(p.removeprefix('assets/'), []).append((area, sub, m, c))
    return out


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--new', type=Path, default=ROOT / 'assets')
    ap.add_argument('--old', type=Path)
    a = ap.parse_args(argv)
    OUT.mkdir(parents=True, exist_ok=True)
    lib = bridge()
    new = a.new.resolve()
    stored = emot_store.catalogs(new)
    wanted = requested(lib)
    missing = [p for p in wanted if not (new / p).is_file()]
    assert not missing, f'requested catalogs missing: {missing[:3]}'
    names = sorted(set(wanted) | set(stored))
    full = mode.FULL or a.old is not None
    rest = [n for n in names if n not in wanted]
    chosen = sorted(set(wanted) | (set(rest) if full else set(random.Random(36).sample(rest, min(8, len(rest))))))
    mode.banner(mode.part(len(chosen), len(names), 'catalogs'))
    if a.old:
        emot_store.check(a.old.resolve(), new)
    scratch = OUT / 'v1.emot'
    texels = 0
    for n in chosen:
        if a.old:
            old = a.old.resolve() / n
        elif n in emot_store.EXCLUDED:
            old = new / n
        else:
            old = scratch
            emot_store.replace(old, emot_store.read_v1(new / n))
        r = lib.level_texture_catalog_compare(str(old).encode(), str(new / n).encode())
        assert r > 0, f'{n}: the store gives other textures ({r})'
        texels += r
    # refusals: another store's id, no store, a truncated index (in a scratch tree whose store is a
    # link to the real one)
    v2 = next(n for n in stored if n in wanted)
    data = (new / v2).read_bytes()
    good = str(new / v2).encode()
    for case, blob, store in (('id', data[:0x18] + bytes(8) + data[0x20:], True), ('nostore', data, False),
                              ('truncated', data[:-1], True)):
        # a folder per case: the parser keeps a store mapped for the run, by path
        bad, link = OUT / 'bad' / case / v2, OUT / 'bad' / case / emot_store.STORE
        emot_store.replace(bad, blob)
        if link.is_symlink():
            link.unlink()
        if store:
            link.symlink_to(new / emot_store.STORE)
        assert lib.level_texture_catalog_compare(good, str(bad).encode()) == -2, case
        bad.unlink()
        if store:
            link.unlink()
    if scratch.exists():
        scratch.unlink()
    report = dict(catalogs=len(names), compared=len(chosen), requested=len(wanted),
                  combinations=sum(len(v) for v in wanted.values()), texel_bytes=texels,
                  old=str(a.old) if a.old else 'rebuilt from the index')
    (OUT / f'{mode.MODE}.json').write_text(json.dumps(report, indent=2) + '\n')
    print(f"texture store: PASS {len(chosen)} of {len(names)} catalogs equal through the game's parser "
          f"({len(wanted)} requested by {report['combinations']} bindings, {texels} texel bytes), 3 refusals")
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
