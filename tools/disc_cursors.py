#!/usr/bin/env python3
"""disc_cursors.py - regenerate tools/disc_cursors.json, the pinned load
cursor D_0028A73C per area / sub / export profile (docs/DISC_ONLY.md
"disc-foundation").

D_0028A73C grows with play: each flat area's sound bank header stays
allocated (001FFCD0 state 4 -> 001FB370 moves the cursor past it and no
caller moves it back), so the same area loads at different addresses after
different routes. An export that writes load addresses (the raw banks, the
world-model table address) must use the cursor its captures had; this table
records it so tools/disc_capture.DiscCapture can rebuild the same RAM from
the disc alone.

`derive` (needs the decomp's captures) runs every profile of
tools/level_asset_profiles.SUBS in its own process, takes the captures its
configure(profile, sub).captures() returns, and records D_0028A73C of the
first one (the capture the load map is built from) and whether all agree.
The first level (area 11, the New Game value of ResourceTable) is added as
profile "11". Only numbers and capture folder names are written.

Usage (port root): python3 tools/disc_cursors.py derive [--check]
"""
from __future__ import annotations

import argparse
import json
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'tools/disc_cursors.json'
D_0028A73C, D_00810700 = 0x28A73C, 0x810700

PROBE = r'''
import json, struct, sys
sys.path.insert(0, 'tools')
import level_asset_profiles as P
C = P.configure(sys.argv[1], int(sys.argv[2]))
rows = []
for c in C.captures():
    ram = c.ram
    rows.append(dict(path=str(c.path), area=list(ram[0x810700:0x810705]),
                     cursor73c=struct.unpack_from('<I', ram, 0x28A73C)[0]))
print('@@' + json.dumps(rows))
'''


def probe(profile: str, sub: int):
    res = subprocess.run([sys.executable, '-c', PROBE, profile, str(sub)], cwd=ROOT, capture_output=True, text=True)
    line = next((l for l in res.stdout.splitlines() if l.startswith('@@')), None)
    if res.returncode or line is None:
        return None, (res.stderr.strip().splitlines() or ['no output'])[-1]
    return json.loads(line[2:]), None


def short(path: str) -> str:
    p = Path(path)
    parts = p.parts
    return '/'.join(parts[parts.index('build') + 1:]) if 'build' in parts else p.name


def derive(args):
    sys.path.insert(0, str(ROOT / 'tools'))
    import level_asset_profiles as P
    import export_disc_textures_gs as G
    areas, problems = {}, []
    ng = G.ResourceTable(G.Disc())
    areas['11.0'] = {'default': '11', '11': dict(
        cursor73c=hex(ng.cursors['D_0028A73C']), source='ResourceTable (New Game straight into AREA11)',
        captures=0)}
    for profile, subs in P.SUBS.items():
        for sub in subs:
            rows, err = probe(profile, sub)
            if rows is None:
                problems.append(f'{profile} sub {sub}: {err}')
                print(f'{profile:5s} sub {sub}: FAILED {err}')
                continue
            first = rows[0]
            area = first['area'][3]                     # D_00810703: the last completed load
            values = sorted({r['cursor73c'] for r in rows})
            key = f'{area:02d}.{sub}'
            entry = areas.setdefault(key, {})
            entry[profile] = dict(cursor73c=hex(first['cursor73c']), first_capture=short(first['path']),
                                  captures=len(rows), all_equal=len(values) == 1,
                                  others=[hex(v) for v in values if v != first['cursor73c']])
            entry.setdefault('default', profile)
            print(f'{profile:5s} sub {sub}: area {area} D_0028A73C {first["cursor73c"]:#x} '
                  f'({len(rows)} captures{"" if len(values) == 1 else ", others " + str([hex(v) for v in values])})')
    table = dict(
        what='D_0028A73C as each export profile\'s load-map capture holds it after the area load '
             '(tools/disc_capture.py; regenerate with tools/disc_cursors.py derive). Keys: '
             '"<area>.<sub>"; "default" names the profile DiscCapture uses when none is given.',
        areas=dict(sorted(areas.items())))
    text = json.dumps(table, indent=1) + '\n'
    if args.check:
        same = OUT.exists() and OUT.read_text() == text
        print('disc_cursors.json ' + ('is current' if same else 'DIFFERS from the derivation'))
        return 0 if same else 1
    OUT.write_text(text)
    print(f'wrote {OUT} ({len(areas)} area/sub keys); {len(problems)} profiles failed')
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest='cmd', required=True)
    d = sub.add_parser('derive')
    d.add_argument('--check', action='store_true', help='compare with the committed table instead of writing')
    args = ap.parse_args(argv)
    return derive(args)


if __name__ == '__main__':
    sys.exit(main())
