#!/usr/bin/env python3
"""Write AREA11's scene manifest `assets/scene_snow/scene.txt` from the disc.

Every value comes from the user's own boot ELF (`config/SCUS_971.12`, SHA-256
checked) and AREA11 overlay (`extract/OVERLAY/AREA11.BIN`), read with the
decomp's own decoders (tools/export_level.py, tools/placements.py), or is a
port constant named below (a file name, or a legacy token of a line the game
no longer reads). No PCSX2 capture is read. docs/DISC_ONLY.md "disc-scene".

The manifest's other editors (export_opening_scenery.py, export_area11_props.py,
export_pickup_lights.py, export_area11_effect.py, export_snow.py and
export_disc_textures.py's background line) rewrite their lines in place, so
they may run before or after this tool and the lines stay the same.

What src/game/em_scene.c does with each line in AREA11 (since the original
owners run, most lines are accepted and not read):
  read:     collision, background, weather, area11effect (files and the
            weather bits); pickup (the em_pickup items and props, the fan
            pair's `owner` suffix); grate (presence: installs the panel's
            collision cell 18); spawn, opencam, fog, light* (parsed into the
            legacy game state; AREA11 places the player from the spawn table
            and its camera and lights are the original owners').
  ignored:  areatitle, bgm, pointlights, elevator, truck, prop_indicator,
            pickup_light, door (AREA11), enemy (AREA11), examine `terminal`;
            doorsfx has no parser branch.
"""
from __future__ import annotations

import argparse
import hashlib
import math
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))

from export_opening_scenery import canopy_placement, MODEL as CANOPY_MODEL  # noqa: E402

ELF_SHA256 = 'ee052236783e7d3e865754d3ff9fee71290addeb7d146c86caa7ff2724d1e17a'
AREA, SUB = 11, 0
PLACEMENTS = 0x0082A3C0          # D_0024D7C0[11][0]: AREA11 sub 0's placement table

# Behaviours (placement +0x24) and the AREA11 placement records they select.
FN_DOOR, FN_FAN, FN_CRATE, FN_EGG = 0x001BC350, 0x00827630, 0x001551B0, 0x00156620
FN_TRUCK, FN_PANEL, FN_TERMINAL, FN_DECOR = 0x00823FF0, 0x00159210, 0x00827B10, 0x001C4820
FN_GUN, FN_CABLE = 0x00825940, 0x00827490   # deferred records (D_0024D820[11])
DOOR_PAIRS = 0x0024DB80          # D_0024DB80[link >> 8]: {front, back} sound ids (001BBD60)
ROOM_TABLE = 0x0024D650          # D_0024D650[area][room] + entry*0x30, word +0x1C (001B0250)
WEATHER_MASK = 0x0E000070        # the weather bits (tools/export_snow.py)
USE_ANCHOR = 0x0082AB10          # the terminal's use-scan record {point[3], dist, dy}
REFUSAL_LINE = 0x0082AA90        # script 0x82A990's op0C record: +0x14 = the GLOBAL line word
REFUSAL_FACE = 0x0082AA34        # script 0x82A990's op04 record: +0x24 = the scripted yaw

# Port constants: asset file names (the exporters' own names) ...
COLLISION, BACKGROUND, WEATHER_FILE = 'snow.emcl', 'background.embg', 'snow.emsn'
EFFECT_FILE, POINT_LIGHTS, BGM_FILE = 'area11_effect.emef', 'point_lights.emlp', 'snow_bgm.wav'
# ... and legacy tokens of lines nothing reads in AREA11 (kept so the manifest
# stays line-for-line what the earlier exporters wrote):
SPAWN_YAW = '0.610864'            # the old `--spawn` argument; D_0024E... entry 0's yaw is
                                  # 0.6108653 (35 degrees); em_game_legacy_manifest_spawn
                                  # is not used for AREA11 (001B07C0 places the player)
OPENCAM = '268.18 248.92 258.47 182.78 250.80 242.28 209.00'
                                  # the idle opening pose measured on the original
                                  # (FINDINGS "AREA-11 OPENING CAMERA", s79); not a disc value
DOOR_RADIUS = '10'                # em_door's legacy trigger radius
LEGACY_ENEMY_YAW = '0'            # the old exporter's yaw token on the gun/cable lines
CRATE_BUGS = 0                    # no nest-registry group (s77 census)


def load_decomp(decomp: Path):
    sys.path.insert(0, str(decomp / 'tools'))
    import export_level as el      # noqa: E402  (the decomp's decoders, read only)
    import placements as pl        # noqa: E402
    return el, pl


def g(value: float) -> str:
    return f'{value:g}'


def trunc4(value: float) -> str:
    return f'{math.trunc(value * 1e4) / 1e4:.4f}'


def build(decomp: Path) -> list[str]:
    el, pl = load_decomp(decomp)
    elf_path = decomp / 'config/SCUS_971.12'
    if hashlib.sha256(elf_path.read_bytes()).hexdigest() != ELF_SHA256:
        raise ValueError('Expected the original SCUS-97112 executable')
    ov_path = decomp / 'extract/OVERLAY/AREA11.BIN'
    overlay = ov_path.read_bytes()
    elf = el.BootElf(elf_path)
    mem = el.AreaMem(elf, ov_path)
    f32 = lambda va, n=1: struct.unpack('<%df' % n, mem.read(va, 4 * n))

    if mem.u32(elf.u32(0x0024D7C0 + 4 * AREA) + 4 * SUB) != PLACEMENTS:
        raise ValueError('AREA11 sub 0 placement table moved')
    table = pl.parse_table(overlay, PLACEMENTS)
    by_fn = lambda fn: [e for e in table if e.behavior == fn]
    one = lambda fn: (lambda r: r[0] if len(r) == 1 else
                      (_ for _ in ()).throw(ValueError(f'{fn:#x}: {len(r)} records')))(by_fn(fn))
    deferred = el.defer_records(mem, AREA, SUB)
    pose9 = lambda e: ' '.join(format(v, '.9g') for v in (*e.pos, e.rot[1]))

    out = ['# AREA11 scene manifest, written by tools/export_scene_manifest.py from the',
           '# boot ELF and the AREA11 overlay (docs/DISC_ONLY.md "disc-scene").']

    # spawn: D_0024E... spawn table AREA11 sub 0, entry 0 (area_spawn_tables).
    sx, sy, sz, syaw = el.area_spawn_tables(elf, AREA)[SUB][0]
    if abs(syaw - float(SPAWN_YAW)) > 2e-6:
        raise ValueError('AREA11 entry 0 yaw is not the legacy token')
    out += ['# spawn: spawn table AREA11 sub 0 entry 0 (legacy; 001B07C0 places the player).',
            f'spawn {sx:.1f} {sy:.1f} {sz:.1f} {SPAWN_YAW}',
            '# areatitle / bgm: legacy, not read (001C5930 is the card; music is a stream cue).',
            f'areatitle {AREA}',
            f'bgm {BGM_FILE}',
            '# opencam: the measured opening pose (port constant, legacy camera state).',
            f'opencam {OPENCAM}']

    # Collectible pickups: the deferred-spawn registry D_0024D820[11][0].
    out.append(el.PICKUP_BLOCK_BEGIN)
    out.append('# pickup <type> <x> <y> <z> <yaw> <uid> [<model.emdl>] [prop]; '
               'uid = (area<<8)|puid (D_00810860).')
    for r in deferred:
        if r['fn'] not in el.FN_PICKUPS:
            continue
        if r['cond'] not in (0, 1, 2):
            raise ValueError('story-gated AREA11 pickup: unexpected')
        x, y, z = (f'{v:.6g}' for v in r['pos'])
        uid = (AREA << 8) | r['puid'] if r['puid'] else 0
        model = (f"props/area_item_{r['param']:02x}.emdl" if r['model'] & 0xF == 1
                 else f"props/item_{r['param']:02x}.emdl")
        out.append(f"pickup {r['type']:#04x} {x} {y} {z} {r['rot'][1]:.6g} {uid:#06x} {model}")
    out.append(el.PICKUP_BLOCK_END)

    # Scenery props from the placement table.
    out.append('# AREA11 fan pair: placement records '
               + '/'.join(f'[{e.index}]' for e in by_fn(FN_FAN))
               + f', behaviour {FN_FAN:#x}, flags2 = record byte +3.')
    prop = lambda e: (f'pickup {e.param:#04x} {e.pos[0]:.1f} {e.pos[1]:.1f} {e.pos[2]:.1f} '
                      f'{g(e.rot[1]):<8} 0 props/area_item_{e.param:02x}.emdl prop')
    for e in by_fn(FN_FAN):
        out.append(prop(e) + f' owner {FN_FAN:#x} {e.flags2}')
    canopy = canopy_placement(overlay)
    out += ['# PARACHUTE CANOPY: original AREA11 placement record10, owner00823E80.',
            '# The owner binds per-area model11 and keeps drawing after its opening',
            '# script finishes. Position/yaw come from overlay record0082A550 and',
            '# match the cold-boot original actor matrix. Regenerate this line with',
            '# tools/export_opening_scenery.py; the prior forced-state pose was wrong.',
            'pickup 0x00 ' + ' '.join(format(v, '.9g') for v in (*canopy['position'], canopy['yaw']))
            + f' 0 {CANOPY_MODEL} prop']
    panel = one(FN_PANEL)
    out += ['# Original switch00159210, per-area model04, placement record18.',
            '# Legacy manifest verb: static panel, without a guessed gate hull/slide.',
            f'grate props/area_item_{panel.param:02x}.emdl {pose9(panel)}',
            f'# Record {one(FN_DECOR).index}: static decor prop (behaviour {FN_DECOR:#x}).',
            prop(one(FN_DECOR))]

    # The terminal's refusal (skipped by em_scene.c: `terminal`).
    term = one(FN_TERMINAL)
    _, _, _, dist, dy = f32(USE_ANCHOR, 5)
    word = mem.u32(REFUSAL_LINE + 0x14)
    if not word >> 31:
        raise ValueError('refusal line is not a GLOBAL line word')
    out += ['# examine: the terminal 00827B10 (record 19) refusal script 0x82A990; legacy, '
            'skipped (`terminal`).',
            f'examine {g(term.pos[0])} {g(term.pos[1])} {g(term.pos[2])} {g(term.rot[1])} '
            f'{dist:.6g} {dy:.6g} gline {word & 0x7FFFFFFF:#x} terminal face '
            f'{trunc4(f32(REFUSAL_FACE)[0])}']

    # The fence door (legacy line: its original owner 001BC350 runs).
    door = one(FN_DOOR)
    front, back = struct.unpack('<2H', elf.read(DOOR_PAIRS + 4 * (door.link >> 8), 4))
    out += ['# door: placement record 0 (legacy line; the original owner runs, em_area11_door).',
            f'door doors/door_m{door.model:02x}.emdl {g(door.pos[0])} {g(door.pos[1])} '
            f'{g(door.pos[2])} {door.rot[1]:.3f} {DOOR_RADIUS}',
            f'doorsfx {front:#x} {back:#x}']
    out += ['# Elevator owner827B10: original per-area model0F, placement19.',
            '# Script helper828050 moves this actor and the player by +/-40 units.',
            f'elevator props/area_elevator.emdl {pose9(term)}']
    truck = one(FN_TRUCK)
    out += ['# truck: placement record 16 (legacy line; the owner 00823FF0 draws it).',
            f'truck props/area_truck.emdl {truck.pos[0]:.1f} {truck.pos[1]:.1f} '
            f'{truck.pos[2]:.1f} {truck.rot[0]:.3f} {truck.rot[1]:.4f}']

    # Enemies (legacy lines: AREA11's crates, drums, gun and cable are roster nodes).
    out.append('# enemies: legacy lines (the roster nodes run the original owners).')
    for e in by_fn(FN_CRATE):
        out.append(f'enemy crate {g(e.pos[0])} {g(e.pos[1])} {g(e.pos[2])} {g(e.rot[1])} '
                   f'bugs {CRATE_BUGS} variant {e.model}')
    for e in by_fn(FN_EGG):
        body = f'enemy egg {g(e.pos[0])} {g(e.pos[1])} {g(e.pos[2])} {g(e.rot[1])}'
        out.append(f'{body:<29}  # fn {e.behavior:#010x} model {e.model:#04x} kind {e.kind:#04x}')
    for fn, name, note in ((FN_GUN, 'husk_creature', 'scripted'),
                           (FN_CABLE, 'husk_partner', 'HP-1 shootable')):
        rows = [r for r in deferred if r['fn'] == fn]
        if len(rows) != 1:
            raise ValueError(f'{fn:#x}: {len(rows)} deferred records')
        r = rows[0]
        x, y, z = r['pos']
        out.append(f'enemy {name:<13} {x:.1f} {y:.1f} {z:.1f} {LEGACY_ENEMY_YAW}  '
                   f"# ov {fn:#010x} model 0x{r['model']:02X} ({note})")

    # Pickup lights and indicators (the generated blocks of their exporters).
    import export_pickup_lights as lights
    import export_area11_props as props
    records, model_id, color = lights.original_bindings(decomp)
    out += lights.light_block(records, f'props/item_{model_id:02x}.emdl', color)
    out += props.indicator_block()
    out += ['# pointlights: retired (001D7BB0 registers the room lists).',
            f'pointlights {POINT_LIGHTS}']

    # The character light rig and fog: D_00251C50 key 0x0B00 (as --lightrig).
    idx, matched, rig = el.lightrig_read(elf, AREA, SUB)
    if not matched or (AREA << 8 | SUB) in el.LAMP_LISTS:
        raise ValueError('unexpected AREA11 light rig')
    fog, l0 = rig['fog'], rig['lights'][0]
    out += [el.LIGHTRIG_BLOCK_BEGIN,
            f"# D_00251C50[{idx}] key 0x{rig['key']:04X} (func_001D89D0, 001D8FD0); no placed lamps.",
            f"lightamb {rig['amb'][0]:.9g} {rig['amb'][1]:.9g} {rig['amb'][2]:.9g}",
            f'fog {fog[0]:.9g} {fog[1]:.9g} {fog[2]:d} {fog[3]:d} {fog[4]:d}',
            f"lightcam {l0['dir'][0]:.9g} {l0['dir'][1]:.9g} {l0['dir'][2]:.9g} "
            f"{l0['col'][0]:.9g} {l0['col'][1]:.9g} {l0['col'][2]:.9g} {l0['col'][3]:.9g}"]
    for li in (1, 2):
        light = rig['lights'][li]
        out.append(f"lightdir {light['dir'][0]:.9g} {light['dir'][1]:.9g} {light['dir'][2]:.9g} "
                   f"{light['col'][0]:.9g} {light['col'][1]:.9g} {light['col'][2]:.9g}")
    out.append(el.LIGHTRIG_BLOCK_END)

    room = elf.u32(elf.u32(ROOM_TABLE + 4 * AREA) + 4 * 0)
    weather = elf.u32(room + 0x1C) & WEATHER_MASK
    out += [f'background {BACKGROUND}',
            f'collision {COLLISION}',
            f'weather {weather:#x} {WEATHER_FILE}',
            '# Original AREA11 runtime owner008235F0, placement record7.',
            f'area11effect {EFFECT_FILE}']
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--decomp-root', type=Path, default=ROOT.parent / 'extermination-decomp')
    parser.add_argument('--out', type=Path, default=ROOT / 'assets/scene_snow/scene.txt')
    parser.add_argument('--check', action='store_true',
                        help='compare the non-comment lines with --out instead of writing it')
    args = parser.parse_args()
    lines = build(args.decomp_root.resolve())
    if args.check:
        have = [l for l in args.out.read_text().splitlines() if l and not l.startswith('#')]
        want = [l for l in lines if l and not l.startswith('#')]
        if have != want:
            import difflib
            sys.stdout.writelines(difflib.unified_diff(
                [l + '\n' for l in have], [l + '\n' for l in want], str(args.out), 'disc'))
            return 1
        print(f'{args.out}: {len(want)} lines equal the disc derivation')
        return 0
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text('\n'.join(lines) + '\n')
    print(f'wrote {args.out}: {sum(1 for l in lines if not l.startswith("#"))} lines')
    return 0


if __name__ == '__main__':
    sys.exit(main())
