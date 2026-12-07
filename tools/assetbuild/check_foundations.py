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
  sfx      the sound-bank disc rule (tools/sfx_disc_rule.py) for every area/sub of INDEX.IDX: the
           container upload section 0 holds (chunk, size, SHA-256, banks) and the rule's slots.
  tables   the per-area table exporters' scratch trees (export_area03x / 13x / 15 / 19x / 19s1
           _tables.py, disc path): every file of each tree, byte for byte (SHA-256); the reports'
           `excluded_captures` (the developer capture folders that end in another area: none on a
           player's machine) is read as [] on the Python side.
  levels_split  the five _split steps' scratch trees (area03x, area13x, area15, area19x, area19s1):
           their level and sound parts as the native _split steps build them in memory, against
           a fresh disc-only run of the Python _level and _sfx steps (build/<tree>/assets/tree/):
           every file byte-identical, a JSON report up to the fields that name the run's own
           output folder (docs/NATIVE_ASSETS.md) and the machine's recorded captures.
  lightrig the light-rig direction model (export_level.lightrig_angles_to_dir: 001D8340's rotations
           through the SDK sine/cosine polynomial, binary32 rounding then truncation) over the rig
           records' angles, special values, a grid and 16,000 pseudo-random pairs.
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


ANIM_BRIDGE = r'''
#include "game/em_player_pose.h"
static EmPoseBank bank;
static EmPlayerPose pose;
int load(const char *path) { return em_pose_bank_load(&bank, path); }
int start(unsigned clip) { return em_player_pose_init(&pose, &bank, clip, 0); }
int next_frame(float *out) {
    for (unsigned axis = 0; axis < 3; ++axis)
        if (pose.channels[0].translation[axis] != 0) return 0;
    if (!em_player_pose_palette(&pose, out, 22)) return 0;
    return em_player_pose_advance(&pose, 1, 0);
}
'''


def _anim_bake(clip: int) -> str:
    """One process per chunk of clips (pure-Python matrix math): bake_id74_clips([clip])."""
    import contextlib
    import hashlib
    import io
    import struct
    sys.path.insert(0, str(DECOMP / 'tools'))
    import export_native as en
    try:
        with contextlib.redirect_stdout(io.StringIO()):
            _parents, frames, _clips, _fps = en.bake_id74_clips(DECOMP / 'extract/chunk28/f01_id3c.bin', [clip])
        b = b''.join(struct.pack('<16f', *[v for col in m for v in col]) for fr in frames for m in fr)
        return f'{len(frames)} {len(frames[0])} {hashlib.sha256(b).hexdigest()}'
    except (Exception, SystemExit):
        return 'error'


def _anim_oclip(clip: int) -> str:
    import hashlib
    import struct
    sys.path.insert(0, str(DECOMP / 'tools'))
    import export_opening_actors as oa
    bank = (DECOMP / 'extract/chunk28/f01_id3c.bin').read_bytes()
    try:
        o = oa.OpeningClip(bank, struct.unpack_from('<I', bank, 4 + 4 * clip)[0] & ~3)
        b = bytearray()
        for _ in range(o.length):
            for m in o.palette():
                b += struct.pack('<16f', *[v for col in m for v in col])
            hold = False
            for r, t, s in zip(o.rotation, o.translation, o.scale):
                r.advance(1.0)
                t.advance(1.0)
                flag = s.advance(1.0)
                if flag is not None:
                    hold = flag
            if hold:
                for r, t, s in zip(o.rotation, o.translation, o.scale):
                    r.reciprocal = 0.0
                    t.velocity = s.velocity = (0.0, 0.0, 0.0)
        return f'{o.length} {o.bones} {hashlib.sha256(b).hexdigest()}'
    except (Exception, SystemExit):
        return 'error'


def python_anim(native: dict) -> dict:
    """bake / oclip per clip in a process pool; the EMPC banks through the port's pose code, as
    export_door_player_clips.py runs it (compiled here into a scratch library)."""
    import contextlib
    import ctypes
    import hashlib
    import io
    import struct
    import subprocess
    from multiprocessing import Pool
    sys.path.insert(0, str(DECOMP / 'tools'))
    sys.path.insert(0, str(ROOT / 'tools'))
    import export_opening_actors as oa
    import export_player_pose_channels as ppc
    bank = (DECOMP / 'extract/chunk28/f01_id3c.bin').read_bytes()
    count = struct.unpack_from('<I', bank, 0)[0]
    out = {}
    with Pool(8) as pool:
        for i, r in enumerate(pool.map(_anim_bake, range(count))):
            out[f'bake {i}'] = r
        for i, r in enumerate(pool.map(_anim_oclip, range(count))):
            out[f'oclip {i}'] = r
    eligible = []
    for clip in range(count):
        try:
            at = struct.unpack_from('<I', bank, 4 + 4 * clip)[0]
            bones, _length, nxt, blend = struct.unpack_from('<HHhH', bank, at)
            if bones == 21 and nxt == -2 and blend == 0 and struct.unpack_from('<I', bank, at + 20)[0] == 0:
                oa.OpeningClip(bank, at)
                eligible.append(clip)
        except Exception:
            pass
    SCRATCH.mkdir(parents=True, exist_ok=True)
    src, lib = SCRATCH / 'anim_bridge.c', SCRATCH / 'anim_bridge.dylib'
    src.write_text(ANIM_BRIDGE)
    subprocess.run(['cc', '-std=c11', '-O2', '-ffp-contract=off', '-shared', '-fPIC', '-I' + str(ROOT / 'src'),
                    str(src), str(ROOT / 'src/game/em_player_pose.c'), str(ROOT / 'src/game/em_pose_bank.c'),
                    str(ROOT / 'src/game/em_pose_transition.c'), '-lm', '-o', str(lib)], check=True)
    native_lib = ctypes.CDLL(str(lib))      # load() replaces the bridge's bank, start() its pose
    native_lib.load.argtypes = [ctypes.c_char_p]
    native_lib.next_frame.argtypes = [ctypes.POINTER(ctypes.c_float)]
    for start in range(0, len(eligible), 64):
        chunk = eligible[start:start + 64]
        path = SCRATCH / f'anim_{start}.empc'
        saved = sys.argv, ppc.CLIPS
        try:
            ppc.CLIPS = tuple(chunk)
            sys.argv = ['export_player_pose_channels.py', '--output', str(path)]
            with contextlib.redirect_stdout(io.StringIO()):
                ppc.main()
            loaded = native_lib.load(str(path).encode())
        except (Exception, SystemExit):
            loaded = 0
        finally:
            sys.argv, ppc.CLIPS = saved
        for clip in chunk:
            if not loaded or not native_lib.start(clip):
                out[f'empc {clip}'] = 'error'
                continue
            duration = struct.unpack_from('<H', bank, struct.unpack_from('<I', bank, 4 + 4 * clip)[0] + 2)[0]
            pal = (ctypes.c_float * (22 * 16))()
            b = bytearray()
            ok = True
            for _ in range(duration):
                if not native_lib.next_frame(pal):
                    ok = False
                    break
                b += bytes(pal)
            out[f'empc {clip}'] = f'{duration} 22 {hashlib.sha256(b).hexdigest()}' if ok else 'error'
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


def python_sfx(native: dict) -> dict:
    import hashlib
    sys.path.insert(0, str(ROOT / 'tools'))
    import sfx_disc_rule as D
    gdata, gparsed = D.global_container()
    out = {}
    for key in native:
        area, sub = (int(x) for x in key.split('.'))
        try:
            chunk, _files, _sections, data, parsed = D.container(area, sub)
        except (SystemExit, ValueError, IndexError):
            out[key] = {'error': True}
            continue
        rule = D.rule_slots({D.X.GLOBAL_CONTAINER: (gdata, gparsed), 'area': (data, parsed)})
        out[key] = {'chunk': chunk, 'bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest(),
                    'banks': [[b['hd'], b['type'], b['body_base'], b['body_size']] for b in parsed['banks']],
                    'slots': {f'{g}.{i}': f'{"global" if n == D.X.GLOBAL_CONTAINER else "area"}#{row}'
                              for (g, i), (n, row) in sorted(rule.items())}}
    return out


TABLE_TREES = {
    'area03x_tables': ('export_area03x_tables', None),
    'area13x_tables': ('export_area13x_tables', '--out'),
    'area15_tables': ('export_area15_tables', '--tree'),
    'area19x_tables': ('export_area19x_tables', '--out'),
    'area19s1_tables': ('export_area19s1_tables', '--out'),
}


def python_tables(native: dict) -> dict:
    """Each scratch tree from its Python exporter (EM_DISC_ONLY=1) into a temporary folder: export_area03x
    has no output option, so its common module's TREE is pointed there before the export runs."""
    import hashlib
    import os
    import tempfile
    env = dict(os.environ, EM_DISC_ONLY='1', EM_REFERENCE='v263')
    out = {}
    with tempfile.TemporaryDirectory(dir=ROOT / 'build') as tmp:
        for step, (module, opt) in TABLE_TREES.items():
            tree = Path(tmp) / step
            if opt:
                code = f'import sys; import {module} as M; sys.exit(M.main([{opt!r}, {str(tree)!r}]))'
            else:
                code = (f'import sys; from pathlib import Path; import export_area03x_common as X; '
                        f'X.TREE = Path({str(tree)!r}); import {module} as M; sys.exit(M.main([]))')
            r = subprocess.run([sys.executable, '-c', code], cwd=ROOT / 'tools', env=env, stdout=subprocess.DEVNULL,
                               stderr=subprocess.PIPE, text=True)
            if r.returncode:
                raise SystemExit(f'{module} failed:\n{r.stderr[-2000:]}')
            for f in sorted(tree.rglob('*')):
                if not f.is_file():
                    continue
                data = f.read_bytes()
                if f.name == 'tables.json':
                    rep = json.loads(data)
                    if 'excluded_captures' in rep:
                        rep['excluded_captures'] = []
                    data = (json.dumps(rep, indent=1) + '\n').encode()
                out[f'{step}/{f.relative_to(tree).as_posix()}'] = hashlib.sha256(data).hexdigest()
    return out


def _without_run_paths(j):
    """A level report without what names the run's own folders or the machine's captures: the
    collision log's wrote / manifest lines, the background log's asset path, excluded_captures."""
    if isinstance(j, dict):
        out = {}
        for k, v in j.items():
            if k == 'excluded_captures':
                continue
            if k == 'log' and isinstance(v, list):
                v = [x for x in v if not (isinstance(x, str) and (x.startswith(('wrote ', 'manifest: ')) or
                                                                   (x.startswith('background: /'))))]
            out[k] = _without_run_paths(v)
        return out
    if isinstance(j, list):
        return [_without_run_paths(x) for x in j]
    return j


def python_levels_split(native: dict) -> dict:
    import hashlib
    import os
    env = dict(os.environ, EM_DISC_ONLY='1')
    py = DECOMP / '.venv' / 'bin' / 'python'
    trees = ('area03x', 'area13x', 'area15', 'area19x', 'area19s1')
    # the recipe's _tables / textures steps also fill these trees: only the files this run's level and
    # sfx exporters (re)wrote are theirs
    import time
    started = time.time() - 1
    for t in trees:
        for part in ('level', 'sfx'):
            r = subprocess.run([str(py), f'tools/export_{t}_{part}.py'], cwd=ROOT, env=env, capture_output=True,
                               text=True)
            if r.returncode:
                return {f'{t}/{part}': r.stderr[-300:]}
    out = {}
    for t in trees:
        tree = ROOT / 'build' / t / 'assets' / 'tree'
        for p in sorted(tree.rglob('*')):
            if not p.is_file() or p.stat().st_mtime < started:
                continue
            key = f'{t}/{p.relative_to(tree).as_posix()}'
            data = p.read_bytes()
            out[key] = hashlib.sha256(data).hexdigest()
            mine = SCRATCH / 'checks' / 'levels_split' / key
            if key.endswith('.json') and native.get(key) != out[key] and mine.exists() and \
                    _without_run_paths(json.loads(mine.read_text())) == _without_run_paths(json.loads(data)):
                out[key] = native[key]           # equal up to the run's own paths
    return out


def python_lightrig(native: dict) -> dict:
    """export_level.lightrig_angles_to_dir over the native check's angle pairs (the keys: the
    pair's binary32 bits), the coefficients read from the boot ELF as lightrig_read reads them."""
    import struct
    sys.path.insert(0, str(DECOMP / 'tools'))
    import export_level as el
    elf = el.BootElf(ELF)
    coefficients = struct.unpack('<4f', elf.read(0x241100, 16))
    f32 = lambda h: struct.unpack('<f', struct.pack('<I', int(h, 16)))[0]  # noqa: E731
    b32 = lambda x: format(struct.unpack('<I', struct.pack('<f', x))[0], '08x')  # noqa: E731
    out = {}
    for key in native:
        ax, ay = (f32(h) for h in key.split(','))
        out[key] = ' '.join(b32(v) for v in el.lightrig_angles_to_dir(ax, ay, coefficients))
    return out


CHECKS = {'levels_split': python_levels_split, 'restab': python_restab, 'sfx': python_sfx, 'gsworld': python_gsworld, 'firstframe': python_firstframe, 'iop': python_iop,
          'model': python_model, 'level': python_level,
          'anim': python_anim, 'tables': python_tables, 'lightrig': python_lightrig}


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
                         '--out', str(SCRATCH), '--ref', str(ROOT / 'assets'), '--only', ','.join(f'check:{n}' for n in names)],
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
