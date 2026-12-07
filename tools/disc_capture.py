#!/usr/bin/env python3
"""disc_capture.py - the EE RAM an area load leaves, rebuilt from the user's
disc alone, usable where an exporter reads a PCSX2 capture
(docs/DISC_ONLY.md "disc-foundation").

`DiscCapture(area, sub, cursor73c=None)` has the interface of
export_area01_common.Capture (.path, .name, .ram, .spad, .gs, .area) plus
`.disc = True`, `.table` (the ResourceTable model), `.ranges` (what the image
models) and `.cursor73c`. Its .ram is 32 MB:

  * the pinned boot ELF's load segment (export_disc_textures_gs.elf_image);
  * every resident region the boot, the title, the New Game and the area load
    leave, at its base in load order (a later load overwrites an earlier
    one): modules 0, 1, 0x1B, 0x1C and 3, the area's top block at
    D_0028A73C and, for a nested area, the sub's block at D_0028A740
    (export_disc_textures_gs.ResourceTable, extended to nested blocks);
  * each area sound bank's header bytes at its read address (001FF590(tag,
    0) reads entry 0 there; 001FB370 hands the payload to the IOP and moves
    the cursor past the header: bank_end);
  * D_0028A490[0 .. 0xAF): the pointer words and the six cursors;
  * D_00810700 .. D_00810704: area, sub, entry, and the two bytes 001FFCD0
    latches (D_00810703 = area at state 3, D_00810704 = sub at state 7, 0
    for a flat area, where D_00810701 is cleared too);
  * D_00289BC0: INDEX.IDX sector area + 4 (001FFCD0 state 2 reads it there);
  * the area overlay (extract/OVERLAY/<the ELF's D_00264E40 name>) at
    D_00275304[0] = 0x823500 (001FFCD0 states 0 / 1: 00200780 reads the
    whole file into the arena, 002009E0 zeroes header +0x14 bytes after it).

verify reports the claimed kinds (resident, bank, table, area, descriptor,
overlay) apart from the background the image carries without a claim (the
ELF segment and the overlay bss as loaded, the title module 1 at 0x01800000,
the caller's entry byte D_00810702, table words no modelled load writes).

Nothing is invented: what the game writes at run time (the bss, actor
pools, records, overlay data the scripts rewrite, the scratchpad, GS memory)
is not modelled; .spad and .gs are None. `verify` compares every modelled
range with every capture under the decomp's build/ whose last completed
load (D_00810703 / D_00810704) is the same (area, sub).

`cursor73c` is D_0028A73C as the area load leaves it. It grows with play
(each flat area's bank header stays allocated), so the exports pin it per
area / sub / profile in tools/disc_cursors.json; `pinned_cursor()` reads it.

Usage (port root):
  python3 tools/disc_capture.py verify [--area N --sub S] [--limit K]
  python3 tools/disc_capture.py dump --area 1 --sub 0 -o build/disc/a01/eeMemory.bin
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_disc_textures_gs as G  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
DECOMP = ROOT.parent / 'extermination-decomp'
ELF_PATH = DECOMP / 'config/SCUS_971.12'
OVERLAY_DIR = DECOMP / 'extract/OVERLAY'
CURSORS_PATH = ROOT / 'tools/disc_cursors.json'
ELF_SHA256 = G.ELF_SHA256

RAM_SIZE = 32 << 20
D_00810700 = 0x810700
D_00289BC0 = 0x289BC0
D_00275304 = 0x275304          # the overlay arena pointer (.data)
D_00264E40 = 0x264E40          # the 0x17 area overlay file names (.data)
AREA_FILES = 0x17
ELF_VADDR, ELF_OFFSET, ELF_FILESZ = 0x100000, 0x300, 0x175B00


def u32(b, a):
    return struct.unpack_from('<I', b, a)[0]


def read_elf(path: Path = ELF_PATH) -> bytes:
    elf = Path(path).read_bytes()
    if hashlib.sha256(elf).hexdigest() != ELF_SHA256:
        raise SystemExit(f'{path}: not the pinned SCUS-97112 boot ELF')
    return elf


def elf_word(elf: bytes, address: int) -> int:
    return u32(elf, address - ELF_VADDR + ELF_OFFSET)


def overlay_path(elf: bytes, area: int) -> Path:
    """The file 001FFCD0 state 0 reads for `area`: D_0028A3C0[area] is the
    boot's lookup of name D_00264E40[area] (export_module_loader.boot_tables)."""
    at = elf_word(elf, D_00264E40 + 4 * area) - ELF_VADDR + ELF_OFFSET
    name = elf[at:elf.index(b'\0', at)].decode('ascii')       # \OVERLAY\AREAnn.BIN;1
    return OVERLAY_DIR / name.split('\\')[-1].split(';')[0]


# ---------------------------------------------------------------------------
# The pinned cursor table


def load_cursors(path: Path = CURSORS_PATH) -> dict:
    return json.loads(Path(path).read_text())


def pinned_cursor(area: int, sub: int = 0, profile: str | None = None, path: Path = CURSORS_PATH) -> int:
    """D_0028A73C for (area, sub) in `profile` (None: the table's default
    profile for that area). Refuses an area / sub the table does not pin."""
    table = load_cursors(path)
    key = f'{area:02d}.{sub}'
    rows = table['areas'].get(key)
    if rows is None:
        raise SystemExit(f'{path}: no pinned D_0028A73C for area {area} sub {sub}')
    if profile is None:
        profile = rows.get('default') or next(iter(k for k in rows if k != 'default'))
    if profile not in rows:
        raise SystemExit(f'{path}: area {area} sub {sub} has no profile {profile!r} ({sorted(rows)})')
    return int(rows[profile]['cursor73c'], 16)


# ---------------------------------------------------------------------------
# The image


class DiscCapture:
    """The EE RAM after the load of (area, sub), rebuilt from the disc (see the
    module docstring). Same interface as export_area01_common.Capture."""

    disc = True

    def __init__(self, area: int, sub: int = 0, cursor73c: int | None = None, entry: int = 0,
                 profile: str | None = None, iso: Path | None = None, disc_dir: Path | None = None,
                 elf: bytes | None = None, model_disc: 'G.Disc | None' = None):
        if cursor73c is None:
            cursor73c = pinned_cursor(area, sub, profile)
        self.area_id, self.sub, self.entry, self.cursor73c = area, sub, entry, cursor73c
        self.name = f'disc_area{area:02d}_sub{sub}_{cursor73c:#x}'
        self.path = None
        self.spad = None
        self.gs = None
        elf = read_elf() if elf is None else elf
        d = model_disc if model_disc is not None else G.Disc(iso, disc_dir)
        self.table = t = G.ResourceTable(d, area, sub, cursor73c)
        mem = G.elf_image(elf)
        ranges = []      # (label, lo, hi, kind): what each byte last received

        def place(label, lo, data, kind):
            hi = lo + len(data)
            mem[lo:hi] = data
            kept = []
            for r in ranges:              # a later write hides the bytes it covers
                if r[2] <= lo or r[1] >= hi:
                    kept.append(r)
                    continue
                if r[1] < lo:
                    kept.append((r[0], r[1], lo, r[3]))
                if r[2] > hi:
                    kept.append((r[0], hi, r[2], r[3]))
            kept.append((label, lo, hi, kind))
            ranges[:] = sorted(kept, key=lambda r: r[1])

        place('ELF load segment', ELF_VADDR, bytes(mem[ELF_VADDR:ELF_VADDR + ELF_FILESZ]), 'elf')
        banks = {id(block): (caller, at, end) for caller, block, at, end in t.banks}
        for (caller, sector, base, size, _slots), block in zip(t.loads, t.blocks):
            if block is not None and id(block) in banks:
                # 001FF590(tag, 0): entry 0 at the cursor; 001FB370 keeps its header there
                bcaller, at, end = banks[id(block)]
                place(f'{bcaller}: {block.label} entry 0 (bank header)', at,
                      d.read(block.offset + block.entry(0)[0], end - at), 'bank')
            if not size or sector in (0x28, 0x29):
                continue
            place(f'{caller}: {block.label} resident', base, d.read(block.offset + block.resident, size),
                  'title' if sector == 1 else 'resident')
        place('D_0028A490[0 .. 0xAF)', G.TABLE_ADDRESS,
              b''.join(w.to_bytes(4, 'little') for w in t.words), 'table')
        sector = area + 4
        nested = u32(d.descriptor(sector), 0x18)
        latched = sub if nested else 0
        place('D_00810700 / D_00810701 (area, sub)', D_00810700, bytes([area, latched]), 'area')
        place('D_00810702 (entry: the caller\'s, not the load\'s)', D_00810700 + 2, bytes([entry]), 'entry')
        place('D_00810703 / D_00810704 (latched area, sub)', D_00810700 + 3, bytes([area, latched]), 'area')
        place(f'D_00289BC0: INDEX.IDX sector {sector}', D_00289BC0, d.descriptor(sector)[:0x800], 'descriptor')
        self.overlay = None
        path = overlay_path(elf, area)
        if path.exists():
            ov = path.read_bytes()
            arena = elf_word(elf, D_00275304)
            if ov[:4] != b'MWo3' or u32(ov, 8) != arena:
                raise SystemExit(f'{path}: not an MWo3 overlay for the arena {arena:#x}')
            bss = u32(ov, 0x14)
            place(f'{path.name} (MWo3 id {u32(ov, 4)})', arena, ov, 'overlay')
            place(f'{path.name} bss (zeroed by 002009E0)', arena + len(ov), bytes(bss), 'overlay-bss')
            self.overlay = dict(path=path, id=u32(ov, 4), arena=arena, size=len(ov), bss=bss)
        self.ram = bytes(mem)
        self.ranges = ranges

    @property
    def area(self):
        return tuple(self.ram[D_00810700:D_00810700 + 3])

    def modelled(self, kinds=None):
        """[(label, lo, hi)] of the ranges whose bytes the load decides (the
        ELF segment, the overlay and its bss are the load-time image that
        the game then rewrites in places)."""
        return [(l, lo, hi) for l, lo, hi, k in self.ranges if kinds is None or k in kinds]

    def write(self, path: Path) -> Path:
        """Writes .ram as an eeMemory.bin (for tools that take a capture
        path); returns the path. Disc-derived: write under ignored build/."""
        path = Path(path)
        path.parent.mkdir(parents=True, exist_ok=True)
        staged = path.with_name(f'{path.name}.{os.getpid()}.tmp')
        staged.write_bytes(self.ram)
        staged.replace(path)
        return path


# ---------------------------------------------------------------------------
# The proof over the recorded captures


def scan_captures(root: Path):
    """[(path, area, sub, D_0028A73C, area bytes)] of every 32 MB
    eeMemory.bin under `root` after an area load (a capture taken before
    any, D_0028A73C = 0, is skipped)."""
    out = []
    for dp, _dn, fn in os.walk(root):
        if 'eeMemory.bin' not in fn:
            continue
        p = Path(dp) / 'eeMemory.bin'
        if p.stat().st_size != RAM_SIZE:
            continue
        with open(p, 'rb') as f:
            f.seek(D_00810700)
            a = f.read(5)
            f.seek(G.TABLE_ADDRESS + 4 * G.CURSOR_SLOTS['D_0028A73C'])
            c73c = u32(f.read(4), 0)
        if not c73c:
            continue
        # D_00810703 is the last area 001FFCD0 completed; a sub change inside
        # the area (00200360, the nested block only) leaves D_00810704 behind,
        # so the sub is D_00810701 while D_00810700 still names that area
        sub = a[1] if a[0] == a[3] else a[4]
        out.append((p, a[3], sub, c73c, tuple(a)))
    return sorted(out)


def differing(a: bytes, b: bytes) -> int:
    try:
        import numpy as np
    except ImportError:
        return sum(1 for x, y in zip(a, b) if x != y)
    return int(np.count_nonzero(np.frombuffer(a, np.uint8) != np.frombuffer(b, np.uint8)))


def compare(dc: DiscCapture, ram: bytes, elf: bytes):
    """{kind: (bytes compared, bytes differing, [labels with differences])}
    plus the table-word detail."""
    out = {}
    written, wrong, history = table_detail(dc, ram)
    out['table'] = (4 * len(written), 4 * len(wrong), [f'D_0028A490[{i:#x}]' for i in wrong])
    out['table-history'] = (4 * (G.TABLE_WORDS - len(written)), 4 * len(history),
                            [f'{len(history)} words an earlier load left'] if history else [])
    for label, lo, hi, kind in dc.ranges:
        if kind == 'table':
            continue
        a, b = dc.ram[lo:hi], ram[lo:hi]
        bad = 0 if a == b else differing(a, b)
        n, nb, labels = out.get(kind, (0, 0, []))
        out[kind] = (n + hi - lo, nb + bad, labels + ([f'{label} ({bad})'] if bad else []))
    return out


def cell_directory_size(ram: bytes, base: int) -> int:
    """Bytes of the cell directory at `base` (*D_0028A5A8): the count word,
    the offsets and each hull's 0x1C header and primitives
    (export_area01_level.cell_directory)."""
    import export_area01_level as L
    return L.cell_directory(ram, base)[2]


def table_detail(dc: DiscCapture, ram: bytes):
    """Words the model writes (prefix modules, the area's slots, cursors)
    against the capture, and the words it leaves 0 that the capture holds
    from an earlier area ('history', not modelled)."""
    got = struct.unpack_from(f'<{G.TABLE_WORDS}I', ram, G.TABLE_ADDRESS)
    model = dc.table.words
    written = set()
    for _c, _s, _b, _n, slots in dc.table.loads:
        written.update(slots)
    written.update(G.CURSOR_SLOTS.values())
    wrong = [i for i in sorted(written) if got[i] != model[i]]
    history = [i for i in range(G.TABLE_WORDS) if i not in written and got[i] != model[i]]
    return written, wrong, history


# The kinds the image claims (the load decides every byte) and the background
# it carries without a claim: the ELF segment and the overlay bss as loaded
# (the game rewrites .data and the bss), the title module at 0x01800000
# (later kind-1 module loads and other areas' regions reuse that address),
# the caller's entry byte and the table words no load of the model writes.
CLAIMED = ('resident', 'bank', 'table', 'area', 'descriptor', 'overlay')


def verify(args):
    """Every modelled range against every capture whose last completed load
    is the same (area, sub, D_0028A73C). Per kind: captures byte-equal and
    differing bytes; per group the bytes that differ in every capture with
    the same captured value ('systematic': a model error, or a load-time /
    boot-time rewrite the model does not run) are listed by range."""
    import numpy as np
    elf = read_elf()
    d = G.Disc(args.iso, None)
    caps = scan_captures(Path(args.root))
    if args.area is not None:
        caps = [c for c in caps if c[1] == args.area and (args.sub is None or c[2] == args.sub)]
    groups = {}
    for p, area, sub, c73c, raw in caps:
        groups.setdefault((area, sub, c73c), []).append((p, raw))
    totals, rows, systematic, refused = {}, [], {}, []
    area_where, area_other = {}, []
    for (area, sub, c73c), members in sorted(groups.items()):
        try:
            dc = DiscCapture(area, sub, c73c, model_disc=d, elf=elf)
        except SystemExit as e:
            refused.append(dict(area=area, sub=sub, cursor73c=hex(c73c), captures=len(members), error=str(e)))
            print(f'area {area:2d} sub {sub} {c73c:#x}: {len(members)} captures: MODEL REFUSED: {e}')
            continue
        model = np.frombuffer(dc.ram, np.uint8)
        every, same, first, where = {}, {}, {}, {}
        cells_lo = dc.table.words[0x46]                 # *D_0028A5A8: the cell directory
        cells_hi = cells_lo + cell_directory_size(dc.ram, cells_lo)
        members = members[:args.limit or None]
        for p, raw in members:
            ram = p.read_bytes()
            res = compare(dc, ram, elf)
            if u32(ram, D_00289BC0) != area + 4:
                res['descriptor-reused'] = res.pop('descriptor')
            written, wrong, history = table_detail(dc, ram)
            rows.append(dict(capture=str(p.relative_to(args.root)), area=area, sub=sub, cursor73c=hex(c73c),
                             area_bytes=list(raw), words_written=len(written),
                             words_wrong=[hex(i) for i in wrong], words_history=len(history),
                             ranges={k: dict(bytes=n, differing=nb, where=lab[:6])
                                     for k, (n, nb, lab) in res.items()}))
            for k, (n, nb, _l) in res.items():
                t = totals.setdefault(k, [0, 0, 0, 0])
                t[0] += n
                t[1] += nb
                t[2] += 1
                t[3] += 1 if nb == 0 else 0
            got = np.frombuffer(ram, np.uint8)
            page = u32(ram, D_00289BC0)
            for label, lo, hi, kind in dc.ranges:
                if kind == 'resident' and '001FFCD0' in label:
                    idx = np.nonzero(got[lo:hi] != model[lo:hi])[0] + lo
                    cells = (idx >= cells_lo) & (idx < cells_hi)
                    # a kind-1 module (a page, a menu: 001FF830 at 0x01800000)
                    # loaded over the area region after the load: its header is
                    # the sector D_00289BC0 last read, and its A sections (read
                    # there for the GS upload) and resident region lie within
                    # the block's size from 0x01800000
                    paged = np.zeros(len(idx), bool)
                    if page != area + 4 and page < 0x40:
                        pblock = G.top_block(d, page)
                        paged = (idx >= G.TITLE_ADDRESS) & (idx < G.TITLE_ADDRESS + pblock.size)
                    w = where.setdefault(label, [0, 0, 0])
                    w[0] += int(np.count_nonzero(cells))
                    w[1] += int(np.count_nonzero(paged & ~cells))
                    w[2] += int(np.count_nonzero(~cells & ~paged))
                if kind not in ('resident', 'bank', 'overlay'):
                    continue
                dif = got[lo:hi] != model[lo:hi]
                if label not in every:
                    every[label], same[label], first[label] = dif, np.ones(hi - lo, bool), got[lo:hi].copy()
                else:
                    every[label] = every[label] & dif
                    same[label] &= got[lo:hi] == first[label]
        for label, (nc, npg, other) in where.items():
            c = area_where.setdefault('all', [0, 0, 0])
            c[0] += nc
            c[1] += npg
            c[2] += other
            if other:
                area_other.append(f'{area:02d}.{sub} {c73c:#x} {label}: {other}')
        for label, lo, hi, kind in dc.ranges:
            if label in every:
                n = int(np.count_nonzero(every[label] & same[label]))
                if n:
                    systematic.setdefault(f'{area:02d}.{sub} {c73c:#x}', {})[label] = n
        print(f'area {area:2d} sub {sub} {c73c:#x}: {len(members)} captures')
    if args.json:
        Path(args.json).write_text(json.dumps(dict(totals=totals, area_regions=area_where, area_other=area_other,
                                                   systematic=systematic, refused=refused, rows=rows),
                                              indent=1) + '\n')
    print('claimed:')
    for k, (n, nb, m, eq) in sorted(totals.items(), key=lambda kv: (kv[0] not in CLAIMED, kv[0])):
        print(f'  {k:18s} {eq}/{m} captures byte-equal; {nb} of {n} bytes differ'
              + ('' if k in CLAIMED else '   (background, no claim)'))
    nc, npg, other = area_where.get('all', [0, 0, 0])
    print(f'area regions: differing bytes {nc} in the cell directory (001A2370 hull re-transforms), '
          f'{npg} under a kind-1 module loaded at 0x01800000 later, {other} elsewhere')
    for line in area_other:
        print('  elsewhere: ' + line)
    print(f'systematic (every capture of a group, same value): '
          f'{sum(sum(v.values()) for v in systematic.values())} bytes in {len(systematic)} groups (--json)')
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest='cmd', required=True)
    v = sub.add_parser('verify', help='compare the model with every capture under --root')
    v.add_argument('--root', type=Path, default=DECOMP / 'build')
    v.add_argument('--area', type=int)
    v.add_argument('--sub', type=int)
    v.add_argument('--limit', type=int, default=0, help='captures per (area, sub, cursor) group (0: all)')
    v.add_argument('--iso', type=Path, default=None)
    v.add_argument('--json', type=Path)
    w = sub.add_parser('dump', help='write the image as an eeMemory.bin')
    w.add_argument('--area', type=int, required=True)
    w.add_argument('--sub', type=int, default=0)
    w.add_argument('--cursor', type=lambda s: int(s, 0))
    w.add_argument('--profile')
    w.add_argument('--iso', type=Path, default=None)
    w.add_argument('-o', '--out', type=Path, required=True)
    args = ap.parse_args(argv)
    if args.cmd == 'verify':
        return verify(args)
    dc = DiscCapture(args.area, args.sub, args.cursor, profile=args.profile, iso=args.iso)
    print(dc.write(args.out))
    return 0


if __name__ == '__main__':
    sys.exit(main())
