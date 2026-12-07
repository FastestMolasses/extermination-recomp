# Disc-only asset export

Every export step must run from the player's own disc alone, with no PCSX2
capture (user, 2026-12-07). Each lane documents its steps under its own heading;
the lead merges them.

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

## disc-spu2

Step `spu2_effects` (`tools/export_spu2_effects.py`, outputs
`assets/spu2/effects.emrv` + `.json`; runtime `src/game/em_spu2_effects.c`).

**What it needs.** The export runs the original SNDN2DRV command dispatcher
(module offset 0x634) for the effect commands 0x14/0x15/0x16, which calls
LIBSD's set-param, set-address and set-effect-attribute exports (slots 5, 9,
23) through the driver's import stubs; LIBSD's code and its static tables
compute the tap addresses and coefficients. It used to take both modules from
the IOP RAM of the reference save state `s87/route/00_panel_no_battery`.

**Disc path.** `tools/iop_disc_image.py` loads `/IRX/LIBSD.IRX` and
`/IRX/SNDN2DRV.IRX` from the disc into an otherwise zero 2 MB IOP image: the
one loadable segment of each, relocated (R_MIPS_32/26/HI16/LO16; a HI16
takes its carry from the next LO16 of its table), BSS zeroed, and every
driver `libsd` import stub linked to slot N of LIBSD's export table. Imports
of modules that are not loaded (intrman, sifcmd, sifman, sysclib, thbase,
timrman, loadcore, stdio) stay unlinked; the tool asserts the run never
fetches one. No module init runs: nothing the effect path reads is written
by LIBSD's or the driver's init (measured, below).

**Measured footprint** (`iop_disc_image.Footprint`: every fetched
instruction byte, and every RAM byte read before the same run wrote it, the
stack included; 21 runs: the init configuration and 2 cores x 10 modes):
LIBSD 2184 code bytes and 736 data bytes (its read-only and initialized
static tables), SNDN2DRV 400 code bytes (dispatcher, handlers, three linked
stubs) and 12 read-only data bytes, plus 8 stack bytes (next paragraph).
The LIBSD state words that differ between the disc image and the capture
(its effect-attribute copies, core attributes, init flag: all in .data/.bss
that init or earlier calls write) are written by each run before it reads
them, so they are not in the footprint. The driver's queue words that differ
are not read.

**Stack residue (pinned).** For the echo and delay modes (7, 8) LIBSD reads
the delay and feedback words of the attribute block the driver hands it, and
the driver never writes them on this path: their value is old stack contents.
In the interpreter the block lies at 0x1FEFB4 (0x4C below its stack top),
and the capture holds 0x00000000 and 0x000191F0 there. Changing either word
changes records 7, 8, 17 and 18 (tested with several values). The exporter
pins the capture's two words (`STACK_RESIDUE`) so the disc path reproduces
today's file. These numbers describe the interpreter over that capture, not
the PS2's driver-thread stack; what those four rows should hold on the real
machine is open (the game's own init uses mode 4; a sequence can select any
mode through command 0x15).

**Load addresses.** The image uses the capture's bases (LIBSD 0x51C30,
SNDN2DRV 0x56330, `iop_disc_image.CAPTURE_BASES`, numbers only) so the
capture checks compare at the same addresses. The records do not depend on
them: every run also builds the image at LIBSD 0x1A0000 / SNDN2DRV 0x100010
(order swapped, different HI16 carries) and asserts identical records; a
scratch sweep of four base pairs gave identical records as well.

**Capture checks (when the capture exists, unchanged outputs).** The capture
path runs as before and then: (1) every .text and .rodata word of both
modules outside the import/export tables equals the capture (1298 relocated
words among them; a mutant relocator without the HI16 carry fails 119 driver
words); (2) all 13 linked import stubs equal the capture; (3) the disc image
(with the pinned residue) equals the capture on every footprint byte of the
capture run; (4) both runs give identical records and JSON rows. `--disc`
forces the disc path while the capture exists.

**Header digest.** Bytes 64..95 of the EMRV header name the reference state:
sha256 of its IOP RAM. Without the capture the exporter writes the same value
from the committed constant `REFERENCE_IOP_SHA256` (a hash, not disc data).
The runtime only requires the field to be non-zero
(`em_spu2_effects.c`), so the header format is unchanged.

**Proof (sandbox decomp without `build/`).** `effects.emrv` byte-identical to
the capture path's; `effects.json` identical except `method` ("original
SNDN2DRV dispatcher and LIBSD, loaded from the disc" instead of "... captured
resident LIBSD"). Nothing in `src/` reads the JSON.

## disc-sfx

Steps: `area00_sfx`, `area01_sfx`, `area02_sfx`, `area04_sfx`, `area06_sfx`,
`area13_sfx`, `area19_sfx`, `area22_sfx`, `sfx_registry`, `sfx_registry_final`
(commands unchanged). The game reads only `assets/sfx/sfx_registry.emsr`; the
per-area `banks.json` and `*_banks.bin` are checks or inputs of the registry
(`export_sfx_registry.area19_bindings` reads AREA19's `banks.json`).

**The rule.** Which banks an area registers used to be read from the sound
driver's tables in recorded RAM. In all 35 recorded scopes (every area and
sub the registry covers) one rule holds and needs only the disc:

- group 1 = the global container's type-1 rows, in order;
- groups 2 and 4 = the area container's type-2 and type-4 rows, in order (the
  streaming loader appends each container entry to the group named by the
  bank's type);
- group 3 slot 0 is never registered (its header has no SShd magic), and a few
  scopes keep stale group-4 handles of the previous area whose headers lie in
  other data: those slots are refused.

The area container is upload section 0 of the sub's descriptor (the nested
block when the top descriptor has one, else the flat top descriptor), read
from the disc image's INDEX.IDX sector and the extracted block files
(`tools/sfx_disc_rule.py`, one generic reader for all areas; its bytes equal
every installed `*_banks.bin`).

**Committed facts (`tools/sfx_disc_facts.json`, 13 KB).** Strings and numbers
only: per scope the refused slots with their handle and the registry's
reason wording (which carries the header address the driver saw), the
container's registry name, and the provenance string the registry JSON
prints. These are run-time facts of the original, not derivable from the
disc; they were recorded from the capture runs. The provenance strings still
read "captures (D_00281D50/D_0027C6C0)" because that is how the table was
established; the disc runs reproduce them so the JSON stays identical.

**Capture checks (unchanged outputs when captures exist).** The capture path
runs exactly as before and then asserts, for every scope it binds (the ten
steps and all 26 middle scopes of `sfx_registry`), that the disc rule's
binding equals what the captures bound and that the facts table equals the
captures' refused slots, handles and wording (`sfx_disc_rule.check`,
`check_why`). `area19_bindings` additionally checks the `banks.json` it reads
against the rule. A scope missing from the table stops with a message. Without
captures each exporter prints that its binding comes from the disc rule;
`sfx_registry` takes `mid_bindings_disc` when the decomp tree has no
`build/*/*/*/eeMemory.bin`; if `area19s1`'s `banks.json` is absent
(that step needs captures) AREA19 sub 1 is bound from the rule.
`export_area19_sfx` skips its pinned-capture-name check when there are none.
`export_sfx_registry.load_decomp_module` points the decomp's
`gen_sfx_registry.BOOT_ELF` at `config/SCUS_971.12` when `elf/` is absent.

**Proof (sandbox decomp without `build/`, outputs of the ten steps deleted,
all ten run in order, rc 0).** Every binary output (`*_banks.bin`,
`sfx_registry.emsr`, ten of them per area and the two final registries) is
byte-identical to the capture-built files, as are all `sfx_registry.json`
except `area04` and `area22` (the installed copies there predate the current
exporter; the current exporter run with captures gives the same bytes as the
disc run). `banks.json` differs only in `captures` (empty) and `slots`
(per-capture handle/header/SPU addresses, empty): the bank bindings, refusals,
container hashes, states and registry hash are identical. Nothing in `src/`
reads these reports. With captures present, all ten steps reproduce the
installed files (same two JSON exceptions) with every assertion passing.

## disc-foundation

The shared base for the later lanes: the EE RAM that the load of any (area, sub) leaves,
rebuilt from the disc. Any pipeline that reads a capture's `.ram` can use it instead.

### The model (`tools/export_disc_textures_gs.py` ResourceTable, `tools/disc_capture.py`)

The boot, title and New Game steps are unchanged from DISC_TEXTURES.md 9.1. They end
with module 3 at D_0028A738 and D_0028A73C = 0x13351C0. The area load, 001FFCD0, works
on INDEX.IDX sector area + 4, which it reads into D_00289BC0:

- **Flat area** (hdr[0x18] = 0; areas 11, 13, 14, 17, 18, 20, 21, 22):
  - state 4: 001FF590(0xAB, 0) reads entry 0, the sound bank, to D_0028A73C. 001FB370
    then moves D_0028A73C to its `bank_end`.
  - The resident region is placed at D_0028A73C, and its pointer words are
    D_0028A73C + offset.
  - D_0028A740 = D_0028A744 = D_0028A748 = the resident end.
- **Nested area** (areas 0-4, 6-8, 15, 16, 19): the top block has no bank (hdr[0x0C] = 0).
  - Its resident region is placed at D_0028A73C, and D_0028A740 = its end.
  - States 8 to 11 repeat these steps for the block at D_00289BC0 + 0x100 + 0x70 * sub,
    starting from D_0028A740:
    - its bank moves D_0028A740 to `bank_end`;
    - its resident region and pointer words come from there;
    - D_0028A744 = D_0028A748 = its end.
- **D_0028A73C grows with play.** No caller moves it back, so the bank header of every
  flat area visited stays allocated. Examples:
  - New Game into AREA11: 0x1335F40;
  - after AREA22: 0x1337500;
  - after AREA13: 0x133A640.

  So one area loads at different addresses after different routes. `ResourceTable(disc,
  area, sub, cursor73c)` takes D_0028A73C as the load leaves it. For a flat area it gets
  the value entering the load by inverting `bank_end` (all these cursors are 0x40-aligned).
- **The overlay** (states 0 and 1):
  - 00200780 reads the file that D_0028A3C0[area] names (the ELF's D_00264E40 name,
    `extract/OVERLAY/AREAnn.BIN`) whole into D_00275304[0] = 0x823500.
  - 002009E0 then zeroes header +0x14 bytes after the file (the bss).
- **The area bytes:**
  - state 3 latches D_00810703 = area;
  - state 7 sets D_00810704 = sub, or clears D_00810701 / D_00810704 for a flat area.
  - D_00810702 (the entry) is the caller's, so DiscCapture takes it as a parameter
    (default 0).

`DiscCapture(area, sub=0, cursor73c=None, entry=0, profile=None)` has the interface of
`export_area01_common.Capture` (`.path` = None, `.name`, `.ram`, `.spad` = None, `.gs` =
None, `.area`), plus `.disc = True`, `.table` (the ResourceTable), `.overlay` and
`.ranges`.

`.ranges` lists (label, lo, hi, kind) for what each byte last received:

- **Claimed kinds:**
  - `resident`: modules 0, 0x1B, 0x1C and 3, and the area's top and sub blocks;
  - `bank`: each area sound bank's header, `[read address, bank_end)` of entry 0;
  - `table`: D_0028A490[0..0xAF);
  - `area`: D_00810700 / 01 / 03 / 04;
  - `descriptor`: D_00289BC0, 0x800 bytes;
  - `overlay`: the file.
- **Background, with no claim:**
  - `elf`: the load segment as loaded;
  - `overlay-bss`: zeroed;
  - `title`: module 1 at 0x01800000;
  - `entry`: D_00810702.

`DiscCapture.write(path)` writes it as an eeMemory.bin under an ignored build/ for tools
that take a path. Run the check with `python3 tools/disc_capture.py verify [--area N --sub
S] [--json out]`. It takes about 10 s over all captures.

### Proof (2026-12-07, every capture under the decomp's build/)

The check covers 724 eeMemory.bin captures in 60 load states, grouped by area, sub and
D_0028A73C. D_00810703 identifies the loaded area. The sub is D_00810701 while
D_00810700 still names that area, because a sub change through 00200360 leaves
D_00810704 behind. One capture is refused: its area bytes are 0xFF, so no area is loaded.

- **Pointer words and cursors.** 660 of 724 captures hold every word the model writes
  (boot modules, area top and sub lists, all six cursors) exactly.
  - In the other 64, only D_0028A748 differs, always by +0x580 (61 captures): a later
    allocation from D_0028A748, which 001FF830 uses for most module ids (not traced to
    one caller).
  - The three attract-demo captures also differ in D_0028A744.
  - Words that no modelled load writes but an earlier area left are `table-history`; the
    image leaves them 0.
- **Resident regions** (10.9 GB compared). Every differing byte has a known cause:
  - **Area regions.** 2,987,617 bytes lie inside the cell directory *D_0028A5A8: the hulls
    that 001A2370 re-transforms at run time (AREA01_ASSETS.md). Another 2,652,306 bytes lie
    under a kind-1 module that 001FF830 loaded later at 0x01800000 (its header is the
    sector in D_00289BC0, and the bytes lie within its block size). No other byte differs.
  - **Module 0.** The only differences, 23,624 bytes, lie inside its slot-5 sound bank
    header (0xB2C800..0xB319C0).
  - **Module 0x1B.** The same 2,556 bytes differ in all 724 captures, with the same values,
    inside slot 0x37's file. They are runs of 8 to 12 bytes at a 0x40 stride, and RAM
    holds zeros where the disc holds non-zero words: a rewrite after the boot load that
    the model does not run (the writer is not identified).
  - Modules 0x1C and 3: no byte differs.
- **Area bank headers.** 6,626 bytes differ, and every sampled one is 0x00 in the disc
  bytes and 0x40 in RAM (a flag set at run time).
- **Descriptor buffer.** All 345 captures whose buffer still holds the area sector are
  byte-equal. In 379 captures a later read reused the buffer.
- **Overlay.** The text is byte-equal in all 724 captures. 14,721 bytes differ, all in
  the data part (the words that the scripts and owners rewrite).
- **Area bytes.** 719 of 724 captures match. In the other 5, D_00810700 already names
  the next area before its load ran (D_00810703 is still the old one).

### The pinned table (`tools/disc_cursors.json`)

`tools/disc_cursors.py derive` writes the table and needs the captures. It runs each
profile of `tools/level_asset_profiles.SUBS` in its own process and records D_0028A73C
of the first capture that `configure(profile, sub).captures()` returns. That capture
builds the load map. In every profile all captures agree.

The keys are `"<area>.<sub>"`, with one entry per profile and a `default`. Each entry
holds the hex cursor, the capture folder name and the count. Values:

| D_0028A73C | Area.sub (profile) |
|---|---|
| 0x1335F40 | 00.0, 00.1, 01.0, 02.0, 02.1, 04.0, 11.0 (New Game, from ResourceTable) |
| 0x1337500 | 06.0, 22.0 |
| 0x133A640 | 13.0 (13), 19.0 (19) |
| 0x133C1C0 | 03.x, 07.x, 08.x, 15.x, 00.2, 02.2, 04.1, 13.0 (13x), 19.0 (19x), 19.1 |
| 0x133D400 | 14.0 |
| 0x1343980 | 18.0 |
| 0x1348F80 | 17.0 |
| 0x134B2C0 | 01.1, 06.1, 16.x |
| 0x1350880 | 20.0 |
| 0x1351F80 | 21.0 |

`pinned_cursor(area, sub, profile=None)` reads the table. A missing area/sub or
profile stops with an error; there is no guess.

### AREA01 sub 0 on the disc alone

`export_area01_common.captures()` returns `[DiscCapture(1, 0, pinned)]` in two cases:
when the decomp has no AREA01 capture, or when `EM_DISC_ONLY=1` is set (which forces the
disc path beside the captures). In that case it prints a line saying the RAM checks are
skipped.

- `have_captures()` reports which path is in use.
- `recorded(caps)` is the list the checks run over: empty for the disc image.

The level and tables exporters keep every check unchanged when captures exist. They take
the pointer words from `caps[0]`:

- D_0028A598, D_0028A59C, D_0028A5A0, D_0028A5A4 and D_0028A5A8 come from the model.
- The cell directory address is D_0028A5A8, checked against scratchpad 0x70003250 in
  each capture.

These checks are skipped without captures:

- the load-map comparison;
- the display-list kicks;
- the grid ids;
- the GS freezes;
- the cell hulls (001A2370);
- the collision `--verify-ram`;
- the background;
- the ctx room block.

The checks were run on a sandbox decomp with no build/: the extract, the ELF and the ISO
only. Steps `area01_level` and `area01_tables` ran there (rc 0, about 2 s and 0.2 s):

- **area01_level:** 29 of 30 outputs are byte-identical to main's assets, including:
  - all 12 zone EMDLs and their .gsmat.json;
  - `area01.emcl` and `area01_cells.bin`;
  - `scene.txt`;
  - `static_bank.emsc` and `dynamic_objects.emsc`, which hold load addresses.

  `level/level.json` differs only in these fields:
  - verification results: `load_map_bytes_equal`, `descriptor_buffer`, `kicks`,
    `distinct_level_refs`, `textures.texture_comparisons_with_captures`,
    `static_bank.grid` (null), `cells.captures`, `cells.moved_uids`, `collision.log`
    (the verified lines), `background`, `ctx_room_block`;
  - the new field `ram_source`.
- **area01_tables:** 7 of 9 outputs are byte-identical, including `world_models.emwm`
  (its header holds the table address). `tables.json` differs only in fields that name
  captures or verification results:
  - `captures`, `ram_source`;
  - `roster.captures`, `roster.ambiguous_sources`, `spawn.captures`;
  - `scripts.run_time_words`, `overlay_data.run_time_words`;
  - `messages.captures_equal`, `world_models.verified`.

  `world_models.json` differs only in `verified` and each model's
  `captured_behaviours` / `record_params_of_those_behaviours`.

Nothing in src/ reads these three JSON files. The command lines in
tools/asset_exporters.json are unchanged.

With the captures present, both steps give the same outputs as before. The one
difference is that level.json's collision log now names the decomp at its current path.

### How other area pipelines use it

An `export_areaNN_common.configure(...)` whose `captures()` returns recorded frames can
fall back the way AREA01's does:

```python
if disc_only():                         # no capture_paths(), or EM_DISC_ONLY=1
    import disc_capture as DC
    return [DC.DiscCapture(AREA, SUB, DC.pinned_cursor(AREA, SUB, profile))]
```

In the same module:

- Run every RAM comparison over `recorded(caps)`.
- Read pointer words from `caps[0].ram` (the model's words).
- Never read run-time state (actor pools, display lists, scratchpad, GS) from a
  DiscCapture. `.spad` and `.gs` are None so that such a read fails loudly.

A pipeline needs these per profile:

- **Area and sub.**
- **The profile name**, for the cursor. The same area after a different route is a
  different row.
- **The entry byte D_00810702**, if the pipeline reads it.

Not modelled (the lanes that need them build on this):

- **GS memory:** `FirstLevel.world(area, sub)` replays the uploads.
- **The scratchpad.**
- **Anything the game writes after the load:** cell hulls, pools, records, overlay
  data, and the module 0x1B slot 0x37 rewrite above.
- **Kind-1 page modules at 0x01800000.**

## disc-shadows

Four steps run from the disc alone with byte-identical binary outputs: `area01_shadow_receivers`,
`player_hull`, `player_model_variants`, `status_coat` (commands unchanged).

- `area01_shadow_receivers`: the bank pointer is the cursor plus a descriptor offset, so the
  `DiscCapture` fallback of `export_area01_common.captures()` gives the same `.emsr`. The RAM comparison
  loop runs over `recorded(caps)` only.
- `player_hull`: data from the chunk 27 resource file; the address 0xD1B9C0 is now asserted equal to
  `ResourceTable(Disc()).words[0x3A]`; the AREA00 RAM check is optional.
- `player_model_variants`: addresses were already the disc table's; the snapshot check is optional.
- `status_coat`: texels come from the capture's `gs.bin` when present. Otherwise (or with
  `EM_DISC_ONLY=1`) from `FirstLevel.world(11, 0, 0, 1)` frozen to
  `build/status_models_export/gs_coat.bin`, after checking every TEX0 of the model reads only blocks a
  disc upload writes. The 42 textures decode identically.

With captures present the checks run as before. `EM_DISC_ONLY=1` skips the recordings in all four.

Proof (sandbox decomp without `build/`, main's assets cloned, the ten outputs deleted): every `.emsr`,
`.emom`, `.emdl`, `.emsk` byte-identical. JSON differences (nothing in `src/` reads them):
`area01_shadow_receivers.json` `captures` 16 -> 0 and `compared_bytes` 43539456 -> 0;
`player_model_variants.json` `snapshots` lists the checked recordings, `[]` without. A run with captures
reproduces both JSON files exactly.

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

## disc-areas-a

The level and table exports of AREA00, AREA02, AREA04, AREA06 and AREA22 run from the
disc alone, on the base of "disc-foundation". The steps and their commands are unchanged.

### What changed

- **`tools/area_disc.py`** holds the two shared helpers:
  - `disc_only(paths)` is true when none of the area's capture folders exists, or when
    `EM_DISC_ONLY=1`.
  - `disc_capture(C, profile)` returns `[DiscCapture(C.AREA, C.SUB, pinned cursor)]`, checks
    that the overlay lies at the arena, and prints that the RAM checks are skipped.
- **`export_area00/02/04/06/22_common.py`** gained `no_captures()`. `captures()` then returns
  the disc image, and `all_captures()` returns `[]` (so the sub proof, the spawn rows and the
  other per-capture loops run over nothing).
- **The level and tables tools** take pointer words from `caps[0].ram` (the model's words)
  and run every RAM comparison over `C.recorded(caps)`. Gated without captures:
  - the load-map comparison, the display-list kicks and the grid ids;
  - the GS-freeze texture compare (the gs.bin files are not needed);
  - the cell hulls and flag calls (0019C6F0 / 001A2370 over scratchpad), the collision
    `--verify-ram`, the background, the ctx room block and the drum rows;
  - the roster, spawn, door, script and overlay-data comparisons, the message-bank compare
    and the world-model binding.
- The output bytes come from the disc as before. The capture contributed only addresses:
  `static_bank.emsc`, `dynamic_objects.emsc` and `world_models.emwm` now take them from the
  pinned cursor.
- **Cursors used** (`tools/disc_cursors.json`, nothing added): profile `00` (both subs),
  `02` (both subs), `04`, all 0x1335F40; `06` and `22`, 0x1337500.
- **AREA02 sub 1** has no area message bank. The disc load leaves D_0028A594 = 0 (the
  recorded value is a stale cursor), so the tool writes no `message_data.emmd` for the sub and
  records `refused`, as the recorded run does.
- **`loaded_sub_proof.json`** (AREA02, AREA04, AREA06) is a capture comparison. Without
  captures it is written as `{}`.
- With captures present (the real decomp) the steps run every check as before. The only
  differences are the new `ram_source` field and, in the collision log, the decomp path.

### Proof (2026-12-07)

Sandbox: the decomp without `build/` (extract, ELF, ISO), main's assets cloned, only the
step outputs deleted, the tools run in the sandbox port tree. Every step ran rc 0 in
under 5 s.

| Step | Binary outputs byte-identical | Report JSON that differs |
|---|---|---|
| area00_level | 9 of 9 | cells.json, sub0/level/level.json, sub1/level/level.json |
| area00_tables | 8 of 8 | tables.json, world_models.json |
| area02_level | 18 of 18 | loaded_sub_proof.json, sub0 and sub1 cells.json and level.json |
| area02_tables | 9 of 9 | tables.json, sub0 and sub1 world_models.json |
| area04_level | 25 of 25 | loaded_sub_proof.json, sub0/cells.json, sub0/level/level.json |
| area04_tables | 7 of 7 | tables.json, sub0/world_models.json |
| area06_level | 7 of 7 | loaded_sub_proof.json, sub0/cells.json, sub0/level/level.json |
| area06_tables | 7 of 7 | tables.json, sub0/world_models.json |
| area22_level | 6 of 6 | sub0/cells.json, sub0/level/level.json |
| area22_tables | 6 of 6 | tables.json, sub0/world_models.json |

The JSON files differ only in fields that name captures or verification results:

- **level.json:**
  - `captures`, `load_map_bytes_equal`, `descriptor_buffer` (the disc image's name),
    `kicks`, `distinct_level_refs`, `background`, `ctx_room_block`;
  - `textures.texture_comparisons_with_captures`, `static_bank.grid` (null);
  - `shared.loaded_sub_proof` (AREA00);
  - `excluded_captures` (AREA06, AREA22);
  - `ram_source`.
- **level.json, run-time words that the disc does not hold:**
  - `dynamic_list.d_0028a5a4` (AREA00, AREA02, AREA22: the stale value of the previous area);
  - AREA22 `stale_pointers.d_0028a594` and `.d_0028a5a4`;
  - AREA00 sub 1 `load_info.rambuf` (the descriptor buffer's later content).
- **cells.json:** `cells.captures`, `cells.moved_uids`, `cells.flag_calls`, `cells.drums`
  and `collision.log` (the `--verify-ram` lines).
- **tables.json:**
  - `captures`, `ram_source`;
  - `roster.*.captures`, `roster.*.ambiguous_sources`, `spawn.captures`;
  - `scripts.run_time_words`, `overlay_data.run_time_words`, AREA02 `overlay_data.car_x`;
  - `messages.*.captures_equal`, AREA22 `messages.d_0028a594`;
  - `world_models.*.verified`;
  - AREA02 sub 1 `messages.1.area_bank` (see above).
- **world_models.json:** `verified` and each model's `captured_behaviours` /
  `record_params_of_those_behaviours`.

Nothing in src/ reads these files. Run beside the real decomp, the ten steps give the same
outputs as before (the same byte-identical binaries, JSON differing only by `ram_source`
and the collision log's decomp path).

## disc-areas-b

Steps: `area01s1_assets`, `area03_assets`, `area03x_split`, `area08_assets`, `area13_level`,
`area13_tables`, `area13x_split`, `area15_split`, `area19_level`, `area19_tables`,
`area19s1_split`, `area19x_split`, `area21_ending_background`, `second_half_all`, and the
producers the split steps copy from (not yet in tools/asset_exporters.json; they write
the ignored build/<area>/assets/tree/ that the split copies):

| Producer commands (in this order) | Before step |
|---|---|
| `export_area03x_level.py`, `export_area03x_tables.py`, `export_area03x_sfx.py` | `area03x_split` |
| `export_area13x_level.py`, `export_area13x_tables.py`, `export_area13x_sfx.py` | `area13x_split` |
| `export_area15_level.py`, `export_area15_tables.py`, `export_area15_sfx.py` | `area15_split` |
| `export_area19s1_level.py`, `export_area19s1_tables.py`, `export_area19s1_sfx.py` | `area19s1_split` |
| `export_area19x_level.py`, `export_area19x_tables.py`, `export_area19x_sfx.py` | `area19x_split` |

All are `python3 tools/<name>` with no arguments. `export_area03x_textures.py --profile
03x|04x` (the world textures, shadow receivers and player texture packets of AREA03 subs 1/2
and AREA04 sub 1, copied by the split but not in its output list) still needs captures:
it runs export_level_world_textures, whose texture page is read from a capture's GS
memory (level_texture_page.Page.captured). It belongs with the `level_world_textures@*`
steps.

**The fallback.** Every pipeline here runs through the AREA13 lane's modules
(export_area13_common / _level / _tables / _sfx, export_area15_level), so the fallback lives
there:
- `export_area13_common.captures(target)` returns `[DiscCapture(area, sub,
  pinned_cursor(area, sub, target.profile))]` when no folder of `capture_paths()` holds an
  eeMemory.bin, or with `EM_DISC_ONLY=1`. `Target(profile=)` names the cursor row:
  13 / 19 by default, `13x`, `19x`, `19s1` set by those installs (the other targets take
  the table default of their area and sub, which is their own profile).
  `level_asset_profiles.area03` treats a missing snapshot folder as disc only.
- `export_area13_level.export_target`, `export_area15_level.export_dynamic` and
  `export_area13_tables.export_target` run every RAM comparison over
  `C.recorded(caps)` and take pointer words from `caps[0]`: load-map bytes, display-list
  kicks and their GS state, the grid ids, the GS-freeze texture compares, the cell hulls
  (001A2370 / 0x219F50 / 0019C6F0 derivations), drums, collision `--verify-ram`, the ctx
  room block (and AREA03 / 08's retained-colour oracle, which reads a capture), roster,
  spawn, door, script and overlay-data run-time words, messages, world-model owners, the
  AREA19X creature nodes.
- Not modelled and not needed: D_0028A5A4 (id 0x45) and, for AREA18, D_0028A594 keep the
  PREVIOUS area's word at run time (no descriptor relocates them); they reach no output.
  Without captures level.json reports them as null.
- `sfx_disc_rule.captures_or_none` treats a captures() list made only of DiscCaptures as
  no captures, so the sound exporters take the disc rule.
- The pinned-capture-name checks of the 13x / 19x / 19s1 / 15 / 19 tools run only with
  captures. `loaded_sub_proof.json` without captures names each disc image with
  "not compared: disc only".

**The backgrounds** (`assets/area13/sub0`, `area14`, `area15/sub0`, `area15/sub1`, `area17`,
`area18`, `area21/sub0/background.embg`, and AREA21's ending
`background_20076C0121323740.embg`). The header is run-time state: TEX0 at ctx +0x1D0, the
colour at ctx +0x1C0, and CLAMP_1 / TEX1_1 / TEST_1 / ZBUF_1 from render channel 3's list.
`export_disc_state.area_background(cap, elf, ending)` builds that state by running the
original code over the DiscCapture image:
1. 001D0F20, the boot render builder;
2. 001C1DC0, whose 001C1F50 arms flags 0x20 / 0x21 for the area key and stores the
   area's TEX0 and colour;
3. for the ending only, 001D2830(0x24, 1), the flag on which 001C1D00 passes the ending
   TEX0;
4. 001D1AE0, the frame's packet buffers;
5. 001C1D00 through 001E0CF0's 001E1E60. The run stops when 001E0CF0 returns or enters
   its next builder 001E1AD0, whose list follows the background list's closing tag.

`export_area13_level.export_background` then runs the decomp's unchanged
`export_level.export_background` over that image. Boundaries (held, printed): on the
flag-0x23 path (area key 0x1500, AREA21) 001E1E60 projects a world point (001D72D0) and
appends a sprite (001D75E0) after the background's MSCAL. Both read the run-time camera
and use VU0 VMINI, which the measured model does not define. 001D72D0 returns -1 and
001D75E0 appends nothing; neither touches the GS state of the background kick.

Without the stop, 001C1D00's next call 001D5370 reaches VMINI in AREA15 sub 0, 17 and 21; in
13, 14, 15 sub 1 and 18 the full 001C1D00 gives the same asset as the stopped run.

All eight background files are byte-identical to the capture-built ones. The state
does not depend on D_0028A73C.

**Proof (2026-12-07, sandbox decomp without build/).** Main's assets were cloned and the
outputs of all steps below deleted first (556 files, the producer trees included). The steps
then ran in recipe order, with the producers just before their split:
`area00s2_assets`, `area01s1_assets`, `area02s2_assets`, `area03_assets`, the 03x producers,
`area03x_split`, `area06s1_assets`, `area08_assets`, `area13_level`, `area13_tables`, the 13x
producers, `area13x_split`, the 15 producers, `area15_split`, `area19_level`, `area19_tables`,
the 19s1 producers, `area19s1_split`, the 19x producers, `area19x_split`,
`area21_ending_background`, `second_half_all`.

Every step returned rc 0 (about 3 min in all). Every binary output is byte-identical to
main's installed file: the EMDLs, EMSCs, EMCLs, cells, EMRO / EMSP / EMMD / EMWM, sound
banks and registries, the eight backgrounds. So are the `.gsmat.json` and `scene.txt`
files. Only report JSONs differ, and nothing in src/ reads them:
- `level.json`: the verification fields (`kicks`, `distinct_level_refs`,
  `load_map_bytes_equal`, `descriptor_buffer`, `background`, `ctx_room_block`,
  `texture_comparisons_with_captures`, `static_bank.grid`, `captures`,
  `excluded_captures`, `background_asset` log / captures_equal / texels_equal_gs_freeze,
  `load_info.rambuf`), the stale previous-area words (`stale_d_0028a5a4.*`,
  `dynamic_list.previous_value`), and the new `ram_source`;
- `cells.json`: `cells.captures`, `drums`, `flag_calls`, `moved_uids`, `collision.log`;
- `tables.json`: the `captures` fields, `run_time_words`, `world_models.verified`,
  `roster.ambiguous_sources`, `ram_source`, and for AREA18 `messages.stale_word` /
  `d_0028a594` (the previous load's word, null);
- `world_models.json`: `verified`, `explicit_models`, and per model
  `captured_behaviours` / `record_params_of_those_behaviours`;
- `banks.json`: `captures`, `slots`;
- `creature.json`: `captures`, `nodes`;
- `loaded_sub_proof.json`: the disc image named, not compared;
- the manifests that hash those reports (`areaNN.json`, `sub1.json` / `sub2.json`,
  `reload.json`, `area15.json`).

Two manifest differences come from the order, not the disc:
- `area21.json` also lists `background_20076C0121323740.embg`, because
  `area21_ending_background` runs before `second_half_all` in the recipe order; main's
  file predates the ending asset.
- `area19s1/sub1.json` has no `same_as_sub0.world_models.emwm`, because
  `area19s1_split` runs before `area19x_split` and that file had been deleted. Moving
  `area19x_split` (and its producers) before `area19s1_split` restores it.

`area02/sub2/sfx/sfx_registry.json` and `banks.json` differ in the refusal wording of
group 3 slot 0 (the disc rule's facts). That is the disc-areas-a step.

**With captures** (this worktree beside the real decomp, every step in the same order, no
outputs deleted first): every binary output and every JSON is identical to main except
`collision.log` / `background_asset.log` (they name the decomp's current path),
`ctx_room_block.emrc_bytes_equal` (the global render_context.emrc changed since), the
manifests that hash those files, and `area21.json` (the order note above). Every
capture check passed. `area13_tables` also works again with captures (18 of 18
identical): its `export_world_models` call was broken by disc-foundation's signature
change.

## disc-textures

Steps: `area01_world_textures`, `area00_world_textures`, `area02_world_textures`,
`area04_world_textures`, `level_world_textures@<profile>` (25), `player_texture_variants@<profile>`
(23). Commands unchanged.

**What the captures supplied.** The texels were already the disc replay
(`FirstLevel.world(area, sub, mode, costume)`); the `.emot` bytes depend only on the key set. The key
set is disc data (model bank, static and dynamic objects, shared player/page producers, the ELF's
surface words) plus run-time facts of each recorded capture:

- the live pool records (D_007A5640, stride 0x2F0, +0x14 live, +0x10 owner, +0x44 model) that bind a
  chunk27 library model or a nonzero D_0028A490 resource entry, and the face type +0x0D of the
  001BA8E0 owner 00825350 (AREA01);
- the keys the page replay over the capture's DMA chains draws (`level_texture_page.captured`);
- the pair (D_00810707, D_00810C60), which picks the variant file a capture's keys go to.

These are the union over a route's captures: "decode every resident model" would give a different
catalog (AREA04 sub 0 binds 4 of 105 resource ids), and the disc-built load image has no live owners
(AREA01 would get 396 textures instead of 460).

**The census (`tools/texture_census.json`, 75 KB).** Per scope `<profile>.<sub>` of
`level_asset_profiles.SUBS` (36 scopes, 142 capture rows): one row per capture with its name, pair,
library and resource bindings (`"id@owner"`, hex, once each, pool order), faces (`"owner@type"`) and
the page replay's keys and counts. Per export output (`area01_world_textures`,
`area0N_world_textures/<sub>`, `level_world_textures/<profile>.<sub>`): the count and SHA-256 of its
final key list. Numbers and capture names only. `python3 tools/texture_census.py derive [--profile P]
[-j N]` regenerates it from the captures (one process per profile, about 90 s for all with 4 jobs).

**How the exporters use it.** `export_area01_world_textures.library_bindings` / `resource_bindings`
read the facts from a capture; `library_tex0` / `resource_tex0` / `export_level_world_textures.resources`
take them as a list, so both paths run the same key code. `texture_census.evidence(scope, caps)`:

- with recorded captures it reads every capture's facts (page replay included where the exporter
  replays) and stops unless each equals the census row of the same name; then the exporter runs every
  check as before (GS freezes, kicks/undrawn kicks, microprogram identity, fork recordings);
- with the disc-built image (`DiscCapture`: no capture, or `EM_DISC_ONLY=1`) it returns the census
  rows; bindings are resolved over that one image (D_0028A490 and the load map from the disc model),
  the capture checks are skipped and the exporter says so on stdout.

`texture_census.check_keys` then compares the final key list with the census digest in both modes;
the disc path refuses an output the census does not name, so a catalog missing the owners' keys can no
longer be written silently. The JSON reports keep the census's capture names (`captures`,
`variants[].captures`, `inventory.pages`, `page <name>` users), which name where the facts came from.
`export_player_texture_variants` skips its fork-recording cross-check without captures:
`variants[].cross_checked` is then `[]` (a verification result; it lists recordings only when they
were compared).

**Checks.** `python3 tools/texture_census.py check <profile>` (needs the captures) runs the census
path over the pinned disc-built image (`DiscCapture(area, sub, pinned_cursor(area, sub, profile))`)
beside the capture path and requires equal key lists, equal user labels and equal inventories for
each of the profile's outputs. All 27 profiles pass (42 outputs, 2026-12-07). With captures, every
step reproduces the installed files byte for byte, except JSON reports older than the current page
exporter (the `001CFBE0 source 0x00255320` user label, which main's code adds as well); the
`level_world_textures` mode-1 files of profiles 07 and 14 equal the installed ones once
`player_texture_variants` has rewritten them (that order is the steps').

**Proof (sandbox decomp without `build/`, outputs deleted, steps run in order).**
`area01_world_textures`, `level_world_textures@01`, `player_texture_variants@01`: rc 0, all 11 outputs
byte-identical to the capture-path outputs, the JSON reports included. The other steps stop in their
area's `captures()` (no disc fallback yet: lanes disc-areas-a/b). With a three-line fallback in
`export_area00/02/04_common.captures(sub)` (returning `DiscCapture(AREA, sub, pinned_cursor(AREA, sub,
'<profile>'))`, sandbox only, not committed) `area00/02/04_world_textures`, `level_world_textures@00/02/04`
and `player_texture_variants@00/02/04` ran rc 0 with all 55 outputs byte-identical, JSON included.

**For the area lanes.** A profile's fallback must give the DiscCapture of that profile's cursor
(`pinned_cursor(area, sub, profile)`: 13 and 13x, 19 and 19x load at different D_0028A73C); `check`
above shows the census path then gives the capture path's keys for every profile. Expected JSON
differences in disc mode: `player_texture_variants.json` `cross_checked` of profiles 06, 07, 14 and 21
(the fork recordings compared; empty without them). Nothing in `src/` reads these reports.

## disc-receivers

Steps: `area00_shadow_receivers`, `area02_shadow_receivers`, `area04_shadow_receivers` and the 25
`level_shadow_receivers@<profile>` steps (profiles 00 01 02 03 07 08 04 06 13 13x 15 19 19x 19s1 22
00s2 06s1 01s1 02s2 14 17 16 20 21 18). Commands unchanged; no table committed.

**Why they were already disc data.** All 28 run `export_area01_shadow_receivers.build()` over the
area's configured `export_area01_common`, as `area01_shadow_receivers` does ("disc-shadows"): the
bank is read from the load image at D_0028A5A0, the cursor plus a descriptor offset, and the box
models from the chunk 27 library file. The profiles' `captures()` already fall back to the
`DiscCapture` at the pinned cursor (disc-areas-a for 00/02/04/06/22, disc-areas-b for the AREA13
family, 13 and 19 at 0x133A640, 06 and 22 at 0x1337500, the second half and the sub
installs), so the bank lies at the same address and the `.emsr` is the same. No profile reads GS
memory. The only failure was the report: `export_level_shadow_receivers.py` listed
`capture_paths` from each capture's `.path`, which a `DiscCapture` does not have. It now lists
recorded frames only (`[]` without captures). The "comparison skipped" line in
`export_area01_shadow_receivers.py` now names the configured area and keys on
`recorded(caps)` instead of AREA01's capture folders (stdout only).

**Proof (2026-12-07, sandbox decomp without `build/`, main's assets cloned, the 76 outputs of the
28 steps deleted, run in tools/asset_exporters.json order).** Every step rc 0 (0.2 to 0.3 s each).
All 38 `.emsr` byte-identical to main's installed files. The 38 reports differ only in
`captures` (0), `compared_bytes` (0) and, for the 33 level reports, `capture_paths` (`[]`);
`table`, `sha256` and the counts are equal. Nothing in `src/` reads these reports. Beside the real
decomp all 28 steps (and `area01_shadow_receivers`) give byte-identical `.emsr` and identical
JSON, every RAM comparison running; `EM_DISC_ONLY=1` forces the disc path there with the same
`.emsr`. `tools/test_level_shadow_receivers_reference.py` passes beside the decomp (quick mode) and,
in the sandbox, for all 33 subs of the 25 profiles (`--profile` each); its `EM_TEST_FULL=1` loop
also takes `03x` / `04x`, whose installed receivers are written by `export_area03x_textures.py`
into `build/area03x/` (that step still reads a capture's GS memory: the `level_world_textures@*`
work), so in a tree without that build it stops there.

## The one command (lead, 2026-12-07)

`python3 tools/setup_assets.py --disc /path/to/Extermination.iso` makes every file the game opens
from the disc image alone: it checks the image (ISO9660, boot ELF sha1 pinned), sets up the sibling
decomp (boot ELF, a link to the image, `extract/` from DATA.DAT and the overlays, a `.venv` with
numpy, pygltflib and splat), runs `tools/asset_recipe.json` in order (logs in
`build/setup_assets/`), checks `tools/asset_required.txt` and stamps asset freshness. `--list`,
`--from`, `--only`, `--skip-setup`, `--keep-going`.

- `tools/asset_recipe.json` is generated by `tools/build_asset_recipe.py` (`--check` says whether it
  is current): the first-level recipe first, then every other `asset_exporters.json` step in its
  order, with the area producers before their split steps, the reorders the run needs (19x before
  19s1; the 03x split after AREA04's tables, whose side files it compares; the AREA21 ending
  background after `second_half_all`, which makes its folder) and the steps only ever run by hand
  (seven movies, nine NPC shadow proxies, the ending screens, the 03x textures). Regenerate it
  whenever `asset_exporters.json` or the first-level recipe changes.
- `tools/asset_required.txt`: the 413 files under `assets/` that the whole guided playthrough opens
  (an open() interposer log, 2026-12-07). 57 installed files no run opens (old stand-ins, legacy
  enemy meshes, gibs, the old message bank) are not made.

**Proof (2026-12-07, port bdce50f9).** Fresh checkouts of both repositories (the decomp with no
`build/`, no `extract/`, no `.venv`, no boot ELF; the port with no `assets/` or `build/`), the
rebuilt disc image with the pinned ELF given by the hidden `--elf`: 244 of 244 steps rc 0 in 18
minutes. Of the 413 required files 412 are byte-identical to the installed tree and `scene.txt`
equals it in every non-comment line; all 912 binary files the run makes are byte-identical. The
277 differing JSON reports differ in capture lists and verification fields (the lanes' sections
above). `make` (no warnings) and `make test-newgame-control` in that tree: PASS (30 input ticks
travel 9.599849).
