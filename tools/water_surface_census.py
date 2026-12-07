#!/usr/bin/env python3
"""water_surface_census.py - where a water surface (0x5B) can reach 001E8B90.

001E8B90 (the water grid stamp, em_area01_render_hud.c) reads the four
0xA060-byte records at *D_00275C20. It returns at once while the area byte
D_00810700 is 0x10 (AREA16) or 0x15 (AREA21). 001E7780 zeroes D_00275C20 at
every area load and only the area inits that own water records set it again;
in any other area the records would be read from address 0 (the EE kernel's
memory, which the port does not model: the port fail-stops there).

Every caller reaches 001E8B90 from a water surface: 001860A0 / 0018AF50 /
0018B3E0 on a ray hit whose record byte +0x1A is 0x5B, 00187DE0 / 00187350
on the player's floor 0x5B (+0x23C), the creatures' water flags. A ray hit's
+0x1A is a grid node's attribute (0019DF10, kinds 0x5A..0x77) or the kind of
a static cell or class-4 actor (001A2AE0, kinds >= 0x5A, from the placement
table D_0024D7C0[area][sub] +8). This tool lists, per area and sub, the grid
nodes with attribute 0x5B (the port's exported EMCL grids) and the placements
of kind 0x5B (the boot ELF and the area's overlay), and checks that each lies
in an area whose init sets D_00275C20 or whose area byte makes 001E8B90
return. Exit 1 when one does not (the fail-stop would be reachable).

Usage (port root, macOS arm64; needs the decomp's extract/ and config/):
  python3 tools/water_surface_census.py
"""
import collections
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DECOMP = ROOT.parent / 'extermination-decomp'
sys.path.insert(0, str(DECOMP / 'tools'))
import area_overview as ao  # noqa: E402

# The area inits that store D_00275C20 (decomp src/overlays: AREA00 00824DC0,
# AREA01 00823A10, AREA04 00823AD0, AREA06 00824250, AREA19 00825080); the
# other inits leave 001E7780's zero.
SETS_RECORDS = {0x00, 0x01, 0x04, 0x06, 0x13}
RETURNS_EARLY = {0x10, 0x15}          # 001E8B90's own area test
AREAS = [0, 1, 2, 3, 4, 6, 7, 8, 11, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22]
# The exported grids: assets/**/areaNN.emcl, plus AREA11's (the snow scene)
# and the drawbridge scene's AREA01 copy.
EMCL = {'snow.emcl': 11, 'drawbridge.emcl': 1}


def emcl_area(name):
    if name in EMCL:
        return EMCL[name]
    return int(name[4:6]) if name.startswith('area') and name[4:6].isdigit() else None


def grid_water():
    found = collections.defaultdict(int)
    for path in sorted((ROOT / 'assets').rglob('*.emcl')):
        rel = str(path.relative_to(ROOT / 'assets'))
        area = emcl_area(path.name)
        if area is None:
            continue
        b = path.read_bytes()
        vc, pc = struct.unpack_from('<2I', b, 8)
        off = 0x30 + vc * 12
        n = sum(1 for i in range(pc) if b[off + i * 24 + 22] == 0x5B and b[off + i * 24 + 21] == 4)
        if n:
            found[(area, rel)] += n
    return found


def placement_water():
    elf = (DECOMP / 'config/SCUS_971.12').read_bytes()
    found = []
    for area in AREAS:
        img = ao.Image(elf, (DECOMP / f'extract/OVERLAY/AREA{area:02d}.BIN').read_bytes(), None)
        table = img.u32(ao.D_PLACE + 4 * area)
        if not table:
            continue
        for sub in sorted(ao.spawn_tables(img, area)):
            try:
                t = img.u32(table + 4 * sub)
                recs = ao.place_records(img, t) if t else []
            except KeyError:
                continue
            found += [(area, sub, r['index']) for r in recs if r['kind'] & 0xFF == 0x5B]
    return found


def main():
    bad = 0
    for (area, rel), n in sorted(grid_water().items()):
        ok = area in SETS_RECORDS or area in RETURNS_EARLY
        bad += not ok
        print(f'grid  AREA{area:02d} {rel}: {n} node(s) of attribute 0x5B -> {"ok" if ok else "REACHES ADDRESS 0"}')
    for area, sub, index in placement_water():
        ok = area in SETS_RECORDS or area in RETURNS_EARLY
        bad += not ok
        print(f'cell  AREA{area:02d} sub {sub}: placement [{index}] kind 0x5B -> {"ok" if ok else "REACHES ADDRESS 0"}')
    print('every water surface is in an area with water records or one 001E8B90 skips' if not bad
          else f'{bad} water surface(s) would reach the records at address 0')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
