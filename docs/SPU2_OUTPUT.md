# SPU2 output: public DSP model and comparison boundary

> **What is applied and what is a proposal (status 2026-12-05, checked against the tree).**
> - **Applied (on main):** the DSP modules `src/game/em_spu2_dsp.*`, `em_spu2_reverb.*`, `em_spu2_effects.*` and `em_spu2_output.*`; the comparison-only switch `EM_SPU2_OUTPUT_TEST=voice` (recorded in STARTUP.md "Developer switches" and LAUNCHER_OPTIONS.md "Not launcher options"); the tests `make test-spu2-output` and `make test-spu2-a2-tools`; since 2026-12-07 the voice model `em_spu2_voice.*` and `make test-spu2-voice` ("Voice path"). None of that changes the Original output: reverb and core master volumes are not enabled. **Changed in the Original output on 2026-12-07 (lane SOUND-2):** the ADPCM decode rounds and every live renderer uses the Gaussian with Q15 products ("The live voice path").
> - **In the Original output since 2026-12-07 (lane SOUND-6): the SPU2 core stage** (`em_spu2_core`, run live by `em_spu2_live`; "The stage in the Original output"). `EM_SOUND_DRY_MIX=1` keeps the earlier dry mix as a comparison switch.
> - **Back in scope (user, 2026-12-05): the SPU2 core stage.** The source rule that kept it out is withdrawn (Sony's SDK manuals are permitted sources now); the first version of it, removed on 2026-10-21, is preserved on two local branches. See "Sources" below and `FINISH_LINE.md` section 33.
> - **Proposal only, NOT applied:** the code patch under "Exact observation patch for main (not applied)" (`em_iop_stream_set_output_observers` and the rest of that diff are not in `src/`), and the six items of "Integration still required".
> - **Proposal only, superseded:** the documentation diff under "Proposed audit wording" was never applied as written. On 2026-12-05 the statements it targets were corrected in place in other words (FIDELITY_FEATURES.md, FIRST_LEVEL_AUDIT.md 1b item 1, LEVEL_SMOKE.md); do not apply the diff.
> - **Measured, not certified:** Parts A and A2 measured the port's mixed output against fork recordings of the original (whole mix, alignment uncertainty, no per-voice comparison). Their receipts were removed with the lane's worktree, so the numbers are a record, not re-readable evidence.

Written 2026-10-20/21 in a separate review lane and squash-merged into main
as `6c04534` (2026-10-28); that lane's branch and worktree are retired, and
nothing of its history is on main. Part B (the later-route audit) is in
[`LEVEL_ORACLE_AUDIT.md`](LEVEL_ORACLE_AUDIT.md). Native builds and tests ran
on macOS arm64 only.

**Receipts.** The receipts this document names (`build/spu2-output/`,
`build/spu2-a2/`, `build/level-oracle-audit/`) were ignored files in that
lane's worktree and were removed with it. The numbers below are a record of
those runs, not evidence that can be re-read; re-run the tools (each one's
`--help` names its private inputs) before relying on them. The fast tests
(`make test-spu2-output`, `make test-spu2-a2-tools`) run on main.

**Part A is not complete or waveform certified.** Original output retains the
existing renderer. This change adds independently written DSP stages, an
experimental SFX voice bus, an original-effects exporter, and strict measurement
tools. It does not claim that the speakers reproduce the fork's SPU2 output.
In particular, reverb and core master volumes are not enabled in Original.

The remaining integration crosses the user-assigned ownership boundary:
`em_iop_stream.*` owns stream samples and the applied `0x16` return-volume
commands; `em_sfx_bank.*` owns the legacy ENVX feedback; `em_bgm.c` sums the
independent producers. The existing stream tap exposes decoded samples, but a
hook in the earlier SFX render pass cannot replace that later independent mix
with a shared effect history and core-routing stage. Applying an effect to the
final host mix would not implement those stages. The required main work is
listed below. Part B's later-route audit is recorded in
[`LEVEL_ORACLE_AUDIT.md`](LEVEL_ORACLE_AUDIT.md), including the protected player
defects and the four missing C definitions retained as source blockers at the
user's direction. Part A2 below uses new tools and private copies only.

## Sources and clean-room boundary

Only public hardware descriptions informed the DSP:

- [PSX-SPX SPU documentation](https://psx-spx.consoledev.net/soundprocessingunitspu/):
  Gaussian coefficients, volume/envelope operation, reverb equations and FIR
  coefficients.
- [ps2tek](https://psi-rockin.github.io/ps2tek/index.html): SPU2 memory, register
  organization and clock distinction.
- [PS2SDK register reference](https://ps2dev.github.io/ps2sdk/spu2regs_8h.html):
  SPU2 register names and offsets, not an emulator implementation.

**Source rule changed (user, 2026-12-05).** Sony's SDK manuals (the SPU2
overview and library references among them) are permitted sources of hardware
facts; cite the manual and section. Until this date a rule of 2026-10-21
excluded them ("leaked, confidential or NDA material is not a permitted
source"); that rule was an inference from a project goal the user has since
dropped, and it is withdrawn. The public sources above, the decomp's own C,
original captures and measurements on the fork remain sources as before.

**What the old rule removed, and where it is.** The review lane's revision of
2026-10-20 (commit `2fea21d3`, never on main) built a first SPU2 core stage
from Sony's SPU2 manual: a core-stage function (`em_spu2_output_core`) with
its unit test, the stage bridge's core stage, VMIX router and two-core MMIX
chain, `tools/spu2_stage_route.py`, the compare tool's "cores" experiment and
the measure tool's `--cores` input, a synthetic core-chain test, and the
MMIX / ATTR / AVOL / BVOL / effect-area decodes in `tools/spu2_stage_state.py`
(its words are raw, by PS2SDK name, since then; schema
`spu2-normalized-initial-state-v2`), plus two stage results that code
produced. Commit `d7335c3a` (2026-10-21) removed all of it before the lane was
squash-merged, so main has never had it. Both commits are kept on local
branches so the work can be restored instead of rewritten:
`archive/codex2-spu2-core-stage` (`2fea21d3`, with the code) and
`archive/codex2-spu2-removal` (`d7335c3a`; `git show archive/codex2-spu2-removal`
is exactly what was taken out, about 660 lines, most of it comparison tooling
and tests around a small core function). It was comparison tooling: none of
it was ever in the port's live sound path.

**Restored (2026-12-07, lane macos-complete-2; `FINISH_LINE.md` section 33
step 1).** The parts `d7335c3a` removed are back on main, re-applied against
today's tree (only `tools/spu2_stage_measure.py`'s and
`tools/spu2_stage_state.py`'s docstrings conflicted): `em_spu2_output_core`
and its unit case (`tests/spu2_output_test.c`), the stage bridge's core stage,
VMIX router and two-core MMIX chain (`tests/spu2_stage_bridge.c`),
`tools/spu2_stage_route.py`, the compare tool's cores experiment, the measure
tool's `--cores`, the decodes in `tools/spu2_stage_state.py`. The same
commit's unrelated level-14 expected-failure change was not touched.
`make test-spu2-output` and `make test-spu2-a2-tools` pass. It is still
comparison tooling: nothing calls `em_spu2_output_core` from the live render.
Step 2 (every decode and the mixer order checked against Sony's SPU2 manual,
with sections cited) is done: next paragraph.

**Step 2: the decodes and the mixer order against Sony's SPU2 manual (2026-12-07,
macOS lane round 7; `FINISH_LINE.md` section 33 step 2).** Source: Sony's *SPU2 Overview*,
version 6.0 (SCEI), 80 pages; the user's copy is decomp
`build/sony_manuals/SPU2_Overview_Manual.pdf` (ignored, never committed; SHA-256
`1531ae38...5475`). Every rule of the restored core stage (`em_spu2_output_core`, the stage
bridge's `spu2_stage_mix`, `tools/spu2_stage_state.py`) was read against it, and the register
words the original initialization writes (`tools/probe_spu2_initialization.py --game-effects
--full-game`: the driver's module entry, its initialization request and the game's nine
initialization requests through the resident LIBSD, 1,018 stable bytes over three fills) were
decoded with it:

| Rule | Manual | Port | Result |
|---|---|---|---|
| Two cores of 24 voices, 48 kHz, Ts = 1/48000 s | 1.1.1 (p. 10) | 48 voices, 48 kHz | agrees |
| Core 0's output is core 1's external input; the final mix leaves core 1 | 1.1.1 (p. 10), 2.4 table (p. 32), figure 2-14 (p. 33) | `spu2_stage_mix`: core 0, then core 1 with core 0's result as its input | agrees |
| Each voice is switched into Dry L/R and Wet L/R by VMIXL/R/EL/ER; register 0 holds voices 0-15, register 1 voices 16-23 | 2.1.7 (p. 27), 3.2 (p. 41), VMIX (p. 50) | 24-bit masks, low half first (also the original setter's order: `mask_order` probe) | agrees |
| MMIX bits: MSNDL 11, MSNDR 10, MSNDEL 9, MSNDER 8, MINL 7, MINR 6, MINEL 5, MINER 4, SINL 3, SINR 2, SINEL 1, SINER 0; SIN* must be 0 on core 0 | MMIX (p. 51) | the bridge's direct, wet and external bits; a core-0 MMIX with any of bits 0-3 is refused | agrees. The original writes 0x0FF0 on core 0 and 0x0FFC on core 1: core 0's output enters core 1's dry path only (SINL/SINR), not its effect |
| Voice outputs carry their own VOLL/R; the sound data input is scaled by BVOL, the external input by AVOL (core 1 only, "disabled in CORE0") | 2.4 (p. 32), AVOL (p. 65), BVOL (p. 66) | AVOL applied to core 0's output in core 1 only; core 1's sound data input times BVOL (`em_spu2_core_step_input`) | agrees. The original writes AVOL 0x7FFF / 0x7FFF on core 1 and BVOL 0 on both cores at the initialization; the game streams music and voice through voices (IOP_STREAM.md), and only the movies use the sound data input, with core 1's BVOL 0x7FFF from the driver's command 0x46 to its 0x47 (IOP_STREAM.md "The PCM input path") |
| The effect's input is Wet voice + sound data input + external input (core 1) | 2.5.1 (p. 33) | wet = MSNDE + SINE x AVOL | agrees |
| The effect return EVOL (1:0:15, signed, constant) is mixed into Dry L/R | 2.5.3 (p. 34), EVOL (p. 64) | `clamp(dry + return)` | agrees |
| The master volume is applied to direct + effect return; MVOL direct mode bit 15 = 0 with VALUE 14:0 in 1:0:14; sweeps by bits 15:13 = 100 / 101 / 110 / 111, X (bit 12) the phase, VALUE 6:0 | 2.6 (p. 35), MVOL (pp. 62-63) | `em_spu2_volume_step` (shared with VOLL/R, pp. 42-43) | agrees. The original's initialization leaves MVOL at 0 (the movie's mute); `probe_spu2_master_restore.py` restores it |
| Effect work area: ESAH/L its start, EEAH the upper 6 bits of its end (low 16 bits 0xFFFF) | 2.5.2 (p. 33), ESA (p. 59), EEA (p. 60) | `(EEAH & 0x3F) << 16 \| 0xFFFF` | agrees. The original's areas: core 0 0x0FC810..0x0FFFFF, core 1 0x0CC810..0x0CFFFF (short words) |
| Volume sweep and envelope rates: VALUE -> time | 4.1.1-4.1.6 (pp. 71-76), SL 4.1.7 (p. 77) | `envelope_clock`; SL threshold (SL + 1) x 0x800 | the model's step counts reproduce every row of the +lin, -lin and +exp tables when counted at **44.1 kHz** (within the tables' two significant digits): the tables are the PS1 SPU's clock, not the 1/48000 s Ts of section 1.1.1, so they check the rate parameterization, not the absolute time (`tests/spu2_dsp_test.c` `manual_rate_cases`, rows 16..80). The -exp and DR tables are the continuous ideal; the model's floor rounding of the exponential step runs 17-20 % faster at the slow rates. SL agrees |

**What the manual does not settle**, and what would:
1. The core attribute word (ATTR, offset 0x19A; the original writes 0xC080 on core 0, 0xC081
   on core 1) has no page in the overview. The bridge reads bit 7 as the effect area's write
   enable (PSX-SPX's SPUCNT bit 7). Settles it: Sony's library reference for the core
   attribute call (libsd), or a capture with the effect switched.
2. The effect's internal structure (the overview says to "refer to the sound library
   document", 2.5): the model is PSX-SPX's reverb. Settles it: the fork's effect work area
   (below), which is a per-stage tap of exactly this stage.
3. Saturation points, rounding inside the mix, and whether core 0's output reaches core 1 in
   the same Ts or one later. Settles it: the fork's audio tap (after the master volume and the
   clamp: the fork's agent/docs/EXACTNESS.md AUD-01) over an isolated sound.
4. The exponential decrement's rounding (above). Settles it: an isolated decaying tone through
   the audio tap.

**What the fork can show (decomp `build/fork_refs/spu2_regs/`, `tools/capture_spu2_ram.py`).**
Its `spu2_regs` region reads zero at every tick, after a state load and on a cold boot through
the title alike (the six state reads and `boot/`), so it gives no register values: the
initialization oracle above stays the source for them. In local memory, of the areas of
section 2.3 only core 1's SIN(L/R) (core 0's output) is written, and it held the same words
over ticks 2000..2002; MEMOUT, voice 1 / 3 and MEMIN stay zero, so there is no per-core dry
or wet tap. Core 0's effect work area is live during the title (6,655 nonzero words of its
14,320, 1,524 of them changed from tick 2000 to 2001; core 1's area stays zero): comparing the
model's effect memory with it is the next proof step for the reverb (section 33 step 3).

**Step 3, first proof: the effect memory (2026-12-07).** The fork's core 0 effect work area
is a per-stage tap of the reverb, and during the title no voice sounds (`activity`: 0 voices
on), so core 0's effect runs on what its memory holds with a zero input. From the read at tick
2000, the model (`em_spu2_reverb_process` with the original's mode-4 settings,
`tools/export_spu2_effects.py`) run for 802 frames from cursor 3908 on the left channel gives
the area at tick 2001 word for word (1,524 words changed in the original, 0 differ), and from
there (cursor 4309, the left channel again) 801 frames give tick 2002 (1,685 changed, 0
differ); the cursor is searched (the fork's is not readable), nothing else is fitted, and a
wrong interval leaves about 1,700 words different. `make test-spu2-reverb-memory`
(`tools/test_spu2_reverb_memory_reference.py`, `tests/spu2_reverb_memory.c`, about 6 s).
**Its limit (found 2026-12-07, round 8):** at these ticks every word of the area is -1, 0 or
1 (the decayed tail's rounding cycle), so the match proves every address relative to the
cursor, the half-rate channel alternation and the rounding of the products and sums (signs
and floors), but says little about the coefficients' magnitudes, and nothing about
saturation. A read while the tail is loud is the stronger test. Not yet proven: the input path (the downsampling filter, vLIN / vRIN), the output
path (the upsampling filter, EVOL) and the mix around them, which need a sounding wet input
(a read of the area while a voice with its effect send plays, with the voice reconstructed)
and the audio tap. The fork is the emulator, not the console.

**The final mix at the same moment (round 8).** The fork's audio tap over ticks 1990..2010 of
the same cold boot (decomp `build/fork_refs/spu2_regs/boot_tap`, `tools/capture_spu2_ram.py
tap`) holds only a residue: peak 2, the pairs (-1, -2) and (-2, -1) alternating sample by
sample, the same words as core 1's SIN area. The model's core 0 return from the tick-2000
memory is (-1, -1) on every frame for any EVOL from 1 to 0x7FFF (0 for EVOL 0), and the
restored masters (0x3FFF on both cores, `probe_spu2_master_restore.py`) and core 1's AVOL
(0x7FFF) keep -1 as -1. So one LSB on alternate samples of each channel is not explained by
the model: the output path (upsampling, the return gain, the core 0 to core 1 hand-over, core
1's own return) is **not** matched, and this residue is the first datum for it. **Explained since
(lane SOUND-3):** with the output path of "Step 3: the output path" (each product rounded half
up, EVOL 0x5998, the title menu's) the model's return is exactly this alternation.

**Voice path (lane SOUND, 2026-12-07): one isolated original voice, exact.** Capture:
`tools/capture_spu2_voice.py title_cursor` (decomp `build/fork_refs/spu2_voice/title_cursor`,
kept): a cold boot to the interactive title, where no voice sounds, then DOWN and UP; each plays
the cursor sound, two identical voices (SSA 0xE0A30, pitch 0xEB3, ADSR 0x80FF / 0x5FD0, VOL
0xCFE / 0xCFE, effect send on) of a non-looping ADPCM sample, alone in the mix (the fork's
`activity`: 0, 2, 0 voices). With the audio tap, the commands of every RPC 0x64 exchange
(`xchg.tbl`), the driver's wakes with its status block (`iop_tick.tbl`), both cores' effect
areas at every tick (`fx.tbl`) and the SPU2 memory. The second sound (the first overlaps the
title's own sound) is reproduced **sample for sample on both sides over 1,900 samples** (until
its own effect return arrives) by `em_spu2_voice` (new, comparison-only) and the core chain
(`make test-spu2-voice`, `tools/test_spu2_voice_reference.py`, `tests/spu2_voice_capture.c`):
1. **ADPCM**: the prediction rounds, `(s1 x f0 + s2 x f1 + 32) >> 6` (PSX-SPX's formula). The
   port's decoder (`tools/audio_export.py` decode_adpcm, the SFX registry export, the native
   builder's mirror and `em_iop_stream` `spu_load_block`) truncates: 374 of the 3,800 compared
   samples differ that way (mutation `EM_SPU2_MUTATE_ADPCM_ROUND`). **Every decoded sample the
   port plays could differ by a few LSB from the fork's, the error carried by the filter**
   (fixed 2026-12-07: "The live voice path").
2. **Interpolation**: output n is the Gaussian (`em_spu2_gaussian`, the public table, each
   product floored) over the decoded samples i..i+3, i = counter >> 12, counter 0 at key-on
   plus the pitch per sample. The window one sample earlier gives 3,550 differences (mutation
   `EM_SPU2_MUTATE_WINDOW`). The live renderers interpolated linearly (`em_sfx_driver_render`)
   or not at all (`em_iop_stream`, pitch 0x1000) until 2026-12-07 ("The live voice path"). The
   window cannot be traded for i-3..i with a later key-on: at pitch 0xEB3 a shift of three
   source samples is not a whole number of output samples, so the fractions would differ.
3. **Key-on**: the driver wake that applies the exchange's KON sits at tap sample 153768
   (marks: EE : IOP = 8 : 1, 768 IOP cycles per sample; the fork mixes lazily, its
   EXACTNESS.md AUD-02); the voice's sample 0 is tap sample 153772 (searched, unique).
4. **The core chain**: tap = floor(x 0x7FFE) of floor(x 0x7FFF) of floor(x 0x7FFE) of (the
   voices' sum + the level before the key-on, -2 on both sides): core 0's master (0x3FFF, the
   restored value), core 1's AVOL (0x7FFF) and core 1's master, each a Q15 product rounded
   down, in that order (with only two stages 700 samples differ). The -2 enters before core 0's
   master (negative values pass the floors unchanged; positive ones lose up to 3): an earlier
   sound's effect return. This is the core 0 -> core 1 hand-over of Step 2's decode, now
   measured; a fixed inter-core latency would be inside item 3's offset.
5. **Envelope (data, not modelled)**: the attack (exponential, rate 0) ends inside the sample's
   silent first block, so the curves are not tested. The driver's ENVX snapshots show the
   sustain (linear decrease, rate 0x7F) stepping by -5 every ~32,768 samples, the first step
   ~30,840 samples after key-on (voices 4 / 5 and 9..11 of the capture): `em_spu2_dsp` treats
   rate 0x7F as frozen, the legacy `em_sfx_envelope` steps every 32,768 from the sustain's
   start. ENVX snapshots come from the lazily mixed SPU2 ("The non-loop end" below), so their sample
   times are bounds, not samples.

**Step 3: the input path, solved from the effect memory (lane SOUND, 2026-12-07; matched by lane
SOUND-2 the same day: see the end of this paragraph).**
Over the tick interval with the key-on (`fx.tbl` rows 192 -> 193, cursor 468 found by the
zero-input search over rows 191 -> 192, which matches word for word with 801 frames), each step
writes a same-side and a cross reflection whose previous word and reflected word are known, so
each step's Lin is bounded by the reflection formula twice, independently
(`tools/spu2_effect_input.py`). The two bounds agree on all 760 steps of both channels: the
reflection formula, vIIR 28512, vWALL -22912, the addresses and the floors are the original's,
on values up to a few hundred (this also checks vLIN = -32768: Lin = -input). The model's
memory after the interval differs in 1,016 of the 2,447 changed words, each by 1..3. Against
the bounds, the model's downsampler (the 39-tap half-band FIR, floored) is right on 321 of 760
steps (errors -2..+3); a least-squares filter from the proven wet bus to the solved input
recovers the same half-band shape at the same alignment (taps 18..20: 10156, 16546, 10091
against 10246, 16384, 10246; taps 16 / 22: -2976 / -3063 against -2960). So the input is the
voices' wet sum through a half-band filter of this family, but its taps or its precision
differ from the model's: the next step is to test candidate filters against these exact
bounds (more intervals, louder ones later in the sound), then the output filter and EVOL from
the tap minus the proven dry path. **Matched (lane SOUND-2):** over the key-on interval and the six
after it (fx rows 192..199, inputs up to 5,067; each later interval's cursor is its tap distance
from row 192's, confirmed by the two reflections agreeing on every step) the downsampler is the
model's 39-tap half-band FIR with **each tap's product rounded half up** (`(x f + 16384) >> 15`)
and the products summed: inside the bounds on all 5,572 bounded steps, both channels. Flooring the
summed products (the model before) is inside on 2,043, rounding the sum on 2,165, truncating each
product on 1,235, rounding each half away from zero on 5,569; a frame offset of +-1 fails almost
every step, and a 41-tap least-squares fit over the same steps returns the model's taps within a
few units (residual rms 1.17, the per-product rounding's noise). `em_spu2_reverb.c` `filter_down`
implements it; `make test-spu2-effect-input` (`tools/spu2_effect_input.py`, `tests/
spu2_effect_input.c`, about 1 s) checks the C filter on every step and that the floored sum
(`EM_SPU2_MUTATE_DOWNSAMPLE`) fails. vLIN = -32768 is exact negation. The output path is matched
too (next paragraph).

**Step 3: the output path, and the whole effect loop (lane SOUND-3, 2026-12-07).** With the
downsampler exact, the model runs from fx row 192's memory (cursor 468) with the voices' wet bus
and **its effect memory equals the original's word for word at all 207 later reads** (rows
193..399, 165,768 frames, 3.45 s: the sound's loud part, its end and the effect's decay; words
up to ~5,000): each read lands after one of frames n - 1 .. n + 2 of its tap distance n from row
192 (the fork mixes lazily, and on odd frames it reads between a step's two channels; a frame off
by one differs in that channel's four writes; 206 of the 207 reads land on n or n + 1). So the reflections, the four combs and both all-pass stages are exact at real levels,
not only on the -1..1 tail of the first proof. The return is then solved from the tap: the tap
minus the proven dry path, through the inverse of the proven core chain, bounds each sample's
return (the chain is nearly lossless, so the bounds are mostly a single value). Scored against
those bounds over 17,940 frames, both sides:
- **the upsampler** is the same 39-tap half-band FIR over the zero-stuffed half-rate outputs with
  each tap doubled, **each product rounded half up** (`(x 2f + 16384) >> 15`) and the products
  summed: the downsampler's rule. Inside on 35,880 of 35,880; flooring the summed products (the
  model before) 27,100; rounding the sum 27,625; rounding each half away from zero 35,865;
  flooring each product 17,940;
- **EVOL** is 0x5998 on both sides, applied as a floored Q15 product after the upsampler
  (rounded: 15,905 inside). Fitted alone (least squares, then every value 0x5000..0x63FF against
  the bounds) 0x5998 is the only value inside everywhere, and it is the code's: the title menu's
  initialization (decomp `src/func_001AC480.c`, state 0) sends command 0x16 with 0x5998 for both
  cores, before the capture's window (its exchanges hold no 0x16);
- **the return's place**: the return of the call fed wet sample n is mixed with dry sample
  n + 1 (one sample of latency; 0 or 2 samples fit 4,606 and 4,605), into core 0's dry sum before
  core 0's master, as Step 2's decode says (2.5.3, p. 34; 2.6, p. 35).
With that, **the tap equals core 0's dry voices plus the return, clamped, through the core chain,
on all 331,454 samples of 165,768 frames** (`make test-spu2-effect-output`,
`tools/test_spu2_effect_output_reference.py`, `tests/spu2_effect_output.c`, about 2 s; the
floored upsampler `EM_SPU2_MUTATE_UPSAMPLE` gives 61,254 differences, the floored downsampler
breaks every memory read). `em_spu2_reverb.c` `filter_up` implements it. The title residue of
"The final mix at the same moment" is explained by the same rule: from the tick-2000 memory with
EVOL 0x5998 the model's return through the chain is the tap's (-2, -1) / (-1, -2) alternation.
Not proven here: saturation inside the effect (never reached), modes other than 4, core 1's
effect (its area stays zero in this capture; proven on gameplay in "Step 4 on gameplay" below),
EVOL changes at their sample boundary.

**Step 4: the core stage (lane SOUND-3, 2026-12-07; comparison-only, not in the Original output).**
`src/game/em_spu2_core.{c,h}` is the two-core stage the live output will run, composed only of
proven parts: per core, MMIX selects the voices' dry and wet sums (MSND / MSNDE) and, on core 1,
the external input (SIN / SINE, core 0's output through AVOL); the output is the master volume of
clamp(dry + the effect return of the previous sample), and the effect (the reverb with EVOL
inside) takes clamp(wet). `make test-spu2-effect-output` runs this module itself (not a hand-made
chain), configured as the original's initialization leaves the hardware (MMIX 0x0FF0 / 0x0FFC,
ATTR bit 7 on both cores, both effects in mode 4, AVOL 0x7FFF, the masters restored to 0x3FFF,
EVOL 0x5998), and it equals the tap on every sample; the return mixed with its own sample
(`EM_SPU2_MUTATE_SAME_SAMPLE`) gives 200,898 differences. The live SFX producer feeds it: the
port's own driver renders the capture's sample (the registry exporter's decode) into the stage's
buses (`em_sfx_driver_render_bus`: voices 0..23 on core 0, 24..47 on core 1, every voice dry,
the voices command 0xC's EON names wet; the driver now keeps the applied EON, `driver->eon`), and
its core 0 bus equals the model's on all 40,000 frames the test renders, wet equal to dry, core 1
silent (`tests/spu2_live_bus.c`). Not built into the executable yet (the
Makefile's source list omits it until it is wired).

**Step 4 on gameplay: the stage equals the fork over AREA18 (lane SOUND-4, 2026-12-07).** The
capture `capture_sound_original.py g42_area18_area14 0 130 --spu --iop-ticks --events --stages
--fx` (decomp `build/sndpics/orig/g42_area18_area14/spu_fx_r0_130`, kept) holds 2.15 s of AREA18
play with core 1's voices sending to its effect: both cores' effect areas at every loop top, the
fork's per-core stage taps (pcsx2-agent 0.12) and its event log. In it no effect, volume or mode
register is written; MVOL (0x3FFF), EVOL (0x1999 on both cores), AVOL and the mode hold on every
sample, and the effect input is exactly the voices' wet sum (`fx_in` = `voices_wet` on every
sample). `em_spu2_core` run from tap sample 1 on the stage taps' per-core dry and wet sums, both
effects resumed from fx row 1 (cursor 739, right channel next), reset to the original's memory at
each read: **both cores' effect memory equals the original's at all 127 reads (rows 3..129) and
core 1's output equals the fork's `out` on all 201,800 samples of both sides** (`make
test-spu2-core-gameplay`, `tools/test_spu2_core_gameplay_reference.py`, `tests/spu2_core_gameplay.c`,
about 2 s). Row 2 is excluded: the input filter has no history before the tap, so the first
interval's early writes differ (42 words; from row 3 on, with the history filled, every interval
is exact). Core 1's effect at gameplay levels (half-rate outputs to ~23,800) settled three rules
the title voice never reached, each with a mutation the test must catch:
- **The all-pass passes on the unsaturated difference.** The stage writes clamp(x - prior x
  vAPF) to memory but passes (x - prior x vAPF) x vAPF + prior on, from the unclamped difference;
  passing the saturated word (`EM_SPU2_MUTATE_APF_SATURATE`) breaks 5 reads and 82 samples. Found
  where the comb sum (~15,000) plus the all-pass feedback passed 32,767.
- **The upsampler's doubled taps are 16-bit.** The centre tap 16384 doubled is 32768, which
  saturates to 32767; every product with a half-rate output past 16,384 then rounds one lower.
  The exact 32768 (`EM_SPU2_MUTATE_UP_CENTER`) leaves 89 samples one LSB high, left side only
  (the louder side), all where such outputs are inside the filter's span.
- **Core 1 applies its DIFF source pair to the opposite channels from core 0.** With the words
  the exporter's LIBSD run writes (the same on both cores), core 1's DIFF reflection writes drift
  from the original once the previous lap carries sound (123 of 127 reads differ); with the pair
  exchanged every read is exact (`em_spu2_core_effect_mode`; `EM_SPU2_MUTATE_CORE1_DIFF` the
  undo). A cold boot under the 0.12 fork with the event log (every write from reset) shows the
  IOP writing 0x17A8 / 0x0C74 to both 0x324/0x326..0x32A (core 0) and 0x724/0x726..0x72A (core 1);
  states saved before 0.12 seed the register record from IOP reads, and those return core 1's
  pair exchanged (every guided take and the title state), as the fork's mixing uses it. So the
  exchange is the emulator's decode of core 1's two registers, not something the game writes.
  Whether the console decodes them the same way is not known; the port follows the fork (the
  oracle of every capture). The title test runs core 0 only, so it cannot see this. Sony's SPU2
  Overview v6.0 does not settle it (lane SOUND-5): of the effect registers its register list
  (chapter 3, pp. 39-67) documents only ESAH/L (p. 59), EEAH (p. 60) and EVOLL/R (p. 64), and
  section 2.5 (p. 33) leaves the effect's procedures to the sound library document. The choice
  is the user's (LAUNCHER_OPTIONS.md "Core 1's reverb DIFF source pair"). Until they answer both
  decodes are built behind one switch (`EM_SPU2_CORE1_DIFF_EXCHANGED`, `EmSpu2Core.
  core1_diff_exchanged`): Original decodes as written (b); the fork comparisons select (a).
The title tests (`make test-spu2-effect-output`, `test-spu2-reverb-memory`) still pass with all
three rules (their levels never reach them). Still not proven: saturation of the reflections'
and combs' words (never reached), modes other than 4, register writes at their event-log sample
(this window has none), the startup sounds' and movie's routing.

**Register writes at their sample; the stage over AREA11 (lane SOUND-5, 2026-12-07).** A second
window, `capture_sound_original.py g02_area11 0 250 --spu --iop-ticks --events --stages --fx`
(decomp `build/sndpics/orig/g02_area11/spu_fx_r0_250`, kept; 4.15 s from the take's start), has
core 0's effect sending and one 0x16 inside it: the event log writes EVOL 0x1999 then 0x3FFF on
both cores at tap samples 198,614 and 198,615, and the stage tap's `evol` column changes at
198,615; the fork's return is floor(fx_out x EVOL of the same sample) on every sample of both
cores. So a write takes effect from its event-log sample, and EVOL scales the return as it is
mixed, not as it is made (the return mixed into sample n was made at n - 1). The stage now does
that: `em_spu2_reverb_process_unscaled` keeps the return before EVOL and `em_spu2_core_step`
applies `em_spu2_reverb_return` when it mixes it, so the caller sets a register before stepping
the sample the log names. With it **both effects' memory equals the original's at all 247 reads
and the output on all 395,598 samples of the window** (cursor 14097, right channel next at tap
sample 1; `make test-spu2-core-gameplay`, which now runs both windows); EVOL set one sample later
gives 2 differences. MVOL is not written in either window.

What wiring it into the live output needs, item by item (each is evidence, not code):
1. **Producers in buses.** The live producers each add a float mix (`em_bgm.c`: SFX ring, startup
   sounds, stream voices, movie sound). The stage needs each producer's voices as four integer
   sums: core 0 / core 1, dry / wet. Known: voices 0..23 are core 0, 24..47 core 1 (1.1.1); the
   SFX driver's EON mask is its command 0xC (`em_sfx_bank.c` `driver->effect`; the title capture's
   exchanges send 0x7F0 then 0xFF0: voices 4..10 / 4..11 send, the stream voices 0..3 do not). The
   initialization (`probe_spu2_initialization.py --game-effects --full-game`, run again by this
   lane: PASS, 1,018 stable bytes) writes VMIXL / VMIXR = all 24 voices on both cores and VMIXEL /
   VMIXER = 0, so every voice is dry and only EON makes a voice wet; the SFX driver's bus render
   follows that (`em_sfx_driver_render_bus`). Measured since (lane SOUND-6, "The startup and
   movie routing"): the startup sounds are core 0 voices 4..9, dry and wet; the movie is core 1's
   sound data input, dry only; the stream voices are core 0, dry only (VMIXEL / VMIXER leave
   voices 0..3 out); the movie wrapper writes MMIX 0xFFCC on both cores.
2. **Register timing.** EVOL: every 0x16 the game sends (`func_001AC480` 0x5998 at the title
   menu, 0x3FFF in `anim_frame_top_b`, 0 / table values in `func_001B82D0`, `func_001B6AE0`,
   `func_00118828`), applied at the driver wake that runs it (`em_iop_stream` keeps the words).
   The fork's stage tap over AREA18 (g42 rows 0..130) holds EVOL 0x1999 on both cores and both
   masters at 0x3FFF throughout; the event log has every register write's sample (lane SOUND-3).
   An EVOL write takes effect from its event-log sample, on the return mixed there (AREA11,
   "Register writes at their sample", lane SOUND-5).
   MVOL: zero after the initialization; the movie wrapper mutes and restores it
   (`probe_spu2_master_restore.py`); measured on the boot capture (lane SOUND-6): each write
   lands from its event-log sample, the tail's mute 4,093 samples before the movie's ADMA stops.
3. **Effect memory at start.** The original's effect areas hold whatever ran before (the boot's
   tail); the port starts them at zero. Inaudible after the first few seconds of decay, but a
   first-seconds comparison must start from a read of the area.
4. **Envelope, loops, pitches.** The live voices' envelopes and loops are not proven against an
   isolated original voice (the measured voice's attack is inside its silent first block; the
   rate-0x7F sustain steps -5 about every 32,768 samples, from ENVX snapshots only). **Since
   lane SOUND-6:** releases, the rate-0x7F steps (the first 30,720 samples into the sustain) and
   28 pitch values are proven on two windows ("Loops, releases and the sustain"); a SFX loop
   wrap is still not captured. **Since lane SOUND-7:** slow releases and the key-off's counter
   on AREA18's ENVX reads, loop passes by construction and their ENVX ("Slow releases and loop
   passes"); a loop pass's sum stays uncompared, exponential releases do not occur.
5. **Comparison.** The stage against the fork's tap over isolated sounds (done, the title
   voice), then real gameplay windows: AREA18 done on the fork's own per-core sums ("Step 4 on
   gameplay"); next the port's own producers' sums against the same columns, then windows with
   register writes; only then the Original default.

**The envelope steps first (lane SOUND-5, 2026-12-07; in the Original output).** The port's
SFX voices now equal the original's per-core voice sums sample for sample. Capture:
`capture_sound_original.py g02_area11 0 250 --spu --iop-ticks --events --event-reads --stages`
(decomp `build/sndpics/orig/g02_area11/spu_reads_r0_250`, kept; `--event-reads` is new: the
event log then holds every register read, among them the driver's ENVX polls). Core 1 is silent
until the window's key-ons (one voice at tap sample 122,667, two at 143,365), so every voice it
sums is keyed inside the window. The port's SFX driver, driven with the commands the event log
rebuilds (its VOL / ADSR / SSA / PITCH writes and its keys, each from the sample it takes effect
in) over the samples the registry exporter decodes from the capture's SPU2 memory, renders core
1's dry and wet buses equal to the fork's `voices_dry` / `voices_wet` on all 199,402 samples, and
every one of the 24,528 ENVX reads of core 1's voices equals the model's envelope (`make
test-spu2-sfx-voices`, `tools/test_spu2_sfx_voices_reference.py`, `tests/spu2_sfx_voices.c`,
about 1 s). The rule it settled: **the envelope steps before the sample it scales** (output
frame n since the key-on uses ENVX after n + 1 steps). The port stepped it after (ENVX after n
steps): exact on the title voice, whose attack lies inside its silent first block, but on voice
24's fast exponential attack (ADSR1 0x80C0, rate 0) the decay ran one sample late, 44 ENVX reads
up to 8 high and 1,060 samples one LSB high (`EM_SFX_MUTATE_ENV_LATE` restores it and must fail).
The ENVX reads also bound the curves themselves: the exponential attack (two steps of 14,336,
then four samples per step above 0x6000) and the exponential decay (-8 x level >> 15, floored,
every two samples at rate 48, from 32,767 down to 3,231) match the model on every read, and all
three sounds end by the non-loop end rule (ENVX 0 at the read after it). Not covered: the
sustain phase's steps (voice 25 holds 32,767 at rate 0x7F for 18,500 samples, under one step's
32,768), core 0 (its stream voices sound from before the window), loops, releases, the command
timing (the IOP tick phase).

**Core 0's stream voices (lane SOUND-6, 2026-12-07; in the Original output).** The stream
backend's own voices (`em_iop_stream.c` `spu_key_on` / `spu_sample_bus`, the live music producer's
SPU2 side) equal the original's core 0 voice sum sample for sample. Capture:
`capture_sound_original.py g42_area18_area14 0 130 --spu --iop-ticks --events --stages
--spu-ram 0x5010:0x8000` (decomp `build/sndpics/orig/g42_area18_area14/spu_stream_r0_130`,
kept; `--spu-ram` is new: a span of SPU2 memory at every vsync, `spuram.tbl`). It replays the
same machine as `spu_fx_r0_130` (the tap and event log are byte-identical). Core 0 is silent
until the music stream's key-on inside the window (core 0 voices 0 and 1, tap sample 14,816),
which makes it a silent-start window for core 0. The stream's data is not in the event log: the
driver DMAs it through core 1's transfer address into word 0x2808..0x6808 (each voice's two
0x1000-word halves, voice 0 at 0x2808 and voice 1 at 0x4808, pitch 0x1000, looping over both
halves), one half about every 14,400 samples. The test rebuilds each DMA at the sample its
transfer ends (ATTR's transfer bits back to 0), with the bytes of the first vsync row after it,
after checking that every change between rows lies in a DMA's span and each span holds until the
next DMA to it (16 DMAs). Driven with the window's register state, the event log's VOL writes and
key-ons and those DMAs, the backend's frame equals core 0's `voices_dry` on all 103,306 samples
(86,778 sounding), and core 0's `voices_wet` is 0 throughout: its VMIXEL/R (0xFFF0) keep voices
0..3 out of the effect, so **the streams play dry only** (`make test-spu2-stream-voices`,
`tools/test_spu2_stream_voices_reference.py`, `tests/spu2_stream_voices.c`, about 3 s). The
truncating decode (`EM_IOP_MUTATE_TRUNCATE`: 85,498 samples) and the plain decoded sample
without the Gaussian (`EM_IOP_MUTATE_NO_GAUSS`: 86,617) must fail. One live change: the
backend's envelope now steps before the sample it scales, the SFX voices' measured rule ("The
envelope steps first"); this window cannot see the order (`EM_IOP_MUTATE_ENV_LATE` passes too):
the stream's first 1,635 samples after the key-on are silent data, and its exponential attack
(ADSR1 0x8080) and fast exponential sustain increase (ADSR2 0x808A) reach 32,767 inside them.
Not covered: the backend's own disc reads, buffer fills and tick timing (the DMA bytes and the
key-on sample come from the capture; `IOP_STREAM.md` has the command-level proofs), volume
sweeps.

**The startup and movie routing; the movie wrapper's master mute and restore (lane SOUND-6,
2026-12-07).** Capture: `capture_spu2_voice.py boot_movie` (decomp
`build/fork_refs/spu2_voice/boot_movie`, kept; the new `boot` job taps from a cold boot's first
step with the event log and the stage taps, 187.4 s: the initialization, the attract E900 movie
played out, the title). What it shows:
- **The movie's sound is core 1's sound data input** (its ADMA: core 1's 0x1B0 bit 1, BVOL
  0x7FFF), not voices: core 0 and every voice are silent from the boot to the title. The movie
  wrapper writes MMIX 0xFFCC on both cores (MSND and MSNDE, MIN dry but not MINE, SIN dry): the
  movie plays dry, without reverb. The input as the tap shows it before BVOL is the port's
  decoded PCM (`build/movie_test --pcm` over `assets/startup/intro.mov`) times 0x7FFF, floored;
  then BVOL and the master, each product floored. PCM frame k plays at tap sample 1,102,312 + k
  (vsync 1565 + 411 samples), except the first 6,144 frames (12 x 512), which play as zeros.
  They hold sound (-10,741..8,592; an earlier note here said "all -1..0", which was wrong): the
  feed's first pass after the key-on overwrites them (IOP_STREAM.md "The PCM input path"). The ADMA runs from sample 1,090,042 to 8,813,716; the PCM's last 34,388
  frames (at most 2 in magnitude) are not played.
- **Masters:** both 0 from the initialization; 0x3FFF at sample 1,085,155 (as the movie starts),
  0 at 8,809,623 / 8,809,624 (core 0, then core 1: the wrapper's tail mute, 4,093 samples before
  the ADMA stops) and 0x3FFF again at 8,815,276, followed by the effects' reconfiguration and EVOL
  0x5998 (the title). Each MVOL write lands from its own event-log sample, like EVOL.
- **The startup sounds** (the title's notes, `em_startup_audio`) are core 0 voices 4..9, keyed
  from sample 8,848,866, wet as well as dry (core 0's VMIXEL / VMIXER 0x3F0; their wet sum equals
  their dry sum on all 146,313 sounding samples).

The stage now has the sound data input (`em_spu2_core_step_input`: MIN / MINE and BVOL;
`em_spu2_core_master`). Driven by the event log's MMIX, ATTR, MVOL, EVOL, AVOL, BVOL and
ADMA writes and the movie's PCM on core 1's input, it equals the fork's output on all 8,848,866
samples up to the title's first key-on (7,698,879 sounding; `make test-spu2-movie-route`,
`tools/test_spu2_movie_route_reference.py`, `tests/spu2_movie_route.c`, about 15 s; since lane
SOUND-10 the input is the driver records' mix). The decoded PCM as the input, without the records'
0x7FFF (the test's `unscaled` case), gives 4,697,491 differences, and the
masters held through the tail's mute 4,092 (the movie's last 85 ms; since lane SOUND-9,
2026-12-07, the port sends the mute, 002036E0's two 0x28 with zero masters when its feed loop
ends (SOUND_SECOND_HALF.md 5 item 12), and since lane SOUND-8 001F9BF0's 0x28 that sets the
masters back to 0x3FFF at the movie's end; the port's samples around them are not compared).
**The 0x7FFF is the sound driver's record volume** (lane SOUND-10, 2026-12-08): 00206520's
command 0x4A sets records 0 and 1 to (0x7FFF, 0) and (0, 0x7FFF), and the driver's mixer 0x3030
multiplies each sample by it before the SPU2 takes it (IOP_STREAM.md "The PCM input path"); the
stage applies no factor of its own. The silent start, the latency, the ADMA's start and end and
BVOL come from the translated driver and EE feed too: `make test-iop-pcm-input` gives the
original's core 1 input on 8,848,864 of 8,848,866 samples of this capture (the 2 inside the
stop's tick), and stops with ADMA off and BVOL 0 on all 8 kept movie ends.

**The stage in the Original output (lane SOUND-6, 2026-12-07).** The live mixer (`em_bgm.c`
`bgm_render`, the audio thread and the offline replay pull alike) now runs every producer
through `em_spu2_core` (`src/game/em_spu2_live.{c,h}`): each producer gives its 48 kHz frames as
per-core integer sums from the same pass that made its float output before (`em_sfx_mix_bus`:
the SFX driver's buses, voices 0..23 core 0 and 24..47 core 1, dry and EON-wet;
`em_stream_live_mix_bus`: the stream voices, core 0 dry only, with the 0x16 command's EVOL writes
at the ring frame the backend rendered them; `em_startup_audio_mix_bus`: the title's notes, core
0 dry and wet; the IOP backend's core 1 input, the driver records' mix of the movie's PCM, through
`em_stream_live_mix_bus`), and the
stage's output (core 1's) is the device's, x / 32768. The registers are those the captures show
in play: MMIX 0xFFCC on both cores, ATTR's effect write on, both effects in mode 4
(`assets/spu2/effects.emrv`; missing, the effects stay off with a message), AVOL 0x7FFF, core 1's
BVOL and both cores' MMIX from the driver's commands 0x46 / 0x47 / 0x4E (BVOL 0 outside the movies), the masters 0x3FFF, EVOL from the 0x16 commands. `EM_SOUND_DRY_MIX=1`
(`EmSettings.sound_dry_mix`) keeps the dry mix as a comparison switch. Every part is proven on
the fork: the stage itself (`make test-spu2-effect-output`, `test-spu2-core-gameplay`,
`test-spu2-movie-route`), the SFX voices (`test-spu2-sfx-voices`) and the stream voices
(`test-spu2-stream-voices`) on their buses; the replayed New Game movie's WAV is the stage's
transform of the PCM bit for bit (`tools/test_replay_movie_audio.py`).

Before / after, on the comparison windows (the original's final output, core 1's out):

| Window | Samples | The dry mix (the Original output until now) | The stage |
|---|---|---|---|
| AREA18 g42 rows 0..130 (core 0: the port's stream voices; core 1: the fork's sums) | 206,612 per side | 206,131 differ | 0 (203,404 compared after the effect's warm-up row) |
| AREA11 g02 rows 0..250 (core 1: the port's SFX voices; core 0: the fork's sums) | 398,804 per side | 398,243 differ | 0 (395,598 compared after the warm-up row) |
| The E900 boot (the movie on core 1's input) | 8,848,866 frames | 5,000,295 frames differ (up to 10,741: the tail's mute) | 0 |

The dry mix differs on nearly every sounding sample (no master volume, no reverb return, the
movie unscaled). The rows are per-window proofs of each producer's buses through the stage,
not a whole-game run: the live command timing (the IOP tick phase, SOUND_SECOND_HALF.md 5) is
not part of them. The sound comparison chain (`tools/test_sound_second_half_reference.py`, the
command level) is unchanged by the stage.

**Loops, releases and the sustain (lane SOUND-6, 2026-12-07; in the Original output).** Two
longer windows with the event log's register reads (`capture_sound_original.py <take> R0 R1
--spu --iop-ticks --events --event-reads --stages`, decomp `build/sndpics/orig/`, kept):
g02_area11 rows 0..1500 (`g02_area11/spu_reads_r0_1500`, 25 s of AREA11 from the take's start,
of which the earlier `spu_reads_r0_250` is the first 250 rows) and g46_area17_ramp rows 230..600
(`g46_area17_ramp/spu_reads_r230_600`). AREA17's first 230 rows DMA its banks into SPU2 memory
(core 0's transfer address: words 0xD0000, 0x99000, 0xB6C40, 0x91000), so a window from row 0
decodes stale samples; from row 230 its first SPU2 memory read holds what the window plays (the
row-0 capture `spu_reads_r0_600` is kept as the record of that). The test now drives both cores:
every SFX voice's register writes and keys, the EON changes (VMIXEL writes, command 0xC), and
each core's sum is compared wherever the voices the model cannot know are silent (core 0's
stream voices 0..3, and voices sounding from before the window: from a zero ENVX read to their
next key-on). Both windows: **0 of 1,569,629 and 0 of 408,578 core samples differ, 0 of 258,258
and 0 of 66,761 ENVX reads** (`make test-spu2-sfx-voices`, about 3 s), over 17 + 11 samples at 15
+ 13 pitch values, 74 + 25 key-ons and 4 + 20 key-offs (linear releases from the sustain and
from the attack: AREA17 keys four voices off one sample after their key-on, and the release runs
from the first attack step, 14,336 - 8 a sample), and three looping samples.

The rule it settled: **the envelope's rate counter is emptied only by a key-on or a step, not by
a phase change, and the decay phase counts its sample before it compares the level with the
sustain level.** Every voice here uses ADSR1 0x80FF (exponential attack at rate 0, decay rate
0xF, sustain level 0xF = 0x8000): the attack ends at 0x7FFF, one decay sample adds the decay
rate's 0x800 of the 0x8000 a step needs (one step every 16 samples at rate 60) and hands over to
the sustain, whose rate 0x7F (linear decrease, ADSR2 0x5FD0 / 0x5FCB: one step of -5 every
0x8000 samples) then takes its first step 30,720 samples later, not 32,768: the ENVX reads put
it 30,717..30,745 samples after the key-on on every voice of both windows (14 voices; then every
32,768). The port emptied the counter at the change (`EM_SFX_MUTATE_SUSTAIN_FRESH` restores it
and must fail: 4,885 + 783 samples one LSB off, 496 + 121 reads 5 high). The change is in
`em_sfx_envelope_step`, which the stream backend shares. A key-off still empties the counter,
unmeasured: every release in these windows steps every sample (AREA11's game writes ADSR 0 / 0
before its key-offs, a release at rate 0; AREA17's ADSR2 0x5FCB releases at rate 0x2C, -8 a
sample), so a carried counter would not show (a build that keeps it passes both windows).

**Slow releases and loop passes (lane SOUND-7, 2026-12-07; nothing changed in the output).** A
third window, `capture_sound_original.py g42_area18_area14 200 600 --spu --iop-ticks --events
--event-reads --stages` (decomp `build/sndpics/orig/g42_area18_area14/spu_reads_r200_600`, kept),
holds AREA18's five key-offs of a looping sound at ADSR2 0x5FCE (release rate 14 << 2 = 56: -8
every 8 samples) and six of its own SFX voices that play on past their loop ends (the fork's
`endx` events with the voice still sounding; two more are among the voices keyed before it). Its voice sums cannot be compared: core 0 carries the
music throughout and core 1 two looping voices keyed before the window, which the model cannot
know. Its ENVX reads can: all 55,794 reads of the window's own voices equal the model, and they
settle the key-off rule left open above: **a key-off empties the rate counter** (a build that keeps
it, `EM_SFX_MUTATE_KOFF_CARRY`, puts 87 reads off; the earlier windows cannot see it). The test
now asks each mutation to fail on some window, not on every one (`make test-spu2-sfx-voices`).
- **Past the loop end:** the sample data after a loop jump is exact by construction: the
  registry exporter decodes the loop body a second and a third time with the ADPCM history
  carried over the jump and refuses a sample whose third pass differs from its second
  (`sample_pcm`, "loop body does not settle"), so the one stored body is what the SPU2 decodes on
  every later pass; the six voices' ENVX reads show they sound on, unchanged by the jump. The
  sum over a loop pass is not compared (no window has a looping SFX voice on a core free of
  unknown voices).
- **Exponential releases** do not occur: no audible entry of the 34,500-entry registry sets
  ADSR2's release mode bit (0x20), and the stream backend's voices release linearly (ADSR2
  0x808A). The model's exponential decrease is the decay phase's, proven above.

Not covered: no voice in either window plays past its loop end (the three looping samples are
keyed off at most 30,322 of 43,428 source samples in), so the SFX side's loop wrap is unproven
on the fork; the stream voices' loop is proven (`test-spu2-stream-voices`). Exponential
releases and other ADSR1 values (the windows use 0x80FF and 0x80C0) are not in these windows.

**The non-loop end (`SOUND_SECOND_HALF.md` 5 item 8; lane SOUND, 2026-12-07; open).** The
title voice (30,324 samples, end flag 0x1) is still on at the driver's ENVX snapshot of the
wake ~32,989 output samples after its key-on and off at the next (~33,184). AREA18's 0x7E6
(sample 1866 of the SFX registry: 10,192 samples, 364 blocks, end flag 0x1 in SPU2 memory at
0x16F5C0, pitch 0x540; `capture_sound_original.py g42_area18_area14 0 130 --iop-ticks --spu`,
decomp `build/sndpics/orig/g42_area18_area14/spu_r0_130`, kept) reads ENVX 0 at the 159th wake
after its key-on wake in both repetitions (voices 36 / 37 and 40 / 41; 0x3EE's voices 38 / 39
at the 213th). With one snapshot latency for both (the key-on wake's snapshot shows two
envelope steps in both captures) no single end rule fits both voices: the title voice ends no
earlier than 16 source samples before its last sample, 0x7E6 at least ~5 before its last; the
rules "on entering the end block" and "after the end block's last sample" each fail one of
them. The snapshot's sample time is not fixed: the fork mixes lazily (its EXACTNESS.md AUD-02)
and the driver reads ENVX voice by voice after the wake's commands. Settles it: a per-voice
end event on the tap's sample axis from the fork (the FORK-SPU2 lane's request list), or a
voice whose last samples are loud in an isolated window. `em_spu2_voice` ends a voice when
its window passes the end block's last sample, which fits the title voice only.
**Settled on the fork's per-voice end events (lane SOUND-3, 2026-12-07).** pcsx2-agent 0.12's
event log puts every KON write and every voice's `end` (ENDX set and ENVX 0) on the tap's sample
axis (`tools/capture_sound_original.py g42_area18_area14 0 130 --iop-ticks --spu --events
--stages`, decomp `build/sndpics/orig/g42_area18_area14/spu_events_r0_130`, kept). For every
repetition of 0x7E6 in the window (voices 36..43: pitch 0x540 twice, 0x3EE twice, two voices
each) the end lands on the first output sample n after the KON write with
floor(n x pitch / 4096) = 10,176, i.e. **the source index reaching the sample's length minus 16**
(10,192 - 16; one sample earlier the index is 10,175 at both pitches); a looping sample's ENDX in
the same window (12,152 samples, voices 34 / 35 at pitches 0x2AC / 0x285) is set at index
12,136, the same place. With 0x7E6 that is 46 output samples before the port's old rule (the index
passing the last sample), the "at least 26" SOUND_SECOND_HALF.md 5 item 8 inferred. The title
voice's snapshots (on ~32,989 samples after the key-on, off at ~33,184) fit it too: the rule ends
it at 32,990. `em_sfx_bank.c` now ends a non-looping voice there (`EM_SFX_END_LEAD`); the stage
model is PCSX2's (the fork is the emulator), the manual does not give the latency.

**The live voice path (lane SOUND-2, 2026-12-07; in the Original output).** The two live
differences "Voice path" found are fixed, and the live path is proven against the same capture:
1. **ADPCM decode rounds everywhere the port decodes**: `em_iop_stream` (`adpcm_decode`), the
   SFX registry exporter (`tools/export_sfx_registry.py` `decode_blocks`) and its native mirror
   (`src/assetbuild/ab_sfx.c`), and the port's own Python decoder `tools/spu2_adpcm.py` (the
   startup-audio, opening and Roger media and AREA11 SFX exporters used the decomp's
   `tools/audio_export.py` `decode_adpcm` before; the native mirror `ab_audio.c` rounds too). The
   decomp's `decode_adpcm` is fixed on its branch `sound2`. Re-proven native = Python:
   `compare_native.py --python` over startup_audio, opening_media, roger_media, sfx_registry,
   area00/01/02/04/06/13/19/22_sfx, sfx_registry_final (only json-meta capture fields differ),
   then re-pinned. The re-exported files differ from the old ones (every sample with a nonzero
   prediction can move by a few LSB).
2. **Gaussian over i..i+3 in every live renderer**, through one header (`em_spu2_gauss.h`: the
   public table, the floored products, Q15 gains; `em_spu2_dsp` now uses it too): the SFX driver
   (`em_sfx_driver_render`: ENVX and the volume as floored Q15 products, the voice's float output
   an exact multiple of 1/32768), the stream voices (`em_iop_stream` `spu_sample_bus`: the next
   block's first three samples decoded ahead from the current history, without touching NAX, LSA
   or the flags, which change only when the voice enters the block as before) and the startup
   sounds (`em_startup_audio_mix`; its notes' ADSR is still not applied, as before).
3. **The non-loop end, output only**: a non-looping voice is silent once i + 3 passes its last
   sample (the measured title voice's end, "The non-loop end"), while the SFX voice record and its
   ENVX feedback keep their end rule (the source index passing the last sample) until
   SOUND_SECOND_HALF.md 5 item 8 is settled: the command-level comparisons are unchanged.
**Evidence.** `make test-spu2-voice` now also takes the capture's sample from its SPU2 memory,
decodes it with the registry exporter's own `sample_pcm`, keys two voices in the port's SFX driver
(`em_sfx_driver_apply` KON) and renders them with `em_sfx_driver_render` (`tests/
spu2_live_capture.c`); with the core chain added (not in the live output yet) it equals the tap
over the 1,900 samples on both sides, at the same key-on sample (153772) as `em_spu2_voice`, and
the old truncating decode gives 374 differences. Tests that encoded the old behaviour were
updated (`test_area11_sfx_runtime.py`'s independent model, `startup_audio_test.c`'s expected
samples, `spu2_output_test.c`'s check that the comparison bus differs, the observer patch
anchors, the independent decodes of `test_iop_stream_reference.py` and
`test_area01_assets_reference.py`). The comparison-only bus of `em_spu2_output.c` still
interpolates over i-3..i (the window the capture refuses); step 4 replaces it.
**Why earlier sound proofs passed with a truncating decoder.** None of them compared a decoded
sample with the original's output: IOP_STREAM.md's continuity check compared the backend's played
samples with "an independent decode" in its test that used the same truncating formula (a
buffer-path proof), the AREA01 registry re-derivation decoded with the same rule, the SFX runtime
test's "independent SPU2 model" was written with linear interpolation, and the registry export
cross-checked itself against the decomp's truncating `decode_adpcm`. The rule was a stated model
("no rounding", IOP_STREAM.md) until an isolated original voice measured it.
`make test-spu2-stream-voice` (`tests/spu2_stream_voice_test.c`) runs the stream backend's own
voice (`spu_key_on`, `spu_sample_bus`) and `em_spu2_voice` over the same ADPCM in SPU2 memory (every
filter and shift, a loop start, a repeating end, a non-repeating end) at pitches 0x1000, 0xEB3 and
0x2000 with a held envelope: 0 of 12,400 samples differ, and the model's window one sample
earlier is caught in every case (3,985 / 3,958 / 3,990 / 332 differences).
**Not proven:** ~~the stream path has no isolated stream voice on the fork~~ (proven on a stream
capture of its own by lane SOUND-6: "Core 0's stream voices"); the envelope's curves on the live paths; pitches other than 0xEB3, envelope curves, the attack's
first samples (the measured voice's first block is silent) and the core stage.

**State of the output today (since 2026-12-07, lane SOUND-6).** The live render runs the core
stage ("The stage in the Original output"): the Original profile plays the SPU2 reverb, the
effect return, the master volumes and the core routing. Since lane SOUND-10 (2026-12-08) the
movies' sound comes from the translated PCM input path (IOP_STREAM.md "The PCM input path"):
the record volumes (stereo 0x7FFF per side, mono 0x3000 to both), the silent first 6,144 PCM
frames, and core 1's BVOL 0 and ADMA off at a movie's end. The movie wrapper's master mute at a movie's tail (MVOL 0 on both cores six fields
before the movie's end) is sent since lane SOUND-9 (2026-12-07).
The movie's end itself is sent since lane SOUND-8 (2026-12-07): 001F9BF0's 0x28 (both masters
0x3FFF) and 0x15 (effect mode 4, EVOL 0 until the next 0x16; IOP_STREAM.md). The fork's event log
shows 0x15 turning the effect off and on again within 2 samples around the mode's registers; the
stage keeps the effect on through it (its registers already hold mode 4).

What remains uses only the public sources: the voice stages (Gaussian, ADSR,
voice volume, from PSX-SPX), the per-core dry/wet voice sums (24 voices per
core from the PS2SDK register layout; EON from PSX-SPX's reverb mode), the
reverb equations with a reverb-buffer write enable (PSX-SPX's SPUCNT bit 7, the PS1 reverb master
enable; nothing here maps it to an SPU2 register) and the signed effect-return (EVOL)
output gain, and register names/offsets from PS2SDK. The PS1-to-SPU2 correspondence of the PSX-SPX parts is unmeasured
(below). The core stage, master volumes and core routing are to be restored
from the archived revision and checked against Sony's SPU2 manual and against
the fork's SPU2 tap (`FINISH_LINE.md` section 33).

No PCSX2, ARMSX2 or `pcsx2-fork` implementation source was opened. The fork is
used through the permitted decomp session/video-comparison interfaces as a
black-box reference. No external code or library was added.

The original game configuration is read locally by the existing instruction
oracle from the user's driver and captured resident LIBSD. It is not embedded
in source. No original executable, register image, coefficients from the game,
PCM, audio recording or other disc data belongs in the commit.

## What is implemented

`em_spu2_dsp.{c,h}` implements the public 512-entry Gaussian table, four-product
interpolation, signed gains, ADSR, and fixed/sweep volume registers. The table's
little-endian FNV32 is `637bada7`. Negative products round downward. The current
public envelope description distinguishes exponential attack shift ranges and
all-ones rate freezes. These differ from the existing model.

`em_spu2_reverb.{c,h}` provides a bounded caller-owned effect area, reflection,
comb and all-pass stages, signed effect-return gains, and a 39-tap half-rate
filter. It runs at 48 kHz with alternating half-rate channel calculations.
The caller supplies every game parameter and memory region.

These are implementations of the documented equations. PS1-to-SPU2
correspondence, internal rounding/saturation order, filter phase, sweep edge
cases and key-on startup delay require measurements. Synthetic tests do not
establish any of those as fork-exact.

`em_spu2_output.{c,h}` separates the 48 voices into two cores' dry and wet buses.
It has no core stage: effect return, core clipping, master volumes and routing
between the cores are not implemented yet (see "Sources" above; `FINISH_LINE.md` section 33).
Noise is refused by the experimental path (no tone in the game's banks sets it: FINISH_LINE.md section 24, R04). Samples still come from the existing registry,
including its predecoded repeat body; repeated ADPCM history is not newly
proved here.

The only runtime change in `em_sfx.c` is an include and the call in `render_to`.
With `EM_SPU2_OUTPUT_TEST` unset, it delegates to the existing renderer. The
comparison-only value `voice` selects the experimental **pre-core dry SFX
bus**. It does not select a completed SPU2 output profile.

The observer sees the already scheduled command ring after rendering up to
the upcoming IOP tick, when the existing driver applies those same commands.
It never changes the commands, sequencer, timing, driver records, legacy
envelope, status replies or allocation. The original renderer still advances
all of those. This deliberate separation is why the new ADSR does not yet fix
the legacy feedback's known sustain-step difference.

Synthetic tests verify unchanged driver bytes and default PCM after each
render chunk, exact command boundaries, split-render invariance, both cores'
effect masks, non-loop/loop history and volume signs.

## Private game settings

`python3 tools/export_spu2_effects.py` executes the original driver dispatcher
and resident LIBSD for both cores and every supported effect mode. The
exporter writes only ignored `assets/spu2/` files. It builds the IOP image
from the disc's LIBSD and SNDN2DRV modules; when the fork's panel IOP capture
is present it also checks that image against the capture (docs/DISC_ONLY.md
"disc-spu2").

The original `func_001FB210` definition sets mode 4 on both cores, effect
endpoints `0x1FFFFF` and `0x19FFFF`, and initial effect returns zero. The exporter
derives the tap addresses and coefficients by executing the original setters,
rather than inserting a named public preset. Its MMIO view does not alias low
IOP RAM. The focused effect-setting oracle does not establish boot-time master
volumes or MMIX. Those are intentionally not invented.

The C wrappers also enqueue `0x17` and `0x18`. A focused instruction-oracle
probe of both cores, in the captured effect context and with arguments 0, 1
and `0x1234`, observed effect-register writes but no master-volume or MMIX
writes. It did not independently assert the resident effect mode. This does
not establish complete command semantics or recover the missing core setup.
Receipt: `build/spu2-output/core-command-probe.json`; the local reproduction
script is retained alongside it.

The private format, loader validation and measurements are described in the
source files. The export is a configuration input, not evidence that the
reverb waveform or whole mix is correct.

## Tests and captures

Fast tests (no disc, emulator, device or window):

```sh
make test-spu2-output
```

The tests compile with warnings as errors, ASan and UBSan. Deliberate production
mistakes must compile and then fail unchanged assertions: Gaussian phase,
exponential envelope scaling, fixed-volume sign, effect routing, and the reverb
cases. The comparison tests also reject a one-LSB audio change, malformed
formats, missing coverage and uncertain alignment.

The existing SFX runtime test only gains the new source filenames in its
compile command. Its expected samples and assertions are unchanged.

An opt-in original capture uses the decomp's `ForkSession`, a fresh ignored
output folder and `../extermination-decomp/build/.pcsx2.lock`:

```sh
python3 tools/capture_spu2_output.py --help
```

It starts a hidden session and closes only its own session. Existing user
sessions, states and locks are not stopped or replaced. The fresh receipt is
`build/spu2-output/original-authorized/receipt.json`; the WAV and synchronization
records stay beside it. It recorded 1,441,442 stereo PCM16 frames at 48 kHz:
30.030 seconds over 1,800 post-New-Game loop ticks. Sample count minus measured
SPU2 clock ranged from -1.065 to +0.760 samples. The session was closed and the
shared lock released.

There are 24 age-zero EE voice observations in that window. They bracket
key-on at a loop boundary; they are **not exact SPU2 register-cycle key-ons**.
Their alignment uncertainty is approximately one field (801 samples).
Mixed windows containing these observations are not isolated-voice recordings.

The fork's documented `audio_tap` API provides the full post-master stereo
mix. It has no documented voice selection or mute/solo operation.
`memwatch_add` is EE-only; IOP log probes report containing-block timestamps.
Adding forced execution stops can affect timing, and writing memory shadows
does not establish that a hardware register handler ran. Exact isolated-voice
evidence therefore still needs an appropriate fork interface or a controlled
original-driver fixture with proven isolation and effect history.

Comparison:

```sh
make test-spu2-output-compare \
  SPU2_COMPARE_MANIFEST=build/spu2-output/example-private-manifest.json
```

Supply a real private manifest as documented by
`tools/test_spu2_output_compare.py`. No example capture or manifest containing
game material is shipped. The tool reports integer PCM max/RMS errors overall,
per channel and per supplied event. It does not fit gain, resample, search for
a favorable offset, discard unmatched tails, or treat a matching prefix as a
passing whole mix. Separate isolated reference/native WAVs and their isolation
evidence are required for per-voice claims. Uncertain alignment or incomplete
coverage prevents an exactness PASS even if compared samples happen to match.

## Part A results (historical, load timing retained)

The baseline build is warning-free. Before the output hook, the private asset
export and these checks passed:

- `newgame-control`: displacement **9.599849**.
- `make test-level-smoke`: first control, status and battery, including the
  unchanged sound checks and two presentation-retention checks.

The fresh original and native replay use the same recorded input prefix.
Twenty-four age-zero voice observations pair at identical replay segment and
offset, forming eleven distinct observation ticks. The corresponding 4,800-frame
mixed windows include music and other voices. All carry 801-sample alignment
uncertainty; **none is a per-voice comparison**.

| Comparison | Max absolute error (PCM16 units) | RMS error (PCM16 units) |
|---|---:|---:|
| Baseline, common whole-mix span | 46,826 | 7,587.507850 |
| Experimental dry voice probe, common whole-mix span | 47,547 | 7,588.309793 |
| Probe left channel | 45,501 | 7,492.728819 |
| Probe right channel | 47,547 | 7,682.701731 |

The common span is 1,435,835 stereo frames. The original has 5,607 further
frames (seven load ticks); these are reported as unmatched, not dropped from
an exactness claim. The whole-mix alignment starts at the same first post-title
tick and retains the internal load-timing difference. Neither run is bit-exact
or passes the comparison gate. The probe does not improve whole-mix RMS.

| Mixed observation group | Baseline max / RMS | Probe max / RMS |
|---:|---:|---:|
| 1 | 35,216 / 9,899.025 | 35,335 / 9,914.023 |
| 2 | 21,918 / 6,604.043 | 21,918 / 6,563.631 |
| 3 | 32,439 / 10,721.193 | 32,182 / 10,685.215 |
| 4 | 37,070 / 12,392.881 | 37,471 / 12,396.925 |
| 5 | 21,945 / 6,705.825 | 21,496 / 6,495.632 |
| 6 | 16,001 / 4,662.500 | 15,255 / 4,516.494 |
| 7 | 10,687 / 2,551.315 | 8,839 / 2,362.182 |
| 8 | 7,660 / 1,879.790 | 8,221 / 2,255.944 |
| 9 | 8,057 / 1,948.893 | 7,943 / 1,897.897 |
| 10 | 11,347 / 2,768.967 | 11,564 / 2,676.198 |
| 11 | 12,639 / 2,840.426 | 12,375 / 2,780.085 |

Receipts: `build/spu2-output/native-baseline-authorized/metrics.json`,
`build/spu2-output/native-voice/metrics.json`, and each directory's
`alignment-receipt.json`. Both `native.rec` files and the entire 93,943,931-byte
`ticks.jsonl` files are byte-identical between the native baseline and probe.
That proves preservation of this replay's logged behavior; it does not prove
the waveform. The missing wet/core/stream stages and timing differences are
known confounders. These mixed measurements cannot apportion their error
between individual voices, ADSR, interpolation and reverb.

The baseline means the captured **default dry output**. A binary hash was not
recorded at launch. Its recording finished before the subsequently reused
baseline executable was rebuilt; that executable's current hash cannot identify
the captured binary. Supporting timestamps and this limitation are retained in
`build/spu2-output/capture-binary-provenance.json`.

Candidate regression results:

- `make all`: PASS, zero compiler warnings (`build-final.log`).
- Isolated staged-index `make all`: PASS, zero compiler warnings
  (`build-staged-index.log`, source object IDs in `staged-build-receipt.json`).
  The exported index tree and its executable were removed after validation.
- `make test-spu2-output`: PASS, including the interpolation, envelope,
  volume, effect-mask and six reverb mistake controls (`units-final.log`).
- `make test-area11-sfx test-area11-sfx-reference`: PASS, with existing
  assertions unchanged (`unit-and-sfx.log`).
- `newgame-control`: PASS, displacement **9.599849** (`newgame-final.log`).
- `make test-level-smoke`: PASS; its complete host-speed tick log is
  byte-identical to the pre-hook baseline (`smoke-final.log`,
  `baseline-host-ticks.jsonl`, `final-host-ticks.jsonl`).
- `make test-level-smoke-ps2-drive`: PASS, all 20 live phases through
  AREA01 arrival, unchanged audio assertions and three presentation-retention
  checks (`smoke-ps2-final.log`). No pre-hook PS2-drive log comparison is
  claimed: that baseline attempt stopped on missing private AREA01 assets,
  which were regenerated before the successful candidate run.

All paths in this list are under ignored `build/spu2-output/`. No omitted check
should be read as passing.

## Part A2: aligned capture and offline stage measurements

The comparison follows the decomp's `VIDEO_COMPARE.md` recipe for
`demo_level_1019`: native `EM_PS2_DISC_DRIVE_TIMING=1`,
`EM_PS2_DRIVE_REPLAY` with the freshly measured original read latencies,
`EM_IOP_TICK_PHASE=68`, and fork title delay **0**. The fresh original prefix
contains 2,400 post-New-Game ticks. The owned headless fork session was closed
and its lock released. All recordings and original state remain ignored.

Ordinary `EM_INPUT_PLAY` did not activate the existing drive-replay anchor;
only the level-smoke path called that API. The private preparer therefore
adds an anchor at each replay segment's first input step, before the EE stream
work, and uses the same private binary for every native pass. Its exact patch
and source/binary provenance are retained under
`build/spu2-a2/native-observer/`. No tracked replay or shared audio source was
edited. All **57/57** measured reads were served; there were **zero misses
inside the recorded span**, zero unreached entries, and one reported miss
outside the span. Fifty-one reads use the existing two-tick nearby lookup.
The replay latencies happened to equal the current drive model in this prefix;
the replay activation and complete coverage were nevertheless checked.

The baseline, dense observer, and sound-log passes have byte-identical WAVs,
input recordings and frame traces. Each WAV contains 3,031,028 stereo PCM16
frames at 48 kHz. The private observer retains 6,167,944 per-voice sample rows,
source history, loop/source identity, applied register/key events, DMA data,
and both producers' ring-drain mappings. These are native modeled states,
not observations of the original SPU2 registers. No DSP stage affects these
captures or the default executable.

Receipts under `build/spu2-a2/`:

- `original-prefix-2400-host/receipt.json`, `audio_sync.json`, and
  `drive_reads.json`: original capture, sample synchronization and reads.
- `native-baseline/receipt.json`, `native-observed/receipt.json`, and
  `native-sound/receipt.json`: native launch environment, input and binary
  hashes, coverage and counts.
- `observer-equivalence.json` and `sound-log-equivalence.json`: exact
  artifact equivalence across those native passes.
- `native-observed/observer/capture.json`: private observer schema,
  clocks, generations, counts and data hashes.
- `observer-test/receipt.json`: unchanged synthetic PCM, driver and voice
  state with observation off/on, including loop, DMA and key ordering.

### OPTIONS and sound identity

The original OPTIONS sound action `00201720` toggles `settings[4]` between
zero and one; the title and gameplay menus call that action. `001FB100`
selects stereo or mono channel levels, never zero. The existing original
`c10/options/opt_02_sound/trace.json` recording contains both transitions.
The native options/stream implementations agree. This option cannot mute BGM
independently, so this experiment does not alter settings or force a mute.

All **31** distinct age-zero EE sound groups in the captured gameplay prefix
match native groups at the same replay segment and offset. These localize
the EE onset observation to a game tick; the hardware KON sample and additional
EE-to-IOP-to-SPU2 latency remain unmeasured. The comparison reports the tick-aligned
100 ms window and, separately, a bounded waveform-lag diagnostic. It never
fits gain or resamples. Silent and ambiguous matches remain explicit.

### Original initialization and game controls

`probe_spu2_initialization.py` executes the original driver module entry,
created RPC thread, initialization command, and six game effect commands,
with the reached resident LIBSD bodies intact. Only the named OS service
boundaries are scripted. SPU2 register storage is separate from IOP RAM.
Three initial configuration fills produce **1,018 stable written bytes and
zero unstable written bytes**, including the master, MMIX and effect
registers. This closes the configuration gap left by the Part A effect-only
exporter. The master, MMIX, ATTR and AVOL/BVOL words are kept raw and are not
interpreted (see the clean-room boundary).

It does not establish a cold IOP reset, live register timing, or cleared
effect RAM: resident LIBSD RAM comes from the cited original capture, and
DMA/hardware execution is outside this oracle. Unwritten bytes remain
unknown. Receipt: `initialization-game-final/receipt.json`, which includes
the original driver, resident RAM and probe-tool hashes.

Runtime EON and effect-return changes are reconstructed from applied native
commands, with original-instruction probes for the command-to-register
mapping. `spu2_observer_controls.py` retains both producer clocks and maps
each change through its observed drain range. Initialization, runtime
commands and modeled routing are separate evidence sources.

The first initialization probe leaves both masters at zero. Using that state
for playback would merely silence the output and misleadingly reduce RMS
against an audible reference. `probe_spu2_master_restore.py` instead follows
the pure C startup/movie lifecycle: the movie tail mutes both cores, and the
wrapper restores their levels before clearing the movie flag. Six original
driver/LIBSD cases verify the exact master writes, including an asymmetric
control. The first captured play observation follows the movie wrapper's
return. The restored-state experiment executes all nine game initialization
requests and then those proven restore commands on the same oracle CPU.
It is a **conditional post-movie state after RPC processing**, not a measured
live-register timestamp. Receipts: `master-restore.json` and
`initialization-playback/receipt.json`.

The drain-to-WAV offset is **800 samples**, independently derived from every
one of the 7,568 producer pull records and replay sample positions. The
initial silent pull precedes both mixers. Applying this mapping makes the
reconstructed legacy voice sum **PCM16 bit-exact to the native baseline**
across segments 1–10: **1,916,315 stereo frames**. Startup/movie output is
outside that reconstruction and is explicitly excluded. This verifies the
offline experiment's input and timing reconstruction; it does not certify
any new DSP stage against the original. Receipts:
`offline/core-controls-final-clock.json` and
`observer-reconstruction-final.json`.

### Measured stage changes

Final measurements are in
`build/spu2-a2/offline/measure-playback-final/report.json`. The report includes
31 matched EE onset groups, seven stereo candidates and five trimmed
stereo-stream windows. It verifies actual reference, observer and generated
WAV hashes before comparing. A changed file of the same length is rejected.

The paired mix contains **1,916,312 frames**. Original unmatched coverage is
5,609 frames; native unmatched coverage is 1,114,716 frames, including
title/movie material and segment tails. No whole-WAV equality is claimed.
This prefix is longer than Part A's, so subtracting its RMS from the historical
7,588 result would not isolate the alignment improvement.

Each row below adds one stage cumulatively over exactly the same paired
samples, in signed PCM16 units. These are model experiments using native
phase, source history and voice lifetime. They do not measure the error of
each DSP primitive independently of those inputs.

| Added stage | RMS before | RMS after | Max after | Bit-exact to original? |
|---|---:|---:|---:|---|
| Gaussian interpolation | 6,318.336039 | 6,283.226058 | 50,686 | No |
| ADSR | 6,283.226058 | 6,283.209676 | 50,687 | No |
| Integer voice volume | 6,283.209676 | 6,283.186864 | 50,688 | No |

The Gaussian change reduces RMS modestly; ADSR and gains explain very little
of this prefix's residual error. Two further rows, "core routing and restored
master volumes" and "game effect settings, conditional zero-history reverb",
and the matching window columns were **withdrawn** on 2026-10-21 with the code that
produced them (see "Sources" above; that code is on `archive/codex2-spu2-core-stage`).
Their receipts under ignored `build/spu2-a2/offline/` went with the lane's worktree, so
the rows have to be measured again when the core stage is restored. Core-0 PMON/NON fields not written by the
initialization oracle also remain unknown; the experiment retains the
captured native nonmodulated sources.

The five trimmed windows have exactly two hard-panned native stream voices
and zero native SFX rows at every sample. Four contain cue 63 and the last
contains cue 25. Original EE occupancy supports the stereo-sound identity,
but stale ENVX replies and possible wet tails prevent certified original
voice isolation. These are **single-stereo-sound candidates**, not a claim
that one hardware voice or only dry audio was recorded.

For each window, one bounded acoustic lag is selected from the baseline and
then reused unchanged for every stage on the same interior samples. This
diagnostic is separate from matching the EE onset tick; it is not a measured
KON offset. No stage receives its own favorable realignment.

| Window / full duration | Fixed baseline lag (samples) | Baseline RMS | +Gaussian | +ADSR | +Voice gain |
|---|---:|---:|---:|---:|---:|
| cue 63 / 501.625 ms | +251 | 3,292.123 | 3,291.797 | 3,291.655 | 3,291.402 |
| cue 63 / 152.000 ms | +70 | 6,210.362 | 6,195.179 | 6,195.087 | 6,194.956 |
| cue 63 / 152.729 ms | +466 | 4,285.990 | 4,292.411 | 4,292.254 | 4,292.091 |
| cue 63 / 153.458 ms | −70 | 5,497.526 | 5,487.662 | 5,487.544 | 5,487.389 |
| cue 25 / 87.062 ms | +739 | 88.504 | 90.989 | 90.975 | 91.025 |

Every entry remains non-bit-exact. RMS improvement does not imply smaller
worst-case error: in the first window, Gaussian increases max error from
13,839 to 14,693. In the last, it increases max from 311 to 319. The report
retains max/RMS and both channels for every stage and sound group, including
worse results.

The first window's full, unshifted RMS is 3,755.906883 over 24,078 frames.
On the common 22,476-frame interior, baseline RMS is 3,586.178 before the
lag diagnostic and 3,292.122609 after it. This is the comparable alignment
before/after pair. The remaining error cannot be assigned solely to omitted
DSP stages by this experiment; source phase/history, original wet state and
the additional request-to-hardware latency still need direct evidence.

| Stage | What main needs before production integration |
|---|---|
| Gaussian | Independent decoder history across every consumed source sample, loop and DMA boundary; establish startup phase against original output. |
| ADSR | An independent voice lifetime and original applied key timing; reconcile ENVX feedback with unchanged driver assertions. |
| Voice gain | Apply signed fixed/sweep controls at their sample boundary, preserving integer rounding. |
| Core/master | Not on main (roadmap: `FINISH_LINE.md` section 33). Restore the archived core stage (`archive/codex2-spu2-core-stage`), check the mixer order, MMIX/ATTR meaning, master stage and core routing against Sony's SPU2 manual (a permitted source since 2026-12-05) and against the fork's SPU2 tap; then retain initialization, movie mute/restore and runtime controls. |
| Reverb | Needs the core stage above. Establish RAM/cursor/FIR history and effect changes; measure SPU2 filter phase and clipping before replacing the current dry output. |

### Reproduction and unchanged native gates

All A2 tools use the standard library and the project's existing native
compiler/oracles. They write private outputs under the port's ignored `build/`.
The observer preparer requires a fresh destination, rejects symlink ancestry,
and copies only tracked source/Makefile inputs. Its output is a disposable
comparison build. The synthetic observer test creates and removes its own
copy; it does not need a previous capture build.

```sh
make test-spu2-output
make test-spu2-a2-tools
python3 tools/prepare_spu2_observer.py --build --out build/spu2-a2/reproduce-native
python3 tools/capture_spu2_aligned.py --help
python3 tools/capture_spu2_native.py --help
```

Use `capture_spu2_aligned.py` to capture a fresh original prefix, then
`prepare_spu2_drive_replay.py` to generate its segment anchors. The latter
reproduced the actual 10-anchor/57-read table byte-for-byte
(`playback-reproduced.json`). Capture native baseline/observer passes with
`capture_spu2_native.py`; finalize observer hashes with the preparer's
`--finalize` mode. `compare_spu2_alignment.py --observer` verifies those
hashes and both timelines before identifying sound windows.

For offline stages, run `spu2_stage_compare.py --capture`, the initialization
and master-restore probes, `spu2_stage_state.py`, and
`spu2_observer_controls.py`. The resulting clock receipt feeds
`spu2_stage_measure.py` (voice stages only; the former core routing tool was
removed with the non-permitted source). Each tool's `--help` names its
required private inputs.
No default settings, silent missing stage, fitted gain or resampling are used
to obtain a fidelity PASS. The stage tools report diagnostic completion and
explicitly keep `fidelity_pass` false.

The canonical executable remains SHA-256
`0a10aad1f7302d68e323d8a69652e3f3e47d32ff76a5a5e4a1d99ad148776824`.
A2 has no production-source changes. The unchanged-binary Part B receipts
remain New Game **PASS 9.599849**, host smoke **PASS**, PS2-drive smoke
**PASS**, with both tick logs byte-identical to the pre-B baseline:
`build/level-oracle-audit/native-gates/receipt.json`. These gates were not
rerun for each offline tool edit; the binary/source identity is checked
instead. The A2 captures additionally prove that observation and sound
logging preserve this replay's PCM and complete tick traces.

Final A2 checks: **PASS** for the Part A arithmetic/mutation suite, the
self-contained observer test, eight alignment tests and ten stage tests.
The stage suite rejects a same-length WAV replacement and a one-LSB change.
(2026-10-20: the core-chain stage test and its external-gain control were
retired with the code they covered, which came from the non-permitted
source; the suite is now nine tests, unchanged except that the stage-values
test also checks that a core-stage manifest is rejected. The output unit test's
core-stage case was retired for the same reason.) The isolated staged-index
build passes with **zero
warnings**. `build/spu2-a2/final-verification.json` indexes those logs and
source receipts. Scratch source copies, capture executables and derived
binary caches are removed; referenced captures, comparison WAVs, patches
and receipts are retained.

## The second half's EE commands (2026-11-19)

Lane PORT-SND2 compared the second half's sound with the original at the
boundary above the IOP: the EE sound state and every RPC 0x64 exchange's
commands, tick by tick over Claude's guided run (`SOUND_SECOND_HALF.md`:
tools, results per area, fixes, what is open). The mixed PCM below that
boundary stays as this document leaves it.

## Requests for main

### Integration still required

The following are the lane's concrete boundaries for main; none has been
applied yet:

1. Integrate the recovered initialization at the actual applied command
   boundary. The A2 initialization oracle now supplies the written master,
   MMIX and effect register words (raw; MMIX/ATTR/AVOL/BVOL are not
   interpreted, see the clean-room boundary); preserve unknown fields and establish runtime
   changes and effect-memory initialization. Retain complete `0x14`/`0x15`
   state instead of treating a forwarded request as applied hardware state.
2. Feed stream voices and SFX voices into the same 48 kHz two-core output
   owner, before reverb, core routing and clipping. The existing
   `em_iop_stream_set_tap` exposes decoded stream samples in `spu_sample_bus`;
   voice and clock accessors can supply their native modeled state. The
   tap skips source samples at pitches above one sample per output frame
   and follows the legacy envelope lifetime, so it cannot alone supply
   a replacement Gaussian/ADSR voice renderer. That needs its own decoder
   history and the applied register writes, including delayed stream key-ons.
   The
   output owner still needs a consumer hook that replaces the independent
   stream/SFX sum. Summing already mixed float output later loses the
   per-voice input and wet-send information.
3. Apply `0x16` effect-return changes at their IOP sample boundary, not at the
   later host audio callback. Existing
   `em_iop_stream_effect_volume` exposes only the latest pair, not a timeline.
4. Measure exact key-on/sample timing and original isolated output, including
   residual effect tails. A2 pairs all 31 EE onset groups at the same tick,
   but this does not identify the hardware KON sample. Resolve envelope
   feedback differences against unchanged sound assertions before replacing
   the legacy ENVX owner. The offline ADSR experiments retain native source
   histories and lifetimes; they do not validate new lifetime/feedback logic.
5. Restore the core stage (`archive/codex2-spu2-core-stage`; `FINISH_LINE.md`
   section 33): the mixer order, the MMIX/ATTR bit meanings, the master stage
   and any routing between the cores, from Sony's SPU2 manual (permitted since
   2026-12-05; cite the section) and checked against the fork's SPU2 tap.
   Then apply it from the measured register state and re-run the
   comparison on the whole route, including independently isolated sounds
   and effect tails.
6. If ordinary input replay is to support comparison-only drive replay, add
   its segment anchor at input step C. The private preparer emits the exact
   proposed hook. Preserve default host-speed loading and phase settings.
   Map observer drain clocks to WAV time with replay positions; A2 found an
   initial 800-sample silent pull before either producer mixer ran.

### Developer switch (recorded 2026-10-29)

The lane's proposed entry for the switch `em_spu2_output_render`
(`src/game/em_spu2_output.c`) reads; it is now in STARTUP.md "Developer
switches" and LAUNCHER_OPTIONS.md "Not launcher options":

> ### EM_SPU2_OUTPUT_TEST=voice: the experimental dry SFX voice bus (comparison only)
>
> Added with the SPU2 output model (SPU2_OUTPUT.md). Unset, or any value
> other than `voice`, changes nothing: `em_spu2_output_render` delegates to
> the established SFX renderer, and the PCM and the driver record are
> byte-identical to the build without the switch (`make test-spu2-output`
> checks unset and an unknown value; newgame-control gives 9.599849).
> `voice` writes `spu2 output: experimental dry voice bus; core/stream output
> unverified` to stderr and replaces the SFX mix with the pre-core dry voice
> sum of the public DSP model; the legacy renderer still advances the
> commands, sequencer, timing, envelopes and status replies, so nothing the
> game computes changes. It is not an SPU2 output profile: no reverb, master
> volume, core routing or stream voices, and no waveform certification. It
> aborts on an output rate other than 48 kHz or on noise routing. The value
> is read at the first render and again whenever the render clock restarts.
> Not a launcher option (comparison only; main to record it in
> LAUNCHER_OPTIONS.md "Not launcher options").

### Exact observation patch for main (not applied)

> Status 2026-12-08: still a proposal (nothing of this diff is in `src/`), regenerated against main c1140f65 by lane BASELINE-ZERO
> (FINISH_LINE section 81) after e6cbc9e5 (the SPU2 core stage), 4704aafb (the Gaussian) and SOUND-10 moved its context. The
> observation points keep their meaning: `frame_end` once per rendered sample after every voice, now at the end of
> `spu_sample_bus` (the voice sum both render loops share); `register_write` after each supported write is applied, which since
> the core stage also covers MMIX, MVOLL/R and BVOLL/R (they faulted when the diff was written); the EVOL effect view is
> unchanged. `make test-spu2-a2-tools` applies it to a private copy (`tools/prepare_spu2_observer.py`); a synthetic check on the
> patched copy (ASan/UBSan) saw one `frame_end` per sample over 4,004 samples, silent ones included, the applied EVOL returns,
> and no callback after the observers were cleared. Re-check it before anyone applies it.

The following diff is an initial integration prerequisite, not a completed
output replacement. It exposes the existing backend's modeled sample clock,
command dispatch, actual default-model register writes, and every completed
sample (including silence). Delayed stream key-on is observed where the
transfer consumer applies it, separately from command arrival. Effect-area
and mode requests remain explicitly distinct from applied effect returns.
It adds no assumed master-volume, MMIX or wet-routing values.

`git apply --check` passed against the lane's tree (main at 2026-10-20); main
has moved since and must re-check it. A private
scratch copy compiled with `-Werror`, ASan and UBSan. Its synthetic test passed
command/register ordering, delayed key-on, silent-frame callbacks, observer
removal, and unchanged rendered PCM and driver state. This is synthetic
validation only; the patch was not applied to the native game build or the
protected tracked files. Main must review and validate it on its current tree.

Receipts: `build/spu2-output/requests-main.patch`,
`build/spu2-output/requests-main-validation.json`, and
`build/spu2-output/proposed-main/observation_test.c`. The local generation
script is `build/spu2-output/draft_main_request.py`; generated source copies
and test binaries were removed after validation.

A complete shared-renderer wiring diff remains outstanding: independent stream
decoder/ADSR lifetime, applied master/routing state, consumer replacement and
certified original isolated output. A2 establishes the two captured producer
clocks' mapping and executes initialization, but does not integrate either
into production. This observation patch does not satisfy those remaining
Part A requirements.

```diff
--- a/src/game/em_iop_stream.h
+++ b/src/game/em_iop_stream.h
@@ -536,6 +536,60 @@
  * ADPCM sample before envelope and volume (NULL clears). Game thread. */
 typedef void (*EmIopStreamTap)(void *ctx, int voice, int16_t sample);
 void em_iop_stream_set_tap(EmIopStream *s, EmIopStreamTap fn, void *ctx);
+/* Optional output observers: game thread, synchronous and read-only. Their
+ * callbacks must not re-enter/mutate this backend; copy arguments to retain
+ * them. No observer replaces the established mixer or changes driver timing.
+ * sample is s->samples in the backend's existing 48 kHz model, NOT a measured
+ * PS2 key-on timestamp or the SFX side's independent boot-relative clock. */
+enum {
+    EM_IOP_EFFECT_END_REQUEST = 1u,
+    EM_IOP_EFFECT_MODE_REQUEST = 2u,
+    EM_IOP_EFFECT_RETURN_LEFT_APPLIED = 4u,
+    EM_IOP_EFFECT_RETURN_RIGHT_APPLIED = 8u
+};
+typedef struct {
+    uint32_t known;
+    uint32_t end_request, mode_request;
+    uint16_t return_volume[2];
+    uint64_t end_sample, mode_sample, return_sample[2];
+} EmIopOutputEffectView;
+typedef struct {
+    uint64_t sample, tick, sequence;
+    uint32_t command[4];
+    /* 0x14/0x15 currently only reach forward. This says the sink returned,
+     * NOT that absent effect-area/mode/clear implementation was executed. */
+    int forwarded;
+} EmIopOutputCommandEvent;
+typedef enum {
+    EM_IOP_OUTPUT_PARAM, EM_IOP_OUTPUT_SWITCH, EM_IOP_OUTPUT_ADDR
+} EmIopOutputWriteKind;
+typedef struct {
+    void *ctx;
+    void (*command)(void *ctx, const EmIopOutputCommandEvent *event);
+    /* Supported writes after the default libsd model applies them. A
+     * substituted libsd implementation must provide its own observations.
+     * In particular, KON is here when the transfer consumer executes it,
+     * separately from the earlier 0x42 command-dispatch event. */
+    void (*register_write)(void *ctx, uint64_t sample,
+                           EmIopOutputWriteKind kind,
+                           uint16_t reg, uint32_t value);
+    /* Called once after all voices, including silent frames, so an observer
+     * can finish this sample and advance effect tails. Reuse set_tap above
+     * for raw per-voice input: inside that callback clock/spu_voice expose
+     * its current sample index, ENVX, volume words, pitch and decoded block.
+     * The tap follows legacy ENVX lifetime and omits source samples skipped
+     * by pitch > 0x1000; independent interpolation needs its own decoder.
+     * No dry/wet decision is fabricated; the shared owner still needs the
+     * original VMIXL/R and VMIXEL/ER state. */
+    void (*frame_end)(void *ctx, uint64_t sample);
+} EmIopOutputObservers;
+void em_iop_stream_set_output_observers(EmIopStream *s,
+                                        const EmIopOutputObservers *observers);
+/* Snapshot of observed requests/default-libsd EVOL writes. known starts at
+ * zero: no master/MMIX/effect initialization is inferred from calloc. */
+int em_iop_stream_output_effect_view(const EmIopStream *s, unsigned core,
+                                      EmIopOutputEffectView *out);
+
 /* FNV-1a over the rendered stereo frames (float bits), game thread. */
 uint64_t em_iop_stream_pcm_digest(const EmIopStream *s);
 
--- a/src/game/em_iop_stream.c
+++ b/src/game/em_iop_stream.c
@@ -56,6 +56,9 @@
     void *forward_ctx;
     EmIopStreamTap tap;
     void *tap_ctx;
+    EmIopOutputObservers output_observers;
+    EmIopOutputEffectView output_effect[2];
+    uint64_t output_command_sequence;
     EmIopSpuVoice spu[EM_IOP_VOICES];
     uint16_t evol[2][2];
     uint16_t mvol[2][2];      /* MVOLL / MVOLR (command 0x28) */
@@ -330,6 +333,8 @@
                 spu_block_end(s, p);
         }
     }
+    if (s->output_observers.frame_end)
+        s->output_observers.frame_end(s->output_observers.ctx, s->samples);
 }
 
 /* The ring the audio thread drains; every frame also feeds the digest. The
@@ -456,6 +461,14 @@
         return NULL;
     }
     return &s->spu[core * 24 + v];
+}
+
+static void output_register_write(EmIopStream *s, EmIopOutputWriteKind kind,
+                                  uint16_t reg, uint32_t value)
+{
+    if (s->output_observers.register_write)
+        s->output_observers.register_write(s->output_observers.ctx, s->samples,
+                                            kind, reg, value);
 }
 
 static void sd_set_param(void *ctx, uint16_t reg, uint16_t value)
@@ -465,28 +478,39 @@
     if ((reg & 0xFFFE) == 0x0800) {       /* MMIX (command 0x4E) */
         s->mmix[reg & 1] = value;
         change_push(s, reg & 1, EM_IOP_CHANGE_MMIX);
+        output_register_write(s, EM_IOP_OUTPUT_PARAM, reg, value);
         return;
     }
     if (reg & 0x80) {                     /* core parameters */
+        int side;
         if ((reg & 0xFF7E) == 0x0900 || (reg & 0xFF7E) == 0x0A00) {
             s->mvol[reg & 1][(reg & 0xFF7E) == 0x0A00] = value;  /* MVOLL / MVOLR */
             change_push(s, reg & 1, EM_IOP_CHANGE_MASTER);
+            output_register_write(s, EM_IOP_OUTPUT_PARAM, reg, value);
             return;
         }
         if ((reg & 0xFF7E) == 0x0F00 || (reg & 0xFF7E) == 0x1000) {
             s->bvol[reg & 1][(reg & 0xFF7E) == 0x1000] = value;  /* BVOLL / BVOLR */
             change_push(s, reg & 1, EM_IOP_CHANGE_BVOL);
+            output_register_write(s, EM_IOP_OUTPUT_PARAM, reg, value);
             return;
         }
         if ((reg & 0xFF7E) == 0x0B00)
-            s->evol[reg & 1][0] = value;  /* EVOLL */
+            side = 0;                     /* EVOLL */
         else if ((reg & 0xFF7E) == 0x0C00)
-            s->evol[reg & 1][1] = value;  /* EVOLR */
+            side = 1;                     /* EVOLR */
         else {
             fault(s, EM_IOP_DRV(0x314C), EM_IOP_FAULT_UNSUPPORTED);
             return;
         }
+        s->evol[reg & 1][side] = value;
         evol_push(s, reg & 1);
+        EmIopOutputEffectView *view = &s->output_effect[reg & 1];
+        view->return_volume[side] = value;
+        view->return_sample[side] = s->samples;
+        view->known |= side ? EM_IOP_EFFECT_RETURN_RIGHT_APPLIED
+                            : EM_IOP_EFFECT_RETURN_LEFT_APPLIED;
+        output_register_write(s, EM_IOP_OUTPUT_PARAM, reg, value);
         return;
     }
     if (!(p = reg_voice(s, reg)))
@@ -497,8 +521,9 @@
     case 0x0200: p->pitch = value; break;
     case 0x0300: p->adsr1 = value; break;
     case 0x0400: p->adsr2 = value; break;
-    default: fault(s, EM_IOP_DRV(0x314C), EM_IOP_FAULT_UNSUPPORTED); break;
+    default: fault(s, EM_IOP_DRV(0x314C), EM_IOP_FAULT_UNSUPPORTED); return;
     }
+    output_register_write(s, EM_IOP_OUTPUT_PARAM, reg, value);
 }
 
 static uint16_t sd_get_param(void *ctx, uint16_t reg)
@@ -529,6 +554,7 @@
         else if (p->on)
             em_sfx_envelope_key_off(&p->env);
     }
+    output_register_write(s, EM_IOP_OUTPUT_SWITCH, reg, value);
 }
 
 static void sd_set_addr(void *ctx, uint16_t reg, uint32_t value)
@@ -540,6 +566,7 @@
         return;
     }
     p->ssa = value;
+    output_register_write(s, EM_IOP_OUTPUT_ADDR, reg, value);
 }
 
 /* NAX: the block being played, plus the data halfword of the current sample
@@ -831,6 +858,22 @@
 {
     s->tap = fn;
     s->tap_ctx = ctx;
+}
+
+void em_iop_stream_set_output_observers(EmIopStream *s,
+                                        const EmIopOutputObservers *observers)
+{
+    if (!s) return;
+    if (observers) s->output_observers = *observers;
+    else memset(&s->output_observers, 0, sizeof s->output_observers);
+}
+
+int em_iop_stream_output_effect_view(const EmIopStream *s, unsigned core,
+                                      EmIopOutputEffectView *out)
+{
+    if (!s || !out || core >= 2) return -1;
+    *out = s->output_effect[core];
+    return 0;
 }
 
 /* ======================================================================== *
@@ -1782,6 +1825,7 @@
     EmIopStreamVoice *p;
     int32_t core, v, vv;
     uint32_t mask, bit;
+    int forwarded = 0;
     if (latched(s))
         return -1;
     switch (c[0]) {
@@ -1891,9 +1935,33 @@
         if (!s->forward)
             return fault(s, EM_IOP_DRV(0x634), EM_IOP_FAULT_UNSUPPORTED);
         s->forward(s->forward_ctx, c);
+        forwarded = 1;
         break;
     }
-    return latched(s) ? -1 : 0;
+    if (latched(s)) return -1;
+    /* The dispatcher ran after spu_render_to reached this sample. Keep
+     * request-only fields distinct from default-libsd-applied EVOL above. */
+    if (c[1] < 2 && (c[0] == 0x14 || c[0] == 0x15)) {
+        EmIopOutputEffectView *view = &s->output_effect[c[1]];
+        if (c[0] == 0x14) {
+            view->known |= EM_IOP_EFFECT_END_REQUEST;
+            view->end_request = c[2];
+            view->end_sample = s->samples;
+        } else {
+            view->known |= EM_IOP_EFFECT_MODE_REQUEST;
+            view->mode_request = c[2];
+            view->mode_sample = s->samples;
+        }
+    }
+    EmIopOutputCommandEvent event;
+    event.sample = s->samples;
+    event.tick = s->ticks;
+    event.sequence = s->output_command_sequence++;
+    memcpy(event.command, c, sizeof event.command);
+    event.forwarded = forwarded;
+    if (s->output_observers.command)
+        s->output_observers.command(s->output_observers.ctx, &event);
+    return 0;
 }
 
 /* 0x544: channel 0's transfer callback (command 0x1E registers it): the
```

### Proposed audit wording (exact documentation diffs)

> Status 2026-12-05: not applied, and superseded. The statements this diff replaces were corrected in place in other words (FIDELITY_FEATURES.md "no WAV of the original exists" and "has not been compared with a PCSX2 recording"; FIRST_LEVEL_AUDIT.md 1b item 1; LEVEL_SMOKE.md). Kept as the lane's record only.

These files are owned by main and were not edited. The proposed text preserves
the lack of waveform certification and corrects the obsolete claim that an
original recording cannot be obtained headlessly.

```diff
--- a/docs/FIDELITY_FEATURES.md
+++ b/docs/FIDELITY_FEATURES.md
@@
-  The audible stages (reverb, interpolation, ADSR, levels) are the port's
-  documented model; no WAV of the original exists to compare them
-  (`FIRST_LEVEL_AUDIT.md` 1b item 1).
+  Original output still uses the documented legacy model. A clean-room
+  public DSP model and an opt-in dry SFX voice probe now exist, with
+  synthetic mutation tests and a headless fork recording/comparator.
+  They do not certify the audible stages or the whole mix; see
+  `SPU2_OUTPUT.md` for measured errors, alignment limits and missing wiring.
@@
-  been compared with a PCSX2 recording. Not modelled: SPU2 reverb, Gaussian
-  interpolation, core master volumes. Transfer completion tick and driver
+  been certified against a PCSX2 recording. The new output primitives are
+  not wired into the stream/core path: Original still lacks reverb,
+  Gaussian stream interpolation and core master volumes. Transfer completion tick and driver
   tick phase are stated models.
--- a/docs/FIRST_LEVEL_AUDIT.md
+++ b/docs/FIRST_LEVEL_AUDIT.md
@@
-   has no oracle (AM-19; its listener D_00810360 is the original's since
-   AUDIO). The UI cues 2 / 5 / 0xD are in no captured window. What removes
-   it: an audio recording of the route (a user decision: decomp
-   CAPTURES_AUDIO.md, PCSX2 records audio only from its visible UI), then
-   the SPU2 reverb, interpolation and volume stages translated from the IOP
-   driver's own tables and an output comparison in the smoke.
+   has no oracle (AM-19; its listener D_00810360 is the original's since
+   AUDIO). The UI cues 2 / 5 / 0xD are in no captured window. The fork now
+   records SPU2 output headlessly in emulated time. SPU2_OUTPUT.md records
+   the public DSP primitives, a dry SFX probe, fresh mixed-output
+   measurements and the missing shared stream/core wiring. This item
+   remains open: exact key-on and isolated-voice comparisons, effect
+   history, master/routing state, and full-mix certification are required.
```
