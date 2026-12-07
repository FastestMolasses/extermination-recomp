# Native asset builder

The port's game files made from the player's own disc image by C code alone: no Python, no
emulator, no decomp checkout. It replaces `tools/setup_assets.py` (docs/DISC_ONLY.md "The one
command") step by step; until every step is native, the Python recipe stays the reference and the
fallback.

## Shape

- `src/assetbuild/em_assets.h`: the app's one entry point,
  `int em_assets_build(const char *disc_path, const char *out_dir, void (*progress)(int done, int total, const char *step, void *ud), void *ud);`
  returning `EM_ASSETS_OK` (0) or an error code, with `em_assets_error()` for the sentence.
  `EM_ASSETS_INCOMPLETE` (4) means every native step ran and some steps have no native port yet.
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
- `src/assetbuild/ab_steps.c`: the recipe's 244 step names in order; `ab_step_list.h` binds the
  native ones to their functions in `src/assetbuild/steps/`.
- CLI: `make em-assets` builds `build/em_assets`; `make assets DISC=/path/to/game.iso` runs it into
  `assets/` (`ELF=` for a rebuilt image). `build/em_assets --list` shows which steps are native.

## Proof

`python3 tools/assetbuild/compare_native.py --steps a,b` (or `--all-native`) runs the native steps
into `build/native_assets/out` with `--ref ../extermination-recomp/assets` (the finished tree the
Python recipe made: its 912 binaries are byte-identical to a fresh disc-only run, docs/DISC_ONLY.md)
and compares every file each step wrote. `--check-table` checks the step table against
`tools/asset_recipe.json`. Each step below is "identical" when every file it writes is byte-identical
to the reference, including its JSON reports.

## Progress

| # | step | state | proof |
|---|------|-------|-------|
| 1 | startup_screens | native (`steps/startup_screens.c`) | 7/7 files identical (6 emui + manifest.json) |
| 2, 71, 229-235 | movie_intro, movie_e001, movie_e006s1 .. movie_e64s5 | native (`steps/movie.c`) | 9/9 .mov identical |

All other steps: still Python.

## Timing

The ten native steps run in 0.7 s (the nine movies remux 650 MB of PSS in about a second).
