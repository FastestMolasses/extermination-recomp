# The second half's sound against the original

Lane PORT-SND2, 2026-11-19. The second half's picture was compared with the
original's GS frame by the gspics lanes (DRAW_LIST_AUDIT.md section 4); this
does the same for the sound, over Claude's guided run (decomp
`build/guided_play/`, g01..g80), which the port plays tick-exact from the title.

## 1. The boundary: the EE sound state and the RPC 0x64 exchanges, tick by tick

Everything the game code decides about sound is on the EE: the SFX sequencer
and allocator (001152D8 and its callees: the track table D_0027E0C0, the voice
records D_0027CCC0, the cursor and serial D_0027F740 + 0x30 / + 0x34), the
stream lanes and cues (D_00282150..A7, the voice ring D_00281CF0, the delayed
cues D_00281F30, the looped-service tables D_00281B70 / D_00281C30), and the
command queue D_0027F7C0 that each field's exchange (001152D8's 001191F0(0x64,
...), the call at 0x001157B4) sends to the IOP driver: key-on / key-off masks,
pitch, volume words, ADSR, sample addresses, EON / NON, and the stream
library's commands (0x16 effect return, 0x40.., the lanes' reads). These are
game-code outputs, equal tick for tick when the port is the original, and the
fork samples them inline (watch tables), with no stops and no observer effect.
So this is the boundary used: exact and cheap (a window of 600 ticks costs
seconds on the fork and nothing in the port).

The mixed PCM was not compared. Below this boundary is the IOP driver and the
SPU2: the ENVX the IOP returns (whose sampling phase is hardware timing), the
voice rendering, reverb and the core mix, which SPU2_OUTPUT.md keeps open (no
permitted source for the core stage; the port's Original output keeps the
existing renderer). A PCM comparison only becomes meaningful where the
commands are equal, which this establishes first.

## 2. Tools

| Tool | Side | What |
|---|---|---|
| `EM_SOUND_DUMP` / `EM_SOUND_DUMP_AT` | port | per tick whose recorded engine counter is in a range: the tick log's `"snd"` object (now with `"tlr"`, the tracks' volume requests) and the fields' exchanges since the previous tick (`em_scene_bindings_sound_dump`, `em_stream_live_exchange_log`, `em_sfx_keep_exchange`). Comparison only; unset, nothing is read or written. Called from the replay tick (EM_INPUT_PLAY) and from a pad script's head hook (EM_START_AT_COUNTER0) |
| `tools/watch_takes.py --snd-dump TAKE:R0-R1,...` | port | the whole guided run from the title in one process, dumping the windows (quits after the last). A tick with more than 32 exchanges (a movie's) keeps the first 32 and the last 8 that carried commands (since lane SOUND-8), so a movie's end is compared |
| `tools/guided_chain.py --snd-dump TAKE:R0-R1,...` | port | the same from a chain's card start (only windows after the chain's first area load compare: a LOAD GAME restarts the music and leaves the history's voices and delayed cues behind) |
| `tools/capture_sound_original.py TAKE R0 R1` | original | replays the kept take on the fork (hidden, the run lock, Metal as the takes), watch tables at every loop top and at 0x001157B4; every loop-top row checked against take.rec (counter, position). Output `../extermination-decomp/build/sndpics/orig/<take>/r<R0>_<R1>/` (a kept recording) |
| `tools/capture_sound_original.py ... --iop-ticks --out .../iop_r<R0>_<R1>` | original | also three tables: every IOP driver wake (SNDN2DRV.IRX +0x328), every RPC 0x64 (+0x12C) and every vsync, each row with its EE cycle (section 5.1). The eleven windows' are in decomp `build/sndpics/orig/<take>/iop_r<R0>_<R1>/` (kept) |
| `tools/capture_sound_original.py ... --watch-pc PC [--watch-span NAME:ADDR:LEN] [--watch-reg NAME]` | original | one more fork watch table, `w_<PC>.tbl`, sampled inline each time the EE reaches PC: the default sound spans, or the given EE spans and argument registers (lane SOUND-8; it replaced lane SOUND-7's scratch copy). `--watch-pc 0x001F9BF0` marks each movie end |
| `tools/iop_tick_align.py IOPDIR [COUNTER...]` | original | from an `--iop-ticks` capture: the half-lines from each exchange to the fitted next driver tick, as `EM_IOP_TICK_ALIGN` entries (one every 150 counters by default); `watch_takes.py` / `guided_chain.py --iop-align` use it for the `--snd-dump` windows |
| `tools/compare_sound_ticks.py PORT ORIG...` | both | pairs by engine counter and compares, per tick: lanes, cues, music clip, voice ring, D_00281B70 / C30, delayed cues, cursor and serial (by difference), every live voice record (17 fields), the reaper's ENVX test, the tracks' volume requests and each exchange (SFX commands through a voice map; stream commands in order) |
| `tools/test_sound_second_half_reference.py` | both | the pinned windows (quick: chain g20 to g73 row 2680; `EM_TEST_FULL=1`: every window from the continuous run) |

What the comparison normalises, and why (compare_sound_ticks.py's docstring
has the rules): voice numbers (00117428 starts at a cursor that the title's
sounds advanced in the original; the port's SFX side starts at the New Game's
registry load), so voices are mapped by the exchange's commands and the
key-on serial; the global serial and cursor by their difference; sample
addresses (the port names the sample) by a one-to-one map; EON / NON on the
mapped voices only; the stream voices' age and bank handle and the free
records (boot history). The ENVX words are compared as the reaper reads them
(`< 2`), not as values: the IOP samples the envelope at its own tick, whose
phase is hardware timing.

Reproduce (port root; macOS arm64, the fork x86_64 under Rosetta):

```sh
python3 tools/capture_sound_original.py g42_area18_area14 0 600     # ~10 s .. 3 min per window
python3 tools/watch_takes.py --check --root ../extermination-decomp/build/guided_play g01_title_newgame \
    --snd-dump g42:0-600                                            # the port reaches g42 in ~1 h
python3 tools/compare_sound_ticks.py build/sndpics/watch_g01_title_newgame/port/sound.jsonl \
    ../extermination-decomp/build/sndpics/orig/g42_area18_area14/r0_600
```

## 3. Results

Port at sndpics 6c334655 (all three fixes below) playing the whole guided run
from the title (`watch_takes.py --check --root .../guided_play g01_title_newgame
--snd-dump ...`); the original from each take's own start state on the fork
(every loop-top row on take.rec: counter and position). "Equal" means equal
at every paired tick after the normalisations of section 2.

| Window (take rows) | Area, what | Ticks paired | Equal at every tick | Differences (first counter) |
|---|---|---|---|---|
| g02 100..160 | AREA11 (first level), steps | 61 | every key | none |
| g12 16485..17085 | AREA15 arrival (load, scene, play) | 601 | cues, ring, D_00281B70 / C30, tracks' requests, **every exchange** (SFX and stream) | lane read phase 4 ticks (182585: a music refill read starts a tick early); D_00281F30 stale records (all 601, inactive); a voice reset a tick apart in the first 2 rows |
| g40 4000..4600 | AREA14 (play, booster) | 601 | cues, ring, B70 / C30, requests, **every exchange** | lane 4 + 4 ticks (412858); D_00281F30 stale; a voice reset a tick apart (412863, 3 ticks) and the allocator cursor after it (147 ticks) |
| g42 0..600 | AREA18 (play) | 601 | cues, ring, B70 / C30, 599 exchanges | the repeating sound 0x7E6 (two voices, every ~40 ticks) is reset a tick later in the port (419783) and its tracks freed a tick later (419803; requests 39 ticks); voice numbering follows; at 420285 two of a three-voice key-on find no voice in the port (the allocator with the previous voices still held): **two voices missing**; serial 47 ticks, voices 66 |
| g46 0..600 | AREA17 arrival (load, play) | 600 | cues, ring, requests until 438399 | the looped sound 0x411 starts on track 0 in the port, track 1 in the original (438399: 00119EA0's lowest free track; the original's track 0 still held), so D_00281B70 / C30 slots, the track's requests and the voices' owner differ from there (180 ticks); lane 4 ticks |
| g73 2440..2680 (chain g20 from card g73) | AREA20 arrival scene | 241 | every key but one | D_00281F30: the card start's (a LOAD GAME leaves the earlier areas' records behind) |
| g60 1334..1761, g73 2080..2680, g75 1884..2484, g77 1000..1600, g80 100..700 and 21000..21600 | AREA16 arrival, AREA20 arrival, AREA21 arrival and the Gatling phase, the ending scene and the credits | captured | | the port's continuous run had not reached them at hand-back (about 95 minutes from the title); `compare_sound_ticks.py` with section 2's command |

**With one IOP timer and the capture's tick (lane PORT-SFX-PHASE,
2026-11-19).** The port at sfxphase (the SFX side on the stream backend's
grid, section 5.1) playing the whole guided run from the title with
`--iop-align` (`EM_IOP_TICK_ALIGN` from each window's `--iop-ticks`
capture); g73..g80 from chain g20 (card g73) with `--iop-align`. The
compare tool's voice map now rotates over the 44 SFX voices (it had mapped
a voice into the stream voices 0..3).

| Window | Paired | Differences now (first counter) | Before (section 3) |
|---|---|---|---|
| g02 100..160 | 61 | none | none |
| g12 16485..17085 | 601 | f30 (stale, 5.3); vo / envx 2 at the window's first row (before the first alignment entry) | + lane 4 |
| g40 4000..4600 | 601 | lane 4 (413216); f30; cur 93 (413155) | lane 8, vo 3, envx 3, cur 147 |
| g42 0..600 | 601 | 0x7E6 still reset a tick late (419783: vo 59, envx 57), the key-on at 420286 still two voices short (ser 47, xsfx 1), tlr 38, cur 234; lane 8; f30. 2026-12-07 (SOUND-3, SOUND-6): both fixed; vo 1, envx 1, ser 0, tlr 0, cur 37 left (item 8) | vo 66, envx 64, tlr 39, xsfx 2 |
| g46 0..600 | 601 | 0x411 still on track 0 (438399: b70 / c30 180, vo / envx 186, tlr 185, cur 184); f30. 2026-12-07 (SOUND-6): explained, a same-exchange key-off that the original's sub-sample timing let through (item 8) | + lane 4 |
| g60 1334..1761 | 364 | the run faults at counter ~525336 (5.7); from the window's first row vo 115 / envx 113, from 525284 serial, exchanges, b70 / c30 | not reached |
| g73 2440..2680 (chain g20) | 241 | f30 (the card start's) | the same |
| g75 1884..2484 (chain g20) | 245 | the load row 605901 (clip 3, xsfx / xstr 1); lane 4 (606000); f30 | not compared |
| g77 1000..1600 (chain g20) | 601 | lane 12 (615542); f30 | not compared |
| g80 100..700 (chain g20) | 601 | vo / envx 418, tlr 94, xsfx 267 from the first row: the card start's history (the original holds one more track: owners 10 / 11 against 9 / 10, three more key-ons before the window), not comparable from a card | not compared |
| g80 21000..21600 | 0 | the credits run no world frame, so only the continuous run can dump them, and it stops in AREA16 (5.7) | not compared |

Before the fixes, every window above also differed in the tracks' requests
and the volume words of the player's steps (g02: 4865 / 4870 against 4878 /
4878; AREA20's arrival 3859 / 4089 against 4096 / 4096) and in the exchanges
after each area load (00116DB8's re-sends: AREA15 at 182486, AREA20 at
597785).

**The whole guided run from the title (lane SOUND-7, 2026-12-07).** The port at
SOUND-7 (sound6 merged, the bank handle of 5.4) playing the guided chain from
the title in one process with `--iop-align` (`watch_takes.py --check --root
.../guided_play g01_title_newgame --snd-dump ... --iop-align`; 669,691 ticks, all
on the recording); every window from that one run, so none starts from a card.
New original captures (decomp `build/sndpics/orig`, kept): the whole of g03
(`g03_area01/r0_22512`, AREA01, no IOP tick alignment), one-row captures of
g04..g12 and g74 / g75 for the history, g75 rows 1767..1884.

| Window | Area, what | Paired | Differences (first counter) | Class |
|---|---|---|---|---|
| g02 100..160 | AREA11 | 61 | none | |
| g03 0..22512 | AREA01, the whole take | 22,513 | ser / cur / b70 / c30 / tlr after each of 8 same-exchange key-offs the original took (first 28001); a voice end a tick apart (first 20928); lane 718 | item 8 (decided); the IOP tick phase (no alignment in this take); 5.2 |
| g12 16485..17085 | AREA15 arrival | 601 | f30 slot 1 (5.3); vo / envx 2 at the first row | 5.3; before the first alignment entry |
| g40 4000..4600 | AREA14 booster | 601 | lane 4; f30 slot 1; cur 409 | 5.2; 5.3; the voices' places (item 8's serial gap) |
| g42 0..600 | AREA18 | 601 | lane 8; f30 slot 1; cur 93; vo / envx 1 (420323) | 5.2; 5.3; voice places; a voice end a tick apart |
| g46 0..600 | AREA17 arrival | 601 | b70 / c30 180 (438401), vo / envx 186, tlr 185, cur 184: AREA17's 0x411 on track 1 instead of 0 after the same-exchange key-off at 438395; f30 slot 1 | item 8 (decided: the port keeps the common outcome); 5.3 |
| g60 1334..1761 | AREA16 arrival | 428 | cur 179; vo / envx 1 (525369: a voice end a tick apart) | voice places; tick phase |
| g73 2080..2680 | AREA20 arrival | 601 | cur 242 | voice places |
| g75 1884..2484 | AREA21 arrival | 601 | clip 359 (605545: D_00275B2C 57 in the port, 0 in the original, until the next lane-0 cue at 605904); cur 245 | **item 10** (001F9BF0 at a movie's end); voice places |
| g75 1884..2484 again (lane SOUND-8) | AREA21 arrival | 601 | cur 245 (605901, the load row) | item 10 fixed (the clip equal on all 601 ticks); voice places |
| g77 1000..1600 | AREA21, the Gatling phase | 601 | lane 12 | 5.2 |
| g80 100..700 | the ending scene | 601 | lane 4 | 5.2 |
| g80 21000..21600 | the credits | 601 | none | |

**The movie ends (lane SOUND-8, 2026-12-07).** The port at sound8 (001F9B20 / 001F9BF0, the dump's
movie tail) playing the whole guided chain from the title with `--iop-align` (604,566 ticks, all on the
recording; 10 movies), against new captures of every movie end with a watch table on 001F9BF0
(`capture_sound_original.py TAKE R0 R1 --watch-pc 0x001F9BF0`, decomp `build/sndpics/orig`, kept). In each
the original calls 001F9BF0 once, and the port's epilogue exchange equals the original's (21 commands: 0x3F
x 4, 0x28 x 2, 0x15 x 2, then 001F9820's 0x3C, 0x3E / 0x40 / 0x41 x 4), as do the prologue's stream
commands (0x16 x 2, 0x3F x 4, 0x3D). compare_sound_ticks.py still marks two exchanges per movie end: the
movie tick (the wrapper's own 0x46..0x4E and its 0x28 mute are not sent) and the next row (the epilogue
lands one row early, item 11). Both fixed by lane SOUND-9 (items 11 and 12): at g02's movie end every key
is equal on all nine rows.

| Movie end (take rows, 001F9BF0's counter) | Paired | Differences besides the two exchanges |
|---|---|---|
| g01 262..270 (1577, the New Game's intro) | 0 (the title: no SFX state yet) | the epilogue and prologue equal by hand (`tools/compare_sound_ticks.py` pairs nothing before the registry load) |
| g02 17032..17040 (20245) | 9 | none |
| g04 8546..8554 (51676) | 9 | vo / envx / xsfx: voice places (item 8) |
| g04 11096..11104 (54226) | 9 | b70 / c30 / tlr / vo / cur from the first row (item 8's track history); ser: the port keys a sound on and off in the prologue's exchange (item 8, "Two later takes") |
| g05 2444..2452 (57096) | 9 | the same as g04 11096 |
| g05 14982..14990 (69634) | 7 (the window's last two rows past the dump) | none |
| g11 3174..3182 (148774) | 9 | none |
| g13 5117..5125 (197035) | 9 | none |
| g75 1767..1884 (605540, the AREA21 movie) | 118 | none: lanes, cues, clip, ring, voices, serial and cursor equal on all 118 ticks |

Every window from g60 on has f30 equal (slot 1 rewritten since). After the 5.3 fix the run again to the g12 window (181,129 ticks on the recording) has f30 equal on all 601 ticks; only the first row's vo / envx 2 remain. The key-on
serial runs behind the original's by 8 at AREA11 (item 5), 20 at AREA00's
arrival, 109 at AREA15's, 162 at AREA14's, 196 from AREA21's arrival to the
credits; in g03 every step of it follows a same-exchange key-off the original
took (item 8).

## 4. Fixes (this lane)

Three differences the original's code settles, each found by this
comparison and each first visible in every area (the first level included):

1. **The distance listener is the player record's +0xB0** (`em_render_frame.c`
   `sfx_d810360`). D_00810360 is not a copy of the hip: the player record
   sits at 0x008102B0, so D_00810360 *is* its +0xB0. Every sound the player
   record places at its own +0xB0 (001FBD50(p, ...): the steps, the stage's
   own sounds) is therefore at distance 0 in 001FBF50: full volume and
   centred, the track's request 0x1000 / 0x1000. The port read the pose
   host's hip there, a separate storage that differs from the record's +0xB0
   inside 0015BCF0 (where the steps play: (75, 190, 80.8) against the hip
   (75, 200.9, 80.8) at AREA20's arrival), so every step was a few per cent
   quieter and off centre: g02 AREA11 4865 / 4870 against the original's
   4878 / 4878, AREA20's arrival requests 3859 / 4089 against 0x1000 / 0x1000.
   While the live stage runs the listener now reads the record's +0xB0; the
   hip (or the position) stays the reader outside it.
2. **00116DB8's SFX-track arm** (`em_sfx_bank.c` `bank_volume`, the
   byte-matched decomp C). Each area load's bank chain calls 001199F0(handle,
   0x64), which leaves a pending volume in D_002819C0; the next tick, the
   first track of that bank to run re-sends every voice it owns its volume
   words (command 1). The port's driver never consumed D_002819C0, so those
   commands were missing (AREA15's arrival at counter 182486, AREA20's at
   597785). The words are the voice's current ones: the chain's 0x64 is the
   banks' own volume, so the re-sent words equal the key-on's, as the
   original's do. The swap of the pair's volume with the track's +0x6C is not
   modelled (the port keeps no +0x6C; the bank-sound test excepts
   D_002819C0's volume bytes as before).
3. **001FBF50 runs as the original computes it** (`em_sfx_request_words`,
   bound to `em_player_misc_001FBF50` with the SDK's own sine, square root,
   VU0 leaves and 001B1380 by `em_render_frame.c` `sfx_gains_001FBF50`). The
   host-float approximation (`sinf`, `atan2f`, `cosf`) left request words one
   off (the delayed cues' 3499 / 2782 against 3498 / 2781). All positional
   requests (001FBD50's plays, the looped service 001FC3C0, the boxes', the
   aim-fire break cue's and the effects' 001FBF50 calls) take the exact path;
   the host approximation remains only where the SDK math tables are absent
   (unit fixtures), counted at shutdown.

## 5. Open

1. **The IOP driver's tick against the exchange: one timer, and the
   capture's drift** (lane PORT-SFX-PHASE, 2026-11-19; was "the IOP
   driver's tick phase on the SFX side"). The remaining voice differences
   of section 3 are one class: a voice's end (a sample's end, or a hard
   stop) reaches the EE's D_002817C0 one exchange apart, because the driver
   tick that sees it falls on the other side of an exchange.
   - **One timer.** SNDN2DRV.IRX has one driver thread, woken by the hard
     timer that command 0x1E arms (64 H-lines); each wake runs every command
     in the ring that the exchanges fill, the SFX driver's and the stream
     library's alike, then writes every voice's status (IOP_STREAM.md "What
     was read", +0x328), and one RPC 0x64 per field carries both kinds. The
     fork's capture agrees: one wake every 127.998 half-lines, no other.
     The port ran two grids: the stream backend's from its boot and the SFX
     side's own from the New Game's registry load. Now the SFX side ticks on
     the stream backend's grid (`em_sfx_field_at`, SFX_SEQUENCER.md "Where
     the driver runs"), by default in every profile: what the code does.
   - **The capture's timer.** `capture_sound_original.py --iop-ticks`
     records the EE cycle of every driver wake (+0x328), every RPC 0x64
     (+0x12C) and every vsync. Over all eleven windows: the RPC runs 7.7
     half-lines after the vsync (7.69..9.8); the wakes spread over about 14
     half-lines (late outliers around a fitted line); and the fork's tick is
     **127.998 half-lines**, not 128, in every window, so its phase against
     the field drifts 0.0088 half-lines a field, a whole period every
     ~14,500 fields (g80's rows 100..700 and 21000..21600: 56 half-lines
     apart, the drift's 184 mod 128). A state load keeps it (g41's end and
     g42's start agree within the spread). No one phase reproduces the
     windows, and the drift is the emulator's, not the code's (64 H-lines
     are 128 half-lines).
   - **Comparison aid.** `EM_IOP_TICK_ALIGN` (comparison only, off by
     default; STARTUP.md "Developer switches") moves the port's one grid, at
     recorded counters, so that the next tick comes where the capture's
     fitted tick came after its exchange; `tools/iop_tick_align.py` derives
     an entry every 150 counters from a window's `--iop-ticks` capture, and
     `watch_takes.py` / `guided_chain.py --iop-align` pass them. With it the
     port's tick sits on the capture's fitted line (g02: mean +0.08
     half-lines, the spread the wake's). The results table (section 3)
     records each window with it: AREA14 / 15's voice reset a tick apart
     goes (the window's first rows aside), and so does the lane phase in
     g12 and g46; AREA18's 0x7E6 and AREA17's 0x411 stay (item 8: not the
     phase).
2. **The music lanes' refill read phase** (lane bytes D_00282157 / 58).
   The same timer: with the capture's tick the lane differences leave g12
   and g46 (4 ticks each before) and halve in g40 (8 to 4); in g42 they stay
   at 8, and a sweep of the alignment on chain g18's g42 (every entry moved
   -48, -24, 0, +24, +48 half-lines; `IOP_TICK_ALIGN_SHIFT`) removes them at
   +24 and +48 while every SFX difference stays. So the stream side's
   refill reads follow the tick a little later than the fitted wake (the
   wakes' late spread, or the transfer completion model); g77 keeps 12.
   Not settled.
   **Classed 2026-12-07 (lane SOUND-7): the driver thread's run time before
   its NAX read, hardware timing.** A refill starts when the IOP stream's
   cursor passes half its buffer, and the cursor moves when the driver's scan
   (0x20C8) finds the SPU2 voice's NAX past half its SPU buffer, so each lane
   event inherits the tick in which one NAX half crossing was first seen.
   The fork's event log of g42 rows 200..600 (`--event-reads`, decomp
   `build/sndpics/orig/g42_area18_area14/spu_reads_r200_600`, kept) times
   every NAX read: the driver reads it 8 to 13 samples after its wake (median
   9: the thread first runs every command of its ring), and it keyed the
   stream voices 9.3 samples after theirs. The port keys and reads at the
   wake itself, so relative to the stream's key-on its read sits where the
   original's median read does, and only the original's read jitter (a few
   samples, by how many commands came first) is unmodelled. Of the window's
   22 half crossings of stream voice 0 (one every 14,336 samples), 19 land
   36 to 176 samples before the wake that sees them and three within one
   ADPCM block of it (8.2, 10.8 and 12.2 samples before: samples 56,146,
   156,496 and 256,848, one every ~100,350 samples, about 197 counters);
   only there can a read a few samples later or earlier see the crossing a
   tick apart. g42's two lane differences (419825 and 420022) are 197
   counters apart, and 420022 follows the crossing at 56,146 (counter
   ~420002) by the refill chain's 20 ticks: they are these boundary cases.
   Hardware timing (the IOP's execution time), not the code; not reproduced
   (PORT_PROFILES.md). The other windows' lane ticks (g40 4, g77 12) were not
   timed on the fork.
3. **D_00281F30's inactive records.** The ten delayed-cue records hold the
   gains of the last cue each slot played, long after (cue -1). Slot 1
   (sounds 0x19F..0x1A1) holds 3499 / 2782 where the original holds 3498 /
   2781 in every window from AREA15 on: written before g12 by an overlay's
   001FC580 through `em_area01_audio_services` (its own exact 001FBF50,
   whose listener is that host's view of D_00810360). Inactive, never
   played; the write is not traced (not in a compared window).
   **Fixed 2026-12-07 (lane SOUND-7): the drum's landing cue read the
   record before the drum stored its tick.** One-row captures of the
   original at the start of g04..g12 put the record's history in g10 (first
   write), g11 (3442 / 2316 at g12's start) and g12; a bisection then a
   capture of g12 rows 0..80 (decomp `build/sndpics/orig/g12_area19_area15/r0_80`,
   kept) put the last writes at counters 165656 and 165665: AREA19's drums
   (00156620) landing, each 001FC580(node, 0x1A0) through 001FBF50 (radius
   300, scale 4096). The port wrote the same slot with the same sound on the
   same counters but with gains 3319 / 3282 against the original's
   3317 / 3279 and 3499 / 2782 against 3498 / 2781. A fork watch table on
   001FC580 (decomp `build/sndpics/orig/g12_area19_area15/w1fc580b_r30_44`,
   kept: a0, the listener D_00810360, D_008105D0, D_0081027C and the two
   drums' +0xB0) against the port's inputs to 001FBF50 at the same calls:
   the listener, the camera word and D_0081027C equal to the bit; the drums'
   positions differ, the first by (-0.17, +2.34, -0.25) (838.49, 372.34,
   924.19 against 838.66, 370.0, 924.44), the second in height only (370.72
   against 370.0, the floor), as the drum stood a frame earlier. 00156620 stores the landed height
   before it calls 001FC580; the port's drum (`em_drum_original`) ticks on its
   own copy of the record and stores it after the tick, and the box host's
   001FBF50 read the record (the previous frame's height). The host now
   gives 001FBF50 the owner's working position (`em_area11_boxes.c`
   `h_sound_call`; the crate's too). The g12 window from the title again:
   D_00281F30 equal on all 601 ticks (it differed on all 601).
4. **The original's never-keyed voice records hold bank handle 0** (and the
   stream voices' records too), the port's 0xFFFF (`em_sfx_driver_init`).
   001195A8 (the bank free, em_ee_sound_lib.c) refuses a handle while a
   voice with state 1 holds it at +0x22, so only the stream voices (state 1)
   could matter, and only for handle 0. Measured (lane PORT-SFX-PHASE, a
   temporary print in the continuous run from the title to AREA16): every
   001195A8 call frees handle 3, 4, 5, 6 or 7 (375 calls), never 0. Harmless
   on that route; not proven for every route.
   **Fixed 2026-12-07 (lane SOUND-7).** The original captures show the boot
   state of the records: owner +0x06 = 0xFFFF, +0x4E = 0x78 and +0x22 / +0x24
   / +0x26 = 0, the stream voices 0..3 with state 1 and kind 3 (every row of
   all eleven windows), and the never-keyed records of g02 the same with state
   0; only a record 00118EC0 has reaped holds 0xFFFF there. `em_sfx_driver_init` now leaves the bank handle 0 (it wrote
   0xFFFF, 00118EC0's value), so a bank free of handle 0 is refused while the
   stream voices hold it, as in the original, and `compare_sound_ticks.py`
   now compares the stream voices' bank handle (it was left out).
5. **The voice numbers, serials and cursor differ from the title on**: the
   original's title keys sounds through the driver; the port's SFX side
   starts at the New Game's registry load. Normalised (section 2).
6. **00116DB8's swap** of the bank pair's volume with the track's +0x6C is
   not modelled; nothing compared reads them.
7. **The sound dump faulted the run in AREA16 (fixed, lane PORT-BUGS,
   2026-11-19).** Not the dump's code: `EM_SOUND_DUMP` names "DUMP", so
   `em_norender` refuses the no-render switch (em_norender.h) and the run
   draws the picture, which the chains' runs (EM_NO_RENDER=1) never do. With
   drawing on, the first AREA16 world frame (g60 row ~1584, script frame
   3338 of chain g16) walked the AREA16 water grid's chain (001DB480's
   001CAAC0 insertion) as plain page data and refused its A+D FRAME_1 (GIF
   fault at 006673BC, register 0x4C): 001D6B10 -> 001D6930 -> 001D6E60
   writes 001006D8's draw environment (FRAME_1 into a texture page: the
   ripple texture) and the chain REFs the frame's draw environment back, the
   shape of a slot-0xFFF pass. The chain is now kept as a pass
   (`em_rcl_page_pass`) and drawn in pass mode; the window dumps (179 ticks).
   Every player with the picture on would have hit it. Its comparison with
   the original window is not clean (b70 / c30 / voices / serial from the
   load's first exchange: a card-start chain's history, section 2), not
   followed here.
8. **0x7E6 and 0x411 are not the tick phase.** With the capture's tick
   (and the sweep of item 2: -48..+48 half-lines) AREA18's 0x7E6 is still
   reset one exchange late and the key-on at 420286 still finds no voice
   for two of its three; AREA17's 0x411 still lands on track 0. 0x7E6's
   voices play sample 1866 (10192 frames, non-looping, pitch 0x540) at full
   ENVX until the end: 159.13 driver ticks of output in the port's model,
   so its end lands 17 half-lines past the 159th tick and is seen at the
   160th; the original sees it a tick sooner, so its sample ends at least
   17 half-lines (26 output samples) earlier. Where a non-looping sample's
   end takes the voice off (the end block's flag against the decoded
   length, the decoder's read-ahead) is a model question for black-box
   measurement on the fork. Next step for these voices.
   Measured 2026-12-07 (lane SOUND, `SPU2_OUTPUT.md` "The non-loop end"):
   sample 1866 is 364 ADPCM blocks (10,192 samples, end flag 0x1) in the
   original's SPU2 memory too, and its ENVX reads 0 at the 159th driver wake
   after the key-on in both repetitions of g42's rows 0..130; an isolated
   title voice bounds the end the other way, and the fork's ENVX snapshots
   are lazily mixed, so no end rule is proven yet (a per-voice end event from
   the fork settles it).
   **Settled and fixed 2026-12-07 (lane SOUND-3):** the fork's per-voice end
   events (pcsx2-agent 0.12) put 0x7E6's end at the source index reaching
   10,192 - 16, at both pitches, every repetition (`SPU2_OUTPUT.md` "The
   non-loop end"); `em_sfx_bank.c` ends a non-looping voice there. Chain g18 to
   g42 0..600 against the original (`compare_sound_ticks.py`, the same card
   start for both builds): the late reset at 419783 is gone (vo 59 -> 47
   differing ticks, envx 57 -> 45, both now first at 420286); **the key-on at
   420286 is still two voices short** (ser 47): not the end rule, open. AREA17's
   0x411 was not re-measured.
   **The 420286 key-on found and fixed 2026-12-07 (lane SOUND-6):** the request
   is AREA18's 0x15C (a two-note sound, notes 78 and 68), a global id that no
   recording before g42 had requested, so no scene list, census or range list
   named it and the registry did not hold it; `em_sfx.c` dropped an id missing
   from the registry without a word. The registry exporter
   (`export_sfx_registry.py`, mirrored in `src/assetbuild/ab_sfx.c`) now adds
   every id of 001FB9F0's two global ranges (0..0x3E7, 0x5DC..0x7CF) whose
   record names group 1, once, area-independent, after every other entry (201
   more ids: 184 audible, 17 absent; 34,500 entries; the earlier entries keep
   their samples and indices), and `em_sfx.c` reports an id the registry lacks.
   Chain g18 (`--steer g41`, `--iop-align`), g42 0..600 against the original,
   before -> after: ser 47 -> 0, tlr 38 -> 0, vo 47 -> 1, envx 45 -> 1 differing
   ticks, cur 84 -> 37. Left: one tick at 420323 (the port's voice 29, note 59,
   held a tick longer), the cursor from 419864 (the card start's history), lane
   8, f30 and the 0x40 stream reads (xsfx / xstr: the music position the card's
   LOAD GAME leaves; the same in the baseline build).
   **AREA17's 0x411 explained 2026-12-07 (lane SOUND-6): sub-sample timing,
   not the code.** At 438395 the original's exchange keys four voices on and
   off in one exchange (notes 40 / 37 / 43 / 38; the same-exchange key-off of
   `SFX_SEQUENCER.md`). The fork's event log of g46 rows 230..600 (decomp
   `build/sndpics/orig/g46_area17_ramp/spu_reads_r230_600`, kept) shows how
   the SPU2 takes such a pair: the IOP writes the key-on and, 104 IOP cycles
   later, the key-off (a sample is 768 cycles), and each acts at the sample it
   lands in. Of the window's six same-exchange pairs, four land in one sample
   and the key-off is lost (149869, 150650, 151432, 152212: the voice attacks
   to 0x7FFF); two straddle a sample boundary and the voices release one
   sample after the key-on (64161 and 144989, four voices each: ENVX 14336,
   then 14312 / 14304). The 438395 pair straddled, so the original's four
   voices released and were reaped by 438399, freeing track 0 for 0x411; the
   port always drops such a key-off (the flame's rule), keeps the four voices
   at 0x7FFF, and 0x411 takes track 1 (b70 / c30 180 differing ticks, vo /
   envx 186, tlr 185, cur 184, as before). Which way a pair goes depends on
   where the IOP's write falls inside a 768-cycle sample: hardware timing,
   which the port does not reproduce (PORT_PROFILES.md). The port's rule is
   the outcome of the common case (the key-off lands in the key-on's sample
   unless the key-on is within 104 cycles of the sample's end: about 1 in 7.4
   on a uniform phase). Not changed; a deterministic choice for these pairs is
   a decision for the user (`LAUNCHER_OPTIONS.md`).
   **How often, measured (lane SOUND-7, 2026-12-07).** A capture of the whole of
   AREA01's take g03 (rows 0..22512, decomp `build/sndpics/orig/g03_area01/r0_22512`)
   against the port's continuous run holds 98 voices keyed on and off in one
   exchange: the original released 8 (the voice gone within six ticks) and
   kept 90, about the 1 in 7.4 above. The port's key-on serial falls behind the
   original's at exactly nine ticks of the take, each 20 or 50 ticks after one of
   the 8 (the flame's loop service sees its track free and keys the sound afresh:
   0x412 at 27991, released, re-keyed at 28011); in the port the first key-on
   keeps playing. So in g03 this class accounts for the whole growth of the
   continuous run's serial gap (11 to 20; the gap is 8 at AREA11 row 100, item 5's
   title sounds, then 109 at AREA15's arrival and 162 at AREA14's booster, not
   traced take by take), and with it for the windows' cursor differences: the
   voices sit in other places, so the allocator's scan crosses other busy
   voices (the comparison maps voices by serial). The decision stands.
   *Two later takes (lane SOUND-8, 2026-12-07).* Whole-window captures of g04 rows 8546..11104
   (AREA00) and g05 rows 2444..14990 (AREA02) (decomp `build/sndpics/orig/g04_area00/r8546_11104`,
   `g05_area02/r2444_14990`, kept), against port dumps of the same rows from the title. In g04 the gap
   grows 24 -> 29 in four steps (53575 +2, 53632, 53930, 53982), and each follows a same-exchange
   key-off the original took (53495, 53612, 53910, 53962): 20 ticks later for three, 80 for the
   pair, the looped sound keying again after its released voice. In g05 the gap's one step up
   (64157) follows the took case at 64137 by 20 ticks; the other eight took cases there, and the
   sixth in g04 (53985, two voices), are sounds that key nothing afterwards. No other case found.
   One step goes the other way: at two movie starts
   (g04 11098, g05 2446) the port keys a sound (two voices, one voice) on and off in the prologue's
   exchange where the original re-sends key-offs of voices still held (the gap shrinks by 2 and 1);
   the build before lane SOUND-8 does the same, so it is the tracks' history from these cases.
9. **Not compared:** the mixed PCM and everything below the IOP command
   boundary (SPU2_OUTPUT.md).
10. **~~001F9BF0 at a movie's end is not run~~ (found 2026-12-07 by lane SOUND-7; fixed by lane
   SOUND-8, 2026-12-07).** The original's movie player 00203350 opens with 001FBC50 and 001F9B20
   and ends, after its two closing vblank waits, with 001F9BF0 and D_00821058 = 0. 001F9B20 stops
   the streams (001FABB0), frees every voice 00119890 reports in state 4 (0011A470), sends 0x3F for
   each set bit of each lane's voice mask (0011A5C8) and 0x3D (0011A4D0). 001F9BF0 does the same
   frees, then 00119978(core, 0x3FFF, 0x3FFF) (0x28, both masters) and 00119810(core, 4) (0x15,
   effect mode 4) for both cores, then 001F9820 again (the lanes' initial state: D_00282154..56
   and D_00275B2C cleared, four stream voices taken afresh). The port's movie path had neither:
   `begin_movie` ran `em_sfx_stop_all` and the movie's end nothing.
   - *The fix.* `em_stream_lanes_001F9B20` / `_001F9BF0` (em_stream_lanes_original.c, from the
     decomp's C) reach the voice records through two new workers (the SFX driver's records after
     the New Game's registry load, the raw D_0027CCC0 view before it); `em_stream_live_001F9B20` /
     `_001F9BF0` run them where 00203350 does (`em_frontend.c` begin_movie and movie_pump), the
     only movie path. The IOP side runs 0x28 (MVOLL / MVOLR) and 0x15 (the libsd effect attribute,
     depths 0, then the core attribute; IOP_STREAM.md), and the SPU2 stage applies the master
     change (SPU2_OUTPUT.md).
   - *Evidence.* `make test-movie-sound-reference` (tools/test_movie_sound_reference.py): the
     original instructions of 001F9BF0, 001F9B20 and their leaves against the native module over
     104 cases on 4 RAM images (every command, the lanes and the records' +0x00 / +0x1A), plus 95
     checks on the g75 movie end captured with fork watch tables on both functions (decomp
     `build/sndpics/orig/g75_area20_area21/spu_ev_r1878_1884`): the native commands equal the
     original's next exchange, and the lanes, D_002820F4, D_00282154..56, D_00275B2C and the
     records equal the next loop top. In the continuous run (section 3, "The movie ends") every
     movie end's exchange equals the original's command for command.
   - *Left.* ~~The movie wrapper's own commands while the movie plays (0x46..0x4E and a 0x28 with
     zero masters, the tail's mute) are not sent~~ (sent since lane SOUND-9, item 12). ~~After a
     movie the port takes one field more than the original before the main loop's next top~~
     (fixed by lane SOUND-9, item 11).
11. **~~One field more after each movie~~ (found 2026-12-07, lane SOUND-8; fixed by lane SOUND-9,
   2026-12-07).** In the original the movie's last vblank arrives inside 00203350 (its second
   closing 001009C8 wait), the sound thread's exchange runs, 001F9BF0 runs, and the main loop goes
   on to its next top in the same field: step P finds that vblank already pending. The next
   exchange (carrying 001F9BF0's commands) comes after that top. The port's step delivers one
   vblank at its top and runs the sound field's exchange there, standing for the previous
   iteration's P vblank (the exchange carries what steps B..K queued). Inside the movie each
   vblank's exchange runs before the work after the wait it ends, so a movie step's exchange is
   its own vblank's: the port ran one exchange too few at the movie's start and one too many at
   the step after its end, and 001F9BF0's commands left one row early (row 20246 instead of 20247
   at g02's movie end).
   - *The fix* (`em_frame.c`, from the decomp's C of 00203350 and 001AAE40). The arming step runs
     one more exchange right after the movie's prologue (001FBC50 / 001F9B20): the first 001009C8
     wait's, which carries the iteration's commands and the prologue's. The step after the movie
     runs no exchange at its top (the original's P found the last vblank pending, its exchange
     already made); it only samples the EE sound state for the dump (`EmFrameSoundService.top`,
     `em_stream_live_top_sample`). Every step keeps its vblank and its field toggle (the field rule
     of GS_EXACT.md 10.4 is unchanged); only which step owns each exchange moved, so the rows
     around a movie hold the same number of exchanges.
   - *Evidence.* `make test-movie-exchange-order` (`tools/test_movie_exchange_order.py`): on the
     eight movie-end captures (decomp `build/sndpics/orig`: g01 262..270, g02 17032..17040, g04
     8546..8554 and 11096..11104, g05 2444..2452 and 14982..14990, g11 3174..3182, g13 5117..5125)
     the original's exchanges between loop tops equal its vsyncs, the prologue is the movie
     iteration's first exchange, 00206210's 0x46 its third, the last movie exchange is empty, the
     epilogue is the first exchange after the next top, and step W runs in the field of that top;
     then em_frame.c, built with stubs, plays movies of 2, 3, 4, 7 and 27 vblanks and must put
     each command group in the same exchange (the build before the fix fails: "pump call 0 queued,
     sent with exchange 1, want 2"). In the guided run's dump (`watch_takes.py --snd-dump
     g01:262-270,g02:17032-17040`, `build/sndpics/watch_g01_title_newgame`, kept with the
     earlier dumps `sound8_*` and `sound9a_*`) the epilogue lands in rows 1579 and 20247, as in
     the original, and `compare_sound_ticks.py` finds every key of g02's nine rows equal, the
     movie row included (its exchanges with commands, head and tail: the prologue, 00206210's
     set-up, 00206520's key-on, the tail mute and the stop). Before the fix row 20246 held the
     epilogue (clip 25 against 0, the four stream voices taken) and the movie row lacked the
     wrapper's commands.
   - *The tools.* None of the comparison tools compensated for the extra field: `watch_takes.py`
     pairs by the engine counter and skips the movie rows in take.rec, and `guided_chain.py`,
     `mid_route_beats.py`, `find_compare.py`, the drive replays and `record_beat_rands.py` have no
     movie or vblank alignment. The whole guided chain from the title gives the same result as
     before (FINISH_LINE.md section 70).
12. **The movie wrapper's own sound commands (lane SOUND-9, 2026-12-07; sent).** Besides 001F9B20
   and 001F9BF0, the movie player sends the IOP driver's PCM-input commands. From the decomp's C:
   002034C0's set-up 00206210 (after the two opening waits) sends 0x46, 0x48 for core 0
   (0x10400, the IOP buffer D_00275B4C, 0x6000) and core 1 (0x1010400, the buffer + 0x200,
   0x6000), and 0x4E(8), and fills the sound object D_002DF800; 00206520 (at the gate) sends 0x4D
   (0, 0) and (1, 0), 0x4A(1, 0x7FFF, 0) and (2, 0, 0x7FFF) (both 0x3000 / 0x3000 when the
   output-mode byte D_0081011C is set) and 0x4B(3); 002036E0's feed loop ends with two
   00119978(core, 0, 0) (0x28: both masters 0, the tail's mute); 00206320 (the end) sends 0x4A(1,
   0, 0), 0x4A(2, 0, 0), 0x4C(3), 0x49(0), 0x49(1), 0x47 and clears the object. The packers
   0011A758..0011A918 check their arguments as the SDK's C does (0x48: the block's word 0, signed,
   below 0x10 and words 2 and 3 at most 0x1FFFFF, then word 0 << 24 | word 1; 0x49 / 0x4D: the
   channel, signed, below 0x10, 0x4D's second argument at most 0x1FFFFF; 0x4B / 0x4C: the value,
   the whole 64-bit register, at most 0xFFFF; 0x46, 0x47, 0x4A and 0x4E unchecked).
   - *The port.* `em_stream_lanes_00206210` / `_00206520` / `_00206320` /
     `_002036E0_tail_mute` and the packers (`em_stream_lanes_original.c`), run by
     `em_stream_live_*` from `em_frontend.c` movie_pump where the original runs them: the set-up
     once the field model leaves its second opening wait, the key-on at the gate, the tail mute
     when the feed loop ends, the stop when the play loop ends (before 001F9BF0). ~~The IOP side's
     PCM input path is not translated~~ (translated by lane SOUND-10, item 14: the commands now
     drive core 1's sound data input; the tail mute's 0x28 sets both masters to 0 in the SPU2
     stage, SPU2_OUTPUT.md).
   - *Evidence.* `make test-movie-sound-reference`: the original instructions of the four
     functions and the nine packers (every instruction run but one word of compiler padding in
     00206520) against the native module in 816 cases over three RAM images (captured and random
     sound objects, both output modes, IOP buffers 0, -1, -0x200, 0xADC00, 0x1FFE00, 0x7FFFFE00,
     packer arguments on both sides of each bound): every command, return value and the object's
     0x58 bytes equal. On the eight movie-end captures the native set-up equals the original's
     third movie exchange, the key-on its first exchange with 0x4B, the tail mute the 0x28 pair
     before the stop and the stop the exchange with 0x47, command for command (136 commands).
   - *Left.* The key-on's exchange: in the original it comes after the opening's disc and IOP time
     (item 13), in the port at the gate's host-speed field. ~~The mono setting's 0x3000 volumes act
     only in the untranslated IOP path~~ (they act since lane SOUND-10, item 14).
13. **The movies' length (lane SOUND-9, 2026-12-07; the code's part reproduced, the rest is disc
   and IOP time).** The guided run's movies take 11 to 23 fields more in the original than in the
   port. What 00203350 counts itself (two opening waits, the gate on a field-0 vblank, the
   field-0 / field-1 sends of each picture, the end stall, the two closing waits) the port
   reproduces (GS_EXACT.md 10.4, `make test-movie-field`). The rest is waiting on the disc and the
   IOP, which the Original profile answers at host speed (CLAUDE.md "The original code is the
   oracle"): the stream's open and its search (00113C68's loop in 002034C0), the ring's first
   fill before the gate (00113C38 in 00203350, 00203990), and in E007 and E010 one more field in
   the teardown's stream stop (00203C90's loop on 00113CD0). At g02 (E001) the original counts
   4,751 exchanges from the prologue's to the epilogue's, the port 4,741 since item 11 (4,740
   before); the fork's E001 iteration is 12 vblanks longer than the port's, all before the gate
   (gate to end 4,735 on both). Not reproduced by default; the disc-drive switch
   (`EM_PS2_DISC_DRIVE_TIMING`) does not time the movie's stream reads yet. Next step, if the
   switch should cover movies: record each movie's stream-read and stop timing with the drive
   replay recorder and serve them to the field model's opening and teardown.
14. **The PCM input path (lane SOUND-10, 2026-12-08; translated).** The IOP driver's handlers for
   0x46..0x4F, its channel-1 callback 0x580 and the record mixer 0x3030 are translated in
   `em_iop_stream.c`. Core 1's Auto DMA is modelled on the input area's 256-sample halves (Sony,
   SPU2 Overview 2.2.1). The movie player's EE feed is translated too: 00206470, 00206500, 002065D0
   and its SIF DMA, the ring D_006FE540, and the IOP buffer D_00275B4C. The host stand-in
   `em_movie_sound` is removed. The details are in IOP_STREAM.md "The PCM input path".
   - *What it fixes.*
     - The movies' volume is the driver's record volume: stereo 0x7FFF per side, and with
       D_0081011C set, mono 0x3000 of both blocks to both sides.
     - The PCM's first 6,144 frames are silent. 002065D0's first pass after the key-on reads a
       stale offset of 0 and overwrites them.
     - Core 1's BVOL and ADMA follow 0x46 / 0x47: BVOL 0 and ADMA off at a movie's end.
   - *Evidence.*
     - `make test-iop-pcm-input`: the fork's boot capture, scripted tick for tick. Core 1's input
       equals the original's on 8,848,864 of 8,848,866 samples, the other 2 inside the stop's tick.
       All 8 kept movie ends stop with ADMA off and BVOL 0.
     - `make test-iop-stream`: the handlers against the driver's instructions, mono volumes
       included.
     - `make test-movie-sound-reference`: 318 feed cases against the EE's instructions.
     - `tools/test_replay_movie_audio.py`: the replayed New Game movie's WAV holds the PCM from
       frame 6,144 on, bit for bit as the stage plays it.
   - *Left.*
     - Mono has no capture of its own.
     - The status reply's age at the movie ends is not modelled: the original's loop top reads a
       reply one exchange old (IOP_STREAM.md).
     - The movies' stream read and stop timing under the drive switch (item 13's next step) was
       not taken up.
