# Native asset builder

The port's game files made from the player's own disc image by C code alone: no Python, no
emulator, no decomp checkout. It replaces `tools/setup_assets.py` (docs/DISC_ONLY.md "The one
command"): every one of its 244 steps is native (2026-12-07) and the macOS app links it by
default. The Python recipe stays the reference the native output is proven against.

## Shape

- `src/assetbuild/em_assets.h`: the app's one entry point,
  `int em_assets_build(const char *disc_path, const char *out_dir, void (*progress)(int done, int total, const char *step, void *ud), void *ud);`
  returning `EM_ASSETS_BUILD_OK` (0) or an error code, with `em_assets_error()` for the sentence.
  `EM_ASSETS_BUILD_INCOMPLETE` (4) means every native step ran and some steps have no native port yet.
  `em_assets_build_ex()` adds the tool options (a pinned ELF for a rebuilt test image, one step
  at a time, a log of the files each step wrote, a reference tree for testing one step).
- `src/assetbuild/ab_core.c`: the disc image mapped read-only (POSIX mmap / Win32 file mapping),
  ISO9660 lookup, the pinned boot ELF check (SHA-1), the DATA.DAT archive index under the names
  the decomp's `tools/extract_data.py` gives (`chunk15/f07_id52.bin`, regions `chunkNN.nI`, the
  same tiling check), `OVERLAY/*.BIN` from the disc, the per-step arena (freed when a step ends,
  failure by `ab_fail`), output files written atomically (`.part` then rename), SHA-1/SHA-256/MD5.
  Nothing is unpacked to disk: every input is a view into the mapped image.
- `src/assetbuild/ab_json.c`: JSON written byte for byte as Python's `json.dumps` writes it
  (both separators styles, `indent=N`, `sort_keys`, `ensure_ascii`) and Python's `repr(float)`.
- `src/assetbuild/ab_gs.c`: GS local-memory addressing (Sony GS User's Manual, local memory
  chapter: PSMCT32/PSMT8/PSMT4 page, block and column arrangement) and the texture-packet scans.
- `src/assetbuild/ab_restab.c`: the resource table D_0028A490 and the loader cursors after a New
  Game into any area/sub, from the INDEX.IDX descriptors (the port's ResourceTable in
  `tools/export_disc_textures_gs.py`), and the EE RAM those loads leave (`first_level_memory`).
- `src/assetbuild/ab_gsworld.c`: GS local memory rebuilt from the disc's texture uploads (the VIF1
  source chain and DIRECT GIF data of each section, the decomp's `export_level._bg_section_chain` /
  `_bg_gs_upload`; the loaders' section rules, `FirstLevel`: library, slot 0x35, area, player
  texture, status pages open and closed) and the freeze-blob layout the texture exporters read.
- `src/assetbuild/ee/ee_float.c`: the EE float model (the port's `tools/ee_float_model.py` /
  `ee_cop1.py`, measured on hardware): COP1 with denormals as zero, truncation and saturation, the
  ADD/SUB operand pre-trim, the VU0 macro forms table, VDIV and VSQRT. Python's arbitrary
  precision becomes 64-bit words with a sticky bit for exponent gaps over 39, a long-division
  quotient and a two-word integer square root.
- `src/assetbuild/ee/ee_cpu.c`: the EE interpreter the original instructions run on (the port's
  Python `test_player_slide_reference.EE`, `RvrEE` and `export_disc_state.DiscEE`): 128-bit GPRs,
  COP1 and VU0 macro on the float model, the MMI subset the executed code uses, delay slots and
  branch-likely, hooks by address, an optional code range, and DiscEE's three DMAC channels (a kick
  is recorded; any other hardware address fails the run).
- `src/assetbuild/ab_discstate.c`: AREA11's first world frame on that interpreter
  (`export_disc_state.first_frame`: boot render, task install, the area bytes, the overlay and its
  init, the first tick, the flame held, the second walk); `disc_textures`' interaction and
  background parts read it.
- `src/assetbuild/ab_tex.c`: textures decoded by TEX0 from rebuilt GS memory (PSMT8 / PSMT4
  through a PSMCT32 CSM1 CLUT; the UI form with alpha scaled and the v-flip undone), the residency
  check (the decode must not change when every block no upload wrote is filled with 0x00 or 0xA5),
  TEX0 sets with their users and the EMOT layout.
- `src/assetbuild/ab_model.c`: model export: the VU1 block streams of skinned and library models
  decoded to welded triangle meshes (`export_native.load_mesh_sections`,
  `export_props.build_placed_mesh` / `build_office0_door_mesh`, with Python's `round()` weld keys),
  first-use texture ids, the texture blob from GS memory (`build_texture_blob`, and
  `export_level`'s variant that reads PSM 0 as PSMCT32), the equipment merge of
  `export_props.build_attached_player`, the EMD3 writer (`write_emdl`), skeleton records and an
  id-0x74 clip's key streams (`export_opening_actors.channel_keys`).
- `src/assetbuild/ab_anim.c`: the player's clip bank baked three ways, each with the arithmetic
  of the tool it ports: `export_native.bake_id74_clips` (`extract_models.parse_id74_prefix` keys,
  `anim_decoder.sample_bone`'s NLERP in host doubles, recentred, travelling clips made in-place;
  Python's `sum()` is ported as CPython computes it, compensated, and `** 0.5` as libm's `pow`);
  `export_opening_actors.OpeningClip` (the stateful cursors and unnormalized blend, every
  operation rounded to a float); and an EMPC clip played under the EE float model
  (`ee/ee_float.c`), as the door and pickup exporters play theirs; plus the EMPC writer and the
  EMD3 header walk the `player.emdl` edits share.
- `src/assetbuild/ab_texsrc.c`: the TEX0 sources the texture steps share (block / face models,
  `export_world_models.model_record`, the player's models, the chain page's producers).
- `src/assetbuild/ab_level.c`: one area export profile over the disc-built load image
  (`level_asset_profiles` profiles and output folders; `disc_capture.DiscCapture`'s EE RAM, made by
  `ab_disc_capture_memory()` in `ab_restab.c`; the four load-map builders the profiles install:
  AREA01's file rows, AREA06's id relabelling, AREA13's top + nested and AREA22's flat id rows),
  read through the map as `LoadedImage` reads.
- `src/assetbuild/ab_panel.c`: the status panel's files: BATTERY, the ITEM root (its drawers
  0020F170 / 0020F2A0 on the EE interpreter) and the status hub atlas (00209DF0 for six hovers x
  two infection states and the fixture pass), with `export_ui.pack_shelf` and the text records.
- `src/assetbuild/ab_iop.c`: IOP modules from the disc (IRX parse, relocation, import linking:
  `tools/iop_disc_image.py`) and the bounded IOP interpreter of `test_iop_stream_reference.Cpu`
  (32-bit, the load-delay hazard refused, hooks, the SPU2 register page, the run's footprint).
- `src/assetbuild/ab_audio.c`: SPU2 ADPCM (Sony SPU2 manual, the ADPCM block format), WAV as
  Python's `wave` writes it, the SShd container, MUSIC.DAT cue rows and stream reads.
- `src/assetbuild/ab_data.c` (generated by `tools/assetbuild/gen_data.py`): the committed non-disc
  tables some steps read (`tools/boot_constants_runs.json`, `tools/disc_cursors.json`), compiled in
  as C string literals so a released app needs no `tools/` folder.
- `src/assetbuild/ab_steps.c`: the recipe's 244 step names in order; `ab_step_list.h` binds the
  native ones to their functions in `src/assetbuild/steps/`, and the `check:` self-checks
  (`src/assetbuild/checks/`) that only run when named.
- The app can link the builder: `make app ASSETBUILD=native` sets `ASSETBUILD_SRC` to the
  builder's library sources (`NATIVE_ASSETS_LIB`: `src/assetbuild/` without the stub and the CLI),
  so the macOS first-launch setup (`src/em_data_install.c`) calls the native `em_assets_build` and
  logs `em_assets_error()` when it fails. Native is the default since it covers the whole recipe
  (2026-12-07); `make app ASSETBUILD=stub` links the developer stub that runs
  `tools/setup_assets.py`. A build with a step not native returns 4 and the setup refuses the
  data, as the setup contract says.
  `em_assets_build` honours `EM_DISC_ELF` (a pinned boot ELF for a rebuilt test image), as the
  stub does. The return codes are `EM_ASSETS_BUILD_*` (`em_data_root.h` owns the `EM_ASSETS_*`
  data-check names).
- CLI: `make em-assets` builds `build/em_assets`; `make assets DISC=/path/to/game.iso` runs it into
  `assets/` (`ELF=` for a rebuilt image). `build/em_assets --list` shows which steps are native.

## Proof

`python3 tools/assetbuild/compare_native.py --steps a,b` (or `--all-native`) runs the native steps
into `build/native_assets/out` with `--ref ../extermination-recomp/assets` (the finished tree the
Python recipe made: its 912 binaries are byte-identical to a fresh disc-only run, docs/DISC_ONLY.md)
and compares every file each step wrote. `--check-table` checks the step table against
`tools/asset_recipe.json`.

**Exporter pins.** `tools/assetbuild/exporter_pins.json` records, per step, a digest of each Python
script the step runs, as it was when the native step was last proven; `make test-asset-parity`
(also run by `--check-table`) fails when one has changed since, so an exporter edit cannot leave its
native step behind unnoticed. After proving a step again: `python3
tools/assetbuild/check_exporter_pins.py --update <step>`. Only the scripts themselves are pinned, not
the modules they import (a shared module's edit shows at the next fresh-run proof).

Two kinds of proof appear below:

- **ref**: every file the step writes is byte-identical to the main checkout's finished tree.
- **fresh**: a later step edits one of the step's files in place, so the finished tree holds only
  the last edit. `compare_native.py --python` first runs the step's own Python command in this
  checkout (its `assets/` is an APFS copy-on-write clone of main's, `cp -cR`) and compares with
  that fresh output; every file is byte-identical to it.

Shared models get their own proof: `python3 tools/assetbuild/check_foundations.py [restab gsworld firstframe iop model level anim tables]`
Shared models get their own proof: `python3 tools/assetbuild/check_foundations.py [levels_split restab gsworld firstframe iop model level anim]`
runs the native `check:` self-checks and compares them with the Python models over many cases:

| model | native | Python | cases | result |
|-------|--------|--------|-------|--------|
| resource table + cursors + loads | `ab_restab.c` | `export_disc_textures_gs.ResourceTable` | every area/sub New Game load and every pinned cursor of `tools/disc_cursors.json` (74) | 74/74 identical (words, New Game D_0028A73C, each load's sector/base/size) |
| GS memory from the disc uploads | `ab_gsworld.c` | `export_disc_textures_gs.FirstLevel` | nine area/sub/mode/costume worlds, three status pages open and closed (15) | 15/15 identical (SHA-256 of the 4 MB and of the covered-block map) |
| AREA11's first world frame | `ab_discstate.c` on `ee_cpu.c` | `export_disc_state.first_frame` | the frame (6 keys) | 6/6 identical: SHA-256 of the 32 MB EE RAM and the scratchpad, the actor list, the freed nodes, every DMA kick, the flame count |
| EE float model | `ee_float.c` | `ee_float_model.py` / `ee_cop1.py` | 20,249 recorded vectors + 620,000 random operands (`tools/assetbuild/check_eefloat.py`) | 0 mismatches |
| EE interpreter | `ee_cpu.c` | `export_disc_state.DiscEE` | 7,000 random programs of 80 instructions (`tools/assetbuild/check_eecpu.py`; a planted mutation is caught) | 0 differ |
| model decoders | `ab_model.c` | `export_native.load_mesh_sections` / `build_texture_blob`, `export_props.build_placed_mesh` / `build_office0_door_mesh`, `export_status_models.skeleton`, `export_opening_actors.channel_keys` | every raw skinned blob in the extract (42), every equipment-library model placed, node-local and its skeleton (3 x 126), every clip of the player bank (459); textures over the first level's GS memory (879; the Python enumerates its own cases too) | 879/879 identical (vertices, triangles, TEX0 keys, texture blob; skeleton records; each node's three key streams) |
| area load images | `ab_level.c`, `ab_restab.c` | each profile's `disc_capture.DiscCapture` + its installed `build_load_map` (one Python process per profile) | every profile/sub of `level_asset_profiles.SUBS` (36) | 36/36 identical (pinned cursor, SHA-256 of the 32 MB RAM, every load-map row: address, extract file, offset, size, label) |
| clip bakes | `ab_anim.c` | `export_native.bake_id74_clips`, `export_opening_actors.OpeningClip` at rate 1, and the EMPC playback as `export_door_player_clips.py` compiles and runs it | every clip of the player bank through both bakes (459 + 459), and every clip an EMPC bank can hold that plays once (314, in banks of 64; 107 refuse on both sides: root motion or a cursor past its last key) | 1232/1232 identical (SHA-256 of the float32 palettes) |
| IOP image + interpreter | `ab_iop.c` | `iop_disc_image.sound_image` + `test_iop_stream_reference.Cpu` (`export_spu2_effects.execute`) | 400 effect command sequences of 1-6 commands on both cores, at the capture's module bases and moved (365 distinct results) | 400/400 identical (SHA-256 of the SPU2 register page and its written mask) |
| table scratch trees | `steps/tables_areas.c` (`ab_tables_tree`) | `export_area03x` / `13x` / `15` / `19x` / `19s1` `_tables.py` on the disc path (`excluded_captures` read as []) | every file of the five trees (75) | 75/75 identical (SHA-256) |
| area scratch trees | `ab_level_tree`, `ab_sfx_tree` (`steps/levels_area.c`, `steps/sfx.c`) | `export_area03x_level` / `13x` / `15` / `19x` / `19s1` and their `_sfx` exporters (`EM_DISC_ONLY=1`) | the five trees the `_split` steps read (105 files) | 105/105 identical (SHA-256; the reports' run paths: the collision log's `wrote` / manifest lines, `excluded_captures`) |
| light-rig directions | `ab_scene.c` (`check:lightrig`) | `export_level.lightrig_angles_to_dir` (the SDK polynomial, binary32 rounding then truncation) | every light of the 45 rig records, signed zeros and turns with their binary32 neighbours, a 1/64-radian grid, 16,000 pseudo-random pairs in [-8, 8] (19,295) | 19,295/19,295 identical (the three components' binary32 bits; a planted mutation of the truncation fails 18,377) |

### The whole-build proof (2026-12-07, all 244 steps)

One native build from the disc image into an empty folder (`build/em_assets --disc
Extermination-rebuilt.iso --elf config/SCUS_971.12 --out <new folder>`, no `--ref`: nothing is read
but the disc and the pinned ELF) returned 0 in 36.2 s (33.5 s CPU, peak 3.7 GB resident) and wrote
1394 files, 3.2 GB. Every one of the 413 files of `tools/asset_required.txt` is there.

- **Against a fresh full Python run** (every recipe step's Python in order into an empty `assets/`
  with `EM_DISC_ONLY=1 EM_REFERENCE=v263`, 1319 s): the same 1394 files, none missing and none
  extra; 1300 byte-identical, every binary and text file included; 94 JSON reports differ only in
  the fields of the table below (72 the collision log's output paths, 19 `excluded_captures`,
  8 the background log's scratch path, 10 `reference`, 5 `source`, the records' hashes of those
  reports, `world_models.json` / `player_model.json` capture lists, `spu2/effects.json` `method`,
  `status_pages_source.json` `output`).
- **Against main's tree** (`../extermination-recomp/assets`): 1107 identical, 284 JSON reports in
  the same fields plus main's capture fields, `scene_snow/scene.txt` (main's predates
  `export_scene_manifest.py`: only comment lines differ, and the fresh Python one is identical) and
  `spu2/effects.*` (main has none; identical to the fresh run but `method`). Main also holds 172
  files no recipe step writes (older exporters' outputs and `.bak` files); none is required.
  `tools/asset_freshness.py` counts them as untracked (169 on 2026-12-08) and `orphans --move
  build/asset_orphans_<date>` moves them aside; with them moved, the gates (newgame-control,
  startup/replay audio, spu2-voice) pass.
- `make test-app ASSETBUILD=native` runs the app's real setup through `em_assets_build` twice
  (first launch, then "Rebuild Game Data"): see the Timing section.

### JSON reports: what may differ, per file class

Main's tree (`../extermination-recomp/assets`) is the native builder's disc-only output since
2026-12-07 (lane ASSET-REFRESH, 2026-12-08: a fresh native run of all 244 steps against it: every
binary identical, 60 JSON reports differ only in the run-path logs, `collision/log` and
`background_asset/log`, and the records' hashes of those reports). Rows below marked "main's tree
only" describe the earlier tree a Python run made with the captures present; they no longer occur
against main.

The binaries are always byte-identical. A JSON report is byte-identical too, except for these
fields (nothing in `src/` reads them):

| file class | fields | why |
|------------|--------|-----|
| `startup/game_over.json`, `startup/ending_*.json`, `scene_snow/cable_scene/camera.json` | `source` | the Python writes the absolute path of its own extract folder (the reference holds an old machine's path); the native report names the same file decomp-relative, `../extermination-decomp/extract/chunkNN/...`, like `opening_camera.json` |
| `startup/game_over.json` | `capture_check` | the reference was made with a capture folder; the disc-only recipe passes none, so a fresh Python run has no such field either |
| `scene_snow/opening_camera.json` | `source` | the reference names the decomp's old folder name (`../Extermination/extract/...`); a fresh Python run and the native one say `../extermination-decomp/extract/...` |
| `spu2/effects.json` | `method` | the native builder states the disc path (`... LIBSD, loaded from the disc`), as the Python does when no capture exists; with the developers' capture present the Python says `captured resident LIBSD` (the binary is identical either way: its header carries the capture's digest constant) |
| `scene_snow/page_textures.json` | `textures[4].users` (main's tree only) | main's file predates the `0x00255320` source block (001E7050's breath); a fresh Python run lists it, as the native one does |
| `levels/*/world_texture_catalog.json` (13x, 19x, 19s1, 00 sub 2, 06 sub 1) | `textures[16 or 17].users` (main's tree only) | the same `0x00255320` source block: main's catalogs predate it; fresh Python runs list it, as the native ones do |
| `area01_world_textures.json`, `area00/02/04_sub*_world_textures.json`, and the 03x / 04x scratch catalogs `build/area03x/assets/tree/*/sub*/world_texture_catalog.json` | `textures[15..18].users` (main's tree only) | the same `0x00255320` source block (`001CFBE0 source 0x00255320`): main's files predate it; fresh Python runs list it, as the native ones do |
| `area01_boot_scripts/manifest.json` | `capture_mutated_words` (a Python run with the AREA01 route captures present) | with the captures present the Python lists the words each capture's RAM differs from the ELF window; the disc path, Python (`EM_DISC_ONLY=1`) or native, has none: `{}`, as main's tree (native disc-only output since 2026-12-07) holds |
| `levels/07/sub0`, `levels/14/sub0` `world_textures_mode1_*.emot` | none now (binary) | an older main tree held `level_world_textures@*`'s versions of these variant files; `player_texture_variants@*` rewrites them later in the recipe, and main's tree (native disc-only output) holds the rewritten files: identical to a fresh native run (2026-12-08) |
| `levels/*/shadow_receivers.json` | `captures`, `compared_bytes`, `capture_paths` (a Python run with the recorded captures present) | with the captures present the Python compares each with the bank; the disc-only path, Python or native, has none: 0, 0, [], as main's tree holds |
| `levels/*/player_texture_variants.json`, `scene_snow/player_texture_variants.json` | `variants[].cross_checked` (a Python run with fork recordings present) | the fork-recording cross-check runs only where recordings exist and not under `EM_DISC_ONLY=1` (export_area11_player_variants honours it since 2026-12-08); main's tree and the native step have [] |
| `scene_snow/world_models.json` | `models[].placed_behaviours`, `models[].captured_behaviours`, `verified` (a Python run with the developers' AREA11 captures present) | with the captures present the Python verifies the bank against each and lists the behaviours it saw bound; the disc path (no captures; `--no-verify` in a fresh run) lists none and takes the placed behaviours from the seven REQUIRED owners, as the native step does and main's tree holds |
| `area*/**/sfx/banks.json` | `captures`, `slots` (main's tree only) | main's tree was made with the recorded captures present (each capture's driver tables checked against the disc rule); the disc path, Python (`EM_DISC_ONLY=1`) or native, lists none |
| `area04/sub0/sfx/sfx_registry.json`, `area22/sub0/sfx/sfx_registry.json` | the key-on fields `pan_level`, `level`, `product`, `slide`, `pan_slide` (main's tree only) | main's files predate those fields (their `.emsr` is identical); a fresh Python run writes them, as the native one does |
| `area*_shadow_receivers.json` (main's tree only) | `captures`, `compared_bytes` | as `levels/*/shadow_receivers.json`: main's tree was made with the recorded captures present |
| `area*/loaded_sub_proof.json` (main's tree only) | every row | per capture, the differing rows of each sub's load map against its RAM; no capture, no rows: `{}` |
| `area*/level/level.json`, `area*/**/level.json`, `area*/**/cells.json` | `collision/log` (the `wrote` and `manifest:` lines); main's tree only: the capture fields (`load_map_bytes_equal`, `descriptor_buffer`, `kicks`, `distinct_level_refs`, `static_bank/grid`, `cells/moved_uids`, `cells/captures`, `textures/texture_comparisons_with_captures`, `background`, `ctx_room_block`, the collision log's `verified against` lines, `ram_source`) | export_collision.py prints the absolute path of the file it wrote and of the scene.txt it updated, so the line names the output folder of the run; main's tree was made with the recorded AREA captures present (load-map, kick, cell-hull, collision-RAM and context checks), the disc-only path, Python or native, runs none |
| `area*/tables.json`, `area*/**/world_models.json` (the table steps) | main's tree only: every `captures` / `captures_equal` / `verified` list, `ambiguous_sources`, `run_time_words`, `captured_behaviours`, `record_params_of_those_behaviours`, the per-capture spawn rows | main's tree was made with the recorded captures present; the disc path, Python (`EM_DISC_ONLY=1`) or native, lists none |
| `area13/tables.json`, `area13/area19/tables.json`, `area19/tables.json`, `area22/tables.json` (and the scratch trees' reports) | `excluded_captures` | the Python lists the developer capture folders that end in another area, even on the disc path; a player's machine has none, so the native report lists none |
| `area06`, `area13`, `area19`, `area22` (and the split areas') `level.json` | `excluded_captures` | the Python lists the recorded route captures that end in another area whenever their RAM files exist on the machine, even with `EM_DISC_ONLY=1`; a player's machine has none, and the native report lists none |
| `area13/sub0/level/level.json`, `area15/sub*/level/level.json` | `background_asset/log` (its last line) | export_level.export_background prints the path of the scratch asset it wrote under the port's `build/`; the native step writes no scratch file and names the same place beside its own output folder |
| the area "assets" steps' `level/level.json` (AREA14, AREA17, AREA18, AREA21) | `background_asset/log`'s last line | it names the scratch scene file the Python writes beside the output tree (`<root>/build/<lane>/assets/scratch/<target>/background/<capture>/background.embg`); the native line names the same path beside its own output folder, so it is identical in a recipe run (`<root>/assets`) and differs in a test tree (`build/native_assets/out`) |
| the area "assets" steps' `tables.json`, `level/level.json` (`area00/sub2`, `area01/sub1`, `area02/sub2`, `levels/03/sub0`, `area06/sub1`, `area07/sub*`, `area08/sub*`, `area14` .. `area21`) and their place records (`sub<s>.json`, `area07.json`, ...) | `excluded_captures`; the records: the hashes of the reports that differ | the Python lists the recorded capture folders whose area bytes leave the target (it reads the recordings' files even on the disc path); a player's machine has no recordings, so the native list is `[]`. Each place record hashes every file of the sub, so it differs exactly where those reports do |
| the split records `area13/reload/reload.json`, `area19/reload/reload.json`, `area15/area15.json`, `area19s1/sub1.json` | the `sha256` / `bytes` entries of the placed reports that differ in the fields above (`cells.json`, `level.json`, `tables.json`) | each record hashes every file it places or compares, so it differs exactly where those reports do; key order, the identical / differing / added sets and every binary's word diffs are identical |
| `scene_snow/opening_media.json`, `scene_snow/roger/media.json` | the keys later steps add (`records[].text`, `skew`, `timing_address`, ...) | proved "fresh": identical to the step's own Python output |
| `scene_snow/panel/source.json` | `texels`, `capture_sha256`, `terminal_message` (main's tree only) | main's file was made by an older exporter from the BATTERY page capture (no `texels` key, the capture's digest, a `terminal_message` block the exporter no longer writes: tools/export_message_data.py owns that line now); the disc path, Python (`EM_DISC_ONLY=1`) or native, writes `texels` = `disc (FirstLevel.world() + page 0x21)`, `capture_sha256` = `null` and no `terminal_message` |
| `area0*_sub*_world_textures.json`, `area0*_sub*_shadow_receivers.json` | `reference` | the Python writes the `EM_REFERENCE` it ran with (`fork` by default, `v263` when a developer forces the disc-only recording path); the native report always says `fork`, the default a player's machine has |
| `scene_snow/player_model.json` | `verified` | the Python lists the developers' recorded EE RAM captures it checked the model against whenever they exist on the machine, even with `EM_DISC_ONLY=1`; a player's machine has none, and the native report lists none |

Side files the Python writes under `build/` (receipts such as `build/pickup_owner_reference/export.json`,
`build/area11_scripts/export.json`, `build/player_tables/export.json`, `build/elevator_reference/export.json`)
are not assets and are not made natively. Capture checks (RAM dumps, GS freezes) run in the Python
only where the captures exist; a player's machine has none, so the native steps skip them, the
same as the disc-only Python path.

### The area asset reference tests on a disc-built tree (lane ASSET-TESTS, 2026-12-07)

The `tools/test_area*_assets_reference.py` tests check the capture fields above (cells.json's
moved hulls, proofs and flag calls, tables.json's run-time words, the reports' capture lists,
loaded_sub_proof.json's rows) against the developers' captures. On a disc-built tree (the native
builder's, the assets players get) those fields are empty, so each test derives them itself from
the captures it already loads (the same exporter functions over the disc directory and windows)
and reads the report as the capture-built export would write it; a disc-built report that
carries a capture field is a failure. The lane tests (13x, 15, 19, 19s1, 19x) do the same for
their reports and rebuild the capture-built reload / placement tree with the exporter's own
`_split.split`, after checking the disc-built tree's own split (there `sfx/banks.json` has no
capture list, so it equals the first load's and is listed identical). The derived facts are
pinned per capture as a count-and-digest line (no game bytes) in `tests/capture_facts.json`
(`tools/capture_facts.py`); after a deliberate change re-pin with
`EM_TEST_FULL=1 EM_CAPTURE_FACTS=update python3 tools/test_<area>_assets_reference.py`.
A capture-built tree is read as written, unchanged.

## Progress

All 244 steps are native and proven (round 5, 2026-12-07); the final whole-build proof is below.

| # | step | native in | proof |
|---|------|-----------|-------|
| 1 | startup_screens | `steps/startup_screens.c` | ref: 8/8 (6 emui + manifest.json + screen_modules.emsb) |
| 2, 71, 229-235 | movie_intro, movie_e001, movie_e006s1 .. movie_e64s5 | `steps/movie.c` | ref: 9/9 .mov |
| 3 | startup_audio | `steps/startup_audio.c` | ref: 4/4 |
| 5 | message_data | `steps/message_data.c` | ref: 2/2 (EMMD + EMMP) |
| 4 | disc_textures: `font.emfn`, `interaction.emis`, `background.embg`, `object_textures.emot/.json`, `page_textures.emot/.json`, `panel/item_root.emir`, `panel/battery.emba`, `panel/status_hub_atlas.emha`, `status_models/*` (23: the menu player and its clips, 17 letters, three variants, `models.emsk`) | `steps/disc_textures.c`, `ab_tex.c`, `ab_panel.c`, `ab_model.c` | fresh: 33/33 (its scratch `build/disc_textures/first_level_gs.bin` is not written, below) |
| 15 | player_tables | `steps/elf_tables.c` | ref: 3/3 |
| 18 | opening_scenery | `steps/area11_small.c` | ref and fresh (edits `scene.txt` in place) |
| 21 | area11_panel_collision | `steps/area11_small.c` | ref |
| 25, 87 | streams, streams_final | `steps/streams.c` | ref: 2/2 |
| 26 | area11_opening | `steps/opening.c` | ref: 2/2 |
| 27 | opening_camera | `steps/opening.c` | fresh: 2/2 (`source`, above) |
| 28 | opening_media | `steps/opening.c` | fresh: 4/4; since 2026-12-10 2/2 (the two WAVs are no longer written, PERFORMANCE.md P38; the report and `opening.emfx` identical to the Python's and to main's tree) |
| 29 | area11_roster | `steps/area11_media.c` | ref |
| 30, 57 | spawn_table, camera_tables | `steps/elf_tables.c` | ref |
| 32, 34 | elevator, sdk_math_tables | `steps/area11_small.c` | ref |
| 40 | disc_textures_bg | `steps/disc_textures.c` | ref: 1/1 |
| 36 | pickup_programs | `steps/opening.c` | ref: 2/2 |
| 38 | area11_scripts | `steps/opening.c` | ref: 2/2 |
| 46, 47, 67, 68, 70, 77, 94 | box_tables, pad_tables, aim_fire_tables, collision_contact, script_walk_clips, door_program, credits | `steps/elf_tables.c` | ref |
| 58, 69, 95 | render_context, area_title, sight_tables | `steps/elf_tables.c` | ref |
| 76 | gs_memory | `steps/gs_memory.c` | ref: 1/1 (gs_library.emgm) |
| 83 | boot_constants | `steps/elf_tables.c` | ref |
| 88, 89 | game_over, ending_screens | `steps/startup_screens.c` | ref: 3/3 emui; JSON `source` / `capture_check` (above) |
| 91 | player_hull | `steps/elf_tables.c` | ref (address from the native resource table) |
| 93 | roger_media | `steps/area11_media.c` | fresh: 3/3; since 2026-12-10 1/1 (`media.json`; the WAVs are no longer written, P38) |
| 25 steps | level_world_textures@00 .. @18 (all 25 profiles) | `steps/level_textures.c`, `ab_level.c`, `ab_texsrc.c` | fresh (`EM_DISC_ONLY=1`): 70/70; against main's tree 62/70, the rest above |
| 25 steps | level_shadow_receivers@00 .. @18 | `steps/level_shadows.c`, `ab_level.c` | fresh (`EM_DISC_ONLY=1`): 66/66 |
| 23 steps | player_texture_variants@00 .. @18 | `steps/level_textures.c` | fresh (`EM_DISC_ONLY=1`): 217/217 (reads the step's base EMOT from the output tree, as the Python reads `assets/`) |
| 6 | player_native | `steps/player_model.c`, `ab_model.c`, `ab_anim.c` | fresh: 1/1 (`player.emdl`: the skinned mesh, the seven equipment models, 54 clips baked, textures over the first level's GS memory) |
| 7, 8 | player_clips, player_pose_channels | `steps/player_model.c`, `ab_anim.c` | fresh: 3/3 (`player_clips_full.empx` / `.bank`, `player_channels.empc`) |
| 9-14 | player_stop_clips, elevator_clip, interaction_idle, panel_clip, door_player_clips, pickup_player_clips | `steps/player_model.c`, `ab_anim.c` | fresh, each step alone on the tree the step before it left (the two appending steps refuse a tree that already holds their clips, as the Python does: proved native-first); the chain's final `player.emdl` is also identical to main's tree |
| 45 | world_models | `steps/model_banks.c` | fresh (disc path, `--no-verify`): 2/2; against main's tree the `.emwm` is identical, the JSON differs in its capture fields (above) |
| 48 | roger_banks | `steps/model_banks.c` | fresh: 1/1 |
| 49-56 | coat_face, cable_scene, area00_library, area02_library, area04_library, mid_library, boss_library, later_library | `steps/library_cascade.c` | fresh, each prefix of the chain (`roger_banks` through each step) against the Python's own output, which ran its capture checks here: `resources.emrs` identical at every step, `cable_scene/camera.emcc` / `events.emfx` identical (`camera.json`: `source`, above); the chain's final `resources.emrs` is also identical to main's tree |
| 59 | area00_runtime_tables | `steps/effect_tables.c` | ref and fresh: 1/1 (`effect_tables.emet`, the 164 ELF windows in the exporter's order) |
| 65, 85 | module_loader, module_loader_final | `steps/module_loader.c`, `ab_restab.c` | ref and fresh: 4/4 (the EMML pack, 238 MB, written straight from the image, and its receipt). `level_module_pack_final` (the second pack, `assets/levels/modules.emml`, 222 MB, which the game never opens) left the recipe on 2026-12-10 (docs/PERFORMANCE.md P37): `tools/test_level_module_pack_reference.py` makes it under `build/levels/` when it needs it |
| 244 | texture_store | `steps/texture_store.c` | ref and fresh: 254/254 (`world_textures.emts` and the 253 catalog indexes, from main's version-1 tree, from a version-2 tree with `--ref`, and in place over one: identical to `tools/emot_store.py` each time; docs/PERFORMANCE.md P36) |
| 42, 43, 236-244 | player_shadow, roger_shadow, npc2a_shadow .. npc34_shadow | `steps/model_banks.c`, `ab_anim.c` | ref and fresh: 11/11 |
| 95 | spu2_effects | `steps/spu2_effects.c`, `ab_iop.c` | fresh (disc path): 2/2; against main's tree (exported 2026-12-07) `effects.emrv` identical, `effects.json` its `method` (below) |
| 35 | status_models | `steps/disc_textures.c` (step 4's part alone) | ref: 23/23 |
| 62, 79 | player_model, player_model_variants | `steps/status_player.c` | fresh (disc path: `--no-verify` / `EM_DISC_ONLY=1`): 2/2, 5/5; against main's tree the `.emom` files are identical, the reports differ in their capture fields (`verified`, `snapshots`: empty natively, as on the disc path) |
| 63 | status_pages | `steps/status_pages.c`, `ab_status.c` (with the boot screen module 0x28's GS step since 2026-12-07, the card check's screens) | ref and fresh: the `.emsp` identical; `status_pages_source.json` differs only in `output` (the Python writes its own output path; the native report names it repo-relative) |
| 64 | status_map | `steps/status_map.c` | ref and fresh: 23/23 |
| 78 | item_root | `steps/status_item_root.c`, `ab_panel.c` (`ab_item_root_trails`) | fresh: 2/2; against main's tree the `.emir` is identical, the report differs in `texels` / `capture_sha256` (main's predates the disc path and was made with the capture) |
| 80 | status_coat | `steps/status_coat.c` | ref and fresh: 2/2 |
| 81 | status_hub | `steps/status_hub.c` | ref and fresh: 3/3 (the EMHA, the EMHS records and `status_hub_commands.json`: the twelve layouts, the fixture with its dynamic workers executed, the marker strips on their own oracle instance, the ten help lines over the first level's memory) |
| 39 | roger_resources | `steps/status_roger.c`, `ab_model.c` (`ab_mesh_exact`) | ref and fresh: 4/4 |
| 82 | roger_cinematic | `steps/status_roger.c` | ref and fresh: the three binaries identical; `encounter_camera.json` differs only in `source` (decomp-relative, like `opening_camera.json`) |
| 92 | area11_player_variants | `steps/status_area11_variants.c` (`ab_object_tex0_fixed` in `steps/disc_textures.c`) | fresh on the disc path (`EM_REFERENCE=v263`: no guided recording): 7/7; against main's tree and a fresh run with the recording present only `variants[1].cross_checked` differs |
| 37, 86 | sfx_registry, sfx_registry_final | `steps/sfx.c`, `ab_sfx.c` (resolver, EMSR v2 writer, the disc rule; `tools/sfx_disc_facts.json` and `tools/sfx_registry_scenes.json` embedded) | ref and fresh (disc path): 2/2 each (34299 entries, 2058 samples, 39 scopes) |
| 98, 103, 106, 112, 123, 128, 139, 150 | area00_sfx, area01_sfx, area02_sfx, area04_sfx, area06_sfx, area13_sfx, area19_sfx, area22_sfx | `steps/sfx.c`, `ab_sfx.c` | fresh (disc path): 38/38; ref: every `.bin`/`.emsr` identical, `banks.json` json-meta (below) |
| 116, 132, 136, 143, 147 | area03x_sfx, area13x_sfx, area15_sfx, area19x_sfx, area19s1_sfx | `steps/sfx.c`, `ab_sfx.c` | write nothing (their outputs are scratch trees for the `_split` steps): `--steps` and `--python` 0/0; the trees as `ab_sfx_tree` computes them in memory are proved by `check:levels_split` (below) |
| 72 | area01_level | `steps/area_level.c`, `ab_area.c`, `ab_collision.h` (`steps/collision.c` as a callable bake) | fresh (`EM_DISC_ONLY=1`): 30/30 (`level.json`: the collision log's absolute paths, below); against main's tree 29/30 binaries and text identical, `level.json` capture fields (below) |
| 73, 100, 108, 120 | area01_shadow_receivers, area00_shadow_receivers, area02_shadow_receivers, area04_shadow_receivers | `steps/area_shadows.c` (`ab_shadow_emsr`, split out of `steps/level_shadows.c`) | fresh (`EM_DISC_ONLY=1`): 12/12; against main's tree every `.emsr` identical, the JSON `captures` / `compared_bytes` (below); `level_shadow_receivers@*` unchanged (66 files, the same verdicts as before the split) |
| 97 | area00_level | `steps/area_level.c` | fresh (`EM_DISC_ONLY=1`): 12/12 (`cells.json`: the collision log's paths, above); against main's tree the binaries identical, the three reports' capture fields |
| 105, 90 | area02_level, area04_level | `steps/area_level.c` (`sub_export`; the grid section bake `ab_area_collision_section`) | fresh (`EM_DISC_ONLY=1`): 51/51 (`cells.json`: the collision log's paths); against main's tree the binaries identical, the reports' capture fields and `loaded_sub_proof.json` (below) |
| 74, 101, 109, 121 | area01_world_textures, area00_world_textures, area02_world_textures, area04_world_textures | `steps/textures_area.c` (the exporters' `collect` with their own labels: AREA01's first census row, the others' every row; FirstLevel.sources with the extract spans) | fresh (`EM_DISC_ONLY=1`): 12/12; against main's tree every `.emot` identical, the JSON `users` (`0x00255320`, above) |
| 117, 118 | area03x_textures@03x, area03x_textures@04x | `steps/textures_area.c` (the level tools per sub: `world_textures`, `shadow_receivers`, `player_variants`), into `../build/area03x/assets/tree/` (`ab_level_outdir`) | fresh (`EM_DISC_ONLY=1`): 35/35; against main's `build/area03x` tree the binaries identical, the reports' known fields (`users`, the shadow `captures`, `cross_checked`) |
| 75 | area01_boot_scripts | `steps/textures_boot_scripts.c` | fresh (`EM_DISC_ONLY=1`): 8/8; against main's tree 7/8, `manifest.json`'s `capture_mutated_words` (above) |
| 84 | area01_tables | `steps/tables_areas.c`, `steps/message_data.c` (`ab_message_emmd`, split out of `message_data`) | fresh (`EM_DISC_ONLY=1`): 9/9; against main's tree 7/9, the two reports' capture fields (below); `message_data` unchanged (ref 2/2) |
| 99, 107, 113, 124, 151 | area00_tables, area02_tables, area04_tables, area06_tables, area22_tables | `steps/tables_areas.c` | fresh (`EM_DISC_ONLY=1`): 48/48; against main's tree every binary identical, the reports' capture fields (below) |
| 129, 140 | area13_tables, area19_tables | `steps/tables_areas.c` (`ab_a13_tables` in `ab_assets_tables.c`, which the area "assets" steps share) | fresh (`EM_DISC_ONLY=1`): 24/27, the three `tables.json` differ only in `excluded_captures` (below); against main's tree every binary identical |
| 115, 131, 135, 142, 146 | area03x_tables, area13x_tables, area15_tables, area19x_tables, area19s1_tables | `steps/tables_areas.c` (`ab_tables_tree`, `ab_tables.h`) | scratch trees only (nothing under `assets/`): the steps compute their tree and keep nothing; `check:tables` 75/75 files identical to the Python's trees (`check_foundations.py tables`) |
| 149, 122 | area22_level, area06_level | `steps/levels_area.c` (`ab_levels.h`: the relocation lists, the id-labelled load map, the flat / ids builder info) | fresh (`EM_DISC_ONLY=1`): 18/18 binaries and text; `cells.json` the collision log's paths, `level.json` `excluded_captures` (above) |
| 127, 138 | area13_level, area19_level | `steps/levels_area.c` (`ab_lv_export_target`; the background frame `ab_lv_background_frame` on `ee_cpu.c`, `ab_background_embg` split out of `steps/disc_textures.c`; the relaxed grid header scan `ab_collision_bake_bytes_relaxed`) | fresh (`EM_DISC_ONLY=1`): 28/28 binaries and text (`background.embg` included); the reports differ in the collision log's paths, `excluded_captures` and the background log's scratch path (above); `disc_textures`, `disc_textures_bg` and the area00/01/02/04 levels unchanged |
| 114, 130, 134, 141, 145 | area03x_level, area13x_level, area15_level, area19x_level, area19s1_level | `steps/levels_area.c` (`ab_level_tree`: the five scratch trees in the memory folder, below) | write nothing: `--steps` and `--python` 0/0; the trees `check:levels_split` builds natively (level + sfx parts) are identical to the Python's `build/<tree>/assets/tree/` files, 105/105 (reports with the run paths removed) |
| 102 | area00s2_assets | `steps/assets_areas.c`, `ab_lv_export_target` (`steps/levels_area.c`: export_area13_level / export_area15_level over one target), `ab_assets_tables.c` (`ab_a13_tables`: export_area13_tables), `ab_assets.c` | fresh (`EM_DISC_ONLY=1`): 14/18 (`cells.json`: the collision log's paths; `level.json`, `tables.json`: `excluded_captures`; `sub2.json` their hashes); against main's tree every binary identical, the reports' capture fields |
| 104, 110, 125 | area01s1_assets, area02s2_assets, area06s1_assets | `steps/assets_areas.c` (as `area00s2_assets`; AREA01 sub 1 is the dynamic-list case, AREA02 sub 2 the no-area-bank case) | fresh (`EM_DISC_ONLY=1`): 49/55 (`cells.json`: the collision log's paths; each `sub<s>.json` its hash); against main's tree every binary identical, the reports' capture fields |
| 111 | area03_assets | `steps/assets_areas.c`; `ab_area_collision_section_a13` / `ab_collision_bake_bytes_a13` (export_area13_level's collision runner: the relaxed grid-header scan at offset 0 when the strict one finds nothing) | fresh (`EM_DISC_ONLY=1`): 20/21 (`cells.json`: the collision log's paths); against main's tree every binary identical, the reports' capture fields; `collision`, `area0*_level` unchanged |
| 126 | area08_assets | `steps/assets_areas.c` (`multi`: AREA08 and AREA07, subs 0, 2, 3; the side files from the first sub, `area07.json` / `area08.json` over each folder) | fresh (`EM_DISC_ONLY=1`): 108/116 (`cells.json`: the collision log's paths; the two records their hashes); against main's tree every binary identical, the reports' capture fields |
| 152 | second_half_static | `steps/assets_second_half.c`, `steps/assets_targets.h`, `ab_assets.c` | ref and fresh: 36/36 (`static.json` lists this step's own files, the tree of a recipe-order run) |
| 153 | second_half_all | `steps/assets_areas.c` (`step_second_half_all` over `steps/assets_targets.h`: AREA14, AREA16 subs 0 and 1, AREA17, AREA18 (global messages only, no chains), AREA20, AREA21 (its writer windows reported)); the four level backgrounds on the EE interpreter (`ab_lv_background_frame`, `ab_background_embg`) | fresh (`EM_DISC_ONLY=1`): 141/158 (`cells.json`: the collision log's paths; `level.json`: the background log's scratch path, below; the records their hashes, and `area21.json` lists `background_<TEX0>.embg` where the checkout's `assets/` already held step 154's file); against main's tree every binary identical (the four `background.embg` included), the reports' capture fields |
| 154 | area21_ending_background | `steps/assets_areas.c` (the ending's flag through 001D2830 on the EE interpreter, then `ab_background_embg`) | ref and fresh (`EM_DISC_ONLY=1`): 1/1 |
| 60, 61 | object_textures, page_textures | `steps/disc_textures.c` (step 4's object and page parts alone over the same first-level world, as `status_models`) | fresh (`EM_DISC_ONLY=1`): 4/4; against main's tree 3/4, `page_textures.json` `textures[4].users` (above) |
| 66 | static_world | `steps/pages_static_world.c` (the bank extent from its own entry table over `ab_chunk15`: `ab_static_bank_extent` in `ab_texsrc.c`, shared with `disc_textures`, the ELF .data block, both resource-table checks; the `--verify-ram` capture pass is developer-only and not ported) | ref and fresh (`EM_DISC_ONLY=1`): 1/1 |
| 31 | interaction_scan | `steps/disc_textures.c` (step 4's interaction part alone) | ref and fresh (`EM_DISC_ONLY=1`): 1/1 (its receipt `build/interaction_scan_reference/export.json` is not written) |
| 33 | panel | `steps/misc_steps.c` (`ab_battery_emba` over the first level's world plus page 0x21, `ab_emsc_write`) | fresh (`EM_DISC_ONLY=1`): 4/4; against main's tree 3/4 (`source.json`, below) |
| 41 | shadow_receivers | `steps/misc_steps.c` (`ab_shadow_emsr_bank`, split out of `ab_shadow_emsr` in `steps/level_shadows.c`) | ref and fresh (`EM_DISC_ONLY=1`): 1/1 |
| 44 | actor_collision_export | `steps/misc_steps.c` (`ab_cell_directory`) | ref and fresh (`EM_DISC_ONLY=1`): 1/1 |
| 119, 133, 137, 144, 148 | area03x_split, area13x_split, area15_split, area19x_split, area19s1_split | `steps/splits_areas.c` (each builds its scratch tree in the memory folder: `ab_level_tree`, `ab_tables_tree`, `ab_sfx_tree` and, for area03x, the three level texture tools per sub; then places it: `levels/03/sub1`, `03/sub2`, `04/sub1`; `area13/reload/` + `reload.json`; `area15/` + `area15.json`; `area19/reload/` + `reload.json`; `area19s1/` + `sub1.json`); `ab_out_list` / `ab_path_sort` (`ab_core.c`: an earlier step's folder listed over the output and reference trees, in `sorted(Path.rglob())` order) | fresh (`EM_DISC_ONLY=1`, after the recipe's `_level`, `_tables`, `_sfx`, `_textures` Python steps rebuilt `build/<tree>/assets/tree/`): 148/168, every binary identical; `cells.json` the collision log's paths, `level.json` / `tables.json` `excluded_captures` and the background log's scratch path, the records only the hashes and sizes of those reports (below); the same 168 files as the Python places. Against main's tree every binary identical, the reports' capture fields. Native 2.0 + 0.3 + 0.4 + 0.3 + 0.2 s with their trees, vs the Python chains' 80, 6, 10, 6 and 6 s |
| 17 | scene_manifest | `steps/scene_manifest.c` (`steps/scene_area11.h`: the overlay + ELF reader, deferred records, placement table, canopy, pickup-light owners), `ab_scene.c` (the light rig and its directions, `check:lightrig`) | fresh: 1/1 (`scene.txt` written whole) |
| 19 | area11_props | `steps/scene_props.c`, `ab_model.c` (`ab_mesh_nodes_exact`: exact weld keys) | fresh as the chain `scene_manifest`, `opening_scenery`, `area11_props`: 9/9; ref: the eight binaries identical |
| 20 | pickup_lights | `steps/scene_props.c` | fresh as the chain through `pickup_lights`: 3/3; ref: the two EMDLs identical |
| 22 | door_original | `steps/scene_props.c` (the clips through `ab_oclip_tracks`) | ref and fresh: 3/3 (the report under `build/` is not written) |

`scene_snow/scene.txt` (made by `scene_manifest` and edited in place by `opening_scenery`, `area11_props`,
`pickup_lights`, `area11_effect` and `snow`): the native chain in recipe order (`collision` through `snow`,
nine steps) is byte-identical to a fresh Python run of the same chain (`EM_DISC_ONLY=1 compare_native.py
--python`: 24/24). Against main's tree its 47 non-comment lines are identical
(`export_scene_manifest.py --check` passes on both) and only comment lines differ: main's file predates
`export_scene_manifest.py` (it keeps the earlier exporters' comments), so it changes when main's assets are
re-exported.

## What remains

No step. Cleanups that change no output:
- The Python `_split` steps delete stale files from their folders; the native builder removes
  nothing, because it always writes into a fresh `out_dir` (the setup contract).

## Decisions

- **The disc is mapped, nothing is unpacked.** Every input is a view into the image: the
  decomp's `extract/` names (`chunk15/f07_id52.bin`) are resolved to DATA.DAT ranges with the
  same tiling check `tools/extract_data.py` makes. The Python's extract-vs-DATA.DAT
  cross-checks therefore have nothing to compare and are not ported.
- **Steps that edit an earlier step's file** read it through `ab_read_out()` from the output
  tree (or `--ref` when one step is tested alone), exactly as the Python reads `assets/`.
- **Scratch outputs under `build/` are not written.** A recipe output outside `assets/` (step 4's
  `build/disc_textures/first_level_gs.bin`, the GS memory as a PCSX2 freeze blob) only feeds later
  Python steps; the game never reads it, and native steps rebuild the same memory in memory.
- **The table steps' scratch trees are computed in memory.** `area03x` / `area13x` / `area15` /
  `area19x` / `area19s1` `_tables` write only `build/<name>/assets/tree/...` in Python; natively the
  step runs the whole export (every check of the disc path) into the step's memory folder (below)
  and keeps nothing, and `ab_tables_tree(c, step)` (`ab_tables.h`) builds the same files there,
  under the tree's own paths, for a native `_split` step. The chains each overlay's committed C starts are pinned in
  `steps/tables_areas.c` as the Python pins them (it re-reads the decomp's C to check the pins;
  the decomp is not on a player's machine).
  The per-area scratch trees (`build/<name>/assets/tree/...` of `area03x`, `area13x`, `area15`,
  `area19x`, `area19s1`) are not written either: the builder writes nothing outside its out
  dir. Their `_level` and `_sfx` steps are no-op steps, and a native `_split` builds the tree in
  the **memory folder**: an output path starting `mem:` (`AB_MEM`) is kept in the step's
  arena (`ab_writev`, `ab_read_out`, `ab_out_exists`, `ab_mem_list`), never on disk;
  `mem:X` stands for the port's `build/X` where a report names it. `check:levels_split`
  writes the trees' level and sfx parts out under `checks/` to compare them. The five `_split` steps
  (`steps/splits_areas.c`) build their whole tree there (level, tables, sfx and, for area03x, the
  textures part) and place it; the Python split's removal of stale files from its output folders
  has no native counterpart (the builder writes into its output folder and removes nothing).
- **The texture census is embedded.** `tools/texture_census.json` (numbers and capture names:
  each recorded capture's library / resource / face bindings, page keys and texture packet, and
  each output's key digest) is compiled in by `gen_data.py`, as the disc-only Python reads it; the
  native step stops when its final key list differs from the census digest, as the Python does.
- **The library steps walk the rosters.** Each `area*_library` / `mid_library` step walks its
  areas' static rosters over the pinned ELF and the pinned area overlay (as 001B6990 / 001B6910
  walk them) and stops when the pickup-model census differs from the exporter's own expected set,
  then checks that every model the area binds is delivered with the file's bytes. The output does
  not depend on the walk; it is the exporter's guard, kept.
- **Self-checks** (`check:` names, `src/assetbuild/checks/`) never run in a normal build; they
  exist so a shared model can be proved over many more cases than the recipe uses.
- **The original instructions are the oracle.** Steps the Python computes by executing original
  code (the first frame, the ITEM root and status hub drawers, the sound driver's effect path) run
  the same instructions on the C interpreters, never the port's translated game code.
- **Hook boundaries follow the Python oracles.** Where an oracle answers a call itself (a sprite
  drawer that records its TEX0, string copies, LIBSD stubs), the native hook does the same and
  nothing more. One exception: the status hub's glow-marker call runs 00208750 on a separate
  Python interpreter instance only to check its line strips; it leaves the hub run's state alone
  and draws no texture, so the native hook checks its argument and returns.
- **Oracle self-checks are kept** where cheap: the IOP run's footprint (only the two modules and
  the pinned stack residue read; no unlinked import reached) and the moved-bases rerun.
- **The door and pickup clips are played by the builder's own code, not the port's.** Their Python
  exporters compile the port's `src/game/em_player_pose.c` / `em_pose_bank.c` /
  `em_pose_transition.c` and run them; the builder does not link the port's game code. `ab_anim.c`
  re-expresses that playback (the cursor seed and advance, the blend, the matrix, the host-float
  hierarchy) on `ee/ee_float.c`, which is proven against `ee_float_model.py`; the bytes are proven
  against the Python step and `check:anim` plays 207 more clips against the port's compiled code.
- **Python's float arithmetic is ported as CPython does it.** `sum()` over floats is compensated
  (Neumaier, CPython 3.12+), and `x ** 0.5` is the C library's `pow`, which differs from `sqrt` in
  about 0.1% of inputs (the compiler would turn `pow(x, 0.5)` into `sqrt`; the builder calls it
  through a volatile pointer). The recipe's 54 player clips happened to hit neither; `check:anim`
  over the whole bank found both.
- **The emulator is not needed** for any step so far, and no planned route needs one.

## Timing

Round 4 (153 native steps): 24 s on an M-series Mac (the nine movies remux 650 MB of PSS in about
a second; `streams` reads the music and voice archives in about 3 s), writing 620 MB. Step 4
takes 0.4 s natively, its 23 status models included (the Python's other parts about 30 s, its
`status_models` part 3.7 s); `spu2_effects` 0.1 s; every foundation self-check together 14 s
(`check:model` 0.3 s native). The 25 `level_world_textures` steps take 2.4 s natively against
about 2 minutes of CPU in Python (23 s on 8 cores); the 25 shadow-receiver steps 0.6 s; the 23
`player_texture_variants` steps 12 s (seven GS worlds per sub). The model export steps take
0.4 s together (the player chain 0.2 s; the Python takes about 20 s for the same steps); the library cascade 0.1 s; the three module-loader packs 2.6 s (460 MB). The full
Python recipe takes 18 minutes; the native steps replace the Python steps for the same files.

**The whole recipe (all 244 steps, 2026-12-07, M-series Mac):** natively 36.2 s wall (33.5 s CPU,
2.1 s system, peak 3.7 GB resident) from the disc image into an empty folder, 1394 files, 3.2 GB;
the fresh full Python recipe took 1319 s (22 minutes) for the same files, so the native build is
about 36 times faster. `make test-app` with the native builder takes 96 s, two whole setups
included (first launch and "Rebuild Game Data"). Not yet tuned: where the peak memory goes is not
measured yet (the performance pass comes later).
