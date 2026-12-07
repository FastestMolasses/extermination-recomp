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
