# Disc-only asset export

Every export step should run from the player's own disc alone, with no PCSX2
capture. Each lane documents its steps under its own heading.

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
