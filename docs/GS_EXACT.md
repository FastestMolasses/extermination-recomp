# GS-exact rendering: the CPU GS model

Job B16, lane RASTER, 2026-09-27 (fix round the same day: probe 8,
section 3.7 rewritten, points dithered, PACKED Q, binary32 divide, strict
span faults). This is the Original profile's pixel
path (PORT_PROFILES.md, "Colours: GS-exact"). The port already computes the
exact primitives: the VU1 kernel translations, the chain page and the frame
lists. Metal draws them differently from the GS at the pixel level.
`src/gs/em_gs_raster.{h,c}` is a CPU model of the GS drawing path instead;
since chain step GSFRAME (2026-10-03) it draws the Original profile's world
frames (section 9), and Metal is the Enhanced profile's GPU path:

- **Input:** GS register writes (A+D form) or whole GIF packets (PACKED,
  REGLIST, IMAGE), exactly what the GIF hands the GS.
- **Output:** the GS local memory (4 MiB, swizzled as the GS stores it).
  That covers colour buffers, Z buffers, textures and CLUTs.

**Reference.** The reference is PCSX2's software renderer, measured through
the decomp's conformance harness (decomp `docs/GS_CONFORMANCE.md`). It is
PCSX2's model of the GS, not real hardware. Section 3.7 is a clear case of
reference-specific behaviour. Bit equality with a real GS is not
established by anything here.

**Which build** (2026-10-09; FIRST_LEVEL_AUDIT.md 1b F1). The conformance
numbers in sections 1..8 were measured on the legacy build (v2.6.3); the
project's PCSX2 fork (based on v2.9.114) gives identical memory on all 906
tests, so they hold for both. Route and frame comparisons (section 10) use
the **fork** as the pixel reference from now on; the fb2 numbers below
stay relative to v2.6.3 until those frames are regenerated on the fork.
The one renderer difference that reaches this game: v2.6.3 throws away a
line segment starting a quarter row below the scissor's last row, the fork
draws its first pixel. The model follows the fork (the user's decision of
2026-10-09): it has no whole-primitive rejection, only the per-pixel
scissor, and the fork's capture of the half-pixel scissor edge is bit-exact
(section 3.8).

**Clean room.** No emulator source was opened, read or searched. That
includes the local `pcsx2/` tree and PCSX2 / GSdx / Play! / DobieStation
code online. Every rule below rests on one of two things:
- public GS documentation (register and field layouts, GIF tag and PACKED
  formats, the page / block / column tables, the documented texture-function,
  fog, alpha-test, blend and dither formulas);
- a measurement: designed primitives drawn by the reference and compared
  with the model pixel for pixel.

One number predates this lane: the 425-byte header before local memory in
a snapshot's `gs.bin` (`FREEZE_VRAM`, from the decomp's `tools/gs_vram.py`
and `tools/c7cap_partb.py`). Per the B16 review, an earlier session
(workflow wf_b95432db, 2026-09-26) found it by reading PCSX2's save-state
code. It is a container offset, not GS behaviour, and B16 re-validates it
by measurement: every upload and fence page decodes exactly at that
offset.

Each rule names its evidence. "Doc" means documentation only (not
measured). Strict mode refuses those features (section 6). Counts of the
form "N values off" are colour or Z words of the named tests that differ
from the reference.

## 1. Status in one table

The model gets the **same packet bytes** the reference got and starts from
zeroed local memory (section 7). There are **906 conformance tests** in 30
batches: 8,056,832 colour values and 1,884,160 Z values. (The first version
of this document said "6,848,512 buffer values" for its 759 tests; that
number counted colour values only.)

Since 2026-10-10 the tests read the fork's re-recording of these captures
(decomp `build/fork_refs/pixels/b16/`, `GSCAP_ROOT` or `EM_REFERENCE=v263`
selects another; LEVEL_SMOKE.md "References: fork"). The fork's 906 tests
equal v2.6.3's bit for bit, and the numbers below are the same on both
(re-run 2026-10-10: 703 of 906 bit-exact in the quick run, 931 of 1,158 with
the repeat; the fog conformance 8,192 / 16,384 pixels and 342,349 of 342,831
channel values on both).

| capture set (decomp `build/b16/`) | tests | bit-exact | colour values off | Z values off |
|---|---|---|---|---|
| gscap (GSCAP lane: layout, raster, shade, texture, pixel, frame, probe2) | 252 | 252 | 0 | 0 |
| gscap3 (p3_start, p3_z, p3_stq) | 102 | 102 | 0 | 0 |
| gscap4 (p4_rcp, p4_z, p4_misc) | 48 | 48 | 0 | 0 |
| gscap5 (p5_s, p5_q) | 78 | 78 | 0 | 0 |
| gscap6 (p6_cov, p6_tfx, p6_z) | 61 | 61 | 0 | 0 |
| gscap7 (p7_lvl, p7_wrap, p7_z, p7_zc, p7_scope, p7_flush) | 218 | 218 | 0 | 0 |
| gscap8 (p8_span, p8_class, p8_misc, p8_gif, p8_more, p8_gif2) | 147 | 147 | 0 | 0 |
| **all** | **906** | **906** | **0** | **0** |

Since 2026-12-07 (lane GS-MODEL round 7) every conformance test is
bit-exact, 1,158 of 1,158 with the repeat capture. Two rules closed the
last 103 tests: triangle Z from the binary32 setup factors (3.3; the
16,568 Z values of 100 tests) and the lines' per-pixel binary32
accumulation (3.6; the 9 colour values of `lines_x`, `lines_y` and
`gouraud_line`). Before round 7 the table read 803 / 9 / 16,568 (gscap
235 / 2 / 3,308, gscap3 81 / 7 / 1,662, gscap4 47 / 0 / 22, gscap6 45 / 0 /
220, gscap7 170 / 0 / 11,356). A held-out capture designed after both
rules (probe 24, section 7 part L) confirmed them, settled three choices
the suite could not separate, and found one more rule (3.3: no step along
the row when the vertex Z are equal in binary32); what it leaves is 8.1.

Round 6's table (before round 7) was reached this way: three
rules settled from the same binary32 setup as round 5's (section 4.5) took
11 more tests exact and 36 colour values (and one Z value) off: the colour
and fog weight's row start (3.2: gscap `gouraud_rand_3`, `gouraud_strip`'s
starts, p7_lvl `ct32_3` and `small_3`, p8_gif `pk_junk_adc_ad_nop`), the
binary32 edges (3.1: p4_misc `cov_nd_0` and `cov_nd_2`, gscap
`gouraud_strip`, `z_range16`) and the affine rule for UV triangles (4.7:
gscap `tri_uv`, p3_stq `uv_tri_bil`, p8_span `s0_rev_prim_fst` and
`s1_rev_prim_fst`, p8_gif `pk_uv_xyzf2_fog`). Before it 788 / 52 / 16,569
(gscap 231 / 9 / 3,309, gscap3 80 / 16, gscap4 45 / 3, gscap7 170 / 2,
gscap8 143 / 15); with the repeat capture 1,019 -> 1,034 of 1,158 exact.
The same round then took the half texel of the affine rule off the base
vertex's value before the row start's sums (4.5): the five Q-equal STQ
tests (p5_s, 7 values; and p16 `tq4_1`, 1 word, part H) are exact, 799 /
16 -> 803 / 9 (1,034 -> 1,038 of 1,158 with the repeat). What is left of
the colour values: the Gouraud lines (8.5, 9 values; closed in round 7).

Round 5 (section 4.5's binary32 setup and row start for STQ triangles)
made it 788 / 52 / 16,569: 52 more tests
exact and 380 fewer colour values off, every one of them an STQ triangle's
(p5_s 257 -> 7, p5_q 91 -> 0, GSCAP persp / level_class 7 -> 0, p3_stq 3
-> 0, p7 28 -> 2, p8_class 3 -> 0); Z unchanged. Before it 736 / 432
(gscap 228 / 16, gscap3 78 / 19, gscap5 48 / 348, gscap7 152 / 28, gscap8
140 / 18). Round 4 (the affine rule for Q-equal triangles) made it 736 /
432 from 733 / 272, every added value p5_s s_gen_1's; before that rule 733 / 272
(gscap 227 / 20, gscap5 46 / 184). Before the row stepping (lane GS-MODEL), 703 tests were bit-exact with 1,874 colour values off
(gscap 228 / 18, gscap3 77 / 21, gscap5 41 / 1,734, gscap7 124 / 83, gscap8
143 / 15).

Every capture packet also draws in strict mode with no refusal and no span
fault (section 6).

**Exact:**
- the local-memory layout of every format tested, and all transfers;
- the GIF paths: every PACKED descriptor used in context 1 (with the Q a
  PACKED RGBAQ takes), REGLIST and IMAGE (2.1);
- triangle, sprite, line and point coverage (since 2026-12-07, lane
  GS-MODEL round 6, every triangle pixel: the binary32 edges of 3.1);
- flat and Gouraud colour and fog weight inside triangles (since round 6
  every value: the binary32 row start of 3.2);
- UV (FST 1) triangles' texel coordinates (since round 6: the affine rule
  of 4.5, 4.7);
- the texture functions and fog at the interpolators' precision;
- the perspective divide for constant S, T, Q, and sprites with any Q;
- STQ triangles, Q varying (S, T, Q stepped in binary32) and Q equal (the
  affine rule's U, V in 16.16), from the binary32 setup and row start of
  4.5 (since 2026-12-07, lane GS-MODEL rounds 5 and 6): every one of the
  366 designed triangle tests of probes 18 to 21 (each row's reading names
  the reference's arithmetic to an eighth of a binary32 ulp), all 21 of
  probe 16's Q-equal triangle tests and the 125 affine triangles of probe
  22 (each row names the 16.16 U to a unit);
- Z in triangles, from the binary32 setup (3.3, since round 7): every
  value of the suite and of probe 24's slivers, far-vertex and general
  triangles (Z32, Z24, Z16); and colour, fog weight and Z along lines (3.6,
  since round 7), probe 24's 470 line tests included (Z: 52 one-ulp
  values open, 8.1);
- the STQ vertex grid and the span it depends on (3.7, 4.5): every span
  boundary the model uses is measured, or strict mode faults where an
  unmeasured one could change a pixel (section 6);
- nearest and bilinear sampling, wrap modes, CLUT layouts and the CLD 0..5
  loads;
- textured points (UV and STQ);
- alpha test, destination alpha test, Z test, all blend equations,
  COLCLAMP, PABE, FBA, FBMSK, CT16 conversion and dithering (triangles,
  lines and points; not sprites);
- the row coordinate of UV sprites, accumulated in binary32 from the top
  corner at the first row drawn (3.4, since 2026-10-10; its corner order,
  start row, half-texel shift and sum order measured 2026-10-20), and with
  it 001DDE10's depth-of-field pass: bit-exact on all 7 captured frames of
  the original (all of local memory; section 7,
  `test_dof_pass_reference`), and every pixel of the two designed row
  probes (896 sprites, one probe held out);
- the column coordinate of UV sprites, 16.16 fixed point set up in
  binary32 from the left corner, four columns a step (3.4, since
  2026-10-20), and with it the status pages' whole GS lists: bit-exact on
  all 5 captured frames of the original's BATTERY page, all 4 of its
  ITEM root (with its sixteen additive Gouraud fans, 001D66A0), all 7
  of EQUIPMENT / EVENT (their Circle frame included), all 14 of
  DATABASE (its scroll's SCISSOR_1 window included) and all 14 of SPR4
  (its selector's fans at rest and of a moving stick included) in strict
  mode too (all of local memory; section 7, `test_status_field_reference`),
  and
  every one of the 2,048 sprites of the four designed column probes (one of
  them held out: captured after the rule was derived).

**Not exact:** nothing in the conformance suite. Probe 24's designed
near-integer Z32 planes and lines leave 3,168 Z words in 193 of its 1,090
tests one LSB high in the reference (8.1: one-ulp binary64 rounding at Z
values of 2^31 and more; the game draws Z24).

Section 8 has the exact counts and what is known about each. The game's
**level class** is the most important case for the Original profile: a
fogged, Gouraud, perspective T8 + CLUT tristrip with MODULATE, alpha test
and Z. Five original tests cover it
(gscap `level_class`, p3_stq `level_0..3`): its colour is exact (since
round 5's binary32 setup; 3 values in 36,864 before; p7_lvl's variants
since round 6's fog start), and its Z since round 7 (0.8-4.8 % of pixels
one LSB off before, 8.1).

## 2. Local memory, GIF and transfers

### 2.0 Layout (`em_gs_addr32/16/8/4`)

- **PSMCT32 / PSMCT24.**
  - A page is 64x32 pixels and holds 32 blocks of 8x8.
  - The block order, row by row, is 0 1 4 5 16 17 20 21 / 2 3 6 7 18 19 22 23
    / 8 9 12 13 24 25 28 29 / 10 11 14 15 26 27 30 31.
  - A block holds four columns of 8x2 pixels. In a column, pixel row 0 holds
    words 0 1 4 5 8 9 12 13 and row 1 holds 2 3 6 7 10 11 14 15.
  - PSMZ32 / PSMZ24 use the same block order XOR 24.
  - Evidence: Doc. The measured maps (decomp `layout` batch, `maps.npz`) are
    equal to these tables.
- **PSMCT16 / PSMCT16S / PSMZ16 / PSMZ16S.**
  - A page is 64x64 pixels and holds blocks of 16x8.
  - The four documented block orders are in `em_gs_raster.c`.
  - A column is 16x2 pixels.
  - Evidence: CT16 and Z16 are measured. The test decodes every CT16 and Z16
    buffer through the measured maps. CT16S and Z16S are Doc.
- **PSMT8.**
  - A page is 128x64 pixels and holds blocks of 16x16 in the PSMCT32 block
    order.
  - A column is 16x4 pixels. Byte = column * 64 + (j & 1) * 4 + (j >> 1) * 16
    + ((x >> 3) & 1) * 2 + (r & 1) * 8 + (r >> 1). Here r = y & 3, and
    j = (x & 7) XOR 4 when (r >> 1) XOR (column parity) is 1.
  - Evidence: measured from the texture batch's identity and random T8
    uploads read back from `gs.bin` (all bytes). Every T8 upload of the
    later batches is also compared (section 7 B).
- **PSMT4.**
  - A page is 128x128 pixels and holds blocks of 32x16 in the PSMCT16 block
    order.
  - Nibble = column * 128 + (j & 1) * 8 + (j >> 1) * 32 + ((x >> 3) & 3) * 2
    + (r & 1) * 16 + (r >> 1), with j as for PSMT8.
  - Evidence: measured (the T4 uploads, all nibbles).
- **T8H / T4HL / T4HH.** Stored in bits 24..31, 24..27 and 28..31 of a CT32
  word. Doc.
- **The drawing path's tables (2026-10-12, PERFORMANCE.md "Progress"
  P11).** The CT32 / Z32 layouts (frames, Z buffers, CT32 textures, the
  CT32 CLUT loads) and the T8 / T4 layouts are separable: the address is
  base + row(width, y) + column(x), wrapped by the 4 MiB mask, where T8 /
  T4 rows with ((y >> 1) XOR (y >> 2)) & 1 read a second column table
  (the swapped 4-pixel halves above). The model's pixel loops read the
  frame, Z and texel addresses from such tables (`em_gs_raster.c` section
  1b), sampled from the functions above, so they add no layout of their
  own. Evidence: `make test-gs-swizzle` (the sums equal `em_gs_addr32` /
  `addr8` / `addr4` at every x, y and width with varying base blocks, and
  at every base block; EM_TEST_FULL=1 2.15 billion addresses) and section
  7 part A (the CT32 and Z32 tables against the measured maps). CT16 / Z16
  buffers and the other texture formats keep the functions.

### 2.1 GIF packets (`em_gs_gif`)

The GIF tag fields are NLOOP, EOP, PRE, PRIM, FLG and NREG / REGS.
- **PACKED descriptors.** 0 PRIM, 1 RGBAQ, 2 ST, 3 UV, 4 XYZF2 (ADC selects
  XYZF3), 5 XYZ2 (ADC selects XYZ3), 6..9 TEX0 / CLAMP (the low 64 bits as
  the register value), A FOG, C / D XYZF3 / XYZ3 (the same PACKED layout as
  4 / 5, without a drawing kick), E A+D, F NOP. Only the documented bits of
  each field are used. In REGLIST, E and F skip their word.
- **The Q of a PACKED RGBAQ** is 1.0 at the start of every GIF tag and then
  the Q of the last PACKED ST in that tag. A+D writes of RGBAQ or ST do not
  change it.
- **REGLIST:** two registers per quadword (an odd count pads the last
  one). **IMAGE:** transfer data.
- Evidence: the A+D and IMAGE paths are exercised by every capture packet.
  p8_gif (decomp `build/b16/gscap8`) measures the rest:
  - `pk_st_rgbaq_xyz2`: PRE with a PRIM, descriptors 2, 1, 5, 256 sprites
    with their own Q: exact.
  - `pk_q_after_packed_st`, `pk_q_after_ad_rgbaq`, `pk_q_after_ad_st`: a
    tag of [RGBAQ, XYZ2] after a tag with a PACKED ST (Q 0.25..2.0), after
    an A+D RGBAQ with Q 3, or after an A+D ST. All exact with Q 1.0; the
    earlier model, which kept the Q across tags, left 1,024 values off in
    each.
  - `pk_uv_xyzf2_fog`: descriptors 3, 1, 4 (fogged Gouraud UV triangles,
    nearest) and A, 1, 5 (FOG then XYZ2 sprites): exact except 1 value, a
    UV triangle texel (section 8.7).
  - `pk_junk_adc_ad_nop`: descriptors 1, E, F, 5 with ones in every unused
    bit of RGBAQ and XYZ2, two vertices with ADC: exact except 1 Gouraud
    colour value (section 8.3).
  - `reglist`: [PRIM, RGBAQ, XYZ2, XYZ2] and an odd count [RGBAQ, XYZ2,
    XYZ2]: exact.
  - p8_gif2 (third run): `pk_desc0_prim` (descriptor 0 with ones above bit
    10), `pk_desc6_8_tex` (descriptors 6 and 8 per sprite, junk in the
    high 64 bits) and `reglist_e_f` (REGLIST E and F words holding FRAME
    and SCISSOR values that would move the drawing if written) are exact.
    `pk_descCD_xyz3` sends strip vertices through descriptors D and C in
    the 64-bit register layout; the reference reads them in the PACKED
    XYZ layout and does not draw at them. That reading is exact; reading
    the register layout (the first model) leaves 4,320 values off,
    ignoring the descriptors 1,913, and the PACKED layout with a drawing
    kick 1,117.
  - Not measured: descriptors 7 and 9 (context 2, refused in strict
    mode).

### 2.2 Transfers

- **HOST -> LOCAL.** Pixels arrive in raster order over the TRXREG rectangle
  from (DSAX, DSAY): 4, 3, 2 or 1 bytes per pixel, or a nibble for T4 (low
  nibble first).
- Evidence: measured. Every upload rectangle of the captures equals the
  reference through the model's own addressing: CT32 textures and CLUTs, T8,
  T4, the address textures and the blend destinations.
- **LOCAL -> LOCAL** is Doc. Strict mode refuses it.

## 3. Primitives

### 3.0 The vertex queue

- **Kicks.** XYZ2 / XYZF2 kick and draw; XYZ3 / XYZF3 kick without drawing.
  A PRIM write empties the queue.
- **Assembly.** Lists draw every 1 / 2 / 3 / 2 vertices. Strips use the last
  three vertices and fans the first and the last two. A line strip draws
  from the last two.
- **Attributes.** With PRMODECONT.AC 1 they come from PRIM, otherwise from
  PRMODE.
- Evidence: Doc, and the capture packets, including a tristrip, trifans,
  line strips and the level strips.
- **Flat colour.** A triangle takes its third vertex. A line takes its
  second vertex. A sprite takes its second vertex (IIP 0 or 1). A point
  takes its own. Sprite Z and F come from the second vertex.
- Evidence: measured (GSCAP `flat_select`, `z_small`).

### 3.1 Triangle coverage

- **Window coordinates** are vertex (12.4) minus XYOFFSET. Pixel (x, y) is
  sampled at the integer point (x, y).
- **Rule.** A pixel is covered when its sample point lies inside the
  triangle's edges as the reference computes them in binary32 (below). A
  sample on an edge counts when that edge is a left edge or a horizontal
  top edge (top-left rule).
- **Scissor.** The bounds are inclusive.
- **The binary32 edges** (since 2026-12-07, lane GS-MODEL round 6;
  `tri_edges`, `tri_span` in em_gs_raster.c; before it each row's span was
  solved exactly from the edge equations in 64-bit integers). The vertices
  are sorted by Y as for the setup of 4.5 (stable): t the top, m the middle,
  b the bottom, coordinates in pixels (exact in binary32); each edge's
  slope is f32(dx / dy). Row y is drawn when Yt <= y < Yb. Above the middle
  vertex's row (16 y < Ym in 1/16 pixel) the long edge t-b and the short
  edge t-m are x = f32(xt + f32((y - yt) dx/dy)); from Ym on, the long edge
  restarts from its binary32 value at the middle vertex's Y, xlm = f32(xt +
  f32((ym - yt) dl)), as x = f32(xlm + f32((y - ym) dl)), and the short edge
  m-b likewise from the top short edge's binary32 value there, x2m =
  f32(xt + f32((ym - yt) d1)), as x = f32(x2m + f32((y - ym) dx/dy)) (m's
  own x when the top two vertices share a Y). The pixels are ceil(xl) ..
  ceil(xr) - 1. It is the setup's per-half shape (the attributes take the
  middle vertex as their base from Ym on, 4.5): where the long edge's
  restart lands beside an exact pixel centre, a sample exactly on the edge
  changes side.
  - Found from the in-game residue: g42_l10b row 1498's pixel (223, 75)
    lies exactly on the long left edge of an STQ tristrip triangle (from
    (114.5625, 67.8125) to (288.0625, 79.3125), slope 15.087, the middle
    vertex at Y 74.8125); the reference does not draw it, and its row then
    starts at 224, which also moves (253, 75)'s colour start (3.2): with the
    pixel left out and the row started at 224 the dump is exact. The
    restarted edge gives 223.00002 there; the edge evaluated from the top
    vertex gives 223.0 exactly (drawn), accumulated per row 223.00002 too.
  - Every designed test agrees and four open ones close: p4_misc `cov_nd_0`
    (2 values) and `cov_nd_2` (1), the "not watertight below the middle
    vertex" pairs of 8.4, GSCAP `gouraud_strip` (its coverage and last
    colour value) and `z_range16` (1 colour, 1 Z): 794 of 906 tests exact
    with the colour start of 3.2. The 288 triangles of p6_cov (edges through
    pixel centres) and GSCAP's 38,809 coverage pixels stay exact.
  - Ruled out (each a mutation of the model that fails
    test_gs_raster_reference): the edges evaluated from the top vertex in
    both halves (`cov_nd_0`, `gouraud_strip`, `z_range16` stay off); each
    edge accumulated per row in binary32 (49 in-game pixels against 13);
    slopes as f32(dx * f32(1 / dy)) (791 exact, `cov_nd_1`, `strip_fan`,
    the `z_apex5_*` four off); xlm rounded once from the exact value (791);
    the bottom half's sum in double from xlm (`tri_int` off); the short
    edge m-b from the bottom vertex (`cov_nd_2`); the long edge's restart
    from the bottom vertex (`cov_nd_0`, `gouraud_strip`). Not separated:
    the top half evaluated exactly instead (every test and dump the same).
  - **The short edge restarts too** (same round, after the rest). In game
    g40_costume_close row 2700's last pixel (13, 195), max 4 under three
    additive STQ sprites, was a coverage pixel: a fogged STQ triangle
    (PRIM 0x03C, vertices (38.75, 184.5), (12.5625, 190.1875), (13.5,
    200.5)) whose short edge m-b has slope 1/11 and passes exactly through
    (13, 195); from m's own x the binary32 edge is 13.0 there (drawn), the
    reference leaves it out (leaving that pixel out makes the dump exact),
    and the top short edge's binary32 value at m's Y, 12.562502, gives
    13.000002. Then probe 23, designed and captured after the rule (decomp
    `build/gs_model6_capture/probe_cov.py`, kept in
    `build/fork_refs/pixels/b16/gscap23`; test part K): 400 flat
    triangles whose edge m-b passes through a pixel centre, 280 of them
    placed where the two starts draw differently. The restart draws all 400
    exactly; m's own x misses 889 pixels in all 280; the restart value
    rounded once (a fused multiply-add) misses 158 pixels in 56. The
    conformance set and the other 14 dumps do not see it (no change).
- Evidence (before round 6, the exact rule; all still exact):
  - GSCAP: 500 triangles and 38,809 pixels with 0 mismatches, including
    the XYOFFSET, half-pixel and scissor tests. The other 23 candidate
    rules mismatch 564..4,959 pixels (decomp GS_CONFORMANCE.md 5.2).
  - p6_cov: 288 triangles (12 tests x 24), each with an edge through pixel
    centres. The edges cover 24 slopes, both sides, both directions and
    three vertex slots. All exact.
- Exception: section 8.4.

### 3.2 Colour and fog weight in triangles

This is the arithmetic that reproduces every Gouraud colour and fog-weight
value of the captures (except 8.3).

1. **First drawn pixel.** For each row, `xd` is the first covered pixel, or
   the scissor's left bound when that is further right.
2. **Blocks.** Pixels are grouped in 4-pixel blocks aligned to x ≡ 0 mod 4.
   The start block holds `xd`; `jd = xd mod 4` is its lane.
3. **Values.** With V0 the attribute's binary32 row start at (xd, y) from
   the setup of 4.5 (vertex values 0..255; the sorted vertices, the four
   binary32 factors, the per-half base vertex; since 2026-12-07, lane
   GS-MODEL round 6; before it E, the exact plane value) and g = dC/dx,
   the exact gradient:
   - start `V7 = floor(128 * V0(xd, y))` (8.7 fixed point);
   - block step `s = trunc(512 * g)` (toward zero; in 1/128 units per 4
     pixels);
   - lane offset `L(d) = trunc(128 * d * g)` with d = lane − jd (−3..3);
   - pixel x, in block k after the start block at lane j, holds
     `V7 + k * s + L(j − jd)`.
4. **Use.** The 8-bit colour is that value >> 7. The texture function and
   fog use the 8.7 value itself (section 5.1).

The fog weight takes the same start (its vertex values F). Round 6's
evidence: in game, every Gouraud residue pixel of the kept dumps was a
start one 1/128 off where the 8.7 value meets a texture-function boundary
(g42_l10 row 1500's two, g42_l10b 1498's (274, 106), g61_water 40's one,
g61_water 400's (317, 112) through the copy buffer: each made exact by
moving that pixel's 8.7 colour by one unit, `tools/gs_replay_residue.py -v`
and a scratch "what if" replay), and the binary32 start makes them exact
with nothing else moved (in-game 28 -> 15 pixels with the fog). In the
designed sets it closes 8.3: GSCAP `gouraud_rand_3` and `gouraud_strip`'s
starts, p8_gif `pk_junk_adc_ad_nop`, and with the fog weight p7_lvl
`ct32_3` and `small_3`. Mutations that fail test_gs_raster_reference: the
exact plane (the rule before; 5 tests), the fog weight from the exact plane
(`ct32_3`, `small_3`), the start rounded to nearest (713 exact), the base
always the top vertex (`gouraud_strip`, `fog_tri`, `xyofs_*`, the p7_lvl
variants), the start's sum rounded once in double (`gouraud_strip`,
`pk_junk_adc_ad_nop`). Not separated: the block step and lanes from the
binary32 gradient instead of the exact one (every test and dump the same).

Evidence (the rule before round 6; still exact):
- **p3_start** (38 tests). Triangles have dC/dx = k/512 exactly over
  512-pixel rows, so every row shows its start to 1/512. The geometry
  covered vertical, sloped and off-screen left edges and three inner
  scissors.
  - The 23 colour tests (376,832 values) and 8 fog tests (131,072) are all
    exact.
  - This fixed the 1/128 start, the start at the scissor-clipped first
    pixel, the dependence on `xd mod 4` and the relative lanes.
- **Earlier models.** floor(exact) matched 41,607 of 42,072 values. The
  best previous model (row start plus a 2^-9 step) matched 291,373 of
  291,716 (decomp GS_CONFORMANCE.md 5.3).
- **This model** reproduces all Gouraud, ramp and field tests of GSCAP and
  all dithered Gouraud frames, except the 5 values of 8.3.

### 3.3 Z in triangles

Settled 2026-12-07 (lane GS-MODEL round 7; `z_setup`, `z_start`, `z_row`,
`z_pix` in `em_gs_raster.c`). Z uses the **same binary32 setup as STQ**
(4.5: vertices sorted by Y, stable; e1 = m - t, e2 = b - t; det and the
four factors fa = f32(e2y / det), fb = f32(-e1y / det), fc = f32(-e2x /
det), fd = f32(e1x / det), each a binary32 operation), with everything
after the factors in binary64:
- **Gradients.** With the vertex Z differences exact (e1v = Zm - Zt, e2v =
  Zb - Zt), dZ/dx = e1v fa + e2v fb and dZ/dy = e1v fc + e2v fd (binary64
  products and sum).
- **Row start** at the row's first drawn pixel xd, from the per-half base
  vertex B of 4.5 (the top vertex above the middle vertex's Y, from it on
  the middle one, or the left one of a top-tied pair):
  `z0 = (ZB + dZ/dy (y - YB)) + dZ/dx (xd - XB)`.
- **In the row:** 4-pixel blocks aligned to window x mod 4 (jd = xd mod 4).
  Lane j of the start block holds `v = z0 + f32(f32(j - jd) * f32(dZ/dx))`
  (a binary32 lane offset); each next block adds `4 dZ/dx` to every lane
  (binary64, once per block). The pixel's Z is `floor(v)`.
- **Vertex Z equal in binary32.** When the three vertex Z round to the same
  binary32 value (Z32 values within its ulp of each other, above 2^24),
  there is no step along the row: every pixel of a row takes the row start
  (which still has dZ/dx's share from the base vertex's column).
- **Clamp.** Values beyond the format clamp to its maximum. Z24 keeps the
  stored top byte.
- Evidence (numpy over the recorded register writes first, then the C
  model; the suite's 100 Z tests, 1,884,160 values):
  - the rule: 0 values off (the rule before, the top vertex and f32(1/A),
    16,563; with the in-game g61_water row 400's sliver, 8.1);
  - its parts, each changed alone (values off in the suite): the vertex Z
    differences rounded to binary32 23,271; the gradient in binary32
    42,986 (with binary32 products 41,771); the factors in binary64 41,772,
    or f32(1 / det) times the edge 14,060; the base vertex always the top
    10,383; the base Z in binary32 9,903; the in-row step exact
    1,772; the lane offsets exact 1,772 or rounded once 166; the block step
    in binary32 9,508; the lanes aligned to the block start 1,789;
  - probe 24 (section 7 part L, designed and captured after the rule,
    chosen where the alternatives draw differently): 120 far-vertex
    slivers, 100 triangles with a vertex 300 .. 2,900 px away and 100
    general ones (Z32, Z24, Z16), all exact; it separated what the suite
    could not: the factors from the binary32 determinant (an exact
    determinant leaves 18,233 values in 100 slivers and far triangles; 0
    in the suite), the block step added once per block after the lane
    offset (on the designed planes: the product kb * 4 dZ/dx, the rule
    before, leaves 8,152 values, the block steps added before the lane
    3,192, the rule 3,116) and the row start's order (the x term first:
    87 more values);
  - the equal-binary32 rule: the 12 random probe-24 triangles whose
    vertex Z round to one binary32 value had 3,605 values off without it,
    0 with it (the designed planes' 71 such triangles 31,773 -> 0); the
    same rule for any equal pair breaks the suite (31,551);
  - the top-vertex rule of 2026-09-27 was exact on p4_z but one triangle
    (dZ/dx = 1/512 exactly); its p4_z numbers are kept in git history.
  - Z24 / Z16 clamping: measured (GSCAP `z_range`).
- Not exact: probe 24's one-ulp residue at designed Z32 values of 2^31
  and more (8.1).

### 3.4 Sprites

- **Coverage:** x0 <= x < x1 and y0 <= y < y1 on the sorted corners.
- **Colour, Z and F** come from the second vertex.
- **Texture coordinates:**
  - UV, the row coordinate V (measured 2026-10-10 and 2026-10-20, below):
    accumulated in binary32, one step a row, from the TOP corner (the
    lower Y, with its V, whatever the order the corners are given in),
    starting at the first row drawn (the first covered row, or the
    scissor's top row when the sprite starts above it). For bilinear
    sampling the value accumulated is the coordinate the filter reads, V -
    0.5 texel (h = 0.5; nearest: h = 0), as the column rule's W. In texels
    and pixels (V / 16 and Y / 16, both exact), each operation rounded to
    binary32: d = (vB - vT) / (yB - yT); at ys, the first row drawn, v =
    (vT - h) + (ys - yT) d, the product and the sum each rounded; at every
    next row v += d, rounded; the coordinate is floor(16 v) in 1/16 texel,
    plus 8 for bilinear, which the filter takes off again (section 4.2).
    Scaling by powers of two is exact, so the same holds in 1/16 units.
    Where the gradient is dyadic every value is exact and this is the floor
    of the exact value; where it is not, the accumulated rounding leaves
    some rows one 1/16 texel off the floor of the exact value.
  - UV, the column coordinate U (measured 2026-10-20, below): 16.16 fixed
    point, W in 2^-16 texel, set up in binary32 from the LEFT corner (the
    lower X, with its U, whatever the order the corners are given in). For
    bilinear sampling W is the coordinate the filter reads, U - 0.5 texel
    (h = 0.5; nearest: h = 0). In texels and pixels (U / 16 and X / 16,
    exact), each operation rounded to binary32: d = (uR - uL) / (xR - xL);
    W0 = trunc(((uL - h) + (xs - xL) d) 2^16), toward zero (a start below
    half a texel rounds up); the four-column step G = trunc(d 2^18); the
    lane offsets L_k = trunc((k d) 2^16), k = -3 .. 3. xs is the first
    column drawn: the sprite's first covered column, or the scissor's left
    column when the sprite starts left of it. The columns go in groups of
    four aligned to window x mod 4 (whatever XYOFFSET's X): lane L of the
    group holding xs (r = xs mod 4) is W0 + L_(L - r), and each next group
    adds G. The 1/16-texel coordinate is floor(W / 2^12), plus 8 for
    bilinear, which the filter takes off again (section 4.2). Where d is
    dyadic and the start exact this is the floor of the exact value (every
    gradient the conformance packets used but one, and every UV sprite of
    the first level's world frames); otherwise the binary32 setup and the
    truncations leave a column one 1/16 texel off the floor of the exact
    value where that value lies within a few 2^-16 texel of a boundary.
  - STQ (since 2026-12-07, lane GS-MODEL round 2): the UV rules above,
    from corners in texels. Each corner's coordinate is its quotient
    rounded to binary32 times the texture size, u = f32(S / Q) * 2^TW
    (rows: T and 2^TH), after the vertex grid of 4.5, with the second
    vertex's Q for both corners; the column rule (16.16 fixed point from
    the left corner, lanes in groups of four) and the row rule (binary32
    accumulation from the top corner at the first drawn row) then run
    from those corners exactly as for UV, with h = 0.5 for bilinear. A
    sprite whose Q is not positive and finite, or with a corner beyond
    2^20 texels, keeps the rule before on that axis (the exact affine S /
    Q per pixel, stq_div; not measured).
- Evidence:
  - Coverage: 93 sprites, 5,704 pixels.
  - STQ sprites (2026-12-07): the fork's capture of the lane's probe 16
    (decomp `build/gs_model2_capture/probe_stq2.py`, kept as
    `build/fork_refs/pixels/b16/gscap16`; test_gs_raster_reference part H):
    `p16_spr_s` 120 sprites of height 4 with S varying, `p16_spr_t` 120 of
    width 8 with T varying over 256 rows, Q 1, 0.75, 1.5, 3 and 0.4, corners
    in either order, starts left of / above a scissor at 37, read through
    probe 5's address textures (every pixel names its 1/16-texel
    coordinate). With the UV rules from the binary32 quotients every one of
    29,554 decoded columns and 14,835 decoded rows is the reference's. The
    rule before (the exact affine S / Q) left 137 columns and 160 rows off
    (548 and 1,280 colour words); stepping S in 4- or 8-wide binary32
    blocks as in triangles 145 / 116 columns, a binary32 accumulation per
    pixel 444, a product from the corner 134; the UV row rule on columns
    437, the column rule on rows 100. The errors of the rule before were up
    to 0.01 of a 1/16 texel, below on rising and above on falling
    gradients: the truncated fixed-point step, not binary32 noise. In game:
    AREA14's additive glow sprites (PRIM 0x056, ALPHA Cs + Cd, T4 texture
    at TBP 0x1ED8) were 622 of g40_costume_close row 2700's 632 off pixels
    and 111 of row 3400's 183.
  - The second vertex's Q: p3_stq `sprite_q_bil` / `sprite_q_near` are
    exact. The alternative (each corner's own S/Q, interpolated) leaves
    5,580 and 4,066 values off there, and 2,520 in p4_rcp.
  - The row rule: 001DDE10's depth-of-field pass (CHAIN_PAGE.md section
    6.2), captured in the PCSX2 fork on both sides of the pass (decomp
    `build/dof_capture`: 7 frames and a repeat; section 7,
    `test_dof_pass_reference`). Its blend sprite stretches 256 texel rows
    over the 224 rows of a half-line field (V 0.5..256.5 over Y
    -0.5..223.5: 8/7 texel a row), so every seventh row (y = 3 mod 7) has
    an integer exact value. With the floor of the exact value the model
    left field / copy pixels off in every frame a blend reaches (open_w0170
    2,695 / 1,349, open_w0300 2,209 / 1,039, open_w0880 639 / 373,
    play_first_control 183 / 126, play_hill_slide 251 / 160). Solving each
    integer row from the pixels only the last blend reaches (its source is
    the captured copy itself) gives one 1/16 texel below the exact value at
    rows 24, 31, 38, 45, 52, 59, 157 and 164, and the exact value at rows 3,
    10, 17 and 66 .. 150 (15 rows); the floor of the exact value fits every
    other row. The binary32 accumulation reproduces all 23 rows and every
    other one. A product from the start in binary32 (the step per 1/16
    pixel, per pixel or in normalised units, also through a reciprocal or
    a fused multiply-add), a product from the first row and an
    accumulation in double precision each miss the 8 rows below the exact
    value; blocks of four rows miss 14. With the rule all 7 frames are
    bit-exact (all 4 MiB of local memory). On every UV sprite of the
    conformance packets (29,272 row and column positions, among them
    GSCAP `mag_a_bil_frac`'s row of exact value 65 at the non-dyadic
    gradient 8/21, where the reference reads 65) the accumulation gives the
    floor of the exact value, so the 906 tests are unchanged.
  - The row rule's corner, start row, shift and sum order (2026-10-20).
    The depth-of-field blend has its corners top to bottom and its first
    covered row drawn, so it could not tell these apart. The status pages'
    live frames could: the BATTERY page background's wide layer (0020A7A0:
    V 0..64 over 250 to 286 rows from above the field, corners given
    bottom to top) drew under the rule before in 19 + 26 of the port's 369
    page frames a row that the alternatives read differently, and strict
    mode refused it. Two designed probes in the fork measured them (decomp
    `build/status_field_capture`, the lane's own scripts in an ignored
    folder, gs_conformance's harness, the software renderer; 8-pixel-wide
    sprites, U constant, over a 64 x 256 texture whose row r is (16 r &
    0xFF, r, ...), so every drawn pixel names its 1/16-texel row):
    - `probe_rows.py` p14_rows: 448 sprites: those 45 live sprites (window
      rows and V as the port built them) and 19 settled ones, corners
      bottom to top inside the scissor, top to bottom and bottom to top
      starting above a scissor at 24, sprites whose fused start differs,
      and random controls. Every one of 12 binary32 candidates (from the
      corner given first, the top or the bottom one; at the first covered
      row or the first drawn row; fused or not) misses: the rule before
      fits 226 sprites, the best (top corner, first drawn row) 388, its
      misses one 1/16 texel at isolated rows; fixed point (the column
      rule's shape, 16- to 24-bit steps, lanes of 1 to 8 rows) at most
      223. With V - 0.5 accumulated (the filter's coordinate, as the
      column rule's W) every pixel of all 448 sprites fits.
    - `probe_rows2.py` p15_rows_holdout (captured after the rule was
      written down): random sprites of every kind, bilinear and nearest;
      sprites with U and V both non-dyadic, any corner order, above and
      left of the scissor; 64 sprites found by search whose row start's sum
      order ((vT - h) + p d against vT + (p d - h)) changes a drawn row,
      and 64 whose column start's sum order changes a drawn column. Every
      pixel of the six tests is the rule's; the other sum orders leave 512
      (rows) and 72 (columns) pixels off. So both axes take (t - h) + p d.
    The level smoke through the AREA01 arrival with this rule (2026-10-20)
    presents every world frame as before: of its 15,466 committed frames
    only the 369 BATTERY page frames differ from the branch head's (now GS
    fields, STATUS_FIELD.md 3d); every other field hash, and the 13,813-tick
    log, is the same. Before (2026-10-10, an instrumented run): the only UV
    sprites with a non-dyadic gradient in the first level's world frames
    were the depth-of-field blends (a scratch build counting every UV sprite
    drawn: 52,764 of 105,808
    UV sprites, all on the row axis, none starting above the scissor or
    upward, no column gradient non-dyadic), and the level smoke with the
    check in place refuses nothing. The same run with the column rule
    (2026-10-20, a scratch build counting the UV sprites whose column step
    is not dyadic, whose drawn columns differ from the floor of the exact
    value, and that strict mode refuses): 105,808 UV sprites, 0, 0 and 0.
    And with the binary32 column rule (2026-10-20 afternoon, a scratch
    build comparing every drawn column with the rule before, one worker,
    through the AREA01 arrival): 105,808 UV sprites, 40,594,432 columns, 0
    changed, nothing refused (the run passes through a01_arrival).
  - The column rule. The status pages' fork captures (decomp
    `build/status_field_capture`, section 7 `test_status_field_reference`:
    the original's whole GS list of a BATTERY page frame through the model
    from the GS memory it starts from, against the memory after it) left
    7, 222 and 709 words of the field off with the floor of the exact
    value, all in the background's wide layer (0020A7A0's 128 texels over
    561 pixels from x = -24.6, bilinear, corners given bottom to top).
    Four designed probes in the fork then measured the rule (decomp
    `build/status_field_capture`, the lane's own scripts in an ignored
    folder, gs_conformance's harness, the software renderer; UV sprites of
    height 1, V constant, nearest over a 64-texel ramp or bilinear over a
    16-texel one, which names the 1/16 texel; 2,048 sprites, about 360,000
    decoded columns):
    - `probe_cols.py` p10_cols: seeded random sprites with non-dyadic
      gradients chosen to meet integer values, starting inside a scissor
      at 0 and left of one at 37, first vertex on the right, U decreasing.
      An 18-bit step truncated toward zero, accumulated from xs, fitted all
      but 19 columns (the rule of 2026-10-20 morning); each row with an open
      column fitted one constant offset on that accumulator.
    - `probe_open.py` p11_open: one parameter a test (position, start value,
      width, gradient, sub-pixel start, row, a scissor at 37, corner order),
      every row a gradient m / 3 1/16 texel a pixel whose exact value is an
      integer every third column: the offset depends on xs mod 4 and on
      nothing else in the position, start value, width or row.
    - `probe_open2.py` p12_open: the step's truncation remainder j / q (q =
      3 .. 17) over xs mod 4, and the sub-pixel start. Each row fits a
      constant offset per x mod 4: lane offsets inside groups of four, and a
      start rounded up below half a texel, down above (the bilinear filter's
      coordinate truncated toward zero).
    - `probe_holdout.py` p13_holdout (captured after the rule was written
      down): random sprites of every kind (55,000 columns, all predicted),
      starts whose binary32 association matters (which ruled out the
      exact-integer step and lanes, a start as (uL + p d) - h and one fused
      multiply-add), XYOFFSET X at 1025 and 1024.5 pixels (the lane groups
      follow window x: aligned to the GS's x leaves 68 columns off).
    The rule draws every probe column and every word of the five captured
    status frames. Ruled out on the same data: a start in double precision
    (152 columns of p11 off), from the first vertex as given (p10 rtl 2),
    floored (p10 6), no half-texel shift (the status frames: 85,447 words),
    lanes as k G / 4 (p10 6), lane groups one column off (p10 11). The 906
    conformance tests are unchanged (703 bit-exact, as before).

### 3.5 Points

- The point lights pixel (floor(x + 1/2), floor(y + 1/2)). Its own
  attributes are used. Points are textured like any primitive (UV, or STQ
  with the grid of 4.5) and dithered (5.3).
- Evidence: 24 points (GSCAP raster). p8_misc `tex_points_{uv,stq}_{near,
  bil}` (1,024 textured points each) and `dither_points_*` (4,096 points
  each) are exact.

### 3.6 Lines

- **Major axis.** It is the axis of the larger extent; a 45-degree line is
  x-major.
- **Pixels lit.** For every centre line on the major axis from the start
  (inclusive) to the end (exclusive), the pixel at the minor coordinate
  rounded half up is lit. It is not lit when the end point lies inside that
  pixel's diamond (|dx| + |dy| < 1/2). A point exactly on the boundary
  counts as inside when its minor offset is negative.
- **Before the start.** The pixel just before the start is lit only when
  the start lies inside its diamond.
- **Attributes** (settled 2026-12-07, lane GS-MODEL round 7; `LineAcc`,
  `line_attr`): stepped along the major axis one pixel at a time from the
  first pixel drawn (the pixel before the start, or the start), with len
  the major extent in pixels and s the pixel's major distance from v0
  (negative for the pixel before the start):
  - colour and F in binary32: `g = f32(f32(c1 - c0) / f32(len))`, the
    first pixel `v = f32(c0 + f32(g * f32(s)))`, each next pixel
    `v = f32(v + g)`; the 8.7 value is `floor(128 v)`. Flat lines take v1's
    colour, F still steps;
  - Z in binary64: `gz = (z1 - z0) / len`, the first pixel `z0 + gz s`,
    each next pixel `z + gz`; `floor`.
- Evidence:
  - Coverage: 136 lines and 1,931 pixels, 0 mismatches (decomp
    GS_CONFORMANCE.md 5.2).
  - Attributes in the suite (numpy over the recorded writes, then C): the
    rule leaves 0 of the 9 colour values the rule before left
    (`floor(128 * exact)`: p3_start `lines_x` 3, `lines_y` 4, GSCAP
    `gouraud_line` 2); the binary32 product from v0 at every pixel leaves 8,
    the binary64 value 9. Z: per-pixel binary64 steps 0; the product from v0
    5, a binary32 gradient 15, the gradient times f32(1 / len) 49.
  - Probe 24 (section 7 part L, held out): 150 Gouraud lines with Z32 Z
    (short, and long ones crossing the buffer from up to 2,500 px away),
    120 fogged lines (XYZF2, both IIP) and 200 tests of 8 short lines read
    at their first pixel: every colour and F value exact. Each alternative
    is killed there (tests with a colour value off): the start as one
    rounding `f32(c0 + g s)` 40, the gradient as `dc * f32(1 / len)` 55,
    the product from v0 at every pixel 166, the binary64 value 164. Z (the
    rule leaves 52 words, below): a binary32 gradient 10,072 words in 350
    more tests, the reciprocal 62 words, the product from v0 at every pixel
    114 (fewer at the short lines' first pixels, 23 against 46, more along
    the long ones).
- Not exact: 52 Z words of probe 24 one LSB high in the reference (8.1).

### 3.7 The span: queued primitives and the constant-Z decision

The reference decides one thing over a **span** of primitives rather than
per primitive: whether the STQ vertex grid of 4.5 applies.
- **Triangles and points:** the grid applies exactly when **every vertex
  of every primitive in the span has the same Z** (Z 0 or any other
  value). Whether Z is written or tested plays no part, and neither does
  any other state. A triangle list whose triangles each have one Z, but
  not the same one, gets no grid (p8_more `trilist_flat`), and neither do
  points of different Z (p8_class `c*_rev_tri_point`).
- **Sprites:** a span of sprites always uses the grid, whatever the Z of
  either corner (p8_class `sprite_corner_*`, `c*_sprite_tri`). The model
  leaves sprite vertices out of the Z comparison; since a class change ends
  the span, a sprite span holds only sprites.

This is almost certainly an artefact of the reference (a real GS has no
notion of a span). It is modelled because it decides 1/16-texel
coordinates, and the Original profile measures against this reference.

**Implementation.** The model queues primitives with their state (a copy
of the Draw state and the context) and draws the queue in order when the
span ends (`span_end`). Each boundary is either **measured** (a capture
shows that the reference's span ends there, or does not) or **unmeasured**.
The model ends the span at an unmeasured boundary too, but records it: see
"Unmeasured boundaries" below.

**Measured to end the span:**
- a primitive whose class (point, line, triangle, sprite) differs:
  triangle to sprite and back, triangle to point and back (p8_class
  `c*_tri_sprite`, `c*_sprite_tri`, `c*_rev_*`, `c*_tri_point`);
- a primitive whose attribute bits differ: IIP (p7_flush `prim_iip`,
  p8_span `rev_prim_iip`), FGE and ABE (p8_span `prim_fge`, `prim_abe`),
  TME and FST (p8_span `rev_prim_tme`, `rev_prim_fst`). AA1, FIX and CTXT
  1 are refused in strict mode (section 6);
- a TEX0 write that changes TBP0, TCC or TFX (p7_flush `tex0_tfx`, p8_more
  `tex0_tbp`, `tex0_tcc`), with TME 1;
- a change of TEX1 (a K change with MXL 0, p8_span `tex1_k`), CLAMP
  (p7_flush), TEXA (a CT32 texture, which TEXA does not affect: p8_span
  `texa`), all with TME 1;
- ALPHA with ABE 1 (p8_span `alpha_abe1`), PABE with ABE 1 (`pabe_abe1`),
  FOGCOL with FGE 1 (`fogcol_fge1`), DIMX with DTHE 1 (`dimx_dthe1`, on a
  CT32 frame, where DIMX changes no pixel);
- a change of TEST, COLCLAMP, DTHE (p7_flush), XYOFFSET, SCISSOR, FRAME
  (FBMSK), ZBUF (PSM, with ZMSK 1) and FBA (p8_span `xyoffset_move`,
  `scissor_shrink`, `frame_fbmsk`, `zbuf_other`, `fba`);
- a CLUT load (4.6) that changes the CLUT buffer (p8_more
  `t8_clut_reload_change`; the queued primitives still read the old CLUT,
  p8_misc `clut_cld1_same_value`), or that loads from another CBP even
  with the same contents (p8_more `t8_tex0_cbp_reload`,
  `t8_tex2_cbp_reload`), while the span is textured;
- a HOST -> LOCAL transfer into the span's texture, frame or Z memory, even
  with the bytes already there (p8_span `trx_tex_same`, `trx_frame`,
  `trx_z`). The model tests an overlap of whole pages, which these tests
  hit; how the reference decides an overlap near a page edge is not
  measured;
- the caller's `em_gs_flush` (reads of local memory must call it first;
  `em_gs_read_frame_rgba` does).

**Measured not to end the span:**
- the same value written again (TEX0, TEX1, XYOFFSET, SCISSOR in
  p7_flush; TEST, CLAMP, COLCLAMP, DTHE, FRAME, ALPHA, FOGCOL and a TEX2
  giving the same TEX0 in p8_span);
- ALPHA and PABE with ABE 0, FOGCOL with FGE 0, DIMX with DTHE 0
  (p7_flush, p8_span `pabe_abe0`, `dimx_dthe0`);
- TEXFLUSH, a PRIM rewrite, a switch from strip to triangle list, a
  transfer into unused memory (p7_flush, p7_scope);
- MIPTBP1 with MXL 0 and TEXCLUT with a CT32 texture (p8_span `miptbp1`,
  `texclut`);
- TEX0 or TEX2 writes that change only the CLUT fields (CBP, CPSM, CSM,
  CSA, CLD), with any texture format (p8_span `tex2_cbp`; p8_more
  `tex0_cbp_ct32`, `tex0_cld_ct32`, `tex2_cld_ct32`, `tex2_csa_ct32`,
  `t8_tex0_cbp_noload`, `t8_tex2_cbp_noload`). A CLUT load decides for
  itself (above);
- a reload of the same CBP with the same contents (p8_more
  `t8_tex0_same_reload`), and a transfer into CLUT memory without a reload,
  with the same or other bytes (`t8_clut_mem_same`, `t8_clut_mem_other`).

**Unmeasured boundaries.** The model ends the span at:
- a TEX0 / TEX2 write that changes only TBW, PSM, TW or TH;
- a CLUT load from the same CBP with the same contents but another CPSM,
  CSM or CSA, and the first CLUT load the model sees while a textured span
  is queued (the reference's previous CBP is unknown);
- SCANMSK changes;
- LOCAL -> HOST and LOCAL -> LOCAL transfers (both refused in strict mode);
- a barrier of em_gs_world's workers that falls inside the span (section 9:
  the GS's span does not end there; the chain keeps the pixels the
  unbroken span's or faults).

A span that ends at one of these starts or extends a **chain**. When a
later span ends, the model checks the chain: if one of its spans has one Z
and uses STQ, and the chain's Z are not all equal, merging the spans would
change that span's grid decision. The result then depends on an unmeasured
rule: `span_faults` counts it, and strict mode refuses it
(`EM_GS_REFUSE_UNMEASURED`, "a span boundary the grid decision depends
on"). The pixels are drawn under the model's rule, but the Original
profile faults the scene. A measured boundary, or a primitive of other
attributes or class, closes the chain.

**Why the reference's rule looks field-based.** A TEX0 or TEX2 write with
CLUT fields that differ does not end the span, but a CLUT load from another
CBP does, even with the same bytes. A TEXA change ends it although a CT32
texture does not use TEXA, while MIPTBP1 and TEXCLUT do not. So the rule is
not "the pixels would change"; the model lists the measured cases instead
of guessing a principle.

Evidence (decomp `build/b16/gscap7`, `gscap8`; probes
`tools/gs_conformance_probe7.py`, `tools/gs_conformance_probe8.py`):
- **p7_lvl.** The four level strips of p3_stq, each with one feature
  changed: no fog, flat, DECAL, CT32 texture, Z ALWAYS, a triangle list,
  S / 4, and all of them at once. None of them brings the grid back: with
  it 35..73 values per test are off, without it 0 or 1.
- **p7_wrap.** p3_stq's twelve perspective triangles and the four strips
  over the address texture, under CLAMP and REPEAT. The grid applies in all
  32 drawing tests; wrapping plays no part.
- **p7_z.** Each geometry drawn in five ways:
  - Z written with varying vertex Z (ALWAYS or GEQUAL): no grid;
  - varying vertex Z without a Z write: no grid;
  - Z written with all vertex Z 0: grid;
  - alpha test only: grid.
- **p7_zc.** Constant vertex Z (0x123456 or 1) gives the grid. One strip
  vertex with Z 1, or Z planes in x only or y only, give no grid. With the
  one differing vertex, a per-triangle rule would still leave 22..49
  values off per strip, because the later triangles have equal Z.
- **p7_scope.** In all 16 tests, one varying-Z triangle anywhere removes
  the grid from the whole span, across PRIM rewrites, a strip / list
  switch, a same-value TEX1 and a FOGCOL write, in either order.
- **p7_flush, p8_span, p8_more.** A varying-Z half strip, one write, a
  constant-Z half strip (or the reverse for TME and FST). The writes change
  no pixel except through the grid; the model, run with the boundary
  forced to end and forced not to end, predicts 19..49 values that differ
  per p8_span / p8_more test (`gs_conformance_probe8.py discriminate`;
  for `t8_clut_reload_change` the no-end prediction is the grid switched
  off, 42 / 49 values). The reference matches one of the two predictions
  exactly in every test, apart from the UV half strips of
  `rev_prim_fst` (8 and 5 values, all in the UV half, section 8.7).
- **p8_class.** Strips, 1,024 2x2 constant-S sprites (p4_rcp's
  construction) and points over a 1024 x 1 address texture, one set after
  the other with nothing between. With the class rule the tests are exact;
  without it 151..2,116 values per test are off.

All p7 and p8 tests are exact apart from the 8.2 residue of 1-2 values in
the perspective triangles, the level Z of 8.1 (closed 2026-12-07), the UV half strips of
p8_span `rev_prim_fst` (section 8.7) and the two p8_gif values (2.1).

### 3.8 The scissor: per pixel, no whole-primitive rejection

- **Rule.** A primitive is rasterized by its own rules (3.1 .. 3.6) wherever
  its vertices lie; the scissor (SCISSOR_1, inclusive bounds) then decides
  each pixel. Nothing rejects a whole primitive because its bounding box
  lies past the scissor. So a line or point that starts within half a pixel
  outside the scissor draws the in-scissor pixels its rasterization lights.
  `plot` is the only scissor test in `em_gs_raster.c`.
- **Which reference.** This is the PCSX2 fork's behaviour. PCSX2 2.6.3
  dropped such a line or point whole (decomp PCSX2_FORK_GS_DIFF.md 3.3: an
  upstream change widened the rejection rectangle by half a pixel). The
  user decided on 2026-10-09 that the port follows the fork ("Follow the
  fork"). Real hardware has, as far as the public documentation goes, only
  the per-pixel scissor; that the fork is the closer one is an inference,
  not a hardware measurement.
- **Evidence.** The decomp's probe 9 (`gs_conformance_probe9.py`, set
  `gscap9`, decomp GS_CONFORMANCE.md section 10; captured on the fork,
  `fork_refs/pixels/b16/gscap9`): `p9_edges`, 40 tests (each inner-scissor
  edge, the first vertex 0 .. 1 px past it in sixteenths: perpendicular
  lines both ways, steep and shallow diagonals, a parallel line, points on
  whole and half positions), and `p9_game`, 5 tests (the game's five
  alpha-blended Gouraud line strips at x 427.9375 + 2k through y 214,
  223.25 and 231.5625, as strips and as separate lines, the middle vertex
  at 223.5 and 223.5625, and triangle / sprite controls). **45 of 45
  bit-exact** in colour and Z, strict mode, no refusal (part G of
  `test_gs_raster_reference.py`, 2026-10-10). The model needed no change:
  its rules of 3.5 and 3.6 already gave the fork's pixels. Against 2.6.3's
  capture of the same packets (decomp `build/b16/gscap9`, evidence only)
  the model differs in exactly the 24 tests where the fork does, the
  primitives 2.6.3 dropped, so the check discriminates the two rules.
- **The game's pixels.** `p9_game` `strips_22325` and `lines_22325` are the
  primitives of the first play segment's row-223 pixels (decomp
  PCSX2_FORK_GS_DIFF.md 3.2: row 223 at x 428, 430, 432, 434 and 436, the
  lamp's cables): the model writes the outside segment's first pixel there,
  as the fork does. The 8 demo_hill captures (segment 5, offsets 68 .. 96)
  where the two builds differed by those 5 pixels are not kept on the fork
  side, so they are not compared frame for frame; the port's own demo_hill
  frames of that stretch (`build/video_compare/demo_hill/native`, a port
  run of 2026-10-09, not pixel-aligned with the original elsewhere: 3.3 ..
  6.9 % exact) light all 5 pixels in all 8 frames, +3 .. +54 per channel
  over 2.6.3's frame (the fork's documented difference: brighter by up to
  53), where row 222 above them differs by at most 5. That is consistent
  with the fork's pixels; bit equality there rests on `p9_game`.

## 4. Texturing

### 4.1 Nearest

- The texel is (floor(u), floor(v)) of the texel coordinate at the integer
  sample.
- Evidence: measured (GSCAP), including fractional UV and minification.

### 4.2 Bilinear

1. U = floor((u − 1/2) * 16), and V likewise. The index is U >> 4 and the
   weight is U & 15.
2. Horizontal first: `a = t00 + ((t10 − t00) * fu >> 4)`.
3. Then vertical: `a + ((b − a) * fv >> 4)`. Every shift is a floor.

- Evidence: 14,651 of 14,651 pixels (GSCAP).
- **Filter choice.** The model uses MMAG. With MXL 0 and MMAG equal to MMIN
  (the level class, TEX1 0x60) the LOD does not matter. MMAG ≠ MMIN and the
  mipmap filters are Doc, and strict mode refuses them.

### 4.3 Wrap modes

- They apply to the integer texel index:
  - REPEAT: i & (w − 1);
  - CLAMP: 0..w − 1;
  - REGION_CLAMP: MINU..MAXU;
  - REGION_REPEAT: (i & MINU) | MAXU.
- Evidence: 8 of 8 tests.

### 4.4 Sprite texture coordinates

See 3.4.

### 4.5 STQ: the vertex grid and the divide

- **The vertex grid.** When the span uses the grid (3.7: one Z, or a
  sprite span), every vertex's S and T are floored to 2^−(14 − E) and its
  Q to 16 significant bits (2^−(15 − E)). E is the binary exponent of that
  vertex's Q; a sprite uses the second vertex's Q for both corners.
  Otherwise S, T, Q are used as given.
- **In a triangle** (since 2026-12-07, lane GS-MODEL): S, T and Q are
  stepped along each row in binary32, not evaluated per pixel. At the row's
  first drawn pixel xd (the first covered pixel, or the scissor's left
  column) each takes the binary32 row start V0 of the setup below (since
  round 5; before it the exact plane value rounded to binary32). The
  pixels go in blocks of B aligned to window x mod B; lane j of the block
  holding xd (jd = xd mod B) holds f32(V0 + f32((j - jd) * dV/dx)), with
  dV/dx the setup's binary32 gradient, and each next block adds
  f32(B * dV/dx) to every lane, the sum rounded to binary32 (to nearest). **B is 4, and 8 when Q is equal at the three
  vertices.** The quotient below then divides the stepped values. This is
  the shape of a 4-lane (8-lane) binary32 SIMD loop, so it is very likely
  PCSX2's software renderer's arithmetic rather than the GS's (whose
  internal precision is not documented); the Original profile measures
  against that reference.
- **The binary32 setup and row start** (settled 2026-12-07, lane GS-MODEL
  round 5; `stq_setup`, `stq_grad`, `stq_start` in em_gs_raster.c). Every
  STQ triangle's attributes (S, T, Q; U, V under the affine rule below) are
  set up in binary32, every operation rounded to nearest:
  - the vertices are sorted by Y, stable (of two at one Y the first sent
    comes first): t the top, m the middle, b the bottom; e1 = m - t,
    e2 = b - t in pixels (exact);
  - det = f32(f32(e1x e2y) - f32(e1y e2x)) and four factors fa =
    f32(e2y / det), fb = f32(-e1y / det), fc = f32(-e2x / det),
    fd = f32(e1x / det) (correctly rounded divisions);
  - per attribute with vertex values V: e1v = f32(Vm - Vt), e2v =
    f32(Vb - Vt), dV/dx = f32(f32(e1v fa) + f32(e2v fb)), dV/dy =
    f32(f32(e1v fc) + f32(e2v fd));
  - the row start at xd of row y: from the base vertex B,
    f32(f32(VB + f32(dV/dy (y - YB))) + f32(dV/dx (xd - XB))), where B is
    the top vertex for the rows above the middle vertex (16 y < Ym in
    1/16 pixel) and the middle vertex for the others, the row exactly at
    Ym included; when the top two vertices share a Y, the left one of them,
    whatever the order they were sent in.
  The model's quotient stays the correctly rounded binary32 division.
  - Found with two designed captures (decomp
    `build/gs_model5_capture/probe_stq6.py` and `probe_stq7.py`, kept in
    `build/fork_refs/pixels/b16/gscap20`, `gscap21`;
    test_gs_raster_reference part J), the address texture of p5 (a pixel
    names floor(f32(S / Q) 2^14) - 8): S = cQ + R with c on the 1/16-texel
    grid and R a plane growing about 1/8 ulp a pixel, so each row's reading
    flips once, where the reference's computed S / Q crosses c, and the
    flip pins its error at that pixel to about an eighth of an ulp.
    Probe 20 (123 tests: Q planes with full-mantissa gradients in three
    geometry classes and two vertex orders, dyadic Q planes that leave S's
    error alone, S equal at the vertices that leaves Q's error alone, the
    flip near the row's first pixel, scissor-clipped starts): the exact
    plane rounded once (the rule before) left 607 of its 3,814 rows off;
    the rule above none. Probe 21 (100 tests: top-flat triangles in all
    six submission orders and bottom-flat ones in three, Q varying and Q
    equal; the middle vertex on a row and 1/16 above and below it) settled
    the sort, the tie and the half boundary.
  - The same rule takes the affine rule's open start (106 of 1,746 rows,
    round 4) and s_gen_1's group step (-88,852: the setup's gradient is
    the value two ulps off the exact quotient that round 4 asked for) with
    it. All 906 tests: 736 -> 788 bit-exact, colour values 432 -> 52;
    probes 16, 18, 19: 653 -> 1 word (p16 tq4_1); in game 178 -> 28 pixels
    (section 7, `gs_replay_residue.py`).
  - Ruled out on probes 20 and 21 (the scratch harness pins each row's
    start interval, then the C model): lanes from the start formula
    evaluated per lane (756 of 906 tests exact); fused multiply-adds; the
    products summed in the other order (x term first); the exact plane
    rounded once; the start's sum rounded once (753); a left-edge
    walk; the left edge as the base below the middle vertex; factors as
    f32(1 / det) times the edge terms (690 of 906 tests exact); the
    gradient rounded once from exact products (767); the base always the
    top vertex (749); "y <= Ym" for the half (p21_mid, 24 tests off); the
    tie by X ascending (p21_tie 8 tests off) or by submission order alone
    (16); the right vertex of a top-tied pair as base (32). The ones with a
    count in brackets were run as mutations of the C model (switched on in
    a scratch copy), and each fails test_gs_raster_reference.
- **When Q is equal at the three vertices: the affine rule** (since
  2026-12-07, lane GS-MODEL round 4; it replaces the B = 8 stepping
  above, which stays only for a Q-equal triangle whose vertex texels fail
  stq_texels' range). The reference does not divide per pixel: it steps
  the texel coordinates as the UV sprite's columns (3.4). Each vertex's
  coordinate in texels is u = f32(S / Q) * 2^TW (v: T and 2^TH), after the
  vertex grid; U and V are set up from those values by the binary32 setup
  above (since round 5; round 4 used their exact planes). At the row's
  first drawn pixel xd, W0 = trunc(U0 * 2^16), toward zero, where U0 is
  the setup's binary32 row start taken with h (0.5 bilinear, 0 nearest)
  off the base vertex's value first: U0 = f32(f32(f32(UB - h) + f32(dU/dy
  (y - YB))) + f32(dU/dx (xd - XB))) (since round 6; f32(dU/dx) is the
  gradient);
  the pixels go in groups of four aligned to window x mod 4, lane L of the
  group holding xd (r = xd mod 4) is W0 + L_(L - r) with L_k =
  trunc(f32(k * f32(dU/dx)) * 2^16), k = -3 .. 3, and each next group adds
  G = trunc(f32(dU/dx) * 2^18). The 1/16-texel coordinate is
  floor(W / 2^12), plus 8 for bilinear. 16.16 fixed point, groups of four
  and truncation toward zero are the UV sprite's column rule; a fixed-point
  W of 32 bits would also explain 8.9's overflow at 2^15 texels.
  - Found with a numpy harness over the designed captures (p5_s, p16_tri_q,
    p18, p19: 197 Q-equal triangles), then the C model: colour words off
    in those sets 11,768 -> 653 (p16_tri_q 928 -> 55, p19_row 10,528 ->
    238, p19_row2 159 -> 72, p18_row2 60 -> 31; p18_row stays 0; p5_s 93
    -> 257: s_gen_1 12 -> 226, below, the other p5_s tests 81 -> 31). Each part is pinned by the per-row
    W0 intervals (every pixel of a row bounds W0 once the steps are known):
    with G and L as above every row of 196 of the 197 triangles has a
    consistent W0; a group step rounded to nearest leaves 123 rows
    inconsistent, floored 256, groups of eight (in fixed point) turn
    p16_tri_q 55 into 387, a step 4 * trunc(dU/dx * 2^16) 21,694 words,
    S instead of U in fixed point (2^-24 .. 2^-30) 1,898 at best.
  - All 906 tests: 733 -> 736 bit-exact (GSCAP persp_0 and p5_s s_v1000_4,
    s_vhalf_4 now exact); colour values off 272 -> 432, all of the rise
    s_gen_1's (+214). Mutations the test kills: the rule off (12
    failures), G rounded (4), the start not rounded to binary32 (27), the
    groups aligned to xd instead of window x (6).
  - In game the game's Q-equal STQ triangles are few: g61_water row 400
    23 -> 20 pixels, haze +6500 16 -> 14; every other kept dump unchanged
    (tools/gs_replay_residue.py).
  - Round 4 left the start one binary32 step off in 106 of 1,746 rows
    whose W0 the readings pin, and s_gen_1 needing G one unit larger than
    trunc of the exact gradient gives (-88,852 against -88,851). Both were
    the setup: with round 5's binary32 setup and row start (above) every
    pinned row and s_gen_1 are exact. Round 5 left 8 words at single
    mid-row pixels of five Q-equal tests (8.2).
  - **The half texel comes off first** (2026-12-07, lane GS-MODEL round 6;
    `stq_start_h`). Round 5 took h off the finished binary32 start,
    trunc((U0 - h) 2^16). The five tests (p5_s `s_s3_1`, `s_vhalf_1`,
    `s_v1000_1`, `s_c2_1`, p16 `tq4_1`) have U just above 256 (S = 0.25,
    TW 10) and dU/dx 2^-13 a pixel, 8 units of W: the reference flipped one
    pixel later, W one unit lower, at each. With h off the base vertex's
    value the sums round at the magnitude of U - h (255.x: ulp 2^-16, one
    unit of W) instead of U's (256.x: 2^-15), and all five are exact; no
    other test changes (906: 799 -> 803; with the repeat 1,034 -> 1,038).
    Then probe 22, designed and captured after the rule was derived
    (decomp `build/gs_model6_capture/probe_aff.py`, kept in
    `build/fork_refs/pixels/b16/gscap22`; test part J): affine triangles
    (Q 1, Q equal not 1, UV) whose U crosses a 1/16-texel (bilinear) or
    texel (nearest) step along a slanted line at 0.2 .. 6 units a pixel, so
    each row's flip names W to about a unit. p22_pow (53 triangles, U - 1/2
    just below 128, 256 and 512 with U above), p22_lane (32: dU/dx a
    binary32 just below n/3 units whose f32(3 dU/dx) rounds up to n units),
    p22_gen (40 general ones, both filters, scissored starts): all 125
    exact with the rule. Each alternative fails it, as a C mutation: h off
    the finished start (round 5's rule) 529 rows in 39 tests; h off after
    the y term, f32(f32(UB + y term) - h) + x term, 352 rows in 37; the x
    term before the y term 22 rows in 3; the start not rounded (exact
    plane, double sum) 1,118 values in the 906; W0 rounded to nearest 529
    rows; the lane offsets from the exact k dU/dx, without the binary32
    product, 50 rows in 19 p22_lane tests (and the conformance set does not
    see it); lanes floored 47 rows, rounded 37; G = 4 trunc(dU/dx 2^16)
    1,096 rows; G floored or rounded fails GSCAP `persp_0`, p19 and p21. W0 floored
    instead of truncated ties on probe 22 (every W there is positive) and
    fails GSCAP `persp_0` (5 values). Not separated: h taken off every
    vertex value before the setup (the differences are the same; only U
    values below about 2^-8 would tell).
- **The texel coordinate** is `floor(f32(S / Q) * size * 16)` in 1/16
  texel: the quotient is rounded to binary32 before the scale. Nearest uses
  >> 4; bilinear uses − 8 as in 4.2. Coordinates beyond 2^40 are clamped
  (not measured).
- Evidence (every test named here has vertex Z 0, so its span has one Z):
  - **p4_rcp:** 2,944 constant-STQ sprites and 128 constant-STQ triangles
    over a 1024-texel address texture. All exact with the grid.
    - Without it: 3,976 values off in 4 of the 6 tests.
    - A fixed 2^-14 / 2^-15 grid without the exponent: 420 off.
  - **p5_s** (39 tests, Q = 1, S planes): 191 values off. Without the grid
    44,297. Without the binary32 rounding of the pixel values 263.
  - **p5_q** (39 tests, Q planes): 1,597 off, 138,213 without the grid.
    Taking E from one vertex for all three (the first, the last, the
    largest or the smallest Q) is worse in every case: 17,936..23,726
    colour values off against 2,019 (the 541 tests of gscap..gscap6,
    measured before the span rule, which does not change them).
- **The binary32 quotient** (fix round): in p8_class, three sprites have
  an exact S/Q * 16384 within 0.0005 below an integer (for example
  10,863.9996), and the reference reads the next 1/16 step, which binary32
  rounding of the quotient gives. With it p8_class is exact; without it 22
  values in 7 tests are off. p5_q drops from 1,597 to 1,543 values off (20
  tests better, 4 worse: `sq_gen_0`, `_2`, `_3`, `_7`); GSCAP `persp_1`
  and `level_class` drop by one value each and `persp_2` rises by one. A
  binary32 reciprocal times S is worse (p4_rcp 16 values off).
- **The row stepping** (2026-12-07, lane GS-MODEL; scratch harness in
  the session scratchpad, numpy over the p5 address readings, then the C
  model). With Q = 1 (p5_s) the reading is floor(S * 2^14) - 8 directly,
  so each pixel bounds the reference's S to 1/16 texel. Against the exact
  plane the reference's S drifts linearly from the row's first pixel (s_gen_4:
  -2.8e-5 of a 1/16 texel a pixel, 0 at xd, the same slope on every row):
  a binary32 sum's rounding. The drift each test needs (a slope range over
  all its rows) contains the 8-pixel block sum's prediction on all six
  s_gen tests (s_gen_3 [-6.5, 1.4] predicted -4.3; s_gen_4 [-35.5, -28.1]
  -28.5; s_gen_5 [11.7, 38.1] 15.3, in 1e-6 / pixel) and excludes the
  4-pixel sum's on s_gen_3, 4 and 5 (56.7, 32.5, -106.8). With Q varying
  (p5_q `sq_gen_*`) the 4-pixel sum fits: 1,506 values off before, 70
  after; the 8-pixel sum 1,655. Mixed widths (S 8 and Q 4 and the
  reverse) give 1,411 and 1,520. All 906 tests: exact plane 703 bit-exact
  and 1,874 colour values off; B 4 everywhere 733 and 888 (p5_s 709); B 8
  everywhere 706 and 1,923; the rule (4, 8 when Q is equal) **733 and 272**.
  Every Z count is unchanged; the STQ points and sprites do not use it
  (their tests stay exact). Ruled out on the same data: the quotient as S
  times a binary32 reciprocal (sq_gen 85, p5_q 128) or in double (86 / 161),
  fixed-point steps of 2^-22 .. 2^-31 truncated (p5_s 166 at best),
  row starts from a binary32 plane at vertex 0 in three sum orders (p5_s 84
  .. 96, sq_gen 56 .. 78, no order better on both) and from a binary32 edge
  walk (116 / 78), lanes from the block's aligned start (98 / 70).
  In game (the original's GS streams through the model against the fork's
  finished buffer, FINISH_LINE.md section 49): g42 rows 1500 and 1498, 28
  and 28 pixels -> 14 and 14; g40_costume_close 119 / 161 -> 105 / 133.
- **The condition for B = 8** (settled 2026-12-07, lane GS-MODEL round 2):
  Q equal at the three vertices, whatever its value. Probe 16's `p16_tri_q`
  (20 triangles, Q 1, 0.75, 1.5, 3 and 0.4 at every vertex, general S
  planes; test_gs_raster_reference part H): B 8 when Q is equal leaves 928
  colour words off, B 8 only when Q = 1 1,919, B 4 everywhere 2,264. The
  928 left are the open row start (8.2; the Q = 1 tests have them too,
  `tq0_0` 115). Normalising each vertex to f32(S / Q) with Q 1 (an affine
  path, as the sprites' corners) gives 981: not that. The game's
  perspective triangles rarely have equal Q.
- Residual noise: section 8.2.

### 4.6 CLUT

- **Loading** happens on a TEX0 write when CLD says so (CLD 0..5 with the
  CBP0 / CBP1 compare), CSM1.
- **CT32 entries.** The low halfword is kept in buffer slot i and the high
  halfword in i + 256.
- **PSMT8.** Index i reads the 16x16 CLUT image at i with bits 3 and 4
  swapped.
- **PSMT4.** It reads the 8x2 image row-major at CSA * 16.
- **Filtering.** Bilinear filters the looked-up colours.
- **CLD.** 0 no load; 1 load; 2 load and CBP0 = CBP; 3 load and CBP1 =
  CBP; 4 load only when CBP differs from CBP0, then CBP0 = CBP; 5 the same
  with CBP1. CBP0 and CBP1 are independent. A load reads the CLUT memory
  at that moment: rewriting the memory without a load leaves the buffer
  as it was.
- Evidence: GSCAP texture batch, T8 / T4, both filters, CSA 1 (4 of 4
  tests), and the level class. p8_misc `clut_cld4`, `clut_cld5`,
  `clut_cld45_cross`, `clut_cld0_cld1`, `clut_cld1_same_value`,
  `clut_cld2_3` (T8 sprites drawn after each TEX0, the CLUT memory
  rewritten between loads) are exact; loading on every CLD 4 / 5 leaves
  256 values off in `clut_cld4` / `clut_cld5`.
- The span effects of a load: 3.7.
- CSM2, CT16 CLUTs and TEXA expansion (CT24 / CT16 textures) are Doc.

### 4.7 UV triangles (FST 1)

- **The affine rule of 4.5** (since 2026-12-07, lane GS-MODEL round 6;
  `uv_affine` in em_gs_raster.c): U and V in texels (u = U / 16, exact in
  binary32) are set up by the binary32 setup of 4.5 and stepped as the
  Q-equal STQ triangles are, 16.16 fixed point in groups of four aligned to
  window x mod 4, W0 = trunc((U0 - h) * 2^16) from the binary32 row start,
  step trunc(f32(dU/dx) * 2^18), lanes trunc(f32(k dU/dx) * 2^16). Before
  it U and V were interpolated exactly and floored in 1/16 texel.
- Evidence: all of 8.7 closes (p3_stq `uv_tri_bil` 9, GSCAP `tri_uv` 1,
  p8_span `s0_rev_prim_fst` 8 and `s1_rev_prim_fst` 5, p8_gif
  `pk_uv_xyzf2_fog` 1: 799 of 906 tests exact), p4_misc `uv_exact_*` stay
  exact, and in game gsdump_g73 row 3500's two pixels (max 171, the
  "coverage swap" where two UV strips meet, PRIM 0x154) are exact. A
  mutation moving u by 2^-12 texel fails (`tri_uv`, `uv_tri_bil`,
  `uv_exact_*`, `uv_tri_near`). Not separated: dU/dx from the exact
  gradient rounded once (the same counts).
- The GPU kernel does not step U, V this way: since round 6 the GPU pack
  hands UV triangles to the CPU model, as it does STQ triangles.

### 4.8 Decoded texture copies (how the model reads texels; no rule of its own)

The model reads the texels of 4.1 / 4.2 from a decoded copy where it can
(em_gs_raster.c section 4b; PERFORMANCE.md "Progress" P13). The copy defines
no texel of its own: it holds the value fetch_rgba would read from memory and
the CLUT buffer for each texel, and it is read at the indices the wrap of 4.3
gave.
- **Which textures.** PSMCT32, and PSMT8 / PSMT4 with a PSMCT32 CLUT (the
  formats the first level samples), whose wrap stays inside the texture on
  both axes: REPEAT and CLAMP; REGION_CLAMP with MINU <= MAXU < width;
  REGION_REPEAT with (MINU | MAXU) < width (and the same for V). Every other
  texture is read from memory as before.
- **What a copy holds.** The rectangle the wrap can reach (REPEAT / CLAMP:
  the whole texture; REGION_CLAMP: MINU..MAXU; REGION_REPEAT: MAXU..(MINU |
  MAXU)) as 32-bit colours, the palette applied (4.6: the CT32 CLUT entry's
  low halfword at slot i, the high at i + 256). Rows are decoded on their
  first read. A copy is keyed by the texture's TBP0, TBW, PSM, the rectangle,
  CSA for PSMT4 and the palette it applied (compared in full), so a CLUT load
  that changes the CLUT buffer selects another copy.
- **When a copy is out of date.** A copy lists the 8 KiB pages its texels lie
  in. Before a span (3.7) draws, the pages its frame (and its Z buffer when
  Z is written) can reach inside the scissor are stamped with the span's
  number; a copy whose pages were stamped since the span its rows date from
  is decoded again. In the span that draws into its pages the texture is read
  from memory, so a primitive that samples its own frame or Z buffer, or what
  an earlier primitive of its span drew, reads memory as before. Transfers
  (HOST -> LOCAL data, LOCAL -> LOCAL), em_gs_write_pixel and
  em_gs_memory_written (memory written outside the EmGs: em_gs_world's
  uploads, memory images and restores, for every worker) drop the copies
  over the pages they wrote.
- **Row bands and threads.** Each EmGs keeps its own copies. In lockstep
  (EmGs.tee) a band can be ahead of another by at most the span being drawn,
  and a copy is never used in a span that writes its pages, so every band
  reads what memory holds for it. In em_gs_world the barriers (section 9)
  order the workers the same way, and a copy reads only texels of the reach
  the recorder orders (the rectangle above is that reach).
- **Evidence** (P13): every texel a copy gave was compared with memory's at
  the same moment in a self-check build over the demo (6 and 3 workers) and
  the route to a01_00: no difference in 15.37 billion samples (61.5 billion
  texels). The GS proof set gives the previous step's results (the one fb2
  line that moved does so with the previous step's binary too: the
  display's backing scale, 10.2). A
  HEAD-against-M3 random differential (235,424 primitives) with transfers,
  CLUT changes, render to texture and pokes leaves equal local memory at 1,
  3 and 8 bands, and catches eight broken variants of the rules above.
  tests/gs_world_test.c compares the cache off (EM_GS_TEXCACHE=0) with it
  on, and an upload over a sampled texture between frames.

## 5. Pixel pipeline

### 5.1 Texture function at the interpolators' precision

C7 and A7 are the 8.7 vertex colour and alpha from section 3.2. For
sprites and flat shading they are the value << 7.
- **MODULATE:** C = min(255, Ct * C7 >> 14); A = TCC ? At * A7 >> 14 :
  A7 >> 7.
- **DECAL:** C = Ct; A = TCC ? At : A7 >> 7.
- **HIGHLIGHT:** C = min(255, (Ct * C7 >> 14) + (A7 >> 7)); A = TCC ?
  min(255, At + (A7 >> 7)) : A7 >> 7.
- **HIGHLIGHT2:** C as HIGHLIGHT; A = TCC ? At : A7 >> 7.
- **Untextured:** C = C7 >> 7.

Evidence:
- **p3_start `mod_*`** (MODULATE over constant 0xFF texels with Gouraud
  colour, 65,536 values): exact. With the 8-bit colour (Ct * C >> 7),
  62,248 values are off.
- **p6_tfx** (25 tests, 395,264 values): all four functions x TCC 0 / 1,
  over two textures, with and without fog, on exact colour planes. All
  exact. With the 8-bit colour and alpha, 258,183 values are off.

### 5.2 Fog

- C' = FOGCOL + ((C − FOGCOL) * F7 >> 15), with F7 the 8.7 fog weight of
  section 3.2. It is applied after the texture function.
- Evidence:
  - p3_start `fog_*` (8 tests, 131,072 values): exact. With the 8-bit
    weight, 78,223 values are off (44,588 in p6_tfx).
  - GSCAP `fog_cols` and `fog_tex` (constant F): the same formula with
    F7 = F << 7.
- CHAIN_PAGE.md section 5 and OWNER_DRAW.md section 7.2 stated
  (F * C + (255 − F) * FOGCOL) >> 8. That form is wrong: it matches only
  1,040 and 640 of 4,096 pixels (decomp GS_CONFORMANCE.md 5.5).
- **In the Metal path (2026-09-28).** Every fog site (the object units and
  the static world, the chain page's primitives, the shadow receivers, and
  the skinned path's draws) uses this rule with the 8.7 weight, through one
  shader copy (EM_FOG_GS_MSL) of the CPU mirror `em_fog_gs_blend7`
  (src/gfx/metal/em_fog_gs.h; `em_fog_gs_blend` is its constant-F form,
  F7 = F << 7). The weight of Metal's screen-linear F is
  `em_fog_gs_weight7`: F7 = floor(128 * F + 0.01), the epsilon absorbing
  float noise at vertex and constant values. On the skinned path the colour
  entering the fog is the texture function's 8-bit value floor(Ct * Cv /
  128) (float noise absorbed by 0.001), and the fogged result is exact
  8-bit, as the GS writes it. `tools/test_gs_fog_conformance.py`
  (`make test-gs-fog-conformance`) requires all 8,192 pixels of GSCAP
  `fog_cols` and `fog_tex` equal through the CPU and the Metal shader, and,
  for a Gouraud F (part C, the eight p3_start `fog_*` tests at the exact
  plane value), 342,349 of 342,831 channel values through
  `em_fog_gs_weight7` + `em_fog_gs_blend7`, where the 8-bit weight the
  shaders used before (floor(F + 0.001) with >> 8) gives 186,635; the other
  482 follow the DDA stepping of 3.2. Still not the GS: the per-pixel F is
  Metal's float interpolation at its own sample points (no DDA), and the
  colour entering the fog is the 8-bit texture function (5.1 uses the 8.7
  colour).

### 5.3 Alpha test, DATE, Z test, blend, dither, CT16, FBA, FBMSK, COLCLAMP

These are the GSCAP rules (decomp GS_CONFORMANCE.md 5.5) and the p8_misc
point cases, all exact:
- **Alpha test.** The eight ATST modes compare the post-function alpha with
  AREF. AFAIL:
  - KEEP writes nothing;
  - FB_ONLY writes RGBA and no Z;
  - ZB_ONLY writes Z only;
  - RGB_ONLY writes RGB, keeps the destination alpha and writes no Z.
- **DATE.** A pixel is written only where the destination alpha bit equals
  DATM.
- **Z test.** NEVER, ALWAYS, GEQUAL and GREATER are unsigned compares
  against the stored Z. ZMSK keeps Z.
- **Blend.** ((A − B) * C >> 7) + D per channel (floor); As and Ad are
  unclamped. PABE blends only where As bit 7 is set.
- **Dither.** Only on 16-bit frames with DTHE, for triangles, lines and
  points; sprites are not dithered. The value is (C + DIMX[y & 3][x & 3]),
  clamped or wrapped by COLCLAMP, then >> 3. Evidence for the primitive
  kinds: probe2 `dither_kinds_ct16` (flat and Gouraud triangles and a
  Gouraud line dithered, IIP 1 and DECAL sprites not) and p8_misc
  `dither_points_ct16_d1_cc1` / `_cc0` (4,096 points each: exact dithered;
  undithered, 2,164 and 2,166 values off). The CT32 and DTHE 0 controls
  are exact. The first version of this document said points were not
  dithered; no capture had drawn one, and the capture shows they are.
- **CT16 alpha** is A bit 7.
- **FBA** ORs 0x80 into the written alpha.
- **FBMSK** keeps the masked destination bits.
- **COLCLAMP 0** keeps the low 8 bits.
- **Order in the model (2026-10-12, PERFORMANCE.md "Progress" P12).** A
  pixel is written only when the scissor, SCANMSK, the Z test and DATE
  pass, and the alpha test passes or its AFAIL mode still writes; every
  failing test returns before any store. The Z test and DATE read no
  texel, so `plot_dst` runs them (and reads the frame word) before
  `plot_src` samples the texture and applies the alpha test, the blend and
  the writes. The alpha test can still withdraw the Z write (FB_ONLY,
  RGB_ONLY). The bytes are those of the previous order (the GS proof set
  and a random differential with the texture aliasing the frame and Z).

### 5.4 Specialized span loops (how the model draws its common states; no rule of its own)

Most of the first level's pixels are drawn in a few states, and the model
draws those through dedicated loops (em_gs_raster.c section 9b;
PERFORMANCE.md "Progress" P14). A loop defines no rule of its own: it runs
the rules of 3.1-3.4, 4.2-4.8 and 5.1-5.3 as `plot_dst`, `plot_src` and
`sample` run them, in their order, with the primitive's state read once.
- **Which primitives.** Sprites and triangles drawn into a PSMCT32 frame
  without DATE or SCANMSK, with Z off or ZTST ALWAYS, GEQUAL or GREATER on a
  PSMZ32 / PSMZ24 buffer (where Z is read or written); textured ones only
  bilinear and from a decoded copy (4.8); untextured sprites stay with the
  trivial-state fill (PERFORMANCE.md P7) and `plot`. In the first level
  these are the depth-of-field pass's copy and blend sprites, the snow and
  fire sprites, the world's textured triangles and gsw_alpha_clear's strip
  (section 9). One loop per kind (textured sprite, textured triangle,
  untextured triangle), Z mode (none, GEQUAL, GREATER) and blend (on or
  off); every other state draws through the generic path, unchanged.
- **What changes.** Only how the work is arranged: the frame's and Z
  buffer's row in the address tables (2.0) is looked up once a row; a
  sprite's texel columns and bilinear weights once a column (its U depends
  on x alone, PERFORMANCE.md P6) and its two texel rows once a row (decoded
  at the row's first pixel that passes the Z test, as `sample` decodes
  them); the texture function's four TFX cases are one expression (DECAL as
  a multiply by 2^14, exact), and the alpha test's AFAIL outcome is chosen
  per primitive. The bilinear step a + ((b − a) f >> 4) is computed as
  (a (16 − f) + b f) >> 4: 16a is a multiple of 16, so both are floor((16a
  + (b − a) f) / 16), and the four 8-bit channels then share one 64-bit
  multiply in 16-bit lanes (each lane at most 255 * 16, no carry between
  lanes). Coordinates and attributes are draw_sprite's and draw_triangle's
  expressions as written (-ffp-contract=off).
- **Developer switches.** EM_GS_SPEC=0 draws everything through the generic
  path; EM_GS_SPEC_CHECK=1 draws each primitive a loop takes by the generic
  path first, puts its frame and Z words back, draws it by the loop and
  compares the words and the counters (a difference aborts);
  EM_GS_SPEC_COUNTERS=<file> counts the loops' primitives and pixels per
  frame (STARTUP.md "Developer switches").
- **Evidence** (P14): the GS proof set gives the previous step's results; a
  HEAD-against-M2 random differential (241,116 primitives, every state the
  loops read in every combination, 1, 3 and 8 bands) leaves equal local
  memory, also with the check on, and twelve broken variants of the loops
  are caught both by the differential and by the check; the check on the
  live route found no difference: the demo to counter 4650 at 6 and 3
  workers and the route to a01_00 (1.12 billion primitives over its 6
  workers, 86.7 % of its pixels drawn by the loops); the bilinear
  rewrite equals `sample`'s step for every channel value and weight
  (1,048,576 cases) and for 204 million random texel quadruples;
  tests/gs_world_test.c compares the loops off with on and runs the check.

### 5.5 The loops' four-pixel blocks (how the loops run; no rule of its own)

Since PERFORMANCE.md P25 the specialized loops of 5.4 draw four pixels of a
row at a time where the compiler has vector types (src/gs/em_gs_simd.h: the
GCC / clang generic vectors on arm64 and x86-64, so one source serves NEON,
SSE2 and AVX; three multiplies have a native NEON form). Every lane computes
the scalar loop's expression for its pixel, so the bytes are 5.4's. What
makes each step the same number:

- **Which pixels.** A sprite row is cut into blocks of four columns from its
  first; a triangle row into the blocks its Z and S, T, Q lanes already step
  in (x mod 4, section 3). A block needs two or more of the row's pixels;
  the others go through the scalar loop, as does every pixel with
  `EM_GS_SIMD=0`. Lanes outside the span compute on the nearest pixel's
  addresses (no word outside the primitive's pixels is read) and write
  nothing.
- **Memory order.** A block reads its Z words, then its frame words and
  texels, then writes frame and Z; the scalar loop does that pixel by pixel.
  The orders differ only if one pixel's write were another pixel's read. The
  texels come from the decoded copy (4b: no span samples memory it draws),
  and a primitive whose frame and Z pages overlap keeps the scalar loop.
- **Z.** The lanes hold the binary64 values the scalar loop holds (the same
  adds in the same order); the clamp to 0..max is done on the doubles before
  the conversion, where truncation is the floor, so the integer is the
  scalar's. Z24 compares and writes the low 24 bits and keeps the word's
  top byte.
- **Colour and fog lanes.** Sums of 32-bit integers in unsigned lanes (the
  scalar's wraparound), then the same clamp to 0..0x7FFF.
- **S, T, Q.** The binary32 products and the one division per pixel are
  lane-wise IEEE operations with the scalar's rounding (no fused multiply:
  -ffp-contract=off covers vector code too). The scale by 2^k is exact or
  overflows to the value the clamp at 2^40 takes anyway; the floor is the
  truncation less one where the truncated value is above the quotient. When
  every lane is inside 2^30 the 64-bit steps run in 32-bit lanes (the same
  numbers); otherwise in 64-bit ones.
- **Wrap and clamp.** REPEAT is the mask; CLAMP and the region modes apply
  the scalar's two tests in its order (below the low bound first), which
  matters for a crossed region.
- **Bilinear.** 5.4's rewrite, (a (16 - f) + b f) >> 4 in 16-bit lanes,
  twice.
- **Texture function, fog, blend.** The scalar's products are of the form
  (x y) >> n with x within 16 signed bits. The native form computes them as
  the high half of a doubled 16 x 16 multiply, floor(2 a b / 2^16), with the
  operands pre-shifted so 2 a b / 2^16 is x y / 2^n exactly and no doubling
  saturates (the only saturating input, -32768 x -32768, cannot occur: one
  operand is a colour or weight of at most 15 bits). The generic form widens
  to 32-bit lanes and shifts. Both are checked against each other
  (`make test-gs-simd` runs each build).
- **Alpha test, PABE, FBA, FBMSK, colour clamp.** Lane masks select between
  the same values the scalar's branches choose.

`EM_GS_SPEC_CHECK=1` checks a primitive's blocks against the generic path as
it checks the loops; `EM_GS_SIMD=0` is the scalar form. Evidence: P25
(tests/gs_simd_test.c: a random sweep drawn by the scalar loops, the blocks
and the checked blocks at 1, 3 and 8 bands, all of local memory and the
counters equal, in the native and the generic build; its negative controls;
dumped frames replayed in each form against the live memory; the live
check; the picture hashes of the demo and the route to a01_00).

### 5.6 The loops' triangle setup (how the loops start a triangle; no rule of its own)

Since 2026-12-12 (docs/PERFORMANCE.md P40) a specialized triangle
(`sp_tri`) reaches the same numbers as `draw_triangle` with less work. Each
shortcut and why it gives the same value:

- **One sort, one setup.** The edges (3.1) and the binary32 setup (4.5)
  sort the vertices by the same stable rule, and the colour, Z and S, T, Q
  attributes all run that setup over the same window coordinates: the loop
  sorts once and runs the setup once.
- **No pixel, no setup.** The rows are searched for the first one of this
  band whose span holds a pixel inside the scissor; a triangle with none
  returns before any attribute is set up. It would have drawn and counted
  nothing.
- **Only the attributes the pixels read.** The colours without IIP and the
  fog weight without FGE are not set up (the pixel stage takes the flat
  colour, and no fog).
- **An attribute equal at the three vertices is a constant.** Its exact
  plane is zero, so the block step and the lane offsets (3.2) are 0. Its
  binary32 differences are +0 and the setup's factors are finite, so both
  gradients are zeros of either sign and every row start is the vertex value
  v plus zeros: v, and floor(128 v) = 128 v. The loop takes 128 v without the
  sums.
- **The grid (4.5) without the library.** For a positive finite Q (a
  binary32 value held in binary64, so a normal binary64 number) the
  exponent E is the biased exponent field less 1023. S, T and Q are scaled
  by 2^(14 - E) (Q: 2^(15 - E)), floored, and scaled back; a finite
  binary64 value times a power of two is exact while the result stays
  normal, which it does for binary32 inputs and |n| <= 164, so the products
  equal `ldexp`'s results, the sign of zero included. A non-finite S or T
  takes the library calls.
- **The affine rule alone.** When the affine rule (4.5) takes the triangle,
  the rows read only its two texel attributes; the S, T, Q attributes are
  not set up.
- **The row starts in lanes.** The Z row's four sums (3.3) and the S, T, Q
  rows' four or eight lane values (4.5) are computed a lane each by the same
  binary64 sum and the same binary32 product and sum (-ffp-contract=off, no
  fused form), then stored where the blocks load them. `draw_triangle` keeps
  its scalar form, so `EM_GS_SPEC_CHECK=1` compares the two.

Evidence: P40 (the sweep of tests/gs_simd_test.c with shared attributes,
triangles of a row or two and none, and the eight-lane rows; 16 planted
mistakes; the dumped frames; the live check; the picture hashes).

## 6. Strict mode and refusals

`EmGs.strict = 1` refuses every primitive that needs a feature no capture
has settled:
- AA1, PRIM FIX, PRMODECONT.AC 0 (attributes from PRMODE) (context 2 is
  allowed since 2026-11-18: the letterbox and fade sprites draw through
  it, section 9 "Slot 1");
- MXL > 0, MMAG ≠ MMIN, mipmap MMIN;
- T8H / T4HL / T4HH;
- CT24 / CT16 textures, CT16 CLUTs;
- textured lines;
- SCANMSK, CT16S / CT24 frames, Z16S;
- DATE on a 16-bit frame, ZTE 0;
- LOCAL -> LOCAL and LOCAL -> HOST transfers.

From 2026-10-10 to 2026-10-20 strict mode also refused a UV sprite whose
drawn texel coordinates depended on what section 3.4 then left open (the
row rule's start corner, start row and fused start; both axes' start sum
order; `sprite_uv_settled`). The fork's probes p14_rows and
p15_rows_holdout settled all of them (3.4), and the check is gone.

In every mode, a primitive is also refused when the model has no memory for
its address tables (section 2.0, `EM_GS_REFUSE_MEMORY`, since 2026-10-12);
the GS world checks that bit in every worker, since one worker can meet it
alone.

A refused primitive draws nothing. It is counted (`refused_prims`),
`refusals` gets a reason bit and `reason` names the first refusal.

**Span faults.** When spans joined by unmeasured boundaries (3.7) would
change a grid decision if merged, `span_faults` counts it in any mode, and
strict mode also sets `EM_GS_REFUSE_UNMEASURED` ("a span boundary the grid
decision depends on"). Those pixels are already drawn under the model's
rule; the fault says they are not established.

The Original profile runs strict and faults the scene on any refusal or
span fault, as the port's fail-stop rule requires.

## 7. Verification

**`tools/test_gs_raster_reference.py`** (port; `python3`; about 1.4 s,
`EM_TEST_FULL=1` adds the repeat capture, about 1.9 s):
- **A.** For every test of the 30 batches, `packet.bin` goes through the C
  model **in strict mode** from zeroed memory; the span is flushed at the
  end. Every colour and Z buffer is compared through the measured maps. A
  refusal or a span fault in any capture packet fails the test. Since
  2026-10-12 part A also compares the drawing path's CT32 and Z32 address
  tables (section 2.0) with the measured maps over eight buffers (1.7
  million addresses: the measured page, the 512- and 640-wide fields, the
  2048-pixel width and the top page of local memory).
- **B.** Every uploaded rectangle and the fence page are compared.
- **C.** (EM_TEST_FULL=1) the repeat capture of the first suite.
- **D.** The binding helper (section 9) replays 300 random primitives with
  their environment from `EmGfxGsPrim` / `EmGfxGsEnv` records. Memory must
  be byte-identical to the same writes sent as an A+D packet, and
  `em_gs_read_frame_rgba` must equal the measured decode.
- **E.** Strict mode itself: eighteen synthetic packets. AA1, MXL > 0,
  PRMODECONT.AC 0, a textured line, LOCAL -> LOCAL, LOCAL -> HOST and a
  constant-Z / varying-Z split at an unmeasured boundary (a TEX0 TW change)
  must each be refused in strict mode with that reason and draw in the
  default mode. Eleven controls must draw with no refusal in both modes:
  the same split with one Z, the split at a measured boundary (TFX), a
  dithered point, 001DDE10's blend sprite (the measured row rule), the
  status background's wide layer and the column probe's in_bil row 39 (the
  measured column rule; the old rule's open class), the latter also under
  XYOFFSET X 1 and 4 pixels off a multiple of 4 (the lane groups follow
  window x), and since 2026-10-20 (evening) the three UV sprites strict
  mode refused before the row probes (rows starting above the scissor,
  rows given bottom to top, a column start whose sum order changes column
  107: 3.4).
- **G.** The half-pixel scissor edge (section 3.8, since 2026-10-10): the
  fork's probe-9 capture (`fork_refs/pixels/b16/gscap9`, 45 tests, read in
  both `EM_REFERENCE` modes because it is the rule's reference) must be
  bit-exact, and where 2.6.3's capture of the same packets exists the model
  must differ from it in exactly the fork's 24 tests. Its two packets also
  go through part F's bands.
- **H.** STQ sprites and Q-equal STQ triangles (4.4, 4.5; lane GS-MODEL
  round 2): the fork's probe-16 capture (`gscap16`): the 32 sprite tests
  (240 sprites) bit-exact, the 21 triangle tests at their pinned counts (`STQ16_OPEN`:
  since round 5 one word, tq4_1).
- **I.** STQ triangles with designed S planes (8.2; round 3): probes 18 and
  19 (`gscap18`, `gscap19`), 143 tests; since round 5 all bit-exact
  (`STQ18_OPEN` empty).
- **J.** STQ triangles with Q varying and the setup's vertex order (4.5;
  round 5): probes 20 and 21 (`gscap20`, `gscap21`), 223 tests, all
  bit-exact; probe 22 (round 6), the affine rule's U to a unit.
- **K.** Coverage of the short edge below the middle vertex (3.1; round 6):
  probe 23 (`gscap23`), 400 tests, all bit-exact.
- **L.** Triangle Z and line attributes (3.3, 3.6; round 7): probe 24
  (decomp `build/gs_model7_capture/probe_z.py`, captured with the fork's
  software renderer after both rules were settled from the suite; kept in
  `fork_refs/pixels/b16/gscap24`). Its 1,090 tests were chosen offline
  where the C model with one of the rules' alternatives (mutants of
  `z_setup`, `z_start`, `z_pix` and the line accumulator) draws a
  different buffer, plus controls: `p24_zsliv`
  (120 slivers 0.06 .. 3 px wide crossing the buffer, far vertices up to
  2,900 px away), `p24_zfar` (100, one vertex 300 .. 2,900 px away),
  `p24_zgen` (100 general, Z32 / Z24 / Z16), `p24_zint` / `p24_zintf` (300
  triangles at pixel-centre vertices whose Z32 plane has small rational
  gradients over 2.6e9 .. 3.6e9, so the computed Z sits within rounding of
  an integer and the floor reads the order of the sums), `p24_line` (150
  Gouraud lines with Z32 Z), `p24_fog` (120 fogged lines, both IIP) and
  `p24_lstart` (200 tests of 8 short lines; 10,200 candidates in all, 21
  mutants). Colour is bit-exact in all;
  Z in all but the pinned open item `Z24_OPEN` (8.1: 3,168 words in 193
  tests, each batch's count and a digest of its per-test counts).
- The open items are recorded with their exact counts (`OPEN`, 203 tests
  in 2026-09; 118 since round 5; empty since round 7), so any change of a
  count fails.

Re-run on 2026-12-07 (lane GS-MODEL round 7): 906 of 906 bit-exact (1,158
of 1,158 in full mode), `OPEN` empty; H, I, J, K exact; L at its pins.
Mutation check of round 7's rules (a scratch copy, each change alone;
values off in the suite / more Z words in probe 24, against its pinned
3,168): the lane offsets exact 3,183 / 20,034, or rounded once 166 /
3,120; the block step in binary32 11,598 / 39,131; the vertex Z
differences in binary32 24,136 / 45,376; the gradient in binary32 47,481 /
75,033; the base vertex always the top 12,897 / 46,921; the base Z in
binary32 11,614 / 213,354; the exact determinant 0 / 18,233; the step as a
product kb * 4 dZ/dx 0 / 4,944 (the lane after it, the rule before, 0 /
5,101); the lane after the block steps 0 / 76; the x term first 0 / 87;
the equal-binary32 rule off 0 / 35,377, or for any equal pair 31,551 /
110,293; the lines' Z gradient in binary32 15 / 10,020, its reciprocal 0 /
10, the product from v0 5 / 62; the lines' colour (tests off in probe 24)
start in one rounding 0 / 40, reciprocal gradient 0 / 55, product from v0
10 / 166, binary64 11 / 164. All 21 are killed, 9 of them only by probe
24.

Result on 2026-09-27 (fix round):
- 703 of 906 tests bit-exact. The other 203 are all recorded as open, with
  1,874 colour and 16,569 Z values off.
- All uploads and all fences equal. No refusal and no span fault in any
  capture packet in strict mode. D passes; E: 10 of 10. 0 failures.
- `EM_TEST_FULL=1`: 931 of 1,158 bit-exact, 0 failures.

Re-run on 2026-10-10 with the row rule of section 3.4: the same 703 of
906 (931 of 1,158 in full mode), every count of `OPEN` unchanged; E: 14 of
14. With the UV check switched off (a scratch copy) the three UV cases fail.
Part G added on 2026-10-10: 45 of 45 bit-exact on the fork, 24 of 45 equal
to the fork's differences from 2.6.3; F 32 packets (39 in full mode), none
differs from one EmGs.

Re-run on 2026-12-07 (lane GS-MODEL round 5, the binary32 setup of 4.5):
788 of 906 bit-exact (1,019 of 1,158 in full mode), 52 colour and 16,569 Z
values off; H 1 word, I 0, J 223 of 223 exact.

**`tools/test_dof_pass_reference.py`** (`make test-dof-pass-reference`,
2026-10-10; quick about 0.5 s with the library built, 5 s with a rebuild;
`EM_TEST_FULL=1` about 1.5 s): 001DDE10's depth-of-field pass against the
original's local memory on both sides of it. The decomp's fork capture
(`build/dof_capture`, its `manifest.json`: 5 frames of the opening cutscene,
2 of AREA11 play and a repeat of one, the DMA cut at the pass's two
boundaries) holds the memory before and after the pass, the registers at
its start (the last value of each that frame's stream wrote), the pass's
GIF bytes (from the EE chain and from the GS dump) and the EE RAM after
001DDE10 ran. The C side is `tests/dof_pass_reference_bridge.c`.
- **A.** The captured GIF bytes through the model (strict) from the memory
  and registers before the pass: the field (512 x 224), the copy buffer
  (256 x 256 at 0x258000), the Z buffer (untouched: equal before and
  after) and every other word must equal the memory after it; again through
  3 (full: also 8) row-band EmGs in lockstep. Reported per blend: its Z,
  alpha and the field pixels its Z test passes, and the field's pixels by
  how many blends reach them.
- **B.** The port's packets: `em_render_context_001DDE10` over the captured
  EE image with the live binding's workers, from the state before it ran
  (the channel-3 cursor back at the pass's CALL target; a cutscene frame
  snaps its pairs from the captured point; every eased value is put back
  as it was before the run's one step of it, found by inverting that step
  with the EE float model and checked by running the translation: the four
  depths of each play frame and D_00275690 in the first wide shot had
  moved, the others had converged). Every EE and scratchpad byte the run leaves must equal the
  capture's, its 001CB760 must be the slot block's CALL, and the DMA walk
  of what it built must give the captured 4,544 GIF bytes.
- **C.** The Original profile's path over the port-built image:
  `em_chain_page`'s pass mode (8 sprites, 32 DIRECT packets, marks 1, 3, 5,
  7, 8), then `em_gs_world_page_pass` and the kick (bank A's block as the
  head) with 1 and 3 workers (full: 1, 2, 3, 8), from the memory before the
  pass restored with the drawn buffers as drawn (`em_gs_world_memory_restore`),
  and with 3 (full: also 8) workers with every block counted as an upload:
  every word must equal the memory after the pass.
- **D.** (full) the repeat run equal to its first run.

Result on 2026-10-10: every capture bit-exact in A, B and C (field,
copy, Z and the rest of local memory). Mutants, each killed: the row rule
reverted to the floor of the exact value (A and C), the environment-again
mark of the field removed from the recorder (C, 3 workers), one packet
constant of 001DDE10 (B and C), the marks shifted by one primitive (C).
The first version of C restored the memory as one upload (all blocks
resident) and drew wrong bytes with 3 to 8 workers, varying from run to
run: the recorder left uploaded blocks out of its ordering, so the copy
read field rows a band was still blending. The ordering now covers drawn
blocks whatever their residency (section 9); with the old rule
`make test-gs-world`'s new every-block-uploaded frames report the data
race under the thread sanitizer.

**`tools/test_status_field_reference.py`** (`make
test-status-field-reference`, since 2026-10-20; about 4 s quick and 3 s
more for the full set with the captures in the file cache, about a minute
from a cold cache; docs/STATUS_FIELD.md):
- **A.** The status pages: the decomp's fork captures
  (`build/status_field_capture/<beat>/f<T>`: route beat 01's BATTERY page
  with the take notice at beat frames 230, 300 and 400, beat 03's panel
  BATTERY page at 440 and 500, and four ITEM root frames from the fork
  state slot12_status_root, two of them with the port's D_002655A0 written
  at the loop top before them: STATUS_FIELD.md 3e; and seven of the ITEM
  children EQUIPMENT and EVENT from the same state, four with the port's
  D_002655A0 written and one the frame Circle leaves EQUIPMENT on:
  STATUS_FIELD.md 3f; and fourteen of the hub's DATABASE page from the
  fork state slot14_status_hub, its list, a record, the next category,
  the scroll, a blank entry's state 3 and the Circle frame, eight of them
  with the port's D_002655A0 written: STATUS_FIELD.md 3g; and fourteen of
  the hub's SPR4 page from the same state, the selector at rest and with
  the stick moving, a part module's load, LOWER U.R.S., SELECTOR SWITCH,
  its prompt and Yes, twelve of them with the port's D_002655A0 written:
  STATUS_FIELD.md 3h). List T is
  walked from its start
  D_0028F700 + (slot << 14) in the EE image taken at step V of iteration
  T + 1 (DMA CNT / NEXT / REF / REFS / CALL / RET / END, VIF NOP and
  FLUSH* skipped, DIRECT kept, any other VIF code refused); the GS state it
  starts with is the last value of every state register list T - 1 wrote.
  Through the model from the memory before list T (a second fork run with
  its first tag made END): every word of the 4 MiB must equal the memory
  after it, and the drawn field must equal the field the display showed at
  loop top T + 2, in both modes: strict mode (the Original profile's) must
  refuse nothing (since the column rule was settled, 2026-10-20).
- **B.** The four column probes (`build/status_field_capture/probe_cols/
  p10_cols`, `probe_open/p11_open`, `p12_open` and the held-out
  `p13_holdout`; 3.4): every pixel of every test equal and nothing refused,
  in both modes.
Quick: frame 01 f300, one ITEM root frame, one EQUIPMENT frame,
DATABASE's scroll frame, SPR4's selector and the probes; EM_TEST_FULL=1:
all forty-four frames.
Result (2026-10-20): every frame bit-exact in both modes (each BATTERY list
changes 73,624 to 80,514 words of local memory: the field and the glyph and
CLUT uploads it rewrites; each ITEM root list, 1,553 primitives with 1,024
Gouraud triangles, 87,473 to 110,639; each EQUIPMENT / EVENT list, 525 or
549 primitives, 76,488 to 105,443; the Circle frame's, the clear alone,
113,029; each DATABASE list, 530 to 548 primitives, 77,228 to 107,786,
its Circle frame's 114,688; each SPR4 list, 539 to 1,585 primitives,
82,787 to 110,173, its part module's load frame's 0: 2026-10-21),
nothing refused; every probe
pixel
equal. Before the
column rule was settled strict mode refused 12 sprites on the beat 01
frames and on 03 f440 and 9 on 03 f500 (88,944 field pixels left undrawn
there). Mutants of the rule, each killed (A, B): the start from the first
vertex as given, no half-texel shift, the start's sum as (uL + p d) - h,
the start in double precision, an exact-integer four-column step, exact-
integer lane offsets, lanes as k G / 4, lane groups one column off, the
start floored instead of truncated; earlier (the rule before): the floor
of the exact value (A: 7, 222, 709, 54 and 0 words off).

**Mutation check** (decomp `build/b16/gscap8/model/mut2.py`, run on a
scratch copy of the model): 28 single-change mutants, all killed by the
test.
They include the review's survivors: points not dithered
(`dither_points`: 2,164 / 2,166 values off in p8_misc), no span end at a
class change (`span_no_class`: 8 tests), no span end at a CLUT change
(`clut_no_change_flush`: 6 tests), CLD 4 / 5 ignoring the CBP compare
(256 values each), the PACKED Q set to 0 or kept across tags (1,024 values
in each `pk_q_*`), and strict mode switched off (the E cases). Also:
sprite Z counted, point Z ignored, CLUT fields ending the span, a TCC
change unmeasured, MIPTBP1 / TEXCLUT ending it, TEXA / FBA / ZBUF not
ending it, DIMX / PABE always ending it, transfers never ending it, the
double-precision quotient, the span-fault check off, AC 0 and LOCAL ->
HOST allowed, and PACKED XYZ3 read in the register layout.

Also run:
- ASan / UBSan (`-fsanitize=address,undefined`, no recovery) over the 30
  capture packets, each in the default mode, in strict mode and with bits
  flipped in 2 % of its bytes: no report. (The first version found an
  out-of-range float conversion for absurd STQ values, since clamped,
  4.5.)
- `cc -std=c11 -Wall -Wextra -Wpedantic -Werror`: clean.

The capture sets are regenerated with the decomp tools (decomp
`docs/GS_CONFORMANCE.md` sections 3, 8 and 9). Their inputs are designed
primitives only, nothing disc-derived.

**The in-game replay: `tools/gs_replay_residue.py`** (`make
test-gs-replay-residue`, about 1 s; `EM_TEST_FULL=1` every pinned dump,
about 4 s; since 2026-12-07, lane GS-MODEL round 4). Every lane measures the
model's in-game residue with this one harness (rounds 1-3 rebuilt it in
scratch each time and twice got different counts). For each kept GS dump of
the original (decomp `build/gspics/{orig,gsdump}/<take>/r<R>/`, made by
`capture_gs_original.py --gs-dump` under the fork's software renderer):
- the dump's field-0 GIF transfers (every transfer before its first vsync,
  every path, in order) go through the model as ONE `em_gs_gif` call and ONE
  `em_gs_flush`, from stop 1's GS memory (`s1.vram`) and the reset
  registers. A flush per transfer ends a span at each transfer boundary,
  which the original's stream does not (3.7): g40_costume_close row 2700
  gives 532 pixels that way against 14. Starting the registers from the
  dump's GS state instead changes no count (round 3).
- the drawn field (the buffer the CRTC shows at stop 3, DISPFB2's FBP and
  FBW: FBP 0 in most scenes, 0x38 in AREA04's a04c; since round 6, before
  it FBP 0 always; 512 x 224, CT32) is compared with the fork's finished
  buffer at stop 3 (`s3.vram`): pixels whose R, G or B differ, and the
  largest difference.
- a stop whose json says `renderer` 17 (hardware) is refused: only software
  stops (13) are the pixel reference (FINISH_LINE.md section 54).
- `-v` lists each off pixel with the last four primitives that changed its
  word (a second replay with `EmGs.draw_hook` watching those words: the
  primitive's number among the field's draws, PRIM's attribute bits and type,
  vertices in window pixels, TEX0, ALPHA, TEST). The summary names, per
  pixel, the last writer that is not a field-wide overlay (a primitive
  covering half the field blends every pixel and carries an earlier
  writer's difference).
- The counts are pinned (`PINS` in the tool); a model change that moves them
  fails the target until the pins and this document state the new numbers.
  The dumps are local captures: missing ones are skipped, nothing
  disc-derived is committed.
- The pins since round 6 (2026-12-07; round 5's in brackets): g42_l10 row
  1500 0 (2), g42_l10b 1498 0 (3, max 55), g61_water 40 / 200 / 400 0 / 0 /
  10, max 5 (1 / 0 / 15), g40_costume_close 2700 / 3400 0 / 0 (2 /
  3), g73 2700 / 3500 0 / 0 (0 / 2), the haze frames +6480 / +6500 0 / 0,
  and FIN-SWEEP round 9's four dumps (FINISH_LINE.md section 58: g16 rows
  6148 and 6150, g15 row 3238, h_a04c_gs row 2250 at FBP 0x38) 0 each (4
  max 27, 12, 15 and 4 with round 4's model; round 5's STQ setup had
  already taken them to 0): 10 pixels in 15 dumps, all g61_water 400's Z
  start (8.1; round 5: 28 in 11; round 4: 178). Quick mode runs g42_l10b
  1498, g61_water 400 and h_a04c_gs 2250. What is left is 8.2's round-6
  list.
- Since round 7 (2026-12-07) the tool also compares each dump's Z buffer
  (ZBUF_1 of the field's last draw state) with `s3.vram`: the Z words that
  differ are pinned beside the pixels (`PINS`: folder, row, pixels, max,
  Z). The pins since round 7: every dump 0 pixels, max 0 and 0 Z words
  (g61_water 400's 10 pixels and the 3,191 Z words of the rule before
  closed by 3.3; 8.1).

## 8. Open items (exact counts, 2026-09-27)

### 8.1 Z (closed in the suite and in game 2026-12-07; open: probe 24's one-ulp residue, 3,168 Z words)

**Closed** (lane GS-MODEL round 7): the 16,568 Z values of 100 suite tests
and g61_water row 400's 10 pixels. Z takes the STQ setup's binary32
factors with binary64 after them (3.3); the old top-vertex / f32(1/A)
start is gone. The round-6 record of the sliver that cost g61_water 400
its pixels ((263.1, 5.6), (263.9, 5.3) and a far vertex at (2296, -1914);
the reference's 17,734 at (264, 5) against the model's 17,706.9) is
exactly what the binary32 factors give: the setup's determinant and
factors round at the far vertex's distance, and the reference's Z follows
them. The in-game replay (`gs_replay_residue.py`, section 7) now also
compares each dump's Z buffer: 0 Z words off in all 15 dumps (3,191 with
the rule before: g42_l10 1500 43, g42_l10b 1498 44, g61_water 40 / 200 /
400 122 / 49 / 52, g40_costume_close 2700 / 3400 331 / 1,727, g73 2700 /
3500 27 / 16, the haze frames 28 / 26, g16 6148 / 6150 92 / 489, g15 3238
38, h_a04c_gs 2250 107). Earlier records of this item (the p4_z / p6_z
counts, the leads tried) are in git history.

**Open: probe 24's designed planes and lines** (3,168 Z words in 193 of
its 1,090 tests, pinned in `Z24_OPEN`): `p24_zint` 1,747 in 79 tests,
`p24_zintf` 1,369 in 62, `p24_line` 6 in 6, `p24_lstart` 46 in 46. Every
one is the reference one LSB higher where the model's binary64 value lies
an ulp or a few below an integer. The designed planes put Z32 values of
2.6e9 .. 3.6e9 (binary64 ulp 2^-21) within rounding of an integer at every
r-th pixel; the lines step Z32 values up to 4e9. Measured:
- at the row's first pixel (11,544 rows of the triangle sets), the
  reference is one higher in 185 rows, every one a row whose model start
  is exactly one ulp below an integer; of the rows one ulp below, 185 go up
  and 329 do not; none two ulps below goes up, and none goes down. In one
  triangle the up rows alternate with the row's parity;
- no form tried moves those 185 rows: the start's sum orders and fused
  multiply-adds (11 forms, three gradient forms), base vertices (top,
  middle, bottom, vertex 0), the start evaluated exactly with the binary64
  gradients or the exact ones (919), the start stepped by dZ/dy per row,
  per band of 2 .. 16 rows or per stride of 2 .. 16 rows (186 .. 742), and
  a fixed bias of 1 or 2 ulps (329, 541);
- in the row, adding the block step to the lanes once per block (3.3)
  took the designed planes from 8,152 to 3,116; the rest follows the
  starts;
- lines: one Z word in each of 52 tests; the product from v0 at every
  pixel halves the short lines' count (23) and breaks the long ones (114
  in all), so the reference's line Z is neither form exactly.
The game draws Z24 (binary64 ulp 2^-29 or finer at those values), where no
dump shows it. Next: a capture whose planes put the start at one ulp below
an integer in many rows of known parity and base (to see whether the
reference's row start comes from the row before), and lines whose first
pixel and step are read separately.

### 8.2 Perspective STQ residue (since round 6: 0 colour values in the designed sets, 0 in-game pixels; round 5 left 8 + 2 and 28 in-game pixels, round 4 653, p5_q 91 and 178)

Before 2026-12-07: p5 1,734; p3_stq 5; GSCAP texture 9; p7 1-2 per
perspective test, read as a relative noise of about 2^-19 with no
structure by lane, block or row parity. **Most of it was the row stepping
of 4.5** (lane GS-MODEL): the binary32 block sums. Left with that rule: p5_s
93, p5_q 91 (sq_gen 70), GSCAP texture persp_0..3 4 / 3 / 2 / 1 and
level_class 1, p3_stq 3, p7 28 (1 or 2 per perspective test, fewer than
before), p8_class 3 (c1_tri_sprite, c1_rev_sprite_tri, c1_tri_point: 0
before). 18 tests are worse by 1..35 values (s_gen_2 12 -> 47, the
largest; GSCAP persp_1 1 -> 3), 77 better.

What is known about the rest (the scratch harness's per-row fits):
- With the stepping in place the needed per-row offsets are 1..6 binary32
  ulps of S at the row start, of either sign, and change from row to row
  without a trend: the row start V0 is not the exact plane rounded once.
  A binary32 plane from vertex 0 and a binary32 edge walk were tried
  (above) and do not fit better. The start is the open part.
- s_gen_2's rows cross S = 0.5; past it the drift differs from the 8-pixel
  sum's by about -0.4 ulp per 8 pixels, so the block width or the step's
  rounding may depend on more than Q being equal.
- Which pixels: isolated, at values within a few ulps of a 1/16-texel
  boundary, as before.

Round 2 (2026-12-07): the B = 8 condition is settled (Q equal, 4.5); probe
16's Q-equal triangles add 928 values of the same row-start residue
(`p16_tri_q`, pinned in test_gs_raster_reference part H). The in-game share
(the original's GS stream through the model against the fork's finished
buffer): g42 rows 1500 / 1498 26 and 15 pixels (the 15 include the one
nearest texel 57 off at 223,75), g61_water 3 / 2 / 23, g40_costume_close
row 3400's 53 under STQ triangles (PRIM 0x03B); every one last written by a
perspective STQ primitive.

Next capture: rows designed so the start's ulp position is known (S planes
whose row start lands within one ulp of a 1/16 boundary at varied x
offsets from each vertex), read through the p5 address texture; with the
row start known, s_gen_2's drift past S = 0.5.

Round 3 (2026-12-07, lane GS-MODEL-3; FINISH_LINE.md section 54). Designed
captures read the row's S to about an ulp (decomp build/gs_model3_capture,
kept in build/fork_refs/pixels/b16/gscap17..19; test_gs_raster_reference
part I):
- **The start is exact where the products are.** Probe 18: S planes
  S = a + b x + c y with b = m 2^-14 + s 2^-27 and c = n 2^-14 + r ulp
  (|r| < 1/2), every pixel on the 1/16-texel grid but for a residue that
  grows 1/8 ulp a pixel, so each row's reading flips once where the
  reference's S crosses the grid. With vertex Z distinct (no vertex grid),
  Q = 1, three geometry classes, three vertex orders and scissor-clipped
  starts: all 49 tests bit-exact with the current rule (row start = the
  plane rounded once). Q = 2 (S in [1, 2)): 16 of 17; the 17th (rl1_o0,
  60 words) is off only in rows below the middle vertex, where the left
  edge changes.
- **The stepping is open too, not only the start.** Probe 19 (the same
  with a full-mantissa dS/dx, residue 0.04..0.16 ulp a pixel): 69 of 75
  exact; rl6 (dS/dx = -2 2^-14 + 0.05 ulp) is off 4,956 words, from
  x 141 of every row on: the block step 8 dS/dx is -16 2^-14 + 0.4 ulp, the
  binary32 block sum drops the 0.4 every block, and the reference does not
  (it reads S at or above the exact plane there). In the conformance tests
  the needed correction of tq0_0 is equally well a start offset (a
  sawtooth of 0..27 ulps by row) or a per-row drift: the moire of a fast
  dS/dx cannot separate them; probe 19 can.
- **Ruled out on these data** (scratch numpy harness, every count over
  p16 + p5_s + p18 + p19): start from the top vertex, vertex 0 or the last
  vertex, in three sum orders, with exact, binary32-divided or binary32
  reciprocal gradients, origin offsets of 1024; a plane constant at the
  window origin; a left-edge walk (edge slope from the plane or the
  vertices); stepping from column 0, the bounding box or 8..64-aligned
  starts; directed rounding of the block sums (RZ, RU, RD); per-pixel or
  per-block multiplication instead of accumulation (p19 10,528 -> 1,356,
  but p16 928 -> 1,047 and p19_row2 159 -> 2,026); a uniform relative
  change of dS/dx. Closest so far: S accumulated in fixed point with 26
  fraction bits and the step truncated toward zero (p19 10,528 -> 790,
  p16 928 -> 783, but p5_s 93 -> 173, p19_row2 159 -> 212): a lead, not
  the rule.
- Next: probe 19's design with dS/dx residues of both signs around 0.5 ulp
  a block and S in several binades (the drift's rounding as a function of
  the step's fraction and of S's exponent), then the start below the middle
  vertex (probe 18's rl1_o0 geometry at Q 1, 2 and 4).

Round 4 (2026-12-07, lane GS-MODEL-4; FINISH_LINE.md section 57). **The
Q-equal triangles are not stepped in binary32: they take the affine rule
(4.5), U and V in 16.16 fixed point in groups of four**, as the UV
sprites' columns. The fixed-point "lead" of round 3 was this rule in the
wrong variable (S, not U = f32(S / Q) * 2^TW) with the wrong group (8, not
4). Probe 19's designed step fractions were not needed: the existing p16,
p18 and p19 rows already pin each row's start once the steps are known.
Left of 8.2 after it:
- **Q-equal (the affine rule's start):** 653 colour words in the designed
  sets (p16_tri_q 55, p19_row 238, p19_row2 72, p18_row2 31, p5_s 257 of
  which s_gen_1 226). The start is f32(U(xd, y)) in 1,640 of the 1,746 rows
  the readings pin; in the other 106 the reference took the next binary32
  value, by an error of up to 1.6 units of 2^-16 texel before the rounding
  (p19 ra0 row 15). Ruled out with the pinned rows: the plane from vertex
  0, 1, 2, the top or the left vertex in three sum orders with binary32
  products, with exact, binary32-divided or reciprocal gradients and with
  the gradient up to 6 ulps either way (p19 ra0, rl6, rsc0: no combination
  fits all rows of one test); a plane constant at the window or the
  primitive origin; a left-edge walk, multiplied or accumulated per row,
  per triangle half or not; the start at the group's aligned column. In
  rsc0 (xd fixed at the scissor's column 37) the needed error steps from
  about +0.6 to -0.6 units between rows 3 and 6, where the triangle's
  middle vertex lies (y 5.125): the start depends on the half, as rl1_o0's
  rows below the middle vertex did. s_gen_1's group step needs -88,852
  where trunc(4 f32(dU/dx) 2^16) gives -88,851 (the exact quotient is
  -88,851.98): a gradient set up with an error of about 2 binary32 ulps
  (an approximate reciprocal would do it; the fork runs on ARM, whose
  estimate instructions are documented). Next: per-half setups and an
  approximate reciprocal for the gradient, scored on the same pinned rows
  (the scratch harness's method: the readings bound W0 per row, so a start
  hypothesis is checked in milliseconds).
- **Q varying (the binary32 S, T, Q stepping, B 4):** unchanged, p5_q
  sq_gen 70 and the GSCAP / p7 perspective tests; it is every in-game pixel
  left (the game's perspective triangles rarely have equal Q). Not studied
  this round; the method above (pin per-row unknowns once the steps are
  known) applies once a probe reads S at Q varying.
- **The haze frames' residue traced** (tools/gs_replay_residue.py -v):
  +6480's 8 and +6500's 14 pixels are, under the field-wide blend sprites
  (PRIM 0x156 over TBP 0x2580), the ring's refraction triangles (PRIM 0x05C:
  STQ, blended, texture the copy buffer at TBP 0x2580) at x 275..283, rows
  0..3, over scene STQ triangles (0x03C, 0x07D); the rest are scene STQ
  triangles (0x03C, fogged; 0x01C) at isolated points. All 8.2.

Round 5 (2026-12-07, lane GS-MODEL-5; FINISH_LINE.md section 60). **The
"noise" was the reference's binary32 setup** (4.5: gradient factors
divided by a binary32 determinant, a per-half base vertex, a stable sort by
Y, the left vertex of a top-tied pair). Probe 20 read Q-varying rows to an
eighth of an ulp and probe 21 the vertex order; with the rule the designed
sets went 653 -> 1 word (p16, p18, p19) and 0 in the 223 new tests, p5_q 91
-> 0, s_gen_1 226 -> 0, and four in-game dumps (the two haze frames, g73 2700, g61_water 200) to 0.
Left:
- **Five Q-equal tests, 8 words** (p5_s s_s3_1 2, s_vhalf_1 3, s_v1000_1
  1, s_c2_1 1; p16 tq4_1 1): single pixels mid-row (x 136..439), one 1/16
  texel apart. p5_s's dS/dx is 2^-23
  a pixel, 2^-13 texel: 8 units of the 16.16 W a pixel, so one unit of W0
  or of the lane offsets moves the flip by an eighth of a pixel. Whether
  it is W0's truncation, a lane offset or the group step is not pinned:
  a flip probe in U (the affine rule's own variable, steps of a few units
  a pixel) would pin it.
- **p7_lvl ct32_3 and small_3**, one value each (level-class variants;
  unchanged since before round 4).
- **In game, 28 pixels** (tools/gs_replay_residue.py): g42_l10 1500 2 and
  1498 3 (max 55) and g61_water 40 1, last written by fogged STQ tristrips
  (PRIM 0x03C), the 55 under a thin one; g61_water 400 15 (max 5) under the
  refraction triangles that sample the copy buffer at TBP 0x2580, whose
  copy already differs in 12 words: section 8.8's copy / UV-sprite class,
  not the STQ rule; g40_costume_close 2700 2 and 3400 3 (copy fans PRIM
  0x05D, one 0x056 line strip); g73 3500 2 (max 171), the known coverage
  swap where two UV strips (0x154) meet. (Round 6 below: none of them was
  the STQ rule.)

Round 6 (2026-12-07, lane GS-MODEL-6; FINISH_LINE.md section 62). **The
in-game pixels were not STQ texels.** Each one read with `-v`, then a
scratch replay that moves one quantity of the last writer at that pixel
(its U16 / V16, its 8.7 colour or fog weight, or leaves the pixel out) and
looks for the change that makes the field exact:
- g42_l10 1500's two, g42_l10b 1498's (274, 106), g61_water 40's one and
  g61_water 400's (317, 112) cluster: the 8.7 colour start one unit off
  (an STQ triangle's texel coordinates were far from any 1/16 step). The
  binary32 colour and fog start of 3.2 makes them exact.
- g42_l10b 1498's (223, 75), the 55-level pixel: the triangle does not
  draw it in the reference (it lies exactly on the long edge, below the
  middle vertex), and (253, 75) on the same row follows from the row's
  start moving to 224: the binary32 edges of 3.1.
- g73 3500's two (max 171, PRIM 0x154): UV strips, the affine rule of 4.7.
- The five Q-equal tests' 8 words (p5_s `s_s3_1`, `s_vhalf_1`,
  `s_v1000_1`, `s_c2_1`, p16 `tq4_1`): the affine rule's half texel is
  taken off the base vertex's value before the row start's sums (4.5),
  confirmed by probe 22's 125 designed triangles (W0, the lane offsets
  and the group step each pinned to a unit).
- g61_water 400's other 10 (max 5): not the copy and not 8.8. The copy at
  TBP 0x2580 is made twice in the field (sprites 0x116, #10791 and
  #12726); the refraction triangles (0x01C, Q-equal STQ) sample #10791's
  copy, and the final copy's 12 differing words are #12726's copy of the
  differing field, a consequence. The cause is one field pixel before
  #10791, (264, 5): leaving the scene triangle #1906 out there makes the
  10 pixels exact. The reference's Z buffer has 17,734 there, the model's
  17,715: the reference draws the next sliver over it (#2242, PRIM 0x03B,
  vertices (263.1, 5.6), (263.9, 5.3) and a far vertex at (2296, -1914),
  Z 17,535 / 17,538 / 938,209) with a Z 27 higher than the model's 17,706
  (the next pixels: +27 at (265, 4), -31 at (268, 5)), so it passes GEQUAL
  where the model's fails. That is 8.1's Z start, not texture (round
  6's note: the setup of 4.5 applied to Z gave +75 then, and broke p4_z).
  Closed in round 7: Z from the binary32 setup factors with binary64
  after them (3.3) draws the sliver as the reference does, and the 10
  pixels and the dump's 52 Z words are exact.
- g40_costume_close 2700's last pixel (13, 195), max 4, under three
  additive STQ sprites (0x056): the sprites add the same in both; the
  pixel below them is a coverage pixel of a fogged STQ triangle whose
  short edge passes exactly through it (3.1: the short edge restarts at
  the middle vertex's Y as the long edge does; probe 23).
- Left in game: nothing (since round 7; g61_water 400's 10 were the Z
  above).

### 8.3 Colour starts at edge-exact rows (closed 2026-12-07)

Closed by lane GS-MODEL round 6: the binary32 colour start (3.2) and the
binary32 edges (3.1) make every value below exact. The record:

These were GSCAP `gouraud_strip` (4) and `gouraud_rand_3` (1), at rows
where the first pixel lies exactly on a non-dyadic left edge. The start is
one 1/128 lower than floor(128 * exact). The same edge excludes an on-edge
pixel (8.4). The exact 1/128 planes of p4_misc `col128_*` are exact, so it
is not a general float effect.

p8_gif `pk_junk_adc_ad_nop` has one Gouraud colour value off by one
(blue); it has not been analysed.

GSCAP `z_range16` (1 colour, 1 Z) is a CT16 clamp-edge case not
investigated further.

### 8.4 Coverage below the middle vertex (closed 2026-12-07)

Closed by lane GS-MODEL round 6: the long edge restarts from its binary32
value at the middle vertex's Y (3.1). The record:

In p4_misc `cov_nd_0` and `cov_nd_2`, two triangle pairs share a
non-dyadic edge. Below the middle vertex's row they are not watertight:
two pixels are covered twice and one by neither. GSCAP `gouraud_strip`
(3, 9) is a similar case. The 288 single triangles of p6_cov with the same
slopes are exact.

### 8.5 Gouraud lines (closed 2026-12-07)

The 9 colour values (p3_start `lines_x` 3 and `lines_y` 4, GSCAP
`gouraud_line` 2: values within 0.002 of an integer, off in both
directions) were the binary32 per-pixel accumulation of 3.6 (lane
GS-MODEL round 7); probe 24's 470 line tests confirm it (colour and F
exact). What lines leave is 52 Z words (8.1).

In game (2026-12-07, FINISH_LINE.md section 49): the status hubs' Gouraud
line strips (PRIM 0x04A) once counted as 8.5 / 8.3 pixels draw exactly: the
original's own stream through the model equals the fork's finished buffer
in every kept hub dump. The earlier 4-6 pixels were compared against the
buffer at loop top R + 2, which was still being drawn.

### 8.6 Untested features

These are refused in strict mode (section 6). Also not measured:
- the unmeasured span boundaries of 3.7 (strict mode faults where they
  could change a pixel);
- PACKED descriptors 7 and 9 (context 2) (2.1);
- the model's page-level test of a transfer's overlap with the span's
  memory near a page edge (3.7).

### 8.7 UV triangle texels (closed 2026-12-07)

Closed by lane GS-MODEL round 6: UV triangles take the affine rule (4.7).
The record:

UV (FST 1) triangles read a neighbouring 1/16 texel (bilinear) or texel
(nearest) at isolated pixels: p3_stq `uv_tri_bil` 9, GSCAP `tri_uv` 1,
p8_span `s0_rev_prim_fst` 8 and `s1_rev_prim_fst` 5 (all in the UV half),
p8_gif `pk_uv_xyzf2_fog` 1. The slow exact gradients of p4_misc
`uv_exact_*` are exact. Rounding the interpolated U, V to binary32 (from
the exact value, or from binary64 barycentric weights) changes none of
these counts. A lead not yet tried (2026-10-10): a UV sprite's row
coordinate is accumulated in binary32 one row at a time (3.4); the same
kind of accumulation along a triangle's edges or across its spans.

### 8.8 UV sprites: a whole-line field's blend

**The depth-of-field passes are exact in game (2026-12-07, lane GS-MODEL
round 2).** Section 49 of FINISH_LINE.md put g42's and g61's residue on the
UV sprite passes over the copy buffer (TBP 0x2580). Measured: it is not
theirs. Fork captures of the original cut right before 001DDE10's pass
(the slot-0xFFF CALL patched to END at 001D21E0 of the iteration that kicks
the dumped field, decomp build/dof_capture's "before" variant; one capture
per row, the lane's scratch script) give the original's buffer before the
pass. The model's stream up to the pass against it: g42 rows 1500 / 1498 28
and 15 pixels, exactly the residue of the finished field; the copy buffer
equal. The pass's packets through the model from the original's memory
before it: g42 0 and 0 pixels against the finished buffer (copy and blends
bit-exact), g40_costume_close row 2700 1 pixel. Every residue pixel's last
colour-changing writer before the pass is an STQ primitive (4.4, 8.2).

The row rule (3.4) is measured for corners in either order, starts above
the scissor or not, bilinear and nearest, both axes non-dyadic, and both
axes' start sum order (the fork's probes p10 .. p15, 2026-10-20: every
pixel of 2,880 designed sprites, two probes held out). Not captured: a
blend that passes its Z test in a whole-line field (OFY 1936.0;
open_wide_t0720 is one, but no blend reaches a pixel there). The rule
predicts it; a capture of such a frame (a cutscene frame of the other
field parity) would confirm it.

**AREA17's haze frames (round 3, 2026-12-07).** FINISH_LINE.md section 53
put 38,028 / 38,788 / 38,377 pixels of `fc_l15b_g47_haze_face` on the UV
sprite passes. Every stop of that capture was read under the hardware
renderer (s1..s3.json `renderer` 17), so its "finished buffer" is not the
pixel reference. The same job under the software renderer
(`fc_l15c_g47_haze_face_sw`, decomp build/gspics/orig, kept) leaves 8 and
16 pixels (max 1) at +6480 / +6500 (+6520's stream was not kept: the
fork's GS read timed out), as few as the other scenes' residue (their
last writers not traced yet; x 275..283 at rows 0..9 lie at the ring's
refraction strips, PRIM 0x05C, STQ). The tens of thousands were the
renderer, not a rule the model lacks. Captures whose stops say `renderer` 17 cannot be
compared pixel for pixel.

### 8.9 STQ coordinates of 2^15 and more (measured 2026-12-07, not modelled)

Probes 17 and 18 (`p17_mag`, `p18_mag`: constant S per column, Q 1, 2 and
0.75, TW 10, 8, 6, 4 and 2, REPEAT): the reading is
floor(f32(S / Q) * 2^(TW + 4)) only while that value is below 2^15. From
2^15 the reference's coordinate keeps fewer low bits (one bit lost at TW
10 in [2^15, 2^16), two in [2^16, 2^17), ...; the count depends on TW and
Q, not on the coordinate alone; at Q 0.75 some readings fit no
truncation), and from 2^19 (32,768 texels) every column reads texel 0,
fraction 0, at every TW: an integer overflow's signature. The model keeps
the exact floor (and clamps at 2^40). In game no STQ vertex reaches it in
the kept dumps (largest U16 2,815: g42, g40, g61, g73, the haze frames);
a texture repeated more than 2^11 / size times would. Not a strict-mode
refusal yet (it would fail-stop the Original profile on a value the game
may send); a rule needs a sweep of the coordinate's low bits by TW, Q and
magnitude.

## 9. Binding: how the Original profile renders through the model

Bound in chain step GSFRAME (2026-10-03, audit 1b item 2, second half).
The Original profile's world frame is the field the model draws; the GPU
renderer (Metal) is the Enhanced profile's path (`EmSettings.gpu_renderer`,
`EM_GPU_RENDERER=1`; LAUNCHER_OPTIONS.md "Resolution").

**The pieces.**
- `src/gs/em_gs_world.{h,c}` (platform-independent C, no GPU API): the
  recording, the residency check, the workers and the field.
- `src/gfx/metal/em_gfx_metal.m` (the `gsw_*` functions): with the GS frame
  enabled, a world frame's GS draws go to the model instead of the GPU; the
  backend presents the field and draws the 2D overlay pass over it.
- `src/game/em_gs_frame_live.{h,c}`: enables the GS frame at start-up
  (unless the GPU renderer is chosen), installs the GS memory image, and at
  step V hands the kicked list's head to the model.
- `src/game/em_render_context_live.c` `em_rcl_kick_head`: the head of the
  list 001D2300 kicked.
- `tools/export_gs_memory.py`: the GS memory image (below).

**What is drawn, in what order.** A world frame is the frame close's world
flush (em_render_frame.c `frame_close_out`, 001D1EA0(1)), which declares it
(`em_gfx_gs_world_frame`). From there to the kick the backend records, in
the order the port issues them (the order its GPU path drew them, which the
live modules keep as the original's list order: background, channel 0, the
page):
1. the background's channel-3 triangles with the environment its list set
   (`em_gfx_background_prims_env`: the list's own ZBUF_1 ZMSK 1, TEST, TEX0
   and RGBAQ);
2. FOGCOL, from the render context's +0xB0 (`em_gfx_fog_coefficients`);
3. the static world's run (`em_gfx_gs_opaque`) and every object unit
   (`em_gfx_object_unit`: the object kernel, its clip pass and the face
   program, the same CPU translations), each after the class-0 state block
   their REF names, D_00815360 (001D1F80(0, 1, 0)), read from the boot
   builder's GS blocks; the object triangles keep the kernel's template PRIM
   (the clip pass's PRIM is one lower);
4. the drop shadow's passes in 001DA6A0's order (an actor's call in the
   walk at its place among the walk's units of step 3, since lane
   PORT-GS-PICS2: DRAW_LIST_AUDIT.md section 4 (g)): state block (2,9)
   D_00815E10 and 001DA1E0's DIRECT strip (its four rows D_002531D0 from
   the effect tables export); the boxes (00237180's triangles, then
   00239C90's, PRIM 0x044 / 0x043, the call's RGBAQ); the target packet
   D_00817E20 (the 14 registers em_shadow_gs.h pins, checked in order
   against the captured packet by test_shadow_original_reference); set
   D_00814DC0, RGBAQ 0xFFFFFF80 and the silhouette triangles (PRIM 0x004);
   the frame's draw environment again, set (2,6) D_00815C60, CLAMP block
   D_008146C0 and the target's TEX0 0x5DC00A580; the receivers (0023C200,
   PRIM 0x07C, then 0023E8A0's for class 2, PRIM 0x07B); CLAMP block 1 at
   the end (001D1FF0(0, 1));
5. the chain page's primitives with the state they carry, and, as its
   last CALL (slot 0xFFF), 001DDE10's depth-of-field pass since step DOF
   (2026-10-09; CHAIN_PAGE.md section 6.2): the field declared to the
   model (em_gs_world_field_declare: bank A's FRAME_1 / SCISSOR_1 of the
   kicked slot, checked against the head at the kick), then four times the
   copy of the field into the 256x256 buffer at D_0027568C with its
   environment (FRAME_1 / ZBUF_1 / XYOFFSET_1 / SCISSOR_1 / PRMODECONT /
   DTHE / TEXA), the draw environment again (the kick's packet, OP_ENV:
   001D1F20's REF), the blend back over the field under its Z test, and
   the draw environment again at the end.
A GPU draw in a world frame (`em_gfx_draw_skinned`) is a fault: nothing
in the first level's world frames takes that path (the level smoke through
Roger passes with the GS frame on).

Each primitive becomes its register writes (state, PRIM, then per vertex
RGBAQ with Q, ST, UV for FST 1, XYZF2 or XYZ2). A state register is
recorded only when it changes (a same-value write never ends a span,
section 3.7, and reloads no different CLUT, 4.6); a state block or the
environment again resets that cache. Strips are recorded triangle by
triangle (PRIM before each), which draws the same triangles with the same
span (3.7: the span ends on attribute or class changes, not on a
same-value PRIM). No transfer is recorded: a transfer register or an IMAGE
packet in a recorded frame faults.

**The kick.** At step V, after 001D2300, `em_rcl_kick_head` reads the
kicked list's first two tags, REFs of the slot's draw environment (GS block
+ 0x20 + 0x190 x slot, 0x19 qwords) and of the clear (+0x3A0, Z only; +0x420
with render flag 3), checks each REF's address and size against the slot
(context +0x9C, whose list D_0028F700 + (slot << 14) is the one kicked) and
fails with the named reason otherwise, and passes their GIF data (the VIF FLUSH / NOP codes
dropped, DIRECT data kept). The model runs that head (FRAME_1 with the
field's buffer, ZBUF_1, XYOFFSET_1 with 001D2300's half line, SCISSOR_1,
PRMODECONT, COLCLAMP, DTHE, TEST, the Z clear), then the recorded body.
The field is the buffer the head's FRAME_1 names, SCISSOR_1's 224 rows.

**The movie frame.** When the blocking movie 00203350 takes the main
iteration (001AAE40 with D_00821058 == 1: the departure movie E001.PSS at
the level exit), the world list the game task built before it is never
kicked: after the movie returns, 001D1C10 runs 001D1AE0, which restarts the
frame's list, and sets render flag 4 before 001D2300 kicks it. em_frame
therefore drops the recorded world draws when the movie suspends the
iteration (`em_gfx_gs_world_drop`); the movie's presentation frames and the
kick after it show no field (as on the GPU path, which draws no world
there). The movie's own GS memory writes are not modelled (the port
presents its frames with the GPU); the next world frame's head clears and
redraws the field.

**Workers and order.** The model runs on worker threads over the one local
memory. With one worker it takes the frame's writes itself and draws every
row. With more (since 2026-10-15, PERFORMANCE.md "Progress" P15; before,
every worker took every write and drew the rows (y >> 2) % n == k) the
frame is parsed once: one EmGs, the parser, takes every write (registers,
vertex queue, setup, the span and its chain, CLUT loads) and, where a span
ends, appends it to a list instead of drawing it (EmGsList, em_gs_raster.c
section 12): its primitives as queued, the CLUT buffer and DIMX they are
drawn with, the rows each can reach (its vertices' rows, two rows wider,
inside the scissor) and the pages the span writes. The workers draw the
list in bands of rows (EmGs.band_rows; triangles and sprites skip other
rows, lines and points do not plot them): each segment (the spans between
two barriers) is cut into two bands a worker (EM_GS_BANDS) over the rows it
draws, the first band open to the top and the last to the bottom; the
workers take bands from a queue, and a worker left without one splits a
band still being drawn (the band's owner gives the lower half of its rows
at its next span and keeps drawing the upper half). Each band is drawn by
one worker, its primitives in the list's order with the state they were
queued with, and every band of a segment is done before any band of the
next starts; a band's walk gives its worker's decoded copies (section 4.8)
the pages of the spans it skips, and a worker passes them the pages of the
segments it drew none of. So each pixel takes the writes one EmGs makes,
in its order (tools/test_gs_raster_reference.py part F: every capture
packet in lockstep bands, interleaved and as row ranges; `make
test-gs-world`: 1, 2, 3 and 8 workers draw the same fields and memory,
under the thread sanitizer, also with frames parsed early, 1 and 8 bands a
worker and one worker drawing the list; a random differential against the
previous path, PERFORMANCE.md P15). The parser reads memory only for CLUT
loads. One worker drawing directly reads a CLUT with every span that ended
before the load drawn and the span still queued not; so a load from a page
a span of the frame's own list draws ends the segment there and waits
until every segment so far is drawn, then reads (em_gs_world.c own_drain;
since 2026-10-16, PERFORMANCE.md "Progress" P17: before, it was refused
with `EM_GS_REFUSE_ORDER` whenever more than one worker drew, so the worker
count decided whether such a frame was drawn; the first level has none).
A worker's parse waits for the other workers' bands; where no other thread
draws the frame (one worker drawing the list, or the early parse below) the
parsing thread draws those segments itself, every row, through worker 0's
model, and the bands skip them. The next frame's parse may start on the
game's thread while this frame is drawn (`em_gs_world_preparse`; a CLUT
load that reads a page the frame being drawn writes waits for that frame
first; one from the frame's own spans waits for it too and then draws
them, so local memory read before the kick may already hold them: nothing
in the port reads it there).
Where a primitive
reads a buffer drawn earlier in the frame, or a draw goes into a buffer read
earlier in the frame (the shadow's target, between its passes), the
recording inserts a barrier (a buffer is marked as drawn once per stretch
between barriers: marking it again changes nothing, so a list whose every
primitive carries FRAME_1 and SCISSOR_1, the load veil's, costs one mark):
every band before it is drawn before any band after it. A barrier is the
workers' ordering, not a GS event: the GS's span goes on through it. Where
the span has already ended there, nothing changes. One exact case: a
barrier the recorder places just before the register write that ends the
span (a target marked drawn before its FRAME_1 write is recorded: the
shadow's target after an object's triangles, met in AREA04's a04_00 event,
and the field declared by 001DDE10's pass before its FRAME_1 write, met at
the mid-route door arrivals after the static world's TEX0_1 = 0 triangles
read FBP 0; LEVEL8_PORT.md, 2026-10-30, where GS dumps of the original show
the same order). When one of the register
writes after the barrier, before any vertex, ends the queued span as a
measured boundary (section 3.7, em_gs_write_ends_span), the span ends at
the barrier: the same primitives, the same grid decision
(em_gs_world.c span_ends_after_barrier; `make test-gs-world`'s
span_barrier_case, which faults without it). Otherwise the barrier falls
inside the GS's span, and the model ends the span there as a boundary of
its own (em_gs_world.c barrier_in_span, em_gs_span_break: since
2026-11-20, lane GSSTRIP, FINISH_LINE C12; before, the frame faulted with
"a barrier fell inside a span"). The case: AREA21's object unit at
00C24900 kicks two consecutive triangles of one strip with TEX0_1 = 0
(the per-vertex TEX0 of the unit's template is 0 there: TW = TH = 0, the
one texel at GS address 0, the first pixel of FBP 0), and in a frame whose
field is FBP 0 with the field's first block drawn since the last barrier
(seen right after R1 with the flamethrower unit fitted) each triangle's read takes a
barrier, the second one with the first queued (the same PRIM, TEX0 again
with the same value: not a boundary, 3.7). The broken span is a chain
(3.7 "Unmeasured boundaries"): a span's only decision of its own is the
STQ grid, so the pixels are the unbroken span's unless the chain's grid
decision would differ, and then the frame faults (a span fault, strict:
"the grid decision depends on") rather than draw other pixels. The texel
reads are not span-scoped (4.8: a primitive reads memory as the GS has it,
with every earlier primitive drawn). `make test-gs-world`'s
strip_barrier_case: varying and constant Z drawn alike directly, listed and
by 3 workers, and one Z then another faults; the GPU model's replay of a
dumped stream (em_gs_gpu_pack.c em_gs_gpu_replay_parse) breaks the span
the same way. After a barrier for a
read, the drawing target's blocks (FRAME_1 and SCISSOR_1 as last written)
are drawn ones again: the draws after the barrier write them, so a read of
them later in the stretch needs a barrier too (since 2026-10-15, found by
the P15 differential: before, such a read in the same stretch was not
ordered; the demo's frames keep their barrier counts, and the level smoke
and the fb2 harness pass as before). Until the frame writes FRAME_1 or
SCISSOR_1 (and after the environment again) the target is the head's,
which the recorder does not read: it is the declared field
(em_gs_world_field_declare, checked against the head at the kick; since
2026-10-16, P17: before, a barrier for a read before the first FRAME_1
write left the field out. The live path declares the field only for the
depth-of-field pass, whose copy writes its target's FRAME_1 and SCISSOR_1
before its first read, so the first level never met that case). `make
test-gs-world` holds both rules with frames whose second read needs the
barrier, drawn by one worker drawing the list (its bands one after another,
the top first: a missing barrier gives wrong pixels every time) and by 3
and 8 workers. The
worker count is EM_GS_THREADS, else a host default: 3 on Apple hosts with 4
or more performance cores, else every core less two, at most 4 (4 on the
iPhone Air); elsewhere the processors less two, at most 4; a single worker
on its own thread wherever a second core exists (since 2026-12-10,
PERFORMANCE.md "Progress" P24; before, P3's rule: the performance cores
less two, 6 on an M1 Pro; the workers run at USER_INTERACTIVE QoS on Apple
hosts). It is a host property:
the bytes are the same for any count. A texture's
reads are ordered by the drawn blocks it covers whatever their residency
(since 2026-10-10: `texture_entry` lists every drawn block, and a buffer
drawn over uploaded blocks for the first time makes the texture checks
run again, `mark_drawn`). Before, it listed only blocks no upload wrote,
which is enough while no upload writes a buffer the frames draw: in the
first level none does (the library image, AREA11's area-load uploads and
the player texture packet, 5,504 blocks, hold no block of either field,
the Z buffer or the 256 x 256 copy and shadow buffer), but a frame drawn
over uploaded memory raced (found by `test_dof_pass_reference` part C;
`make test-gs-world` now also draws its frames with every block uploaded).
The reads of uploaded blocks no draw has touched are not listed (every
resident texture would be), so a buffer marked drawn (FRAME_1 with
SCISSOR_1, `em_gs_world_drawn_buffer`) over uploaded blocks for the first
time, after a texture read since the last barrier, gets a barrier (since
2026-10-16, found by the P17 differential: such a read and the draw over
it in one stretch raced; the first level draws over no upload, so its
frames keep their segments). The declared field is exempt: it is the
head's target, drawn from the frame's start. The Z buffer of the last kicked head (its ZBUF_1 with ZMSK 0, the
field's width and rows) is drawn memory too, and in a recorded frame drawn
from the frame's start with the field (since 2026-10-28: 001DF110's sprite
in AREA00 samples the other field as a 512 x 256 texture with REPEAT,
whose last 32 rows are the Z buffer's first; CHAIN_PAGE.md 6.3,
`make test-gs-world` z_reach). Before the first kick it is unknown, and
such a read faults.

**Pipelining.** As the GS draws a kicked list while the EE builds the next
one, the kick hands the frame to the workers and returns; the next kick
(or the next frame that shows no field) waits for it. The backend ends the
frame's GPU command buffer with the field's quad and the overlay pass but
commits it only then, after putting the field into the frame's texture
(three textures rotate, each reused only after the GPU finished with it).
A frame is therefore shown one tick after its kick, which is when the
PS2's display shows the buffer drawn from the list kicked one tick before
(decomp CAPTURES_C7.md 5b: the list built in s0 -> s1 is drawn in s1 -> s2
and displayed at s2); the game logic does not see the difference. A fault
of the frame (a refused primitive, a span fault, a malformed packet)
surfaces at that wait and stops the game (fail-stop).

**Strict mode, residency.** The workers run strict (section 6): a refusal
or a span fault faults the frame. Every textured primitive's TEX0 (the
texels CLAMP_1 lets it reach, and its CLUT) must lie in blocks an upload
wrote (the GS memory image) or in a buffer the model drew (the fields, the
shadow target, the pass's copy buffer; the field the frame draws once it
is declared); anything else faults. The recorder must know that TEX0 (of
the primitive's context, PRIM CTXT): written in the frame by a recorded
write or by a recorded state block's A+D / PACKED data (decoded, as are its
CLAMP and PRIM; a state block's own textured vertex kicks are checked the
same way). At the frame's start, after the environment again and after a
TEX2 write it is unknown, and a textured primitive then faults; an unknown
CLAMP is taken as REPEAT, the widest read.

**GS memory: the uploads.** The model samples textures where the
original's uploads put them (DISC_TEXTURES.md section 2):
- the area load's uploads reach it as the original sends them: the
  loader's area consumer (em_scene_bindings.c `loader_area_chain`), which
  accepts exactly 001FF590(0xAB, 1)'s A entry at 001FFCD0 state 4,
  00200890's player texture packet at state 7 and (since the merge,
  2026-10-08) 001FF590(0xAC, 1)'s A entry at state 8 (AREA01 sub 0's room
  texture upload at the level exit), hands the delivered buffer to
  `em_gfx_gs_upload` -> `em_gs_world_upload_chain`: the VIF1 source chain
  (CNT tags to a RET or END), its DIRECT GIF data (A+D writes of the
  transfer registers and host-to-local PSMCT32 IMAGE data; anything else
  faults, the rule of tools/export_disc_textures_gs.py) run through a model
  of their own over the local memory, after the workers have drawn the
  frame before; the blocks they write become resident;
- the library module 0x1B, which the boot's 001FF1E0(0x1B) and the New
  Game's 001AD1A0 00200830(D_0028A564) upload and the port does not run
  (MODULE_LOADER.md section 5), comes from `assets/gs_library.emgm`
  (EMGM v1, the runs of uploaded 256-byte blocks; `tools/export_gs_memory.py`:
  FirstLevel.library() then library_slot() of the disc model, 1,920
  blocks), installed at start-up.
`make test-gs-memory-reference` (tools/test_gs_memory_reference.py): the
image equals the disc model's library, and AREA11's two area-load buffers
through the C model leave all 5,504 blocks the disc model's uploads write
(library, area, player packet) byte-identical and exactly those resident;
the C walk's refusals. Live, the first-control field drawn this way equals
the one drawn from a whole-world image byte for byte. The status pages'
uploads go to the status runtime's GS data, not to this memory: they draw
with the GPU, and the original restores the regions they overwrite
(00200970) before the next world frame.

**Presentation.** The platform layer only shows the field:
`em_gfx_field_presentation` (em_gfx.h) is the hook, and its one mode is the
user's choice of 2026-10-09, EM_GFX_FIELD_INTERLACED (each field
line-doubled at its interlaced height, the picture placed by the display
registers of main-loop step U): section 11. The 2D overlay pass (message
glyphs, the letterbox bars, the screen fade, the status overlay) is drawn
by the GPU over the presented field, moved with the placed picture; it is
not part of the GS frame (its draws are not GS packets in the port).

**The headless raster skip** (2026-10-29, PERFORMANCE.md P18; a developer
switch, LAUNCHER_OPTIONS.md). A headless run that checks and captures no
picture (no `EM_*` variable naming CAPTURE, PRESENT, _PX, DUMP, DIGEST,
_FB, GS_ or PIXEL; `EM_HEADLESS_RASTER=1` draws, `=0` skips) creates the
model with `em_gs_world_create_raster(0)`: every world and list frame is
recorded and parsed exactly as above (the recorder's residency and order
checks, the parser's refusals, span faults and malformed packets latch the
same faults), one worker thread parses while the game builds the next
frame, and no span is drawn. Uploads and GIF frames (the status pages)
still write local memory. Nothing the game reads comes from the raster:
it reads the GS frame's fault, its recording state and whether it is
enabled. Under the skip a picture read (`em_gfx_gs_surface_read`,
`em_gfx_shadow_target_read`, `em_gfx_gs_field_read`) or a capture of a GS
frame fail-stops, and the presenter's check that a frame drawing nothing
still shows its buffer's picture is not made (no picture to compare).
Every pixel test (the status pages, fb2, presentation, the video compare)
sets one of those variables and draws.

**Backends.** Only the Metal backend presents the field on a screen
(`em_gfx_gs_world_enable`); the d3d12 and Vulkan backends refuse it, so on
them the game does not start in the Original profile (the default) unless
EM_GPU_RENDERER=1 selects the GPU renderer. The Original profile currently
needs the Metal backend (macOS, iOS) to be seen; the field presentation on
the other backends is not built. Added after this paragraph (2026-10-29):
the offscreen backend (`src/gfx/offscreen/em_gfx_offscreen.c`, the
display-free Linux build) accepts `em_gfx_gs_world_enable` and draws the
same fields with the CPU model, with a null presenter: nothing is shown,
and a presented-image read fail-stops.

**The depth-of-field pass and the workers.** The pass reads the field the
body is drawing (each copy) and the buffer it has just drawn (each blend),
and draws the field again after reading it. The recorder orders the
workers by the buffers it knows are drawn and read: the declared field
counts as drawn from its declaration (the body draws it throughout) and
again at each environment again, the copy buffer from its FRAME_1, so a
barrier falls before the first copy (every band of the field drawn), at
the first environment again after each copy (every band of the copy drawn
before any blend reads it) and at each next copy's FRAME_1 (every band's
blend done before the copy buffer is drawn again): 8 barriers a frame, each
after a FRAME_1 change has ended the span. The copy buffer is the drop
shadow's 128x128 target memory too, so in a frame with the shadow the
first copy's barrier also waits for the receivers' reads of it. `make
test-gs-world` draws the pass with 1, 2, 3 and 8 workers to the same bytes;
without the declaration's barrier the thread sanitizer reports the race.
The backend hands the walked pass to `em_gs_world_page_pass` (the field
declared, each primitive with its environment, the kick's environment at
each mark), which `test_dof_pass_reference` part C drives with the
original's captured memory: 1, 2, 3 and 8 workers leave every word equal to
the original's after the pass.

**Slot 1: a world frame's 2D packets (lane PORT-SLOT1-2D, 2026-11-18).**
How the original sends them (decomp C of 001D1AE0, 001D2300, 001D2110 /
2130 / 2160 / 2180 / 21E0, all byte-matched): 001D1AE0 points the render
context's cursor +0x14 at the frame's slot-1 buffer D_0028F700 + 0xC9000 +
index * 0x95760 and appends 001D1F20(1) (the draw environment of the
index), 001D2040(1, 0) and 001D1FF0(1, 1); every 2D producer of the frame
then appends its packets there at its call time (the letterbox 001AEBE0 and
the fade 001AEE70 as REFs of their blocks, the message glyph runs, the
sights, the Gatling's gauge bars; the census below); 001D2300 appends a REF
of GS block +0 (a VIF FLUSH) and 001D1F80(1, 0, 7), then builds the kicked
list: the REFs of the draw environment and the clear, a NEXT to slot 0's
buffer, the chain page (context +0 .. +4), and a NEXT to slot 1's buffer,
each segment ending in a NEXT back to the list; with D_008106C4 set (the
status screen) slot 1 goes first, before slot 0 and the page. So in a world
frame the GS draws slot 1 last, over the world and the page, on the GS
state the page left, with nothing but its own packets' state.

The port (Original profile): at step V, after 001D2300 and before the GS
frame's kick, `em_sgp_world_slot1` (em_status_gs_page.c, called by
em_gs_frame_live) walks the kicked list's slot-1 segment of the frame's
index (tags CNT / NEXT / REF / REFS, to the NEXT that leaves the buffer)
into its GIF data and hands it to the model in the list's order: register
packets only (PACKED, no transfer: a frame without 2D content, its open and
close blocks) are recorded into the body after the page
(`em_gfx_gs_world_gif` -> `em_gs_world_gif`, drawn by the workers like any
recorded GIF data); a stream with transfers, REGLIST or IMAGE packets (the
sights' small-font glyph uploads) goes to `em_gs_world_tail` right after
the kick: the workers draw the body, then the stream runs whole on the
model that holds the GS registers on the calling thread (as a GIF frame's
does, `gif_direct`, with the same checks: textured kicks reading resident
or drawn memory, a transfer's blocks resident from the transfer on) and the
field is read again; such a frame is not pipelined. (**Since 2026-12-10,
PERFORMANCE.md P21 and P23**, with more than one worker the frame stays
pipelined: the recorder's checks run at the call, the stream is handed to
the running frame, and the worker that ends the frame runs it on that same
model and reads the field again, in the same order after the body; the
recorder's kept texture checks stay, because a transfer makes blocks
resident and marks none drawn. `EM_GS_TAIL=0` is the order above.) Left out, on purpose:
the message service's glyph runs (em_message_live's glyph sink records the
cursor range of each run, and the walk skipped those tags), because the GPU
overlay pass still drew the glyph strips, the letterbox bars and the fade.
**Since lane PORT-SLOT1-B (2026-11-18) the three are in the field**: the
letterbox and the fade append their REFs as the originals do
(em_fade_packets.c: 001AEA50 / 001AE900's blocks D_0028A7B0 and
D_0028A8E0, the packet halves of 001AEBE0 at step D and 001AEE70 at steps
G and O, after em_fade.c's state steps; `make test-fade-packets-reference`
runs the original instructions, 1,501 quick / 36,793 full comparisons),
the glyph runs (prompts, radio, examine text and the area-title card
001C5930, which writes through 001CC1E0) are walked like any slot-1
packet, so slot 1 draws in the original's order (bars, the tasks' 2D,
glyphs, fade). The REFs' blocks are read from em_status_gs_page's copy
(the bars' corners D_0024A8C0 from `assets/render_context_fade.emrc`,
tools/export_render_context.py). The sprites use context 2 (PRIM CTXT),
now allowed in strict mode (section 6). A frame whose 2D layer went into
the field (a walked world frame, or a status page's GIF frame, whose list
holds the same REFs) skips the GPU overlay pass for them
(em_sgp_2d_in_field; em_frame.c frame_2d_overlays now queues the bars,
strips and fade at the frame's end, after step V decided). The overlay
pass still draws them where slot 1 is not drawn into a field: the GPU
renderer (the Enhanced path), GPU-drawn frames (frontend, status hub,
movies) and a world frame with D_008106C4 set (its 2D ranges are skipped
by the walk, as before). The fade's REF is appended whenever 001AEE70's
mode byte is non-zero, also at level 0 (a sprite that subtracts 0: the
RGB stays, the field's alpha becomes 0x80), so most gameplay frames carry
it; it is register data (PACKED vertex kicks), recorded into the body, so
the frame stays pipelined. A world frame with D_008106C4 set whose slot 1
draws is refused (fail-stop); its open and close blocks alone are not sent.
`EM_SLOT1_FIELD=0` (developer A/B switch, LAUNCHER_OPTIONS.md) leaves slot
1 undrawn and its 2D layer to the overlay pass. `EM_SLOT1_LOG=<file>` (a
diagnostic) lists the frames whose field took a 2D layer.

Evidence, the zoom scope (`make test-slot1-field`, tools/test_slot1_field.py;
the decomp's fork capture build/sights_ref/zoom, renderer 13): the port's
fields at ticks 279 / 401 / 541 of the sight_zoom start point (zoom 0, 1.0,
0.5; the original's field phase, OFY 1936.5) against the original's
displayed fields frame_aim040 / 160 / 300, with and without slot 1:

| point | slot-1 pixels | equal to the original | whole field exact, before -> after |
|---|---|---|---|
| zoom 0 (aim 040) | 64,976 | 64,975 (1 off by 1) | 49,406 -> 114,381 of 114,688 |
| zoom 1.0 (aim 160) | 65,509 | 65,507 (2 off by 1) | 44,001 -> 109,508 |
| zoom 0.5 (aim 300) | 65,453 | 65,301 (152 off, at most 112) | 47,981 -> 113,282 |

The pixels off inside the sight are where its translucent glass blends over
the port's world, and the world differs there (the red lamp glow, at 0.5
two lights and a frame edge the zoomed camera shows); outside slot 1 the
two runs are identical. In the other field phase (OFY 1936.0, ticks 278 /
400 / 540) every edge moves half a line (76,877 / 83,439 / 74,616 exact):
the port's phase relation (section 10.1), not this step.

Evidence, the Gatling's gauge bars (AREA21 0x8260A0: 001D1F80(1, 2, 1) and
two 00207F80 rectangles; register packets only, so recorded into the
body): a hidden fork replay of g77 (renderer 13, decomp
build/slot1_gatling/v4500..v4503, snapshots at vsyncs 4500..4503, seated
after the mount) against the port's chain g20 into g77 (port ticks
23434..23447 through the tick log; `EM_SLOT1_FIELD=0` for the A/B). The
bars sit where the original's are (x 15..176, rows 187..195; 1,453 to
1,458 pixels). The original's own slot-1 segment of each snapshot (both
buffers, decoded from its RAM: the open and close blocks and the two
rectangles, 832 bytes of GIF data) run through the GS model over the
port's field without slot 1 gives the port's field with slot 1, 114,688 of
114,688 pixels, at the four matching frames (port 23437..23440 against
vsyncs 4500..4503). Against the original's displayed field directly the
bars' pixels differ: they blend (alpha 0x30 and 0x80) over the world, and
the port's world in the fight differs there (the whole field: 7,306 to
13,808 exact; the haze ring, the creature, the snow). The bars' own
packets drawn the original's way are what the step proves.

Evidence, PORT-SLOT1-B (2026-11-18): the packets are the originals' (the
oracle above; `make test-status-gs-page` decodes the live REFs in 1,122
dumped frames); `make test-slot1-field` still passes, the zoom scope's
pixels as before (1 / 2 / 152 off), and at ticks 279 / 401 the LOAD GAME
start point's area-title card (AREA16, 2,057 pixels; the g66-end capture
has none) is now in the field and reported apart; `make
test-message-capture` (the elevator refusal's text lines, read from the
presented frame) passes with the text in the field. Frames without a 2D
layer are unchanged (EM_PRESENT_LOG against port main 949d58f3): New Game
to first control, 2,999 frames, the 1,367 that differ are exactly the
frames with a 2D layer in the field (most only the level-0 fade); take
test1 rendered, 18,875 frames, 4,182 of the 4,229 that differ have a 2D
layer, 8 are frames shown again from such a buffer, and 39 field frames
differ without one (counter 16574, 17577 and every other counter
18553..18627; traced by PORT-SLOT1-C below).

Evidence, PORT-SLOT1-C (2026-11-18):
- The pixels and the alpha against the original's GS memory (`EM_TEST_FULL=1
  make test-fb2-pixels`, which runs again since the scene tick log carries
  the oracle's 208-byte snapshot: em_scene_bindings log_snapshot had stayed
  at 168 bytes since the ending's 001AD740 and the attract demo's 001ACA20
  grew tools/test_scene_task_reference.py LAYOUT). The RGB counts are the
  ones recorded before the branch (10: 109,547; 14: 105,947; 15: 114,672
  of 114,688), so the bars, the fade and the glyphs in the field moved no
  shown pixel. The fb2 dumps hold the field's alpha too (not shown: PMODE
  EN1 0): the original's is 0x80 at every pixel of 14_roger_encounter and
  15_level_exit (only a full-field sprite writes that: the fade's REF at
  level 0, A 0x80) and mixed at 10 and first_control (no fade). The port's
  alpha equals the original's at all 114,688 pixels of 10, 14 and 15 (the
  camera-exact points; before the branch 14 and 15 lacked the fade's 0x80),
  and first_control has no fade either (12,885 / 13,406 pixels of 0x80;
  that point's camera is not the original's). The harness now asserts a
  camera-exact point's alpha (tools/test_fb2_pixels.py).
- The 39 frames: each follows a frame of the same buffer that drew the
  fade (16572, 18551: all 114,688 alpha bytes 0x80, the RGB darkened).
  Against port main, 1 to 3 pixels differ by at most 3 per channel
  ((457, 207) in buffer 0x0 at 18553..18627; three at 16574), alpha
  equal: pixels a translucent draw blends over the buffer's previous
  colour, which in the field is now the faded frame, not the unfaded one
  main kept (it drew the fade on the GPU over the picture). That is what
  GS memory holds when the fade's sprite writes the field, as the
  original's does (14 and 15 above). No original dump exists at those
  counters; measured with field dumps of both builds (scratch only).
- The load veil's list frames (em_load_veil_live) carry the slot-1 REFs too:
  in beat k01_02's load the letterbox ramps (two context-2 sprites a frame,
  FRAME_2 / XYOFFSET_2 / SCISSOR_2 equal to context 1's, TEST_2 0x50000,
  ZBUF_2 0x1000070, ALPHA_2 0xA1 / FIX 0x80). em_chain_page's list mode
  records the context-2 registers (EmGfxGsEnv frame2 .. alpha2) and the GS
  model replays them (em_gs_world_prims, em_gs_replay_prims), so the bars
  draw as the GS draws them, and the frame's 2D layer counts as in the field
  (em_sgp_2d_layer_drawn). The GPU list path (no GS frame) has no context 2:
  it drops the context-2 sprites and the overlay pass draws the bars there,
  as before.

The producers of a world frame's slot-1 packets (a census of the boot ELF
and the 19 overlays: every call of a slot-argument builder with slot 1 and
every direct writer of the +0x14 cursor), and what the port does with them:
- drawn from slot 1 now: the frame's open and close blocks (001D1AE0,
  001D2300); the sight switch 001999C0 and its drawers (001DB830, 001DB9D0,
  001DBCB0, 001DBD50, 001DBE20, 001DBF00, 001DC020, 001DC610, 001DC890,
  001DC960 and their helpers); AREA21's gauge bars 0x8260A0; the ending's
  credits underlines 0022D380 (00207F80) where its frame is a world frame;
  the render-context colour fade 001DFE70 (render flag 7, from 001DFF70,
  em_render_context_live rcl_001DFE70: its packets would be drawn from
  slot 1 too; no recorded route was seen to reach it, not verified);
- drawn from slot 1 since PORT-SLOT1-B: the message glyph runs 001FC7B0
  (001CC1E0 -> 001CC8A0 / 001CC3B0: prompts, radio, examine text), the
  area-title card 001C5930, which uses them, the letterbox 001AEBE0 and
  the fade 001AEE70 (em_fade_packets.c);
- bound since PORT-FAILSTOPS, live since PORT-RADAR: the lock reticle
  001DD170 from 00199770 (em_sight_lock, vf23 = the fog quadword;
  AIM_FIRE.md section 7; AREA22's class-2 entries read through the area
  actor view); 00199220's reticle stays behind the aim/fire composition's
  vf23 rule;
- since PORT-RADAR: the CA5 == 6 radar 0022E7F0 / 0022E630 (item 0x06 on
  the upper rail: 00207D00, 00207E40 blips, the 00208040 fan, three 002082B0
  rings; WHOLE_GAME_LEDGER.md section 4.3; packets oracle-verified, pixels
  not captured);
- status screen only (D_008106C4 set; their own GIF-frame path): the
  status pages, the options and card screens.

**Not part of the GS frame.** The status frames (the hub, the pages; their
models use the GPU's skinned path) and the tear-down frames draw with the
GPU as before. (001DDE10's depth-of-field pass, walked over until step DOF,
is drawn since: above.)

**Frame cost.** Section 10.2.

**GIF frames: the BATTERY page, the ITEM root, EQUIPMENT, EVENT,
DATABASE and SPR4 (2026-10-20 / 21, STATUS_FIELD.md 3d to 3h).** A
status frame whose list is VIF DIRECT data only goes to the model whole:
`em_gs_world_gif_frame` (em_gfx_gs_gif_frame in the backend) takes the GIF
data of the kicked list, the head included, checks it as the recorder
checks a world frame (a host-to-local transfer in the stream, the glyph
uploads, makes its blocks resident), runs it on the model that holds the GS
registers on the game's thread, and presents its field as a list frame's.
The BATTERY page's frames take this path (em_status_gs_page), since
step 3e the ITEM root's, since step 3f EQUIPMENT's and EVENT's (a bound
page's frame that built no packet, the Circle frame, too: its list is the
head alone), since step 3g the hub's DATABASE page's and since step 3h
the SPR4 page's with its part pages; the hub and the other pages are
still drawn by the GPU renderer.

**The title menu (2026-12-08, FINISH_LINE.md section 78).** The title's
frames take the same list path before any area is loaded. The render context
is loaded from the first iteration but bound only at the area load, so
`em_sgp_title_claim` lets one frame's slot-1 builders run on the loaded
context. 001AC7F0's packets (em_title_gs), 001D2830(3, 1)'s clear and the
fade's REF are kicked at step V and drawn whole by the model. The textures
are screen module 1's upload, sent to the model's memory at 001AC480's
module request (`assets/startup/screen_modules.emsb`). The Metal backdrop
fill is skipped on those frames, because it would cover the field. Every
captured title field equals the fork's buffers (0 pixels, 65 stops).

## 10. The fb2 reference frames and the pixel harness

The decomp's 19 software-renderer frame points (`build/s87/c7cap/fb2/<point>/`,
CAPTURES_C7.md 5b: the 16 route snapshots `00_panel_no_battery` ..
`15_level_exit`, `first_control`, `route03_end`, `route07_end`) each hold
`displayed.bin`, `draw.bin` and `z.bin` two frames after the recorded
state. `tools/test_fb2_pixels.py` (`make test-fb2-pixels`, 2026-09-28)
compares the port's Original-profile frame with `displayed.bin` per pixel.
Since chain step GSFRAME (2026-10-03) that frame is the GS model's field
(10.1); the description below of the Metal frame and its sampling is the
GPU renderer's (`EM_GPU_RENDERER=1`), which the harness still measures.

**Like with like** (the tool's docstring has the full statement):
- **Which original field.** At a point the outputs come from loop top s2;
  the displayed buffer is the one FRAME named at loop top s1 (checked from
  meta.json at every point), drawn with s1's XYOFFSET (OFY 1936.0 or
  1936.5), and it shows the game state of route row s1.
- **Which port frame.** The level smoke's own alignment
  (tools/test_level_smoke.py) gives the port tick whose post-task state is
  the snapshot's row (`rec`); the frame compared is that of tick
  i + (s1 − rec) (for first control, idx + (s1 − 4085), route 01 f0 = slot
  04). The port writes it through `EM_FB_CAPTURE_TICKS` or
  `EM_LEVEL_SMOKE_FB_CAPTURE` (em_scene_bindings.h); the tool checks the
  captured tick is the aligned one, and reports whether the camera eye /
  target, the player's position / heading and the task bytes equal row s1
  bit for bit ("camera exact").
- **What the port frame is.** Metal at the headless target (the 960x720
  window times the backing scale: 1920x1440 here), the 4:3 game rect, one
  frame per scene tick after the task. The projection maps the rect's width
  to the field's 512 pixels and its height to 224 lines at OFY 1936.0.
- **Sampling.** GS pixel (x, y) is the point (x, y + OFY − 1936) in field
  units (the GS samples at the integer point, 3.1); the tool takes the
  Metal pixel whose centre is nearest (column floor(x * 1920 / 512), row
  floor(y' * 1440 / 224)). No filter, no search, no tolerance. The sampled
  Metal pixel was itself rasterized up to 0.13 pixel / 0.08 line from the
  GS sample point; that is the sampling's own error and is not
  compensated.
- **RGB only** (PMODE shows circuit 2; no alpha reaches the display).
- **Metrics.** Exact-match fraction (all three channels equal), mean
  absolute channel error, maximum channel error, percentiles of the
  per-pixel maximum error; the sampled port field, the original field and a
  difference image go to build/fb2_pixels/<point>/.

**Which points are compared.** The quick run (about 17 s) compares
`first_control` from a smoke run to first control; `EM_TEST_FULL=1` (about
6 min) adds two route runs through the AREA01 arrival (pass 1 aligns, pass
2 captures and is re-aligned on its own log; the aligned ticks and their
post-task state must be identical, so a non-deterministic run fails) and
compares every snapshot the smoke aligns: 08, 10, 11, 12, 13, 14 and, since
step DRAWN (2026-10-04), 15 (the AREA01 arrival: route 15's last row f801
is the end of the smoke's a01_arrival phase; the capture session then ran
neutral frames, as the port's idle does, lengthened by two ticks with
`EM_A01_ARRIVAL_TICKS`). `--point 15_level_exit` (`make
test-fb2-pixels-area01`, about 2.5 min) compares that point alone. Where
route 15's trace has no row at s1 (11 and 15) the camera / player / task
comparison uses the capture session's own row (`capture.json`). The camera
is exact at 10, 14 (the smoke's VIEW_EXACT) and 15; elsewhere it follows
the navigation (08, 11, 12, 13) or the opening's earlier end at host speed
(first_control: the eye still rising, census L33). Not compared, with the
reason the tool prints: 00 and 09 (side beats, no snapshot alignment),
01..07 (the smoke aligns their next beats on scans and windows, not on the
snapshots), route03_end and route07_end (repeats). Nothing of the snow or the flame can match: their
sprites follow the port's rand() stream (RAND_ORDER.md).

**Numbers** (exact pixels of 114,688; mean absolute channel error; maximum
channel error). "Before" is port HEAD e654b42 plus the capture hooks;
"after" is this step (the 8.7 fog weight on every integer fog site, the
skinned path's fog on the 8-bit colour, nearest glyph sampling, the per-tag
Q). Claims are relative to PCSX2's software GS.

| point | camera | before | after |
|---|---|---|---|
| 10_cage_roof_roger | exact | 32,834 (28.63 %); 1.39; 213 | 35,430 (30.89 %); 1.39; 213 |
| 14_roger_encounter | exact | 28,532 (24.88 %); 1.81; 98 | 33,022 (28.79 %); 1.78; 99 |
| 13_east_tower | not exact (eye, target, position) | 33,956 (29.61 %); 2.92; 80 | 40,544 (35.35 %); 2.92; 80 |
| 11_crevice_prompt | no row at s1 | 7,811 (6.81 %); 5.76; 143 | 9,173 (8.00 %); 5.76; 143 |
| 08_truck_crossing | not exact | 3,087 (2.69 %); 7.78; 103 | 3,201 (2.79 %); 7.78; 103 |
| 12_crevice_jump | not exact | 2,754 (2.40 %); 6.76; 124 | 2,852 (2.49 %); 6.74; 124 |
| first_control | not exact (eye) | 1,032 (0.90 %); 18.90; 227 | 985 (0.86 %); 18.94; 227 |

15_level_exit (AREA01's arrival, step DRAWN 2026-10-04, port with the
same renderer): camera exact; 54,378 (47.41 %); 0.67; 240; per-pixel
maximum error p50 / p90 / p99 1 / 1 / 11. Its difference image is the same
±1 floor over every surface (no snow or flame in this frame).

At 10 and 14 the per-pixel maximum error is 1 at the median, 3 / 4 at the
90th percentile and 23 / 29 at the 99th (after). The difference images show
the geometry in place; the large errors are the snow and the flame (rand()),
the fans' phase at 14 (FIRST_LEVEL_AUDIT.md 1b), edges (Metal's coverage),
and the rest is a ±1 floor spread over every surface: each channel alone
is exact on about half of the pixels. The fog step moved only part of that
floor. A measurement made for the next step (not applied, not in the
contract): the texture function at the 8.7 colour of 5.1 in the object /
static-world shader alone takes 10 to 41,507 (36.19 %) and 14 to 42,703
(37.23 %). The rest of the floor is Metal's float interpolation at its own
sample points instead of the DDA (3.2), and Metal's rasterization.

The floors the tool asserts (FLOORS) are the "after" fractions rounded down
to 0.1 percentage point; a renderer change that gains pixels raises them in
the same commit. They are measured on this Mac's GPU; another GPU may
interpolate differently.

**001DDE10's depth-of-field pass** (CHAIN_PAGE.md section 6.2) is drawn
by the model since step DOF (2026-10-09; 10.1). The GPU renderer walks over
it (it has neither the field as GS memory nor its Z buffer), so the Metal
numbers above are without it.

### 10.1 The GS field (chain step GSFRAME, 2026-10-03)

With the GS frame (section 9) a capture also writes the field itself
(`<capture>.gsfield`, 512 x 224 x 4 bytes) and the run log names its FRAME_1
and XYOFFSET_1. The original's displayed buffer holds the whole list, its
letterbox bars, transition fade and message glyphs included; the port
draws those as the GPU's 2D overlay pass over the presented field. So the
number compared is the **presented frame** read back at the centre of each
field pixel's place in the picture (the presentation of section 11 shows
field pixel (x, y) over the lines 2y + line .. 2y + line + 1 of the 448,
line 1 for a half-line OFY, moved by the screen position; the harness reads
the centre of that span from the capture's `<capture>.present`; with no
overlay the presented and the bare field are equal word for word, as at
first control), and the field alone is reported beside it. No sampling, no
tolerance.

**The frame loop's phase.** At 5 of the 7 points the port drew the field
in the other buffer with the other half line: first control, 08, 10, 11
and 12 (port FBP 0x38 / 0 with OFY 1936.5 / 1936.0 where the original's is
the opposite; the field is drawn half a line off). At 13 and 14 it is the
original's. The port's D_00810E80 has the other parity there; the cause is
not traced (the loads taking another number of main-loop iterations at host
speed is a candidate: the New Game's veil runs 55 ticks against the PS2's
258). It is reported per point by the harness. **Traced 2026-10-16 (10.4,
"The field clock"):** the port's field was a fixed relation to D_00810E80
(the old step P), and the New Game movie, which the original's code paces
by vblanks, sets the relation for the whole level from the D_00810E80 it is
entered on; loads move which tick gets which buffer (and half line) but
never the relation.
The original's own phase is not a fact of the game either (fork-side
measurement, 2026-10-09, FIRST_LEVEL_AUDIT.md 1b F1): in a capture run it
follows the vsync the tool's START lands on and the AREA11 load's
iteration count, which differs between PCSX2 versions, so these points
are re-measured against fork captures of the same field phase before the
port's parity counts as a defect.

Numbers, exact pixels of 114,688 (mean absolute channel error, per-pixel
p50 / p90 / p99). "Before" is the GPU renderer at the same port HEAD
(`EM_GPU_RENDERER=1`, Metal at 1920x1440 sampled at the original's OFY);
"after" is the presented GS field; "field alone" leaves out the overlay
pass. Claims are relative to PCSX2's software GS.

| point | camera | phase | before (Metal) | after (GS field, presented) | field alone |
|---|---|---|---|---|---|
| 14_roger_encounter | exact | same | 33,022 (28.79 %; 1.78; 1/4/29) | **99,985 (87.18 %; 0.97; 0/1/28)** | 46 (0.04 %) |
| 13_east_tower | not exact | same | 40,544 (35.35 %; 2.92; 1/8/19) | **64,137 (55.92 %; 2.60; 0/8/16)** | the same |
| 10_cage_roof_roger | exact | other | 35,430 (30.89 %; 1.39; 1/3/23) | 18,303 (15.96 %; 3.33; 2/10/32) | 12,642 (11.02 %) |
| 11_crevice_prompt | not exact (the capture's row) | other | 9,173 (8.00 %; 5.76) | 6,281 (5.48 %; 6.66) | the same |
| 08_truck_crossing | not exact | other | 3,201 (2.79 %; 7.78) | 3,602 (3.14 %; 7.31) | the same |
| 12_crevice_jump | not exact | other | 2,852 (2.49 %; 6.74) | 2,827 (2.46 %; 6.84) | the same |
| first_control | not exact (eye) | other | 985 (0.86 %; 18.94) | 1,125 (0.98 %; 18.84) | the same |
| 15_level_exit (merge, 2026-10-08) | exact | same | 54,378 (47.41 %; 0.67) | **113,053 (98.57 %; 0.95; 0/0/9)** | 0 (0.00 %; 15.92) |

At 14 (camera exact, same phase) the field alone is +3 on 62 % of its
pixels and darker at the top and bottom 32 lines: the original's buffer
holds the transition fade and the letterbox bars, which the presented
frame then applies too. What remains at 14 (14,703 pixels): the fan
blades (7,727 pixels in their box: the fans' phase follows the
recording's timing, FIRST_LEVEL_AUDIT.md 1b), the snow (the port's rand()
stream, RAND_ORDER.md), a few edges, and the sky grid's region in the top
left: 6,358 of its 11,200 pixels differ by 1..3 (some up to 41 where snow
falls), mean +0.9, ending exactly at the hill's silhouette, so in the
channel-3 background's triangles; not traced then (the background's STQ on
the vertex grid, open item 8.2, measured far smaller residues on designed
primitives; a cause in the grid's ST at the GS's precision is not
excluded). **Traced at step DOF (2026-10-09): it was 001DDE10's
depth-of-field pass**, which the model did not draw then (below). At 10
the half-line phase moves every edge and gradient by half a line. The
other points differ in their camera, their phase or both.
15_level_exit (the AREA01 arrival, measured at the GSFRAME merge with the
AREA01 steps on main): the original's buffer there holds the transition
fade over AREA01's world, which the port draws as the overlay pass over a
field that already holds the world, so the field alone matches nowhere
while the presented frame matches on 98.57 % of the pixels. That AREA01's
world itself draws in the field is shown by the level-2 phases (a01_00 ..
a01_02, a01_s0 / s3 / s4 / s6 PASS with the GS frame; a field captured at
a01_arrival + 420 shows the tunnel, the crates and the fire). The AREA11
numbers above were re-measured at the merge and are unchanged.
FLOORS in the tool are these "after" fractions rounded down to 0.1
percentage point (FLOORS_GPU keeps the Metal ones).

**Step DOF (2026-10-09): 001DDE10's depth-of-field pass drawn** (CHAIN_PAGE.md
section 6.2; section 9). Full mode, the same port runs and alignment as
above, the presented field (exact pixels of 114,688; mean channel error;
per-pixel p50 / p90 / p99); "before" is the port at the merge base
a345d9a, "after" this step; relative to v2.6.3's software GS (the fb2
frames hold the original's own pass):

| point | camera | phase | before | after | pixels the pass changed | of them now exact / no longer exact |
|---|---|---|---|---|---|---|
| 14_roger_encounter | exact | same | 99,985 (87.18 %; 0.97; 0/1/28) | **105,836 (92.28 %; 0.89; 0/0/28)** | 6,686 | 5,954 / 103 |
| 13_east_tower | not exact | same | 64,137 (55.92 %; 2.60; 0/8/16) | **71,609 (62.44 %; 2.35; 0/7/14)** | 18,772 | 7,707 / 235 |
| 10_cage_roof_roger | exact | other | 18,303 (15.96 %; 3.33; 2/10/32) | 21,490 (18.74 %; 3.18; 1/9/32) | 20,990 | 4,225 / 1,038 |
| 11_crevice_prompt | not exact | other | 6,281 (5.48 %; 6.66) | 6,330 (5.52 %; 6.59) | | |
| 08_truck_crossing | not exact | other | 3,602 (3.14 %; 7.31) | 3,605 (3.14 %; 7.31) | | |
| 12_crevice_jump | not exact | other | 2,827 (2.46 %; 6.84) | 2,827 (2.46 %; 6.84) | 0 | |
| first_control | not exact (eye) | other | 1,125 (0.98 %; 18.84) | 1,118 (0.97 %; 18.77) | | |
| 15_level_exit | exact | same | 113,053 (98.57 %; 0.95) | 113,053 (98.57 %; 0.95) | | |

At 14 the top-left region the GSFRAME text above left untraced (160 x 70
pixels, the sky above the hill): exact 5,347 -> 10,472, off by 1 2,897 ->
307, by 2 1,671 -> 78, by 3 794 -> 40, by more (most of it the snow,
rand()) 491 -> 303; its mean signed error +0.80 -> +0.05. 5,670 of the
5,954 pixels that became exact at 14 lie there: the soft far background
was the pass. At 12 the pass changed no pixel at that tick (the camera
looks down onto the snow field, no sky in view). These numbers judge the
whole field; FLOORS rose to the "after" fractions rounded down (10 0.187,
11 0.055, 13 0.624, 14 0.922). The pass's own pixels were compared with
the fork capture of it the next day (section 7, `test_dof_pass_reference`).

**The pass's conformance step (2026-10-10).** The row rule of 3.4 (a UV
sprite's row coordinate accumulated in binary32), which makes the pass
bit-exact on the 7 captured frames, changes these points as follows (full
mode, the same alignment; exact pixels of 114,688): 14 105,836 -> 105,973
(92.40 %; mean channel error 0.89; all 137 in the sky region above the
hill: 10,472 -> 10,609 of its 11,200 pixels exact, off by 1 307 -> 183, by
2 78 -> 65, by 3 40 -> 40, by more, the snow, 303 -> 303); 13 71,609 ->
71,794 (62.60 %); 10 21,490 -> 21,696 (18.92 %); 11 6,330 -> 6,325 (5.51 %);
first control 1,118 -> 1,117 (0.97 %); 08 3,605, 12 2,827 and 15 113,053
unchanged. At 10, 11 and first control the port draws the other field
phase and at 11 and first control the camera differs, so a pixel there can
move either way. FLOORS rose to 10 0.189, 13 0.625, 14 0.924.

### 10.3 The fork's fb2 points (the port switch, 2026-10-10)

The fork is the pixel reference (the user's decision of 2026-10-09; 1b F1).
`tools/test_fb2_pixels.py` reads the fork's 19 points
(`build/fork_refs/pixels/fb2`) and route (`build/fork_refs/s87/route`) by
default, with `FIRST_CONTROL_COUNTER` 3301 (the fork's counters are 784 lower
from first control on); `EM_REFERENCE=v263` reads the 2.6.3 ones (LEVEL_SMOKE.md
"References: fork"). 16 of the 19 fork fields equal v2.6.3's bit for bit
(the decomp's fb2 manifest), among them 6 of the 8 compared points; the
two others differ in their field phase only (the decomp's cause: v2.6.3's
post-load hitches put those fields on the other half line; the fork's, with
no hitch, are the reproducible ones).

Full mode, the same port build and alignment for both references (exact
pixels of 114,688 of the presented GS field):

| point | against v2.6.3 | against the fork | the fork's field |
|---|---|---|---|
| first_control | 1,117 (0.97 %) | 1,117 (0.97 %) | equal to v2.6.3's |
| 08_truck_crossing | 3,605 (3.14 %) | **3,739 (3.26 %)** | OFY 1936.0, v2.6.3's 1936.5: the fork's is the port's phase |
| 10_cage_roof_roger | 21,696 (18.92 %) | 21,696 (18.92 %) | equal |
| 11_crevice_prompt | 6,325 (5.51 %) | 6,325 (5.51 %) | equal |
| 12_crevice_jump | 2,827 (2.46 %) | 2,827 (2.46 %) | equal |
| 13_east_tower | 71,794 (62.60 %) | 71,794 (62.60 %) | equal |
| 14_roger_encounter | 105,973 (92.40 %) | 105,973 (92.40 %) | equal |
| 15_level_exit | 113,053 (98.57 %) | **20,673 (18.03 %)** | OFY 1936.5, v2.6.3's and the port's 1936.0 |

FLOORS on the fork: those of 10.1, with 08 raised to 0.032.
**Finding (open): 15_level_exit's field phase.** The fork's AREA01 arrival
field (s1, counter 15788) is drawn with OFY 1936.5 in buffer 0x0; the port
draws the same buffer with OFY 1936.0, as v2.6.3's recording did after its
two extra post-load vsyncs. Every line is half a line off, so 18.03 % of the
pixels are exact; the draw and Z buffers and the rand() state of the fork's
point equal v2.6.3's. The floor stays at 0.985, so `EM_TEST_FULL=1` failed
there on the fork until the like-for-like comparison (10.4); it is not lowered. The original's phase at a point
follows the vsyncs its loads took (an emulator property, 1b F1 (d)), so the
cause in the port (its D_00810E88 at the arrival: the field bit after a
load at host speed) needs tracing before anything changes; the same open
question as the phase notes of 10.1.

**Re-measured with the scissor rule and the field phases (2026-10-10,
second stage of the switch; FIRST_LEVEL_AUDIT.md 1b F1 (b), (c)).** Full
mode on port main against the fork, after part G (section 3.8): every
number of the table above is unchanged (first control 1,117, 08 3,739,
10 21,696, 11 6,325, 12 2,827, 13 71,794, 14 105,973, 15 20,673 exact
pixels), so FLOORS stay as they are and `EM_TEST_FULL=1` still failed at
15_level_exit (18.03 % against its floor 0.985; green since 10.4). The scissor rule moves no
pixel of these frames: the model already drew the in-scissor pixels of a
line starting past the scissor, and none of the fork's 19 fields differs
from v2.6.3's on row 223 alone.

The field phase per compared point (the port's field against the fork's
at s1; the harness's `field_phase`):

| point | the fork's field (FBP, OFY) | the port's | phase |
|---|---|---|---|
| first_control | 0x0, 1936.0 | 0x38, 1936.5 | other |
| 08_truck_crossing | 0x0, 1936.0 | 0x0, 1936.0 | same (v2.6.3's OFY was 1936.5) |
| 10_cage_roof_roger | 0x0, 1936.0 | 0x38, 1936.5 | other |
| 11_crevice_prompt | 0x38, 1936.5 | 0x0, 1936.0 | other |
| 12_crevice_jump | 0x0, 1936.0 | 0x38, 1936.5 | other |
| 13_east_tower | 0x0, 1936.0 | 0x0, 1936.0 | same |
| 14_roger_encounter | 0x38, 1936.5 | 0x38, 1936.5 | same |
| 15_level_exit | 0x0, 1936.5 | 0x0, 1936.0 | the buffer the same, the half line other |

No same-phase original existed for the "other" points when this was
written: the fb2 sets hold only the displayed field of s1 and the drawing
buffer of s0, and the original alternates both buffer and half line every
iteration as the port does, so s0 is on the other phase from the port's s0
too. A same-phase reference needed a fork capture whose run reaches the
point one vsync (or one iteration) apart; the decomp recorded those the
same day (10.4). By the game's rule (decomp
PCSX2_FORK_GS_DIFF.md 5.1) the buffer follows the iteration count and the
half line the vsync count, and at a load both follow the disc's timing,
which the port does not reproduce (host speed, CLAUDE.md); 15's half line
is the clearest case: the fork's AREA01 load took 8 frames more than
v2.6.3's, and v2.6.3's field matched the port's by its post-load hitch.
Corrected 2026-10-16 (10.4, "The field clock"): outside movies every
iteration takes one vblank, loads included, so a load of another length
moves the buffer index (and the half line with it) of a given tick but
never their relation; only a movie, which takes its own number of vblanks
inside one iteration, sets the relation, from the D_00810E80 it is entered
on. v2.6.3's post-load hitches were emulator timing.

### 10.4 The like-for-like original per point (2026-10-10)

The decomp re-recorded the "other" points on the port's field phase
(`build/fork_refs/pixels/fb2_phase/<point>` with a manifest; decomp
tools/fb2_phase_refs.py, PCSX2_FORK.md): a cold-boot variant whose title
presses come 4 ticks later reaches first control with every compared span
of the original's state equal (rand() and the player clock included) one
iteration and one vsync off the canonical boot, and the canonical chain
replayed from it equals the canonical rows on every field but the counter
and the phase. So first control, 10, 11 and 12 exist as the same game state
drawn in the port's buffer and half line. For 15_level_exit no original
run reaches the port's phase (below); the re-recording there has the port's
half line (OFY 1936.0) in the other buffer (0x38), and the decomp's check
(the same tick and half line drawn in 0x0 and in 0x38 at points 10 and 12:
displayed, draw and Z bit-exact) shows the buffer's address alone moves no
pixel (checked in AREA11; for AREA01 an inference).

`tools/test_fb2_pixels.py` now compares each point's port field with the
like-for-like original and prints which (`reference` in result.json):
the primary point when its buffer and OFY at s1 are the port field's; the
`fb2_phase` point when they are not and it is on the port's phase ("same
phase"); the `fb2_phase` point with the port's OFY and the other buffer
("same half line, other buffer", only with the decomp's buffer check in
the manifest). The harness itself checks that the re-recording's three
capture rows (s0..s2) equal the primary's on every field but the phase,
time and provenance ones, and that the manifest records the same rand()
state at s2; the game-state facts (s1, the recorded snapshot, the route
row, the camera check) stay the primary's. EM_REFERENCE=v263 has no
same-phase set and compares the primary, saying so; the GPU renderer has
no field phase and samples at the primary's OFY, as before.

The phase difference itself is reported separately, as a timing item
(`fb2 pixels: timing:` lines, `timing` in summary.json): the buffer
follows the iteration count and the half line the vsync count, and at a
load both follow the disc's timing, which the port runs at host speed (the
user's policy, CLAUDE.md; FIRST_LEVEL_AUDIT.md item 2, 1b F1). It is not
asserted.

Full mode on port main 750b40f against the fork (exact pixels of 114,688,
the presented GS field):

| point | original compared | exact (like for like) | against the primary (10.3) |
|---|---|---|---|
| first_control | same phase (0x38, 1936.5) | **1,178 (1.03 %)** | 1,117 (0.97 %) |
| 08_truck_crossing | primary (0x0, 1936.0) | 3,739 (3.26 %) | the same |
| 10_cage_roof_roger | same phase (0x38, 1936.5) | **109,496 (95.47 %)** | 21,696 (18.92 %) |
| 11_crevice_prompt | same phase (0x0, 1936.0) | **11,295 (9.85 %)** | 6,325 (5.51 %) |
| 12_crevice_jump | same phase (0x38, 1936.5) | **2,983 (2.60 %)** | 2,827 (2.46 %) |
| 13_east_tower | primary (0x0, 1936.0) | 71,794 (62.60 %) | the same |
| 14_roger_encounter | primary (0x38, 1936.5) | 105,973 (92.40 %) | the same |
| 15_level_exit | same half line, other buffer (0x38, 1936.0) | **113,053 (98.57 %)** | 20,673 (18.03 %) |

At 10 (camera exact) the half line was nearly all of the difference: the
field alone (without the overlay pass) is 68.21 % exact and the presented
frame 95.47 % (mean channel error 0.40, p90 0). At 15 the number is the
one measured against v2.6.3's field (which had the port's half line), so
`EM_TEST_FULL=1` passes again. FLOORS (fork) rise to first control 0.010,
10 0.954, 11 0.098, 12 0.026; 08, 13, 14 and 15 keep theirs.

**Finding (closed 2026-10-16): the field after Roger's departure FMV.**
It read: the port keeps one relation between the buffer index and the field
bit (em_frame.c step P set the field to D_00810E80), while the original
inverts it at the departure FMV "from all four entry phases the decomp
tried". The decomp read the code (decomp FINDINGS.md "The field D_00810E88
across the main loop, movies and empty lists"; fork probes
`build/fork_refs/probes_1016/movie_end/` and `newgame/`): every movie ends
on a field-1 vblank at host speed, so the relation after it follows the
D_00810E80 it was entered on. The four chains fit that rule (canonical, d7
and d8 entered on 0 and left equal; d4 entered on 1 and left equal only
because the emulator's teardown RPC returned a field late, IOP timing).
"The FMV leaves index == field from every entry" was emulator timing, not a
rule. The port now runs the code's field model (below), and the harness's
timing line for 15 says which entry the port and the fork had.

**The field clock (2026-10-16, step "Finish the code-exact field model and
field-paced movies").** What the port does now, from the decomp's C:
- `em_frame_step` delivers one vblank at its top and toggles D_00810E88
  there (the vblank handler 0x1AB140 latches the GS field, which alternates
  at every vblank); the start-up's wait for an odd field (0x1AAEFC) makes
  the first loop top (D_00810E80, D_00810E88) = (0, 1). Step P reads the
  field of its step's vblank; nothing sets it from D_00810E80 any more.
- The blocking movie 00203350 runs on that clock (`em_movie_field.h`, one
  vblank per step, the decoder, the ring and the sound at host speed): two
  opening waits, the gate 002061B0(1) on the first field-0 vblank, each
  picture a field-0 and a field-1 send (00206030), the end stall, the play
  loop's end in the vblank of the last field-1 send, two closing waits
  (fields 0 and 1). So the movie iteration's P reads field 1 and the
  relation after it follows the D_00810E80 it was entered on: 1 keeps
  D_00810E88 = 1 − D_00810E80, 0 makes them equal.
- The movie's pictures come out of the decoder one by one when their
  field-0 half is sent, and its PCM through the sound driver's
  PCM input path (IOP_STREAM.md "The PCM input path"); no host player and no host clock
  (FIRST_LEVEL_EXIT.md section 7).

Which relation a game has is set by the player's own title timing: the
New Game movie's iteration has whatever D_00810E80 the CROSS's tick gives.
Both outcomes are original. The fixtures press the CROSS at title menu tick
15 (STARTUP.md), which enters the New Game movie on D_00810E80 = 1, as the
canonical fork run does (probes_1016/newgame/d0), so AREA11 is drawn in the
reference recordings' relation. The main-line smoke asserts that entry, and
`tools/test_movie_field_live.py` (in `make test-movie-field`) plays the New
Game movie from both entries (the CROSS at 15 and at 16) and checks every
loop top against the rule derived from the start-up's (0, 1); the old rule
(step P sets field = D_00810E80) fails it. Roger's departure movie E001 is
then entered on 1 in the port (13,640 iterations after the New Game movie,
an even number at host speed) and on 0 in the canonical fork run (an odd
number: its loads take emulated time), so after E001 the port keeps
D_00810E88 = 1 − D_00810E80 where the fork's route 15 rows 442..809 have
them equal. That is the code's rule applied to each run's own entry, not a
difference of logic; the level smoke checks the port's relation on every
loop top against the rule (its backing: the fork's d0 New Game rows and
route 15's rows after E001).

**The movie iteration's own sample (2026-10-16, the timing follow-ups of
the demo_level_1017 video).** With the PS2 disc-drive timing switch on, the
port enters E001 on D_00810E80 = 0, as the canonical fork run (counter
15200 in the demo run), and the relation changes there. The level smoke's
step-W check (`check_render_context`) failed on that iteration because its
`field_rule_port` gave the movie iteration itself the new relation. The
tick log's `rctx` is written at the end of the scene task 001ACEC0, which
runs in step E: after step B (001D1AE0(D_00810E80) stores +0x9C) and
before the movie (step M), P and W (001D2580(D_00810E88), the only writer
of +0x98). So the sampled pair is (+0x98, +0x9C) = (W(n-1)'s field, B(n)'s
slot), the iteration's loop top (D_00810E88, D_00810E80), in the movie
iteration too: the old relation. The original agrees (the fork's
`probes_1016/movie_end/canon`: at counter 15418, E001's iteration, B's a0
is 0 while +0x98 still holds 1; at 15419 B's a0 = 1 with +0x98 = 1, equal;
route 15's rows: opposite through the movie row 441, equal from 442). The
checker now gives a movie iteration its loop top's relation and the new one
from the next tick (as `tools/test_movie_field_live.py` already did), and
asserts on every tick that the pair equals the loop top's (D_00810E88,
D_00810E80). `make test-level-smoke-ps2-drive` now plays through the
AREA01 arrival (a01_arrival), so the switch's E001 entry on 0 is checked by
a make target.

With the press at 15 every point's port field flips its phase. The decomp
recorded the d4 chain's points 08, 13 and 14 on that phase
(`build/fork_refs/pixels/fb2_phase_d4b_1016`, its manifest with
`port_phase` press15: rows and rand() state equal to the primary's), and the
harness searches both same-phase sets (FB2_PHASE_SETS). Full mode, port with
this step, against the fork (exact pixels of 114,688, the presented field):

| point | original compared | exact | floor |
|---|---|---|---|
| first_control | primary (0x0, 1936.0) | 1,096 (0.96 %) | 1,096 / 114,688 (user decision, reset) |
| 08_truck_crossing | same phase, d4b (0x38, 1936.5) | 3,702 (3.23 %) | 0.032 |
| 10_cage_roof_roger | primary (0x0, 1936.0) | 109,547 (95.52 %) | 0.954 |
| 11_crevice_prompt | primary (0x38, 1936.5) | 11,225 (9.79 %) | 11,225 / 114,688 (user decision, reset) |
| 12_crevice_jump | primary (0x0, 1936.0) | 3,003 (2.62 %) | 0.026 |
| 13_east_tower | same phase, d4b (0x38, 1936.5) | 72,111 (62.88 %) | 0.625 |
| 14_roger_encounter | same phase, d4b (0x0, 1936.0) | 105,947 (92.38 %) | 105,947 / 114,688 (user decision, reset from 0.924) |
| 15_level_exit | same half line, other buffer: primary (0x0, 1936.5) | **114,672 (99.99 %)** | 0.999 (raised from 0.985) |

first_control and 11 now compare with the main fork recordings at the same
phase instead of the d4 re-recordings (1.03 % and 9.85 % before); the user
reset their floors to these measurements on 2026-10-16 ("Reset those two");
the printed 0.96 % and 9.79 % round up, so the floors are the exact pixel
counts.

**14_roger_encounter: 26 pixels below its old floor (floor reset by the user, 2026-10-16).**
Against the primary at its phase (port HEAD 92786d2, the old rule, the
port drawing (0x38, 1936.5)) the port's frame had 8,715 differing pixels;
against the d4 re-recording at the new phase (0x0, 1936.0) it has 8,741.
Split (measured on the two harness runs' images, the fan box x 225..424, y
0..139): the fan box 7,701 in both (the fans' phase follows the
navigation, FIRST_LEVEL_AUDIT.md 1b item 12); outside it 1,014 against
1,040, of which near a snow flake 341 against 451 and elsewhere 673 against
589. Fork against fork: the d4 re-recording and the primary hold the same
game state (capture rows equal on every field but the phase, rand() equal at
s2; the fan blades at the same angle) and cannot be compared pixel for
pixel across half lines: where the d4 field's rows r and r + 1 are equal,
the primary's row r (sampled half a row between them) equals them on only
57.3 % of the pixels (the port's two frames: 59.7 %). So the reference does
not explain the loss: it is the port's snow (its rand() stream, RAND_ORDER.md)
drawn on the other half line, which costs 110 pixels near the flakes and
gains 84 elsewhere. On that evidence the user reset the floor from 0.924
to the measured count, 105,947 / 114,688 exact pixels (decision of
2026-10-16, "Yes, reset it"), set as an exact count like first_control's
(1,096) and 11's (11,225): the 26 pixels are the port's known snow
difference landing on the other half line, not a reference or field
error. The snow's own fix (the rand() order work, RAND_ORDER.md) stays
open and should raise 14 again.

**15_level_exit: the area title (fixed).** With the press at 15 the port draws
15 on (0x38, 1936.5), where the AREA01 title ("UNDERGROUND TUNNEL") came
out one row lower and brighter (240 against the original's 225) than the
primary. The cause was the overlay pass, not the field: the port drew the
message glyph strips (001CC3B0's sprite passes) as host quads in 448-line
canvas units, sampled wherever the host pixel centre fell, so (1) the
half line never moved their texture rows (the GS samples a half-line field
half a line lower in the sprite: odd texel rows of the 2-texels-per-row
tall font on 1936.5, even ones on 1936.0, and the host's sample sat on a
texel edge on either), (2) a strip whose U span is one texel wider than its
pixel span (228 over 227 here) drifted by a texel from mid-strip on, and
(3) the ink was the sheet's white instead of the CLUT's grey 240: 001CC8A0
expands an ink bit to texel index 15, and the strip's CLUT (CBP 0x1B67) is
001CCB10's ramp (byte-matched), entry n = n x 0x101010 with alpha 0x80.
Now each sprite pass goes to `em_gfx_overlay_glyph_gs` (em_gfx.h), which
draws it as the GS does: per field pixel, the sample at the integer point
of its row under the field's draw offset (the line the overlay pass is
placed at), the sprite's coverage, U and V as the floor of their exact
values in 1/16 texel (3.4's column and row rules; the rows' gradient is
dyadic), the CLUT's colour. Result: 112,960 → 114,672 exact pixels (the
title exact; the 16 left are elsewhere, at most 1 off). At HEAD the title
was off on the whole-line field too (113,053, rows 19..25 against 20..26).
The skewed strips (markup tag 3, a triangle strip) keep the host quad; no
fb2 point shows one.

**The end-of-movie stall: two measured constants.** `k_movies` in
em_frontend.c gives each movie `feed_end` (the vblanks from the gate to the
one whose period ends the first feed loop: E900 9,618, E001 4,731) and
`held` (2: the stream's last coded picture and the reference before it come
out of the decoder only after 00206BF0 pushes its 4 bytes). They are the
fork's measurements, not derived: decomp `build/fork_refs/probes_1016/
movie_end/canon` and `d4` (E001: gate 458 / 5189 and 457 / 5188, the feed
loop's end 4,731 vblanks after the gate in both) and `newgame/d0` (E900:
gate 289, end 9,907: 9,618). AREA00's switch movie E006S1 (selector 2,
2026-10-20): decomp `build/fork_refs/probes_1020_e006s1/a00_08`, the
recorded route_a00 beat a00_08 replayed from its source state with the same
probes (its 363 rows equal to the recording's): 741 field-0 / field-1
pairs, none repeated; the gate 372 (002036E0's entry 359, the first wait's
field 0), the feed loop's end 1,976 (`feed_end` 1,604), the last regular
field-1 send 1,851, the 2 held pictures sent from 1,978 (a 127-vblank stall,
D_007A55F8 125), the play loop's end 1,981 and the closing waits' fields 0
and 1 (1,982, 1,983); `tests/movie_field_test.c` holds all of them. Why they depend on neither the disc nor the
IPU: the feed loop's last bytes are the trailing sound, which the IOP's
rings take only as the SPU2 plays it at 48 kHz (the same at host speed),
and the count starts at the gate, after the opening's set-up, so the disc
and IPU time before it does not enter it. Two runs of different set-up
(canon and d4) give the same 4,731. The inference rests on the IOP side
that reports the play position, which is not translated. Open item: derive both from the
stream itself (its interleave of video and sound packs and the IOP ring
sizes) instead of the measurement. The fork's E001 iteration takes 4,752
vblanks against the port's 4,740: its 12 more are before the gate, the
emulated disc and IOP set-up of the opening (from the gate to the end both
take 4,735); likewise 21 vblanks between 002036E0's entry and the gate's
call in the New Game movie. They are not reproduced (host speed). In E007 and E010 the teardown's
stream stop (00203C90's loop on 00113CD0) takes one field more as well. The split between
code and disc time: SOUND_SECOND_HALF.md 5 item 13 (lane SOUND-9, 2026-12-07).

**The START skip.** 002036E0 honours START once the decoder's picture count
(D_002DF740 +8) is 11 (`EM_MOVIE_FIELD_SKIP_COUNT`); pictures 0..11 show.
The fork run with START held from the driver's entry, as the comparison
video does (decomp `probes_1016/skip/d0_start_1016c`, its
`tools/probe_skip.py`), shows the same: 12 pairs of sends, the play loop's
end at gate + 25, the return at gate + 27 on field 1, and the six loop tops
after it equal to the port's in D_00810E80 / D_00810E88, 0x70003B8C..93 and
D_00810700..702 (`tools/test_movie_skip_reference.py`). Its 00206B70 call
came at gate + 22 (the port's request at gate + 19): the feed loop tests
the pad between reads that run at emulated disc speed; the outcome is the
same.

### 10.2 Frame cost

The GS frame runs on worker threads while the main thread builds the next
tick (section 9, "Pipelining"). Measured on this M1 Pro (8 performance and
2 efficiency cores, 7 workers) on a quiet machine (load average 4.6 to 6.0),
EM_FRAME_TIMING over newgame-control, two runs at the final code and one
with EM_GPU_RENDERER=1 for comparison (2026-10-03, after the review fix):
- **The load veil's 54 list frames** (the New Game's veil, section 9): 0.20
  to 4.17 ms of wall time per tick (mean 1.95), main thread the same; the
  busiest worker 3.4 ms of CPU per frame (max 4.0). The GPU renderer: 0.76
  to 0.84 ms. Before the fix the recorder marked the veil's buffer once per
  primitive (each mark 1,792 address computations, then a scan of all
  16,384 blocks), which took 20.4 to 21.7 ms of main-thread CPU per veil
  tick, every one over the period (the veil ran at about 41 Hz); the first
  GSFRAME measurement below left the veil ticks out.
- **The in-level ticks before first control** (1,395 after the first): wall
  5.3 to 13.0 ms (mean 8.0 / 8.1, p99 11.8 / 12.1), none over the period;
  the busiest worker 6.4 / 6.6 ms of CPU per frame (p95 7.8 / 8.8).
- **Ticks over the period, both renderers:** the start-up step (110 to 123
  ms), one host step of the title / menu path (17 to 33 ms of wall time at
  under 6 ms of CPU), the step of the veil that runs the area load (75 ms;
  GPU 87 ms; the loader at host speed) and the first two in-level ticks
  (GS 25.3 / 25.9 and 17.4 / 18.8 ms; GPU 23.6 and 26.5 ms: the level's
  first ticks' tasks, which vary from run to run on both renderers; the
  first GS frame's worker time is 16.9 to 17.1 ms, its texture residency
  checks about 2.6 ms of main-thread time). None of these comes from the
  GS frame alone; every other tick is under the 16.68 ms period.
- **Re-measured at the merge onto main (2026-10-08, load average 5 to 7,
  the same method):** two runs, then one with EM_GPU_RENDERER=1. The veil
  ticks 0.18 to 6.16 ms (mean 1.0 / 1.2); the last 1,300 ticks (in level)
  wall mean 8.14 / 8.15 ms, p99 12.08, max 12.90 (GPU 8.21, p99 11.60); the
  busiest worker mean 6.4 ms (p95 8.0). Over the period: the start-up, the
  area-load step (112 / 115 ms; GPU 109) and the first two or three
  in-level ticks (17.5 to 19.4 ms; GPU 26.9 / 17.3), plus once a title
  host step (16.8 ms); 4 to 6 of 2,997 steps, as on the GPU (5 of 2,996).
- **The wall time depends on free cores for the workers** (review 2):
  under heavier load (load average about 10, newgame-control) 78 of 2,992
  steps were over the period on wall time while the main thread used 7.5
  to 12 ms of CPU on those in-level ticks and the busiest worker about 7.4
  ms on average (22.6 ms at most); the main-thread CPU was over on only 3
  steps (the start-up, the area-load step at 71.6 ms, the first in-level
  tick at 18.7 ms). The quiet-machine numbers above are the ones the
  period is judged by.
- **AREA01 (level 2), measured at the merge:** the level smoke's binary
  run to a01_00 without its logs (EM_STARTUP_TEST=newgame-level,
  EM_LEVEL_SMOKE_UNTIL=a01_00, the prepared pads), the last 840 ticks: the
  main thread takes 13.6 ms of CPU per tick on both renderers (AREA01's
  own tick, not the GS frame); with the GS frame the wall mean is 14.23 ms
  (p99 19.2, max 20.9) and 65 of the 840 ticks are over the period, the
  busiest worker 10.2 ms on average (17.7 at most); with the GPU renderer
  13.58 ms and none over. AREA01's main-thread cost leaves the workers
  less room; it is level-2 work (not in this step's first-level contract).
- Slower hosts are not measured.
- **Step DOF (2026-10-09): 001DDE10's depth-of-field pass drawn.** The pass
  is four copies of the field into 256x256 (65,536 pixels each) and four
  full-field blends (114,688 each): 720,896 bilinear pixel evaluations a
  frame, and 8 worker barriers. Offline (one EmGs, the pass's register
  writes over a random field and Z buffer, best of 30): 24.5 ms a pass,
  about 34 ns a pixel. A scratch variant of the model with the sprite's
  per-column U precomputed draws the same bytes in 22.9 ms; on that
  variant nearest sampling takes 13.9 ms and an untextured pass 10.6 ms,
  so the bilinear sampling (four texel address computations and fetches)
  is about 54 % of the cost and the rest of the pixel path (the frame and
  Z addresses and reads, the tests, the blend) 46 %. Live,
  EM_FRAME_TIMING over newgame-control, two runs of the merge
  base (a345d9a) and two of this step interleaved, the last 1,300 ticks
  (in level), on a **heavily loaded** machine (load average 10 to 16: a
  PCSX2 capture and other jobs ran beside it; no quiet machine was
  available in this step): the busiest worker's CPU per frame 7.59 / 8.02
  ms -> 11.47 / 11.43 ms (+3.9 ms, +50 %; p95 9.83 / 10.52 -> 13.98 /
  14.33); the GS frame's wall time 16.78 / 19.25 -> 19.35 / 22.24 ms; the
  tick's wall time 8.90 / 13.24 -> 16.91 / 18.07 ms, with 56 / 340 -> 740 /
  652 of the 1,300 ticks over the period; the main thread's CPU unchanged
  (8.4 to 8.7 ms). Under that load the frame no longer fits the period;
  from the quiet-machine figures above (the busiest worker 6.4 ms) and the
  +3.9 ms the pass adds, a quiet M1 Pro should stay under it (about 10 to
  11 ms), but that is an estimate, to be re-measured on a quiet machine.
  The GPU renderer (EM_GPU_RENDERER=1, which walks over the pass) is
  unchanged. A cheaper exact path for large UV sprites (the texel, frame
  and Z addresses split into per-column and per-row parts; the page / block
  / column tables of PSMCT32 and PSMZ32 are separable) is the obvious next
  saving; precomputing the sprite's per-column U alone saves 6 % of the
  pass (above). Neither is applied in this step (the per-column U is since
  2026-10-11, below).
- **Re-measured at the merge onto main (2026-10-10, port main after the
  conformance step's binary32 row accumulation):** the same method, six
  newgame-control runs interleaved, the pass build (main) against a scratch
  build of fc986dc (main just before the merge, which walks over the pass),
  the last 1,300 ticks (in level), with the machine's load average (1 min)
  at each run's start / end. The machine was **busy** (load 12 to 22 on 10
  cores: another track's PCSX2 fork run and builds beside it); no quiet
  window came, so these are the best figures available. Run order and
  load: pass 11.9 -> 12.6, without 12.6 -> 11.7, pass 11.7 -> 13.1,
  without 13.1 -> 21.3 (a load spike: worker 8.07 ms, 419 ticks over; not
  used), without 21.7 -> 15.9, pass 15.9 -> 15.7. Without the pass: the
  busiest worker 6.60 / 6.64 ms of CPU per frame (p95 8.62 / 8.34), the
  tick's wall mean 8.20 / 8.24 ms (p99 12.21 / 12.15), 1 / 2 of 1,300
  ticks over the period. With the pass, the two runs at load 12 to 13: the
  busiest worker 10.23 / 10.16 ms (p95 12.29 / 12.61, max 14.94 / 14.74),
  the tick's wall mean 8.62 / 8.71 ms (p99 14.53 / 18.07), 2 / 21 of 1,300
  ticks over the period; the run at load 16: 11.01 ms, 120 ticks
  over. The pass adds about 3.6 ms of the busiest worker's CPU per frame
  (+55 %); the main thread's CPU per tick is unchanged (8.16 to 8.54 ms).
  At load about 12 the frame fits the period on all but 2 to 21 ticks; the
  estimate above for a quiet machine (busiest worker about 10 ms, under the
  16.68 ms period) agrees with these runs, but a quiet-machine run is
  still not made.
- **Floating-point contraction pinned off (2026-10-11, PERFORMANCE.md
  "Progress" P1).** Before the pin, Apple clang fused 13 multiply-adds in
  the model's double arithmetic on arm64: the STQ sprite's S / T
  interpolation, the triangle's Z row start and in-row Z, and the STQ
  barycentric weights and sums. A baseline x86-64 build cannot fuse at all.
  Every build now passes -ffp-contract=off, so each of these expressions
  rounds its product and its sum separately, as written, on every host.
  uv_axis_settled's explicit fmaf() stays: it is strict mode's test of a
  fused start. Both forms pass the whole GS proof set with EM_TEST_FULL=1
  with identical results, and the 8 fb2 frames are pixel-identical between
  them, so no reference tells the two forms apart; the unfused form is the
  portable one. Cost, measured with one worker: the GS frame 52.1 -> 53.1 ms
  of CPU in the cinematic (+2 %). At 7 workers the change was within the
  machine-load noise.
- **Windowed presentation (2026-10-11, PERFORMANCE.md "Progress" P2).** All
  figures above are headless. Windowed on this Mac's 120 Hz built-in
  display (3 drawables, display sync on), the demo replay paced at 59.94 Hz:
  - Before the fix, each step was blocked in nextDrawable for 2.52 ms
    (cinematic), 1.97 (calm) and 5.47 (slide) on average, because the frame
    took its drawable at the start and a field frame held it for a tick.
    The slide's tick was 17.25 ms windowed against 13.40 ms headless.
  - The frame is now drawn offscreen and copied into a drawable taken at
    commit. The wait is 0.04 ms (max 0.07) and the slide's tick is 12.96 ms.
  - A windowed check read back every presented drawable: 1,800 of 1,800 are
    byte-identical to the offscreen frame.
- **Worker count and QoS (2026-10-11, PERFORMANCE.md "Progress" P3).** The
  default count on this M1 Pro fell from 7 to 6 (the performance cores less
  two), and the workers now run at USER_INTERACTIVE QoS. On a busy desktop
  (the quiet gate not always reached), headless and interleaved, the
  cinematic's tick improved from 14.86 to 13.46 ms (medians). Ticks over
  the period fell from 212 to 79 of 1,310, and in the slide from 44 to 18
  of 121. The frame's wall time beyond its busiest worker's CPU fell from
  2.7-4.8 ms to 0.7-1.9 ms in the cinematic. Windowed and paced, no tick of
  the new default's two runs went over the period (before: 46 and 8 in
  the cinematic and the calm on the quieter run). 8 workers is the worst
  setting measured. The bytes are unchanged (`make test-gs-world` runs the
  host default too).
- **Diagnostic digests gated (2026-10-11, PERFORMANCE.md "Progress" P4).**
  The live draw modules' FNV-1a / CRC-32 digests of what they drew (the
  chain page, the static world, the owner units, the effects' lanes and
  others) are now computed only for the scene tick log (EM_AREA_CHANGE_LOG,
  which every harness that checks them sets) or with EM_DIAG_DIGESTS=1
  (src/game/em_diag.h). Nothing drawn changes. The game thread's CPU per
  tick fell from 14.1 to 12.2 ms in AREA01 (the a01_00 beat; the same
  binary with EM_DIAG_DIGESTS=1 gives 14.1) and by 0.6 to 0.9 ms in AREA11
  (cinematic 8.61 -> 7.98, slide 8.93 -> 8.12). So the AREA01 figure of
  13.6 ms above included about 1.9 ms of digests. With the GS frame at 6
  workers AREA01's tick did not shorten: the busiest worker (15.1 to 18.3
  ms) sets it. On the GPU renderer, where the game thread is the tick,
  AREA01's tick fell from 13.7 to 11.8 ms.
- **Host floats in the VU1 page programs (2026-10-11, PERFORMANCE.md
  "Progress" P5).** The chain page's VU1 programs (the snow, sprite, flame,
  grid and AREA01 floor programs among them) now do their finite
  multiplies, adds and divides on the host FPU in the VU rounding
  environment (em_vu_host_lanes.h) instead of em_ee_float.h's integer
  arithmetic; a whole-program differential test shows the same words on
  every captured, synthetic and fuzzed MSCAL, and the GS proof set gives
  the same results. The game thread's CPU per tick fell by 1.1 ms in AREA01
  (the beat 12.2 -> 11.1) and by 1.4 to 1.5 ms in AREA11 (cinematic 7.9 ->
  6.5, slide 8.1 -> 6.6). The tick with the GS frame is unchanged on this
  Mac (the busiest worker sets it); on the GPU renderer AREA01's tick fell
  from 12.1 to 10.8 ms.
- **Per-column U in sprites (2026-10-11, PERFORMANCE.md "Progress" P6).**
  draw_sprite now computes a sprite's column coordinate U (UV: the
  floordiv64 interpolation; STQ: S at the column, then stq_div) once per
  column, by the same expression, on the first row the band draws, and
  each row reads it; V stays per row. The per-column variant measured
  under step DOF above is now the live code. The bytes are the same: the
  GS proof set gives P5's results, a 60,000-sprite random differential
  against the previous code (UV and STQ, 1, 3 and 8 bands) leaves equal
  local memory, and so does the DOF pass in all 8 captures (the 7 captured
  frames plus the repeat run of one, open_w0300_run1). Offline the
  DOF pass is 7.5 % cheaper (8 captures, best of 30: 170.6 -> 157.9 ms in
  all); with one worker the GS frame takes 51.5 instead of 53.6 ms of CPU
  in the cinematic. At 6 workers (idle 71-77 % before each run) the
  busiest worker fell 0.26 ms in the cinematic and calm, 0.57 ms in the
  slide (its tick 12.9 -> 12.3 ms) and 1.1 to 1.8 ms in AREA01's beat,
  fire and fire peak, where the workers set the tick: about half as many
  ticks over the period there, the fire peak at 93-95 % speed instead of
  80-86 %.
- **Trivial-state sprites filled directly (2026-10-11, PERFORMANCE.md
  "Progress" P7).** A sprite with no texture, no DATE, no Z test that
  compares (ZTE 0 or ZTST ALWAYS) and no active blend gives every pixel the
  same colour, alpha-test outcome, write mask and Z. draw_sprite now hands
  it to sprite_fill, which computes those once by plot()'s rules and writes
  the pixels in plot()'s order (the frame word before the Z word, rows top
  to bottom), counting what plot() counts. Every other state draws through
  plot(), whose source and compiled code are unchanged. In AREA11 these are
  the field's Z clear (one 512x224 sprite a frame that writes only Z), the
  full clears and the colour fills: 3.6 % of the GS CPU at 10.7 to 13.0 ns
  a pixel, now 1.2 to 2.6 ns. The bytes are the same: the GS proof set
  gives P6's results, and a 65,824-primitive random differential against
  the previous code (every state the fast path reads, frame and Z sharing
  memory, 1, 3 and 8 bands) leaves equal local memory. With one worker the
  GS frame takes 49.3-49.7 instead of 50.6 ms of CPU in the cinematic; at
  6 workers the busiest worker fell 0.26 to 0.30 ms in the cinematic, calm
  and slide. In AREA01 the change was inside the noise. 001DA290's alpha
  clear is a blended triangle strip whose Z test can fail, so it stays on
  plot().
- **The recorder's texture lookup hashed (2026-10-12, PERFORMANCE.md
  "Progress" P8).** `texture_entry` (one per textured primitive, on the
  game thread) kept its checked textures in a table it scanned linearly.
  Counters (EM_GS_TEX_COUNTERS=<file>) show about 12,000 lookups a frame
  over 338 to 348 entries in AREA11 and AREA01 (1.5 to 2.2 million
  compares), almost no misses after the first in-level frame, and the
  table's 1,024-entry end never reached. A 4,096-slot index keyed exactly
  as the scan (TEX0 without CLD, and CLAMP_1) now finds the same entry;
  the table, its order and its cap are unchanged. A self-check build ran
  both on the demo and the route to a01_00 (225.9 million lookups, no
  difference), `make test-gs-world` now also runs its frames past the
  table's end, and the GS proof set gives P7's results. The game thread's
  CPU per tick fell 0.5 to 0.9 ms (AREA11 cinematic 6.76 -> 6.07, AREA01
  beat 11.5 -> 10.6) on a busy machine; the GS workers, which set the
  tick in AREA11, are unchanged.
- **Build flags tried, none kept (2026-10-12, PERFORMANCE.md "Progress"
  P9).** With -ffp-contract=off kept, -O3, -flto and -mcpu=apple-a12 give
  the model's bytes unchanged: the raster, DOF-pass, GS memory and fog
  references with EM_TEST_FULL=1 give -O2's results, and every binary has
  only uv_axis_settled's one fused instruction. -mcpu=apple-m1 is already
  the macOS default (identical code). None shortened the tick: -O3 makes
  the DOF pass 0.8-1.7 % cheaper offline but the game thread about 0.3 ms
  slower per tick; LTO makes the game thread about 0.1 ms faster and the
  busiest worker about 0.2 ms slower. The build stays -O2.
- **The quick wins together (2026-10-12, PERFORMANCE.md "Progress"
  P10).** Every scene re-measured against the report's baseline
  (b9fd9f9, 7 workers) on today's main (6 workers), interleaved, with the
  quiet gate (70 % idle) held before every run. This is the quiet-machine
  run the step DOF bullets above asked for, with the pass drawn. Headless at
  the default count: the AREA11 cinematic's tick 12.1-12.5 -> 11.2-11.5 ms,
  ticks over the period 42-100 -> 2-5 of 1,310; the calm 0 and the slide
  0-1 of 121 over; the game thread 8.6-9.1 -> 5.8-6.1 ms. The busiest
  worker is unchanged at the default count (10.8-11.7 ms in AREA11), as six
  workers each draw more than seven; with one worker the GS frame is 3-4 %
  cheaper (cinematic 51.2-52.8 -> 49.5-50.5 ms, about 34 ns a plotted
  pixel). Windowed and paced, no AREA11 tick went over (before: 425, 20
  and 40). AREA01 still runs over: the fire peak's busiest worker 16.6-16.8
  ms, 90.6-93.3 % speed. With 3 workers (the iPhone proxy) AREA11 runs at
  79-88 % speed and AREA01 at 55-66 %.
- **The separable address tables (2026-10-12, PERFORMANCE.md "Progress"
  P11).** The frame, Z and texel addresses of the layouts the pixel path
  uses (CT32 / CT24 frames, Z32 / Z24, CT32 / T8 / T4 textures, CT32 CLUT
  loads) come from per-width row tables and column tables (section 2.0),
  with the same bytes (`make test-gs-swizzle`, part A, the proof set, a
  HEAD-against-M1 random differential). With one worker the GS frame takes
  41.3-42.1 instead of 49.2-49.9 ms of CPU (-15.7 %, about 28.5 ns a plotted
  pixel); every large class of the census is 10-24 % cheaper. At the
  default 6 workers the busiest worker fell 1.3-1.9 ms in AREA11 (cinematic
  10.9 -> 9.5 ms) and 2.1-2.7 ms in AREA01 (fire peak 16.5 -> 13.8-13.9
  ms); AREA01 runs at 98.8-99.8 % speed headless (9-36 ticks over per
  range). With 3 workers AREA11's cinematic and calm run at 97-99 % and
  AREA01 at 65-79 %.

- **The Z test and DATE before the texture sample (2026-10-12,
  PERFORMANCE.md "Progress" P12).** Counters (EM_GS_Z_COUNTERS=<file>)
  showed that 30-45 % of the texture samples (all bilinear) belonged to
  pixels the Z test then rejected. plot() now runs the Z test and DATE
  first (section 5.3), and the triangle loop computes a pixel's colour,
  fog and texel coordinates only after it passed. The bytes are the same:
  the GS proof set gives P11's results, and a 61,726-primitive random
  differential against the previous order (the texture aliasing the frame
  or Z in one primitive of six; 1, 3 and 8 bands) leaves equal local
  memory, with four negative controls caught. 32-49 % of the samples are no
  longer taken; offline the DOF pass is 30.8 % cheaper (8 captures, 127.2
  -> 88.0 ms). With one worker the GS frame takes 33.3 instead of 41.7-42.1
  ms of CPU in the cinematic (-20.5 %) and 33.6 instead of 46.7 in the
  slide; at the default 6 workers the busiest worker fell 1.6-2.1 ms in
  AREA11 (slide 10.0 -> 7.9 ms) and 2.0-2.4 ms in AREA01 (fire peak 13.7
  -> 11.8 ms), with at most one tick over per range. With 3 workers AREA11
  runs at 99.9-100 % speed and AREA01 at 79.6-93.7 %.

- **The decoded texture cache (2026-10-15, PERFORMANCE.md "Progress"
  P13).** CT32 textures and T8 / T4 textures with a CT32 CLUT are read
  from per-worker linear copies with the palette applied (section 4.8).
  The bytes are the same: the GS proof set gives P12's results (the fb2
  harness's level-exit presented frame reads 113,002 exact pixels instead
  of 113,053, and so does HEAD's own binary today, with byte-identical port
  images: the headless frame follows the display's backing scale, 960x720
  today as at P1, PERFORMANCE.md P2). A self-check build compared every cached texel of the demo and
  the route to a01_00 with memory (15.37 billion samples, 0 differences).
  A 235,424-primitive random differential with transfers, CLUT changes,
  render to texture and pokes (1, 3 and 8 bands) leaves equal local memory,
  with eight negative controls caught. The census's pixel cost fell 31.1 ->
  26.9 ns (-13.7 %); offline the DOF pass is 15.1 % cheaper (87.1 -> 74.0
  ms). With one worker the GS frame takes 28.5-28.7 instead of 32.7-33.4 ms
  of CPU in the cinematic and 43.5-43.8 instead of 54.5-55.3 at the AREA01
  fire peak. At the default 6 workers the busiest worker fell 0.3-0.55 ms
  in AREA11 and 1.0-1.8 ms in AREA01 (fire peak 11.7-11.9 -> 10.0 ms); no
  tick ran over, and AREA01's tick is now set by the game thread. With 3
  workers AREA11 runs at full speed (0-1 ticks over) and AREA01 at
  93.1-98.6 % (79.2-93.3 % before). Each worker holds at most 10.2 MiB of
  decoded texels in the first level.

- **The specialized span loops (2026-10-15, PERFORMANCE.md "Progress"
  P14).** The states that draw 85-87 % of the first level's pixels (the
  depth-of-field pass, the snow and fire sprites, the textured triangles,
  gsw_alpha_clear's strip) go through dedicated loops (section 5.4). The
  bytes are the same: the GS proof set gives P13's results; a live check
  (EM_GS_SPEC_CHECK=1: every primitive a loop took drawn by the generic path
  too and compared) found no difference over the demo at 6 and 3 workers
  and the route to a01_00 (1.12 billion primitives there); a
  241,116-primitive random differential (1, 3 and 8 bands) leaves equal
  local memory, with twelve negative controls caught. The census's pixel
  cost fell 26.8 -> 15.9 ns (-41 %); offline the DOF pass is 57 % cheaper
  (74.4 -> 32.0 ms). With one worker the GS frame takes 17.6 instead of
  29.2 ms of CPU in the cinematic and 25.2 instead of 44.3 at the AREA01
  fire peak. At the default 6 workers the busiest worker fell 1.9-2.1 ms in
  AREA11 (cinematic 7.9 -> 5.8 ms) and 2.8-3.5 ms in AREA01 (fire peak
  10.4 -> 6.9 ms); no tick ran over, and AREA01's tick stays the game
  thread's. With 3 workers (the iPhone proxy, not the device) every
  measured range runs at full speed with no tick over (AREA01 92.8-98.6 %
  before).
- **Parse once, bands from a queue (2026-10-15, PERFORMANCE.md "Progress"
  P15; every figure here headless on a quiet machine).** With more than one worker the frame is parsed once into a list
  of spans and drawn in bands of rows the workers take from a queue, a
  band still being drawn split for a worker that has none; the next
  frame's parse begins on the game's thread while it waits for the
  previous frame (section 9, "Workers and order"). The bytes are the
  same: the GS proof set gives P14's results (the fb2 level exit's
  presented frame 113,053 exact pixels with HEAD's binary too, byte-identical
  port images: the display's backing scale); part F also draws every
  capture packet through row-range bands; a 6,000-frame random
  differential through the world's API against HEAD's path (1, 3, 6 and
  8 workers, band settings, the early parse forced and off, and under
  the thread sanitizer) leaves equal memory, fields and counts; fifteen
  negative controls were caught, fourteen by the differential and the
  fifteenth (skipped spans' pages not stamped) by gs_world_test's stamp
  case. One worker draws directly (its GS
  frame 16.1-17.2 ms of CPU in the AREA11 cinematic and calm). With 3
  workers the AREA11 tick fell 8.4 -> 6.6 ms (busiest worker 8.0 -> 6.1
  ms) and the AREA01 fire peak's 11.0 -> 10.1-10.2 ms; at the default 6
  the busiest worker is 3.8-4.1 ms in AREA11 and 4.2-5.0 ms in AREA01,
  and the game thread sets every tick; with 10 workers, more than this
  Mac's 8 performance cores, the AREA11 tick fell 7.8-8.4 -> 6.0-6.4 ms
  (with equal interleaved bands the frame waited for a straggling
  worker). The differential also found that a barrier for a texture read
  left the drawing target out of the drawn set (the recorder, HEAD's
  too; fixed; the demo's frames keep their barrier counts).
- **The medium items together (2026-10-16, PERFORMANCE.md "Progress"
  P16; headless and windowed on a quiet machine, no code changed).**
  Every scene was measured again on three binaries, interleaved: the
  report's baseline b9fd9f9, the quick wins 4af6bc3 and the medium items
  8ed78b8, whose GS sources are the ones P15's proof set ran on; the short part of the
  proof set and the AREA01 smoke pass again.
  - *One worker:* the GS frame takes 16.8-17.2 ms of CPU in the AREA11
    cinematic (50.9-52.0 at the baseline, 3.0x less) and 24.4 ms at the
    AREA01 fire peak (91.0, 3.7x less). That is about 10-12 ns a pixel
    of PERFORMANCE.md section 2's counts.
  - *6 workers:* the busiest worker is 3.7-4.1 ms in AREA11 and 4.2-5.1
    ms in AREA01 (10.3-11.7 and 14.1-16.6 at the baseline). No tick of
    any range runs over headless, nor windowed in AREA11 (the only scene
    measured windowed). The tick is the game
    thread's: 5.8-6.3 ms in AREA11, 9.7-10.2 ms in AREA01.
  - *3 workers:* every range runs at full speed (the baseline 83-84 % in
    AREA11 and 50-61 % in AREA01).
  - *Still below real time:* one worker, where the frame is drawn on the
    game's thread: 73-78 % in AREA11 and 49-57 % in AREA01.
- **The parse-once follow-up (2026-10-16, PERFORMANCE.md "Progress" P17;
  no path of the first level's frames changed, so nothing re-measured).**
  A CLUT load from memory the frame itself draws is drawn exactly with any
  worker count (more than one refused it before); the recorder takes the
  declared field as the drawing target before the first FRAME_1 write, and
  places a barrier where a buffer is first drawn over uploaded memory after
  a texture read (a race the follow-up's differential found, outside the
  first level); `make test-gs-world` holds the barrier rules and those
  loads deterministically. The proof set and a HEAD-against-follow-up random
  differential give the same bytes (P17).

The first GSFRAME measurement (under the other tracks' load, 44 to 57)
gave a tick wall time of 14.32 to 23.28 ms on average over the in-level
ticks with the workers short of cores; the main thread's CPU per in-level
tick was 8.4 to 8.6 ms (chain C8b measured 7.6 ms for the game on a quiet
machine). Offline (the first-control frame replayed, thread CPU time):
one worker 30.1 ms; with 8 bands the busiest band 6.19 ms (the sum 42.6:
each band takes every write and sets up the triangles its rows meet).

## 11. Presentation: the field and the picture position (2026-10-09)

The user's decisions of 2026-10-09 (LAUNCHER_OPTIONS.md, both (a)): each
512x224 field is line-doubled and placed at its interlaced height, and the
options screen's SCREEN ADJUST moves the 4:3 picture inside the window the
way the original's code sends it to the display. Both are platform-layer
presentation after the GS field: the game code and the field's bytes are
the same with any choice. Nearest neighbour only; no smoothing, no CRT or
scanline simulation; 4:3.

**What the original's code does (the inputs).**
- *The field's half line.* Step S hands 001015A8 / 00101810 the half
  offset 1 - D_00810E88, so every other field is drawn with OFY 1936.5
  instead of 1936.0 (the D_00810E88 = 0 field, FBP 0x38; measured in the
  port's run for all 96 ticks of the presentation preview, and in the
  original at 52 of 57 loop tops, decomp CAPTURES_C7.md 5b). Its rows
  sample the scene half a field row lower.
- *The display registers.* Step R: 001AB4E0(0x70003B94, 0x70003B96) builds
  both display environments D_00810EA0 / D_00810EC8 with the SDK's
  001002E0(env, psm 0, 512, 224, x, 2y) and sets their FBP (0 / 0x38).
  001002E0 makes PMODE 0x66 (circuit 2 only), SMODE2 3 (interlaced, field
  mode), DISPFB, DISPLAY = DX 636 + 5x, DY 50 + 2y, MAGH 4, DW 2559, DH 447,
  and BGCOLOR 0. Step U: 00100550 puts the environment D_00810E80 selects
  into the GS privileged registers (circuit 2's, since the GS revision
  halfword D_00241016 is not 1). At offset 0, 0 these are exactly the
  registers measured in PCSX2 at all 19 points (CAPTURES_C7.md 5b), and the
  route captures' D_00810EA0..EF equal the native step R byte for byte.
- *Register meaning.* DX counts MAGH + 1 = 5 clocks per framebuffer pixel,
  DY counts lines of the 448 (the SDK uses 50 for interlaced against 25
  for non-interlaced at the same spot); DX / DY say where the picture
  starts. So the offset x moves the picture x pixels right, y moves it 2y
  lines (y field rows) down. **This direction is inferred from the code and
  the register semantics; no recording shows a picture at a nonzero offset,
  so it was not observed on a screen.** The OPTIONS recording shows Left
  raising x and Up raising y (OPTIONS.md), so Left moves the picture right
  and Up moves it down. Outside the picture the display shows BGCOLOR
  (0 at all 19 points).

**The port.** `src/game/em_sdk_display_original.{h,c}` translates 001002E0
and 00100550 (the latter byte-matched C, the former a NEARMISS read with
its listing); `src/game/em_display_env_live.{h,c}` owns D_00810EA0..EF and
binds steps R and U in the frame loop (em_frame.c, after P and before V:
the existing em_slg_001AB4E0 with em_sdk_001002E0 as its worker over the
render context's D_00241010, then em_sdk_00100550 whose stores go to
`em_gfx_gs_display_store`). The render context's D_00241010 is the ELF's
.data (GS revision 3 where the boot stored 0x1B); 001002E0 does not read the
revision and 00100550 only tests it against 1, so the stores are the same.
`src/gs/em_gs_display.{h,c}` is the mapping (pure C), the Metal presenter
(`f_gsfield`, shared by macOS and iOS) computes it per pixel:

- the field's line: 0 when the XYOFFSET_1 that drew it has a whole OFY, 1
  when a half (any other fraction faults). A world frame's is step V's
  draw environment; a list frame's (the load veil) is that of the last
  primitive drawn into the displayed buffer (a list that draws nothing into
  it faults). Decided per field from that state, never from a counter. The
  presenter reads it when the frame is handed to the GS model
  (`em_gs_world_handed_xyoffset`, the kick's or the list's job, known
  before the model draws it), so the field and its overlay pass are placed
  in the same frame; when the field has been drawn, `gsw_complete` checks
  that its XYOFFSET_1 is the one it was placed with (a mismatch faults);
- the picture point (px, py) in pixels of the 512 and lines of the 448 of
  the game rectangle; x = px - (DX - 636) / (MAGH + 1), y = py - (DY - 50)
  - line; BGCOLOR where (x, y) is outside 512 x 448, else field texel
  (floor(x), floor(y) / 2). So a half-line field shows one line lower (its
  first line BGCOLOR, its last row's second line cropped), the picture
  moves by the offset, the uncovered edge is BGCOLOR and the far edge is
  cropped by the game rectangle;
- the registers must be the measured configuration (PMODE circuit 2 alone,
  SMODE2 interlaced field mode, MAGH 4, MAGV 0, DW 2559, DH 447); anything
  else faults (fail-stop), as does presenting a field before the first
  step U.

**Frames the GS model does not draw.** The 2D overlay pass (glyphs,
letterbox bars, fades) is drawn by the GPU after the field. On a field
frame its viewport is the game rectangle moved by the same shift as the
field, the field's line included (`em_gs_display_viewport`; the scissor
stays the rectangle): its 448 canvas lines fall on the picture's lines as
that field's rows are shown, canvas lines 2r and 2r + 1 on field row r in
both parities. The original's GS draws the bars and text into the field
through the same XYOFFSET_1, in whole field rows, so on screen they move
with the field; the port's bars (001AE900's first and last 32 of 224
rows, canvas 0..64 and 384..448) cover exactly those 64 field rows on
both parities. Until the overlay-line fix (2026-10-09) the pass took the
shift alone: on a half-line field it sat one display line above the
picture, covering 65 rows with rows 31 and 191 half band, half picture
(found by the decomp's video comparison, its VIDEO_COMPARE.md). The pass
is still the GPU's (host-resolution glyphs, not the GS's pixels): drawing
it through the GS model is FIRST_LEVEL_AUDIT.md 1b item 2. The
frames the GPU draws whole (the status pages but the BATTERY page, the
ITEM root, EQUIPMENT, EVENT, DATABASE and SPR4, the options screen) take the
placement at begin_frame from the registers the previous iteration's step U
stored, with BGCOLOR over the rectangle first: in the one frame after the
offset changes they show the old position (a field frame shows the new one
at once). While the blocking movie 00203350 holds the iteration (a boundary
the port replaces with its own movie presentation) steps R and U do not
run and the original's movie driver owns the display. From the decomp C
(00203350 byte-matched; 00205050 a NEARMISS whose two display calls and
their constant arguments were checked against its original instructions):
00203350 calls 00205050 on the movie's environment D_007A55C0, which builds
it with 001002E0(env, psm 0, 512, 224, x 0, y 0), sets DISPFB's DBX / DBY to
0 and FBW to 8, and stores it with 00100550. Its offset is 0, not the scene
state's 0x70003B94 / 0x70003B96, so during the movie the original shows the
picture at the default DX 636 / DY 50 (MAGH 4, DW 2559, DH 447 in the same
SDK mode) with BGCOLOR 0 (001002E0 writes 0 to the BGCOLOR word), whatever
SCREEN ADJUST holds. The movie's per-field pump 00206030 then only flips
DISPFB's FBP between the environment's two pages (00205700, which stores the
same environment again), so DISPLAY and BGCOLOR stay as 00205050 set them.
The port matches this: it drops the stored registers
(`em_gfx_gs_display_release`), so the movie frames are drawn over the game
rectangle unplaced, which is the default position (shift 0), until step U
stores again. Measured on captures (`tools/check_present_capture.py`,
below).

**The movie picture inside the field (2026-12-05, lane OPENING-FRAME).**
The movies are 640 x 480 MPEG pictures, but the display above is 512 x 224
fields at DISPFB width 512, and the half each field shows is drawn by
00205240 (an asm body, not decoded; it reads 0x70003B94 / 0x70003B96, the
SCREEN ADJUST offsets, which this account has not followed: every capture
below has them at their default). Measured on the PCSX2 fork's capture of
the New Game movie E900 (decomp `build/youtube_video/native/
g01_title_newgame`, vsyncs 516 to 9501) against the decoded pictures, with
the picture searched per vsync: field h shows the picture's half h (lines
2j + h), columns 64..575 one to one, and half lines 24..216 (picture lines
48..431) stretched over its 224 rows with bilinear weights between half
lines: row y samples half line j = 24 + (y + 0.5 - (h == 0)) * 6/7 - 0.5,
the field-0 half one row lower than the field-1 half. Best fits: column
offset 64, j(0) 23.125 and 23.9375 (1/16 steps), slope 6/7; mean absolute
difference 0.47..0.68 levels per channel against the decoded picture (the
decoders' rounding), against 0.71..1.17 for a blend of adjacent picture
lines and 7.7..43 for the whole picture fitted to 512 x 448, which is what
the port drew before. So the original shows the movie about 1.25 times as
large as that fit, with the picture's outer 64 columns and 48 lines a side
off screen. Each picture is shown first on a field-0 vblank (its field-0
send), then on the field-1 one, as the port's field clock has it. The
movie's draw offset is 0, so both fields are shown on the whole line. The
port draws it so since 2026-12-05 (`em_frontend.c` `draw_movie`: the field
half computed from the picture, each field row over its two display
lines). The decoder is the platform's (not the IPU), so movie pixels still
differ by its rounding.

**Frames that draw nothing (2026-10-16, step NODRAW).** Every main-loop
iteration kicks its list (001D2300, NEARMISS C, kicked by 00101F08,
NEARMISS) into the buffer the next step U shows; nothing else writes that
buffer. When the list's head is the Z-only clear and the list draws no
picture, the buffer keeps what was drawn into it two iterations before and
the display scans that again. On the fork (ignored decomp
`build/fork_refs/probes_1016/screens/01_battery`, `03_panel_power` and
their `_listsize` folders: the frame store's displayed field per vblank,
and the packet buffers' write pointers at the 00101F08 kick): at the
status screen's entry (0x1AE040, `anim_frame_top_b.c`, NEARMISS: state
1 -> 3, the iteration that calls 0020E060, and the next one, state 3
sub-step 0) the four packet buffers hold nothing but the 80 bytes the +0x14
buffer always carries, and the displayed field repeats the one two vblanks
before bit for bit (route 01's battery page: vblank 193 = 191, 194 = 192;
route 03's panel page: 390 = 388, 391 = 389); black from the next vblank
(the black clear). At the panel's entry the +0x14 buffer also holds 001AEBE0's
16-byte letterbox REF (C without a NEARMISS marker: its bars are appended
whenever its state was non-zero), so the original draws the bars over the
buffer's old picture; at full level over bars already black, the field
does not change. The port (`em_gfx_gs_head`, em_gfx.h; Metal
`em_gfx_metal.m`): step V's kick hands the renderer the kicked head (with
either renderer, from the render context's bind on) and the DISPFB2 of the
display environment that scans the buffer the list draws (the head's
FRAME_1 must name it; a mismatch faults). The renderer keeps per display
buffer the last frame it presented of it (the picture after the overlay
pass, and for a field frame the field's bytes, FRAME_1, XYOFFSET_1 and the
display registers it was placed under). A frame with no GPU draw, world
frame or list frame (the overlay pass does not count) whose head, run alone
through the GS model (`em_gs_head_probe`), writes no colour presents that
buffer's kept picture again, texel for texel, and then its own overlay pass
over it at the kept field's line (the panel's bars); before that it checks
that the model's local memory at DISPFB2 still holds the kept field's bytes
and that the display registers are the ones it was presented under (a
mismatch faults). A head that writes colour must leave the field black
(else a fault); such a frame is presented as drawn. Two fallbacks present
as drawn instead (no fault): a buffer last drawn by a frame without a head
(the movie's frames, whose pictures the movie driver sends to GS memory the
port does not model, or the bring-up before the bind) — on the first-level
path this is only the frame 00203350 returns to after Roger's departure,
whose fork list is empty but for 16 bytes and whose display is black — and
a window resized within the two frames before (a host event; headless runs
never resize). A capture of a frame shown again writes the kept field's
`.gsfield` / `.present` (native.py, tools/test_fb2_pixels.py).

**The memory of a frame without a picture (lane FIN-SWEEP round 13,
2026-12-08; FINISH_LINE.md section 71).** Presenting such a frame from the
kept picture says nothing about the GS local memory, and the original's GS
runs the list anyway: its clear writes Z (and, the black clear, colour) and
its slot 1 draws (the transition fade 001AEE70 appends at full screen with
Z 0x0FFFFFF0, Z24 0xFFFFFF; the letterbox bars). Step K's Z read-back
(001D7410) of the next tick reads that memory: on the first world tick
after the status screen closes (0x1AE040 state 5, whose 001AEE40(0x20)
starts the transition) the original reads 0xFFFFFF where the port, which
had written nothing for that frame, read the last status field's 0 (g76
ticks 3973 / 6450, tools/test_far_light_readback_reference.py). Now step
V in an iteration with the render context bound, no world frame recorded
and no list frame (no status field, load veil or background frame, no GPU
draw) runs the kicked head and then the slot-1 segment whole through the
model onto its memory alone (`em_sgp_memory_frame` ->
`em_gfx_gs_memory_gif` -> `em_gs_world_gif_memory`): the field, the frame
handed and what is presented stay as above. When the frame shows its
buffer's kept field again, that buffer's PSMCT32 pages keep their bytes
(the colour the list drew there is the presentation's overlay pass, and
the later check against the kept field reads the memory); the Z buffer
and every other block take what the list wrote. Not modelled: slot 0 of
such a frame (the port records no draws there; the fork's lists of these
frames hold none, above).
Lane CHAIN-FIX (2026-12-08, FINISH_LINE.md section 76): whether the frame
drew a picture is asked first (`em_gfx_gs_memory_wanted`), so a frame the
GPU renderer drew is not walked for a memory it does not reach (the walk
had faulted on the CALL of an object unit in g02's map pick-up script and
stopped the guided chain); and the slot-1 walk takes CALL / RET / END as
the VIF1 source chain does (vif_append_ref_tag's CALL of a VU1 kernel is a
normal slot-1 tag). A picture-less frame whose slot 1 CALLs a VU1 kernel
still stops: the walk runs no VU1 program.

**A list that CALLs the background and nothing else (fix round,
2026-10-16).** The options screen's close (side beat opt_00) is an
iteration with all four packet buffers empty too (fork kick rows 303, 351,
399), but its field is neither black nor the old picture: one flat RGBA
48, 48, 48, 0x80 (vblanks 305, 353, 401). The fork's kick lists (decomp
`build/nodraw_r3/fork_optclose_1016a`, from
`build/nodraw_r3/fork_tools/probe_close.py`, which adds the GS block's
clears and both slots' main-list heads to the kick table;
`show_close.py` decodes them) say why: at row 303 the head REFs the black
clear (GS block + 0x420, RGBAQ 0, 0, 0, 0x80) and the next tag is a CALL
(the world-frame order, D_008106C4 0: 001D2300 called 001E0DF0), where the
options frames before it NEXT to channel 1's list first (0x0028F700 + slot
x 0x95760 + 0xC9000: the status-frame order, D_008106C4 non-zero). So the original's GS draws the
black clear and then render channel 3's grid over the +0x1D8 list the last
001C1D00 built: the field is the AREA11 background alone, BACKGROUND.md's
grey (48, 48, 48). The port's own 001D2300 called 001E0DF0 there too (its
kick records the call, `em_rcl_kick_called_001E0DF0`), but the port drew
the background only in the frame close's world path, which no world
variant runs on that iteration, so it presented the black clear. Now step V
draws it (`em_render_kick_background`, em_render_frame.c, from main.c's
`rcl_step_v` before the GS frame's kick) whenever 001D2300 called 001E0DF0
in an iteration whose frame close did not draw the background, through the
frame close's own gate and asset checks, into a GS frame the kick runs (or
with the GPU renderer); never in the movie frame, where the port's unbound
001D1C10 leaves flag 4 clear (RENDER_CONTEXT.md 9.4). Result (port
`build/nodraw_r3/opt_kbg_1` against `opt_nokbg_2`, a run with the draw
switched off; `build/nodraw_r3/tools/opt_close_cmp.py`): the three closes
(port ticks 5466, 5514, 5562 against vblanks 305, 353, 401) are 114,688 of
114,688 field pixels exact, field and presented, where they were all black;
the GPU renderer's frame at 5466 is byte-identical to the Metal GS frame's
(`build/nodraw_r3/gpu_opt_kbg_1`). The first close of that beat (port
counter 6675, fork row 255) also CALLs the background, but there the
options picture is still drawn: the port's legacy options screen covers the
background whole (its presented pixels do not change), where the original's
field (mean 34.6 against the options frames' 23) shows grey through its
picture. That is the options screen's own divergence (its legacy GPU
drawing), not this step's.
- The draw also runs at iterations where the presented pixels do not change:
  on the main line the iteration before the AREA11 opening's first world
  frame (counter 1336) and the three status closes (2739, 3194, 4099),
  plus like iterations of the side beats (status_pages' closes, the br_*
  beats, dmg_flame; the options closes still under the options picture:
  opt_00's first, and those of opt_01, opt_02 and opt_06), all under the port's full-black transition overlay or
  its legacy options picture. Their GS field now holds the background
  under that GPU overlay. At the panel close the fork's corresponding
  tear-down row (527, decomp
  `build/nodraw_r3/fork_close_03_panel_power_1016b`) NEXTs straight to
  channel 0 (0x002F7F00, slot 1) instead of CALLing channel 3, with render
  flags 0..0x1F at 0x3 (flag 4 clear), so the original's flag 0x20 is
  clear there while the port's 001D2300 finds it set: the port's
  render-context state already differs from the original's at that
  tear-down, before this step. The display is black on both. Open,
  invisible while the overlay is the GPU's (not traced further; the battery
  close's probe, `fork_close_01_battery_1016b`, timed out in the fork's pad
  call under load and was not repeated).
- Where frames are shown again (the whole level smoke's main line, port
  `build/nodraw_r3/cap_entries_1/present.log`, ignored): the three
  status-screen entries (the START status at counter 2704 / 2705, the
  battery's ITEM page at 2914 / 2915, the panel's BATTERY page at 3972 /
  3973) and, in the level exit's area change, counters 14913, 14916 and
  15005. Those three are black before and after (the presented frames
  equal the old binary's pixel for pixel), as the fork's display is black
  at its empty lists there (route 15, decomp
  `build/nodraw_r2/fork_exit_1016a`). They match the original in pixels
  only, not iteration for iteration: the fork has four consecutive empty
  lists twice (rows 449..452 and 746..749) where the port shows 14913 and
  14916 again and presents 14914 and 14915 as drawn (all black on both
  sides). In the old demo (decomp `build/video_compare/demo_level/`, port
  0eea8b5, disc-drive switch on; its frames were removed on 2026-10-20,
  superseded by demo_level_1019; the tick numbers stay as recorded) the black frames at port ticks 1719 and
  1929 are the first frames of the START and battery entries (1719 / 1929
  + 985 = 2704 / 2914; their 0x1AE040 state goes 1 -> 3 there), and
  segment 12's offset 156 (counter 3002, state 3 after 1 at 3001) is the
  second frame of the panel's entry (later than 3972 - 985 by the page
  module loads' drive time under the switch). The side runs add the
  options screen's opening (0x1AE040 1 -> 2: one empty iteration, at each
  of side beat opt_00's four openings; on the fork vblank 45 = 43, 290 =
  288, 338 = 336) and long runs in dmg_flame, dmg_load and dmg_pit_fall
  (the game-over, death and load screens). Those last are a classification
  artifact of the port's legacy overlay-only drawing there (the frame
  draws nothing but its overlay pass, so it counts as a frame that draws
  nothing over the black kept picture); no fork probe shows the original's
  lists empty there, and their presented pixels equal the old binary's
  (the review compared 29 dmg_flame captures, ticks 13112..13443).
- Pixels against the fork (`build/nodraw_r2/fork_cmp.py`, like with like
  as `tools/test_fb2_pixels.py`; fresh captures of the final build: port
  `build/nodraw_r3/cap_entries_1`): the port's presented frames at the
  entry pair equal its frames two iterations before byte for byte, and the
  next ones are black where the fork's are; against the fork's fields the
  repeated frames score exactly what their sources score (battery: field
  40.56 % / 40.71 % exact at 1657 / 1658 = 1655 / 1656 against vblanks
  193 / 194 = 191 / 192; panel: field 62.56 % / 62.60 %, presented
  91.13 % / 91.17 %; the options opening: 3.22 %, 2.28 %, 2.25 %, the
  truck-crossing area's usual residue), the existing GS-model residue, not
  the repeat. With the GPU renderer (EM_GPU_RENDERER=1) the same three
  entry pairs show the kept GPU frame again (equal to the frame two
  before, byte for byte). The previous round's receipts (port
  `build/nodraw_r2/full_new`, `full_base`, `cap_new_*`) came from builds
  before its last renderer edit and are superseded by these.
- No other presented picture changes: every committed picture of the whole
  main line and of all 42 side beats, read back and hashed
  (EM_PRESENT_PX, port `build/nodraw_r3/all_px_1/{kbg,nokbg}/<beat>/px.log`,
  compared by `build/nodraw_r3/tools/px_cmp.py`), with the background draw
  against a run with it switched off: equal at every tag but the options
  closes (opt_00's 6723, 6771, 6819 and one close in each of opt_03,
  opt_04, opt_05, opt_07 and opt_08, now the background where they were
  black; only opt_00's have a fork probe); the movies' iterations (several
  frames on the host media clock) compared by count only. Every beat
  passes or fails as before (aim_burst, aim_cable and aim_world stop at
  frame 5068 with and without it: run bare, they need the capture's pad
  script, EM_AIM_PAD_SCRIPT). The previous round's comparison against a
  build without the head call (13,331 field hashes, only the frames above
  differing) stands for the frames shown again.
- The test: `tools/check_present_again.py` checks every run's
  EM_PRESENT_LOG (`make test-level-smoke`): every status entry pair is
  shown again from the buffers of the two frames before, and its presented
  picture, read back from the GPU after the commit, equals the picture
  presented two frames before (so does every other frame shown again whose
  overlay pass queued nothing; those with an overlay of their own, the
  game-over runs above, are counted, not compared). A lane binary without
  the kept picture's copy (port `build/nodraw_r3/mut_noscan_2`, the
  review's mutation: the entries presented black again) now fails it at
  2704 (`build/nodraw_r3/smoke_mut_noscan_2`); the log costs about a second
  of the default run. The default run reaches the START and battery
  entries; the panel's entry, whose first frame draws the letterbox bars
  over the kept picture, is covered only with EM_TEST_FULL=1. The checker
  requires the exact entry count the run's end phase reaches (`--entries`,
  from the Makefile's PRESENT_AGAIN_ENTRIES: 2 for the default battery
  run, 3 through panel or later; follow-up of 2026-10-16), so a renamed
  tick-log key or a changed pre / post layout fails instead of passing
  with no entry checked. `make test-gs-world` covers the head probe.
- The options close's test (follow-up of 2026-10-16): the OPTIONS side
  runs (`make test-level-smoke-options`, part of test-level-smoke-side,
  so of EM_TEST_FULL=1) write each beat's EM_PRESENT_LOG and run
  `check_present_again.py --entries 3` on it, and for opt_00
  `--opt00-closes`: the beat's four closes (0x1AE040 2 -> 1 in the tick
  log, wherever the beat's ticks fall) must each have the step V kick's
  background draw (the tick log's background draw count rises by two to
  the next line, the kick's and the next frame close's), and the last
  three a GS field of one flat RGBA 48, 48, 48, 0x80 over 512 x 224, the
  fork's field at vblanks 305, 353, 401 (its fnv64 computed by the
  checker). The first close is not compared by field (the original draws
  its options picture into the GS there; above). Receipts (port, ignored):
  `build/minors_r1_opt00` (HEAD build: closes at counters 6675, 6723,
  6771, 6819, ticks 5418, 5466, 5514, 5562), `build/minors_r1_runs/`
  (`make test-level-smoke-options`, all nine beats PASS); a lane binary
  whose kick background returns at once (`build/minors_r1_mut_nokbg`)
  fails it at 6675 while the beat's own level-smoke checks pass, and a
  present log whose 6723 field is not the grey fails at 6723. Since the
  FIELD step's CROSS at title menu tick 15 (2026-10-16, STARTUP.md) every
  counter from the New Game on is one higher: opt_00's closes are at
  counters 6676, 6724, 6772 and 6820 and pass the same checks, found from
  the tick log as before (port `build/field_final_r1/smoke_full.log`,
  `make test-level-smoke-full` with its options side runs, all nine PASS);
  the HEAD-build counters above are the receipts' own.
- The kick's background and the load veil (follow-up of 2026-10-16): in
  the original's list the channel-3 CALL (001D2300 calling 001E0DF0) comes
  before the channel-0 run that holds the veil (0021B1B0), so where both
  draw the background lies under the veil. main.c's `rcl_step_v` draws the
  veil first and then calls `em_render_kick_background`, which faults
  (fail-stop, 0x001D2300) when the veil drew in the same iteration instead
  of drawing the background over it. The port has not met that case: on
  the main line the veil's last frame is counter 1330 and the kick's first
  background 1336 (port ded1bcb's counters; each one higher since the
  press at menu tick 15, which shifts every New Game tick by one), and no run of the checks below faults (the default
  level smoke, test-level-smoke-ps2-drive through roger with its 258 veil
  frames, the switch-on run through the level exit, the options side runs;
  port `build/minors_r1_runs/`, ignored).

**What it looks like** (the presentation preview of 2026-10-09, port
`build/presentation_preview/README.txt`): the picture as a whole stays put
and motion is smooth; each field carries every other line's detail, so a
horizontal edge still flickers by one line each field, centred on where it
is. Only the whole-picture bob of plain line-doubling is gone. Nothing here
was compared with real hardware.

**Verification.**
- `make test-gs-display` (tests/gs_display_test.c, ASan / UBSan): the
  registers from the SDK translations at the offsets 0 and +-20 per axis,
  both field parities (the shifted line, the background line), the shift
  on each axis (uncovered edge, crop), the 1920 x 1440 pixel-centre sampling
  (every field row and column in order), BGCOLOR's bytes and the refusals;
  the overlay viewport over both parities at offsets (0, 0), (0, 20) and
  (-20, -20) in a 1920 x 1440 and an offset 1013 x 759.75 game rectangle:
  the letterbox bands and a text strip, rasterized at pixel centres on the
  rasterizer's 1/256-pixel grid, cover exactly their whole field rows (32 +
  32 for the bands where the rectangle shows them), and the viewport
  without the line splits rows 31 and 191 of a half-line field.
- `make test-display-env-reference` (tools/test_display_env_reference.py):
  the original 001002E0 (900 quick cases over 13 SDK mode sets: written,
  zero-width traps, message-printer exits) and 00100550 (both circuits)
  against the translations, every conditional branch both ways; the
  original 001AB4E0 + 001002E0 + 00100550 against the live chain at the
  offsets 0, +-20, (2, 3) and random halfwords over a route capture (its
  captured environments equal the native ones), with the ELF's D_00241010
  too; `EM_TEST_FULL=1` (2026-10-09): 7,306 001002E0 cases, 1,000
  00100550 cases, 47 offsets over all 16 route captures, each capture's
  environments equal to the native ones. `make test-startup-load-gaps-reference` still runs 001AB4E0 itself.
- `tools/check_present_capture.py [--overlay-ok] [--bands=N] <capture.bmp>`:
  a captured field frame against its own field under the placement, every
  pixel (the capture's `<capture>.present` holds the field's XYOFFSET_1,
  the shader's constants and, since the overlay-line fix, the overlay
  pass's viewport, which must carry the field's line); per field row how
  much of each footprint the overlay drew (band rows, split rows);
  `--bands=N` requires N band rows at the top and at the bottom and no
  split row at the band edges. 2026-10-09, after the fix (ignored
  `build/overlay_line/`): the opening's letterbox frames at level smoke
  ticks 406 (OFY 1936.0) / 429 (1936.5) and subtitle frames 544 / 567 all
  pass `--overlay-ok --bands=32` (32 + 32 band rows, no split row; the
  overlay viewport 0 / 3.2143 drawable rows down at 1920 x 1440), the
  subtitle on field rows 194..216 on both parities. 2026-10-09 (ignored `build/present_check/`): ticks 1535 / 1536
  of the level smoke (a still moment; OFY 1936.5 / 1936.0), all 2,764,800
  pixels exact, the half-line field's first three rows BGCOLOR; ticks 400 /
  401 (the opening, letterbox bars) exact outside the bars' rows, the bars
  in place; with a scratch-only forced offset of +-20, +-20 (not in the
  source) the field and the bars moved 75 columns and 129 rows, the
  uncovered edges BGCOLOR. The OPTIONS side run opt_03 (the options screen,
  GPU-drawn) shows its picture 19 rows / 7 columns lower / right at the
  offset (2, 3) the recording kept.
- `make test-fb2-pixels` reads the presented frame at each field pixel's
  place (section 10.1). `EM_TEST_FULL=1` on 2026-10-09: all 8 compared
  points exactly the numbers of chain step ROUTE (first control 1,125
  exact, 14 87.18 %, 13 55.92 %, 15 98.57 %, ...), the half-line fields
  (first control, 14) included.

## 12. Files

- `src/gs/em_gs_raster.h`, `src/gs/em_gs_raster.c`: the model (no global
  state; one `EmGs` per context; row bands EmGs.band_*; the lockstep test
  hook EmGs.tee).
- `src/gs/em_gs_frame.h`, `src/gs/em_gs_frame.c`: the replay and read-back
  helpers.
- `src/gs/em_gs_world.h`, `src/gs/em_gs_world.c`: the Original profile's
  world frame (section 9): recording, residency, uploads, workers, field
  (and its declaration for 001DDE10's depth-of-field pass, which the chain
  page hands over through em_gfx_gs_page_pass -> em_gs_world_page_pass:
  CHAIN_PAGE.md section 6.2; the test hook em_gs_world_memory_restore).
- `src/game/em_gs_frame_live.{h,c}`: its game side (start-up, the kick).
- `src/gs/em_gs_display.{h,c}`: the presentation's mapping (section 11);
  `src/game/em_sdk_display_original.{h,c}` and
  `src/game/em_display_env_live.{h,c}`: steps R and U.
- `tests/gs_display_test.c` (`make test-gs-display`),
  `tools/test_display_env_reference.py` (`make test-display-env-reference`)
  and `tools/check_present_capture.py`: section 11's verification.
- `tools/check_present_again.py` (run by `make test-level-smoke` over the
  run's EM_PRESENT_LOG): section 11 "Frames that draw nothing".
- `tools/export_gs_memory.py`: the library image `assets/gs_library.emgm`.
- `tools/test_gs_raster_reference.py` (`make test-gs-raster-reference`):
  the verification (section 7, part F the row bands).
- `tests/gs_swizzle_test.c` (`make test-gs-swizzle`): the drawing path's
  separable address tables against the address functions (section 2.0).
- `tests/gs_world_test.c` (`make test-gs-world`): the workers draw what one
  worker draws (thread sanitizer), the depth-of-field pass included, also
  with every block of local memory uploaded, and past the recorder's
  texture table's end (1,100 texture keys); the decoded texture cache off
  against on, an upload between frames, and the specialized span loops off
  against on and checked against the generic path (5.4); the parsed list
  (section 9, "Workers and order"): frames parsed early, band settings, the
  list's stamps, the recorder's barriers after a read (the target, the
  declared field) and CLUT loads from the frame's own spans.
- `tools/test_dof_pass_reference.py` with `tests/dof_pass_reference_bridge.c`
  (`make test-dof-pass-reference`): 001DDE10's depth-of-field pass against
  the original's captured GS memory (section 7).
- `tools/test_gs_memory_reference.py` (`make test-gs-memory-reference`):
  the GS memory against the disc model of the uploads.
- `tools/test_status_field_reference.py` with
  `tests/status_field_reference_bridge.c` (`make
  test-status-field-reference`, since 2026-10-20): the status pages' GS
  lists and the column probe against the fork (section 7; STATUS_FIELD.md).
- `tools/test_fb2_pixels.py` (`make test-fb2-pixels`): the fb2 pixel
  harness (section 10).
- Decomp capture tools (new, lane B16): `tools/gs_conformance_probe3.py`
  .. `probe8.py`. Their batches and rules are in decomp
  `docs/GS_CONFORMANCE.md` sections 8 and 9.
