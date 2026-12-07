#!/usr/bin/env python3
"""check_foundations.py - prove the native builder's shared models against the Python ones.

    python3 tools/assetbuild/check_foundations.py [restab ...]

Runs build/em_assets with the named "check:" self-checks (src/assetbuild/checks/), each of which
writes checks/<name>.json, and compares it with the same model computed by the Python tools:

  restab   the resource table D_0028A490 (export_disc_textures_gs.ResourceTable) for the New Game
           load of every area/sub and for every pinned cursor in tools/disc_cursors.json: words,
           the New Game D_0028A73C and the (sector, base, size) of every load.
  firstframe  AREA11's first world frame on the EE interpreter (export_disc_state.first_frame):
           SHA-256 of the EE RAM and scratchpad, the actor list, freed nodes, every DMA kick.
  iop      the sound driver's effect dispatcher on the IOP interpreter (export_spu2_effects.execute):
           400 command sequences, the SPU2 register page and its written mask.
  gsworld  GS local memory from the disc uploads (export_disc_textures_gs.FirstLevel): the New Game
           world of nine area/sub/mode/costume cases, three status pages open and closed.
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


def python_gsworld(native: dict) -> dict:
    import hashlib
    import re
    sys.path.insert(0, str(ROOT / 'tools'))
    import export_disc_textures_gs as G
    fl = G.FirstLevel(G.Disc(ISO, None), check_extract=False)

    def row(gs):
        cov = bytearray(G.LOCALMEM // 256)
        for b in gs.covered:
            cov[b] = 1
        return [hashlib.sha256(gs.lm).hexdigest(), hashlib.sha256(cov).hexdigest()]
    out, base = {}, None
    for key in native:
        m = re.fullmatch(r'world (\d+)\.(\d+) mode (\d+) costume (\d+)', key)
        if m:
            out[key] = row(fl.world(*(int(x) for x in m.groups())))
            continue
        base = base or fl.world()
        m = re.fullmatch(r'page (0x[0-9a-f]+)( closed)?', key)
        page = fl.page(base, int(m[1], 16))
        out[key] = row(fl.page_close(page) if m[2] else page)
    return out


def python_firstframe(native: dict) -> dict:
    import hashlib
    sys.path.insert(0, str(ROOT / 'tools'))
    import export_disc_textures_gs as G
    import export_disc_state as D
    st = D.first_frame(G.Disc(ISO, None), ELF.read_bytes())
    return {'mem_sha256': hashlib.sha256(st.mem).hexdigest(), 'spad_sha256': hashlib.sha256(st.spad).hexdigest(),
            'nodes': st.first_tick_nodes, 'freed': st.freed,
            'kicks': [[k['channel'], k['chcr'], k['madr'], k['qwc'], k['tadr']] for k in st.kicks],
            'flame_held': sum(1 for b in st.boundaries if b.startswith('008235F0'))}


def python_iop(native: dict) -> dict:
    import hashlib
    import importlib.util
    sys.path.insert(0, str(ROOT / 'tools'))
    import export_spu2_effects as S
    import iop_disc_image
    spec = importlib.util.spec_from_file_location('spu2_effect_oracle', ROOT / 'tools/test_iop_stream_reference.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    _, irx = module.iso_file(ISO, '/IRX/SNDN2DRV.IRX')
    _, libsd = module.iso_file(ISO, '/IRX/LIBSD.IRX')
    oracles = []
    for bases in (None, S.ALTERNATE_BASES):
        image = iop_disc_image.sound_image(libsd, irx, bases)
        image.ram[S.STACK_RESIDUE_ADDRESS:S.STACK_RESIDUE_ADDRESS + 8] = bytes(8)
        image.ram[S.STACK_RESIDUE_ADDRESS + 4:S.STACK_RESIDUE_ADDRESS + 8] = S.STACK_RESIDUE[1].to_bytes(4, 'little')
        oracles.append(module.DriverOracle(irx, bytes(image.ram)))
    out = {}
    for key, case in native.items():
        regs, written = S.execute(oracles[case['moved']], case['commands'])
        mask = bytes(1 if x in written else 0 for x in range(0x800))
        out[key] = dict(case, sha256=hashlib.sha256(regs + mask).hexdigest())
    return out


def python_model(native: dict) -> dict:
    import contextlib
    import hashlib
    import io
    import struct
    sys.path.insert(0, str(ROOT / 'tools'))
    import export_disc_textures_gs as G
    sys.path.insert(0, str(DECOMP / 'tools'))
    import export_native as en
    import export_opening_actors as oa
    import export_props as ep
    import export_status_models as esm
    extract = DECOMP / 'extract'
    world = G.FirstLevel(G.Disc(ISO, None), check_extract=False).world()
    freeze = SCRATCH / 'model_gs.bin'
    G.first_level_freeze(freeze, world)
    lib = (extract / 'chunk27/f01_id37.bin').read_bytes()
    bank = (extract / 'chunk28/f01_id3c.bin').read_bytes()
    directory = ep.read_directory(lib)

    def digest(sections, tex_table, max_slot=0):
        pos, nrm, tris, bones, uvs, texs = sections[0]
        b = bytearray()
        for p, n, bone, uv, t in zip(pos, nrm, bones, uvs, texs):
            b += struct.pack('<8f2I', *p, *n, *uv, bone, t)
        b += struct.pack(f'<{len(tris)}I', *tris)
        b += b''.join(struct.pack('<Q', f['key']) for f in tex_table)
        entries, blob = en.build_texture_blob(None, tex_table, freeze)
        b += b''.join(struct.pack('<3I', e['w'], e['h'], e['off']) for e in entries)
        b += blob
        return f'{len(pos)} {len(tris) // 3} {len(tex_table)} {max_slot} {hashlib.sha256(b).hexdigest()}'

    def case(kind, arg):
        if kind == 'skinned':
            sections, max_slot, tex_table = en.load_mesh_sections(extract / arg)
            return digest(sections, tex_table, max_slot)
        if kind == 'placed':
            sections, tex_table, _n = ep.build_placed_mesh(lib, {int(arg, 16): [ep.lvl.IDENT34]})
            return digest(sections, tex_table)
        if kind == 'nodes':
            sections, tex_table = ep.build_office0_door_mesh(lib, directory[int(arg, 16)])
            return digest(sections, tex_table)
        if kind == 'skeleton':
            count, nodes = esm.skeleton(lib[directory[int(arg, 16)]:])
            b = b''.join(struct.pack('<i', p) + bind for p, bind in nodes)
            return f'{count} {hashlib.sha256(b).hexdigest()}'
        at = struct.unpack_from('<I', bank, 4 + 4 * int(arg))[0] & ~3
        bones = struct.unpack_from('<H', bank, at)[0]
        offsets = struct.unpack_from('<III', bank, at + 8)
        b = bytearray()
        for bone in range(bones):
            for t, widths in enumerate((oa.models.ID74_ROT_WIDTHS, oa.models.ID74_VEC_WIDTHS,
                                        oa.models.ID74_VEC_WIDTHS)):
                keys = oa.channel_keys(bank, at + offsets[t], bone, widths)
                b += struct.pack('<I', len(keys))
                for time, values, hold in keys:
                    b += struct.pack('<HH4f', time, int(hold), *values, *(0.0,) * (4 - len(values)))
        return f'{bones} {hashlib.sha256(b).hexdigest()}'

    keys = [f'skinned {f.relative_to(extract)}' for f in sorted(extract.glob('chunk*/*.bin'))
            if (lambda d: len(d) >= 0x50 and struct.unpack_from('<I', d, 0)[0] < 0x1000
                and d[0x48:0x50] == bytes.fromhex('040400010080806c'))(f.read_bytes())]
    keys += [f'{kind} 0x{i:02x}' for i in range(len(directory)) for kind in ('placed', 'nodes', 'skeleton')]
    keys += [f'clip {i}' for i in range(struct.unpack_from('<I', bank, 0)[0])]
    out = {}
    for key in dict.fromkeys(list(native) + keys):
        kind, arg = key.split(' ', 1)
        try:
            with contextlib.redirect_stdout(io.StringIO()):
                out[key] = case(kind, arg)
        except (Exception, SystemExit):
            out[key] = 'error'
    return out


def level_spec(profile: str) -> dict:
    """One profile's disc-built image and load map (one profile per process: level_asset_profiles)."""
    import hashlib
    import os
    os.environ['EM_DISC_ONLY'] = '1'
    sys.path.insert(0, str(ROOT / 'tools'))
    import contextlib
    import io
    import level_asset_profiles as P
    out = {}
    for sub in P.SUBS[profile]:
        with contextlib.redirect_stdout(io.StringIO()):
            C = P.configure(profile, sub)
            cap = C.captures()[0]
            rows = sorted(C.build_load_map(cap)[0])
        extract = str(C.EXTRACT) + '/'
        out[f'{profile}.{sub}'] = {'cursor': f'{cap.cursor73c:#x}', 'ram': hashlib.sha256(bytes(cap.ram)).hexdigest(),
                                   'rows': [[a, str(p).replace(extract, ''), o, n, l] for a, p, o, n, l in rows]}
    return out


def python_level(native: dict) -> dict:
    from concurrent.futures import ThreadPoolExecutor
    sys.path.insert(0, str(ROOT / 'tools'))
    import level_asset_profiles as P

    def one(profile):
        r = subprocess.run([sys.executable, __file__, '--level-spec', profile], capture_output=True, text=True)
        return json.loads(r.stdout.strip().splitlines()[-1]) if r.returncode == 0 else {f'{profile}.?': r.stderr[-300:]}
    out = {}
    with ThreadPoolExecutor(8) as ex:
        for part in ex.map(one, list(P.SUBS)):
            out.update(part)
    return out


CHECKS = {'restab': python_restab, 'gsworld': python_gsworld, 'firstframe': python_firstframe, 'iop': python_iop,
          'model': python_model, 'level': python_level}


def main(argv: list[str]) -> int:
    if argv[:1] == ['--level-spec']:
        print(json.dumps(level_spec(argv[1])))
        return 0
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
        diff = [k for k in set(native) | set(ref) if native.get(k) != ref.get(k)]
        print(f'{n}: {len(native) - len(diff)}/{len(native)} cases identical' +
              (f'; differ: {", ".join(diff[:8])}' if diff else ''))
        bad += len(diff)
    shutil.rmtree(SCRATCH)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
