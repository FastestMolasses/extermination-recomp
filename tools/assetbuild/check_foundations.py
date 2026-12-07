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


CHECKS = {'restab': python_restab, 'gsworld': python_gsworld, 'firstframe': python_firstframe, 'iop': python_iop}


def main(argv: list[str]) -> int:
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
