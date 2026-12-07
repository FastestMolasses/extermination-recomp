# Disc-only exports

Sections are written per lane; the lead merges them.

## disc-libs

Eight export steps now run from the disc alone (no PCSX2 captures) with byte-identical outputs:
`area00_library`, `area02_library`, `area04_library`, `mid_library`, `boss_library` (a cascade on
`assets/scene_snow/roger/resources.emrs`: run in the order of tools/asset_exporters.json, after
`roger_banks`, `coat_face`, `cable_scene`, and before `later_library`), `area00_runtime_tables`,
`area01_boot_scripts`, `boot_constants`.

What was disc bytes all along: the library extensions come from the chunk 27 library file and the
roster walk over the ELF/overlay; the runtime-table windows and the boot scripts are ELF bytes. The
captures only verified them. Every capture read is now conditional: with captures present the checks
run exactly as before; without them the tool prints a note on stdout and skips them (the disc models
are still checked for exact delivery).

Differences in disc-only mode (reports only, never read by `src/`):
- receipts in build/levels/*-library-export/receipt.json and the tools' stdout count 0 snapshots, live
  handles, crate husks, owner observations;
- `assets/area01_boot_scripts/manifest.json`: `capture_mutated_words` is `{}` (it lists the words the
  AREA01 captures changed at run time). All `.emsc` / `.emsp` / `timeline.json` are byte-identical.

`boot_constants`: the output keeps only runs of the boot image that no recorded state changed. The 97
(offset, size) pairs are committed as numbers in `tools/boot_constants_runs.json`; the disc path fills
the bytes from the ELF. With snapshots present the runs are recomputed as before and compared with the
table (a warning if it is stale); `python3 tools/export_boot_constants.py --recompute` rewrites it.

Commands in tools/asset_exporters.json are unchanged.

## disc-scene

The first level's assets (startup, New Game, AREA11 through its exit into AREA01) now build from an
empty `assets/` by exact commands, from the disc alone. The ordered list is
`tools/asset_recipe_first_level.json` (`{name, cwd: "port"|"decomp", cmd, outputs}`, 87 steps; the
decomp-side steps run in `../extermination-decomp`). docs/STARTUP.md's table now gives every row's
exact command (rows 1, 2, 8, 10, 12, 13, 62, 70..73 changed; rows 76..79 added for the steps the route
reads that the table lacked).

**What the route reads.** An open() log (a DYLD interposer) of the level smoke through `a01_arrival`
on the installed tree: 150 files under `assets/` (plus the two movies). Of the decomp's
`export_props.py` outputs only `props/area_item_0b.emdl`, `area_item_13.emdl` and
`area_parachute.emdl` are opened; `export_area11_props.py` now writes them byte-identically (the
same f05+f06 per-area table carve), so `export_props.py` leaves the first-level recipe. The level
parts of the old `export_level.py --level` pass and the `--gs-materials` reports are not opened.

**scene.txt.** `tools/export_scene_manifest.py` writes the whole manifest from the boot ELF and
the AREA11 overlay with the decomp's decoders: the spawn table (entry 0), the placement table
0x82A3C0 (fans, decor prop, panel, terminal, door, truck, crates, drums), the deferred registry
D_0024D820[11] (the seven pickups, the gun and its cable), D_0024DB80 (door sounds), D_00251C50[30]
(fog and light rig), D_0024D650 (weather bits), the canopy record (export_opening_scenery), the
pickup lights (export_pickup_lights), the terminal's use-scan record 0x82AB10 and script 0x82A990's
line word and face yaw. Port constants are named in the tool: file names, and legacy tokens of lines
nothing reads (`spawn` yaw 0.610864, the measured `opencam` pose, the door radius 10, the gun/cable
yaw 0). All 47 non-comment lines equal the installed manifest (`--check`). The decomp's
`export_level.py --examine` no longer reproduces the installed examine line (it writes the use-scan
anchor without `terminal`/`face`, which em_scene would load as a legacy examine object), so the
passes are replaced rather than recorded. em_scene reads only `collision`, `background`,
`weather`, `area11effect`, the `pickup` lines and the `grate` line's presence in AREA11: a manifest
of those 16 lines gave the same level-smoke tick log and random trace as the full one.

The manifest editors (`export_opening_scenery`, `export_area11_props`, `export_pickup_lights`,
`export_area11_effect`, `export_snow`) now replace their lines where they stand and skip a missing
manifest, so the result does not depend on their order; on the generated manifest they leave the
whole file (comments too) unchanged. The decomp's `export_collision.py` moves the `collision` line
to the end (its update_manifest appends), so the recipe runs it before `scene_manifest`.

**Captures made optional.** `export_player_model_variants.py` skips its fork-RAM check without
recordings; `export_status_coat.py` takes its texels from `FirstLevel.world(13, 0, 0, 1)` (the
costume-1 player packet over AREA13's load) without the a13c capture: byte-identical, and every
texture reads only disc-written blocks. With captures present both run as before (outputs
unchanged, checked).

**Proof (2026-12-07).** Port tree at this branch, a decomp copy with no `build/`, `assets/` and the
port `build/` emptied: 81 of 87 steps rc 0. All 139 opened files they write are byte-identical to
the installed ones and `scene.txt` equals in its non-comment lines. Not disc-only yet (other
lanes): `sfx_registry` (disc-sfx), `area01_level`, `area01_tables`, `area01_shadow_receivers`
(disc-foundation's branch builds all three byte-identically in the same sandbox), and
`area01_world_textures` (its TEX0 set is collected from the live owners of a capture; the disc-built
load image has none, so the catalog would be 396 textures instead of 460: open, needs a committed
key list or the owners' run). With those 10 files copied from the tree, `make` and `make
test-level-smoke` in the sandbox: the game run passed its three phases with a tick log and random
trace identical to the installed tree's; the smoke's checker compares with the decomp's oracle
captures, so it was run from a worktree beside the real decomp over the sandbox's logs: PASS, and
present-again PASS. The route through `a01_arrival` (20 live phases) passed with an identical tick
log too. JSON reports that differ (nothing in `src/` reads them): capture/verification lists
(`player_model.json` verified, `player_model_variants.json` snapshots, `world_models.json`
captured_behaviours, `area01_boot_scripts/manifest.json` capture_mutated_words,
`panel/source.json` and `item_root_source.json` capture fields), absolute source paths
(`cable_scene/camera.json`, `roger/encounter_camera.json`, `opening_camera.json`,
`status_pages_source.json`), fields of older exports (`opening_media.json`), and the order of one
users list (`page_textures.json`).

**For asset_exporters.json.** New steps: `scene_manifest` (`python3 tools/export_scene_manifest.py`,
output `assets/scene_snow/scene.txt`), and the recipe's decomp-side and movie steps. Output lists to
extend: `area11_props` (+ the three props), `render_context` (+ `render_context_fade.emrc`).
