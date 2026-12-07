#!/usr/bin/env python3
"""Complete recorded bank/page texture references and disc-backed texels.

Every source reference stays in the JSON catalog, including zero-key geometry
that needs a live GS read or an untextured draw class. Such entries cannot be
represented by fixed EMOT pixels and explicitly block native readiness. Each
recorded texture mode/costume pair gets its own disc-derived EMOT; every texel
is compared with all matching original GS freezes. Captures supply references
and independent comparisons, never exported pixels.
"""
import argparse
import hashlib
import json
import struct

from level_asset_audit import private_assets
import level_asset_profiles as P
import texture_census as TC


def resource_bytes(E, capture, image, ident, address, files, who):
    data, label = E.resource_bytes(capture, image, ident, address, files, who)
    # Some later resources span consecutive delivered files. The original's
    # own header, not the extractor's file boundary, defines the model extent.
    blocks, qwc, bones, extent = struct.unpack_from('<4I', data)
    if qwc == blocks * E.O.BLOCK_QWORDS and extent == 0x40 + 16*qwc and bones < 256:
        needed = extent + 0x50*bones
        if needed > len(data):
            data = image.read(address, needed)
            assert data == capture.ram[address:address+needed], 'cross-file model delivery'
    return data, label


def resources(E, capture, image, keys, bindings=None):
    """Bound resource models, using the original node and resource tables.
    `bindings` (export_area01_world_textures.resource_bindings' pair, or a
    texture_census row's) is read from `capture` when None."""
    C = E.A
    entries, _ids = E.resource_entries(capture)
    files = E.global_files()
    bound, faces = E.resource_bindings(capture) if bindings is None else bindings
    for ident, owner in bound:
        data, label = resource_bytes(E, capture, image, ident, entries[ident], files, 'bound owner')
        E.resource_model_tex0(data, ident, f'resource {ident:#x} ({label}, owner {owner:08X})', keys)
    if C.AREA == 1:
        for _owner, kind in faces:
            assert kind in E.FACE_BY_TYPE, 'unestablished face type'
            ident = E.FACE_BY_TYPE[kind]
            data, label = resource_bytes(E, capture, image, ident, entries[ident], files, 'bound face')
            E.resource_model_tex0(data, ident, f'face {ident:#x} ({label})', keys)


# (area, sub) whose captures are all arrivals with no frame drawn since the load
# (export_area13_level.UNDRAWN): AREA18 sub 0 (the guided run's g41)
UNDRAWN = {(0x12, 0)}
DISC_RUNS = {}      # sub -> True when export() ran on the disc-built image


def scope(C):
    """The texture_census scope of the configured profile/sub."""
    return f'{P._active}.{C.SUB}'


def collect(C, caps, replay=True, rows=None):
    """`rows`: the captures' run-time facts (texture_census rows, page replay
    included when `replay`); read from `caps` (and compared with the census)
    when None, the census rows for the disc-built image."""
    import export_area01_world_textures as E
    import texture_census as TC
    keys, elf = {}, C.read_elf()
    facts = TC.evidence(scope(C), caps, elf, page=replay) if rows is None else rows
    disc = TC.disc_run(caps)
    cap = caps[0]
    image = C.LoadedImage(C.build_load_map(cap)[0])
    table = C.u32(cap.ram, 0x28A59C)
    rows = sorted(image.map)
    k = next(i for i, row in enumerate(rows) if row[0] <= table < row[0]+row[3])
    end = rows[k][0] + rows[k][3]
    for row in rows[k+1:]:
        if row[0] != end:
            break
        end = row[0] + row[3]
    bank = image.read(table, end-table)
    count = C.u32(bank, 0)
    assert 0 < count < 256, 'model bank count'
    for ident in range(count):
        off = C.s32(bank, 4+4*ident) >> 2 << 2
        E.O.block_tex0(bank, off, E.W.model_record(bank, off, ident)[0], f'world model {ident}', keys)
    objects = E.L.bank_objects(image.read, C.u32(cap.ram, 0x28A5A0))
    for ident, address, blocks in objects[1:]:
        E.O.block_tex0(image.read(address, 0x40+0x820*blocks), 0, blocks, f'static object {ident}', keys)
    # func_001D5370.c's area/sub arms. Elsewhere this global is stale.
    dynamic = []
    # (0x10, 0), (0x10, 1), (0x11, 0), (0x15, 0): the second half's arms of the same switch (cases
    # 0x1000, 0x1001, 0x1100, 0x1500); (6, 1): its case 0x0601 (AREA06 sub 1, the guided run's g59);
    # (1, 1): its case 0x0101 (AREA01 sub 1, the guided run's g49 / g58).
    if (C.AREA, C.SUB) in ((1, 0), (1, 1), (3, 1), (4, 0), (4, 1), (6, 0), (6, 1), (15, 0), (7, 0), (7, 3), (8, 0), (8, 3),
                           (0x10, 0), (0x10, 1), (0x11, 0), (0x15, 0)):
        dynamic = E.L.dynamic_entries(image.read, C.u32(cap.ram, 0x28A5A4))
        for ident, address in dynamic:
            data = image.read(address, 0x860)
            assert C.u32(data, 0) == 1, 'dynamic model extent'
            for vertex in range(3):
                key = struct.unpack_from('<Q', data, 0x50+64*vertex)[0] & E.O.CLD_MASK
                keys.setdefault(key, set()).add(f'dynamic record {ident}')
    if disc:
        pass                            # no recorded display list to check (texture_census)
    elif (C.AREA, C.SUB) in UNDRAWN:
        import export_area13_level as LV
        LV.undrawn_kicks(caps)          # every capture an arrival with no frame drawn: no kick to check
    else:
        E.L.check_kicks(caps, objects, dynamic)
    # With the disc-built image every census row binds over that one image.
    pairs = [(caps[0], fact) for fact in facts] if disc else list(zip(caps, facts))
    images = {}
    for capture, fact in pairs:
        if id(capture) not in images:
            images[id(capture)] = C.LoadedImage(C.build_load_map(capture)[0])
        image = images[id(capture)]
        E.library_tex0(capture, keys, TC.bindings(fact['library']))
        resources(E, capture, image, keys, (TC.bindings(fact['resource']), TC.bindings(fact['face'])))
    shared = {}
    E.O.player_tex0(C.EXTRACT, shared)
    for key, labels in shared.items():
        labels = {s for s in labels if not s.lower().startswith('roger')}
        if labels and E.P.drawable(key):
            keys.setdefault(key, set()).update(labels)
    for key, labels in E.P.tex0_set(elf, (C.EXTRACT/'OVERLAY/AREA11.BIN').read_bytes()).items():
        labels = {s for s in labels if 'flame descriptor' not in s}
        if labels:
            keys.setdefault(key, set()).update(labels)
    if C.AREA == 0:
        import export_area00_world_textures as A0
        overlay = A0.A0.read_overlay()
        for address in A0.PACKETS:
            key = struct.unpack_from('<Q', overlay, address-0x823500+0x70)[0] & E.O.CLD_MASK
            keys.setdefault(key, set()).add(f'AREA00 packet {address:08X}')
        keys.setdefault(E.FLOOR_TEX0[2] & E.O.CLD_MASK, set()).add('AREA00 ripple surface')
    if C.AREA == 1:
        for key in E.FLOOR_TEX0:
            keys.setdefault(key & E.O.CLD_MASK, set()).add('AREA01 floor/ripple surface')
    page_rows = []
    if replay:
        for fact in facts:
            page = fact['page']
            for key in page['keys']:
                keys.setdefault(int(key, 16), set()).add(f'page {fact["name"]}')
            page_rows.append(dict(capture=fact['name'], textures=len(page['keys']),
                                  skipped_owner_units=page['skipped_owner_units'], batches=page['batches']))
    return keys, dict(models=C.u32(bank, 0), static_objects=len(objects)-1,
                      dynamic_entries=len(dynamic), pages=page_rows)


def export(profile, sub, iso=None):
    C = P.configure(profile, sub)
    import export_area01_world_textures as E
    caps = C.captures()
    elf = C.read_elf()
    rows = TC.evidence(scope(C), caps, elf, page=True)
    keys, inventory = collect(C, caps, rows=rows)
    TC.check_keys(f'level_world_textures/{scope(C)}', keys, caps)
    fixed = {k: labels for k, labels in keys.items() if k != 0}
    for key in fixed:
        assert E.P.drawable(key | (1 << 34)) and E.O.tex0_fields(key)['tfx'] in (0, 2), 'unsupported fixed material'
    loader = E.G.FirstLevel(E.G.Disc(iso), C.EXTRACT)
    variants, rows_out = {}, []
    # Each capture's (D_00810707, D_00810C60) picks its variant file; with the
    # disc-built image the pairs are the census rows' and no GS freeze is checked.
    disc = DISC_RUNS[sub] = TC.disc_run(caps)
    for i, row in enumerate(rows):
        pair = tuple(row['pair'])
        if pair not in variants:
            variants[pair] = E.O.disc_texels(loader.world(C.AREA, sub, *pair), fixed)
        if not disc:
            E.O.cross_check(variants[pair], [caps[i].gs])
    # An area every recording reaches with the player's packet changed (AREA07,
    # mode 1): the (0, 0) base export_player_texture_variants starts from is the
    # disc replay alone.
    if (0, 0) not in variants:
        variants[(0, 0)] = E.O.disc_texels(loader.world(C.AREA, sub, 0, 0), fixed)
    out = P.output(profile, sub)
    out.mkdir(parents=True, exist_ok=True)
    for (mode, costume), pixels in variants.items():
        name = f'world_textures_mode{mode}_costume{costume}.emot'
        data = E.O.emot(pixels)
        path = out/name
        assert not path.is_symlink(), 'private texture file must not be a symlink'
        path.write_bytes(data)
        rows_out.append(dict(mode=mode, costume=costume, file=name, bytes=len(data),
                             sha256=hashlib.sha256(data).hexdigest(),
                             captures=[r['name'] for r in rows if tuple(r['pair']) == (mode, costume)]))
    report = dict(profile=profile, area=C.AREA, sub=sub, reference_keys=len(keys), fixed_textures=len(fixed),
                  unresolved_keys=len(keys)-len(fixed), native_ready=False,
                  scope='all delivered bank references, bound library/resources, shared producers, and recorded pages',
                  limitation='zero references retained; draw-class/live-GS binding and unrecorded routes need proof',
                  capture_count=len(rows), inventory=inventory, variants=rows_out,
                  textures=[dict(tex0=str(k), users=sorted(keys[k]),
                                 storage='disc' if k else 'requires-draw-class-or-live-GS') for k in sorted(keys)])
    target = out/'world_texture_catalog.json'
    assert not target.is_symlink(), 'private catalog must not be a symlink'
    target.write_text(json.dumps(report, indent=2)+'\n')
    return report


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--profile', choices=P.SUBS, required=True)
    ap.add_argument('--iso')
    args = ap.parse_args()
    private_assets(P.ROOT)
    for sub in P.SUBS[args.profile]:
        r = export(args.profile, sub, args.iso)
        print(f'{args.profile}/{sub}: PASS {r["fixed_textures"]} fixed textures, '
              f'{r["unresolved_keys"]} unresolved references, {len(r["variants"])} variants, '
              f'{r["capture_count"]} ' + ('census captures (no GS freeze checked)' if DISC_RUNS.get(sub)
                                          else 'exact GS freezes'), flush=True)


if __name__ == '__main__':
    main()
