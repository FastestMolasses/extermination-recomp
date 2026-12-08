# Status pages in the GS field (side lane "status", 2026-10-20)

Goal (FIRST_LEVEL_AUDIT.md 1b item 2; decomp docs/VIDEO_COMPARE.md, the
demo_level_1019 comparison: segments 5, 8 and 14, MAD 5.0 / 2.2 / about 7):
the Original profile draws the status screen's frames (the MAIN / hub
page, the ITEM page and its children, the take pages) as the original's GS
draws them, so its presented frames match the original's pixel for pixel
there. The non-page overlay pass (message glyphs over world frames, the
letterbox bars, the fade) stays as it is.

## 1. What the port draws today

Since step 3d (section 3d) the Original profile draws the BATTERY page's
frames as the original's GS field, since step 3e (section 3e) the ITEM
root's, since step 3f (section 3f) the ITEM children EQUIPMENT's and
EVENT's, since step 3g (section 3g) the hub's DATABASE page's and since
step 3h (section 3h) the SPR4 page's with its part pages, since step
3i (section 3i) HEALING's, since step 3j (section 3j) the hub's (the
count-up hub: its 2D layer and its model units) and since step 3k
(section 3k) MAP's, with its map models; the page transitions draw the
head alone, black, as the original's (3k, 3l), and since 3l every hub
frame (the costumes and the infected glow included). The rest
of this section is the state before them. Those status frames had no GS field in the port: they were drawn
whole by the GPU renderer
(em_status_runtime_render: em_battery_ui, em_item_ui, em_status_hub_ui,
em_page_draw, em_status_models), at host resolution, from the leaf calls
the translated page code records (00207D00 / 00207E40 / 00207F80, 0020A7A0,
the 001CBA50 / 001CC1E0 text, 001B0000's models). GS_EXACT.md section 9
("Not part of the GS frame"). The decomp's video comparison confirms it:
in demo_level_1019 every captured frame of segment 8 (67) has no field
(`native/frames.json`: `field` false), and segments 5 and 14 have 8 and 29
such frames. So the differences there are the whole page, not only its
text: the page textures (sampled bilinear by the GPU at host resolution),
the text (the port's own font atlas through `em_hud_text_color`, not the
glyph uploads and sprite passes of 001CC8A0 / 001CC3B0) and the background
layers.

## 2. What the original's list is (measured)

The decomp's fork captures (`build/status_field_capture`, section 4) hold
the original's whole list for five page frames: route beat 01's ITEM /
BATTERY page with the take notice ("Found: BATTERY PACK - 6 GAUGE") at
beat frames 230, 300 and 400, and beat 03's panel BATTERY page at 440 and
500. Beat 01 f300's list (81,552 GIF bytes, all VIF DIRECT: no VU1 code)
draws 558 primitives into the 512 x 224 field (FRAME_1 FBP 0 or 0x38, the
field's draw offset 1936.0 or 1936.5): one untextured sprite (the clear),
542 bilinear UV sprites (TEX1 0x60: 0020A7A0's background, 513 of them on
one texture, and the page sprites, CLAMP 5) and 15 nearest UV sprites
(TEX1 0: the message glyph strips' five passes for three text runs), over
19 textures, with the glyph and CLUT uploads in the list itself. The page
has no 3D model (the item picture is a sprite); the hub has (001B0000's
units through the VU1, below).

## 3. Result of this step: the CPU GS model draws the original's lists exactly

`tools/test_status_field_reference.py` (`make test-status-field-reference`;
GS_EXACT.md section 7) runs each captured list through the CPU GS model
(em_gs_raster) from the GS memory it starts from. Before this step the
model left 7, 222, 709, 54 and 0 words of the field off (beat 01 f230 /
f300 / f400, beat 03 f440 / f500), every one in the background's wide
layer (128 texels over 561 or 684 pixels): the UV sprite column rule was
the floor of the exact value, which no capture had tested at a non-dyadic
column gradient. The captures and a designed probe measured the rule
(GS_EXACT.md 3.4): the column coordinate is fixed point, a step truncated
toward zero to 2^-14 of a 1/16 texel, accumulated from the first drawn
column. Now all five lists draw every word of local memory exactly, and the
drawn field equals the field the display showed two loop tops later.

Strict mode (the Original profile's) still refused part of these pages
after this step (12 sprites on four frames, 9 on 03 f500): the probe left
19 of its columns open. Step 1 of section 5 settled that (section 3c):
strict mode now draws all five pages exactly. The live page frames met
the row rule's open variants too; step 3d settled those (section 3d).

Unchanged elsewhere: no UV sprite of the first level's world frames has a
non-dyadic column step (a scratch build counting them over the level smoke
through the AREA01 arrival: 105,808 UV sprites, 0 with an inexact step, 0
with a column that changed, 0 refused), so every world field is the same;
the 906 conformance tests are unchanged (703 bit-exact), the
depth-of-field captures stay bit-exact, `make test-level-smoke` and the fb2
harness's quick point pass. The Metal glyph pass (em_gfx_overlay_glyph_gs,
MESSAGE_GLYPH.md) keeps the floor of the exact value for its columns; for
the glyph strips' shape (u_end = width + 1 texels over width pixels from a
whole pixel, nearest) both rules read the same texel at every column of
every width 1..512 (checked; checked again for the rule of section 3c, at
every start column mod 4), so it stays matching.

## 3c. Step 1: the column rule settled, strict mode draws the pages (2026-10-20)

Four designed probes in the fork (decomp `build/status_field_capture`:
`probe_cols.py` p10_cols, and this step's `probe_open.py` p11_open,
`probe_open2.py` p12_open and `probe_holdout.py` p13_holdout, hidden, under
the run lock, about 1 s each; 2,048 UV sprites of height 1, about 360,000
decoded columns) measured the UV sprite column rule (GS_EXACT.md 3.4): 16.16
fixed point set up in binary32 from the left corner, for bilinear sampling
the filter's coordinate U - 0.5 texel truncated toward zero, then four
columns at a time in groups aligned to window x mod 4, each lane its own
truncated binary32 offset and each group a truncated four-column step. The
first three probes found it (one parameter a test: the old rule's open
columns were a start offset per x mod 4 and per sub-pixel start); the
fourth was captured after it was written down and every one of its columns
is predicted (random sprites of every kind, starts whose binary32
association matters, XYOFFSET X at 1025 and 1024.5 pixels). em_gs_raster
draws by it (`uv_cols_init` / `uv_cols_u16`); strict mode then refused
only where the start's sum order, which no probe told apart, would change
a drawn column. Step 3d's held-out probe settled that order (section 3d).

Proof:
- `make test-status-field-reference` (extended): the five captured BATTERY
  page lists bit-exact through the model in both modes, strict mode
  refusing nothing (it refused 12 / 12 / 12 / 12 / 9 sprites before), and
  all four probes exact in both modes. Mutants of the rule, 9 of 9 killed
  (GS_EXACT.md section 7).
- `make test-gs-raster-reference`: 703 of 906 bit-exact as before (931 of
  1,158 with EM_TEST_FULL=1), every open count unchanged; its strict cases
  now 18 (the old open class's sprite a control, also under XYOFFSET X 1
  and 4 pixels off; the sum-order case refused).
- Unchanged elsewhere: a scratch build comparing every drawn UV sprite
  column with the rule before over the level smoke through the AREA01
  arrival (one GS worker): 105,808 UV sprites, 40,594,432 columns, 0
  changed, nothing refused, the run passing through a01_arrival; the
  depth-of-field captures (`make test-dof-pass-reference`, EM_TEST_FULL=1),
  `make test-gs-world`, `make test-ui-packet-reference` (EM_TEST_FULL=1),
  `make test-status-gs-page`, `make test-level-smoke` and the fb2 harness's
  quick point pass.

## 3a. Step 2: the page packets built natively, byte for byte (2026-10-20)

`src/game/em_ui_packet_original.{h,c}` (prefix `em_uip_`) translates the
leaf builders a status frame's slot-1 chain is made of: 00207D00 (the blend
preset REF of GS block bank F), 00207D90 (SCISSOR_1), 00207E40 (the UV
sprite), 00207F80 (the flat rectangle), 00208040 (the flat triangle, its
conversions through a 001281C0 worker), 001CC8A0 with 001CCE80 (the small
and tall glyph uploads to GS block 0x1B00), 001CBC20 (the small-font strip
flush) and 001CC3B0 (the tall-font flush; its register values are
em_message_glyph_cc3b0's). Each appends the original's packet at the slot
cursor (render context + 0x10 + 4 * slot) through a memory callback by
original address, writing exactly the bytes the original writes: a byte the
original leaves alone keeps what the buffer held. Its REF targets are the
original addresses (the GS blocks, the ELF's glyph packets D_002511C0 /
D_002510C0 / D_00251140 / D_00250FC0). Bound since step 3 (section 3b) for
the BATTERY page and the glyph runs.

Proof, `make test-ui-packet-reference` (tools/test_ui_packet_reference.py,
quick about 1 s, `EM_TEST_FULL=1` about 1.5 s):

- **The original instructions** (the shared EE interpreter over the 01
  f300 image, its routines checked equal to the pinned ELF): 1,703 argument
  sets in full mode (quick: every edge case and a sample, 600), every byte
  of a filled scratch area and the cursor equal, the original storing
  nothing else. Fail-stop: 28 native refusals (no cursor word, a packet past
  memory or over its cursor, a glyph outside the font, no font or nibble
  table, a failing worker, the latch), each writing nothing. Mutations
  killed: 15 of 16 (zero / sign extension of three colour words, the lane
  order of SCISSOR_1, the blend mode map, the tall upload's texel offsets,
  the transfer's RRH and the small upload's QWC, the alpha clamp's bound, a
  written tag byte +2, the triangle's trailing zero, the flush's VIF code and
  strip size, the sprite's UV height shift, the small flush's V shift and
  its half height's arithmetic shift); the
  survivor is equivalent (00208040's two conversions in the other order:
  the worker is pure).
- **The captured chains.** Each of the five frames' slot-1 chain (01 f230 /
  f300 / f400: 599 calls; 03 f440: 627; 03 f500: 551; the background, the
  page sprites, the small and tall uploads and flushes, the marker
  rectangle) decodes completely into these builders, and the native
  builders, run twice over two fills from the captured cursor, write the
  captured bytes at every byte they write (65,337 to 82,933 a frame), each
  cursor landing on the next captured packet. The bytes neither run writes
  are exactly three classes the original leaves alone too: the DMA tags'
  unsent words (+2 and +8..+F), the REGLIST pads of 001CC3B0's passes and
  the tall uploads' unfilled texels (001CC8A0 fills 12 x 20 of the 32 x 32
  it sends). The chain's open and close (001D1AE0's three REFs, step V's
  REF of GS block +0 and 001D1F80(1, 0, 7); em_load_veil_particles and
  em_frame_kick, tested by their own oracles) match their formulas.
- **Drawn.** The captured list with the rebuilt chain in place, its
  unwritten bytes left as the fill, through the CPU GS model (as section
  3): every frame's drawn field equals the displayed field, and local
  memory differs from the original's only inside the glyph strip's pages
  (GS block 0x1B00: 656 / 656 / 656 / 496 / 0 words), the unfilled texels
  the nearest-sampled passes never read. So the port need not reproduce
  the stale slot memory to draw the field exactly.

## 3b. Step 3, first part: the live game builds the packets (2026-10-20)

`src/game/em_status_gs_page.{h,c}` (prefix `em_sgp_`) binds the callers to
the builders over the one render context (em_render_context_live): the slot
cursor D_00275670 + 0x14 and the frame's slot-1 buffer (D_0028F700 + 0xC9000
+ index * 0x95760, the frame head's), the only bytes its memory callback
hands out (a packet past the buffer is a fault, not a write into slot 2's
buffer). It is installed in `main.c` after the message service, in both
profiles (the packets are the original's memory; the Enhanced profile runs
the same logic):

- **The BATTERY page** (002149F0 through em_battery_page_live): em_battery_ui
  has a sink (`em_battery_ui_set_sink`), so every leaf call the list accepts
  (00207D00, 00207E40, 00207F80, 00209280's text) builds its packet at its
  call time, in the call order. 00209280's text is 001CBA50 (the small
  font; new `em_uip_001CBA50`, NEARMISS C, the .s followed) or 001CC1E0 (the
  tall font; em_message_glyph's run with this module's own workers) over the
  style record's bytes.
- **0020A7A0 at its call time.** The page's background now steps the shared
  D_002655A0 inside 002149F0, where the original runs it
  (`em_status_background_live_step`: its 00207D00 and 00207E40 calls become
  packets with the call's TEX0), and the GPU render draws that step's
  sprites (`em_status_background_render_step`) instead of stepping at
  render time. The hub, the ITEM root and the other pages still step at
  render time (the next part).
- **The glyph runs** (em_message_live's glyph sink): every 001CC8A0 upload
  and 001CC3B0 flush of the message service (the take notice, the area
  title, the dialogue) builds its packet at its call time, in every frame.
- **The fonts** are the resources' bytes rebuilt from the user's
  `assets/font.emfn` (`src/game/em_ui_font_raw.{h,c}`, prefix `em_ufr_`: the
  export holds every glyph slot as one texel per bit, so the inversion is
  exact); D_0026E350 is `em_ufr_nibbles` (bit i of n -> nibble i = 0xF).
  Without the export the game does not start (fail-stop, as without
  `assets/gs_library.emgm`).

The GPU renderer still drew the page after this part; section 3d presents
the BATTERY page's packets as the field. EM_STATUS_GS_DUMP=<file> records each frame's slot-1 bytes
between the frame head and step V (em_status_gs_page.h).

Proof:

- `make test-ui-packet-reference` (extended): 001CBA50 against the original
  instructions (with 001232E0, 001CCB00, 001CC8A0, 001CCE80 and 001CBC20
  executed: 36 quick / 81 full argument sets, every byte of a 0x6000-byte
  area and both cursors equal; empty, '$', control and high bytes, 31 to 70
  bytes across the 32-cell strip flush, slots 0 / 1 / 2, edge advances and
  heights), 6 new fail-stop checks (no NUL, a run past memory whose first
  upload fits: nothing written, no fonts, no table, no text, no flush
  cursor), and the fonts: both resources rebuilt from the export equal the
  capture's every byte (12,270 and 8,192), `em_ufr_nibbles` equals the ELF's
  D_0026E350. Mutations killed: 9 of 9 (the '$' glyph, the control bound,
  the flush column, the restart at x + width, the last flush's U, the
  advance, a tall font byte's nibble order, the nibble table, the
  terminator check).
- `make test-status-gs-page` (new, `tools/test_status_gs_page.py`, about
  16 s with the game run; EM_TEST_FULL=1 about 25 s): the headless game to
  the battery take with the dump.
  All 1,122 dumped frames (261 BATTERY frames, 861 glyph-run frames) decode
  completely into the builders' packets (816 skewed glyph strips by shape).
  Route 01's f300 and f400 are built **byte for byte** by the live page
  (every call, the background included; the 76,521 written bytes equal the
  native builders' and the capture's) at the frames the original's own
  counts give: the port's first BATTERY frame (route 01's state 5 step 3,
  f219) + (T - 219) - the 29 hub frames of the smoke's START visit (each one
  0020A7A0 on D_002655A0, which no screen resets; route 01's capture session
  had no such visit). So the port's background has stepped exactly as often
  as the original's. f230's frame by that rule precedes the port's page; a
  port frame equals it but for the background. The captured list with the
  port's page bytes in place (their unwritten bytes as the port's arena
  held them) through the CPU GS model draws the displayed field exactly
  (f300; EM_TEST_FULL=1 f400 too), local memory off only inside the glyph
  strip pages. EM_TEST_FULL=1 runs on to route 03's panel BATTERY page
  (1,528 frames, 369 BATTERY): its f440 and f500 equal port frames in every
  call after the background (the take prompt, the marker rectangle
  00207F80, the gauge; 21,837 and 4,241 written bytes equal), and each
  captured background equals exactly one port frame's (3188 and 4045), 60
  page frames apart as f440..f500: the shared D_002655A0 at the same step
  count, reached through another history (the capture session's status
  visits are not the smoke's). Mutations of the live binding: 3 of 4 killed (a sprite's
  TEX0, the glyph flushes not built, the background's 00207D00); the
  survivor (the style record's glyph byte read from its flag byte) is
  equivalent on this route: the white record's colour word already has
  0x80 in its top byte, which the glyph byte is ORed into.
- **Unchanged elsewhere.** `make test-level-smoke` passes (rand order, the
  render context's 307 status frames and their step V lists, the audio
  rows); its per-tick log is identical to a build of the branch head
  without this step on all 1,981 ticks, every field. The GPU renderer's
  presented frames at three BATTERY ticks (the page's first frame, the
  notice at port frame 2982, the list) are byte-identical to that build's.
  `make all` 0 warnings.

## 3d. Step 3, second part: the BATTERY page in the GS field (2026-10-20)

The Original profile now draws every BATTERY page frame (the battery take's
ITEM / BATTERY page with its notice, the panel's BATTERY page) as the
original's GS draws it, and presents that field. Four pieces:

- **The frame** (`em_status_gs_page`): em_status_runtime_render's BATTERY
  draw asks `em_sgp_field_claim`; with the GS frame enabled the GPU draws
  nothing for the page (em_battery_ui_render is not called) and the message
  service's GPU glyph strips are not drawn over it (em_message_live_render:
  their packets are in the list). At step V, after 001D2300's kick and the
  load veil's frame, `em_sgp_kick` walks the kicked list (em_rcl_kick; DMA
  tags CNT, NEXT, REF, REFS, CALL, RET, END, TTE off; the data at original
  addresses in the render context's storage) into its VIF stream, keeps the
  DIRECT data (any other VIF code faults: a status page's list has no VU1
  code), and hands the GIF data, the head included, to
  `em_gfx_gs_gif_frame` with the slot's draw environment's FRAME_1 /
  SCISSOR_1 (em_rcl_draw_env). A BATTERY draw whose page built no packets,
  a list that CALLs the background, or any refusal faults.
- **The model** (`em_gs_world_gif_frame`, src/gs/em_gs_world.h): the
  recorder's checks over the stream (every textured kick's TEX0 known and
  reading resident or drawn memory; a host-to-local transfer's blocks
  resident from the transfer on: the glyph uploads to block 0x1B00 are in
  the list), then the stream whole through the model that holds the GS
  registers (the parser, or the direct worker), strict mode, on the game's
  thread while the workers wait (the parser with a decoded texture cache of
  its own for that frame: p95 8.6 ms a page frame on this Mac; without it
  about 20 ms), presented as a list frame (its XYOFFSET_1, the half line,
  is the one the stream leaves). The original's lists set every state
  register their predecessor set (the five captures run from a reset model
  give the same field), so the frame does not depend on the world frames
  before it.
- **The memory the list reads.** The page module's chunk (module 0x21, the
  BATTERY atlas, and every page module: one VIF1 chain of whole-page
  PSMCT32 transfers, MODULE_LOADER.md) reaches the model as the area
  load's uploads do (em_status_runtime's loader_chain, em_gfx_gs_upload);
  00200970(1)'s restore (library slot 0x35 and the player texture packet)
  does too, as em_gs_texture's restore step blocks (em_gs_texture_step_chain:
  one 8 x 8 PSMCT32 transfer per block, the same bytes); the boot's
  001CCB10 (decomp func_001CCB10.c / func_001CCBD0.c, both byte-matched)
  clears blocks 0x1B00..0x1B80 (the glyph strip page) and uploads the grey
  ramp CLUT to 0x1B67 (em_uip_001CCB10_chain, its 001CCE80 header the
  oracle-tested transfer_header; em_sgp_install sends it). Every block the
  five captured lists read comes from module 0x21's step, the list's own
  glyph transfers, or 001CCB10.
- **The row rule.** In 19 + 26 of the port's 369 page frames the
  background's wide layer (corners bottom to top, from above the field)
  drew a row that the row rule's open variants read differently, and strict
  mode refused it. Two designed fork probes (decomp
  `build/status_field_capture/probe_rows.py` p14_rows and the held-out
  `probe_rows2.py` p15_rows_holdout, hidden, under the run lock, about 2 s
  each; GS_EXACT.md 3.4) measured the rule: binary32 accumulation from the
  TOP corner at the first row DRAWN of V - h (h = 0.5 bilinear), the start
  (vT - h) + p d, and the same sum order for the columns. Every pixel of the
  832 probe sprites fits; the rule before fits 226 of p14's 448, and the
  other sum orders leave 512 / 72 pixels of p15 off. Strict mode no longer
  refuses UV sprites (GS_EXACT.md section 6).

Proof:

- `make test-status-gs-page` (extended; about 17 s, EM_TEST_FULL=1 about
  76 s): with EM_PRESENT_LOG, all 261 BATTERY frames to the battery take
  (369 through the panel, EM_TEST_FULL=1) are presented as GS fields; the
  fields of port frames 2983 and 3083 (route 01's f300 and f400 by the
  counts of section 3b) hash equal to the fields the original displayed;
  001CCB10's CLUT kick equals GS block 0x1B67 in every capture (3; 5 with
  EM_TEST_FULL=1). EM_TEST_FULL=1 runs the game again with frame captures at
  those two frames: the presented picture, the overlay pass included, at
  every field pixel's place (test_fb2_pixels.shown_field) is the displayed
  field, 0 of 114,688 pixels off at both. Route 03's f440 / f500 are not
  compared by pixels: their backgrounds are the shared D_002655A0 at
  another step count (section 3b).
- `make test-status-field-reference`: the five captured lists and all six
  probes (p10 .. p15) bit-exact in both modes, nothing refused.
- `make test-gs-raster-reference`: 703 of 906 bit-exact as before (931 of
  1,158 with EM_TEST_FULL=1), its output line for line the same as the
  branch head's but for the timings; its three UV strict cases are now
  controls.
- `make test-dof-pass-reference` (EM_TEST_FULL=1): the 8 captures bit-exact.
- `make test-gs-world` (thread sanitizer): new GIF frames (a transfer and
  the sprites reading it in the stream) draw the field one EmGs draws from
  the same memory, with the same fields and memory under 1, 2, 3 and 8
  workers; a read of unwritten memory and a GIF frame inside a recording
  fault.
- **Unchanged elsewhere.** `make test-level-smoke EM_TEST_FULL=1` passes
  whole (the main route through the AREA01 arrival, present-again with its
  3 status entries, and the side, aim, damage, branch, options and audio
  runs; the status_pages side run's page module loads now reach the model
  too). Against a build of the branch head over the same main-route run:
  the 13,813-tick log is identical line for line, and of the 15,466
  committed frames (EM_PRESENT_LOG) exactly the 369 BATTERY page frames
  differ (GPU frames before, GS fields now); every other frame's kind and
  field hash is the same, so the world fields, and with them the fb2
  harness's points, are unchanged (its quick point passes as before).
  `make test-ui-packet-reference` passes; `make all` 0 warnings.
- The GPU renderer (EM_GPU_RENDERER=1, the Enhanced profile's path) is
  unchanged: no field is claimed, em_battery_ui_render and the GPU glyph
  strips draw the page as before (the d3d12 / Vulkan backends refuse a
  GIF frame and never get one: their GS frame is off).

## 3e. Step 3, third part: the ITEM root in the GS field (2026-10-20)

The Original profile now draws every ITEM root frame (0020EE50 state 1:
0020F170 and 0020F2A0, the root of ITEM with its five regions, the analog
glow and, while a region is lit, its help line) as the original's GS draws
it, and presents that field.

**What the original's list is (measured).** Hidden fork captures of the
root (section 4: the fork state slot12_status_root, as it is and with the
port's neutral stick 0x80 held) show a DIRECT-only list (no VU1 code: the
root draws no model; section 4's earlier note said otherwise without a
capture): 86,432 GIF bytes, 1,553 primitives into the field: the clear,
0020A7A0's background, 0020F170's and 0020F2A0's UV sprites and 0020AC70's
sixteen fans. Each fan is 001D66A0 (through the forwarder 00208AB0): a CNT
packet of 0x86 quadwords, PRIM 0x4C (an additive Gouraud triangle strip),
33 centre / rim vertex pairs (64 triangles, 32 of them not degenerate).
The CPU GS model draws all four captured lists bit-exact in both modes, all
of local memory (`make test-status-field-reference`), so the Gouraud
triangles needed no new rule.

**The builders.**
- `em_uip_001D66A0` (em_ui_packet_original; decomp src/func_001D66A0.c is
  NEARMISS, the .s followed for every operation and operand order): the
  fan's EE FPU arithmetic on em_ee_float (MULA / MADD / MSUB included);
  the four sin / cos results (0011E2A8 / 0011DE90 of the angle and of
  pi / 32) come from the caller's workers, float_to_int (66 calls) from
  the memory callbacks; every value is computed before the first store, a
  cursor not quadword aligned is refused (the original's quadword store).
- `em_item_root_draw_0020F170` / `em_item_root_draw_0020F2A0`
  (em_item_root; decomp src/func_0020F170.c and src/func_0020F2A0.c, both
  byte-matched C): the leaf calls, in order, with the original's
  arguments; 0020F2A0 is entered after 0020D930 (the caller's hover
  update) and calls 0020AC70 with 248.0 / 208.0 (D_700038A0) and reset 0.

**The binding.** em_status_runtime's ITEM worker calls them at their call
time through a sink (`em_status_runtime_set_item_sink`, bound by
em_status_gs_page in both profiles): 0020F170's 0020A7A0 steps the shared
D_002655A0 there (em_status_background_live_step; em_item_ui draws that
step's sprites in the GPU renderer, `em_item_ui_background_stepped`,
instead of stepping again), and 0020AC70 becomes 00207D00(1, 1) and the
sixteen fans: em_item_trail_step_fans hands each 00208AB0 call (its
vector, its colour int, its angle and the four worker results the fan's
triangles use) to the sink, which builds 001D66A0(1, pos, {c, c, c, 0},
D_00273580, angle). The colour quadword's fourth word is a stack word
0020AC70 never writes (its frame's top word). Measured: every captured
fan holds 0 there (test_ui_packet_reference's decode asserts the colour
quadword is (16, 16, 16, 0)), so the sink passes 0. Why the word is 0 is
a hypothesis, not measured: it may be the top word of the 128-bit $ra
that 0020D930, called just before at the same depth, saved. The word is
the centre vertex's alpha. Blend mode 1 (additive, FIX 0x80) does not use
it for the colour, but the Gouraud-interpolated alpha is written to the
framebuffer's alpha bits, so a nonzero value would change GS local memory
(the all-local-memory checks pass because it is 0 in every capture).
D_00273580, the rim colour, is sixteen zero bytes of the ELF's data that
nothing writes. em_status_runtime_render's DRAW_ITEM claims the
field as DRAW_BATTERY does (em_sgp_field_claim); the help line's glyph
runs are the message service's packets (section 3b). The dump's records
carry flag 2 for an ITEM root frame and, with flag 4, the 96 bytes of
D_002655A0 before the frame's 0020A7A0 (em_status_gs_page.h).

Proof:

- `make test-item-trail-reference` (extended, about 10 s): on 43 ticks of
  stick history the sixteen fans built natively (em_item_trail_step_fans'
  sink into em_uip_001D66A0, the colour words as the binding passes them)
  equal the packets the original instructions of 0020AC70 / 001D66A0
  write, every byte of a filled area (1,486,080 bytes) and the cursor; and
  001D66A0 alone over 400 cases (random positions, colour words, slots,
  cursor offsets and worker results: the sin / cos hooks return the same
  random bits to both): every byte of a filled area (1,068,800), the
  cursor, the four worker calls' arguments and order, no store of the
  original outside its packet, its cursor and its stack; fail-stop: an
  unaligned cursor and a failing float_to_int write nothing.
- `make test-item-root-reference` (extended): 0020F170 and 0020F2A0
  executed (tools/export_item_root.py's executor) for the hover byte 0..7
  and 0xFF: their 185 leaf calls, in order, equal the native draws'; a
  refusing worker at any of them stops the draw.
- `make test-ui-packet-reference` (extended): the four captured ITEM root
  chains decode into the builders (a fan at rest: every ring slot of zero
  magnitude, its angle from the capture's ring) and the native builders
  rebuild them byte for byte (97,325 written bytes each; the fans' sin /
  cos by the live workers em_item_sdk_math, the 0x7F stick's angle
  -3 pi / 4 among them); the rebuilt list drawn: the displayed field, no
  word of local memory off.
- `make test-status-gs-page EM_TEST_FULL=1` (section 6 of the test; `--item`
  alone about 96 s, the whole EM_TEST_FULL=1 run about 5.5 min): the level smoke's status_pages side run with the dump.
  All 1,650 dumped frames decode; its 54 ITEM root frames are each the
  background, 0020F170's and 0020F2A0's packets (and the help line's glyph
  runs) and are all presented as GS fields; the 45 at rest with hover 0
  equal the capture slot12_status_root_pad8080 f0040 in every call after
  the background. The original was then given the port's D_002655A0 of
  port frame 3467 at its loop top 39 (capture.py CAPTURE_WRITE, the only
  write; captures slot12_status_root_pad8080_bg3467 f0040 / f0041): port
  frames 3468 and 3469 equal them in every call (549, the background
  included; 97,283 written bytes equal the builders' and the capture's),
  their presented fields hash equal to the displayed fields, and the
  presented pictures, the overlay pass included, are 0 of 114,688 pixels
  off at both.
- Mutations: of em_uip_001D66A0, 6 of 7 killed (MSUB as MADD, the rim's
  0.5 as 0.8, the quadword count, an unwritten rim word, the update order,
  the alignment check); the survivor (MADD as MUL then ADD) equals the
  original unless a product overflows binary32, which no trail input
  reaches (|x|, |y| < 4096, radius at most 44, |sin|, |cos| at most 1).
  Of the draws, 4 of 4 (a region's colour, 0020F170's blend dropped,
  0020AC70's y, the lit region); the trail sink's vector, 1 of 1; the live
  binding (test_status_gs_page --item), 3 of 3 (the fan colour's fourth word as
  the colour, 0020AC70's 00207D00(1, 1) dropped, 0020F170 not called).
- **Unchanged elsewhere.** Against a build of the branch head (e47a495):
  the main route through the AREA01 arrival, its 13,813-tick log identical
  and all 15,070 committed frames of the same kind and field hash (no
  ITEM root frame on it); the status_pages side run, its 5,674-tick log
  identical and of its 6,932 committed frames exactly the 54 ITEM root
  frames differ (GPU frames before, GS fields now). The GPU renderer
  (EM_GPU_RENDERER=1, the Enhanced profile's path): the side run's tick log
  identical and the presented frames at four ITEM root ticks (one lit, with
  its help line) byte-identical; that comparison was one run against a
  build of the branch head, not a committed test.
- **The GPU renderer's half of the binding.** `make test-item-ui-reference`
  (its fixture, tests/item_ui_test.c): after em_item_ui_background_stepped
  the next render draws that step (its token, the ITEM tile's rectangle
  the render's own step is given) and does not step D_002655A0 itself; the
  token is consumed, so the render after it steps on its own; a refused
  draw fails the render and is consumed too. Mutations 3 of 3 killed (the
  token not consumed, the stepped draw skipped, the wrong token). Not
  covered by a committed test: em_status_runtime's item_background handing
  the sink's token to em_item_ui_background_stepped (its fixture,
  `make test-status-runtime`, does not link, below), and a live
  once-per-ITEM-root-frame count of em_status_background_live_steps in the
  GPU renderer's run (only the one-off comparison above).
- `make test-item-ui-reference`, `make
  test-item-sdk-math-reference`, `make test-status-field-reference`
  (EM_TEST_FULL=1), `make test-level-smoke` pass; `make all` 0 warnings.
  `make test-status-runtime` does not link at the branch head already
  (step 3d's em_sgp_* and em_gfx_gs_* calls have no stubs in its
  fixture); its fixture gained this step's stub only.

Not compared by pixels: the lit frames and those of a moving stick (their
fans hold the stick's history, which no capture shares yet), and the page
transitions into and out of the root (section 5).

## 3f. Step 3, fourth part: EQUIPMENT and EVENT in the GS field (2026-10-21)

The Original profile now draws every frame of the ITEM children EQUIPMENT
(00214570) and EVENT (00215870) as the original's GS draws it, and
presents that field. HEALING (002160B0) was not bound then: its 0020AE40
call (flags 8) draws 00208AD0's health gauge, whose arcs go through
002082B0, a builder translated later (section 3i).

**What the original's list is (measured).** Hidden fork captures from the
state slot12_status_root (section 4: the stick to the region, Cross, the
page open; EQUIPMENT opens at loop top 31, EVENT at 33, after 0020EE50
state 3's module load 0x20 / 0x22) show DIRECT-only lists (no VU1 code):
EQUIPMENT 108,400 GIF bytes, 549 primitives (the clear, 0020A7A0's
background over TEX0 0x200425859D422100, 0020AE40's plates, 0020B210's
rows, 0020B0D0's arrows and the description's four tall glyph runs);
EVENT 52,000 bytes, 525 primitives (an empty list: no event item is
owned). The page's own text in these frames is the message service's
(001FE070 / 001FCF10: its glyph uploads and flushes, bound since 3b); the
pages call 001CBA50 / 001CC1E0 and 00207F80 directly in no captured frame.
The frame whose Circle leaves EQUIPMENT (state 1's 0x20 test returns
before any leaf) builds no slot-1 packet at all: its list is the head, one
primitive (the clear), captured at loop top 72. The CPU GS model draws all
seven captured lists bit-exact in both modes, all of local memory
(`make test-status-field-reference`).

**The binding.** `em_status_pages_live` has a packet sink
(`em_status_pages_live_set_sink`, bound by em_status_gs_page in both
profiles). On a tick of a bound page every leaf reaches it at its call
time, in the call order, before em_page_draw records it for the GPU
renderer: 0020A7A0 steps the shared D_002655A0 there
(em_status_background_live_step; em_page_draw draws that step,
`em_page_draw_background_step`, instead of stepping again at the
render), 00207D00 and 00207E40 become their packets as the BATTERY page's
do, 00207F80 and the text runs go to the BATTERY page's glue (s_rectangle,
s_text; a text run without a style record or with a slot other than 1
faults). A leaf with no builder (00207D90, 00208040, 00208AD0's gauge,
0020AC70's trail, 001B0000's models) faults on a bound page.
em_status_runtime_render's DRAW_PAGE claims the field for a bound page's
frame through `em_sgp_field_claim_page`, which, unlike em_sgp_field_claim,
accepts a frame whose page built no packets (the Circle frame: the
original kicks the head alone then). The dump marks a bound page's frame
with flag 8.

**Field parity.** The captured page frames T = 60 / 62 draw into FBP 0x38
with the half-line offset (XYOFFSET_1 Y 1936.5), T + 1 into FBP 0 (1936.0).
A first pair of written-background captures was taken against port frames
of the other parity (FBP 0 first): every call equal, but every field pixel
a few levels off (the background's bilinear sprites sampled half a line
apart); replaying the captured list over the port's own GS memory (a
scratch dump) drew the displayed field exactly, so the memory was right
and the parity the difference. Those captures were deleted; the pairs
below are against port frames of the captures' parity.

Proof:

- `make test-status-gs-page EM_TEST_FULL=1` (section 7 of the test, the
  same status_pages run as section 6; `--item` alone runs both, about
  90 s): all 1,696 dumped frames decode; its 100 bound page frames are
  all presented as GS fields: 54 equal the capture
  slot12_status_root_equipment f0060 and 44 slot12_status_root_event
  f0062 in every call after the background, and 2 are empty (port frames
  3450 and 3534, the Circle frames), each presenting exactly the displayed
  field of slot12_status_root_equipment_circle f0072. The original was
  given the port's D_002655A0 of port frame 3421 (EQUIPMENT) and 3511
  (EVENT) at loop top T - 1 (capture.py CAPTURE_WRITE, the only write):
  port frames 3422 / 3423 equal slot12_status_root_equipment_bg3421 f0060
  / f0061 and 3512 / 3513 equal slot12_status_root_event_bg3511 f0062 /
  f0063 in every call (627 and 529, the background included; 85,413 and
  62,391 written bytes equal the builders' and the capture's), their
  presented fields hash equal to the displayed fields, and the presented
  pictures, the overlay pass included, are 0 of 114,688 pixels off at all
  four and at the Circle frame 3450.
- `make test-ui-packet-reference EM_TEST_FULL=1`: the seven new captured
  chains decode into the builders and are rebuilt byte for byte (16
  chains now), each drawn to the displayed field.
- Mutations of the live binding (test_status_gs_page --item): 3 of 5
  killed (EVENT not bound, the background stepped at the render, an empty
  frame claimed through em_sgp_field_claim). The survivors (the tall text
  run's style dropped, a text run handed to the small font) are
  equivalent on this route: no bound frame calls 001CBA50 / 001CC1E0; the
  text path was then reduced to the BATTERY page's verified s_text.
- **Unchanged elsewhere.** Against a build of the branch head with round
  3e's change (e47a495 + that patch): the main route through the AREA01
  arrival, its 13,813-tick log identical and all 15,070 committed frames
  of the same kind and field hash; the status_pages side run, its
  5,674-tick log identical and of its 6,932 committed frames exactly the
  100 EQUIPMENT / EVENT frames differ (GPU frames before, GS fields now).
  The GPU renderer (EM_GPU_RENDERER=1): the side run's tick log identical
  and the presented frames at four bound-page ticks (two EQUIPMENT, one
  EVENT, the Circle frame) byte-identical (one run against that build,
  not a committed test). `make test-status-runtime` links and passes again
  (its fixture stubs the GS frame off: em_frame_gfx, em_gfx_gs_upload,
  em_gfx_gs_world_enabled, em_sgp_field_claim, em_sgp_field_claim_page);
  `make test-status-gs-page`, `test-status-pages-reference`,
  `test-item-ui-reference`, `test-status-field-reference` (EM_TEST_FULL=1)
  and `test-level-smoke` pass; `make all` 0 warnings.

Not compared by pixels: EQUIPMENT with an equipment entry selected or a
scrolled list, EVENT with an event item (its 0020CCB0 marker), and the
transitions into and out of the pages (0020EE50 state 3's module-load
frames, the frames after the Circle frame): section 5.

## 3g. Step 3, fifth part: DATABASE in the GS field (2026-10-21)

The Original profile now draws every frame of the hub's DATABASE page
(00214020, page 3 of the hub) as the original's GS draws it and presents
that field: the category list, a record, the category step, the list's
scroll (state 2) and a blank entry (state 3), the frame Circle leaves on,
and the key take's record and list.

**What the original's list is (measured).** Hidden fork runs from the
state slot14_status_hub (section 4: the stick down, Cross; Cross on the
first entry, id 0, the one record owned there; Cross; right; up with the
cursor at the top; Cross on a blank entry; Circle) show DIRECT-only lists
(no VU1 code). The page opens at loop top 33 (state 0 runs into state 1
in one iteration; loop tops 30..32, the last frames of the page module's
load, page core phase 3 step 1 from loop top 12, build no slot-1
packet); its list is 0020A7A0's background, 002131B0's frame
(blend 0, four sprites, blend 3, two or three), 002134C0's arrows or (the
record) its page numbers, 001CBA50(1, 0x870 / 0x898, 0x7AC, 0x10, 0x10,
the number, D_00275870), and the message service's glyph runs (the
category title, the entries' names, the record's text): 571 calls the
list (536 primitives), 665 the record (548), 547 the next category and
state 3 (531), 549 the scroll: 00213CC0's two 00207D90 packets, the list
window (70, 70)-(490, 165) and then the whole field (0, 0)-(512, 224),
with nothing between them on these frames (the nine help lines are blank
entries, which draw no glyph). Circle (state 1's 0x20 test) returns before
any leaf: the head alone, one primitive, at loop top 182. Every list of
loop tops 30..186 was captured (light: the list's slot and its chain,
`capture_lists.py`, section 4): the visit shows 8 distinct pages after the
background (the list, the record, the frame Cross leaves the record on,
right held, the next category and state 3, up held, the first scroll
frame, the scroll). The CPU GS model draws all fourteen full captures
bit-exact in both modes, all of local memory (`make
test-status-field-reference`), and the builders rebuild their chains byte
for byte (`make test-ui-packet-reference`, whose decoder now reads
00207D90's packet).

**The background's length.** 0020A7A0 draws 513 calls, or 514 while
layer 2's burst runs (its timer negative: em_status_background.h, the
original-instruction oracle `test-status-background-reference`). Every
earlier compared frame had the burst; the side run's last DATABASE visit
has frames without it (port frames 7060..7157), so test_status_gs_page
now finds the background's length frame by frame (background_calls) where
it compares DATABASE pages.

**The binding.** em_status_pages_live binds 00214020 to its sink
(bound_page) and the sink gains 00207D90 (`scissor`; em_status_gs_page's
s_scissor, em_uip_00207D90): on a bound page 00207D90 builds its packet
at its call time, as the other leaves do, before em_page_draw records it
for the GPU renderer (a page not bound records it only, as before).
002134C0's page numbers are 001CBA50 runs with a style record (D_00275870)
and go to the BATTERY page's verified s_text through p_text. 00213A00's
and 00213CC0's help lines (001FCF60) are the message service's glyph runs
(bound since 3b).

**The side run.** The status_pages side run's first DATABASE visit (the
list, right, Cross on a blank entry) is kept, and a second visit with the
original's visit's steps is added at the end of the script (START, the
list, Cross on id 0, Cross, right, up, Cross, Circle twice, START), so
every frame before it keeps its place and the written-background pairs of
3e and 3f stay valid.

Proof:

- `make test-status-gs-page EM_TEST_FULL=1` (section 8 of the test, the
  same status_pages run as sections 6 and 7; `--item` alone runs the
  three, about 2 min): every one of the run's 329 DATABASE frames (its
  three visits: 2894..2981, the key take's 5648..5711, 6982..7158) is
  presented as a GS field, and every one that built packets opens with
  the background and 002131B0's packets. The first hub visit's 3 distinct pages after the
  background are pages of the original's visit; the last visit's 8 are
  exactly the original's 8 (both ways). The empty frames (the Circle
  frames 2981 and 7158, and the key take's first frame 5648, whose state
  0 with the request returns before any leaf) present the displayed field
  of the original's Circle frame f0182. The original was given the
  port's D_002655A0 of port frames 6989 (the list), 7019 (the record),
  7095 (the scroll; no burst) and 7109 (state 3) at loop top T - 1
  (capture.py CAPTURE_WRITE, the only write): port frames N + 1 / N + 2
  equal the captures T / T + 1 (44 / 45, 70 / 71, 128 / 129, 156 / 157)
  in every call (571, 665, 548, 546), the written bytes equal the
  builders' and the capture's, their presented fields hash equal to the
  displayed fields, and the presented pictures, the overlay pass included,
  are 0 of 114,688 pixels off at all eight and at the Circle frame 7158.
- `make test-level-smoke-side` (check_status_pages): the side run's 329
  DATABASE page calls, the new visit's record, scroll and blank entry
  included, replayed through the original instructions, every callee
  entry and view byte equal.
- `make test-status-field-reference EM_TEST_FULL=1`: 30 lists bit-exact
  (14 of them DATABASE's); `make test-ui-packet-reference EM_TEST_FULL=1`:
  30 captured chains rebuilt byte for byte and drawn to the displayed
  field.
- Mutations of the live binding (test_status_gs_page --item):
  5 of 5 killed (DATABASE not bound, 00207D90 not sunk, its corners
  transposed, the text runs not sunk, the text run's style record
  dropped; the last two kill the record frames, whose page numbers are
  001CBA50 runs).
- **Unchanged elsewhere.** Against a build of the same tree with only
  DATABASE unbound (the side run's new script included): the main route
  through the AREA01 arrival, its 13,813-tick log identical and all
  15,070 committed frames of the same kind and field hash; the
  status_pages side run, its 5,922-tick log identical and of its
  7,180 committed frames exactly the 329 DATABASE frames differ (GPU
  frames before, GS fields now). The GPU renderer (EM_GPU_RENDERER=1): the
  side run's tick log and present log identical and the presented frames
  at seven DATABASE ticks (the first visit's list; the last visit's list,
  record, scroll, state 3 and Circle frame; the key take's record)
  byte-identical (one run against that build, not a
  committed test). `make test-status-runtime`, `test-status-gs-page`,
  `test-status-pages-reference`, `test-item-ui-reference`,
  `test-level-smoke` and `test-level-smoke-side` pass; `make all` 0
  warnings.

Not compared by pixels: the key 0x32 take's record and list (no capture:
the original's take of the key is not captured; checked by structure),
the take's first frame (it builds no slot-1 packet in the port; the
original's is not captured),
DATABASE's entry with more than one record page (its arrows and the
page turn), and the transitions into and out of the page (loop tops
30..32 build no slot-1 packet in the original; the port's frames there
are not bound pages): section 5.

## 3h. Step 3, sixth part: SPR4 and its part pages in the GS field (2026-10-21)

The Original profile now draws every frame of the hub's SPR4 page
(00211970, page 2 of the hub) as the original's GS draws it and presents
that field: the part selector (002121A0 / 002125B0 / 00212B60 with
0020AC70's analog glow, at rest and with the stick moving), its part pages
(states 4..8: 00218D90 LOWER U.R.S., 00217090 UPPER U.R.S., 00218640
SCOPE, 002177B0 MULTI, 00217FA0 SELECTOR SWITCH; the side run opens
LOWER U.R.S. and SELECTOR SWITCH from the hub, the AIM side run aim_burst
SELECTOR SWITCH), SELECTOR SWITCH's prompt,
Yes and commit, the frames of states 0, 2 and 3 (a part page module's
load), and the magazine 0x10 take's notice.

**What the original's list is (measured).** Hidden fork runs from the
state slot14_status_hub with the side run's SPR4 steps
(`build/status_field_capture/spr4/drive.py`, section 4: the stick right,
Cross; hold 30; the stick down-left to hover 6, Cross into LOWER U.R.S.,
hold 40, Cross on its equipped entry (refused), hold 30, Circle to the
selector; hold 30; the stick right to hover 4, Cross into SELECTOR SWITCH,
hold 40, down, hold 20, Cross (the prompt), hold 10, left (Yes), hold 10,
Cross; Circle to the hub, each step over the original's own page core
bytes) give its lists; the fourteen full captures' are DIRECT only (no
VU1 code). The selector's (f0046: 575 calls, 1,564 primitives) is the
background, 8 blend packets, 536 UV sprites with the background's, 12
glyph uploads and 3 small-font strips (001CBA50's number fields) and
0020AC70's sixteen 001D66A0 fans, at rest centred on 0020AC70's base
(212, 170), which 002125B0 stores to D_700038A0 before the call, plus
(1792, 1824); LOWER U.R.S.'s (f0100: 606 calls, 549 primitives) is the
background, 7 blends, 528 sprites, 67 glyph uploads and 4 tall-font
strips (the list's glyph runs); SELECTOR SWITCH's prompt (f0280) adds one
00207F80 marker (0020CCB0). States 0 (the trail reset 0020E020), 2 and
3 (the part module's load) build no slot-1 packet: the head alone, one
primitive. Every list of loop tops 7..337 of the visit was captured
(light: `capture_lists.py`, section 4): 14 distinct pages at rest after
the background, each fan by its packet's bytes. The visit's frames of a
moving stick are the drive's input timing: it reads the page core after
the step, so its stick and Cross reach the page two loop tops later than
the side run's relative to the selector's 0020E020, and the ring of
0020AC70 (D_00821300, the cursor D_00275C90) holds another history. The
aligned schedule (`spr4/aligned_schedule.json`: the same steps, the stick
reaching the page on the 31st 0020AC70 call after the selector's reset and
Cross on the 33rd, the 32nd and 34th after the reload) has the side run's;
its lists at loop tops 58..68 and 194..204 were captured too. The CPU GS
model draws all fourteen full SPR4 captures bit-exact in both modes, all
of local memory, the two of a moving stick included (`make
test-status-field-reference`), and the builders rebuild the twelve at rest
byte for byte (`make test-ui-packet-reference`; its decode reads a fan at
rest only, now from either base: FAN_REST).

**The binding.** em_status_pages_live binds 00211970 (bound_page): its
tick runs the selector and the part pages (one page address), so all six
draw through the sink. 0020AC70 on a bound page sends its 00207D00(1, 1)
to the sink first (decomp src/func_0020AC70.c: the ring step writes no
packet), then em_item_trail_step_fans hands each 00208AB0 call to the
sink's new `fan` (em_status_gs_page's p_fan: the ITEM root's s_fan, the
colour quadword's fourth word 0 as there; every SPR4 capture's fans hold
0 there too, which test_ui_packet_reference's decode asserts at rest and
the moving-stick pair's written bytes cover). em_page_draw still records
the triangles for the GPU renderer as before. The dump keeps up to 4,000
frames (EM_SGP_DUMP_FRAMES; the side run now dumps 1,991).

Proof:

- `make test-status-gs-page EM_TEST_FULL=1` (section 9 of the test, the
  same status_pages run as sections 6 to 8; `--item` alone runs the four):
  all 322 SPR4 frames of the run (the hub visit 3001..3285, the 0x10 take
  6044..6104) are presented as GS fields. The hub visit's 14 distinct
  pages after the background (88 selector, 64 LOWER U.R.S. and 81
  SELECTOR SWITCH frames) are exactly the 14 of the original's visit at
  rest and the aligned schedule's (both ways, each fan by its GIF data's
  bytes), and the aligned schedule's frames of a moving stick are port
  frames 3032..3034 and 3156..3158, frame for frame. Its 29 empty frames
  (3001, 3035..3046, 3111, 3124, 3159..3170, 3264, 6044: states 0, 2
  and 3, and the Circle frame leaving LOWER U.R.S.) present the displayed
  field of the original's state 3 frame f0076 (no slot-1 packet). The
  original was given the port's D_002655A0 of port frames
  3009 (the selector), 3059 (LOWER U.R.S.), 3181 (SELECTOR SWITCH), 3229
  (its prompt), 3241 (Yes) and, under the aligned schedule, 3031 (the
  moving stick) at loop top T - 1 (capture.py CAPTURE_WRITE, the only
  write): port frames N + 1 / N + 2 equal the captures T / T + 1 (46 / 47,
  100 / 101, 240 / 241, 280 / 281, 292 / 293, 62 / 63) in every call (575,
  606, 596, 573, 573, 646), the written bytes equal the builders' and the
  capture's (the moving fans' GIF data the port's and the capture's: their
  builder is test_item_trail_reference's), their presented fields hash
  equal to the displayed fields, and the presented pictures, the overlay
  pass included, are 0 of 114,688 pixels off at all twelve and at the
  empty frame 3001 (against f0076).
- `make test-level-smoke-side` (check_status_pages): the side run's SPR4
  page calls replayed through the original instructions, every callee
  entry and view byte equal, as before (the binding changes no page
  state).
- `make test-status-field-reference EM_TEST_FULL=1`: 44 lists bit-exact
  (14 of them SPR4's); `make test-ui-packet-reference EM_TEST_FULL=1`: 42
  captured chains rebuilt byte for byte and drawn to the displayed field.
- Mutations of the live binding (test_status_gs_page --item): 4 of 4
  killed (SPR4 not bound, 0020AC70's 00207D00(1, 1) not sunk, its fans
  not sunk, the blend after the fans).
- **Unchanged elsewhere.** Against a build of the same tree with only
  SPR4 unbound: the main route through the AREA01 arrival, its
  13,813-tick log identical and all 15,070 committed frames of the same
  kind and field hash; the status_pages side run, its 5,922-tick log
  identical and of its 7,180 committed frames exactly the 322 SPR4 frames
  differ (GPU frames before, GS fields now). The GPU renderer
  (EM_GPU_RENDERER=1): the side run's tick log and present log identical
  and the presented frames at seven SPR4 ticks (the selector at rest and
  with the stick moving, LOWER U.R.S., SELECTOR SWITCH, its prompt, the
  selector after the commit, the take's notice) byte-identical (one run
  against that build, not a committed test). `make test-status-pages-reference`,
  `test-item-trail-reference`, `test-item-ui-reference`,
  `test-level-smoke` and `test-level-smoke-side` (the AIM side runs'
  aim_burst SPR4 visit among them) pass; `make all` 0 warnings.

Not compared by pixels: the magazine 0x10 take's notice (no capture: the
original's take of the magazine is not captured; checked by structure: its
frames are the selector's page), the part pages the compared runs do
not open (UPPER U.R.S., SCOPE, MULTI: bound with the rest), and the transitions around the page (section 5): the
page core's module loads (the load from the hub before port frame 3001,
the reloads 3112..3123 after LOWER U.R.S.'s Circle and 3252..3263 after
SELECTOR SWITCH's commit, and from 3286 the frames Circle leaves SPR4 for
the hub on) are drawn by the GPU renderer, while the original's lists
there are the head alone (loop tops 7..30, 146..169, 302..325 and
335..337). The part module's load (states 2 and 3) is 12 frames in the port
and 21 in the capture (the port's module loader runs at host speed by default;
not examined further here); both are the head alone.

## 3i. Step 3, seventh part: HEALING in the GS field (2026-12-07)

The Original profile now draws every frame of the ITEM child HEALING
(002160B0) as the original's GS draws it and presents that field, the
health gauge 00208AD0 included (lane FIN-SWEEP round 2, FINISH_LINE.md
L18).

**The arc builder.** 00208AD0 draws its ring with five calls of 002082B0
(byte-matched C in the decomp, `src/func_002082B0.c`): the whole ring
(180..540), the coloured ring (its colour pair by health > 35), the two
60-degree sweep bands either side of the angle 180 + 12 x ((UI+0x20 / 2)
mod 30), and the dark sector from the health's angle. New
`em_uip_002082B0` (em_ui_packet_original.c) builds its packet: the column
count |float_to_int((end - start) / 16)| and the last column's fraction,
the two colour ramps of 001028D0 (VSUB), 00102850 (DIV Q = 1 / (count + 2),
MULQ) and 001028B8 (VADD) through the measured VU0 model, each vertex pair
at x + 0.8 (16 r sin) and y + 0.5 (16 r cos) (separate MUL and ADD), the
colours and positions through 001281C0, and the packet: the CNT tag, the
cleared quadword with DIRECT, the A+D GIF tag, PRIM 0x14C, then the
REGLIST tag (n | 0x8000, regs RGBAQ / XYZ2 twice) and n = count + 2 vertex
pairs. Everything is computed before the first store, so a refused worker
or a count beyond 0xFE writes nothing. The original's scratchpad ramps
(0x70003600..3F) are not modelled (nothing reads them after the call).
EmUipMemory gained its sin / cos worker (`trig`); the live one is the
collision world's em_sdk_math_original 0011E2A8 / 0011DE90.

**The binding.** HEALING is a bound page (em_status_pages_live's
`bound_page`); 00208AD0's leaves (its blends, the marker rectangle, the
three number texts through 001CBA50 and the arcs) reach the sink at their
call time as the page's own leaves do, then the GPU record as before; the
gauge no longer faults through `unsunk`. em_status_gs_page's sink gained
`arc` (em_uip_002082B0 on slot 1).

**Proved.**
- `make test-ui-packet-reference`: 002082B0 against the original
  instructions (A part; the EE interpreter runs 002082B0, its VU0 helpers
  and the original 0011E2A8 / 0011DE90): the gauge's own records over
  spans from 0 to 254 columns, either direction, with and without a
  fraction, and random records; every byte of the area, the cursor and
  the stores (the packet, the cursor word, the scratchpad ramps) equal, and
  equal again with the live game's translated sin / cos. Quick 14 bands,
  EM_TEST_FULL=1 52 (2 to 256 vertex pairs).
- `make test-status-gs-page`, `test-status-pages-reference`,
  `test-newgame-control` pass; `make all` 0 warnings. Mutations: 4 of 4 killed (the
  rim's 0.8 as 0.5, the last column's fraction dropped, PRIM 0x144, the
  second ramp's step from the first).
- The live packets against constructed original captures. Chain g16 ->
  g66 (C04's latched cure, the private FINB_POKES build of FINISH_LINE.md
  section 35) to the HEALING page's prompt (Yes); the original from g66's
  start state with D_008104E4 latched (as `c04_cure_latched`) and written
  at the loop top of trace row 2800 (`capture_gs_original.py --write
  rROW:ADDR:HEX`, the EM_GS_DUMP_AT json's new `bg` and `ui_clock`):
  1. with the port's D_002655A0 alone (`c04_heal_bg35131_dump`, with
     --gs-dump and --ram): the port's slot-1 bytes of the frame that starts
     from it equal the original's row-2800 list at every byte but the DMA
     tags' unsent words and the gauge's two sweep bands; the captured list
     through the CPU GS model draws the original's displayed field exactly,
     and with the port's slot-1 bytes in its place 5 pixels off it (the
     bands). The bands sat 3 clock steps apart: UI+0x20 is cleared by
     0020E060 at each status open and the port's status screen opens fewer
     frames before the page (the page modules load at host speed), a
     timing difference of the loads, not of the gauge.
  2. with the port's D_002655A0 and UI+0x20 after port frame c35131
     (`c04_heal_bg35131_clock`): the port's field c35133 (the frame that
     starts from that state; FRAME_1 0x38 in both) is **0 of 114,688
     pixels** off the original's displayed field (row 2800's list, s2).
  **Correction (lane FIN-SWEEP round 7, FINISH_LINE.md section 50).**
  The background write was not a difference of the port's: this chain
  started D_002655A0 from the ELF's .data (the card-source defect fixed in
  round 6; 3j's correction, where the background now equals the
  original's with no write). The clock's 3 steps are not explained by it
  and were not re-measured: the unlatched chain's UI+0x20 runs 32, 34, 35,
  36 after c35127, c35129, c35130, c35131 (the original's latched capture
  holds 33 at loop top 2801), so the pairing of port frames with that
  capture's loop tops, not the module loads, is the first thing to check;
  it needs the latched port run (the private FINB_POKES build of
  FINISH_LINE.md section 35).
  **Closed (lane FIN-SWEEP round 10, FINISH_LINE.md section 63): the
  clock was the pairing; the latched HEALING page equals the original with
  no write but the latch.** The latched chain (`FINB_POKES=c32330:
  pend_inf:60`, g66 row 2 in today's chain, which starts with the title's
  dwell one tick longer) needs g66's rand() words from the constructed
  capture itself (`tools/finb_chain_rands.py` over decomp
  `build/fork_refs/finb/c04_cure_latched`): with the take's words the
  player turns at row 4 and the run parts from the capture (it dies at
  row 1312); with the capture's words every g66 row (3259) equals the
  capture's position, health and infection. The clock then runs 1 after
  c35096 to 33 after c35128 (one per frame), and the original holds 33
  at loop top 2801, the start of c35129 (port counter = original
  counter - 520164): equal. The fields, against the plain latched capture
  `c04_cure_latched` (no background or clock write): c35128 = s1 / s2 at
  FBP 0, **c35129 = s2 at FBP 0x38 (row 2800's list)**, c35130 = s3 at
  FBP 0, each **0 of 114,688 pixels**. Round 2's "3 clock steps" came
  from pairing c35133 with row 2800, four frames late; the 2.'s
  constructed clock write is no longer needed as evidence.
**Comparison aids (new).** EM_GS_DUMP_AT's json carries `ui_clock`
(UI+0x20 after the frame) next to `bg`. A `c<n>` dump's field is the list
the frame before built (the field is presented one frame after its list,
as the original's), while its json's `bg` / `ui_clock` are the state after
frame n: the frame they start is c<n + 2>'s field. `capture_gs_original.py
--write rROW:ADDR:HEX` writes at the loop top of trace row ROW; row R's list
is drawn in R + 1 -> R + 2 and is whole in the R + 2 memory (s2), in the
buffer its own FRAME_1 names, which can be the other buffer from the port
frame's when the page module loads took a different number of frames:
compare a port frame with the same FRAME_1 (and so the same field line).

Not compared by pixels yet: HEALING's other states (the list scroll, the
count-up after Yes, which steps the gauge, and the Circle frame); the
module-load frames around the page (the head alone in the original, the
GPU renderer's in the port; section 5).

**The far-light read-back after the close (lane FIN-SWEEP round 13,
2026-12-08; FINISH_LINE.md section 71).** Binding HEALING (merge
525241e2) made g76's far-light test read Z 0 where the original reads
0xFFFFFF at ticks 3973 and 6450, the first world tick after the status
screen closes. Not a HEALING packet: the transfer reads what the close
frame (0x1AE040 state 5: 001AEE40(0x20), then 001AEE70's full-screen fade
in slot 1, Z 0x0FFFFFF0) left in local memory, and the port ran that
frame's list nowhere, so the memory held the last status field's Z (0;
the original's HEALING and count-up hub fields hold Z 0 there as well,
decomp `build/gspics/orig/c04_cure_latched/r2800`, `g66_heal_hub/r2900`).
Before 525241e2 HEALING was drawn by the GPU renderer and the memory still
held the world frame from before the screen opened: a nonzero Z, the same
decision by accident. Such frames now put their head and slot 1 onto the
GS model's memory (GS_EXACT.md section 11, "The memory of a frame without
a picture"); what they present is unchanged, and this section's pixel
results stand (`test-status-field-reference`, `-gs-page`,
`-hub-ui-reference`, `-pages-reference` pass).

## 3j. Step 3, eighth part: the hub in the GS field (2026-12-07)

The Original profile now draws the status hub (0020CDC0 phases 1 / 2: the
MAIN page and the health count-up after HEALING's Yes) as the original's
GS draws it: its 2D layer and its 3D models in one kicked list, presented
as the field (lane FIN-SWEEP round 3, FINISH_LINE.md L18).

**The original's list** (g66 row 2900, the count-up hub, walked from the
capture's RAM): the head (REF 25 qwords of environment, REF 8 of clear),
then NEXT into slot 1 (0020A7A0's background and 00209DF0's 2D layer),
back to the main list, then channel 0 with the model units (each a CALL to
the object kernel 0x0023C750), then channel 3, then the end. The models
are drawn after the 2D layer (the GPU path's comment said before; it is
corrected).

**The 2D layer.** em_status_hub_ui's prepared stream reaches the packet
sink in the original's call order (`em_status_hub_ui_emit`): blends,
sprites, rectangles, 002082B0 arcs, the 0020AC70 trail (00207D00(1, 1),
then its sixteen 001D66A0 fans), texts (001CBA50's small font; a
style-less run is 001CC1E0's tall font), and new: the marker strips of
00208750. The presenter line (001FCB90) goes through the same sink
(`em_status_hub_ui_emit_help`), and 0020A7A0 is stepped through the sink at
its call time (the GPU path draws that step). New `em_uip_00208750`
(em_ui_packet_original.c) builds 00208750's nine strips (decomp
`src/func_00208750.c`, NEARMISS: logic faithful): per strip the CNT tag
(+3 = 0x10, +4 = 0, +0 = 2n + 2), the cursor moved (2n + 3) x 16, the
cleared quadword with DIRECT 2n + 1, the PACKED GIF tag (NLOOP n, EOP,
PRE with PRIM 0x4A: a Gouraud line strip with alpha blending; registers
RGBAQ and XYZF2), then n vertices of two quadwords (the four colour words;
X, Y, 0xFFFFFF, 0). The vertex words are the hub
model's (its quadratic ribbon, already compared with the original's
00209DF0 by test-status-hub-ui-reference).

**The models.** Every 001CB580 draw of the hub walk (the menu player
0020E6F0 and the letters 0020E460) is the original's 001CB4F0 sequence in
`em_owner_draw_live_001CB4F0`: 001D2910(0), 001D2830(0, 0), 001D8C20(1),
001C7420(e, 0x3F5, 0), 001D1F80(0, 1, 0), 001D38A0(0, model) on channel 0,
001D8C20(0), 001D2830(0, saved). The unit it writes is parsed with
em_object_unit (it must be exactly one object-kernel unit), and the
status field's list walk (`list_gif`) replaces the unit's tags with its
GS output: the class-0 state block D_00815360, then each triangle the VU1
programs kick as A+D writes of TEX0_1, PRIM, and per vertex RGBAQ, ST,
XYZF2 (the register values the world frame's GS recorder takes). The walk
fails unless it met every unit of the frame. The models' bytes: the menu
player D_0028A57C is the player model (em_player_draw_live's bank); the
letters are the library D_0028A56C's records.

**The frame.** DRAW_HUB claims the field (`em_sgp_field_claim_hub`) when
the hub's leaves built packets and every model of the walk was a unit
(the host's `hub_models_field`); otherwise the GPU renderer draws the
frame as before. Until section 3k the menu player's variants
D_0028A584 / 588 / 58C (costumes 1 and 2) and D_0028A590 (the infected
variant, D_008104E4 == 1, so C04's glow frames) fell back that way; since
3k they are units too (their raw exports already existed), and only a walk
that drew the glow still falls back.

**A fix the comparison found.** During the count-up after HEALING's Yes
(page id 8) the original's 0020E6F0 reads the counting D_00810858 /
D_0081085C (the menu player's tint, and its clip: 0x0A at or below 35
health, back to 0x1C2 above), while the player record keeps +0x220 / +0x228
until the commit. The port's walk read the record's words, so the menu
player kept the low-health clip and the tint of the old infection through
the count-up (g66 row 2900: tint -58.37 for infection 64 where the
original has -35.26 for 39). The host's walk now takes the hub's vitals
(`em_status_runtime_hub_vitals`: the counting words during the count-up).

**Proved.**
- `make test-ui-packet-reference`: 00208750 against the original
  instructions (the test's EE interpreter runs 00208750, with
  the original's vertex words): n = 16 at two cursor offsets, 2, 5, 33,
  and random rows with n 3, 9 or 16 (8 cases quick, 29 with
  EM_TEST_FULL=1), every byte of the area, the cursor and the stores
  equal; 4 of 4 mutations
  killed (register 0x41 as 0x40, DIRECT 2n + 2, the vertex word 0xFFFFFE,
  the cursor not moved per strip).
- `make test-status-gs-page` decodes the hub frames' slot-1 packets into
  the builders (the dump's flag 16); the gates of section 3i pass.
- The live field against a constructed original capture. Chain g16 -> g66
  (no constructed start), dumps c35224..c35237. The port's state after
  c35228 equals the original's at loop top 2901 in the menu player's yaw,
  breathing scale and tint (bit for bit), the status clock UI+0x20 (131)
  and the trail ring and cursor (D_00821300, D_00275C90 = 12); only the
  background D_002655A0 differs (the frames since the status open: the
  modules load at host speed). With the port's D_002655A0 written at loop
  top 2901 (`capture_gs_original.py g66_area16_bed 2901 --write
  r2901:0x2655A0:<c35228's bg> --gs-dump --ram`, decomp
  `build/gspics/orig/g66_hub_bg35228`):
  1. the port's field c35230 (FRAME_1 0x00) is **4 of 114,688 pixels** off
     the original's displayed field (loop top 2903), each by one level;
     c35231 (0x38) is 4 pixels off loop top 2904's, each by one level;
  2. the split: the original's own GS stream of that frame (the fork's
     dump) replayed through the port's CPU GS model is **0 pixels** off the
     port's field c35231 and has the same 4 one-level pixels against the
     original: the port's list draws what the original's list draws, and
     the 4 pixels are the GS model's open interpolation items (GS_EXACT.md
     section 8).
  Before the vitals fix the same frames were about 98,000 pixels off (the
  menu player's pose and tint, and the background).
- **Correction (lane FIN-SWEEP round 7, FINISH_LINE.md section 50): the
  background was the comparison aid's, not the loads'.** Chain g16's card
  source (g58's end.p2s) has no RAM image in its take folder, so until
  round 6 guided_chain never set EM_START_AT_STATUS_BG and D_002655A0
  started from the ELF's .data; the module loads were not the cause. With
  the round-6 aid (the source take's end RAM from the route tree) the
  port's D_002655A0 after c35228 equals the original's at loop top 2901
  byte for byte, with no write, and against the plain capture
  `g66_heal_hub` (r2900, nothing constructed) the port's field c35228 is 7
  pixels off loop top 2902's displayed field and c35230 6 pixels off loop
  top 2903's, each by one level (GS-model residue). The constructed
  `g66_hub_bg35228` is no longer needed as evidence (kept: captures are
  never deleted).

**Comparison aids (new).** EM_GS_DUMP_AT's json carries `trail` (the 256
bytes of D_00821300) and `trail_cursor`, and each dump writes `<name>.pool`
(the status models' pool D_0028B020, 24 x 0x2F0, the original's record
layout) beside the field. EM_STATUS_GS_DUMP_FROM=<n> starts the
EM_STATUS_GS_DUMP records at counter n; EM_STATUS_GS_KICK_DIR=<dir> writes
the GIF data each claimed status frame sends the GS model (k<n>.gif).
Aligning a hub frame: pick the port frame whose pool record matches the
original's (yaw +0xC4 steps 0.01 a tick), then write only what still
differs.

Not compared by pixels yet: the MAIN hub away from the count-up (the same
leaves and units; the trail moving with the stick), the hub with a costume
or the infected variant (units since 3k; the glow's frames on the GPU
path), and the module-load frames around it.

**MAP**: bound since section 3k.

**DRAW_OTHER.** No live path reaches it: the host binds the hub and the
pages and sets no other-page hooks, so only the fixtures draw through it.
Nothing to bind.

## 3k. Step 3, ninth part: MAP in the GS field, and the page transitions (2026-12-07)

The Original profile now draws the MAP page (0020F950, the status screen's
page 1, and the MAP take page) as the original's GS draws it (lane FIN-SWEEP
round 4, FINISH_LINE.md L18).

**The original's list** (decomp `build/gspics/orig/g02_map/r4000`, walked
from the capture's RAM). Slot 1 holds the page's 2D layer and, at
001B0000's place in it, one unit per drawn map model. 001CB480 (decomp
`src/func_001CB480.c`, the kind-7 draw method 002101C0 installs) writes
each unit on channel 1, which is slot 1 itself: 001D2910(0) kept,
001D8C20(2), 001D2830(0, 0), 001C7420(e, 0x3F5, 1) (the colour CNT and the
node CNT on channel 1), 001D3BA0(1, +0x44) (the skin record REF, the arena
REF, the CALL of the object kernel 0x0023C750, the fog-off REF 2 and the
model REF; then the same with skin record 1 and the CALL of the clip
program 0x002354A0), 001D2830(0, kept). There is no 001D1F80: the units
send no GS state of their own, so the slot-1 list's state (the page's
00207D00 / 00207D90 packets before them) stays in force.

**The port.** em_status_models' unit hook now takes the draw method:
001CB480's draws build their unit with `em_owner_draw_live_001CB480` on the
channel-1 cursor (context +0x14, the cursor the page builders append to),
so the units land between the page's own packets in call order. The model
is the one at the record's +0x44: D_0028A570 + its directory offset, in
module 0x1E's resident bank, whose bytes the live screen-module loader
delivered (`em_module_loader_memory`; size: the skeleton offset +0x0C plus
0x50 per node). The models these draws (and the hub's 001CB4F0) place are
re-read each frame: the bank starts empty with a frame's first status draw,
because a later module 0x1E load gives the same addresses fresh host
storage (FINISH_LINE.md section 80). The field's list walk replaces each unit with the
triangles the object kernel and then the clip program kick
(em_object_unit, the clip unit form), without a state block for these
units (`em_owner_draw_live_status_unit`'s own-state flag). 00210F30's
00208040 reaches the pages' sink (`flat`, em_uip_00208040, the radar's
builder). MAP is a bound page (`bound_page`); the page is sunk, and its
frame claimed as the field, only when every model draw built its unit;
otherwise the GPU renderer draws the frame as before.

**Proved** (the guided chain from New Game into g02, `watch_takes.py --root
../extermination-decomp/build/guided_play g01_title_newgame --from g02_area11
--then 4150 --hidden --env EM_GS_DUMP_AT=c<n>,...`: the replay is exact to
g02's end, so the port's counters are the original's):
- the port's MAP fields are **0 of 114,688 pixels** off the fields the
  original displayed at all three captured rows: c7172 / c7173 against
  `g02_map_probe/r3960`, c7210..c7213 against `g02_map/r4000`, c7242 /
  c7243 against `g02_map_probe/r4030` (every pairing of equal FRAME_1);
- every MAP frame of the run (counters 7170..7251) carries two units (four
  CALLs: kernel and clip program) and is presented as a GS field;
- the gates of section 3j pass.

**The page transitions.** The status screen's frames that draw no page (the
page modules' load frames of 0020EE50 state 3 / the page core, and the frames
after the page closes) are, in the original, the head alone: the
environment and the clear, a black field (section 3h). The port draws the
head on those frames too (em_gs_frame_live_kick: the head goes to the
renderer, the status runtime draws nothing for DRAW_NONE) and presents a
black picture. Measured at the MAP take's open (decomp
`build/gspics/orig/g02_map_open`, rows 3927 / 3940 / 3955) by matching the
port's present log (EM_PRESENT_LOG / EM_PRESENT_PX, each presented
picture's hash) with the dumps and the original's buffers (a port frame with
present tag t is dump c(t + 1), which is the buffer the original completes
at loop top t + 2):
- the port's last world frames (tags 7136, then 7137 / 7138 showing their
  buffers again) and the original's two world buffers at loop tops
  7139 / 7140;
- tags 7139..7168: black pictures (the hash of an all-black target), as
  both of the original's buffers at every captured loop top 7141..7170 (but
  7141's other buffer, the last world frame);
- tag 7169: a black GS field (c7170, its whole field zero), as the
  original's at loop top 7171; tag 7170: the first MAP field, 0 pixels off
  loop top 7172's.
At the MAP page's close (decomp `build/gspics/orig/g02_map_close`, rows 4040
/ 4043 / 4046 / 4048):
- the last MAP field (c7251, tag 7250) is 0 pixels off loop tops 7252 /
  7253;
- tags 7252..7255 (black pictures presented without a GS field) and
  7256..7259 (GS fields whose whole field is zero) fall on the original's black buffers at loop tops
  7254..7261;
- the first world frame (c7261, tag 7260: one non-black pixel, the fade's
  first step) is 0 pixels off the original's loop top 7262.
So the MAP take's frames, from the last world frame before it to the first
world frame after it, are the original's (black frame for black frame, 0
pixels off on every page and world frame compared). Not measured: the hub's
module-load frames (0020EE50 state 3 between the hub and a page: the same
DRAW_NONE path) and the reloads around SPR4 and DATABASE (their part
modules' load frames are section 3h's empty bound frames, compared there).

**The hub's variants.** The menu player's other models, D_0028A584 / 588 /
58C / 590 (D_0028A490[0x3D..0x40]: costumes 1 and 2 and the infected
variant), needed no new exporter: their raw exports already exist
(`tools/export_player_model_variants.py`, assets/scene_snow/
player_model_3d/3e/3f/40.emom), loaded into the player's bank at the
table's addresses (0xFC01C0, 0x10029C0, 0x104A9C0, 0x10991C0, the words
D_0028A490 holds). The host's unit hook now builds them through the same
001CB4F0 unit as D_0028A57C, so a costume's hub frame takes the GS field.
The infected variant's 001F4BF0 also draws a glow sprite (001CD520); where
that sprite stands in the original's slot list was not compared then, so a
walk that drew a glow kept the frame on the GPU path. Both are compared in
section 3l (a costume's hub and the glow frames), and that fallback is gone.

**Compare recipe.** `tools/compare_gs_frame.py`'s field read over a capture's
buffers (`vram_field(vram, frame_1)`) and the port's `c<n>.gsfield` with the
same FRAME_1: the port's c(n) is the buffer the original completes at loop
top n + 1. A frame the port presents without a GS field (the present log's
`gpu`) leaves the GS model's memory as it was: compare its present hash
(EM_PRESENT_PX) instead; an all-black 1920 x 1440 target (the headless
960 x 720 at a backing scale of 2) hashes to f35eea7f4c6c0325.

## 3l. Step 3, tenth part: the MAIN hub, its transitions, a costume, the glow (2026-12-07)

FINISH_LINE.md L18's remainder, section 44. Every frame compared here is a
GS field the port presents and an original buffer of a capture, read with
the compare recipe of 3k. The split of section 41 says which pixels are the
port's: the original's own GS stream (the fork's dump at stop 1, field 0)
replayed through the CPU GS model draws the field the fork displays at stop
3 except the model's residue (GS_EXACT.md section 8), so a pixel where the
port equals that replay is not the port's.

**The MAIN hub, away from the count-up.** A new original capture: START
pressed from a card start. The guided chain g60 (card g59, AREA06 /
AREA16) presses START at row 311; decomp `build/gspics/orig/g60_hub`
(rows 314 / 324 / 347, RAM and GS dump) and the constructed
`g60_hub_bg3860` (the port's D_002655A0 background record from c3860 written
at the original's loop top 326, `capture_gs_original.py --write`). The hub
frames are port counters 3851..3883 (rows 316..348). Port c3862 (run with
EM_START_AT_FIELD=0, so the port's field parity is the capture's) against
`g60_hub_bg3860/r325` stop 3: **5 pixels, each one level**; the replay of
that capture's own stream gives the port's field exactly (0 pixels), so
the 5 are GS-model residue (Gouraud line strips, PRIM 0x04A: GS_EXACT.md
8.5). **Correction (round 7):** the background write was needed only because
the chain started D_002655A0 from .data (the card-source defect fixed in
round 6, 3j's correction); now the port's background after c3859 equals
the original's at loop top 325 (g60_hub r324's RAM) byte for byte, and
c3859 / c3860 against the plain `g60_hub` r324 are 5 and 6 pixels off,
each one level, with no constructed write.

**The hub's transitions (0020EE50 state 3).** Capture
`g60_hub_trans` (24 loop tops around the open, the ITEM child, its page and
the close) against the port's present log (EM_PRESENT_PX: each presented
picture's hash; a tag t is the buffer the original completes at loop top
t + 2): every captured loop top agrees black for black and picture for
picture.
- Open: the port presents its last two world fields again at tags
  3847 / 3848 (the original shows loop tops 3847 / 3848's buffers again),
  black at tags 3849 / 3850, the first hub field at tag 3851.
- Hub to ITEM: black at tags 3884..3905. ITEM to its page (EQUIPMENT):
  black at tags 3946..3966.
- Close: black at tags 4266..4270 (4270 is a GS field whose whole field is
  zero, equal by hash), then the world.
The world frames on both sides are not hash-equal: they carry the world's
own GS-model residue.

**A costume's hub.** The guided chain `g40` (new in tools/guided_chain.py:
the g18 route from the g40 card, `--steer g40`) reaches AREA14, whose area
flag sets D_00810C60 = 2 at the placement (001B07C0), so the hub's menu
player is the costume model D_0028A58C. Capture `g40_hub_costume2b` (row
2225, background record written at row 2226). Port c4250 (EM_START_AT_FIELD
=1) against stop 3's buffer 0x38: **4 pixels, one level each**; the replay
gives the port's field (0 pixels): residue (8.5, and one Gouraud strip
pixel, 8.3). The frames were aligned by the menu player's yaw (pool
record +0xC4): the port's state after c4247 is the original's loop top
2225.

**The infected glow (001CD520).** 001F4BF0 draws the infected latch's glow
as a sprite on the render bucket kicked last; its colour comes from rand().
Capture `g60_hub_latched` (the latch written at row 165, D_008104DC =
0x7042, and the background record at row 326) against the port run with
the same latch (a private build's poke at c3699, never committed) and the
original's rand word at row 326 seeded (EM_START_AT_RANDS): the port draws
the glow as the frame's last primitive (PRIM 0x076, TEX0 0x20045B0599421EF0,
the original's box and Z), and c3862 is **6 pixels off, one level each**,
0 off the replay. So the GPU fallback for a walk that drew a glow
(`walk_glows`) is removed: `em_status_models_units_complete` no longer looks
at glows, and every hub frame takes the GS field.

**Captures that did not work, kept for the record.** Writing D_00810C60 or
the infected byte in the middle of an area (`g60_hub_costume1`,
`g60_hub_infected`) makes the port fail-stop: the player's texture packet
(00200890) is chosen at loads, so the new model reads GS memory no upload
wrote in the port, which the original fills with leftovers from its own
history (TEX0 0x20038C559D421C20). Natural states (the AREA14 suit, the
pending infection's latch) were used instead. The same applies to the
original's 00214570, which can change D_00810C60 from 1 to 2 in an area
(item 0x19) (FINISH_LINE.md section 44). Round 6 (FINISH_LINE.md section
48): no player reaches this fail-stop (an area with costume 1 loaded a packet
that covers costume 2's blocks; the infected latch refuses START until its
rebind), and the restore 00200970(1) now sends the live packet: before, a
page closed in a costume or infected left costume 0's texels in the player's
first 128 GS blocks.

## 4. The captures (decomp, ignored)

- `build/status_field_capture/capture.py <beat> <T> ...` (and
  `state:<fork state> <T>`): replays the canonical route beat
  (`build/fork_refs/s87/route/<beat>/trace.json`) open loop in the fork from
  its source state to beat frame T, then at 001D21E0 of iterations T and
  T + 1 reads the EE RAM, the GS memory after list T and the privileged
  registers, at loop top T + 2 the displayed field, and in a second run
  with list T's first tag made END the GS memory list T starts from. Hidden,
  under the run lock, software renderer; about 75 MB a frame.
- `build/status_field_capture/probe_cols.py list | capture | decode`: the
  column probe (decomp tools/gs_conformance.py's harness; 8 tests of 64
  sprites; GS_EXACT.md 3.4).
- `build/status_field_capture/probe_open.py`, `probe_open2.py` and
  `probe_holdout.py` (`list | capture | decode`, same harness): p11_open,
  p12_open and p13_holdout under `build/status_field_capture/probe_open`
  (section 3c).
- `build/status_field_capture/probe_rows.py` and `probe_rows2.py` (`list |
  capture | decode`, same harness): p14_rows (its live set from the port's
  dump of the BATTERY frames, written by the lane's scratch script) and
  p15_rows_holdout under `build/status_field_capture/probe_open` (section
  3d).
- The ITEM root (section 3e): `capture.py state:slot12_status_root 30`
  (the state's own stick 0x7F), `CAPTURE_PAD=0x80,0x80 capture.py
  state:slot12_status_root 40` (the port's neutral stick held from frame 0;
  folder `slot12_status_root_pad8080`) and, with `CAPTURE_WRITE=
  0x2655A0:<hex> CAPTURE_TAG=bg3467` (the bytes written to EE memory at
  loop top T - 1 of the first T, before its checkpoint: a designed probe,
  the only write; the port's D_002655A0 of its frame 3467), frames 40 and
  41 (`slot12_status_root_pad8080_bg3467`). The root's list is DIRECT
  only: no VU1 code.
- EQUIPMENT and EVENT (section 3f): `CAPTURE_INPUTS='<json pad
  schedule>' CAPTURE_INPUTS_TAG=<name> capture.py state:slot12_status_root
  <T>` (this step's option: the schedule is set before frame f's step).
  EQUIPMENT: stick (0x80, 0xFF) from frame 0, Cross with it at frames 8-9,
  neutral 0x80 from 10 (folder `slot12_status_root_equipment`, f0060);
  EVENT: stick (0x00, 0x66) (`slot12_status_root_event`, f0062); with
  CAPTURE_WRITE of the port's D_002655A0 of frame 3421 / 3511 at loop top
  59 / 61, frames 60, 61 / 62, 63 (`..._equipment_bg3421`,
  `..._event_bg3511`); and EQUIPMENT with Circle (0x2000) at frames 70-71
  (`slot12_status_root_equipment_circle`, f0072: the Circle frame).
  `build/status_field_capture/pages/explore.py` (the page core's bytes
  each frame of a schedule) found the frames.
- DATABASE (section 3g): from `state:slot14_status_hub`, the schedule
  `build/status_field_capture/database/schedule_rest.json` (stick (0x80,
  0xFF) from frame 0, Cross 0x4000 at 8-9, neutral from 10; Cross at 50,
  80; right 0x20 at 100; up 0x10 at 120; Cross at 150; Circle 0x2000 at
  180; each two frames) with `CAPTURE_INPUTS_TAG=database`: frames 45 (the
  list), 70 (the record), 115 (the next category), 128 (the scroll), 156
  (state 3), 182 (the Circle frame) in `slot14_status_hub_database`; with
  CAPTURE_WRITE of the port's D_002655A0 of frames 6989 / 7019 / 7095 /
  7109, frames 44, 45 / 70, 71 / 128, 129 / 156, 157
  (`..._database_bg6989` and so on). `database/capture_lists.py <state>
  <schedule> <a> <b> <out>` (light: per loop top a checkpoint, the list's
  16 KB slot and its slot-1 chain at step V of the next iteration,
  `lists/fTTTT.bin`; about 17 seconds a frame, 17 MB for 157 frames): every
  list of loop tops 30..186 in `slot14_status_hub_database/lists`.
  `database/explore.py` (the page core's bytes each frame of a schedule)
  found the frames.
- SPR4 (section 3h): `spr4/drive.py <out>` (the side run's SPR4 steps
  over the original's page core from `state:slot14_status_hub`; writes
  `spr4/drive/schedule.json` and the page core of every loop top,
  `states.jsonl`); `database/capture_lists.py slot14_status_hub
  spr4/drive/schedule.json 5 340 slot14_status_hub_spr4` (every list of
  the visit; about 4 to 40 seconds a frame with the machine's load); with
  `CAPTURE_INPUTS_TAG=spr4` and that schedule, `capture.py` frames 46 (the
  selector) and 76 (state 3) in `slot14_status_hub_spr4`, and with
  CAPTURE_WRITE of the port's D_002655A0 of frames 3009 / 3059 / 3181 /
  3229 / 3241, frames 46, 47 / 100, 101 / 240, 241 / 280, 281 / 292, 293
  (`..._spr4_bg3009` and so on: `spr4/chain.sh`). The aligned schedule
  `spr4/aligned_schedule.json` (the moving stick reaching the page where
  the side run's does): its lists at loop tops 58..68
  (`slot14_status_hub_spr4_aligned`) and 194..204 (`..._aligned2`), and
  with `CAPTURE_INPUTS_TAG=spr4_aligned` and the port's D_002655A0 of
  frame 3031, frames 62 and 63 (`slot14_status_hub_spr4_aligned_bg3031`).
- The status hub (`state:slot14_status_hub`) draws 001B0000's models
  through the VU1: its GS stream is the fork's GS dump, which `capture.py`
  records in its third pass (not yet run to completion: the hub run's
  hidden launch timed out once).

These scripts are this lane's own code in an ignored folder; copies for
the decomp's `tools/` are in the lane's diff folders (the port lane does
not commit to the decomp).

## 5. What remains (the next steps of this lane)

1. (done, section 3c) Settle the column rule's open class (GS_EXACT.md
   8.8), so strict mode draws the captured pages.
2. (done, section 3a) Build the pages' packets natively, byte for byte.
   001CCB10's CLUT is not a slot packet (a boot-time kick on its own DMA
   channel); its 64 entries are the grey ramp em_hud's GLYPH_INK reads.
3. Bind the page code's leaf workers to these builders over
   em_render_context_live's arena: (done, section 3b) the BATTERY page and
   the message service's glyph runs; (done, section 3d) the BATTERY page's
   frames drawn and presented as the GS field, with the page module
   uploads, the restore and 001CCB10 in the model's memory; (done,
   section 3e) the ITEM root (0020F170 / 0020F2A0 and 0020AC70's fans,
   001D66A0) drawn and presented as the GS field; (done, section 3f)
   em_status_pages_live's sink and EQUIPMENT / EVENT drawn and presented
   as the GS field, their Circle frame included; (done, section 3g)
   DATABASE (00214020) with the sink's 00207D90; (done, section 3h) SPR4
   (00211970) with its five part pages and the sink's 0020AC70 fans;
   (done, section 3i) HEALING (002160B0) with 00208AD0's gauge and the
   translated 002082B0 arcs; (done, section 3j) the hub's 2D layer
   (00209DF0 with 00208750's ribbon) and its model units through
   em_object_unit; (done, section 3k) MAP with 00208040's flat triangle
   and 001CB480's clip units on slot 1; (done, section 3l) the hub's
   frames that draw the infected glow (001CD520's sprite) and a costume's
   hub. DRAW_OTHER needs nothing: the live
   game sets no other-page hooks, so only the fixtures reach it (section
   3j). The page transitions (0020EE50 state 3's module-load frames, the
   page core's module loads and reloads around SPR4 and DATABASE, the
   frames after a Circle: the original's lists there are the head alone,
   section 3h): measured at the MAP take's open and close (section 3k:
   black frame for black frame) and around the hub (section 3l);
   then the video comparison's segments 8 and 14 are compared again. The ITEM root's lit frames by pixels: a designed capture
   that also writes the port's trail ring (D_00821300, D_00275C90) and
   hover byte, or an input schedule aligned to the root's trail reset as
   SPR4's (section 3h). SPR4's magazine take notice by pixels: the AREA01
   route beat a01r_s0 shows the original's (AREA02_UI.md: status block
   t[4] = 9), not yet captured as a list. DATABASE's key take (the record 0x32 and its list) and an
   entry with two record pages by pixels: a capture of the original's take
   or a designed write of the entry's ownership byte.
4. The hub and the pages with models (001B0000's units through the object
   kernel's GS output, as the world frames draw them), with GS-dump
   captures; segment 5. (Done for the count-up hub, section 3j, and for
   MAP, section 3k.)
