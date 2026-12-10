#!/usr/bin/env python3
"""The shared texture store: the world texture catalogs (.emot) as small
indexes over one file of distinct texels (docs/PERFORMANCE.md P36).

The world texture catalogs are written per (area, sub, mode, costume): 255
files, 1,534 MiB, of which 94 MiB are distinct textures (the variants of a
sub share nearly every texture, and many subs share textures with others).
This step, the recipe's last, keeps every catalog's bytes and stores each
distinct texture once:

  assets/world_textures.emts (the store), little-endian:
    0x00 'EMTS', u32 version 1, u32 texture count, u32 0
    0x10 u64 texel bytes, u8[8] id (the first 8 bytes of the texels' SHA-256)
    0x20 the texels of each distinct texture, in first-use order (catalogs
         in path order, each catalog's entries in table order)

  every catalog (.emot version 2, the index), little-endian:
    0x00 'EMOT', u32 version 2, u32 n, u32 0
    0x10 u32 the version-1 file's size, u32 0, u8[8] the store's id
    0x20 char[32] the store's path relative to this file's folder (NUL padded)
    0x40 n entries of 32 bytes: the version-1 entry unchanged (u64 TEX0, u32
         width, u32 height, u32 the version-1 offset, u32 0) and u64 the
         texels' offset in the store

A version-2 catalog holds every byte of its version-1 file: the header and
the table are the entries' first 24 bytes, the texels are the store's bytes
at the entry's store offset, at the version-1 offset (read_v1 rebuilds it,
and the step refuses a version-1 file that it could not rebuild exactly).
The game's reader (src/game/em_world_textures_live.c) accepts both versions;
the store is mapped, not read.

Left out: scene_snow/object_textures.emot and page_textures.emot (EXCLUDED):
many tests and two GPU programs read them directly (6.4 MiB).

The native builder's texture_store step (src/assetbuild/steps/texture_store.c)
writes the same bytes.

Usage (port root):
  python3 tools/emot_store.py                     # assets/ in place (the recipe step)
  python3 tools/emot_store.py --assets A --out B  # read A's catalogs, write the store and indexes to B
  python3 tools/emot_store.py --check OLD NEW     # every catalog of NEW (through its store) equals OLD's file
"""
from __future__ import annotations

import argparse
import hashlib
import os
import struct
import sys
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[1]
STORE = 'world_textures.emts'
EXCLUDED = frozenset({'scene_snow/object_textures.emot', 'scene_snow/page_textures.emot'})
V1_HEAD, V1_ENTRY = 0x10, 24
V2_HEAD, V2_ENTRY = 0x40, 32
STORE_HEAD = 0x20
REL_MAX = 32


def u32(b, at):
    return struct.unpack_from('<I', b, at)[0]


def parse_v1(data: bytes, name: str = 'catalog'):
    """[(entry bytes, offset, size)] of a version-1 catalog whose every byte is
    its header, its table or an entry's texels (the exporters' layout)."""
    if len(data) < V1_HEAD or data[:4] != b'EMOT' or u32(data, 4) != 1 or u32(data, 12):
        raise SystemExit(f'{name}: not a version-1 EMOT catalog')
    n = u32(data, 8)
    end = V1_HEAD + V1_ENTRY * n
    if end > len(data):
        raise SystemExit(f'{name}: truncated table')
    rows, spans = [], []
    for i in range(n):
        e = data[V1_HEAD + V1_ENTRY * i:V1_HEAD + V1_ENTRY * (i + 1)]
        _, w, h, at, z = struct.unpack('<Q4I', e)
        size = 4 * w * h
        if z or at < end or at + size > len(data):
            raise SystemExit(f'{name}: entry {i} outside the file')
        rows.append((e, at, size))
        spans.append((at, size))
    pos = end
    for at, size in sorted(spans):           # every texel byte is an entry's
        if at > pos:
            raise SystemExit(f'{name}: bytes {pos:#x}..{at:#x} belong to no entry')
        pos = max(pos, at + size)
    if pos != len(data):
        raise SystemExit(f'{name}: trailing bytes after {pos:#x}')
    return rows


class Store:
    """A store file's texels, by file offset."""

    def __init__(self, path: Path):
        self.path = path
        self.data = path.read_bytes()
        d = self.data
        if len(d) < STORE_HEAD or d[:4] != b'EMTS' or u32(d, 4) != 1 or u32(d, 12):
            raise SystemExit(f'{path}: not an EMTS store')
        size = struct.unpack_from('<Q', d, 0x10)[0]
        if STORE_HEAD + size != len(d):
            raise SystemExit(f'{path}: size differs from its header')
        self.id = d[0x18:0x20]


_STORES: dict = {}


def store_for(index: Path, data: bytes) -> tuple:
    rel = data[0x20:0x20 + REL_MAX].rstrip(b'\0').decode()
    path = Path(os.path.normpath(index.parent / rel))
    if path not in _STORES:
        _STORES[path] = Store(path)
    st = _STORES[path]
    if data[0x18:0x20] != st.id:
        raise SystemExit(f'{index}: its store {path} is another build (id differs)')
    return st


def read_v1(path: Path) -> bytes:
    """The version-1 bytes of a catalog of either version."""
    data = Path(path).read_bytes()
    if len(data) >= 8 and data[:4] == b'EMOT' and u32(data, 4) == 1:
        return data
    if len(data) < V2_HEAD or data[:4] != b'EMOT' or u32(data, 4) != 2 or u32(data, 12) or u32(data, 0x14):
        raise SystemExit(f'{path}: not an EMOT catalog')
    n, size = u32(data, 8), u32(data, 0x10)
    if V2_HEAD + V2_ENTRY * n != len(data):
        raise SystemExit(f'{path}: index size differs from its count')
    st = store_for(Path(path), data)
    out = bytearray(size)
    out[:V1_HEAD] = struct.pack('<4s3I', b'EMOT', 1, n, 0)
    for i in range(n):
        e = data[V2_HEAD + V2_ENTRY * i:V2_HEAD + V2_ENTRY * (i + 1)]
        _, w, h, at, _ = struct.unpack_from('<Q4I', e)
        off = struct.unpack_from('<Q', e, 24)[0]
        texels = 4 * w * h
        if off < STORE_HEAD or off + texels > len(st.data) or at + texels > size:
            raise SystemExit(f'{path}: entry {i} outside its store or file')
        out[V1_HEAD + V1_ENTRY * i:V1_HEAD + V1_ENTRY * (i + 1)] = e[:V1_ENTRY]
        out[at:at + texels] = st.data[off:off + texels]
    out = bytes(out)
    parse_v1(out, str(path))                 # the rebuilt file is a whole version-1 file
    return out


def catalogs(root: Path) -> list:
    """The catalogs the store holds: every .emot under root but EXCLUDED, in
    PurePosixPath order (the native builder's ab_path_sort)."""
    names = [PurePosixPath(p.relative_to(root).as_posix()) for p in root.rglob('*.emot') if p.is_file()]
    return [str(n) for n in sorted(names) if str(n) not in EXCLUDED]


def replace(path: Path, data: bytes) -> None:
    """Write through a new file and a rename: a link in place (a worktree's
    assets) is replaced, never written through."""
    path.parent.mkdir(parents=True, exist_ok=True)
    part = path.with_name(path.name + '.part')
    if part.is_symlink() or part.exists():
        part.unlink()
    part.write_bytes(data)
    os.replace(part, path)


def build(src: Path, out: Path) -> dict:
    names = catalogs(src)
    if not names:
        raise SystemExit(f'{src}: no catalogs')
    v1 = {n: read_v1(src / n) for n in names}        # everything read before anything is written
    blobs: dict = {}
    texels = bytearray()
    placed = {}
    for n in names:
        rows = []
        for e, at, size in parse_v1(v1[n], n):
            b = v1[n][at:at + size]
            off = blobs.get(b)
            if off is None:
                off = blobs[b] = STORE_HEAD + len(texels)
                texels += b
            rows.append((e, off))
        placed[n] = rows
    sid = hashlib.sha256(texels).digest()[:8]
    store = struct.pack('<4s3IQ', b'EMTS', 1, len(blobs), 0, len(texels)) + sid + bytes(texels)
    replace(out / STORE, store)
    for n in names:
        rel = os.path.relpath(STORE, PurePosixPath(n).parent.as_posix() or '.').replace(os.sep, '/')
        if len(rel.encode()) >= REL_MAX:
            raise SystemExit(f'{n}: the store path {rel} is too long')
        head = struct.pack('<4s5I', b'EMOT', 2, len(placed[n]), 0, len(v1[n]), 0) + sid
        head += rel.encode().ljust(REL_MAX, b'\0')
        replace(out / n, head + b''.join(e + struct.pack('<Q', off) for e, off in placed[n]))
    return dict(catalogs=len(names), v1_bytes=sum(len(b) for b in v1.values()),
                textures=len(blobs), store_bytes=len(store),
                index_bytes=sum(V2_HEAD + V2_ENTRY * len(r) for r in placed.values()))


def check(old: Path, new: Path) -> int:
    """Every catalog of new, read through its store, equals old's file byte
    for byte; the two trees hold the same catalogs."""
    a, b = catalogs(old), catalogs(new)
    if a != b:
        raise SystemExit(f'catalog lists differ: {sorted(set(a) ^ set(b))[:5]}')
    texels = 0
    for n in a:
        ref = (old / n).read_bytes()
        got = read_v1(new / n)
        if got != ref:
            raise SystemExit(f'{n}: differs from the old catalog')
        texels += sum(size for _, _, size in parse_v1(ref, n))
    print(f'emot store check: {len(a)} catalogs equal byte for byte ({texels} texel bytes)')
    return 0


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--assets', type=Path, default=ROOT / 'assets')
    ap.add_argument('--out', type=Path)
    ap.add_argument('--check', nargs=2, type=Path, metavar=('OLD', 'NEW'))
    a = ap.parse_args(argv)
    if a.check:
        return check(*a.check)
    r = build(a.assets, a.out or a.assets)
    print(f"texture store: {r['catalogs']} catalogs, {r['v1_bytes']} bytes -> "
          f"{r['textures']} textures, store {r['store_bytes']} + indexes {r['index_bytes']} bytes")
    return 0


if __name__ == '__main__':
    sys.exit(main())
