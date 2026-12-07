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
