#!/usr/bin/env python3
"""texture_census.py - the run-time facts the world-texture exports read from
captures, pinned as numbers so the exports run from the disc alone.

A world-texture catalog's TEX0 key set (the texels are always the disc
replay, export_disc_textures_gs.FirstLevel.world) is the union of disc data
(the area's model bank, static/dynamic objects, shared producers) and four
run-time facts of each recorded capture:

  library   ["id@owner"]: live pool records (D_007A5640, stride
            0x2F0, +0x14 live, +0x10 owner) whose +0x44 is a chunk27 library
            model (export_area01_world_textures.library_bindings);
  resource  ["id@owner"]: the same for a nonzero D_0028A490 entry;
  face      ["owner@type"]: the face type (+0x0D) of every 001BA8E0 owner
            (export_area01_world_textures.resource_bindings);
  page      the TEX0 keys the page replay over the capture's DMA chains
            draws (level_texture_page.captured), with its counts;
  pair      (D_00810707, D_00810C60): the player's texture packet, which
            picks the variant file a capture's textures go to.

tools/texture_census.json holds, per scope "<profile>.<sub>"
(level_asset_profiles.SUBS), one row of those facts per capture (by name),
plus per export output the size and SHA-256 of its final key list
("outputs"). Numbers and capture names only: no disc bytes, no RAM.

With recorded captures an exporter reads the facts from them, as before,
and stops unless they equal the census row (when the scope has one). With
the disc-built image only (tools/disc_capture.DiscCapture: no capture, or
EM_DISC_ONLY=1) it takes the census row, skips the capture checks and stops
unless its final key list equals the census digest.

  python3 tools/texture_census.py derive [--profile P ...] [-j N]
      (needs the captures) regenerates the rows of the named profiles
      (default all) and writes tools/texture_census.json.
  python3 tools/texture_census.py check PROFILE
      (needs the captures) runs the census path over the pinned disc-built
      image (DiscCapture) beside the capture path and requires equal key
      lists and user labels for each of the profile's outputs.
"""
import argparse
import hashlib
import json
import os
import subprocess
import sys
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
CENSUS = TOOLS / 'texture_census.json'
_cache = None


def load():
    global _cache
    if _cache is None:
        _cache = json.loads(CENSUS.read_text()) if CENSUS.exists() else dict(scopes={}, outputs={})
    return _cache


def recorded(caps):
    """The captures that are recorded frames (not the disc-built image)."""
    return [c for c in caps if not getattr(c, 'disc', False)]


def disc_run(caps):
    return not recorded(caps)


def page_evidence(capture, elf):
    """The page replay of one capture: its drawn TEX0 keys and counts. The
    replayed microprograms must be the ELF's (an unknown program stops)."""
    import export_object_textures as O
    import level_texture_page as Page
    page, skip = Page.captured(capture)
    for address, _micro, count in page.mpg:
        off = address - 0x100000 + 0x300
        assert capture.ram[address:address+8*count] == elf[off:off+8*count], 'uploaded original program'
    drawn = {state[0] & O.CLD_MASK for prim, state, _ in page.gs.prims if prim & 16}
    return dict(keys=[f'{k:#x}' for k in sorted(drawn)], skipped_owner_units=len(skip),
                batches=sum(page.mscal_counts.values()))


def _unique(pairs):
    out = []
    for x in pairs:
        if x not in out:
            out.append(x)
    return out


def capture_evidence(capture, elf=None, page=False):
    """One capture's census row. Bindings are written "id@owner" (hex) and
    faces "owner@type", each once, in pool order; parse with bindings()."""
    import export_area01_world_textures as E
    library = E.library_bindings(capture)
    resource, face = E.resource_bindings(capture)
    row = dict(name=capture.name, pair=[capture.ram[0x810707], capture.ram[0x810C60]],
               library=_unique(f'{i:x}@{o:08X}' for i, o in library),
               resource=_unique(f'{i:x}@{o:08X}' for i, o in resource),
               face=_unique(f'{o:08X}@{t:x}' for o, t in face))
    if page:
        row['page'] = page_evidence(capture, elf)
    return row


def bindings(items):
    """[(a, b)] of a row's "a@b" hex strings."""
    return [tuple(int(x, 16) for x in item.split('@')) for item in items]


_said = set()


def evidence(scope, caps, elf=None, page=False):
    """Per-capture rows of `scope`: read from recorded captures (and compared
    with the census), or the census rows for the disc-built image."""
    row = load()['scopes'].get(scope)
    if disc_run(caps):
        if row is None:
            raise SystemExit(f'{scope}: no row in {CENSUS.name}; run texture_census.py derive with the captures')
        if scope not in _said:
            _said.add(scope)
            print(f'{scope}: run-time texture facts of {len(row["captures"])} captures from {CENSUS.name}; '
                  f'capture checks (GS freezes, kicks, page programs) skipped')
        if page and any('page' not in r for r in row['captures']):
            raise SystemExit(f'{scope}: the census row has no page replay')
        return row['captures']
    rows = [capture_evidence(c, elf, page) for c in caps]
    if row is None:
        print(f'note: {scope} has no row in {CENSUS.name} (texture_census.py derive); not compared')
        return rows
    have = {r['name']: r for r in row['captures']}
    for mine in rows:
        pinned = have.get(mine['name'])
        if pinned is None:
            raise SystemExit(f'{scope}: capture {mine["name"]} is not in {CENSUS.name} (texture_census.py derive)')
        for field in mine:
            if mine[field] != pinned.get(field):
                raise SystemExit(f'{scope}/{mine["name"]}: {field} differs from {CENSUS.name} '
                                 f'(texture_census.py derive)')
    return rows


def digest(keys):
    text = ','.join(f'{k:x}' for k in sorted(keys))
    return dict(count=len(keys), sha256=hashlib.sha256(text.encode()).hexdigest())


def check_keys(output, keys, caps):
    """The final key list of `output` must equal the census digest; the
    disc path refuses an output the census does not name."""
    pinned = load()['outputs'].get(output)
    mine = digest(keys)
    if pinned is None:
        if disc_run(caps):
            raise SystemExit(f'{output}: no key digest in {CENSUS.name}; refusing a disc-only catalog')
        print(f'note: {output} has no key digest in {CENSUS.name}; not compared')
        return
    if pinned != mine:
        raise SystemExit(f'{output}: {mine["count"]} keys differ from the census ({pinned["count"]}); '
                         'refusing to write (texture_census.py derive if the captures changed)')


# ---------------------------------------------------------------------------
# Generator


def derive_scope(profile):
    """One profile's rows (one process per profile: level_asset_profiles
    configures one area per process)."""
    import level_asset_profiles as P
    import export_level_world_textures as LW
    out = dict(scopes={}, outputs={})
    for sub in P.SUBS[profile]:
        C = P.configure(profile, sub)
        caps = C.captures()
        if disc_run(caps):
            raise SystemExit(f'{profile}/{sub}: derive needs the recorded captures')
        elf = C.read_elf()
        rows = [capture_evidence(c, elf, page=True) for c in caps]
        scope = f'{profile}.{sub}'
        out['scopes'][scope] = dict(area=C.AREA, sub=sub, captures=rows)
        keys, _ = LW.collect(C, caps, rows=rows)
        out['outputs'][f'level_world_textures/{scope}'] = digest(keys)
        if profile == '01':
            import export_area01_world_textures as E
            image = C.LoadedImage(C.build_load_map(caps[0])[0])
            out['outputs']['area01_world_textures'] = digest(E.collect(image, caps[0], elf, rows[0]))
        if profile in ('00', '02', '04'):
            import importlib
            X = importlib.import_module(f'export_area{profile}_world_textures')
            image = C.LoadedImage(C.build_load_map(caps[0])[0])
            out['outputs'][f'area{profile}_world_textures/{sub}'] = digest(
                X.collect(image, caps, elf, X.A0.read_overlay(), rows))
    return out


def check_scope(profile):
    """With the captures present: the key lists (and every user label) the
    census path gives over the pinned disc-built image equal the capture
    path's, for each output of `profile`. Lets the disc path be proved for a
    profile whose own captures() has no disc fallback yet."""
    import disc_capture as DC
    import level_asset_profiles as P
    import export_level_world_textures as LW
    lines = []
    for sub in P.SUBS[profile]:
        C = P.configure(profile, sub)
        caps = C.captures()
        if disc_run(caps):
            raise SystemExit(f'{profile}/{sub}: check needs the recorded captures')
        elf = C.read_elf()
        dc = DC.DiscCapture(C.AREA, sub, DC.pinned_cursor(C.AREA, sub, profile), elf=elf)
        rows = evidence(f'{profile}.{sub}', caps, elf, page=True)
        pinned = evidence(f'{profile}.{sub}', [dc], elf, page=True)
        results = []
        got, inv = LW.collect(C, caps, rows=rows)
        want, inv_disc = LW.collect(C, [dc], rows=pinned)
        results.append((f'level_world_textures/{profile}.{sub}', got, want, inv == inv_disc))
        if profile in ('00', '01', '02', '04'):
            import importlib
            if profile == '01':
                import export_area01_world_textures as X
                run = lambda cs, rs: X.collect(C.LoadedImage(C.build_load_map(cs[0])[0]), cs[0], elf, rs[0])
                name = 'area01_world_textures'
            else:
                X = importlib.import_module(f'export_area{profile}_world_textures')
                run = lambda cs, rs: X.collect(C.LoadedImage(C.build_load_map(cs[0])[0]), cs, elf,
                                               X.A0.read_overlay(), rs)
                name = f'area{profile}_world_textures/{sub}'
            results.append((name, run(caps, rows), run([dc], pinned), True))
        for name, got, want, same_inventory in results:
            check_keys(name, want, [dc])
            if got != want or not same_inventory:
                raise SystemExit(f'{name}: the disc-image census path differs from the captures '
                                 f'({len(got)} vs {len(want)} keys)')
            lines.append(f'{name}: {len(want)} keys, labels equal ({dc.name})')
    return lines


def dump(census):
    """One line per capture row: diffable and small."""
    lines = ['{', ' "scopes": {']
    scopes = sorted(census['scopes'])
    for i, scope in enumerate(scopes):
        s = census['scopes'][scope]
        lines.append(f'  {json.dumps(scope)}: {{"area": {s["area"]}, "sub": {s["sub"]}, "captures": [')
        rows = s['captures']
        for j, r in enumerate(rows):
            lines.append('   ' + json.dumps(r, separators=(',', ':')) + (',' if j < len(rows) - 1 else ''))
        lines.append('  ]}' + (',' if i < len(scopes) - 1 else ''))
    lines.append(' },')
    items = sorted(census['outputs'].items())
    lines.append(' "outputs": {')
    for j, (k, v) in enumerate(items):
        lines.append(f'  {json.dumps(k)}: {json.dumps(v, sort_keys=True)}' + (',' if j < len(items) - 1 else ''))
    lines.append(' }')
    lines.append('}')
    return '\n'.join(lines) + '\n'


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest='cmd', required=True)
    d = sp.add_parser('derive')
    d.add_argument('--profile', action='append')
    d.add_argument('-j', type=int, default=4)
    s = sp.add_parser('scope')
    s.add_argument('profile')
    k = sp.add_parser('check')
    k.add_argument('profile')
    args = ap.parse_args(argv)
    if args.cmd == 'check':
        print('\n'.join(check_scope(args.profile)))
        return
    if args.cmd == 'scope':
        if os.environ.get('EM_DISC_ONLY') == '1':
            raise SystemExit('derive reads the captures: unset EM_DISC_ONLY')
        print(json.dumps(derive_scope(args.profile)))
        return
    import level_asset_profiles as P
    profiles = args.profile or list(P.SUBS)
    census = load()
    census = dict(scopes=dict(census['scopes']), outputs=dict(census['outputs']))
    pending = list(profiles)
    running = {}
    failed = []
    while pending or running:
        while pending and len(running) < args.j:
            p = pending.pop(0)
            running[p] = subprocess.Popen([sys.executable, str(TOOLS / 'texture_census.py'), 'scope', p],
                                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, cwd=TOOLS.parent)
        done = None
        for p, proc in running.items():
            if proc.poll() is not None:
                done = p
                break
        if done is None:
            p, proc = next(iter(running.items()))
            proc.wait()
            done = p
        proc = running.pop(done)
        stdout, stderr = proc.communicate()
        if proc.returncode:
            failed.append(done)
            print(f'{done}: FAILED rc {proc.returncode}: {stderr.strip().splitlines()[-1:] or stdout[-300:]}')
            continue
        part = json.loads(stdout.strip().splitlines()[-1])
        for name in ('scopes', 'outputs'):
            census[name].update(part[name])
        n = sum(len(v['captures']) for v in part['scopes'].values())
        print(f'{done}: {len(part["scopes"])} subs, {n} captures, {len(part["outputs"])} key digests', flush=True)
    CENSUS.write_text(dump(census))
    print(f'wrote {CENSUS} ({CENSUS.stat().st_size} bytes)' + (f'; failed: {failed}' if failed else ''))
    if failed:
        sys.exit(1)


if __name__ == '__main__':
    sys.path.insert(0, str(TOOLS))
    main()
