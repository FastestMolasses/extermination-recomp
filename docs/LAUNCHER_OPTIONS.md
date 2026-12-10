# Launcher options (registry)

The finished port will have a **launcher** where players turn on enhancements,
bug fixes, graphics settings, cut content and similar options (user plan,
2026-09-27). This file is the single list of every option decided or proposed
so far, so none is forgotten when the launcher is built. It also holds the
**decisions the user still has to review**.

Rules (from `PORT_PROFILES.md`):

- Every option has an **Original value**. With every option at its Original
  value the port is the Original profile, which is the default and the only
  thing fidelity work measures (`FIDELITY_FEATURES.md`).
- Options never fork the game logic. A gameplay option is a patch applied on
  top of a verified translated function, behind its switch.
- Rendering-only options (resolution, filtering, presentation) are kept apart
  from options that change gameplay (controls, bug fixes, cut content).
- Cut content comes from the disc only, and only entries marked **decoded** in
  the decomp's `docs/CURIOSITIES.md` may become options.

Status tags: **REVIEW** (the user has to decide), **DECIDED** (decided, not
built yet), **BUILT** (implemented behind its switch), **CANDIDATE** (a source
lists it; needs a decision and, for cut content, a decode).

Maintenance: whenever work adds, decides or builds an option, or finds a
candidate (for example an original bug that could get an optional fix), update
this file in the same commit.

---

## Decisions for the user to review

| Option | Choices | Notes | Status |
|---|---|---|---|
| **A streak or particle exactly on the camera plane (VU1 ERCPR / ERLENG of zero)** (opened 2026-11-02; the user asked to come back to it later) | (a) keep the port's current choice: drop that one primitive, draw the rest; (b) use the emulator's IEEE values (0x7F800000 and on), not measured on hardware; (c) measure a real PS2 first; (d) another rule | Built today as (a), the orchestrator's choice under the user's "fix everything", not the original's behaviour: AREA19_PORT.md "Open items" 1, `em_vu1_page_programs.h` (emvup_efu_zero). Hit in AREA19's streak rooms (a19b_01, a19c_01, a19d_15) and AREA06. Grid, floor and ripple keep the fail-stop. | OPEN (user to revisit) |
| **Core 1's reverb DIFF source pair** (opened 2026-12-07, lane SOUND-4; narrowed 2026-12-07, lane SOUND-5) | (a) follow the emulator: core 1 swaps the left and right sides of one reverb feedback path relative to core 0; (b) decode core 1 like core 0, from the words the game writes (the same on both cores); (c) measure a real PS2 first | **What you would hear:** only a slight change in the left/right spread of the echo tail of gameplay sound effects (core 1's reverb); the dry sounds, music and levels are identical either way. **Recommendation: (b) for the Original output, with (a) kept as a comparison-only switch** for checking the port against PCSX2 captures. Evidence: a cold boot's event log shows the game writing the same words to both cores; only the emulator exchanges core 1's pair (with (b), 123 of 127 of its AREA18 effect-memory reads differ; with (a), none; `make test-spu2-core-gameplay`). Sony's SPU2 Overview v6.0 does not settle it: its register list (chapter 3, pp. 39-67) documents only the work area (ESAH/L p. 59, EEAH p. 60) and the return volume (EVOLL/R p. 64) among the effect registers, and section 2.5 (p. 33) refers the effect's procedures to the sound library document; the per-tap registers are not described. Both are built behind one switch (`EM_SPU2_CORE1_DIFF_EXCHANGED` in `em_spu2_core.h`, one line; per stage `EmSpu2Core.core1_diff_exchanged`): **(b) is the Original default, pending user review**; the fork comparisons select (a) (`make test-spu2-core-gameplay`). The core stage is in the Original output since 2026-12-07 (lane SOUND-6), so (b) is what players hear now. | OPEN (pending user review; built as (b) by default) |
| **A sound's key-on and key-off in one exchange** (opened 2026-12-07, lane SOUND-6) | (a) keep the port's rule: the key-off is lost and the sound keeps playing (its loop holds its track until the game stops it); (b) model the original's sub-sample timing per exchange (needs an IOP cycle model the port does not have); (c) a fixed choice per sound id | **What you would hear:** in the recorded windows only AREA17's arrival (g46, counter 438395): a four-voice sound that the original cuts after one sample keeps sounding in the port until it ends, and the next looped sound (0x411) takes a different track. Evidence: the fork's event log (decomp `build/sndpics/orig/g46_area17_ramp/spu_reads_r230_600`) shows the IOP writing the key-off 104 IOP cycles after the key-on (a sample is 768): four of the window's six such pairs land in one sample and the key-off is lost, two straddle a sample and the voices release. Hardware timing, not the code (`SOUND_SECOND_HALF.md` 5 item 8, `SFX_SEQUENCER.md`). **How often (lane SOUND-7, 2026-12-07):** over the whole of AREA01's take g03 (22,513 ticks, decomp `build/sndpics/orig/g03_area01/r0_22512`) 98 voices were keyed on and off in one exchange; for 8 the original released the voice (AREA01's flame sounds 0x411..0x413 among them), for 90 the key-off was lost, close to the 1 in 7.4 a uniform phase predicts. Each of the 8 shortens a sound the port keeps playing, and where the sound is the flame's loop the original then keys it afresh 20 or 50 ticks later: exactly the 9 key-ons by which the port's run falls behind the original's in g03. **Recommendation: (a)**, the common outcome and the one the flame's 0x413 measurement chose; nothing built. | OPEN (port keeps (a)) |
| **Which exact GS model Original uses (CPU or GPU)** (opened 2026-12-10, lane PERF-GPULIVE) | (a) the GPU model by itself when its start-up self-test passes and the host has fewer than 3 CPU workers to give, or is an iPhone or a Mac on battery; (b) by itself only for energy (iPhone, battery); (c) never by itself: an "Advanced" launcher choice; (d) keep it a developer switch | **What you would see:** nothing; both models draw the same bytes (PERFORMANCE.md P30 to P33: every field hash of the guided chain's first 20,000 ticks equal). The GPU model uses about a third less energy on the M1 Pro and is slower per tick; the cinematic still has ticks over until frames with text are pipelined, so nothing is proposed before that. Today: the CPU model, `EM_GS_GPU=1` opt-in. PERFORMANCE.md 8.7 question 3. | OPEN, nothing flipped |
| **The AREA01 seek spread under the PS2 disc-drive timing switch** (opened 2026-10-19) | (a) a comparison-only drive replay; (b) compare AREA01 by events; (c) another rule | Decided 2026-10-19 by the user, "Comparison-only replay" (a): built as the developer switch `EM_PS2_DRIVE_REPLAY` ("Not launcher options" below; IOP_STREAM.md "Drive replay"). The Original profile and default play are unchanged. | DECIDED, BUILT |

---

## Timing and authenticity

| Option | Original value | Other values | Notes | Status |
|---|---|---|---|---|
| **PS2 disc-drive timing** | Off: the disc answers at host speed (loads, module loads and streamed audio) | On: the drive timing measured from the PCSX2 recordings (C7 VOICELAT model), so voiced lines start and end on the PS2's frames | User decision 2026-09-27 ("make it a switch"). Built 2026-09-27: `EmSettings.ps2_disc_drive_timing` in `src/em_settings.h` (the one settings struct; `em_settings_original` holds 0), read at launch from the environment (`EM_PS2_DISC_DRIVE_TIMING=1` turns it on) until the launcher sets it. Off: every stream read is done at the first query after its issue; on: the model in `IOP_STREAM.md` "Drive model". What the switch measures, what stays at host speed with it on, and every re-check: "PS2 disc-drive timing: details" below this table. | BUILT |
| **SPU2 core stage (the sound's final mix)** | On: every sound producer's per-core sums go through the original's two-core stage (reverb, effect return, master volumes, core 0 into core 1, the movies on core 1's sound data input) | Off (`EM_SOUND_DRY_MIX=1`): the port's dry mix before 2026-12-07, every producer's voices summed without the stage; a comparison switch for measuring, not a player option | Built 2026-12-07 (lane SOUND-6): `EmSettings.sound_dry_mix` (`src/em_settings.h`, Original 0), `src/game/em_spu2_live.{c,h}`; the evidence and its residual are `SPU2_OUTPUT.md` "The stage in the Original output". | BUILT (comparison switch) |

The 59.94 Hz game tick is not an option: all game logic counts fields.

### PS2 disc-drive timing: details

Moved here from the table's Notes cell on 2026-12-05 (the text is unchanged, split into three paragraphs).

User decision 2026-09-27 ("make it a switch"). Built 2026-09-27: `EmSettings.ps2_disc_drive_timing` in `src/em_settings.h` (the one settings struct; `em_settings_original` holds 0), read at launch from the environment (`EM_PS2_DISC_DRIVE_TIMING=1` turns it on) until the launcher sets it; `em_stream_live` applies it to the IOP stream backend (`em_iop_stream_set_ps2_drive_timing`). Off: every stream read is done at the first query after its issue; on: the model in `IOP_STREAM.md` "Drive model". Off moves first control 21 frames earlier than on (newgame-control locked_ticks 1301 against 1322; 1311 on before 2026-10-09) and makes each voiced line's read 6 fields shorter than the recording's (the drive's 7 fields against host speed's 1), so the line keys on and ends 6 fields earlier. The level smoke checks both: `make test-level-smoke-full` (off) and `make test-level-smoke-ps2-drive` (on), `LEVEL_SMOKE.md` "The stream drive's two modes". Since chain C8b LOADER (2026-09-28) it also drives the screen-module loader (`em_module_loader`, MODULE_LOADER.md 1.7): off, module 0x21 (the BATTERY page) loads in the loader's 10 host-speed dispatches; on, its two reads take the recorded busy fields and the load the captured 24 frames (the level smoke's `check_module_load` compares both). Since lane ENDING (2026-11-20, FINISH_LINE L13) the ending's pictures module 0x37 (001AD740 state 3) is measured too: its two reads take guided take g80's busy fields (6 and 12, its fork replay's loader probes; MODULE_LOADER.md 1.7), so with the switch on the handoff from the credits to the pictures takes the original's 28 frames (off: 10, host speed); every step of 001AD740 around it is code and lands on the original's tick in both modes. Every other module read was host speed either way until 2026-12-10 (no recording; counted as unmeasured; since then the switch times every screen-module load: "Screen-module loads" below): since chain step PAGELOADS (2026-09-30) that includes every other status page module (0x1E..0x24, 0x2C..0x31), which now load through the loader's 10 dispatches in both modes (no capture of their drive fields exists). Measured since (chain step AIMCAP, 2026-10-02, the AIM capture aim_05_burst_fire, which opens the status screen): the original waits on the SPR4 module 0x2C for 28 main-loop rows, on the SELECTOR's 0x31 for 18 and on the SPR4 reload for 23, where the port at host speed waits 11, 10 and 11 (LEVEL_SMOKE.md "The AIM side runs' whole records"); the capture holds the page record, not the drive's busy fields, so these are page-wait lengths, not a drive model, and the switch still loads these pages at host speed (a lead decision whether to record their reads). Since chain step DAMAGE (2026-10-02) the game-over screen module 0x27 (001AD4E0's 001FF080(0, 0x27), DAMAGE.md section 5) loads through the loader too, in 10 host-speed ticks in both modes: the DAMAGE recordings hold its disc time (D_00275BD8 set for 22 frames, the load 23 ticks), but its reads' busy fields are not modelled under the switch yet, so it counts as unmeasured like the page modules (the DAMAGE side runs align the game over on the load's end and report both lengths). Since chain step H7 (2026-09-29) the New Game's module-3 load and area load 001FF080(1, 0) run the loader's own steps too: off, 8 + 20 dispatches and a 55-frame load veil; on, their seven reads take the busy fields recorded in the PCSX2 New Game capture (MODULE_LOADER.md 1.7), 68 + 186 dispatches and a 258-frame veil, v2.6.3's (68 + 185 and 257 until the sound-bank DMA rule below, 2026-10-16). With the switch on the New Game's area entry comes 263 ticks later than off (262 before 2026-10-16; the frame-order windows move with it: LEVEL_SMOKE.md "Frame order"); newgame-control's locked_ticks (1301 off, 1322 on) count from the opening and do not change.

**The sound-bank SIF DMA's first status query** (user decision 2026-10-15, "Only with the switch"; built 2026-10-16; until then recorded under "Not launcher options" as DMA time that no mode reproduces): the PS2 made 9 sound-bank calls (001FB370) in the New Game load where the port made 8, and the fork probe of 2026-10-16 confirmed the extra call: the byte-matched 001FB910's `sceSifDmaStat`, in the call that starts the AREA11 bank's 0x492D0-byte EE-to-IOP transfer, answers pending, and the next call's query done (IOP_STREAM.md "The sound-bank transfer"). It is DMA hardware time, not a disc read, so off (the Original profile) the transfer is done at its first query as before; with the switch on that measured transfer's first query answers pending (`em_iop_stream_sif_set_dma` / `_sif_dma_stat`; counted on the run's `stream drive:` SIF DMA line). Only the measured transfer of 0x492D0 bytes takes the rule: a transfer of any other size keeps the host-speed answer with the switch on and is counted as unmeasured (the level exit's AREA01 bank load has three, so that load keeps its 22 001FB370 calls, as at host speed, against the EXIT capture's 26; `EM_PS2_DISC_DRIVE_TIMING=1 EM_LEVEL_SMOKE_UNTIL=exit make test-level-smoke` passes through exit with 31 calls in all, 9 + 22). With it on: 9 sound-bank calls, the loader's New Game rows on every captured frame (one frame early after the bank before), the veil 258 frames (v2.6.3's; the fork's is 265, its late IOP acknowledgement, which the model does not take: IOP_STREAM.md), and everything after the load one tick later on the same capture rows. Re-checked 2026-10-16 (the timing follow-ups of the demo_level_1017 video): `make test-level-smoke-ps2-drive` now plays the whole route through the AREA01 arrival and passes (E001 entered on D_00810E80 = 0 as on the fork's route 15; LEVEL_SMOKE.md "The PS2 disc-drive run"). Re-checked 2026-10-16: `make test-level-smoke-ps2-drive` passes through roger (every phase on the same capture rows, its port ticks one later), the frame order passes with no allowed difference at native index 1677 (idle04) / 1739 (walk04) / 1668 (st03) / 373 (cut02) / 346 (cut15) on (one later than before; the old windows fail but idle04's), newgame-control 9.599849 with locked_ticks 1322 on; off unchanged (newgame-control 9.599849, locked_ticks 1301, 8 sound-bank calls; the default `make test-level-smoke` passes; the host-speed windows 1393 / 1455 / 1384 / 89 / 83 pass).

**Screen-module loads** (lane FIN-A04C, 2026-12-10; FINISH_LINE.md section 86; MODULE_LOADER.md 1.7 "The screen-module rule"): with the switch on, every screen-module load (modules 0x1E..0x31: the status pages, the LOAD GAME / options screens, the game over; not the game module or the attachment modules 0x32..0x35, which load inside an area load whose other reads stay host speed) now takes the drive time the fork recordings of the 79 guided takes measured: the header read 1 busy field when the drive's head (where its last stream or loader read ended) is within 14,496 sectors, else 6 (247 of 248 recorded header reads), and the chunk read by its sector count (254 of 254). Off (the Original profile) nothing changes: host speed. Why it matters with the switch on: the status pages' shared background (0020A7A0) does not step while a page waits for its module, and its pulse draws rand() when its phase reaches 180, so a page's load length moves a later rand() draw and everything that follows it (card run a04c parted from the original at +9488 by one draw; with the rule the run is rand()-exact through 15,345 rows but one, and every beat end equal). The rule also accounts, by arithmetic, for page waits earlier captures recorded but the switch did not model (AIMCAP's 28 / 18 / 23 rows for 0x2C, 0x31 and the 0x2C reload are the 11 / 10 / 11 host-speed rows plus 6 + 11, 1 + 7 and 1 + 11 busy fields; not re-run). A chunk of a sector count no recording holds stays host speed and counted.

**The first stream read after a module-loader read** (user decision 2026-10-09, "Yes, model it (17)": the majority measured value, the opening's own case kept only if the data said so; built the same day): in the PCSX2 captures that read sought far beyond its distance class, the opening's area-music read after the New Game's last loader read (the C7 capture's CDVD position; not the intro movie's) and the music's resume after each status page's module load (audio captures battery_ui, panel_power). In the drive model's own terms (a read with s seek fields completes at the (s + 1)-th poll after its issue frame) all three took 17: the opening's "16" counted only the CDVD's seek-status fields, while its read status lasted 2 fields where the model's read takes 1 (`IOP_STREAM.md` "Drive model"). With the switch on, every loader read (`em_module_loader`'s read hook, `em_stream_live_loader_read`) moves the stream drive's head and the next stream read seeks 17 fields; off, nothing changes (host speed). With it on, the opening's stream request takes the C7 capture's rows (16 of ready query, 7 of read, 4 of hold), first control comes on the original's frame (AE+1324, locked_ticks 1322; 11 frames early before), the whole opening equals the original's rand() calls in caller, frame and state through first control, and the music keys on after each status close on the audio captures' row (20 rows after the cue's return; 15 rows early before). Loads no capture measured (every page module but 0x21, the game-over module, the level exit's AREA01 load) take the same 17 and are counted on the run's second `stream drive:` line. Re-checked 2026-10-09: `make test-level-smoke-ps2-drive` passes through roger, the frame order passes with no allowed difference at native index 1676 / 1738 (walk04) / 1667 (st03) / 372 (cut02) on (11 later than before), and off everything is unchanged (newgame-control 9.599849, locked_ticks 1301; the default `make test-level-smoke` passes with the same run log; the host-speed frame-order windows 1393 / 1455 / 1384 / 89 pass). Since chain C11 EXIT (2026-10-02) the level exit's AREA01 load (001FF080(1, 0) for area 1 room 0) runs the loader's steps too: no recording of its reads exists (the EXIT capture samples the loader's states per frame, not its read times), so it answers at host speed in both modes (37 dispatches and a 55-frame veil, where the PCSX2 recording took 212 and 80; LEVEL_SMOKE.md "exit"). Since chain step BRANCHES (2026-10-03) the take pages of the optional pickups and the map item (the BRANCH recordings: their module loads 24..26 frames on the PS2, 9..10 ticks in the port) load at host speed in both modes like the other page modules (no recording of their busy fields), and Roger's talk after the meeting streams VOICE.DAT cue 1 through the same IOP stream model as the other voiced lines (off: its read takes one tick where the recording took seven). Re-checked 2026-09-29 (chain step H7): off, `make test-level-smoke-full` passes through roger with its side runs; on, `make test-level-smoke-ps2-drive` passes through roger; newgame-control gives 9.599849 both ways (locked_ticks 1301 off, 1311 on), and the frame order passes with no allowed difference at native index 1393 / 1455 (walk04) / 1384 (st03) / 89 (cut02) off and 1665 / 1727 / 1656 / 361 on (1330 / 1392 / 1321 / 26 and 1340 / 1402 / 1331 / 36 before the New Game's loads took ticks).

---

## Graphics and display

| Option | Original value | Other values | Notes | Status |
|---|---|---|---|---|
| Resolution | The exact GS framebuffer (512x224 fields shown as 448 lines), 4:3 | Native / higher resolutions | `PORT_PROFILES.md`. The renderer half is BUILT (chain step GSFRAME, 2026-10-03): `EmSettings.gpu_renderer` in `src/em_settings.h`, Original value 0: every world frame is the 512x224 field the CPU GS model draws (GS_EXACT.md section 9); 1 (`EM_GPU_RENDERER=1` until the launcher exists): the GPU renderer at the host resolution (Metal on macOS), which the Enhanced resolution builds on. Higher resolutions themselves are not built. Only the Metal backend presents the GS field on a screen today: on the d3d12 and Vulkan backends (skeletons) the Original value refuses to start, so they need 1 (GS_EXACT.md section 9, "Backends"); the offscreen backend (the display-free Linux build) draws the field but shows nothing. The GPU renderer does not draw 001DDE10's depth-of-field pass (the soft far background; the GS model draws it since step DOF, 2026-10-09, CHAIN_PAGE.md section 6.2): with 1 the picture is sharper than the original's until a GPU version of the pass exists. | CANDIDATE (renderer switch BUILT) |
| Texture filtering | None (nearest) | Bilinear and better | | CANDIDATE |
| Anti-aliasing | None | The user's choice | | CANDIDATE |
| Widescreen / aspect ratio | 4:3 | Wider aspect ratios | Needs the camera's projection widened, a rendering-only change | CANDIDATE |
| Display frame rate | 59.94 Hz | Higher rates | Logic and streamed audio stay at 59.94 Hz; rendering is decoupled (`IOP_STREAM.md` "Clock domains") | CANDIDATE |
| **Field presentation** (Original profile) | (a), decided by the user 2026-10-09: each 512x224 field line-doubled to the 448 lines and placed at its interlaced height (the field the game draws half a line lower, OFY 1936.5, one output line lower), decided per field from the XYOFFSET_1 that drew it; the line it uncovers shows BGCOLOR; nearest, no smoothing, no CRT simulation | (b) plain line-doubling; (c) combining each field with the previous one (not built) | Pure platform-layer presentation after the GS framebuffer: the game code and the field bytes are the same with any choice, and a future PS2 build is unaffected. What (a) does and does not do (measured in the presentation preview, port `build/presentation_preview/`, 2026-10-09): the whole-picture bob of (b) is gone and motion stays smooth, but each field carries only every other line's detail, so every horizontal edge still flickers by one line each field (centred on where it is). Built 2026-10-09: `em_gfx_field_presentation` (em_gfx.h) mode `EM_GFX_FIELD_INTERLACED` (it replaces the placeholder `EM_GFX_FIELD_SPREAD`), the mapping `src/gs/em_gs_display.h`, the Metal presenter (macOS and iOS); GS_EXACT.md section 11. Measured fact kept for reference: at first control the port's field is FBP 0x38 with OFY 1936.5 where the original's is FBP 0 with 1936.0 (GS_EXACT.md section 10; the port's D_00810E80 has the other parity, cause not traced): (a) places each field by its own draw offset, so it is placed correctly either way. Could become a launcher option ((b), (c)); none is built. | BUILT |
| **Screen position** (the options screen's SCREEN ADJUST; Original profile presentation) | (a), decided by the user 2026-10-09: the 4:3 picture moves inside the window by the stored offset the way the original's code sends it to the display (DISPLAY2 DX = 636 + 5x, DY = 50 + 2y: x framebuffer pixels right, 2y lines down), BGCOLOR (black) where it uncovers the game rectangle, the far edge cropped | (b) keep the picture fixed (the offset stored and saved, not shown; what the port did until 2026-10-09) | The game's own SCREEN ADJUST row (00201F70, OPTIONS.md) moves the offset 0x70003B94 / 96 (clamped to -20..+20); main-loop step R 001AB4E0 hands it to the display environments and step U 00100550 to the display registers; both are bound since 2026-10-09 (GS_EXACT.md section 11). The direction (Left moves the picture right, Up moves it down) is inferred from the code and the register semantics, not observed on a screen: no recording shows a picture at a nonzero offset. On a TV the bezel hid the edges, so the setting centred the picture there; in a window it can only uncover black edges and crop the opposite side. GPU-drawn frames (the status pages and the options screen itself) take the new position one frame after the change (they are placed when they begin, from the previous iteration's registers). The movies stay at the default position in both values: the original's movie driver (00205050) stores its own display environment at offset 0. | BUILT |

Not planned: CRT, scanline or interlace simulation (user, 2026-09-23 and
2026-09-27).

---

## Controls and quality of life

From the "Future Enhancements" list in the port's `README.md` (the user's
file; read, never edit):

| Option | Original value | Enhanced value | Status |
|---|---|---|---|
| Slide down ladders | Climb down only | Slide down | CANDIDATE |
| Inverted aiming | Inverted (original) | Not inverted | CANDIDATE |
| Camera control | Classic (original) | Modern camera | CANDIDATE |
| Move while aiming | Not possible (original) | Allowed | CANDIDATE |
| Door transitions | Full black fade in/out on some doors (original) | No full black fade | CANDIDATE |
| Window follows the OS theme | Fixed | macOS window updates on dark/light theme changes | CANDIDATE |
| Keyboard key bindings (lane macos-complete, 2026-12-07) | The port's fixed map (WASD left stick, TFGH right stick, IJKL face buttons, Q / E L1 / R1, 1-4 L2 / L3 / R2 / R3, Return START, Delete SELECT; by key position since 2026-12-07) | Rebindable | CANDIDATE (the keyboard map is the port's host mapping, not the game's: the game's own button config is an original option) |
| Pause while the app is in the background (lane macos-complete, 2026-12-07) | Keeps running (the PS2 has no focus; held keys are released and a controller reads neutral) | Pauses | CANDIDATE |
| Subtitle fixes | Original subtitles | Corrected subtitles | CANDIDATE |

---

## Bug fixes (original behaviour is the default)

Places where the original code reads values its caller happened to leave in
registers. The Original value reproduces the original behaviour where the
port can; a fix option would give a defined result instead.

| Candidate | Original behaviour | Notes | Status |
|---|---|---|---|
| 0019D770 camera grid walker, no-span path | Walks using the $s1/$s2/$s4 its caller left (undefined in C) | Decomp FINDINGS "NEARMISS body corrections from the AREA01 lanes"; not shown to be reachable on the shipped data. The port currently refuses this path (a divergence to resolve first). | CANDIDATE |
| 0022BBC0 trail period / burst kind | With seq[0xD] >= 10 and a live actor, divides by the caller's $s1; a burst kind >= 6 reuses the previous actor's burst | Decomp FINDINGS "NEARMISS body corrections from the AREA01 wave-2 lanes" | CANDIDATE |
| 0017B300 manual reload top-up | A manual reload (L3, mode 2) with fewer rounds left than a full magazine still loads 30: it compares the total D_00810CB4 (which counts the loaded rounds too) against 30 minus the magazine, so magazine 16 with total 17 becomes magazine 30, total 17 | Found 2026-10-01 (AIM_FIRE.md section 8): the byte-matched decomp C and the port's em_aim_fire_control (test-aim-fire-control-reference) agree; the C10 AIM capture's reloads (aim_06, aim_07) do not reach the case. Off the recorded route; what the extra rounds do later (the total going below zero) is not traced. | CANDIDATE |

Add new original bugs here as they are found. Subtitle fixes are listed
under quality of life.

---

## Cut and hidden content

The source of truth is the decomp's `docs/CURIOSITIES.md` (reviewed
2026-09-27). Only its entries of a **restorable** kind (hidden system, hidden
or unreached UI, unreached content, cut content that left something on the
disc) may become options, and only once they are **decoded**. Each restored
item gets its own switch (Original value: off). Engine quirks are Original
behaviour; an optional fix for one belongs under "Bug fixes" above.

Restorable candidates today (none is decoded yet, so none is eligible):

| CURIOSITIES entry | Kind | Status |
|---|---|---|
| 1. Light and enemy perception (the old "light-based stealth system" premise is withdrawn; what remains is small) | hidden system | partial |
| 4. Passcode keypads with codes in memory | hidden or unreached UI | partial |
| 17. Area flag bit 2: alternate locomotion rows and a slow health drain | hidden system | partial |
| 23. Content on the disc not reached on the recorded routes | unreached content | partial |

Not candidates (corrected 2026-09-27): the "hidden animation entries" are
ordinary player clips, two of them on the first-level route (entry 3); the
15 dogtags, the infection diary and the 7th config row are shipped features
(entries 9, 10, 12). Re-read CURIOSITIES before any item becomes an option;
its statuses are the ones that count.

---

## Not launcher options (recorded so they are not mistaken for options)

- **Developer switches** (environment variables for development, not for
  players; STARTUP.md "Developer switches"):
  - `EM_NEW_GAME=1` (2026-09-30, workflow chain C10): skips the startup frontend
    and enters the original New Game route at once (001AC070 state 4,
    `em_game_install_new`), skipping the intro movie through the original
    START skip (one-shot: later movies skip by the pad alone); the player
    lands at the start of the AREA11 opening with normal control afterwards. `make test-new-game-switch` proves the
    opening starts from the title route's state. Not a launcher option: the
    Original profile always shows the frontend.
  - `EM_SLOT1_FIELD=0` (2026-11-18, port lane PORT-SLOT1-2D): the Original
    profile's world frames leave the kicked list's slot-1 segment undrawn
    (the field as before that step: no sight, no Gatling gauge bars; since
    PORT-SLOT1-B the letterbox bars, message text and fade then go to the
    GPU overlay pass as before).
    An A/B switch for `make test-slot1-field` and for tracing; the original
    always draws slot 1 (GS_EXACT.md section 9 "Slot 1").
  - `EM_START_AT=<name>` (2026-10-21, side lane save2; the user's decision of
    2026-10-19, "Like LOAD GAME"): `area01`, `area00` or `area01-revisit`;
    the boot title's LOAD GAME of the start-point card `build/start_saves/<name>`
    (read-only), pressed through by the frontend, into that area at the save's
    load pose; the boot runs unpaced to control. `make test-start-at`. Not a
    launcher option: a development start, and the cards are built locally
    from the fork recordings (`make start-saves`).
  - `EM_AIM_FIRE_TEST=r1`, `r2`, `r1hold` or `r2hold` with
    `EM_STARTUP_TEST=newgame-control` (since 2026-10-02 without a switch;
    AIM_FIRE.md section 1): the aim / fire input fixture after first
    control (aim, optionally fire, release). A test fixture, not a launcher
    option. The diagnostic gate `EM_AIM_FIRE_ORIGINAL=1` it used to need
    (2026-10-01, chain step AIM) is gone: the original aim / fire path is
    the only one (AIM_FIRE.md section 10).
  - `EM_SKIP_STARTUP=1`: the older debug fixture (`em_game_install`): a
    staged fixture scene read at once with demo status values; not the New
    Game route, and it does not reach the AREA11 opening. Kept for the
    legacy self-tests.
  - `EM_MUTE=1` (2026-10-11, PERFORMANCE.md "Progress" P2): a windowed run
    with silent output. The device and the mixer run as when audible, so
    timing does not change (STARTUP.md "Developer switches"). A development
    aid, not a launcher option.
  - `EM_HEADLESS_RASTER=0` / `=1` and the headless default of
    `EM_UNCAPPED` (2026-10-29, PERFORMANCE.md "Progress" P18; the user's
    go-ahead of that day): a headless run that checks and captures no
    picture records and parses its GS frames without drawing them (`=1`
    draws, `=0` skips), and a headless run is unpaced unless
    `EM_UNCAPPED=0` (STARTUP.md "Developer switches"). Speed aids for
    tests, harnesses and discovery runs, not launcher options: the game
    runs the same, and the Original profile's windowed run draws and paces
    as before.
  - `EM_FAST_UNTIL=<segment>:<offset>` (2026-11-18, port lane PORT-WATCH-FROM;
    src/game/em_fast.h; STARTUP.md "EM_FAST_UNTIL"): a recorded playback
    (`EM_INPUT_PLAY`) runs with no picture, no sound and no pacing, hidden,
    until the named tick, then plays normally (window, 59.94 Hz, sound) with
    the same state. Used by `tools/watch_takes.py --from / --at` to watch the
    guided run from a chapter; the game runs the same (tools/test_fast_from.py).
  - `EM_NO_RENDER=1` (2026-11-16, port lane NORENDER; src/game/em_norender.h):
    a headless run that reads no picture skips the work whose only output is
    the picture: the VU1 object kernels, the static-world and background
    packet walks, the chain page walk and the shadow passes' draws of the
    world flush (em_owner_draw_live draw_units, em_static_world_live_draw,
    em_background_live_draw, em_chain_page_live_draw, em_shadow_live
    flush_pass). Everything a draw consumes or resets is still done (the
    render context's page and static-run flags, the owner units' drawn
    count, the shadow passes' command lists, the fans and owner triangles
    em_shadow_live_page_skipped consumes), and the render context's own
    packet building (001C1D00, 001D1C50, the kick) runs unchanged, because
    the game's scratch matrices and the packet chain cursors live there.
    Honoured only when headless and with no `EM_HEADLESS_RASTER=1`, no
    picture or digest variable (CAPTURE, PRESENT, _PX, DUMP, DIGEST, _FB,
    GS_, PIXEL) and no `EM_AREA_CHANGE_LOG` (the tick log's digests are the
    draw modules' own). A skipped draw cannot latch a fail-stop, so a draw
    fault is not detected under the switch. Proof:
    `python3 tools/test_norender_equal.py take test1` (and `beat <name>`,
    `newgame`): per frame step, digests of the render-context storage, the
    scene state, the actor pool and the AREA01 actor view, rand(), the player
    and camera (`EM_STATE_TRACE=<file>`, a test aid), and the take's
    input / position log or the beat's start-at trace, equal with the switch
    on and off. `tools/watch_takes.py --check` and
    `tools/mid_route_beats.py` set it (`--render` / `EM_MID_ROUTE_RENDER=1`
    draw). A speed aid for comparison runs, not a launcher option.
  - `EM_DIAG_DIGESTS=1` (2026-10-11, PERFORMANCE.md "Progress" P4): the
    draw modules' diagnostic digests without the scene tick log, which
    otherwise turns them on (STARTUP.md "Developer switches"). A
    measurement aid, not a launcher option.
  - `EM_GS_TEX_COUNTERS=<file>` (2026-10-12, PERFORMANCE.md "Progress"
    P8): the GS frame recorder's texture lookup counters, one line per
    frame (STARTUP.md "Developer switches"). A measurement aid, not a
    launcher option.
  - `EM_GS_Z_COUNTERS=<file>` (2026-10-12, PERFORMANCE.md "Progress"
    P12): the GS frame's pixel test counters (texture samples, Z and DATE
    rejections), one line per frame (STARTUP.md "Developer switches"). A
    measurement aid, not a launcher option.
  - `EM_GS_TC_COUNTERS=<file>` and `EM_GS_TEXCACHE=0` (2026-10-15,
    PERFORMANCE.md "Progress" P13): the GS frame's decoded texture
    counters, one line per frame, and the frame without the decoded
    texture copies (the same bytes; STARTUP.md "Developer switches").
    Measurement and comparison aids, not launcher options.
  - `EM_GS_SPEC=0`, `EM_GS_SPEC_CHECK=1` and `EM_GS_SPEC_COUNTERS=<file>`
    (2026-10-15, PERFORMANCE.md "Progress" P14): the GS frame without its
    specialized span loops, the loops checked against the generic path,
    and the loops' counters, one line per frame (the same bytes;
    STARTUP.md "Developer switches"). Comparison and measurement aids, not
    launcher options.
  - `EM_GS_BANDS=<n>`, `EM_GS_LIST=1`, `EM_GS_EARLY_PARSE=0`,
    `EM_GS_EARLY_OPS=<n>` and `EM_GS_LIST_COUNTERS=<file>` (2026-10-15,
    PERFORMANCE.md "Progress" P15): the GS frame's bands a worker, one
    worker drawing the parsed list, the early parse off, the early parse
    forced to hand over after n ops, and the parse-once counters, one line
    per frame (the same bytes; STARTUP.md "Developer switches"). Comparison
    and measurement aids, not launcher options.
  - `EM_GS_SIMD=0` (2026-12-10, PERFORMANCE.md "Progress" P25): the GS
    frame's span loops a pixel at a time instead of four (the same bytes;
    STARTUP.md "Developer switches"). A comparison aid, not a launcher
    option.
  - `EM_GS_ONE_THREAD=1` / `0` (2026-12-10, PERFORMANCE.md "Progress"
    P24): a single GS worker on its own thread or on the game's, and the
    host's default worker count (3 on Apple hosts with 4 or more
    performance cores; `EM_GS_THREADS=<n>` overrides). The same bytes at
    every count; not launcher options.
  - `EM_GS_TAIL=0` (2026-12-10, PERFORMANCE.md "Progress" P21): a world
    frame's slot-1 stream with transfers (its tail) drawn on the game's
    thread after a wait for the frame, as before P21, instead of by the
    frame's workers (the same bytes; STARTUP.md "Developer switches"). A
    comparison and measurement aid, not a launcher option.
  - `EM_IOP_TICK_PHASE=<half-lines>` (2026-10-17, the user's decision of
    that day, "Align it for the video", on the decision opened 2026-10-16:
    the sound driver's tick phase under the PS2 disc-drive timing switch):
    the IOP stream backend's driver tick grid starts N (0..127) half-lines
    into its 128-half-line period at its boot, so a comparison video can
    line the port's sound driver up with one recorded PCSX2 run (the
    decomp's `tools/video_compare` `--iop-tick-phase N`, the same kind of
    alignment as the PS2 side's `--fork-title-delay`). Off (unset) by
    default; the Original profile never sets it, and unset nothing changes
    (the level smokes' tick logs byte-identical, newgame-control 9.599849).
    No capture records the PS2's phase, and on a PS2 it follows the time
    since the driver armed its timer, so it stays a comparison setting, not a
    player or launcher option. Fitted to the demo_level_1018 fork pass with
    `EM_PS2_DISC_DRIVE_TIMING=1`: 68 for the native playback of that
    recording (the video's pass), 104 for the level smoke's own run (the
    value counts from the backend's boot; STARTUP.md "Developer switches";
    IOP_STREAM.md "What it gives the live route with the switch on" item 3).
    Since 2026-11-19 it moves the SFX side's ticks too (one IOP driver timer,
    SFX_SEQUENCER.md "Where the driver runs").
  - `EM_IOP_TICK_ALIGN=<counter>:<half-lines>[,...]` (2026-11-19, lane
    PORT-SFX-PHASE; the same kind of comparison aid as `EM_IOP_TICK_PHASE`
    under the user's decision of 2026-10-17): at the recording's counters,
    the IOP driver's tick grid moves to where the window's fork capture
    measured it (the fork's tick is 127.998 half-lines, so its phase drifts
    a period every ~14,500 fields and needs one entry per window). Only the
    sound comparisons' `--iop-align` (tools/watch_takes.py,
    tools/guided_chain.py) sets it; off by default, never a player or
    launcher option (STARTUP.md "Developer switches";
    SOUND_SECOND_HALF.md 5.1).
  - `EM_PS2_DRIVE_REPLAY=<file>` (2026-10-19, the user's decision of that
    day, "Comparison-only replay", on the decision opened the same day: the
    AREA01 seek spread under the PS2 disc-drive timing switch): with the
    switch on (`EM_PS2_DISC_DRIVE_TIMING=1`, required), each disc read the
    file names takes exactly the seek fields the fork recording measured
    for it; every other read takes the drive model. The PS2 drive's far
    seeks take 6 or 7 fields read by read with no pattern a capture records
    (a01_03: 7 reads at 6, 9 at 7), so the model's one value per class
    cannot follow a recording read for read. The tables are recorded on the
    fork from the user's own disc (`tools/record_drive_replay.py`) into
    ignored `build/drive_replay/` and never committed (disc-derived timing
    data); the level 2-4 harnesses merge the tables of the phases they run
    (`tools/drive_replay.py`; `tools/test_level_smoke_area01.py` runs with
    it by default, `--no-drive-replay` without). Since 2026-10-20 the same
    table also carries the screen-module loader's bank-load reads (lines
    `L ...`, derived from the fork traces; a00_08's module 0x1D), under the
    same decision ("each disc read"); unset, the loader is unchanged too.
    Since 2026-11-19 (lane PORT-LOAD-TIMING) it also carries each guided
    take's area loads' sound-bank transfer answers (lines `B ...`: 001FB910's
    SIF DMA status and 001FB3E0's IOP acknowledgement queries, in call order,
    as the fork answered them; IOP_STREAM.md "The sound-bank transfer's
    recorded answers"), so a chain's area loads pass the original's frames;
    this is DMA and IOP time, not disc time, so it is recorded only for these
    comparisons and the switch's own model keeps the one measured New Game
    rule ("Only with the switch", 2026-10-15). Off (unset) by default;
    the Original profile and the launcher never set it, and unset nothing
    changes (the first-level smokes' tick logs byte-identical, newgame-control
    9.599849). A comparison setting like `EM_IOP_TICK_PHASE`, never a player
    or launcher option (STARTUP.md "Developer switches"; IOP_STREAM.md
    "Drive replay").
    Since 2026-11-18 (lane PORT-DRIVE-REPLAY; IOP_STREAM.md "Guided takes") the
    same switch serves Claude's guided takes and the user's own takes: one table
    per take recorded on the fork's exact replay of it
    (`tools/record_drive_replay_guided.py`, ignored decomp
    `build/drive_replay_guided/` and `build/drive_replay_takes/`), mapped by the
    input playback tick by tick (`EM_INPUT_PLAY`) or by `EM_START_AT_COUNTER0`.
    **Watching the takes uses it by default as a comparison aid**:
    `tools/watch_takes.py` (the `--check` runs and the user's `--from` / `--at`
    viewing alike) serves every take of the chain that has a table, so a
    playback follows the original's disc timing read for read and stays on the
    recording (the guided chain from the title was exact only to segment 978
    without it); `--no-drive-replay` plays with the drive model instead.
    `tools/guided_chain.py` serves it by default too since lane PORT-CARD-CHAINS
    (2026-11-19; `--no-drive-replay` without). This is never
    game behaviour: the game itself, every launcher setting and the Original
    profile answer at host speed (the user's decision of 2026-09-27), and the
    PS2 disc-drive timing switch the playbacks set stays the optional switch it
    is.
  - `EM_SPU2_OUTPUT_TEST=voice` (the SPU2 output model, SPU2_OUTPUT.md;
    recorded 2026-10-29): replaces the SFX mix with the experimental pre-core
    dry voice sum of the public DSP model, for waveform comparisons only (no
    reverb, master volume, core routing or stream voices). Unset (the
    default) or any other value changes nothing (`make test-spu2-output`);
    never a player or launcher option (STARTUP.md "Developer switches").

- **The game's own options** (chain step OPTIONS, 2026-10-08; OPTIONS.md):
  vibration, sound (stereo / mono), screen position, button config and the
  rest of the options screen SELECT opens are the original's settings
  (D_00810118, the masks 0x70003B74..83, the offset 0x70003B94 / 96), kept
  in the game's state and its saves, not launcher options. The title's
  OPTIONS (00200A40, bound 2026-11-18) writes the same storage, so the
  title's and the in-game screen always agree; the screen position's
  presentation is the decided (a) above for both. No conflict found. The memory cards
  are host folders (`data/memcard/slot1`, `slot2` in the data folder: a
  checkout's working directory, the macOS app's `~/Library/Application
  Support/Extermination` (`MACOS_APP.md`), the iOS app's Documents) holding the card's files in the original's
  layout: a platform mapping, not an option.
- **The emulator's movie timing** (2026-10-16, GS_EXACT.md 10.4 "The field
  clock"): in the fork's recordings a movie's teardown RPC (00113F68) can
  return a field late (the New Game movie of run newgame/d1, Roger's
  departure movie on the d4 chain), which moves both closing waits and
  inverts the field relation after the movie; and each movie's opening
  waits longer for the disc before its gate (12 vblanks in E001, 21 in the
  New Game movie). Both are emulated IOP and disc time, not the game's
  code, so the port runs movies at host speed with no option for them (the
  PS2 disc-drive timing switch covers the stream reads it measured, not the
  movies). Which field relation a game has after the New Game movie is the
  player's own title timing (both outcomes original), not an option.
- **PS2 compile target:** the user eventually wants to compile the port's game
  code for the PS2 and put it in the ELF to test it in the emulator. That is a
  build target, not a player option.
- **Windows and Linux support:** platform backends, not options.
- **The macOS app's shell** (lane macos-complete, 2026-12-07; `MACOS_APP.md`):
  the data folder, the first-launch setup, the quit confirmations (Cmd-Q,
  the close button, Escape), a quit waiting for a memory-card save in
  progress, full screen and the remembered window, held keys released when
  the window loses focus, the keyboard map by key position, no display sleep
  while in front, the alert when the game stops on a fail-stop, "Rebuild Game
  Data…" in the menu. Host
  presentation and input handling: nothing the game computes changes, so
  they are not options. Their developer switches: `EM_DATA_DIR=<dir>` (the
  data folder), `EM_SETUP_DISC=<image>` (the setup without a window),
  `EM_SETUP_SNAPSHOT=<png>` (+ `_DISC`, `_DARK`, `_STATE`: the setup window
  drawn offscreen), `EM_SETUP_REBUILD=1` (the setup over good data, as
  "Rebuild Game Data…" starts it), `EM_APP_REBUILD_ON_EXIT=1` (as if that
  item was chosen), `EM_DISC_ELF=<file>` (a rebuilt image's boot ELF), and the stub
  builder's `EM_ASSETS_STUB_CHECKOUT`, `EM_ASSETS_STUB_PYTHON`,
  `EM_ASSETS_STUB_DRY=1`.

Last updated: 2026-12-10 (lane FIN-A04C: the PS2 disc-drive timing switch now times every screen-module load, "Screen-module loads" in its details; Original unchanged; no option opened or decided).

## Change history

Newest first; each entry is the former "Last updated" text, unchanged.

- 2026-12-10 (port lane PERF-GPULIVE: one decision opened, "Which exact GS model Original uses (CPU or GPU)", in "Decisions for the user to review"; nothing flipped). Before, 2026-12-10 (port lane PERF-PLAN: the developer switch `EM_GS_TAIL` recorded in "Not launcher options"; no option found or decided). Before, 2026-12-07 (lane macos-complete-2: "Rebuild Game Data…" and its two developer switches under "Not launcher options"; no option decided). Before, 2026-12-07 (lane macos-complete: two Controls candidates (keyboard key bindings, pause in the background); the macOS app's shell and its developer switches recorded under "Not launcher options"; the memory-card folders' place in the app). Before, 2026-12-05 (editorial: the drive-timing notes moved out of their table cell and this line made a date; no option found or decided). The last change to an option's record was 2026-11-20; earlier entries are in "Change history" below.
- 2026-12-07 (lane SOUND-6: "A sound's key-on and key-off in one exchange" opened in "Decisions for the user to review": the original's outcome depends on sub-sample IOP timing; the port keeps the key-off lost; nothing changed).
- 2026-12-07 (lane SOUND-6: "SPU2 core stage" recorded under "Timing and authenticity": the stage in the Original output, `EM_SOUND_DRY_MIX=1` the earlier dry mix as a comparison switch; "Core 1's reverb DIFF source pair" now heard as (b); still open).
- 2026-12-07 (lane SOUND-6: "Core 1's reverb DIFF source pair" built behind one switch, (b) the Original default pending user review, (a) for the fork comparisons; still open).

- 2026-12-07 (lane SOUND-5: "Core 1's reverb DIFF source pair" checked against Sony's SPU2 Overview, which does not document the per-tap effect registers; the decision stays open, rephrased with what is audible and a recommendation, (b) with (a) as a comparison switch).
- 2026-12-07 (lane SOUND-4: one decision opened, "Core 1's reverb DIFF source pair", in "Decisions for the user to review"; built as the fork's decode in the comparison-only core stage; nothing in the Original output changed).

- 2026-11-20 (port lane ENDING: the PS2 disc-drive timing switch measures the ending's module 0x37 (g80's busy fields, the handoff to the pictures 28 frames as the original's); no option found or decided).
- 2026-11-19 (port lane PORT-SFX-PHASE: the comparison-only developer switch `EM_IOP_TICK_ALIGN` recorded in "Not launcher options", and `EM_IOP_TICK_PHASE` now moves the SFX side's ticks too (one IOP driver timer); no option found or decided).
- 2026-11-19 (port lane PORT-LOAD-TIMING: the comparison-only `EM_PS2_DRIVE_REPLAY` table's `B` lines, the guided takes' recorded sound-bank transfer answers, recorded in "Not launcher options"; no option found or decided).
- 2026-11-18 (port lane PORT-SLOT1-2D: the developer switch `EM_SLOT1_FIELD=0` recorded in "Not launcher options"; no option found or decided).
- 2026-11-18 (port lane PORT-OPTIONS: the title's OPTIONS writes the same settings as the in-game options; no option found or decided).
- 2026-11-16 (port lane NORENDER: the developer switch `EM_NO_RENDER=1` recorded in "Not launcher options"; no option found or decided).
- 2026-10-29 (review lane B1: the comparison-only developer switch `EM_SPU2_OUTPUT_TEST=voice` recorded in "Not launcher options"; no option found or decided).
- 2026-10-29 (port lane P1: the developer switch `EM_HEADLESS_RASTER` and the headless default of `EM_UNCAPPED` recorded in "Not launcher options"; no option found or decided).
- 2026-10-21 (side lane save2: the developer switch `EM_START_AT=<name>` recorded in "Not launcher options"; no decision open).
- 2026-10-20 (the comparison-only developer switch `EM_PS2_DRIVE_REPLAY` also serves the screen-module loader's bank-load reads, under the same decision; no option found or decided).
- 2026-10-19 (the user's decision "Comparison-only replay" on the AREA01 seek spread: the comparison-only developer switch `EM_PS2_DRIVE_REPLAY` built and recorded in "Not launcher options"; no decision open).
- 2026-10-19 (one decision opened: the AREA01 seek spread under the PS2 disc-drive timing switch, in "Decisions for the user to review"; nothing built).
- 2026-10-17 (the user's decision "Align it for the video" on the sound driver's tick phase: the comparison-only developer switch `EM_IOP_TICK_PHASE` built and recorded in "Not launcher options"; no decision open).
- 2026-10-16 (the timing follow-ups of the demo_level_1017 video: "The sound driver's tick phase under the PS2 disc-drive timing switch" opened in "Decisions for the user to review"; `make test-level-smoke-ps2-drive` now plays through the AREA01 arrival).
- 2026-10-16 (the field clock step: "The emulator's movie timing" added to "Not launcher options"; no decision open in this registry).
- 2026-10-16 (the sound-bank DMA step: the user's decision of 2026-10-15 ("Only with the switch") built in the PS2 disc-drive timing entry (the measured 0x492D0-byte SIF DMA's first status query pending with the switch on, transfers of other sizes unchanged, 9 sound-bank calls, the veil 258 frames); "The PS2's DMA transfer time" removed from "Not launcher options"; no decision open). Before, 2026-10-15 (the parse-once step, PERFORMANCE.md "Progress" P15: the developer switches EM_GS_BANDS=<n>, EM_GS_LIST=1, EM_GS_EARLY_PARSE=0, EM_GS_EARLY_OPS=<n> and EM_GS_LIST_COUNTERS=<file> recorded; no option found or decided). Before, 2026-10-15 (the specialized span loops step, PERFORMANCE.md "Progress" P14: the developer switches EM_GS_SPEC=0, EM_GS_SPEC_CHECK=1 and EM_GS_SPEC_COUNTERS=<file> recorded; no option found or decided). Before, 2026-10-15 (the decoded texture cache step, PERFORMANCE.md "Progress" P13: the developer switches EM_GS_TC_COUNTERS=<file> and EM_GS_TEXCACHE=0 recorded; no option found or decided). Before, 2026-10-12 (the early Z test step, PERFORMANCE.md "Progress" P12: the developer switch EM_GS_Z_COUNTERS=<file> recorded; no option found or decided). Before, 2026-10-12 (the texture lookup step, PERFORMANCE.md "Progress" P8: the developer switch EM_GS_TEX_COUNTERS=<file> recorded; no option found or decided). Before, 2026-10-11 (the digest gate, PERFORMANCE.md "Progress" P4: the developer switch EM_DIAG_DIGESTS=1 recorded; no option found or decided). Before, 2026-10-11 (the windowed presentation step, PERFORMANCE.md "Progress" P2: the developer switch EM_MUTE=1 recorded; no option found or decided). Before, 2026-10-09 (the disc-lead step: the user decided the open PS2 disc-drive timing decision ("Yes, model it (17)"), built: the switch's model gives the first stream read after a module-loader read 17 seek fields; no decision is open. Before, the music-lead step: one decision opened, the PS2 disc-drive timing switch's missing rule for the first stream read after a module load; the switch entry's opening note corrected (the seek follows the New Game's last loader read, not the intro movie). Before, the same day, the user's decisions on the two open presentation choices, both (a): the field presentation (line-doubled at the interlaced height) and the screen position (the picture moved by the SCREEN ADJUST offset) are built and moved to "Graphics and display"; no decision is open. Before, 2026-10-08, chain step ROUTE: every entry re-read against the full verification run at port HEAD 2e5fa30; no option found, decided or built; the two decisions for the user (field presentation, the screen position's presentation) stay open and are FIRST_LEVEL_AUDIT.md 1b item 3; the PS2 disc-drive timing switch passes `make test-level-smoke-ps2-drive` through roger and newgame-control gives 9.599849 (locked_ticks 1301) at host speed. Before, chain step AUDIO left this file unchanged. Before, chain step OPTIONS: the screen position's presentation added for review; the game's own options and the memory-card folders recorded as not launcher options; screen modules 0x2A / 0x2B load at host speed in both drive modes like the other page modules (no recording of their reads; the OPTIONS recordings hold D_00275BD8 set for 23 rows in each). Before, 2026-10-03, chain step BRANCHES: the PS2 disc-drive timing switch's scope gains the BRANCH take pages (host speed in both modes, no recording of their reads) and Roger's talk line (the stream model); no option found or decided. Before, 2026-10-02, chain step EXIT: the PS2 disc-drive timing switch's scope gains the level exit's AREA01 load, host speed in both modes (no recording); the departure movie's skip is the original's START skip, not an option; no option found or decided. Before, chain step AIMLIVE's fix round: the developer gate EM_AIM_FIRE_ORIGINAL removed (the original aim / fire path is the only one), the EM_AIM_FIRE_TEST fixture kept as a test fixture; "Inverted aiming" and "Move while aiming" stay CANDIDATE: the Original profile now plays the original stances (row for row against the AIM captures); no option decided. Before, chain step AIMLIVE: the developer gate's description (melee selected, where r1 / r2 now stop); "Inverted aiming" and "Move while aiming" stay CANDIDATE: the original stances run row for row against the AIM captures behind the gate, ordinary play is unchanged, no option decided. Before, 2026-10-01, chain step AIMCAM's fix round: the gate's fixture name `smoke` for the level smoke's aim side runs; no option found or decided. Before, chain step AIMCAM: the developer switch's hold modes r1hold / r2hold; no option found or decided. Earlier, chain step AIM: the bug-fix candidate "0017B300 manual reload top-up" and the developer switch EM_AIM_FIRE_ORIGINAL recorded; earlier the same day the developer switch EM_NEW_GAME=1 and the older EM_SKIP_STARTUP=1 fixture; no option decided).
