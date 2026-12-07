# Every asset from the user's disc alone

The goal (user, 2026-12-07): a player who has only their own disc can generate every
asset the port reads, with no PCSX2 capture. Each lane adds its own section below.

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
