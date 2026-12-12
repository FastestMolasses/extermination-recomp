# Original startup and first-level opening

The native entry point now runs the original startup sequence: warning, Sony,
Deep Space, E900 movie, and the three-choice title. New Game requests E900 again
before loading AREA11/sub0/entry0. Two developer switches start elsewhere
(section "Developer switches"): `EM_NEW_GAME=1` enters the original New Game
route without the frontend, `EM_START_AT=<name>` loads a start-point save
through the boot title's LOAD GAME, and `EM_SKIP_STARTUP=1` selects the older
debug fixture, which is not the New Game route.

Source evidence is maintained in the sibling decomp's local docs/STARTUP.md.
The original PS2 executable and local runtime are authoritative. The old and
current ports both contain approximations and incorrect translations.

## Local assets

Every asset is generated locally from the user's own disc and boot ELF,
and stays in the ignored `assets/` tree; nothing here is committed. The list
below is the one ordered list of every export step the first level uses
(housekeeping step HK, 2026-09-23). Commands run from the port directory
unless they start with `cd ../extermination-decomp`.

**Inputs** (all local, all the user's own): the extracted disc in
`../extermination-decomp/extract/` (the decomp's extraction tools), the pinned boot
ELF `../extermination-decomp/config/SCUS_971.12` and the disc image (`--iso`,
default `../extermination-decomp/Extermination-rebuilt.iso`; INDEX.IDX gives the
loaders' descriptors, and the movie and streams are read from it).

**No PCSX2 capture and no RAM dump is needed** (chain step "every
first-level asset from the disc", 2026-09-28; DISC_TEXTURES.md section 9).
Since 2026-10-02 this holds for steps 30 (`interaction.emis`) and 40
(`background.embg`) too: their run-time values come from the first world
frame that the original code builds from the disc
(`tools/export_disc_state.py`, DISC_TEXTURES.md 9.4). Every step below names
a command that reads only the disc, the extract and the ELF. The textures come from the first level's GS
memory rebuilt from the disc with the original's own upload sequence (step
4 writes it to `build/disc_textures/first_level_gs.bin` for the steps that
take a `--gs` / `--p2s` texel source); the resource table D_0028A490 is
rebuilt with the loaders' rules (`ResourceTable`). The PCSX2 captures in
`../extermination-decomp/build/startup-reference/` and `build/s87/route/` are
oracle inputs for the reference tests and optional cross-checks of the
exporters (`--capture`, `--verify-ram`, `--route-captures`: run when the
developer has them, never required); they are never deleted.
`make test-disc-textures-reference test-disc-assets-reference` compare the
disc-only outputs with the capture-derived files, and the whole level smoke
passed on a tree rebuilt by these commands with no capture visible
(DISC_TEXTURES.md 9).

**Classes.** Measured on 2026-09-23 by removing each file the live route
reads, one at a time, and running `EM_STARTUP_TEST=newgame-level` (New Game
through the elevator ride) headless from a copy of the tree:
- **R** required: without it the startup or New Game stops, a scene fault
  latches (fail-stop), or the level smoke fails.
- **L** live: read by the route; without it the route still passes with an
  identical tick log, but something is missing or a placeholder is drawn.
- **B** live, behaviour: without it the route passes but the tick log changes.
- **T** not read by the live game yet: read by reference tests and by
  translations that are still unbound; it becomes required when the named
  lane binds them.
- **X** not read by the first level (legacy fixtures, other scenes, reports).

Order matters where a later step patches an earlier output (the scene
manifest `scene_snow/scene.txt`, `player.emdl`, `player_channels.empc`).

| # | Step | Writes | Class | Read by |
|---:|---|---|---|---|
| 1 | `cd ../extermination-decomp && python3 tools/export_startup.py --extract extract --out ../extermination-recomp/assets/startup` | `startup/logo_*.emui`, `title_*.emui`, `screen_modules.emsb` | R | em_frontend (boot resources) |
| 2 | `python3 tools/export_movie.py --iso ../extermination-decomp/Extermination-rebuilt.iso --disc-path /MOVIE/E900.PSS --out assets/startup/intro.mov` | `startup/intro.mov` | R | em_frontend (E900) |
| 3 | `python3 tools/export_startup_audio.py --decomp-root ../extermination-decomp` | `startup_audio/` | R | em_startup_audio |
| 4 | `python3 tools/export_disc_textures.py [--iso /path/to/owned.iso]` (DISC_TEXTURES.md; after the decomp's extract; replaces the decomp's `export_font.py --ee <an EE RAM dump>`) | `font.emfn`; also steps 34, 51 and 52's files, the texture files of step 32 (`battery.emba`, `item_root.emir`, `status_hub_atlas.emha`) and steps 30 and 40's files, each byte-identical to its tool's own output; `build/disc_textures/first_level_gs.bin` (the rebuilt GS memory the later `--gs` / `--p2s` steps read) | R | the message glyph draw (tall glyphs), em_hud (module 0's resource slots 0 and 1, loaded by the boot's 001FF1E0(0)) |
| 5 | `python3 tools/export_message_data.py` | `message/message_data.emmd`, `message/message_presenters.emmp` | R | em_message_live (step F, 001FCA10); the .emmp its mode-3 / mode-4 presenters (em_message_presenters_live; since the status UI step every status page's lines need it: a status screen faults without it) |
| 6 | `cd ../extermination-decomp && .venv/bin/python tools/export_native.py --attach --no-glow --mesh extract/chunk28/f00_id3b.bin --anim extract/chunk28/f01_id3c.bin --clips 349,2,3,69,67,75,272,273,283,51,274,275,276,277,278,279,280,281,282,1,267,268,269,270,271,0,450,10,70,68,30,31,32,33,86,87,42,92,452,455,53,54,94,115,375,36,44,45,46,20,71,64,65,66 --p2s ../extermination-recomp/build/disc_textures/first_level_gs.bin --out ../extermination-recomp/assets/player.emdl` (after step 4; the usage list of export_native.py plus `20,71,64,65,66`, the clips step 8 rewrites in place; `--p2s` over the rebuilt GS memory replaces the GS dump `--gsdump extract/gsdump/frame1.gs`: the two bakes are byte-identical; steps 6 + 7 + 8 reproduce the installed `player.emdl` and `player_channels.empc` whole, test-disc-assets-reference full mode, DISC_TEXTURES.md 9.5) | `player.emdl` | R | the player model and pose bank |
| 7 | `python3 tools/export_player_clips.py` (PLAYER_CLIPS.md; the bank == RAM check runs only when captures are present), then `python3 tools/export_player_pose_channels.py` | `player_clips_full.bank`, `player_clips_full.empx`; `player_channels.empc` | R (`.bank`); T (`.empx`, `.empc`) | the player's one pose owner (em_player_record_pose: the bank at the record's +40; a missing file latches a scene fault at 0x0015BA50 since the display step); the `.empx` is em_pose_chain's (unbound) and the `.empc` the em_player_pose tests' |
| 8 | `python3 tools/export_player_stop_clips.py`, `python3 tools/export_elevator_clip.py`, `python3 tools/export_interaction_idle.py`, `python3 tools/export_panel_clip.py`, `python3 tools/export_door_player_clips.py`, `python3 tools/export_pickup_player_clips.py`, in this order (the elevator, idle, panel, door and pickup clip tools bake from the disc bank; their captured-palette / bank checks run only when the captures are present). `export_player_reversal_clips.py` and `export_player_climb_slide_clips.py` stage to `build/` only: their `--install` is not part of the installed files (the EMPC clip count test_pose_bank_reference pins is the uninstalled one) | clips appended to `player.emdl` / `player_channels.empc` | R (with 6: the `player.emdl` clips); T (the `player_channels.empc` clips) | the interaction runtime's baked timing, the legacy display of the port's stand-ins and of the scenes without an original world (the idle/walk display is the record's since L12), pickup, the legacy door's (not read in AREA11 since census L18), stop clips (the reversal clips are no longer read); the channel appends are read by tests only since the display step; nothing live reads the climb/slide appends: the live climb (L04) and slide (L03) play from step 7's bank |
| 9 | `python3 tools/export_player_tables.py` | `player_clip_rates.emcr` (EMCR v2, rows -1..458: row -1 is what a cutscene skip's +20C = -1 reads; an older v1 file loads but faults on a skip), `player_clip_row0.emch`, `player_loco_tables.emrg` (D_00248740..D_00248ACC: 0017B490's clip rows, 0017C440's and 0017BC40's tier tables, 0017B5C0's and 0017B910's rows, read by the record pose since the Boxes step and by the idle / walk states since L12) | R | 0015BA50's clip-rate worker (em_player_stage_live, since L01) and D_00248C90's +0 column (0015BCF0's evaluator choice, 00182DF0's release; em_player_record_pose since the display step); a missing file latches a scene fault at 0x0015BA50 |
| 10 | `python3 tools/export_scene_manifest.py` (docs/DISC_ONLY.md "disc-scene": every line from the boot ELF and the AREA11 overlay with the decomp's decoders, or a named port constant; replaces the decomp's `export_level.py` manifest passes `--spawn`, `--camregions`, `--lightrig`, `--pickups`, `--examine`, `--fan-owner`, whose `--examine` pass no longer gives the installed line; run it after step 13, whose `export_collision.py` moves the `collision` line to the end; the later manifest editors, steps 14..16, 19, 21 and 40, rewrite their lines in place; `--check` compares an installed manifest). The decomp's level-part EMDLs (`scene_snow/00_zone_main.emdl` .. `05_movables.emdl`, an `export_level.py --level` pass whose file list was never recorded) are no longer built | `scene.txt` | R (`scene.txt`: em_scene reads `collision`, `background`, `weather`, `area11effect`, the `pickup` lines and the `grate` line's presence; a manifest of those 16 lines alone gave the same level-smoke tick log and random trace, 2026-12-07); X (the level parts: AREA11 loads no scene EMDL since the static-world step, 2026-09-28; the level is drawn from its original packets, step 58) | em_scene manifest |
| 11 | `cd ../extermination-decomp && .venv/bin/python tools/export_level.py --gs-materials ../extermination-recomp/assets/scene_snow` (LEVEL_MATERIALS.md) | material words in the level EMDLs, `*.gsmat.json` reports | X (since the static-world step; the reports stay test inputs: test_level_material_reference; it needs the level parts of an older step 10, so it is not part of the disc-only recipe) | no live reader on the first level |
| 12 | (retired from the first level, 2026-12-07: the decomp's `export_props.py` modes) the three files of its output the first level opens, `props/area_item_0b.emdl`, `area_item_13.emdl` and `area_parachute.emdl`, are written byte-identically by step 15; the rest (`doors/`, `fx/`, `gibs/`, `enemy_*.emdl`, `tendril.emdl`, `props/area_truck.emdl`, `area_husk_*.emdl`, `enemy_crate.emdl`) is opened by nothing on the route through `a01_arrival` (open log, 2026-12-07); for the record: `cd ../extermination-decomp && .venv/bin/python tools/export_props.py --cone --p2s ../extermination-recomp/build/disc_textures/first_level_gs.bin --out ../extermination-recomp/assets/fx/light_cone.emdl` (DISC_TEXTURES.md 9.5) | `scene_snow/props/`, `doors/`, `fx/`, `gibs/`, `enemy_*.emdl`, `tendril.emdl` | X | no live reader on the first level |
| 13 | `cd ../extermination-decomp && python3 tools/export_collision.py extract/chunk15/f07_id52.bin extract/chunk15/f08_id4d.bin extract/chunk15/f09_id53.bin extract/chunk15/f10_id5b.bin extract/chunk15/f11_id4a.bin extract/chunk15/f12_id44.bin -o ../extermination-recomp/assets/scene_snow/snow.emcl --at 218.592,201.789 --node-class` (optional check: `--verify-ram build/s87/route/06_hill_slide/eeMemory.bin`; COLL_PROBES.md 3; step 13b folded in: since census L07 the file must carry the node class and the rank section, flags 7; since census L09 `--node-class` also writes the grid axis section, node +0x34..+0x3F, flags 0xF) | `scene_snow/snow.emcl` | R | em_collision; the collision world's grid walkers (a flags-1 file faults at 0x001AFCA0); the ladder actions 0015D4C0 / 00177030 (a file without the axis section faults at the first ladder Use, route 10) |
| 14 | `python3 tools/export_opening_scenery.py` (rewrites the canopy line in place; step 10 writes the same line) | `scene.txt` (canopy line) | R (via scene.txt) | em_scene |
| 15 | `python3 tools/export_area11_props.py` (texels from the rebuilt GS memory; `--gs FILE` for another freeze) | switch/elevator/indicator models; since 2026-12-07 also `props/area_item_0b.emdl`, `area_item_13.emdl`, `area_parachute.emdl` (the per-area models 0x0B, 0x13, 0x11 of 0015AFA0, 00827630, 00823E80; formerly step 12); `scene.txt` (in place) | R/L (see 12) | manifest props (the `prop_indicator` lines and their models are not read since the units step: the indicator children draw their original 001CABA0 units) |
| 16 | `python3 tools/export_pickup_lights.py` (texels as step 15) | pickup bodies and lights, `scene.txt` | L/B | the pickup bodies (the `pickup_light` lines and the light model are not read since the units step: the children draw their original 001CABA0 units) |
| 17 | `python3 tools/export_area11_panel_collision.py` | `props/panel_cell18.emcb` | R | the panel's collision cell 18 |
| 18 | `python3 tools/export_door_original.py` (texels from the rebuilt GS memory, the door's .data from the ELF; the playable capture, when present, is checked), then `python3 tools/export_door_program.py` | `door_original/` | R (census L18: without them the fence door's node faults) | em_area11_door (the resources, the model drawn, the ELF program 0x24DE40 the AREA11 script host runs) |
| 19 | `../extermination-decomp/.venv/bin/python tools/export_area11_effect.py` (optional checks: `--ee <an AREA11 EE capture> --vu <its VU1 dump>`) | `area11_effect.emef`, `scene.txt` | R | the 008235F0 flame (its placement and descriptor; since chain C8b FLAMESNOW its texture is a page texture, step 52, and no `.emtx` is written or read) |
| 20 | (retired in the lighting step, 2026-10-02, audit 1b item 4: `tools/export_point_lights.py`) | `point_lights.emlp`, the manifest's `pointlights` line | X | nothing reads them: the area entry's 001D7BB0 registers the room lists at run time from step 50's `effect_tables.emet` (AREA11_POINT_LIGHT.md) |
| 21 | `python3 tools/export_snow.py` (the weather bits from 001B0250's room record D_0024D650[11][0] + 0x1C; optional check: `--reference-ee <an AREA11 EE capture>`) | `snow.emsn`, `scene.txt` | L | the weather node 001C1EA0 (em_snow_runtime; since chain C8b FLAMESNOW its texture is a page texture, step 52, and no `.emtx` is written or read) |
| 22 | `python3 tools/export_streams.py [--iso /path/to/owned.iso]` (IOP_STREAM.md "Stream exporter") | `streams/streams.emst`, `streams.json` | R (since WP-8b: the boot stops without it, fail-stop) | em_stream_live: the stream lanes' clip rows and the IOP backend's disc sectors (music cues 13, 25, 29, 54, 63, 0x18, 0x1B; voice cues 143..151 and, since chain step BRANCHES (2026-10-03), cue 1, line 0x13 of Roger's talk after the encounter: re-export, or the talk's voice read faults at 00112610; since the AREA01 crash sweep merge (2026-10-07) also AREA01's cues (its D_0026EC60 rows, the spawn selections 13 / 22, the overlay script's cue 20 and every voice of the message table D_00264DD0[2]: 23,725 sectors in all, the 12,008 earlier ones unchanged): re-export, or AREA01's control-room talk and music reads fault; `make test-area01-stream-export` checks the export against the disc and the 16 AREA01 captures; since 2026-10-19 also AREA00's cues (its D_0026EC60 rows, music 45 / 47, and every voice of the message table D_00264DD0[1]: 25,603 sectors in all, every earlier one unchanged): re-export, or the AREA00 arrival's first voice read faults at 00112610). (The former step 22, `export_area11_flow.py`, fed the legacy director stand-in, deleted with it in WP-8b.) |
| 23 | `python3 tools/export_area11_opening.py` | `opening.emsc` | R | the opening controller 00823E80's script 0x828FC0 and op14's placement list on the AREA11 script host (OPENING_ORIGINAL.md) |
| 24 | `python3 tools/export_opening_camera.py --source ../extermination-decomp/extract/chunk15/f12_id44.bin --bank-offset 0xD0800 --out assets/scene_snow/opening_camera.emcc` | `opening_camera.emcc` | R | the opening's camera track (bank 0x98's clip 0): em_opening_runtime loads it for the original timeline 0022EEF0 (CAMERA_LIVE.md section 5) |
| 25 | `python3 tools/export_opening_media.py --decomp-root ../extermination-decomp --iso /path/to/owned.iso --out assets/scene_snow` | `opening.emfx` (and `opening_media.json`) | R (`opening.emfx`); the two streams play from step 22 since WP-8b, and their WAVs, never read since, are no longer written (2026-12-10, PERFORMANCE.md P38) | `opening.emfx` holds the words of D_0026AE00, the table 0022EC30 binds to the opening timeline's +0x80 cursor (em_opening_runtime; the former em_opening_media fade track is gone) |
| 26 | (retired in chain C8b OPENING: the decomp's `export_opening_actors.py`) | `opening/player.emdl`, `roger.emdl`, `equipment_6b.emdl` | X | nothing reads them: the opening's actors are records drawing their original units (OPENING_ORIGINAL.md) |
| 27 | (retired in chain C8b OPENING: the decomp's `export_opening_faces.py`) | `opening/*_face.emdl/.emfm` | X | nothing reads them: the faces are 001CB3C0's face units |
| 28 | `python3 tools/export_area11_roster.py` | `roster.emro` | R | 001B6990 (the state-0 roster spawn) |
| 29 | `python3 tools/export_spawn_table.py` | `spawn/spawn_table.emsp` | R | 001B07C0 |
| 30 | `python3 tools/export_interaction_scan.py [--iso /path/to/owned.iso]` (the owners' records from the first world frame the original code builds from the disc, `tools/export_disc_state.py`, DISC_TEXTURES.md 9.4; about 6 s; also written by step 4; `--ee FILE` builds the same bytes from a capture's EE RAM, the former source) | `interaction.emis` | R | the AREA11 interaction host |
| 31 | `python3 tools/export_elevator.py` | `elevator.emsc` | R | the host (terminal 00827B10) |
| 32 | `python3 tools/export_panel.py`, `python3 tools/export_item_root.py`, `python3 tools/export_status_hub.py` (all from the disc: the page states' GS memory rebuilt with the BATTERY / ITEM root modules' uploads, the hub run over the ELF image plus the loads' resident regions; optional `--capture DIR` cross-checks against `build/startup-reference/panel`, `panel/root`, `status-hub`) | `panel/` | R | the host's panel, BATTERY/ITEM pages and hub |
| 33 | `python3 tools/export_sdk_math_tables.py` | `sdk_math_tables.emsm`, `sdk_soft_float.emsf` | R | the status background's SDK sine (0011E2A8); the collision world's SDK context (0011E748, D_0026C5D0; the soft-float workers' D_0024295C and errno word from `sdk_soft_float.emsf`, whose absence faults the AREA11 build at 0x001AFCA0) |
| 34 | written by step 4, or `python3 tools/export_status_models.py` alone (texels from the rebuilt GS memory; optional `--capture` against the status-hub capture) | `status_models/` | R | the status hub models |
| 35 | `python3 tools/export_pickup_programs.py` | `scene_snow/pickup_*.emsc` | R | the pickup owners 0015AFA0 / 00219550 |
| 36 | `python3 tools/export_area11_sfx.py` (since chain step AUDIO a check only: the registry's 0x3EF / 0x3EE against the panel cue resolved from the container; it writes nothing, and any `sfx/area11/panel_sfx.*` left from earlier exports is not read) | none | — | the check of step 37's panel entries (AREA11_PANEL_SFX.md) |
| 37 | `python3 tools/export_sfx_registry.py` | `sfx/sfx_registry.emsr` (since chain C11 EXIT with the level exit's AREA01 scope (1, 0): the ambient loop 0x44E, bound from the arrival captures: re-export) | L | em_sfx |
| 38 | `python3 tools/export_area11_scripts.py` | `area11_scripts/` (re-run after chain step A11FIX: `director_quads.emsc` now holds four quads, 0x82ABE0..0x82ACE0, and the loader refuses the three-quad file) | R (since census L23: the truck trigger's script start faults without it) | the AREA11 script host (em_area11_script_host: the truck preview 0x8292C0, Roger's scripts, since WP-8b the director's scripts 0x8294C0 / 0x829A40 / 0x829CC0 and quads, and since A11FIX the record-13 manager 008257A0's 0x829E80 and its quad 0x82ACA0) |
| 39 | `python3 tools/export_roger_resources.py`, `export_roger_encounter_actor.py`, `export_roger_cinematic.py`, `export_roger_media.py --iso /path/to/owned.iso` (from the disc; the texels of `roger.emdl` from the rebuilt GS memory; the RAM checks run only when captures are present) | `scene_snow/roger/` | R (since census L22: `trigger.empg`, `programs.emsc`, `encounter_camera.emcc`, `camera_projection.emcp`; `roger.emdl` is not read since chain C8b's FACE step (Roger draws his original unit from step 47's export); `encounter.wav` and `encounter_resume.wav` were not read since WP-8b (cue 29 plays on the stream lanes, step 22) and are no longer written (2026-12-10, PERFORMANCE.md P38); the decoded `*.empc` banks are read only by tests) | em_area11_roger (trigger quad), em_area11_script_host (Roger's programs, the bank 0x96 camera track) |
| 40 | `python3 tools/export_disc_textures.py --only background [--iso /path/to/owned.iso]` (BACKGROUND.md: the decomp's `export_level.export_background` over the disc's first world frame, DISC_TEXTURES.md 9.4; also written by step 4; the manifest line is added only when missing; the decomp's `export_level.py --background ... --capture-ee FILE` builds the same bytes from a capture) | `background.embg`, manifest line | R (since the render + UI step: the AREA11 manifest load quits without it) | em_background_gs: the level background every world frame draws first (em_scene.c, em_render_frame.c) |
| 41 | `cd ../extermination-decomp && python3 tools/export_shadow_receivers.py --out ../extermination-recomp/assets/scene_snow/shadow_receivers.emsr` (SHADOW_ORIGINAL.md) | `shadow_receivers.emsr` | R (since census L29: the AREA11 area build faults without it) | em_shadow_live: 001DA6A0's static-object grid, the receiver objects and the box models |
| 42 | `cd ../extermination-decomp && python3 tools/export_shadow_proxy.py --player-emdl ../extermination-recomp/assets/player.emdl --out ../extermination-recomp/assets/player_shadow.emdl` (SHADOW_ORIGINAL.md) | `player_shadow.emdl` | R (since census L29: the AREA11 area build faults without it) | em_shadow_live: the silhouette's proxy mesh D_0028A490[0x28] |
| 43 | `python3 tools/test_actor_collision_reference.py --export` (ACTOR_COLLISION.md 3; a stand-in until a dedicated exporter exists) | `scene_snow/area11_cells.bin` | R (since census L07; a missing file faults at 0x001AFCA0) | the collision world's cell directory (em_actor_cells_load) |
| 44 | `python3 tools/export_world_models.py` (OWNER_DRAW.md 4) | `scene_snow/world_models.emwm`, `world_models.json` | R (since census L25: the crates' and drums' first tick faults without it) | 001B0EA0's model bank *D_0028A59C (em_area11_boxes); the owner units' model blocks (em_owner_draw_live) |
| 45 | `python3 tools/export_box_tables.py` (CRATES_DRUMS_ORIGINAL.md "Binding") | `scene_snow/box_tables.emrg` | R (since census L25) | D_002468B0 / D_00246A00 / D_00246A10 (em_area11_boxes) |
| 46 | `python3 tools/export_pad_tables.py` (TRUCK_ORIGINAL.md "Binding") | `pad_rumble.emrg` | R (since census L23: the truck's arm rumble faults without it) | D_0024D6F0, 001B1E20's rumble records (em_pad_actuator) |
| 47 | `python3 tools/export_roger_banks.py` (ROGER_ACTOR_ORIGINAL.md section 4; after step 39's decomp extract; the table D_0028A490[0 .. 0xAF) rebuilt from the disc, EMRS version 2 since 2026-09-28: re-export, a version-1 file is refused) | `scene_snow/roger/resources.emrs` | R (since census L22: Roger's lifecycle 0 faults without it) | D_0028A490's table, the clip banks 0x96 / 0x4A, model 0x47 and the models of D_0028A56C the live owners bind (0x6B, Roger's; 0x2F..0x3D, 0x40, 0x6A..0x6D, the ids 0018A8D0 binds; since the status UI step 2026-09-26 the span runs to 0x7A: the indicator children's 0x73..0x75 and 0x7A, em_indicator_bind_live; since chain C8b's FACE step also Dennis's face resource D_0028A490[0x18] from extract/chunk03/f16_id18.bin, 001CB3C0's face on the player: re-run it; since chain step AIMLIVE (2026-10-02) also the common library's spans 0x07..0x0F and 0x19, the muzzle node's models and clips and the shell casing's model, flagged as library spans (region word +0xC = 1: they are not the pose hosts' regions; the first fired round faults on an older export: re-run it; since the lighting step (2026-10-02) also the library's model 0x16 as the disc holds it, a writable region (word +0x8 = 1) that the New Game's 001D19D0 -> 001D9070 rewrites: the New Game faults on an older export, re-run it; since chain step BRANCHES (2026-10-03) also the library spans 0x1C, 0x1E and 0x22, a model-6 box's debris pieces and husk (flagged library spans; 13 regions): a box broken by the knife faults on an older export, re-run it; since the level-2 merge (2026-10-04) also the library models 0x4D and 0x58 that AREA01 pickups reach and the retained door-animation bank chunk27/f02_id39.bin at 00D191C0 (16 regions; `--verify-area01` checks the AREA01 captures): re-run it, or the AREA01 probe faults at its pickups and shaft door) at their EE addresses (em_area11_roger: Roger's and his equipment's models and face resource 0x88 for their 001CAA00 / 001CB3C0 units; em_equipment_live; em_owner_draw_live's attachment regions; bank 0x96 also mapped into the player record's pose host) |
| 48 | `python3 tools/export_camera_tables.py` (CAMERA_LIVE.md section 3) | `camera_tables.emrg`, `camera_eye_rows.emrg` (the room seat's mode-1 eye rows D_0024A8D0; read from AREA01's control room on, LEVEL2_BINDING.md step CAMERA) | R (since census L13..L16: without it the live camera does not bind and the area build faults at 0x0018B9C0) | D_0024A4B0 / D_0024A5F0: 001B1EA0's quads for 00190F20 and 00194D10 (em_camera_live) |
| 49 | `python3 tools/export_render_context.py` (RENDER_CONTEXT.md section 8) | `render_context.emrc` | R (since the render context step: the game does not start without it, fail-stop; re-export after 2026-09-27: the load veil step added the D_0026E880 block, and an older file is refused) | em_render_context_live (the .data the render context's routines read: D_00275670.., the room table D_00251C50, the skin record templates D_002514D0.., D_00250F30, D_00253170, D_0026E510, D_0026E850, D_0026E880, D_00241010) |
| 50 | `python3 tools/export_area00_runtime_tables.py` (the file's one writer since 2026-11-18; its windows are `tools/export_effect_tables.py`'s base blocks plus every later owner's, and the two subset exporters refuse to write over it; EFFECT_MANAGER.md section 8.1) | `effect_tables.emet` | R (since the effects step: without it the effect and equipment binders do not attach and the area build faults; re-export after 2026-11-01 with `tools/export_area00_runtime_tables.py`, the export that holds these blocks and the areas' windows: the draw methods' program packets joined it, and a page with such a unit faults without them; re-export after 2026-09-26: the D_0025DAE0 window was added and an older file fails the shadow's bind; again since WP-13: the two VU1 program packets 0x00231770 and D_00233290 were added, without which the first chain page faults; again since chain C8b FLAMESNOW: the snow program packet D_00233800 was added, and an export without the three program packets is refused at load; since chain step AIMCAM's fix round the impact handlers' source blocks D_00255620 and D_002560D0..D_002561EF are in it, without which a fired round's effect faults; since chain step AIMLIVE also D_0026EA80..D_0026EAE3, the muzzle node's line colours and indices; since its fix round (2026-10-02) the streak program's packet 0x00230800 (0xF70 bytes, the impact effect 0x80000060's VU1 program), the kind-2 program's packet 0x00232540 (0xD50 bytes, the cable's hit effect node 0021AAC0), D_002561F0 (001EBBB0's source, the ring decal's effect) and D_00255590 (001EAB50's source, the cable hit's effect): re-export; em_effects_live refuses an export without the five program packets, and a shot on concrete and the knife on the cable fault without the sources; since the units step (2026-10-02) the level background's grid packet 0x0023C990 (0x2B0 bytes: its VIF codes and the grid program), without which the background walk faults at the channel-3 list's CALL: re-export; since chain step DAMAGE (2026-10-02) the block 0x267310..0x268B3F, the burn node 0022BBC0's timeline tables and source blocks (DAMAGE.md section 3): re-export, or the aim / fire runtime's effects attach refuses and the area build faults; since chain step BRANCHES (2026-10-03) the source blocks D_002563A0..D_002564BF (the box break's 001EBD20) and D_002556B0..D_002557CF (the skid's 001EAD70): re-export, or a box's break and a landing's skid fault; since the level-2 merge (2026-10-04) the AREA01 dynamic VU programs' windows 0x237450 / 0x237720 and six interaction descriptors (LEVEL2_RENDER.md "AREA01 dynamic VU programs"): re-export; since step DRAWN (merged 2026-10-07) the kind-6 program's packet D_0023D930 (0xF70 bytes, 001CFBE0 kind 6, AREA01's near-fire layer), without which a01_00 faults at f405: re-export; since chain step GSFRAME (merged 2026-10-08) D_002531D0 (0x40 bytes, the drop shadow's alpha-clear strip rows), without which the Original profile's GS frame faults at the shadow's first pass: re-export; since the AREA01 crash sweep merge (2026-10-07) run `python3 tools/export_area01_water_effects.py` after this exporter: it rewrites `effect_tables.emet` with these windows plus 0x00255E90 and 0x00256EE0 (0x120 each: the descriptors of the water bullet impact 001EB7F0 and the impact marker 001ECB00) and 0x00257360 (0x1B0: the bug hit 001ED7A0's three descriptors), comparing their immutable bytes with the 16 AREA01 captures; without them a shot into AREA01's water, an impact marker or a bug hit faults (LEVEL2_CRASHES.md "Water and effect binding")) | the effect originals' ELF windows (the entity tables 0x257C90.., D_00255430, the manager's and handlers' tables and sources, D_0024A220.., D_00248B98 / D_00248C78; em_effects_live, em_equipment_live) and D_0025DAE0 / D_0025DAF0 (the 0015BF90 decal's colour and facing, em_shadow_live); the sprite program's and the lane program's DMA packets (em_chain_page_live); the grid packet (em_background_live); the burn node 0022BBC0's tables and sources (em_bone_burst); the shadow's alpha-clear strip (the Original profile's GS frame) |
| 51 | written by step 4, or `python3 tools/export_object_textures.py` alone (OWNER_DRAW.md 7.3; texels from the rebuilt GS memory; optional `--route-captures` cross-check; re-run since the owners step) | `scene_snow/object_textures.emot`, `object_textures.json` | R (since the object-unit step: the first drawn owner unit faults without it) | the 465 TEX0 textures of the bank's, the player's, the equipment models', the items' model 0x72's, Roger's model 0x47's and his equipment 0x6B's blocks, of the face resources 0x88 (Roger) and 0x18 (Dennis) and, since the static-world step, the 119 MODULATE textures of the static-object bank's blocks (em_owner_draw_live -> em_gfx_object_texture; re-run since chain C8b's FACE step: Roger's first drawn unit faults on an older export; re-run since the static-world step (2026-09-28): the level's first drawn triangle faults on an older export; since chain step AIMLIVE (2026-10-02) also the library models 0x07, 0x08, 0x0B, 0x0D..0x0F and 0x19 (the muzzle node, the shell casing): 469 textures, re-run it; since chain step BRANCHES (2026-10-03) also 0x1C, 0x1E and 0x22 (a box's debris and husk): 470 textures, re-run it) |
| 52 | written by step 4, or `python3 tools/export_page_textures.py` alone (CHAIN_PAGE.md section 7; the TEX0 set from the ELF, the overlay and three code constants, texels from the rebuilt GS memory; optional `--route-captures` cross-check; replaces `export_shadow_decal_texture.py` and `shadow_decal.emdt` since WP-13) | `scene_snow/page_textures.emot`, `page_textures.json` | R (since WP-13: the first chain page that draws a texture faults without it) | the chain page's textures: every TEX0 a captured page draws, the TEX0 rows of 001CFBE0's source blocks D_00253670 and D_002565E0.., the weather descriptor D_00255170's (since chain C8b FLAMESNOW: the snow; re-run this step or tools/export_disc_textures.py), the 0015BF90 decal's (seven, resident and identical in every route capture) and, since chain step AIMCAM, the laser dot's 0x20045BA5154222DC (001854E0 / 00185760; resident and identical in the route captures, drawn by no captured page; re-run this step) and, since chain step AIMLIVE, the TEX0 rows of the impact effects' source blocks D_002560D0 / D_00256160 (001EBA20) and D_00255620 (001EACF0) (nine); since its fix round (2026-10-02) also the TEX0 rows of D_002561F0 (001EBBB0) and D_00255590 (001EAB50) and the code's own words 001F0460's three ring-decal tags, 00187780's two flare words, 001EAB50's sprite word and 0021A500's strand strip word (sixteen; re-run this step: a shot on concrete, the lamp and the knife on the cable fault on an unregistered TEX0 without them; em_chain_page_live -> em_gfx_gs_texture); since chain step DAMAGE (2026-10-02) the TEX0 rows of the burn node's burst blocks 0x268480 / 0x268510 (seventeen; re-run this step: the flame's contact faults without them) |
| 53 | `python3 tools/export_player_model.py` (OWNER_DRAW.md section 10; after step 44's decomp extract; the address is checked against D_0028A490[0x3B] rebuilt from the disc) | `scene_snow/player_model.emom`, `player_model.json` | R (since the player step: the spawn's 0015C1F0 faults without it) | the player's model, resource 0x3B at 0x00D1C1C0 (em_player_draw_live: 0015C1F0's 001C6150 and 0015C160's +0x4C unit) |
| 54 | `python3 tools/export_status_pages.py [--iso /path/to/owned.iso]` (STATUS_PAGES.md section 7; the disc model of DISC_TEXTURES.md and the user's ELF) | `status_pages/status_pages.emsp`, `status_pages_source.json` | R (the level smoke's status_pages run fails without it; the main route does not open a page: without it the status pages MAP / SPR4 / DATABASE / EQUIPMENT / EVENT / HEALING stay unbound and fault when opened, as before chain C8b; reported at the host's load) | em_status_pages_live: the pages' .data windows, the record container and the GS memory the page textures decode from (em_gs_texture); version 2 (chain C8b's MAP step: re-export) adds module 0x1E's relocated slot word D_0028A570, the MAP bank's address (a version-1 file loads, and MAP then faults when a node binds a map model) |
| 55 | `python3 tools/export_status_map.py [--iso /path/to/owned.iso]` (STATUS_PAGES.md section 7, "MAP"; the disc model of DISC_TEXTURES.md) | `status_map/map_XX.emdl` (22), `status_map/map_models.emmp` | R for the MAP page with a map owned (the map take 0x08 opens it; without the export the node that binds map 8's model faults at 001C6120, reported at the host's load); MAP with no map owned does not read it | em_status_models' MAP bank D_0028A570 (module 0x1E slot 0x38): the 22 map models with their texels (module 0x1E's upload applied to the first level's GS memory), directory offsets, node counts, radii and skeleton records |
| 56 | `python3 tools/export_module_loader.py [--iso /path/to/owned.iso] [--elf ../extermination-decomp/config/SCUS_971.12]` (MODULE_LOADER.md section 4; the disc image and the pinned ELF) | `module_loader/modules.emml` (EMML version 2 since chain step H7; since chain step PAGELOADS it holds the page modules too: re-export), `modules.json` | R (since chain C8b LOADER: the game does not start without it, fail-stop) | em_module_loader: the disc sectors the screen-module loader reads (module 0x21's header and chunk; since chain step H7 module 3 and AREA11's overlay, header, sound bank, A entry and resident region; since chain step PAGELOADS every status page module's header, chunk and payload, 0x1E..0x24 and 0x2C..0x31; since chain C11 EXIT AREA01 sub 0's overlay, header, resident region and room 0's nested block (bank, A entry, resident region): re-export; since chain step DAMAGE the game-over screen module 0x27's header and chunk (re-export: a death faults at 001FF080(0, 0x27) without it); since the level-2 check (2026-10-08) AREA00 sub 0's overlay, header, resident region and room 0's nested block, the second level's exit load (re-export: without them that load faults at 00112440); 31.3 MB), the INDEX.IDX / DATA.DAT descriptors, the loader's cursor seeds (MODULE_LOADER.md 1.8) and the ELF's D_0028A3C0 / D_00275304 / D_00264890 |
| 57 | `cd ../extermination-decomp && python3 tools/export_shadow_proxy.py --kind 0x29 --player-emdl ../extermination-recomp/assets/player.emdl --out ../extermination-recomp/assets/roger_shadow.emdl` (optional check: `--verify-ram build/s87/route/14_roger_encounter/eeMemory.bin`; SHADOW_ORIGINAL.md "Roger"; after step 42) | `roger_shadow.emdl` | R (since chain C8b's FACE step: the AREA11 area build faults without it) | em_shadow_live: Roger's silhouette proxy D_0028A490[0x29] (001BA580's 001DA6A0, kind 0x29) |
| 58 | `python3 tools/export_static_world.py` (STATIC_WORLD.md section 3; after step 44's decomp extract, with the pinned ELF) | `scene_snow/static_world.emsw` | R (since the static-world step, 2026-09-28: the AREA11 area bind faults without it, fail-stop) | em_render_context_live: the static-object bank *D_0028A5A0 (0x01516F40, 0x2D6FE0 bytes, read only) and 001E1E60's .data D_00253560..EF (001C1D00's tree, 001D52E0) |
| 59 | `python3 tools/export_aim_fire_tables.py [--elf ../extermination-decomp/config/SCUS_971.12]` (AIM_FIRE.md section 2; the pinned ELF, SHA-256 checked) | `aim_fire_tables.emaf` (EMAF v4; re-run after chain step AIMCAM: the loader refuses v3) | T (read only behind the aim/fire diagnostic gate; without it the gated workers fault at their first table read) | em_aim_fire_tables: the player weapon's clip / sound / tint rows D_00248680..D_00248CFF, the reticle templates D_002533D0..D_0025348F, the beam reference D_00253720..D_0025373F, the cable state templates D_00266930..D_00266ADF and the R2 aim camera's eye offset D_002754E8..D_002754F3 (00198440; em_camera_live through its `memory` view) |
| 60 | `python3 tools/export_collision_contact.py [--elf ../extermination-decomp/config/SCUS_971.12]` (AREA11_EFFECT.md "Binding"; the pinned ELF, SHA-256 checked) | `collision_contact.emrg` (EMRG v1, D_00275490: 8 bytes); since chain step DAMAGE also `collision_knockback.emrg` (EMRG v1, D_0024A740: 0x440 bytes) | R (since chain step A11FIX: the collision world refuses to load without the first; since chain step DAMAGE without the second: re-export) | em_collision_world: the contact pass 001A8660's read of the player's +0x30 block (the flame's class-0xD contact) and its knock-back table (DAMAGE.md section 2) |
| 61 | `python3 tools/export_area_title.py [--elf ../extermination-decomp/config/SCUS_971.12]` (STATUS_UI_LEFTOVERS.md 2.6; the pinned ELF, SHA-256 checked; each block checked against the route captures' RAM when present) | `area_title.emat` (EMAT v1) | R (since the units step, 2026-10-02: the area-title node 001C5930 faults at its first call without it) | em_area_title: D_0024A850 (001B0BA0's counts), the title / band pointer tables D_002671C0 / D_0026726C, their strings and the style record D_00265520 |
| 62 | `python3 tools/export_movie.py --iso ../extermination-decomp/Extermination-rebuilt.iso --disc-path /MOVIE/E001.PSS --out assets/movies/e001.mov` (FIRST_LEVEL_EXIT.md section 7) | `movies/e001.mov` | R (since chain C11 EXIT: the departure movie's request fails without it) | em_frontend: the level exit's movie (op0F of Roger's departure 0x828A10, selector 1) |
| 63 | `python3 tools/export_script_walk_clips.py` (FIRST_LEVEL_EXIT.md section 7; the pinned ELF, SHA-256 checked) | `script_walk_clips.emwc` (EMWC v1: D_0024D8F0, nine halfwords) | R (since chain C11 EXIT: op01 kinds 3 / 5 / 8 fault without it) | em_area11_script_host: the scripted walk of Roger's departure 0x828A10 |
| 64 | `python3 tools/export_area01_level.py`, then `python3 tools/export_area01_tables.py` (AREA01_ASSETS.md "Tools"; after the decomp's extract) | `area01/` (`scene.txt`, `area01.emcl`, `area01_cells.bin`, `roster.emro` and the rest of AREA01_ASSETS.md's table) | R (since chain C11 EXIT: the level exit's arrival reads the scene, the collision, the cell directory and the roster) | em_scene_bindings: the AREA01 arrival's area read and 0x1AE040 state-0 rebuild (FIRST_LEVEL_EXIT.md section 7) |
| 65 | `python3 tools/export_game_over.py [--extract ../extermination-decomp/extract] [--capture ../extermination-decomp/build/c10/damage/dmg_02_flame_death]` (DAMAGE.md section 5; the user's extract chunk 0x27 and the decomp's export_startup.py composer, read-only) | `startup/game_over.emui` (EMUI v1, 512 x 448), `game_over.json` | R (since chain step DAMAGE: em_render_001ABF90 faults on the game-over screen without it) | em_render_frame: the game-over screen 001AD4E0 draws through 001ABF90 (screen module 0x27's four sprites) |
| 66 | `python3 tools/export_area01_shadow_receivers.py` (LEVEL2_RENDER.md "AREA01 generic model drawing and shadows"; the pinned ELF, the AREA01 bank through the loader map) | `area01_shadow_receivers.emsr` (+ `.json` report) | R (since the level-2 merge 2026-10-04: the AREA01 arrival's area read selects its shadow receivers, and the rebuild faults without them) | em_shadow_live_select_area |
| 67 | `python3 tools/export_area01_world_textures.py [--iso /path/to/owned.iso]` (LEVEL2_RENDER.md "AREA01 world texture delivery") | `area01_world_textures.emot` (+ `.json` report) | T (bound at the AREA01 area read, loaded at the first AREA01 draw; no AREA01 frame draws yet) | em_world_textures_live |
| 68 | `python3 tools/export_area01_boot_scripts.py --out assets/area01_boot_scripts` (LEVEL2_SERVICES.md "AREA01 live script binding"; the pinned ELF; the default `--out` is a build directory) | `area01_boot_scripts/` (`panels.emsc`, `doors.emsc`, `pickup.emsc`, `take.emsc`, `timeline.emsp`, `manifest.json`) | T (read by the AREA01 live composition, bound at the arrival's rebuild; since the AREA01 crash sweep merge (2026-10-07) `timeline.emsp` also holds D_002754D8 (4 bytes, the duct row selector 00188610's table): re-export, or entering the duct faults; since 2026-10-29 `panels.emsc` runs on through the medical station's scripts D_00247E20..D_0024811F (the AREA02 bed 00159620): re-export, or the bed's Use faults) | em_area01_script_live, em_area01_timeline, em_player_closure_live (00188610) |
| 69 | `python3 tools/export_gs_memory.py [--iso /path/to/owned.iso]` (GS_EXACT.md section 9; the disc model of DISC_TEXTURES.md: the library module 0x1B the boot uploads) | `gs_library.emgm` (EMGM v1, 1,920 GS blocks) | R (since chain step GSFRAME, merged 2026-10-08: the game does not start without it, unless the GPU renderer is chosen with `EM_GPU_RENDERER=1`) | the Original profile's GS frame (em_gs_frame_live, src/gs/em_gs_world.c): the library's texels in the GS memory every world frame samples (the area's uploads arrive through the loader at run time) |
| 70 | `python3 tools/export_movie.py --iso ../extermination-decomp/Extermination-rebuilt.iso --disc-path /MOVIE/E006S1.PSS --out assets/movies/e006s1.mov` (LEVEL3_BINDING.md, "Current state") | `movies/e006s1.mov` | R for AREA00 (since 2026-10-20: the switch movie's request at a00_08 fails without it; not read by the first level) | em_frontend: AREA00's switch movie (the area script host's op 0x0F for the switch owner 00825920, selector 2) |
| 71 | `python3 tools/export_movie.py --iso ../extermination-decomp/Extermination-rebuilt.iso --disc-path /MOVIE/E007.PSS --out assets/movies/e007.mov` (LEVEL3_BINDING.md, "Current state") | `movies/e007.mov` | R for AREA00 (since 2026-10-28: the exit movie's request at a00_10 fails without it; not read by the first level) | em_frontend: AREA00's exit movie (the shaft door's script at a00_10, selector 3) |
| 72 | `python3 tools/export_movie.py --iso ../extermination-decomp/Extermination-rebuilt.iso --disc-path /MOVIE/E008S4.PSS --out assets/movies/e008s4.mov` (AREA01_REVISIT.md) | `movies/e008s4.mov` | R for the AREA01 revisit (the event movie's request at a01r_01 fails without it; not read by the first level) | em_frontend: the revisit's event movie (script 0x82AD10, selector 4) |
| 73 | `python3 tools/export_movie.py --iso ../extermination-decomp/Extermination-rebuilt.iso --disc-path /MOVIE/E010.PSS --out assets/movies/e010.mov` (LEVEL3_BINDING.md, "Current state") | `movies/e010.mov` | R for AREA02 (since 2026-10-29: the car movie's request at switch [31], a02_01, fails without it; not read by the first level) | em_frontend: AREA02's car movie (switch [31]'s script 0x826780, selector 5) |
| 74 | `python3 tools/export_area04_level.py`, `export_area04_tables.py`, `export_area04_sfx.py` (AREA04_ASSETS.md), then `export_area04_world_textures.py`, `export_area04_shadow_receivers.py` and, after `export_area02_library.py`, `export_area04_library.py` (LEVEL3_BINDING.md "2026-10-30, lane B1"); re-run steps 22 (music cue 0xF), 37 (the sfx scope (4, 0)) and 56 (AREA04 sub 0's area files) | `area04/` (sub 0), `area04_sub0_world_textures.emot`, `area04_sub0_shadow_receivers.emsr` (+ `.json`), the library model 0x41 in `scene_snow/roger/resources.emrs` | R for AREA04 (since 2026-10-30: AREA02's door [25], a02_05; without them the AREA04 load or its first frames fail-stop) | the AREA04 arrival in the shared composition |
| 75 | `cd ../extermination-decomp && python3 tools/export_shadow_proxy.py --kind 0x2A --player-emdl ../extermination-recomp/assets/player.emdl --out ../extermination-recomp/assets/npc2a_shadow.emdl` (optional check: `--verify-ram build/fork_refs/s87/route_a02/a02_05_progression_exit/eeMemory.bin`) | `npc2a_shadow.emdl` | R for AREA04 (the NPC [2]'s silhouette D_0028A490[0x2A], loaded at its first draw) | em_shadow_live |
| 76 | `python3 tools/export_coat_face.py`, `python3 tools/export_cable_scene.py`, `python3 tools/export_area00_library.py`, `python3 tools/export_area02_library.py`, `python3 tools/export_area04_library.py`, `python3 tools/export_mid_library.py`, `python3 tools/export_boss_library.py`, `python3 tools/export_later_library.py`, in this order after step 47 (docs/DISC_ONLY.md "disc-libs") | each extends `scene_snow/roger/resources.emrs`; `cable_scene/` | R (the file the route reads is the last one's; open log 2026-12-07) | as step 47 |
| 77 | `python3 tools/export_boot_constants.py` (DISC_ONLY.md "disc-libs") | `boot_constants.embc` | read (open log 2026-12-07; class not measured) | em_boot_constants |
| 78 | `python3 tools/export_player_model_variants.py` (the fork-RAM reference check runs when the recordings are present) | `scene_snow/player_model_3d.emom` .. `_40.emom`, `player_model_variants.json` | read (open log 2026-12-07; class not measured) | em_player_draw_live (the model kinds 0x3D..0x40 beside 0x3B) |
| 79 | `python3 tools/export_status_coat.py` (texels from the disc's AREA13 GS memory with the costume-1 packet; the a13c capture, when present, is used and checked as before) | `status_models/menu_player_coat.emdl`, `.emsk` | read (open log 2026-12-07; class not measured) | em_status_models (D_0028A588 when D_00810C60 is 1) |

Not read by the first level (X): `ui.emui`, `ui_page*.emui`, `messages.emsg`,
`title.emui`, `gameover.emui` (decomp `export_ui.py` / `export_screen_modules.py`,
the legacy HUD and fixtures), `assets/scene`, `scene_office0`,
`scene_drawbridge` (the EM_SKIP_STARTUP fixtures), `scene_snow/snow_bgm.wav`
(the manifest `bgm` line is ignored), `assets/opening/` (an older default
`--out` of step 25) and the exporters' JSON reports.

Honest limits of this list:
- The one-pass rebuild is proven for the first level (2026-12-07, docs/DISC_ONLY.md
  "disc-scene"): `tools/asset_recipe_first_level.json` lists every step above that
  the route through `a01_arrival` needs, with exact arguments, in a working order.
  Run into an empty `assets/` beside a decomp with no `build/`, every file the
  route opens (150, an open log of the level smoke) was byte-identical to the
  installed one, `scene.txt` in its non-comment lines, except 10 files that
  still need a capture: `sfx/sfx_registry.emsr` (lane disc-sfx) and the AREA01
  arrival's nine (`area01/`, `area01_shadow_receivers.emsr`: lane
  disc-foundation's tools give them byte-identical; `area01_world_textures.emot`:
  its TEX0 set comes from the captured owners, open); with those 10 installed
  from the tree, `make test-level-smoke` and the
  route through `a01_arrival` passed with the same tick log as on the installed tree.
- On 2026-09-28 every step except 6, 8, 10, 11, 12, 30 and 40 was re-run
  from a copy of the tree whose `../extermination-decomp` held no `build/` (no
  captures), and every file the full level smoke opens was byte-identical to
  the installed one except `roger/resources.emrs` (EMRS v2, the table's
  0xAF words), `panel/status_hub.emhs` (the arc words 00208AD0 rewrites
  before reading) and `scene.txt` (the same lines in another order); the
  full smoke passed on that tree (DISC_TEXTURES.md 9.3). On 2026-10-02
  steps 4 (every part, 30 and 40 included), 6, 7, 8 and the `--cone` bake
  were run the same way (the extract also without its GS dump and live
  dumps): every output was byte-identical to the installed file, and the
  full smoke passed on them (DISC_TEXTURES.md 9.6).
- A latched scene fault stops the game task but, in the `newgame-level`
  smoke, does not end the process: a missing R asset of the interaction host
  or the roster makes that run hang instead of exit.

The message service (step F, WP-8; docs/MESSAGE_SERVICE.md) reads
`assets/message/message_data.emmd`: the ELF's message tables and the global
and AREA11 message banks from `extract/`. Without it the title runs, but New
Game faults at its first 001FC9B0 (the state-0 rebuild's message reset).

The startup exporter replays the GS uploads, including their on-disc palettes,
and composes the actual sprites. The movie exporter preserves MPEG-2 access
units, presentation timestamps, and every PCM sample; macOS plays the result
through its system media frameworks. The port adds no third-party runtime.

The first-level animation/camera bank is embedded in chunk15/f12_id44 at 0xD0800,
not at the start of the unrelated file named f06_id98. Its three directory
entries contain the camera, Dennis animation, and Roger animation. Runtime
resource slot 0x98 points at this bank. The camera has 646 source frames and 647
samples including lookahead, and advances 0.5 per ordinary tick.

- `assets/sdk_math_tables.emsm` is the boot ELF's SDK float-math window
  D_0026C170..D_0026C658. The status background 0020A7A0 draws its sine
  through the translated SDK sinf 0011E2A8 over it (docs/SDK_MATH_ORIGINAL.md;
  `make test-sdk-math-original test-sdk-math-original-reference`).
- `assets/sdk_soft_float.emsf` holds D_0024295C and the errno word it names
  (0x00242670, initial 0), from the same ELF. The collision world binds the
  soft-float workers of 0011E620 / 0011E748 over them (docs/SDK_SOFT_FLOAT.md
  section 4; `make test-sdk-soft-float test-sdk-soft-float-reference`).
- `assets/status_models/` holds the status hub's 3D models: the menu player,
  its two clips and the equipment letter models of D_0028A56C. Their
  textures come from the first level's GS memory rebuilt from the disc (the
  hub loads no page module; DISC_TEXTURES.md; `make test-status-models`).

## Behavior and verification

- The task table preserves the original trailing bytes when replacing a task.
- Fullscreen fades and letterbox fades are separate original state machines.
- During movies the ordinary task loop, fade updates, frame count and parity
  suspend. Movie input still runs. Every step is one vblank and the movie
  takes the vblanks its code waits for (em_movie_field.h; FIRST_LEVEL_EXIT.md
  section 7); the skip gate is the decoder's count (002036E0: D_002DF740 +8
  >= 11, pictures 0..11 shown with START held from the start).
  Resolved (2026-12-05): the field is the completed MPEG picture index. The
  decomp's C for the writers (`func_00109FD0` / `func_00109E68`) stores the
  global picture counter minus the decoder state's base into it, once per
  completed picture; it is not a queue depth (the decomp's `docs/STARTUP.md`
  and `docs/FINDINGS.md` "The START skip" now say the same; an old header
  comment in the decomp's `src/func_002036E0.c` still says "queue-depth").
- The fixture `loadgame` (`make test-title-load-game`, docs/SAVE_GAME.md
  section 6.4) presses Down at title menu tick 13 and CROSS at tick 15 (the
  boot title's LOAD GAME), then plays the card screen's slot 0 / Yes on the
  card `EM_TEST_MEMCARD_ROOT` names and waits for control in the loaded
  area.
- The New Game fixtures (`newgame`, `newgame-control`, `newgame-skip`,
  `newgame-level`) press CROSS at title menu tick 15 (2026-10-16; 14
  before). The New Game movie's iteration then has D_00810E80 = 1, as in the
  canonical fork run (decomp `build/fork_refs/probes_1016/newgame/d0`), so
  the field relation for the rest of the level is the reference
  recordings' (GS_EXACT.md 10.4 "The field clock"). A player's press decides
  it in real play; both outcomes are original. `EM_STARTUP_MENU_WAIT=N`
  (0..14, fixtures only) holds the title N more idle ticks before the
  CROSS; `tools/test_movie_field_live.py` uses N = 1 to enter the movie on
  0.
- Startup screen holds use the original post-decrement counter (301 draw ticks).
  Title navigation clamps, accepts START/CROSS, and respects the fade gate.
- Native scene asset lookup follows the active scene directory, including New
  Game and room transitions; it does not depend on the EM_SCENE symlink fixture.
- Collision queries distinguish camera, movement, and general segment filters.
  Their attribute predicates were checked against original ELF branch execution.
- The opening camera holds roll, respects negative-FOV cut markers, and rounds
  its finite arithmetic toward zero at each original operation. At one captured
  opening frame its six eye/target floats match original runtime bytes exactly.
  Cinematic mode 3 uses the authored eye without the gameplay forward push.
  Its native view matrix agrees with the captured original within 0.000031.
- The opening's actors are records (chain C8b OPENING, OPENING_ORIGINAL.md):
  the script 0x828FC0 runs on the AREA11 script host, its op14 spawns the
  two 001BB0E0 records (Roger's opening body on bank 0x98's clip 2 and the
  model-0x6B node on it), and the player plays bank 0x98's clip 1 on its own
  stage; their node matrices equal the opening capture's bit for bit.
  Missing required resources fail explicitly.
- Random arithmetic matches the original SDK leaf, including 32-bit stored
  state and 31-bit output. The call order is audited against the C7
  per-call capture (RAND_ORDER.md): from the area entry the port equals the
  original call for call up to the opening's actors' spawn, which the
  stream request's wait moves (the security gun's AE+1 draw and the faces
  of Roger's owner and the player are among the equal calls), and every
  frame's fixed-schedule callers equal the original's.
- The original head meshes carry seven morph channels. Blink/mouth state and
  vertex blending pass original instruction comparisons; exact pooled initial
  weights and separate head-light selection remain work.
- Subtitle text draws after the letterbox subtraction and before fullscreen
  fades. The aligned source134.5 GPU capture now shows the original “Look up.”
- The canopy uses the original placement record. Six pickup-light children use
  original model73, owner transforms, random color arithmetic and additive draw.

Tests are asset-free unless explicitly described as reference comparisons:

```sh
make test-input test-task test-fade test-startup test-movie-export test-startup-audio
make test-collision test-script test-area11-opening
make test-cinematic-camera test-cinematic-playback-reference
python3 tools/test_random_reference.py
python3 tools/test_continue_reset_reference.py
python3 tools/test_collision_reference.py --help
python3 tools/test_area_title_reference.py --help
```

Local runtime evidence lives in ignored build/startup_natural, startup_skip,
startup_newgame, opening_visual, opening_control, and reference_runtime.md.
A complete E900 playback and interactive menu succeeded. New Game tests skip
both E900 requests after two seconds, then run the entire in-engine opening.
The full GPU run completed the opening at gameplay frame 1304 and captured
normal gameplay at frame 1400. This is not a claim of complete visual fidelity.

The actual-input regression passed: held forward input produced zero movement
through 1,303 opening ticks. After correcting a 90-degree stick-heading error,
the original motor and final script camera now give 9.599989 units over30 input
ticks, versus9.599849 in the original. The horizontal endpoint differs by
0.000168. The heading helper passes2,360 original instruction cases and the
motor11,482 cases. Run release now plays original stop clip5 and restores idle;
other locomotion branches and pose blending remain under comparison. See
`FIRST_CONTROL.md` for the trace, original addresses and remaining limits.
Run from the port directory:

```sh
EM_STARTUP_TEST=newgame-control EM_CAPTURE=build/after_opening.bmp build/extermination
```

The frame/controller/media/actor integration passes AddressSanitizer and
UndefinedBehaviorSanitizer with real exported assets. Additional oracles execute
original ELF instructions for collision, script sequencing, and random state.
Host actor matrix differences from EE/VU arithmetic are measured up to 0.000092.
The native prefill handshake is faster than the original disc/IOP wait; align
camera/actor cursors when comparing screenshots, rather than scene frame alone.

### The title in the GS field

Since 2026-12-08 (FINISH_LINE.md section 78), the Original profile draws the title
menu through the GS model, as the original does:
- When 001AC480 sub 0 requests screen module 1 (001FF080(0, 1)), em_frontend sends
  the module's GS blocks to the model's memory: chunk01's PSMCT32 upload, blocks
  0x2A00..0x2FFF (em_title_gs_module). The logos' modules 0x28 and 0x29 are sent
  at their own requests too.
- Each tick that 001AC480 calls 001AC7F0 (sub 2, 3, 4), the frame's slot 1 takes
  001AC7F0's packets (em_title_gs_001AC7F0): 001ABF90's four background sprites,
  then the three menu sprites the cursor selects. After them come 001AC070's
  tail 001D2830(3, 1) and the fade's REF. Step V draws the list
  (em_status_gs_page's boot claim, em_sgp_title_claim).
- The blocks come from `assets/startup/screen_modules.emsb` (EMSB v1: per
  module, runs of 256-byte GS blocks). It is written by the decomp's
  `tools/export_startup.py` and by the native `startup_screens` step.
- Without the file, or with the GPU renderer, the composed picture
  `title_<cursor>.emui` is drawn by the overlay as before.

Comparison: `EM_GS_DUMP_AT=c<counter>` dumps title frames too (a frame tail in
em_frontend). The original's side is `tools/boot_card_capture.py titlegs` and
`titlemenu`.

`EM_TITLE_PAD=<frame>:<hex>[,...]` (with EM_GS_DUMP_AT only; a comparison aid,
never evidence of input timing) presses the EM_PAD_* buttons `<hex>` for two
frames from the first title GS frame + `<frame>`, as `titlemenu` presses the
fork's pad. The fork's pad is read two ticks after it is set, so the port's step
C reads the press at + `<frame>` + 2 and + 3. For example,
`EM_TITLE_PAD=150:40,200:40,250:40,300:10` repeats `titlemenu`'s presses.

## Developer switches

None is a launcher option (LAUNCHER_OPTIONS.md "Not launcher options").
All are read from the environment at launch.

### EM_NEW_GAME=1: straight to the AREA11 opening

Added 2026-09-30 (workflow chain C10's New Game switch step; the request
came from the workflow's contract): skip the startup frontend and land at
the start of the AREA11 opening with normal control afterwards. Its name
does not end in TEST, so the window stays (`EM_HEADLESS=1` still makes the
run headless). `src/game/em_new_game_switch.{h,c}`, `em_frontend_install_new_game`.

- **What does not run:** the frontend, `em_startup.c` (001AB7E0, 001AB9D0,
  001ABC60, 001ABE10, 001AC070 states 0..3, 001AC3B0, 001AC480): the warning,
  Sony and Deep Space screens, the attract E900 movie, the title menu and
  their sounds.
- **What runs:** the title's New Game handoff, 001AC070 state 4 with
  D_00275BE0 = 0, through the same `em_game_install_new` the frontend's
  `EM_STARTUP_NEW_GAME` event calls; then the whole New Game chain as on the
  title route (001AD1A0, 001AD230, 001AD360, 001AD250, 001ADF50 and the
  state-0 rebuild). The intro movie 001AD360 step 1 requests is played by
  the same movie service and skipped through the original skip test
  (002036E0: held & 0x800, at the decoder's completed-picture index 11):
  the switch holds START from the movie's first picture, so the skip is
  taken at the first picture the original accepts it (picture 11, about
  0.37 s; the title fixtures hold it from 2 s). The hold is one-shot: it
  ends when that first game-task movie closes, so any later 001AD360 step 1
  movie in the same run plays and skips by the player's pad alone. The
  shared audio device opens at the boot, as the frontend's boot resources
  open it. The boot's card check 0022A460 (translated, SAVE_GAME.md 6.9)
  runs too, its calls back to back on the host cards before the handoff,
  so the record D_00810040 and the GetDir table hold what the title route's
  boot left there.
- **What the frontend leaves that the game reads:** nothing that differs.
  The boot loads and banks: the port's frontend loads only its own screens
  and title sounds (the screen modules 0x28 / 0x29 / 1 and the resident
  banks 0x1B / 0x1C are not loaded by the port on either route; 001AD1A0's
  library packet comes from the disc export). The loader seeds, the stream
  boot and the sound driver run in `main` before either route. D_00275BE0
  is 0 from `em_game_install_new` on both. The settings are the launch
  switches (em_settings) on both; the title's Option page is not entered.
  The fade the title leaves (black) is cleared by 001ADF50's 001AED80
  before the opening on both routes. The title's 001AC3B0 state 0 sends
  001FBC50's two IOP commands 0x16 (effect-return volume 0x1999 on both
  cores) that the switch route does not send; both routes send the same
  pair again after the AREA11 sound-bank upload (command 0x20), so the
  driver state is equal and only the drained command ring's history
  differs (21 commands against 19 at the opening's first frame).
- **Proof:** `make test-new-game-switch` (tools/test_new_game_switch.py,
  about 9 s): five headless runs write a state image at the opening's
  first frame (`EM_NEW_GAME_STATE_TEST`): the title route
  (`EM_STARTUP_TEST=newgame`) with the title held 0..3 frames longer
  (`EM_STARTUP_MENU_WAIT=0..3`), and the switch. The image is every writable
  static section of the executable (every module's static state: the scene
  state with the D_00810700 block and the request bytes, the player record,
  the task table, the stream lanes and sound bank, the sfx driver, the
  render context, the fades), the module loader object and its modelled
  original bytes, the IOP and the field parity D_00810E80. The parity at
  the opening depends on the frame New Game is pressed, and every buffer
  it selects differs with it, so the switch is compared with the title run
  of its own parity (title+k), and the words that count the frames since
  the boot are taken from title+k against title+k+2 (the same route two
  frames later). A word may differ between title+k and the switch only as
  a pointer in both runs; host-only state (the frontend's own state, whose
  game-facing part, the movie service and the title sequencer's pending
  sounds, is compared and equal in all five runs; the sfx driver's host
  clock; the frame pacing's wall-clock deadline); the drained IOP command
  ring; the audio thread's mixer rings (the sfx's and, since 2026-10-16, the
  movie sound's) and the digest; or one of those
  frame-count words, which the test pins per symbol: em_frame's main-loop
  counter and vblank count (DWELL `_s_frame`: 2 words since 2026-10-16,
  1 before; the FIELD step's new vblank count em_frame_vblanks, which
  counts the vblanks since the boot like the main-loop counter, holds the
  movie sound's 800 / 801-frame field phase (host audio output) and the
  tick rows' vs; no game state is computed from it), the stream's field
  counter D_00810E90, a lane's field stamp and the chain page log's main-loop stamp (3), step V's kick count (1), the
  loader's drive clock (1) and the IOP clock with its SPU2 DMA stamp (4).
  A new symbol or more words fail the test, as does anything else, with
  its symbol. Measured 2026-10-01: nothing else differs, and the module
  loader's modelled bytes are equal. Negative controls: a switch that does
  not open the audio device (or, 2026-09-30, sets D_00275BDC) fails. The
  refusals are checked too. EM_TEST_FULL=1 adds newgame-control on both
  routes: the same PASS line (locked_ticks 1301, displacement 9.599849,
  census 49).
- **Refusals** (exit 1 before any window): a value other than 0 / 1; with
  `EM_SKIP_STARTUP=1`; with an `EM_STARTUP_TEST` fixture that tests the
  frontend itself. The New Game fixtures (`newgame`, `newgame-control`,
  `newgame-skip`, `newgame-level`) combine with it (only their title part
  does not run): `EM_NEW_GAME=1 EM_STARTUP_TEST=newgame-control` passes with
  the title route's numbers.
- **Not equal by design:** the main-loop counter at the opening is smaller
  than any title route gives (the port reads it only as a same-frame
  stamp), with the other frame-count words above; and the field parity is
  whichever the switch reaches (both values occur on the title, depending
  on the frame the player presses New Game).

```sh
EM_NEW_GAME=1 build/extermination
```

### EM_START_AT=<name>: start at an area through LOAD GAME

Added 2026-10-21 (side lane save2, round 6; the user's decision of
2026-10-19, "Like LOAD GAME"): start a run at a start point by loading its
start-point save through the original's own load path. Off by default
(unset or empty). Its name does not end in TEST, so the window stays
(`EM_HEADLESS=1` still makes the run headless). `src/game/em_start_at.{h,c}`,
`em_frontend_install`.

| Name | Where the player starts | The card |
|---|---|---|
| `area01` | AREA01, the arrival from AREA11 (41.0, 0.0, -565.6) | `build/start_saves/area01` |
| `area00` | AREA00, the arrival from AREA01 | `build/start_saves/area00` |
| `area01-revisit` | AREA01 again, the arrival from AREA00 | `build/start_saves/area01-revisit` |
| `area02` | AREA02 sub 1, the arrival through the revisit's door [16] (a01r_03) | `build/start_saves/area02` |
| `a02_01` .. `a02_05` | AREA02 sub 0, where route_a02's beat starts (discovery runs) | `build/start_saves/<name>` |
| `a01_03`, `a01_05`, `a01_s7`, `a01_07`, `a00_01`, `a00_04`, `a01r_01` | where that route beat starts (its source state; the cutscene skip runs, docs/AREA_SCRIPT.md "The skip path") | `build/start_saves/<name>` |
| `area22`, `a22_01`, `a22_02` | AREA22 (area byte 0x16) sub 0: the a04_05 arrival and where route_a22's beats start | `build/start_saves/<name>` |
| `a01u`, `a01u_01`, `a01u_02`, `a01u_s0` | AREA01's upper floor: the a22_02 arrival (entry 6) and where route_a01u's beats start | `build/start_saves/<name>` |
| `area06`, `a06_01` .. `a06_05` | AREA06 sub 0: the a01u_02 arrival and where route_a06's beats start | `build/start_saves/<name>` |
| `a06b`, `a06b_01`, `a01v`, `a01v_01`, `a01v_02`, `a22b`, `a22b_01` | the way back (route_a06b, route_a01v, route_a22b): where each beat starts | `build/start_saves/<name>` |
| `area13`, `a13_01` .. `a13_05` | AREA13 sub 0 (the fork continuation's route_a13): the lift's arrival and where each beat starts. At `area13` a loaded game replays the lift's door script before the player moves (tools/mid_route_beats.py LEAD) | `build/start_saves/<name>` |
| `a13b_01` .. `a13b_05`, `a13c_00` .. `a13c_06`, `a13d_00` .. `a13d_07` | AREA13's second load (route_a13b, route_a13c, route_a13d): where each beat starts (docs/AREA13_LATER.md) | `build/start_saves/<name>` |
| `area15`, `a15_00`, `a15b_00` .. `a15b_04` | AREA15: the sub 0 arrival (the fork's snapshot inside a19d_20, tools/capture_area15_arrival.py) and where route_a15 / route_a15b's beats start (docs/AREA15_PORT.md) | `build/start_saves/<name>` |
| `a03_00` | AREA03 sub 0: a19e_07's end, where route_a03's beat starts | `build/start_saves/<name>` |
| `a03b_00` .. `a03b_06`, `a03c_00` .. `a03c_03`, `a03d_00`, `a03d_01`, `a04c_00` .. `a04c_02`, `a04d_00` .. `a04d_02` | the source state of each beat of SIXTEENTH / SEVENTEENTH_LEVEL_ROUTE.md | `build/start_saves/<name>` |
| `area19`, `a19_01`, `a19_02`, `a19b_01`, `a19b_02`, `a19c_00` .. `a19c_07`, `a19d_00` .. `a19d_20` | AREA19 subs 0 and 1: where route_a19 / a19b / a19c / a19d's beats start (docs/AREA19_PORT.md) | `build/start_saves/<name>` |

The cards are the start-point saves `make start-saves` builds with the
original save writer (docs/SAVE_GAME.md section 7); they are disc- and
recording-derived and stay in the ignored `build/`.

- **What runs:** the whole boot as on any run (the warning, Sony and Deep
  Space screens, the attract E900 movie, the title menu), with the presses
  of the title load test (`EM_STARTUP_TEST=loadgame`, the same code): START
  on the movie from 2 s, the menu fixture's moves, Down to LOAD GAME at
  menu tick 13 and its CROSS at tick 15; on the card screen 00225AC0(0) /
  00227300 slot 1 on port 0 and Yes (tools/test_card_screen_reference.py's
  policy). Then the original route: 001AC070 state 5's read 00228B60 of the
  slot into D_00810700, state 4's 001AB790(001ACEC0) with D_00275BE0 = 1
  (`em_game_install_loaded_001AC070`), and the loaded game's chain into the
  block's area, placed at the save's load pose (001B07C0(0), section 6.3 of
  docs/SAVE_GAME.md). The title presses (START on the movie, the menu's
  moves and CROSS) are injected into the title's input (the menu's input is
  the fixture's alone); the keyboard and a controller still reach the other
  frames before the card screen (the logos, the movie, the fade into the
  card screen). On the card
  screen the driven presses replace the pad (the outer input layer,
  `em_input_set_filter`: the keyboard's and a controller's buttons and
  sticks), from the screen's fade idle to the loaded game's handoff. From
  the handoff on the pad is the player's (the same release in a test run
  and a developer's run).
- **What differs from a player's LOAD GAME:** only the host. The memory
  card is the start-point card, served read-only for the whole run
  (`em_memcard_set_read_only`: the boot check makes nothing and prints
  `memory card: <card> served read-only`; an Open in any mode but read, and
  Mkdir, fault, so a save in that run fail-stops instead of writing the
  card). The frames from the boot to control in the loaded
  area run unpaced (`em_frame_set_unpaced`, the pacing EM_UNCAPPED=1 skips;
  the frames are the same), then paced: about 2 s from the first frame to
  control on the M1, where the 1607 paced frames take 26.8 s. If control
  does not come within 6000 world frames of the handoff, the run says so and
  goes on paced.
- **Refusals** (exit 1 before any window, the reason on stderr): an
  unknown name; with `EM_NEW_GAME=1`, or with a fixture that drives the pad
  or chooses another route, input or card, set at all (even empty):
  `EM_SKIP_STARTUP`, every name ending in `TEST` but `EM_START_AT_TEST` and
  `EM_INPUT_TEST` (`EM_STARTUP_TEST`, the `EM_*_TEST` scripts such as
  `EM_AIM_FIRE_TEST`, `EM_NEW_GAME_STATE_TEST`, `EM_AUDIO_TEST`), every
  `EM_CAPTURE*` (the capture scripts inject input), `EM_SCENE`,
  `EM_TEST_MEMCARD_ROOT`, `EM_TEST_CARD_FRESH`, `EM_TEST_CARD_OUT`, `EM_TEST_CARD_FREE_KIB`,
  `EM_INPUT_RECORD`, `EM_INPUT_PLAY`,
  `EM_STARTUP_MENU_WAIT`, the level smoke's `EM_LEVEL_SMOKE_UNTIL`,
  `EM_AIM_PAD_SCRIPT` and `EM_A01_ARRIVAL_TICKS`,
  `EM_AREA01_EXPLORE_SCRIPT` / `_PHASE`, `EM_CLIP_DEMO`,
  `EM_CONTROL_LOW_GAIT`, `EM_MOVE_LEGS`, `EM_MOVE_EXPECT` and the level
  smoke's rand() anchor `EM_RAND_REPLAY` (it re-seeds rand() at an area
  entry) (`fixture_set` in em_start_at.c); a card
  that is not built (no `start.json`); a stale or changed card: a file
  `start.json` lists is missing, is not a regular file or does not have the
  SHA-256 it records, slot1 holds another file (names beginning with `.`,
  which the card's own listing skips, aside), slot2 is not empty,
  `start.json` is another name's or has no load pose (a card from before
  save2 round 4), or the slot is not one 0x640-byte block that sums to zero
  with the name's area byte, the head `start.json` records with +0xF = 1
  and the load pose `start.json` records. Rebuild with `make start-saves`
  (`make test-start-saves` also compares the cards with a fresh build from
  the recordings).
- **Compatible** (every other `EM_*` variable the source reads;
  tools/test_start_at.py checks that each is refused or named here): the
  data folder and the app's setup, read before the game starts and never by
  it: `EM_DATA_DIR` (the folder the assets and the cards are read from),
  `EM_DISC_ELF` (the disc's ELF an install or the asset build reads),
  `EM_ASSETS_STUB_CHECKOUT`, `EM_ASSETS_STUB_DRY`, `EM_ASSETS_STUB_PYTHON`
  (the asset build stub), `EM_APP_REBUILD_ON_EXIT`, `EM_SETUP_DISC`,
  `EM_SETUP_REBUILD`, `EM_SETUP_SNAPSHOT`, `EM_SETUP_SNAPSHOT_DARK`,
  `EM_SETUP_SNAPSHOT_DISC`, `EM_SETUP_SNAPSHOT_STATE` (the setup window; a
  checkout's data root never opens it); the
  host's `EM_HEADLESS`, `EM_HEADLESS_RASTER`, `EM_UNCAPPED`, `EM_MUTE`, `EM_NO_RENDER` (headless runs
  that read no picture skip the draws, em_norender.h), `EM_STATE_TRACE` (a per-frame state digest file),
  `EM_ARSENAL_TRACE` (test logging: the arsenal's bytes per frame, tools/finc_arsenal.py),
  `EM_INPUT_TEST` (prints the pad's changes), the disc-drive timing `EM_PS2_DRIVE_REPLAY` (with `EM_START_AT_COUNTER0`) and
  `EM_IOP_TICK_PHASE`, `EM_IOP_TICK_ALIGN`, the GS head's `EM_GS_BANDS`, `EM_GS_EARLY_OPS`,
  `EM_GS_EARLY_PARSE`, `EM_GS_LIST`, `EM_GS_SPEC`, `EM_GS_SPEC_CHECK`, `EM_GS_SIMD`,
  `EM_GS_TEXCACHE`, `EM_GS_THREADS`, `EM_GS_ONE_THREAD`, `EM_GS_GPU`, `EM_GS_GPU_PACK_THREADS`, `EM_GS_GPU_STATS`, `EM_GS_GPU_TAIL`, `EM_GS_GPU_TAIL_CHECK`,
  `EM_GS_TAIL` (the same bytes), the frame stream dump
  `EM_GS_STREAM_DIR`, `EM_GS_STREAM_EVERY`, `EM_GS_STREAM_FIRST`, `EM_GS_STREAM_MAX`, `EM_GS_STREAM_ALL`
  (comparison only); the presentation's
  `EM_HUD_FORCE`, `EM_HUD_HOVER`, `EM_SLOT1_FIELD` (world frames' slot 1 left undrawn, an A/B
  switch: GS_EXACT.md section 9 "Slot 1") and the data path `EM_AIM_FIRE_TABLES`;
  the observers (traces, dumps, counters, captures) `EM_AREA_CHANGE_LOG`,
  `EM_BOX_DUMP`, `EM_CAMERA_TRACE`, `EM_CAM_PRINT`, `EM_COLL_WORLD_DUMP`,
  `EM_CONTROL_TRACE`, `EM_DIAG_DIGESTS`, `EM_FB_CAPTURE_TICKS`,
  `EM_FRAME_TIMING`, `EM_FRAME_TRACE`, `EM_GS_LIST_COUNTERS`,
  `EM_GS_SPEC_COUNTERS`, `EM_GS_TC_COUNTERS`, `EM_GS_TEX_COUNTERS`,
  `EM_GS_Z_COUNTERS`, `EM_GLOW_TRACE`, `EM_LOG_AIM_RECORDS`, `EM_LOG_BUGS`, `EM_PRESENT_LOG`,
  `EM_PRESENT_PX`, `EM_PROBE_TRACE`, `EM_RAND_TRACE`, `EM_READBACK_TRACE` (step K's Z read-backs,
  tools/test_far_light_readback_reference.py),
  `EM_STARTUP_CAPTURE_DIR`, `EM_STATUS_GS_DUMP` (with `EM_STATUS_GS_DUMP_FROM` and `EM_STATUS_GS_KICK_DIR`, STATUS_FIELD.md 3j), `EM_LAMP_PAGE_DUMP` (the gun lamp's cone
  pages, tools/test_aim_fire_lamp_cone.py), `EM_SIGHT_DUMP` (the weapon sights' slot-1
  packets, tools/test_sight_live.py), `EM_SLOT1_LOG` (the frames whose GS field took a 2D layer),
  `EM_STATUS_PAGES_TRACE`, `EM_STEP_TRACE`; and
  the ones that work only under a refused fixture: `EM_LEVEL_SMOKE_FB_CAPTURE`,
  `EM_LEVEL_SMOKE_HUB_CAPTURE`, `EM_LEVEL_SMOKE_MESSAGE_CAPTURE`,
  `EM_LEVEL_SMOKE_PAGES_CAPTURE`, `EM_LEVEL_SMOKE_PAGES_DEBUG`,
  `EM_LEVEL_SMOKE_PAGE_CAPTURE`, `EM_LEVEL_SMOKE_PHASE_CAPTURE`,
  `EM_REPLAY_AUDIO`, `EM_REPLAY_CAPTURE`, `EM_REPLAY_CAPTURE_EVERY`, `EM_REPLAY_CAPTURE_ALL`,
  `EM_REPLAY_MAX_OVERRUN`, `EM_AUDIO_FILE`; and the cutscene skip
  fixture's `EM_SKIP_SCENE`, `EM_SKIP_DELAY` and `EM_SKIP_RUN`
  (`tools/test_cutscene_skip.py`, docs/AREA_SCRIPT.md "The skip path"): in
  a loaded game it presses only START, through the test buttons, which the
  pad script's filter ORs into its command, and quits `EM_SKIP_RUN` frames
  after control; and the door sweep's test aid `EM_DOOR_SWEEP`,
  `EM_DOOR_SWEEP_RUN`, `EM_DOOR_SWEEP_SETTLE` and `EM_DOOR_SWEEP_NEXT`
  (`tools/fine_door_sweep.py`, `src/game/em_door_sweep_test.h`, FINISH_LINE.md
  section 18): at control it posts a door's area-change request, 001B0C60,
  into the scene state (never the pad) and quits `EM_DOOR_SWEEP_RUN` frames
  after the arrival. `EM_CARRY_TEST` and
  `EM_BLOCKER_TEST` are load-time self-tests (em_collision.c's
  constructor): they run and exit before main, so the switch is never read.
- **Test instrumentation:** `EM_START_AT_TEST=1` (headless) prints the
  whole progress block after the read, the handoff, the placement and at
  control, runs the handback probe (from control it holds L3 through the
  test buttons, which are ORed into the pad before the outer input layer,
  and requires it in D_00810E70 within 10 ticks: a driven pad still in
  place would erase it), and quits 60 ticks after control;
  `EM_START_AT_DIR=<dir>` (only with it, or with a constructed test card)
  reads the card from `<dir>/<name>`. A constructed test card
  `x_<tag>_<point>` (lane FIN-C's arsenal cards, tools/finc_arsenal.py: a
  start point's own state with listed bytes patched, a test aid, never
  evidence) takes `<point>`'s area and may be read from `EM_START_AT_DIR`
  without EM_START_AT_TEST. `EM_START_AT_PAD=<file>` (without EM_START_AT_TEST)
  plays a recorded pad script in the level smoke's EMA1 format (for
  example the AREA01 revisit's a01r_00..a01r_02 pads,
  tools/level_smoke_area01r.py) as the whole pad from control, the level
  smoke's two-frame rule, then a neutral pad: a discovery aid for the
  workers a loaded area needs. The loaded state is the save's, not a route
  recording's (RNG, timers), so such a run is never compared row by row.
  `EM_START_AT_PATH=<file>` (with it: the recording's player x, z per
  frame, "f x z" lines) steers the stick toward the recorded position eight
  frames ahead at the recorded stick's magnitude and holds the script's
  clock while the player lags more than 2.5 units (up to 300 frames at a
  time), so the presses land where the recording made them; it steers and
  holds only while the player has control (0x70003B8D clear: a scripted
  stretch moves the player itself, and a hold there only stretched the
  script's clock by 300 frames a step), and not while the recorded
  position is more than 20 units away (another room's: a load the host
  drive ends before the recording's) or the player stands still with a
  neutral recorded stick (it is ahead, not lagging). Two limits (lane B1,
  2026-10-30): the loaded game's placement clip runs about 65 frames after
  control and ignores the stick, so a route's pad replayed from control
  starts that much early (a02_05's recorded pad reaches door [25] only
  delayed by 66 frames; EM_START_AT_FADE, below, starts the script after
  it); and the steering turns a recorded turn in place
  into a walk, so a Use that needs a facing (a door's cone, 00183EF0) may
  not be taken; a progress
  line every 100 script frames prints the position, the revisit's story
  bytes, the health and the infection, and the script's end prints the
  position, the area bytes and the
  whole progress block (`pad end at`). `EM_START_AT_RAND=<hex>` (with
  EM_START_AT_PAD; comparison only, as EM_RAND_REPLAY) puts that rand()
  state word in place at control (with EM_START_AT_FADE when the script
  starts): the recording's word at the beat's source state (*D_0024295C + 0x58), so the creatures draw the
  recording's stream from the beat's start. `EM_START_AT_FADE=<level>` (0..255;
  with EM_START_AT_PAD; without it the script starts at control) is the
  transition level at the
  recording's row 0 (D_0028A9A0 +4): a loaded game fades in with the
  player's input refused, about 50 frames past control, so the script's row
  0 (and the rand word) wait until the fade reaches that level.
  `EM_START_AT_SCENE_WAIT=1` (with EM_START_AT_PAD; comparison only) makes row 0
  also wait, after the fade, while 0x70003B8D is not 0: a scene the card's LOAD
  GAME runs that the card's source state had already played (the guided g72's
  end, AREA04 sub 1 entry 7: the lift [10]'s arrival scene of g72 rows 9404 ..
  9662 runs again from card g73; tools/guided_chain.py SCENE_WAIT_AT_START).
  `EM_START_AT_SYNC=<address>:<value>:<f>` (comparison only) sets the script's
  clock to f when that progress byte first holds the value, and from then on
  counts the frames no hook steps (a status page's open and close), so a chain
  keeps the recording's rows. `EM_START_AT_LOADS=<file>` (lines `area sub room f`,
  hex, f decimal) sets the script's clock to the recording's row f when the fade-in
  after that room's load starts (a load the host drive ends sooner);
  `EM_START_AT_TRACE=<file>` writes the player (position, heading g.yaw), the
  area bytes D_00810700..02, vitals, rand() word and creature states per script
  frame, scripted frames included (both comparison only, docs/AREA03X_PORT.md);
  `EM_START_AT_TRACE_KINDS=<hex>,...` names the behaviours whose records it
  lists (default the bugs and the two creatures); `EM_START_AT_TRACE_SPAN=<off>:<len>`
  (hex, len <= 0x100) adds each listed record's bytes [+off, +off + len) as hex
  (tools/find_compare.py's job `span`; lane FIN-H: the emitter block +0x1F0).
  `EM_START_AT_PHASES=<file>` (one f per line): at the end of each of the
  port's load segments (em_replay.c's phase L, or a gap of more than 8 engine
  frames without a step: an area load) the script's clock becomes the
  recording's next row f after its own load (within 400 frames; others are
  reported and skipped). `EM_START_AT_CLOCKS=<file>` (lines `f hex`) puts the
  recording's world clock 0x70003B68 (and D_00810750 by the same difference)
  in place at those script frames; at the first one (row 0) D_00810750 instead
  keeps the card's value: it gives back the gameplay frames the port ran after
  the card's load (the clock's count since the port's boot; g20's card replays
  the lift's arrival scene), since the recording's source state is the frame
  before row 0 (docs/AREA21_PORT.md "Ending 3"). Both comparison only, for
  `tools/guided_chain.py`: Claude's guided takes played as one continuous run
  from one card (no reload between takes), every frame compared with the takes'
  rows, with the recorded disc-drive timing (as tools/watch_takes.py); see
  AREA17_PORT.md "Lane PORT-CHAIN". The pad rule differs between the two
  tools: guided_chain places take.rec row k's pad at f = k - 2 under the
  script's clock, while watch_takes' EM_INPUT_PLAY plays tick k's read, which
  for a guided take is input.log's record of vsync(k) - 1, not take.rec row k
  (watch_takes.read_pads; lane PORT-WATCH-DRIFT, FIDELITY_FEATURES.md).
  `EM_START_AT_CARD_RW=<folder>` (comparison only) serves a copy of the
  start-point card the caller made, read-write, instead of the read-only card;
  `EM_START_AT_CARD_SWAP=<script frame>:<folder>` (comparison only) makes the
  folder the host card, read-write, from that script frame on, as the fork's
  card re-seat put the take's own card in the slot (chain g21's clear save:
  `tools/guided_chain.py g21 --set EM_START_AT_CARD_SWAP=27800:<empty folder
  with slot1/ and slot2/>`, docs/AREA21_PORT.md "Ending 2"). The host card
  needs no re-seat of its own: em_memcard answers a formatted card every time.
  `EM_START_AT_RELOAD=<n>` (a test aid, never evidence; not with
  EM_START_AT_TEST; the death-and-reload finder of FINISH_LINE.md C01 / C02)
  sets the pending health damage +0x224 (g.pd_pend_hp) to 1000.0 at the n-th
  frame after control that the player owns (0x70003B8D clear, +4 = 1; a
  scene's state 4 runs no 0021C440), as a hit's producer stores it, and
  repeats it (10 times at most) when another reaction took the hit first (a
  bug latch); the original stage then runs the death (0021C440's generic arm,
  +4 = 2, +5 = 1), the game over and 001ADF00's title; on that title the
  fixture presses LOAD GAME's CROSS at menu tick 15 (the cursor on it after a
  death) and plays the card screen's slot-0 Yes policy on the same card, then
  quits 120 ticks after control in the slot's area (`reload: PASS`; every
  step prints a `reload:` line; no title within 3000 owned frames of the
  kill, or no control within 20000 frames, fails the run). With
  `tools/guided_chain.py <chain> --set EM_START_AT_RELOAD=<n>` the death comes
  mid-route (the chain's pad), and the tool plays on past the title.
  `EM_START_AT_MENU=quit|load` (with EM_START_AT_RELOAD, whose kill frame
  can then be out of reach, e.g. 999999; a test aid) taps through the test
  buttons on engine frames from control (the options screen freezes the
  world, so no pad script steps there): SELECT at 100, Up to the Quit row and
  its Yes (Right, CROSS: 0022B420's r == 3, 001AD140), after which the reload
  steps above run from the title; or Up three times to the Load row, CROSS,
  then on the card screen the slot-0 Yes policy closed-loop on D_00810040,
  and `reload: PASS` after 120 frames of play following the game task's area
  read (0022A650's r == 2), or a failure after 6000 frames.
  Lane FIN-A2's comparison aids for these runs (tools/fina2_capture.py /
  tools/fina2_compare.py, FINISH_LINE.md section 11): `EM_START_AT_RELOAD_PLAY=<n>`
  (the loaded game's frames before the run quits, default 120, also for the
  options' Load row); `EM_RELOAD_TRACE=<file>` (one JSON line per engine frame
  at its end: the fixture's phases, the title state, the game task record,
  D_00810040, the fade, the player's +0 / +4 / +5, position, health (during a
  status count-up the counted D_00810858 the original holds, which the port keeps
  apart until the commit: FINISH_LINE.md section 59), pending
  damage, rand() word, 0x70003B8D, the area bytes, D_00810E70, D_00810E80; and
  the progress block at each control); `EM_RELOAD_HOLD=<EM_PAD_* word, hex>`
  (that pad held from the first card screen's end to 300 frames after
  control); `EM_RELOAD_SEED2=<hex>` (the rand() state at the second control:
  a LOAD GAME after a death or the options does not reseed rand(), so the
  loaded game's stream depends on the title's and the load's lengths; since
  FIN-A3 (2026-11-20) it is set at the end of the second load's placement
  frame, the row before control, as the first stage's draws need it).
  `EM_START_AT_SAVE=<x>,<y>,<z>,<rot>[,<charge>]` (a test aid, never
  evidence; with EM_START_AT_RELOAD=999999, EM_START_AT_MENU=quit and
  EM_START_AT_CARD_RW: lane FIN-A3's save-terminal finder of FINISH_LINE.md
  C03, `tools/fina3_save_finder.py`): from control the pad walks the player
  to 16 units in front of the save terminal placed at (x, y, z) with
  rotation rot, then toward it to its use place 8.8 units out (00157CE0's
  alignment), turns it to face the terminal with one-frame stick taps and
  presses CROSS; a wall that stops the first walk for 90 frames puts the
  player at the 16-unit place (y + 2), and <charge> sets D_00810CB2 first
  (both test aids, printed as `save: test aid`). The prompts are answered
  closed-loop (30 stable frames per press; a Yes / No prompt, the message
  block in mode 4 phase 1, gets LEFT then CROSS; the card screen the
  slot-0 Yes policy; an unchanged screen the round LEFT, CROSS, TRIANGLE,
  CIRCLE; back in play with no card screen, the terminal is used again);
  60 frames of control after the card screen start EM_START_AT_MENU's Quit,
  and the reload steps load slot 0 of the read-write card, now the save just
  made. Every pad change prints a `save: pad <frame> <buttons> <lx> <ly>`
  line (tools/fina3_capture.py replays the walk on the original).
  `EM_SAVE_VERBOSE=1` prints the prompt policy's key at each change.
  `EM_START_AT_DWELL=<n>` (0..14, comparison only; tools/guided_chain.py) makes the
  title hold n more idle ticks before LOAD GAME's CROSS (menu tick 15 + n), so
  every later frame comes n frames later and the loaded game's frame index
  D_00810E80 flips when n is odd ("Guided chains": a chain's row 0 in the
  recording's bank).
  `EM_START_AT_COUNTER0=<counter>` (comparison only, with `EM_PS2_DRIVE_REPLAY`;
  `tools/guided_chain.py --drive-replay`) is the recording's main-loop counter at
  script frame 0: every script frame maps the run's counter onto that counter
  plus the frame, so a disc read keys on the recording's counter in the guided
  takes' drive replay tables (IOP_STREAM.md "Guided takes"). Without a table it
  does nothing.
  `EM_START_AT_FRAMES=1` (comparison only, tools/guided_chain.py) keeps the
  script's clock on the engine's frames: the frontend steps the script at a
  world frame's head in play but at the frame's end on a status page (states
  3 and 5 run no world frame), and a page's open (the r == 2 frame, state 3's
  step 0) and close (state 5) step neither. With it a gap of 2..8 engine
  frames between steps advances the clock by the frames missed (an end-of-frame
  step counts for the next frame), and an end-of-frame step sets the pad of
  rows f <= t - 3 instead of t - 2 (the next frame reads it, as a head step's
  pad is read in the frame after it). Without it the clock fell two frames
  behind at a page's open and its pad reached the page a frame early, so g46's
  page closed a frame before the original's (AREA17_PORT.md "Lane PORT-A17-NEXT").
  The end-of-frame step runs at the frame's very end (em_frame's frame tail,
  after the task table and steps H .. W), as the recording's loop-top row
  samples it: run inside slot 0's render it came before slot 2's loader
  cleared D_00275BD8, so a page load looked a frame longer and
  EM_START_AT_PHASES anchored its end a frame late (g79 row 416, g76 row
  6385; AREA21_PORT.md "Final phase").
  The ending (lane ENDING, FINISH_LINE L13): the frame tail notes, per frame,
  whether a load (phase L) or the ending's task (slot 0 +9 == 3, 001AD740) ran
  since the last step. A gap of more than 8 frames in the ending with no load
  is the ending's own frames (state 0 and state 1's 0x30 wait draw nothing: 50
  frames before the credits' first step), which the recording has as rows: the
  clock counts them instead of reading them as a load. At module 0x37's load
  EM_START_AT_PHASES anchors the frame whose start first saw the load over (the
  recording's first row after its load), not the first step, which comes two
  frames later (picture 1's first draw). Before, the labels ran 49 behind
  through the credits, the drive replay's counter missed module 0x37's reads,
  and the labels after the anchor ran 2 early.
  The trace then also holds the engine counter `c`, the frame machine's state
  `tb` (task 0's +0xB) and D_00275BD8 `bd8`, take.rec's tb / bd8 columns.
  `EM_START_AT_STATUS_BG=<ram image>` (comparison only) puts the image's
  D_002655A0 (the status pages' background, 0020A7A0) in place at control: its
  pulse timers draw rand() on page frames and the original initialises it
  once from the ELF's .data and never resets it, so a card from boot holds
  the .data image where the recording holds what its earlier pages left
  (guided_chain passes the card's source state).
  `EM_START_AT_FIELD=<0|1>` (comparison only; guided_chain.py --gs-dump
  passes the card's source state's D_00810E80 XOR D_00810E88) flips the
  field bit D_00810E88 once at control when the port's relation is the
  other one, so its fields are drawn on the recording's half line.
  `EM_GS_DUMP_AT=<f>[,<seg>:<off>,c<n>...]` (comparison only; guided_chain.py /
  watch_takes.py --gs-dump) writes the exact GS field of those script frames,
  EM_INPUT_PLAY ticks or engine counters (c<n>: any frame, a status page's
  included, which steps no head hook) into EM_GS_DUMP_DIR (with EM_GS_DUMP_MEM=1 the
  model's whole local memory too) and quits after the last one
  (DRAW_LIST_AUDIT.md section 4). Each field's json also holds the status
  pages' shared background D_002655A0 (`bg`, 96 bytes in hex, and
  `bg_steps`) and the status screen's clock UI+0x20 (`ui_clock`) after the
  frame, the state a constructed original capture is given
  (capture_gs_original.py --write rROW:ADDR:HEX). A `c<n>` field is the
  list frame n - 1 built (presented one frame later, as the original's), so
  the frame that starts from c<n>'s `bg` / `ui_clock` is c<n + 2>'s field
  (STATUS_FIELD.md 3i). With the effects attached, `<name>.particles` holds the
  effect manager's particle records D_007709C0 (0x80 x 0x90) and the words
  D_00275C40 / D_00275C44 after the frame, in the original's layout (the
  `fx` table of tools/find_capture.py's `fx_records` jobs pairs with it;
  FINISH_LINE.md section 56).
  `EM_SOUND_DUMP=<file>` with `EM_SOUND_DUMP_AT=<a>-<b>[,...]` (comparison
  only; guided_chain.py / watch_takes.py --snd-dump) writes, at every script
  frame (with EM_START_AT_COUNTER0) or EM_INPUT_PLAY tick whose recorded
  engine counter lies in a range, the EE sound state and the fields' RPC
  0x64 exchanges as one JSON line, and quits after the last range
  (SOUND_SECOND_HALF.md).
  `EM_IOP_TICK_ALIGN=<counter>:<half-lines>[,...]` (comparison only;
  --iop-align next to --snd-dump) moves the IOP driver's tick grid at those
  recorded counters to where the window's fork capture measured it
  ("Developer switches").
  `EM_START_AT_RANDS=<file>` (lines `f state`) puts
  the rand() word in place at those script frames.
  `EM_START_AT_CLOCK=<f>:<hex>` (comparison only) sets 0x70003B68 to the
  recording's value at script frame f: a card's load counts other frames than
  the recording's, and owners read the clock's parity (the guided beats g4x
  take it from their first row, tools/mid_route_beats.py).
  `EM_START_AT_RESTORE=<image>:<f>:<clock>[,...]` at each script frame copies from
  a recording's RAM image what a load resets: the bugs' records, the items' glow
  timers, the NPC's face timers, health and infection, and sets 0x70003B68
  (em_scene_restore_bugs; records pair by behaviour order, as a taken pickup
  shifts the pool). Comparison only, for tools/test_boss_fight.py (written by
  tools/capture_boss_fight.py anchors); it writes game state and is never part
  of play.
  In AREA08 and AREA07 the anchor also takes the creatures and nests (0012E3A0,
  001383C0), whose timers spawn bugs. `EM_START_AT_RAW=<a>-<b>[,...]` runs those
  script frames on the recorded stick with no steering: a hang's hand-over-hand
  turns on the stick (tools/mid_route_beats.py raw_rows).
  `EM_START_AT_FINE=1` (with EM_START_AT_PATH) uses the finer press and stop
  steering AREA13's later beats need: a walking player stops first, a press
  waits for 0.3 units (0.6 after 320 frames) and 0.03 rad, a running press
  leaves on the recorded heading; 2 also pushes a recorded stop on the recorded
  heading (docs/AREA13_LATER.md).
  `EM_START_AT_MARKS=<f>,<f>,...` (with EM_START_AT_PAD) prints the position,
  the rand() state and the progress block when the script's clock reaches
  each frame (`pad mark <f>`): a chained beat's end. A path wait of 10 frames
  or more is reported (`waited <n> frames at script frame <t>`); the clock
  waits only for a player behind the recorded position along the path (or
  short of a recorded stop), and a player ahead of the steering target with a
  recorded stop in front of him takes the stop. The path's optional
  fourth column is the recorded heading: a press the recording made standing
  waits (up to 90 frames) while the player walks to the recorded place and
  turns to the heading, which closes the second limit above for
  those presses; a press made running keeps its run.
  `tools/mid_route_beats.py` drives the middle of the route to the first
  boss this way (docs/LEVEL8_PORT.md "Start-card runs").
- **Proof:** `make test-start-at` (tools/test_start_at.py, about 11 s):
  `EM_START_AT=area01 EM_START_AT_TEST=1` checked as `make
  test-title-load-game` checks its copy (the screen's result 2, the handoff
  into area 01 00 04, the placement at the slot's load pose, the health,
  control in AREA01, and all 0x640 bytes of the block equal to the slot
  after the read, the handoff and the placement, and at control but for the
  world frame counter D_00810750), the card server's read-only line and
  the handback probe; the switch alone, headless and paced
  (`EM_UNCAPPED=0`), reaches control in AREA01 without quitting, faster than paced frames
  could, with the read-only line; the card unchanged by both; and the
  refusals (the names, every refused fixture the source reads and nine
  changed copies of the card). Mutants killed: the boot paced, the
  SHA-256 check dropped, the load pose check dropped, the pad not released
  at the handoff, the card not set read-only.
  `EM_TEST_FULL=1` also runs `area00` and `area01-revisit` and reports how
  far each gets, unasserted. At save2 round 6 (2026-10-21, this branch):
  `area00` hands off into area 00 00 00 and places the player at its load
  pose (-40.347, -35.0, -1340.620), then the static world refuses a run
  larger than RUN_MAX (at 00297710) and the frames run slowly in the GS
  head's drawing, with no control within 300 s; `area01-revisit` hands
  off into area 01 00 00 and places him at (-40.0, -35.0, -1261.887) with
  the slot's health 90.0, then the scene faults at 00823CD0 (code 2,
  fail-stop). Both areas are still being finished on port main (the
  drawbridge run).
  `EM_START_AT_PAD_OUT=<file>` (comparison only, tools/beat_card_proof.py) writes the pad the game
  reads, one `<engine frame> <buttons hex> <lx> <ly>` line per change, for replaying a steered
  script on the original from the same card; `EM_RELOAD_TRACE_BLOCKS=<n>,...` (comparison only)
  adds the progress block to `EM_RELOAD_TRACE` at the end of the n-th frame after the first control
  (FINISH_LINE.md section 84).

```sh
make start-saves                      # once, and after the recordings change
EM_START_AT=area01 build/extermination
```

### Guided chains (tools/guided_chain.py)

Claude's kept guided takes played as one continuous run from one card, every
frame compared with the takes' rows (AREA17_PORT.md "Lane PORT-CHAIN" ..
"Lane PORT-CHAIN2"). Native arm64 macOS; build/extermination first.

```sh
python3 tools/capture_from_take.py --set guided-20261117/s87/route_g49 \
    g48_area17_cable g49_area11_area01 ... g58_area04_area01   # route sets (once)
python3 tools/capture_from_take.py --set guided-20261117/s87/route_g59 \
    g58_area04_area01 g59_area01_area06                         # card g59's source inside a set
python3 tools/build_start_saves.py g45 g49 g50 g51 g52 g53 g54 g55 g56 g57 g58 g59   # cards
python3 tools/guided_chain.py --list
python3 tools/guided_chain.py g17 --steer g45      # card g45: g45 .. g58 (AREA14 -> AREA17 -> AREA11 -> ...)
python3 tools/guided_chain.py g11                  # card g49 (g48's end, AREA11 entry 3): g49 .. g58
python3 tools/guided_chain.py g16                  # card g59: g59 .. g68 (AREA01 sub 1 -> AREA06 sub 1 -> AREA16 -> AREA06 -> AREA01)
python3 tools/capture_from_take.py --set guided-20261117/s87/route_g18 \
    g39_area14_face g40_area14_booster g41_area14_area18 g42_area18_area14 g43_area14_area18 g44_area18_area14
python3 tools/build_start_saves.py g40 g41 g42 g43 g44      # cards (route_g18)
python3 tools/guided_chain.py g18 --steer g41      # card g41 (AREA14): g41 .. g58 (AREA18 twice, then g45 into AREA17 ...)
python3 tools/guided_chain.py g11 --until g50      # stop after a take
python3 tools/capture_from_take.py --set guided-20261117/s87/route_g20 \
    g71_area19_tag11_gl g72_area13_area04 ... g80_area21_ending # the endgame's route set
python3 tools/build_start_saves.py g72 g73 g74 g75 g76 g77 g78 g79 g80
python3 tools/guided_chain.py g20                  # card g73: g73 .. g80 (AREA04 sub 1 -> AREA20 -> AREA21)
```

Chain g20 (lane PORT-LIVE-A2021) starts from card g73 (g72's end, AREA04
sub 1 entry 7); the card's LOAD GAME reruns the lift [10]'s arrival scene the
source state had already played, so the chain passes EM_START_AT_SCENE_WAIT=1
(guided_chain.SCENE_WAIT_AT_START). g73 is on the row for 4191 of 4192
compared rows, g74 for all 3736, g75 for all 1858 to row 2240, where AREA21's
first frame faults (AREA21_PORT.md "Live").

Output: build/guided_chain/<chain>/report.txt (per take: compared frames,
frames on the row, the first frame of each kind of difference, where the run
stopped) and run.log. The kinds: position, heading, area bytes, the script
selector (the trace's `s8d`, 0x70003B8D at the frame's start, against the
row's phase 'C'; lane PORT-CHAIN3), rand() and the hits. A chain's takes may come from two route sets
(guided_chain.G49_TAKES: route_g49). AREA11 rows are compared too (lane
PORT-CABLESCENE; before it the trace skipped AREA11). Cards g49 .. g58 are the source states
of g49 .. g58 (route_g49). EM_START_AT_PAD holds 65536 pad rows and the
per-frame tables 240000 frames. Chain g11 (guided_chain.RESTORE_AT_START)
also passes EM_START_AT_RESTORE=<source eeMemory>:0:<row 0 clock>: at frame
0 AREA11's security gun timers and the fan pair's spin take the source
state's bytes (em_area11_bindings_restore_owners; the card's LOAD GAME
rebuilds them, while the recording's ran through the cable ride's scene;
comparison only). AREA11 rows are traced without a record list.
Every take's first two pad reads (take.rec row 0's neutral pad and row 1's
stick: capture_from_take keeps both with their row 'k') are placed at f =
k - 2, the first take's too: EM_START_AT_PAD accepts f = -2 and -1, rows
set before the script's first frame (the card's rows 0 and 1 read them;
lane PORT-A01S1: g59's first stick was read one frame late before).
Since lane PORT-A02S2 (AREA02 sub 2 exported and live, AREA15's 0x824B40 /
0x824C90 translated) g11 plays from card g49 to the end of g58 with every
real load: g49 4778 / 4841 compared rows on the row, g50 1037 / 1037, g51
5344 / 5346, g52 2602 / 2602, g53 5070 / 5071, g54 2745 / 2745, g55 2300 /
2300, g56 7662 / 7665, g57 5286 / 5286, g58 5624 / 5625, with the
original's hits. Assets it needs: AREA01 sub 1's and AREA02 sub 2's exports
(docs/AREA01_ASSETS.md, docs/AREA02_ASSETS.md, their sub sections), the
module packs and the sfx registry re-run after them.
Chain g18 (lane PORT-A18A14, AREA14_PORT.md "Lane PORT-A18A14") starts one
area earlier than g17: card g41 (g40's end, AREA14 in play), the cargo ramp
into AREA18 (a real area change), item 0x28, back to AREA14 entry 1, the
fork-back into AREA18, back again, then g45 into AREA17 from a real area
change instead of card g45, and on as g17. Its takes come from three route
sets (guided_chain.take_route: G18_TAKES route_g18, G17_TAKES route_g17,
G49_TAKES route_g49). At frame 0 EM_START_AT_RESTORE also restores
AREA14's beasts 00141D20 (em_scene_restore_bugs' kinds, AREA14 only), and
guided_chain.RESTORE_AT_TAKES adds a second entry at g42's row 0 (g41's end
image): the card stretch g41 is steered and takes a hit the original did
not, and the original's vitals at g42 keep the walk on the row (health
changes the gait). Both comparison only.
A row is sampled at a frame's start (lane PORT-A16-G62): the frontend's
frame-end hook (em_start_at_frame_end) keeps the rand() word, position and
heading, the next hook traces them and re-seeds the row's word with the
draws made since the frame's start replayed (0x1AE040 state 4's re-place
and 001FAE70 draw on a room move run before the hook).

**Lane PORT-CARD-CHAINS (2026-11-19, from port main 34416d10).** The chains
serve the original's recorded per-read drive timing by default, as
tools/watch_takes.py does (`--no-drive-replay` plays the drive model;
IOP_STREAM.md "Guided takes"): with the model g16's g67 arrival scene ended a
frame early and g68 left the rows at 675 (the stream reads' drive time; the
chains' rows were never the drive model's). Results with it:

| Chain | Card | On every compared row | Left |
|---|---|---|---|
| g16 | g59 | g59 .. g68 (g67 6355 / 6355, g68 2801 / 2801) | nothing |
| g11 | g49 | g49 .. g58 | nothing |
| g17 `--steer g45` | g45 | g46 .. g58 (g56 7665 / 7665) | g45 667 / 1819 |
| g18 `--steer g41` | g41 | g42 .. g58: g48's AREA11 entry-3 arrival no longer faults (lane PORT-A11-RETURN), all 104,731 frames played | g41 7 / 2201 |
| g20 | g73 | g74 .. g80 (g80 28171 / 28171) | g73 4191 / 4192 (row 1077's script selector two frames, row 1130's heading 0.0012) |

Every difference left is in a chain's first take, the card stretch: what the
card's LOAD GAME rebuilds that the continuous run had mid-way, which a player's
LOAD GAME of that save does too (original behaviour, not the areas' code; a chain
that reaches the same take through a real area change plays it on the row: g18's
g45 1819 / 1819). g41 and g45: AREA14's timer-driven effects and beasts start
from the load (AREA17_PORT.md "Lane PORT-CHAIN"; g41 is steered and restored,
AREA14_PORT.md). g73: AREA04's music starts at the card's load, so the radio
scene's voiced lines meet other music refills and the scene ends two frames
later (AREA20_PORT.md "What is left"; the IOP tick phase does not move it).
Plain g17 (no steering) leaves g45 at row 248 as before (AREA17_PORT.md).

The report now also counts the rows whose frame index D_00810E80 (the trace's
`e80`) is the other bank than the recording's: the recording's is `counter & 1`
(a take's source state stops in the previous take's last vsync wait, before its
flip and count, and holds 1 - (row 0's counter & 1); the far light's recorded
bank agrees on g75). A frame in the other bank draws with the other half-line
XYOFFSET and step K's Z read-back reads the other field (AREA21_PORT.md "Step
K's Z read-back"). It is a comparison alignment, not a row, and two things set
it:

- **Row 0.** The bank there follows the frames the port spent from the boot.
  When the trace's row 0 is in the other bank, guided_chain stops the run and
  starts it again with `EM_START_AT_DWELL=1` (the title holds one more idle tick
  before LOAD GAME's CROSS, as a player's later press: both banks are a
  player's; `--any-bank` keeps the first). Chain g20 needs it.
- **Each load.** The port's loads are shorter unless their reads take the
  original's time: under the timing switch only the New Game's are measured
  (MODULE_LOADER.md 1.7). By default the chains serve the takes' recorded
  screen-module loader reads too (`record_drive_replay_guided.py --loader`,
  IOP_STREAM.md "Guided takes"; `--no-loader-replay` without; a take with no
  recording keeps the old timing): a status page's or a room's load then passes
  the original's frames. Since lane PORT-LOAD-TIMING (2026-11-19) the chains also
  serve the takes' recorded sound-bank transfers (`record_drive_replay_guided.py
  --bank`, the table's `B` lines; IOP_STREAM.md "The sound-bank transfer's recorded
  answers"; `--no-bank-replay` without): an area load's 001FB370 step then takes
  the original's calls (29 against the fork's 46 on g73's AREA20 load before), the
  reads after it meet their counters, and the load passes the original's frames
  (g73's AREA20 load: 348, where it passed 194 with the loader reads alone and 154
  without).

Measured 2026-11-19 (port branch loadtiming; every chain with the drive, loader
and bank replays, the default): g16, g20, g11, `g17 --steer g45` and `g18 --steer
g41` keep their rows (the table above); every recorded sound-bank load is served
at the recording's own counter with the recording's 001FB370 calls (12, 5, 36, 40
and 48 loads), and every load of 10 or more recorded frames passes the original's
frames but one (g80's row-19921 load: 13 against 79; its rows stay exact). No row
of g16, g20 or g11 is in the other bank any more (g20 had g79 from row 416 and all
of g80 there; g18 had g49, g53, g54); g18's are only in its first take g41 (from
row 656, off the row from row 6), and g17's start in its first take g45 at row 216
(off the row from row 163, no load there) and stay in the other bank to g58: the
card stretch, not a load.

Chain from the title with all 79 takes' loader and bank recordings (g01 .. g40 recorded
2026-11-19, lane PORT-LOAD-REC; g27 has no take): `watch_takes.py --check` is exact on
all 1464 segments, 674,917 of 674,917 ticks compared (654,989 before), 201 sound-bank
loads served, 14992 of 15021 recorded reads served (IOP_STREAM.md "Guided takes").

### EM_SKIP_STARTUP=1: the older debug fixture

`em_game_install` (em_game.c): no frontend and no New Game. It reads the
staged fixture scene (`assets/scene`, or the one `EM_SCENE` stages) at once
through the native area read and enters the game task where a completed
001ADF50 leaves it (state 0 next tick). It skips 001AD1A0, 001AD230 (the
001AF2C0 reset, apart from the inventory wipe), 001AD360 (the area bytes
and the intro movie) and the loader's steps, and it keeps the demo status
values (health 75, infection 60, mag 4, reserve 120). It serves the
legacy self-tests (`tests/run_suite.sh` and the EM_*_TEST fixtures of
em_game_selftest.c); it is not the original route and does not reach the
AREA11 opening.

### EM_MUTE=1: a windowed run with no sound

Added 2026-10-11 for windowed measurements while other audio plays
(PERFORMANCE.md "Progress" P2). `em_audio_muted` (em_platform.h): the
audio device stays open and the game's mixer runs at the device's pull
cadence exactly as when audible, so nothing the game computes and none of
its timing changes. The backend zeroes the mixed samples before they reach
the speakers (macOS and iOS), and a movie's sound is silenced with them: it
is core 1's sound data input on the shared output (IOP_STREAM.md "The PCM input path"). Corrected
2026-12-05: this said the movie player "keeps its audio clock, which paces
the video". It has no clock of its own: the game asks the decoder for the
next picture when its field clock shows it and for the PCM when its field
sounds (`src/em_movie.h`, em_movie_field.h; "Behavior and verification"
above). Headless runs have always been muted this way.

### EM_SOUND_DRY_MIX=1: the sound without the SPU2 core stage (comparison only)

Added 2026-12-07 (lane SOUND-6). By default every sound producer (the SFX
voices, the stream voices, the startup sounds, the movie's PCM) renders
per-core integer sums that the audio thread runs through the original's
two-core SPU2 stage (`src/game/em_spu2_live.{c,h}`: reverb, effect return,
master volumes, core 0 into core 1; SPU2_OUTPUT.md "The stage in the Original
output"). `EmSettings.sound_dry_mix` (this switch) keeps the port's earlier dry
mix, every producer's voices summed with no stage, for measuring the
difference. Not a player option (LAUNCHER_OPTIONS.md "SPU2 core stage").

### EM_FAST_UNTIL=<segment>:<offset>: a playback that fast-forwards to a point, then plays normally

Added 2026-11-18 (port lane PORT-WATCH-FROM; `src/game/em_fast.h`; user request:
watch Claude's guided run from a chosen chapter without rewatching the
beginning). With `EM_INPUT_PLAY` (em_replay.c) the recording plays from its
first tick with no picture, no sound and no pacing, and at the first tick whose
recorded segment is `<segment>` and whose offset in it is at least `<offset>`
(the playback log's `seg` and `off` columns) the normal presentation starts, in
the same process with the same state:

- **Fast phase.** `em_norender()` is on whatever the window (the same skipped
  work as `EM_NO_RENDER=1`; refused only by an `EM_` name holding PRESENT, _PX,
  DUMP, DIGEST, _FB, GS_ or PIXEL, or `EM_HEADLESS_RASTER=1`; a CAPTURE variable
  does not refuse it, because `EM_REPLAY_CAPTURE` takes no capture until the
  switch); the loop is unpaced (`em_frame_set_unpaced`); the output is silent
  (`em_audio_muted`); the window is created hidden (no Dock activation,
  `em_window_show` brings it up) and no frame is presented
  (`em_gfx_present_hold`). The GS world keeps its raster (it is windowed), so
  the picture after the switch draws from the tick on.
- **The switch** (`em_fast_end`, at the pad read of the chosen tick): norender
  off, pacing from "now" (no catch-up burst), the window shown, presentation on,
  and the audio device's rings drop what the skipped part left (the SFX mixer
  ring, the startup notes, the movie ring; done on the device thread by
  `em_bgm_fast_end`, then the output is unmuted). The streamed voice lane is not
  dropped: it follows the game's own tick clock.
- **Exactness.** Nothing the game computes changes: `tools/test_fast_from.py`
  (`make test-fast-from`) plays one recording plain (`EM_NO_RENDER=1`, uncapped)
  and fast (paced after the switch) and compares every `EM_STATE_TRACE` digest
  and every playback-log tick: identical; `EM_TEST_FULL=1` also compares the
  frames captured after the switch with the plain run's (identical). In a
  hidden run (`EM_HEADLESS=1`, the tests) the window never appears.
- `tools/watch_takes.py --from <take>` / `--at H:MM:SS` / `--chapters` map a take
  or a chapter time to the pair (see FIDELITY_FEATURES.md "Watching Claude's run").
  Not with `EM_START_AT` (both drive the pacing).

### EM_REPLAY_CAPTURE_ALL=1 and EM_CAPTURE_DISPLAY=1: the run video recorded from the port

Added 2026-12-05 (lane PORT-VIDEO; user: the guided run's video is to be recorded from the
port, as part of showing the recomp). Recording aids, never profile or launcher options.

- `EM_REPLAY_CAPTURE_ALL=1` (with `EM_INPUT_PLAY` and `EM_REPLAY_CAPTURE`, em_replay.c):
  one capture per main-loop step of the playback, whatever its phase (title, movie, load,
  cutscene, play), in step order: every displayed field, where `EM_REPLAY_CAPTURE` alone
  captures game ticks only (no movie or title steps; `EM_REPLAY_CAPTURE_EVERY` is then
  ignored). The playback log's `cap` column numbers them. Not during an `EM_FAST_UNTIL`
  fast phase.
- `EM_CAPTURE_DISPLAY=1` (em_gfx_metal.m, read at create): the render target is the PS2
  display itself, 512 x 448, and the game rectangle fills it (non-square pixels; shown at
  4:3 it is the Original picture). A field frame's f_gsfield then maps each target pixel to
  one display pixel (the 512x224 field line-doubled at its interlaced height, the same
  nearest rule as at any window size), and a frame the GPU draws (a movie, the title, a page
  not yet in the GS model) is drawn into the display's own pixels. A capture is so the
  Original picture before any scaling to a window. As an `EM_CAPTURE*` name it makes the
  run headless and drawn, and `EM_START_AT` refuses it.
- Nothing the game computes changes: the decomp's `tools/youtube_video/port_run.py` plays
  the guided chain with both switches and `EM_REPLAY_AUDIO`, and its `EM_STATE_TRACE`
  digests and playback log equal a `watch_takes.py --check` (EM_NO_RENDER) run's of the
  same ticks (the decomp's FULL_RUN_PLAN 8.9 "The base video from the port" has the numbers).

### EM_HEADLESS_RASTER=0/1 and headless pacing (EM_UNCAPPED=0/1): faster headless runs

Added 2026-10-29 (PERFORMANCE.md "Progress" P18; the user's go-ahead of
that day: "you can skip GS drawing when headless or anything else you want
to do to speed things up").

- **The raster skip.** A headless run (em_headless) that checks and
  captures no picture records and parses its GS frames without drawing
  them (GS_EXACT.md section 9, "The headless raster skip";
  `em_gs_world_raster_wanted`, set in main() through
  `em_gfx_gs_world_raster`). "No picture" means no `EM_*` variable whose
  name holds CAPTURE, PRESENT, _PX, DUMP, DIGEST, _FB, GS_ or PIXEL.
  `EM_HEADLESS_RASTER=1` draws anyway, `EM_HEADLESS_RASTER=0` skips (also
  windowed: the window then shows no picture). The game runs the same: it
  reads no pixel, and every check of the recorder and the parser still runs.
  A picture read or a GS-frame capture under the skip fail-stops. The run
  prints `gfx: headless raster skip: ...` once.
- **Headless pacing.** `EM_UNCAPPED` unset: a headless run is no longer
  paced to 59.94 Hz (every test and harness already set `EM_UNCAPPED=1`);
  a windowed run is paced as before. `EM_UNCAPPED=0` paces a headless run,
  `EM_UNCAPPED=1` unpaces a windowed one. Nothing the game computes depends
  on host time (newgame-control's tick log is byte-identical paced and
  unpaced); only the muted audio device drops what it is pushed faster than
  it pulls.

### EM_DIAG_DIGESTS=1: the diagnostic digests without the tick log

Added 2026-10-11 (PERFORMANCE.md "Progress" P4). The live draw modules'
digests of what they drew (src/game/em_diag.h lists them) are read only by
the scene tick log, so they are computed only when EM_AREA_CHANGE_LOG names
a file. EM_DIAG_DIGESTS=1 computes them without the log, to measure their
cost. Nothing drawn or played changes either way.

### EM_GS_TEX_COUNTERS=<file>: the GS frame's texture lookup counters

Added 2026-10-12 (PERFORMANCE.md "Progress" P8). The Original profile's GS
frame recorder writes one line per frame it hands to its workers: the
texture lookups (`texture_entry` in src/gs/em_gs_world.c), their hash
probes, hits and misses, the misses past the table's 1,024-entry end, the
texels the misses walk, the table resets, the entries held and the time of
the hits and misses (the columns are named in the file's first line and in
src/gs/em_gs_world.h). The counts are always kept; only the file and the
timing need the switch. Nothing recorded, drawn or played changes.

### EM_GS_Z_COUNTERS=<file>: the GS frame's pixel test counters

Added 2026-10-12 (PERFORMANCE.md "Progress" P12). The Original profile's GS
frame writes one line per frame it waits for, summed over its workers: the
texture samples taken (and the bilinear ones), the pixels the Z test
rejected (ZTST NEVER included) with the textured and textured bilinear ones
among them, the textured pixels DATE rejected, and the pixels drawn (the
columns are named in the file's first line and in src/gs/em_gs_world.h).
The counts are always kept (EmGs.pix, an add per sample and per rejected
pixel); only the file needs the switch. Nothing recorded, drawn or played
changes.

### EM_GS_TC_COUNTERS=<file>: the GS frame's decoded texture counters

Added 2026-10-15 (PERFORMANCE.md "Progress" P13). The Original profile's GS
frame writes one line per frame it waits for, summed over its workers: the
textured primitives drawn from a decoded copy and from memory (and of those,
the ones whose texture the same span draws into), the copies made and made
again after a write, the copies' texels dropped for room, whole-cache resets,
the rows and texels decoded, the samples taken from copies (and the bilinear
ones), and the largest number of decoded bytes a worker held (the columns
are named in the file's first line). The counts are always kept (EmGs.tcs);
only the file needs the switch. Nothing recorded, drawn or played changes.

### EM_GS_TEXCACHE=0: the GS frame without decoded texture copies

Added 2026-10-15 (PERFORMANCE.md "Progress" P13). The Original profile's GS
workers read every texel from GS memory and the CLUT buffer, as before the
decoded texture cache (GS_EXACT.md 4.8). The same bytes either way
(`make test-gs-world` compares the two); a comparison and measurement aid.

### EM_GS_GPU=1: the GPU GS model draws the frames (an experiment)

Off by default; the Original profile's default path is the CPU workers and
is unchanged. With `EM_GS_GPU=1` (macOS, and `make gs-gpu-replay` built:
the kernel library is `build/gs_gpu/em_gs_gpu.metallib` under the working
directory) each frame's parsed list is drawn by the Metal tile kernel
(src/gs/gpu, docs/GS_GPU_DESIGN.md section 18) into local memory shared with
the GPU: the same bytes as the CPU model. Proof: `make test-gs-gpu`, and a
run with this switch and `EM_GS_STREAM_DIR` dumps frames whose memory the
replay compares with the CPU model's. Without the library or a Metal device
the CPU workers draw and a line says so.

Since 2026-12-10 (docs/PERFORMANCE.md P30-P32) the frame is pipelined under
the switch: the game's thread parses the next frame and the model packs it
while the GPU draws the frame before, and every read of local memory (a
store image, a read-back, an upload, a CLUT load from a drawn page) still
waits for the GPU frame first, as it waits for the CPU workers. Two
diagnostics, neither changing a byte: `EM_GS_GPU_PACK_THREADS=<n>` (1..9,
default 2) sets the threads that fill the packed triangles' rows, and
`EM_GS_GPU_STATS=1` prints the model's mean times a frame (pack, upload,
encode, wait, GPU busy) every 1,000 frames and at the end.

Since 2026-12-12 (docs/PERFORMANCE.md P50) a frame's tail (a slot-1 stream
with glyph uploads: text on the screen) is parsed ahead under the switch:
the game's thread runs it through the parser as a parsed list at once, so
the next frame is parsed and packed while this one is drawn, and the worker
that ends the frame applies the tail's transfers and draws its spans in the
stream's order. Two developer switches, neither changing a byte:
`EM_GS_GPU_TAIL=0` runs every tail whole after its frame, as before, and
`EM_GS_GPU_TAIL_CHECK=1` (a proof switch, slow) also runs every tail parsed
ahead whole on a copy of the parser over a copy of the memory and compares
the two memories, CLUT buffers and contexts; it prints the count checked and
the count different at exit. With `EM_GS_GPU_STATS=1` the world prints the
tails handed, parsed ahead and drained.

### EM_GS_STREAM_DIR=<dir>: whole GS frames dumped for the GPU model's replay

Comparison only (em_gs_world.c; docs/GS_GPU_DESIGN.md section 18). Every
`EM_GS_STREAM_EVERY`-th frame the GS frame model draws (default 600, from
frame `EM_GS_STREAM_FIRST`, at most `EM_GS_STREAM_MAX` frames, default 16) is
written to `<dir>/k<frame>.gsstream`: the parser's registers at the frame's
start, the frame's head and ops, and the 4 MiB local memory before and
after. `build/gs_gpu_replay` (`make test-gs-gpu`) replays them through the
CPU model and the Metal tile kernel and compares the memories byte for
byte. A frame whose parse drew spans of its own (a CLUT load from them) is
passed over, unless `EM_GS_STREAM_ALL=1`: then it is written too, as
version 2 (its ops and the memory after are whole; the memory "before" is
taken after the parse drew its own spans, so `gs_gpu_replay` refuses it). That
is the port's GS register stream of any displayed world frame, for a
prim-by-prim comparison with the fork's GS dump (FINISH_LINE.md section 44):
the head (env, clear), then the ops in order (an env op sends the head's env
again) through the CPU model from "before" gives "after". A written frame's
tail (the slot-1 stream with transfers drawn after the kick: the message
glyph uploads and runs, `em_sgp_world_tail`) is appended as raw GIF data to
`k<seq>.gstail` beside it. The seq counts the GS frame's kicks, not chain
frames: find the frame by its memory after. The files are disc-derived: under `build/` only, never
committed. Nothing drawn changes.

### EM_GS_SPEC=0, EM_GS_SPEC_CHECK=1, EM_GS_SPEC_COUNTERS=<file>: the GS frame's specialized span loops

Added 2026-10-15 (PERFORMANCE.md "Progress" P14). The Original profile's GS
workers draw their most common states through dedicated loops (GS_EXACT.md
5.4). `EM_GS_SPEC=0` draws every primitive through the generic path, as
before the loops. `EM_GS_SPEC_CHECK=1` draws each primitive a loop takes by
the generic path too, puts its frame and Z words back, draws it by the loop
and compares the words and the pixel counters; a difference aborts with the
primitive's state (a developer check, and a slow one: the route to a01_00
took 233 s with it on a loaded machine, against 109 to 134 s without on a
quiet one). `EM_GS_SPEC_COUNTERS=<file>` writes one line per frame the GS frame
waits for, summed over its workers: the primitives and the drawn pixels of
each loop (textured sprites, textured triangles, untextured triangles), the
primitives checked, and all the pixels drawn (the columns are named in the
file's first line). The counts are always kept (EmGs.spc); only the file
needs the switch. The same bytes in every case (`make test-gs-world`
compares them); comparison and measurement aids.

### EM_GS_SIMD=0: the GS frame's span loops a pixel at a time

Added 2026-12-10 (PERFORMANCE.md "Progress" P25). The specialized span loops
draw four pixels at a time where the compiler has the vector layer
(src/gs/em_gs_simd.h: clang or GCC on arm64 and x86-64; GS_EXACT.md 5.5).
`EM_GS_SIMD=0` draws every pixel through the loops' scalar form, as before
P25. The same bytes either way (`make test-gs-simd` draws a random sweep
both ways and under `EM_GS_SPEC_CHECK=1`; `build/gs_cpu_replay` replays
dumped frames in each form against the live memory); a comparison and
measurement aid. `EM_GS_SPEC_CHECK=1` checks whichever form is on against
the generic path.

### EM_GS_BANDS=<n>, EM_GS_LIST=1, EM_GS_EARLY_PARSE=0, EM_GS_EARLY_OPS=<n>, EM_GS_LIST_COUNTERS=<file>: the GS frame's parse once

Added 2026-10-15 (PERFORMANCE.md "Progress" P15). With more than one
worker the Original profile's GS frame is parsed once into a list of spans
and drawn in bands of rows the workers take from a queue (GS_EXACT.md
section 9, "Workers and order"). `EM_GS_BANDS=<n>` (1..64, default 2) sets
the bands a worker in each segment. `EM_GS_LIST=1` makes one worker draw
the parsed list too (with one worker the frame is otherwise drawn
directly). `EM_GS_EARLY_PARSE=0` turns off the early parse (the next
frame's parse on the game's thread while the previous frame is drawn).
`EM_GS_EARLY_OPS=<n>` is a test switch: the early parse runs at every kick,
also with no frame being drawn, and hands over to the workers after n ops.
`EM_GS_LIST_COUNTERS=<file>` writes one line per parsed frame waited for:
the spans, segments, bands, splits, primitives, the band tasks' walks and
draws, the parse's time, the workers' waits, the frame's times, and (since
2026-10-16, P17, a column before the last two) the parse's CLUT loads from
pages the frame itself draws (the columns are named in the file's first
line and in src/gs/em_gs_world.h).
The same bytes in every case (`make test-gs-world` compares them);
comparison and measurement aids.

### EM_GS_THREADS=<n>, EM_GS_ONE_THREAD=1 / 0: the GS frame's workers

The Original profile's GS frame is drawn by worker threads; every count
draws the same bytes (`make test-gs-world`). Without a switch the count is
the host's (PERFORMANCE.md "Progress" P24, since 2026-12-10): 3 on an Apple
host with 4 or more performance cores; every core less two, at most 4, on
an Apple host with fewer (the iPhone Air: 4); the online processors less
two, at most 4, where the host names no core types; never fewer than one.
A single worker draws on its own thread, beside the game's, wherever a
second core exists. `EM_GS_THREADS=<n>` (1..16) sets the count;
`EM_GS_THREADS=1` alone draws the frame on the game's thread at the kick
(the tests' reference path). `EM_GS_ONE_THREAD=1` gives a single worker its
own thread also with `EM_GS_THREADS=1`, and `EM_GS_ONE_THREAD=0` keeps a
host default of one worker on the game's thread. Comparison and measurement
aids, not launcher options.

### EM_GS_TAIL=0: a world frame's tail on the game's thread

Added 2026-12-10 (PERFORMANCE.md "Progress" P21). A world frame whose
slot-1 packets hold transfers (the glyph uploads of a subtitle, a message
or a sight: GS_EXACT.md section 9, "Slot 1") hands that stream, the frame's
tail, to the frame's workers: the worker that ends the frame runs it on the
model that holds the GS registers and reads the field again, while the
game's thread goes on to the next frame. `EM_GS_TAIL=0` restores the order
before P21: the game's thread waits for the frame and runs the tail itself.
The same bytes either way (`make test-gs-world` compares the memory with 2,
3 and 8 workers both ways); a comparison and measurement aid. With one
worker on the caller's thread, and under `EM_GS_STREAM_DIR`, the tail always
runs on the game's thread.

### EM_IOP_TICK_PHASE=<half-lines>: the sound driver's tick phase (comparison only)

Added 2026-10-17 (user decision of 2026-10-17, "Align it for the video";
LAUNCHER_OPTIONS.md "Not launcher options"). The IOP stream backend runs
the sound driver's hard-timer tick every 128 half-lines (64 H-lines); no
capture records where that grid lies against the field, and the backend
puts its phase at 0 at its boot (IOP_STREAM.md "Timing"). The phase
decides in which field a lane-0 music refill request reaches the EE, and so
whether the read sequencer 001FA0D0 serves a refill before a voiced line's
read (IOP_STREAM.md "What it gives the live route with the switch on" item
3). `EM_IOP_TICK_PHASE=N` (decimal, 0..127) starts the grid N half-lines
into its period at the backend's boot (`em_iop_stream_set_tick_phase`):
every driver tick comes N half-lines earlier against the fields; the
fields, the half-line clock, the SPU2 samples and the drive model do not
move (`make test-iop-stream` checks it). The value is read once in
`em_stream_live_boot`, which writes a `stream lanes: IOP tick phase N
half-lines` line to stderr; a malformed value or one of 128 or more stops
the boot. Unset (the default) changes nothing: the level smokes' tick logs
and present logs are byte-identical to the build without the switch, and
newgame-control gives 9.599849.

It exists to line the port's sound driver up with one recorded PCSX2 run
for a comparison video (the decomp's `tools/video_compare` passes it with
`--iop-tick-phase N`), the same kind of alignment as the PS2 side's
`--fork-title-delay`; it is not a player or launcher option, and the
Original profile never sets it. Fitted 2026-10-17 to the demo_level_1018
fork pass (with `EM_PS2_DISC_DRIVE_TIMING=1`; IOP_STREAM.md item 3 has the
sweep and the residual): 68 for the native playback of that recording (the
video's pass), 104 for the level smoke's own run. The value counts from
the backend's boot, so it depends on the fields spent before the level (the
playback's movie skips take 204 fields fewer than the smoke fixture's,
which moves it by 13 x 204 mod 128 = 92 half-lines). A value fitted to one
fork run is that run's: on a PS2 the phase follows the time since the
driver armed its timer.

Since 2026-11-19 (lane PORT-SFX-PHASE) the grid is the SFX side's too: one
IOP driver timer runs the SFX and the stream commands (SFX_SEQUENCER.md
"Where the driver runs"), so the switch moves both.

### EM_IOP_TICK_ALIGN=<counter>:<half-lines>[,...]: the IOP driver's tick where a capture measured it (comparison only)

Added 2026-11-19 (lane PORT-SFX-PHASE; the kind of comparison aid the user's
decision of 2026-10-17, "Align it for the video", made for
`EM_IOP_TICK_PHASE`; LAUNCHER_OPTIONS.md "Not launcher options"). The
original's captures of the guided takes run on the PCSX2 fork, whose IOP
driver ticks every 127.998 half-lines (not 128) with wake-ups spread over
about 14 half-lines: its tick phase against the field drifts through a
whole period every ~14,500 fields (SOUND_SECOND_HALF.md 5.1), so no boot
phase (`EM_IOP_TICK_PHASE`) holds for a whole run. Each entry, at the
replay tick before the recording's main-loop counter `<counter>` (the
input playback EM_INPUT_PLAY or a pad script with EM_START_AT_COUNTER0),
moves the driver tick grid (the stream backend and the SFX side: one
timer) so that the next field's first tick comes `<half-lines>` (1..128)
after its exchange (`em_iop_stream_align_next_tick`). The values come from
the window's `tools/capture_sound_original.py --iop-ticks` capture through
`tools/iop_tick_align.py` (the fitted tick against the RPC 0x64 call, an
entry every 150 counters); `tools/watch_takes.py` and
`tools/guided_chain.py` pass them with `--iop-align` next to `--snd-dump`.
Each applied entry writes a `startup: EM_IOP_TICK_ALIGN:` line. Unset (the
default) nothing is read or changed; the Original profile and the launcher
never set it.

### EM_PS2_DRIVE_REPLAY=<file>: the recorded seek time per read (comparison only)

Added 2026-10-19 (user decision of 2026-10-19, "Comparison-only replay";
LAUNCHER_OPTIONS.md "Not launcher options"). Under the PS2 disc-drive timing
switch the drive model serves one seek time per distance class
(IOP_STREAM.md "Drive model"); in the fork recordings the PS2 drive's far
seeks take 6 or 7 fields read by read, with no pattern a capture records,
so a level-2 comparison against a recording can only follow it read for
read with the recording's own values. `EM_PS2_DRIVE_REPLAY=<file>` names a
table of lines `counter sector count fields` (the recording's main-loop
counter 0x70003B64 in the field the read was issued, its sector and count,
and the fields its seek took), in counter order, and anchor lines
`@ <phase> <counter>` (the recording's counter at that phase's row 0).
When the level smoke aligns an anchored phase at its recorded row 0
(`em_stream_live_drive_replay_anchor`), the run's counter is mapped onto
the recording's from there; a read then takes the fields of the entry with
its sector and count whose counter is nearest within 2
(`EM_IOP_REPLAY_WINDOW`; each entry serves one read), and every other read
takes the model. It needs `EM_PS2_DISC_DRIVE_TIMING=1`; a missing or
malformed file, or the timing switch off, stops the boot. The file is read
once in `em_stream_live_boot` (a `stream lanes: drive replay of N recorded
reads, M anchors` line on stderr), and the run's `stream drive: replay:`
line counts the reads served, those served off the recording's counter,
and the reads inside the recorded span that found no entry (the first
eight listed with the entries not taken). Lines `L counter file sector
sectors busy` are the screen-module loader's reads (2026-10-20): read
once at the loader's boot (a `module loader replay:` line on stderr), they
give a bank load's reads the fork recording's busy polls (IOP_STREAM.md
"Drive replay", MODULE_LOADER.md 1.7); `tools/drive_replay.py` derives
them from the fork traces. Lines `B counter end calls answers` (2026-11-19)
are a guided take's area loads' sound-bank transfers: handed to
`em_sound_bank` when the bank is bound, a load begun within 2 counters of an
entry with its record count answers its SIF DMA status and IOP
acknowledgement queries as the fork did (IOP_STREAM.md "The sound-bank
transfer's recorded answers"; the run's `stream drive: bank replay:` line).

The tables are recorded on the fork from the user's own disc by
`tools/record_drive_replay.py` (hidden, under the run lock, through the
decomp's `tools/route_capture.py`) into ignored `build/drive_replay/`;
they are disc-derived timing data and never committed.
`tools/test_level_smoke_area01.py` merges the tables of the phases it runs
(`tools/drive_replay.py`) and runs with the replay by default
(`--no-drive-replay` without; `--strict-drive-replay` also fails on a read
inside the recorded span with no entry). Claude's guided takes (2026-11-18,
IOP_STREAM.md "Guided takes"): `tools/record_drive_replay_guided.py` records
one table per kept take, keyed by take.rec's own counter, and needs no anchor
lines: the input playback (`EM_INPUT_PLAY`, em_replay.c) maps the run's
counter onto the recording's on every tick it plays
(`em_stream_live_drive_replay_align`), and `EM_START_AT_COUNTER0` does the same
for `EM_START_AT`'s script frames; `tools/watch_takes.py` uses the tables by
default (`--no-drive-replay` without) and `tools/guided_chain.py` with
`--drive-replay`. A playback that ends prints the run's `stream drive:` lines.
Unset (the default) changes
nothing: the first-level smokes' tick logs are byte-identical to the build
without the switch, and newgame-control gives 9.599849. It is not a player
or launcher option, and the Original profile never sets it.

### EM_SPU2_OUTPUT_TEST=voice: the experimental dry SFX voice bus (comparison only)

Added with the SPU2 output model (SPU2_OUTPUT.md; recorded here
2026-10-29). Unset, or any value other than `voice`, changes nothing:
`em_spu2_output_render` (`src/game/em_spu2_output.c`) delegates to the
established SFX renderer, and the PCM and the driver record are
byte-identical to the build without the switch (`make test-spu2-output`
checks unset and an unknown value; newgame-control gives 9.599849).
`voice` writes `spu2 output: experimental dry voice bus; core/stream output
unverified` to stderr and adds the pre-core dry voice sum of the public DSP
model in place of the SFX mix; the legacy renderer still advances the
commands, sequencer, timing, envelopes and status replies, so nothing the
game computes changes. It is not an SPU2 output profile: no reverb, master
volume, core routing or stream voices, and no waveform certification. It
aborts on an output rate other than 48 kHz or on noise routing. The value
is read at the first render and again whenever the render clock restarts.
It is not a player or launcher option, and the Original profile never sets
it.

## New Game, Continue and music

- The title's New Game takes the original route: `func_001AC070` state 4
  reinstalls `func_001ACEC0` with `D_00275BE0=0`, so `001AD230` runs
  `func_001AF2C0`, and `001AD360` commits area 0x0B / sub 0 / entry 0. After
  a death there is no separate prompt: 001ADF00 installs the same title flow
  001AC070 again (D_00275BDC = 1: the menu opens with the cursor on its
  second entry), and its New Game is the same state 4
  (`em_game_reinstall_new_001AC070`; DAMAGE.md section 6). The old
  Continue values (75/60/4/120/4-6) and the port's own Continue task are
  removed.
  Continue now restarts in AREA11 wherever the player died. The memset
  clears event byte `D_00810791` (`D_00810758[0x39]`), and the opening
  controller 00823E80 skips its script only when that byte is 0xFF
  (`001BA1C0(.., 0x39)` in its state 1); it does not read `D_00810811`. So
  the rebuilt area should replay the opening, but that is inferred from the
  instructions: no original Continue has been captured.
  `tools/test_continue_reset_reference.py` runs `001AF2C0` on captured AREA11
  RAM and compares 11 mirrored `EmGameState` fields. `em_pickup_reset` now
  applies the inventory seeds (item counts 0/5/7/0x17 = 1, 0x10 = 2, magazine
  packs 2, primary 0xFF), and the same test compares them, with item counts
  0x00..0x3F and the other em_pickup fields, against the executed original.
  `CA5`/`CA7` (5/7) and `D20..D23` (1) are not mirrored by any port module
  yet. Continue resets only these
  mirrored fields (plus the death/prompt state and the pickup table); unlike
  New Game it does not memset the whole native game state, so other port
  state (for example the legacy director's per-beat transient) carries over.
  The D2 progress region (the director step `D_00810813`, the key bytes
  `D_00810CC3`, `D_00810707` and the other migrated bytes) is cleared by
  `em_scene_progress_reset_001AF2C0` on both paths.
  The `001AD360` step 0 stream stop (`001FABB0`) is mirrored with
  `em_bgm_stop(0)`. Not mirrored yet: the `001D1EF0` calls in steps 0-2 and
  the step 1 E900 movie request (Continue does not replay E900).
- `D_00810811` is the opening-complete byte (`g.opening_complete`), not a
  battery flag. The opening controller 00823E80 stores 0xFF there at
  0x00823F74..80, when script 0x828FC0 ends. The same test executes that
  slice. The fabricated `battery_terminal` examine path, the `battery`
  pickup marker, the type-0x11 take hook in `em_pickup.c` and
  `em_game_set_battery` / `em_game_has_battery` have been removed.
- No music starts from scene data. The manifest `bgm` line is ignored.
  Original area music is chosen by `001FAE70` from `D_008106C8` bits 8..15;
  the AREA11 captures give cue 25. `anim_frame_top_b` state 0 calls
  `001FAE70(1)` at area entry. The opening controller stops streams when its
  script starts and resumes cue 25 at the end. The area-entry call is bound
  (with the room move's `001FAE70(0)`; RAND_ORDER.md section 2): it draws
  the first `rand()` after New Game and issues cue 25's read, which the
  opening's prefill then waits for, as in the original. Every other stream call runs on the original stream lanes
  since WP-8b (em_stream_live over em_stream_lanes_original and the IOP
  backend em_iop_stream; STREAM_LANES.md, IOP_STREAM.md): the status
  close's `001FAE70(1)` (0x1AE040 state 5), the stream stop `001FABB0` at
  the status open and at 001AD360 step 0, the `00119828` IOP commands 0x16
  of `001FBC50` and `001FC280` (the driver's effect-return volume, kept but
  inaudible without SPU2 reverb), and `001FAE70`'s infected override
  (cue 0x18, exported). The former `EM_BGM` debug override is gone.

## Remaining fidelity work

The first-level checkpoint remains under comparison. Exact face initial state,
whole-game random ordering, snowfall, other scenery behavior, lighting/materials
and ordinary player animation need further work. The old direct-to-control opening and fabricated
battery pickup were incorrect and have been removed from the normal path.
Existing later traversal cutscenes and Game Over presentation still contain
approximations and must not be treated as original behavior.

The previous “grate” was the original static switch panel. Its invented blocker
and slide have been removed; the elevator body and two indicator meshes now use
the original resource bindings. Roger's body was also mislabeled as a battery
console, so that false pickup/examine placement has been removed. See
docs/OPENING_SCENERY.md. The current status of the first level's owners
(the panel, the weather node 001E55F0 and the snow among them, all live) is
in docs/FIRST_LEVEL_AUDIT.md and docs/FIRST_LEVEL_CENSUS.md.

The title audio sequencer preserves the original events, waits, pitches and
sample data, but its current dry mixer does not reproduce SPU2 ADSR, Gaussian
interpolation, reverb or hardware voice allocation. The memory cards are the
host directories data/memcard/slot1 and slot2 (em_memcard, docs/OPTIONS.md
section 5): the boot's card check creates them, and the card screen's GetInfo /
Sync answer from them; loading a game reads the card's files
(docs/SAVE_GAME.md section 6), saving one is not bound yet. Load Game runs the original
memory-card screen after a death (docs/OPTIONS.md section 4.3) and on the
boot's title (on the title's own binding, docs/SAVE_GAME.md section 6.4). The title's
attract demo (001AC070 state 3) runs 001ACA20 on the recorded pads of module 0x36
(docs/ATTRACT_DEMO.md): all three demos (AREA06, AREA13 entry 8, AREA03 sub 1) are
live and equal to the original's capture on all 3600 records each.
`EM_STARTUP_TEST=attract` (`make test-attract-demo`) idles into demo 0 and compares
it with the original's capture. The Option service remains pending
rather than manufacturing an outcome. Windows/Linux movie backends and
other existing gameplay approximations also remain unfinished.
