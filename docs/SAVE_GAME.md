# Saving and loading a game on the memory card, and EM_START_AT

Side lane "save" (2026-10-20). The user's decision of 2026-10-19 ("Like LOAD
GAME"): an instant area start for testing, `EM_START_AT=<area>`, that loads a
start-point save through the original's own load-game code, and with it real
memory-card saving and loading for players. This document records what the
original's save code does, as its instructions show it and as the
original-instruction oracle runs it. Addresses are the original's; no
instruction of the original is reproduced here.

## 1. Status

| Part | Original | Port | Checked by |
|---|---|---|---|
| The save terminal's Yes | 0020CDC0 phase 6: 00225AC0(1) until it reports, then 0020E080, 001AFEB0, the cue 0xD (section 6.5) | live (em_status_page, em_status_runtime, the interaction host) | test-status-page-reference, test-options-card-live, tools/watch_takes.py |
| The ending's clear save | 001AD740 state 4's 00225A00 and state 5's 00225AC0(1) until it reports (after the credits and the NG+ rebuild) | live (em_scene_bindings w_00225A00 / w_00225AC0, the options binding as the terminal's) | chain g21 (card g80) with `EM_START_AT_CARD_SWAP`: 7 of 8 files equal to the take's card_end.ps2, EX_DATA.00 but for D_00810750 (a comparison aid's offset; docs/AREA21_PORT.md "Ending 2") |
| The save writer | 00228A90 and its steps 00228530, 002285A0, 002288A0, 00229640, 00229680, 002284F0, 001AF220 | translated (em_save_original), live through the save mode since 2026-11-01 | test-save-reference, test-options-card-live, the original's own save (section 6.2) |
| The card file commands | 001FE6B0 (one file), 001FE9E0 Open, 001FEB90 Write, 001FEA70 Close, 001FEDD0 Mkdir, 001FEC20 GetDir | translated (em_save_original), live through the save mode | test-save-reference, test-options-card-live |
| The card screen past the slot choice | 00227300 and the routines below it (002280F0, 00228320, 002293B0, 00229170, 00227980, 00227010, 00227160, 00226E90, 00227C60, 00227DE0, 00228070, 001FED40, 00227270, 00226B90, 002267A0, 00226D50; section 6) | translated (em_card_original); wired into the options binding (section 6.1): live in load mode through LOAD GAME's read into the progress block (one storage since save2 round 2), the done message and the fade, to the result 2, and in save mode (section 6.5) | test-card-screen-reference, test-options-card-live |
| The load side | 002283B0 (the load enumeration), 00228EB0 (the five slots read), 00228B60 (LOAD GAME's read), 00228C90, 00228C50, 001FE7C0 / 001FEB00 (read) | translated (em_save_original), live through the card screen (section 6.1) | test-load-reference, test-options-card-live |
| The progress block as one storage | D_00810700..D_00810D3F, which 00228B60 reads into and a save's Write reads (section 6.1) | every byte one storage (em_scene_state.h; save2 round 2); 001AF2C0's effect on all 0x640 bytes | test-continue-reset-reference, test-options-card-live |
| LOAD GAME after the read: the title | 001AC070 state 5's r == 2 (001AF150, D_00275BE0 = 1), state 4's 001AB790(001ACEC0); 001ACEC0 state 0 / 2, 001ADF50 on the block's area, 0x1AE040 state 0's 001B07C0(0) from the load pose, 001B0460's clear (section 6.3) | wired (save2 round 3): the title's LOAD GAME after a death enters the slot's area | the side run dmg_load_game (`make test-level-smoke-damage`) |
| LOAD GAME on the boot's title | the same 001AC070 states 2 / 5 / 4 and 00225AC0(0) before any game (section 6.4) | wired (save2 round 5): the card screen on the boot title's own binding (the GS memory cleared, module 0x2A's upload applied), then the loaded game's handoff em_game_install_loaded_001AC070 into the slot's area | `make test-title-load-game` |
| LOAD GAME after the read: the options | 0022A650's r == 2 (001AEBA0, 001AF150, 001D2610, D_00275BE0 = 1, the game task to 3 / 5) | bound (2026-10-28): 001D2610 is the render context's em_rcl_001D2610 (w_001D2610); the game task then runs the area read of the title's load (section 6.3). Run end to end since lane FIN-A (2026-11-20, the finder `EM_START_AT_MENU=load`, section 6.6): no fault in 16 areas; no original capture of it yet (FINISH_LINE.md K9) | test-scene-frame-reference (the r == 2 arm), test-render-context-live-reference (em_rcl_001D2610) |
| The boot's card check | 0022A460 and its tree (00229770, 00229C00, 00229A70, 00229A00, 00229960, the no-card screen 00229C90, the cards-full screen 0022A020), from 001AB9D0 state 3 | translated (em_card_0022A460 and the seven below it), live: em_frontend calls it once a frame on the boot title's card binding over the record D_00810040 and the host cards until it returns 1, and presents a screen's draw stream on its frame (section 6.9). The host cards always answer a formatted PS2 card, so the no-card screen needs both cards out (test input only); the cards-full screen comes up with no saved game and under about 88 KiB free on the host volume | `make test-card-screen-reference` (the boot group: 400 cases, every branch outcome); `make test-card-check-screens` (both screens live); fork captures decomp `build/fork_refs/boot_card/` (section 6.9) |
| The host card | em_memcard (since save2 round 6 also read-only, for EM_START_AT): GetInfo (the type, the format word 1 and the free count), Sync, and the file commands Open 00114360, Mkdir 00114448, Close 00114480, Write 00114708, Read 00114630, GetDir 00114AC0 (section 5) | answered at host speed on data/memcard/slotN; the options binding routes all nine, Format 00114D18 among them, through em_memcard_call | test-memcard-host, test-options-card-live |
| The fresh card | a card the fork's sessions create unformatted, on which the game's Format fails (section 6.2) | EM_TEST_CARD_FRESH, test input only: the takes played on those cards replay through the same screens | tools/watch_takes.py, test-memcard-host, test-options-card-live |
| A save against the original's | the save a take's pad wrote on a formatted card in the fork (section 6.2) | all eight files byte-identical | tools/compare_card_image.py |
| Start-point saves | the save terminal's pose step (00159B90's two copies 00102948) and the save writer 00228A90 over each area's arrival state, read back by 002283B0 and 00228B60 (section 7) | built by `tools/build_start_saves.py` into the ignored build/start_saves/ (round 6; the load pose since save2 round 4) | test-start-saves, dmg_load_game |
| `EM_START_AT` | the boot title's LOAD GAME (001AC070, section 6.4) on a start-point save | built (save2 round 6; docs/STARTUP.md "Developer switches"): the start-point card read-only, the title load test's presses, the boot unpaced to control; area01 reaches control in AREA01; area00 and area01-revisit are placed at their load poses, then stop (section 8) | `make test-start-at`, test-memcard-host (the read-only card) |

Next steps: section 8.

## 2. The save on the card

What a save writes, read back from the original's own writes in
`test-save-reference` (the whole-save cases check every claim of this
section against the files the original handed to Write):

- One directory per card, `BASCUS-97112-DS00-00` (the name at D_002738E0).
  Every file below is inside it, opened with mode 0x203.
- `BASCUS-97112-DS00-00` (D_00273910): 0x48 bytes from D_00821980: the
  title string at D_002738F8 copied to the start (00123168) and the word
  2.0f at +0x20; the other bytes as that .bss buffer holds them (zero in
  both recordings).
- `EX.ico` (D_002739B0): the icon, `c + c[0] + c[0x10]` for `c[0x18]` bytes
  of the icon container c = *D_0028A4A0 (resident in both recordings; 71,088
  bytes there).
- `icon.sys` (D_00273940): the 0x3C4 bytes of the .data image D_00266B30.
- `EX_DATA.00` .. `EX_DATA.04` (the names D_00267060 + 0x40 n): five save
  slots of 0x640 bytes, each a copy of the progress block D_00810700.

A new directory is written in that order (GetDir, Mkdir, the header file,
EX.ico, icon.sys, the five slots). Over an existing directory only the
chosen slot's file is written (002288A0).

The layout is confirmed by the original itself: the save test1's pad wrote on
a formatted card in the fork holds exactly these eight files, and the port's
save of the same route equals them byte for byte (section 6.2).

### 2.1 A slot

The chosen slot is the live progress block D_00810700 with byte +0xF = 1
and a check byte at +0x63F: 002284F0 stores 0x100 minus the 8-bit sum of
bytes 0..0x63E, the sum taken before its own store of +0xF. It runs on
every frame of the slot's Open / Write / Close, so the block written has
been summed with +0xF already 1: all 0x640 bytes of a written slot sum to
zero (mod 256). The live block keeps those two bytes.

The other four slots of a new directory are the block New Game makes:
001AF220 keeps the live block at the scratchpad 0x70000640, runs New
Game's progress reset 001AF2C0 on D_00810700, copies the result to the
scratchpad 0x70000000, and copies the kept block back; 002285A0 hands the
copy at 0x70000000 (through D_008219D0) to Write. Those slots have +0xF = 0
(no check byte is computed; their bytes sum to 121 in both recordings) and the area
bytes +0..+2 all zero in both recordings. 00229680 writes the same block
to the chosen slot alone (through D_00822690).

001AF220 also stores D_00810700 = 0xB, D_00810701 = D_00810702 = 0 and
D_00810730[0xB] = 0 between its second and third copies; the third copy
(the kept block back over D_00810700) overwrites all four, so neither the
live block nor the scratchpad copy keeps them. The decomp's NEARMISS
comment on func_001AF220 reads the last copy in the other direction.

A save overwrites the scratchpad 0x70000000..0x70000C7F (the two copies).

### 2.2 The card screen's record

The writer runs on the card screen's record D_00810040 (docs/OPTIONS.md):

| Offset | Use |
|---|---|
| +3 | the writer's state: 0 look for the directory, 1 a new directory, 2 the slot over an existing one, 3 done |
| +4 | the step inside 002285A0 (0..4) or 002288A0 (0..1) |
| +5 | cleared when the writer finishes |
| +0xA | the chosen slot (0..4) |
| +0x48, +0x4C | the card port (0 or 1) and the card slot (0) |
| +0x50, +0x54 | the Sync command and result cells |
| +0x64 | 001FE6B0's file phase (0 open, 1 write, 2 close, -1 after) |
| +0x68 | 002285A0's slot iterator |
| +0x6C + n | slot n's presence byte (1 once written) |
| +0x74 + 12 n | slot n's header: the block's bytes 0..5, +6 its byte 0xA (002288A0 only), +8 its word 0x50 |

The load side (section 4) uses +2 (the load enumeration's state), +5 (the
slot enumeration's state; the writer's +5 is the same byte), +6 (the slot
cursor), +0x58 (GetInfo's type word), +0x64 (001FE7C0's file phase), +0x68
(the count of saved slots found) and the same +0x6C / +0x74 tables.

## 3. The translations and their oracle

`src/game/em_save_original.c` translates 00228A90, 00228530, 002285A0,
002288A0, 00229640, 00229680, 002284F0, 001AF220, 001FE6B0, 001FE9E0,
001FEB90, 001FEA70, 001FEDD0 and 001FEC20 (the decomp's C where it is
byte-matched; the instructions for the NEARMISS 002285A0, 002288A0,
001AF220 and 001FE9E0). The Sync poll 001FE9A0 runs as its options
translation, em_options_001FE9A0. Every other original is a callee by its
address on the AREA01 UI lane's memory model (em_area01_ui.h): the libmc
SDK 00114360 / 00114448 / 00114480 / 00114708 / 00114AC0, block_copy
00121870, 00121A28, 00123168 and 001AF2C0.

The five command routines share one shape on the card helpers' phase
D_00275C5C: at phase 0 they set their phase (Open 2, Close 3, Write 6,
Mkdir 0xB, GetDir 0xD) and issue the SDK call (a nonzero v0 sets the error
flag D_00275C58); at their phase they take the result 001FE9A0 kept in
D_00275C64 (Open, Write and GetDir accept a nonnegative result and return
it, Close and Mkdir accept 0), or set the error flag; any other phase sets
the error flag. They return -1 until a result is accepted. 001FE6B0 runs
one file over three of them, one command per frame, and reports 1 only when
Write's count equals the size it was given.

`make test-save-reference` (`tools/test_save_reference.py`) executes the
original routines over two recordings' RAM (the fork's
`c10/options/opt_07_load_cancel` and `s87/route_a01/a01_s4_east_room`, the
room of AREA01's save terminal) with every callee outside the lane run as
original code too, and compares RAM, the scratchpad and the arguments at
every callee entry and at the end. The SDK calls are the scripted boundary:
a small card model answers them identically on both sides (the IOP's card
server is not EE code, so its answers are inputs here, not claims). Cases:
every command routine and 001FE6B0 on every phase and result; 002284F0
over filled blocks and 001AF220 on both recordings; every writer step and
state; 110 whole saves frame by frame from 00228A90's first call (a new
directory and an existing one, every slot, both ports, busy Syncs, a
failing result or a refused command at each of the 26 commands of a new
directory, short writes) and 00229680's slot write. 120 of the 124 branch
outcomes are taken; the four others are unreachable (001FE6B0 returns only
-1, 0 or 1, and 0 only with the error flag clear) and listed in the test.
Run 2026-10-20: quick mode PASS (under 1 s), EM_TEST_FULL=1 PASS (718
cases, 18,106 callee entries equal). Mutants checked: the Open mode, the
check byte's range, the iterator bound, each header store: all fail the
quick run.

## 4. The load side

What the original's load code does, as test-load-reference runs it (the
translations are in em_save_original, prefix em_save_; they
follow the decomp's byte-matched C, and the instructions for 00228C90,
NEARMISS there as a register permutation):

- **The load enumeration 002283B0** (the card screen's, on the record's +2,
  gated by the Sync poll 001FE9A0): GetDir of the game's directory by its
  plain name (D_002738E0, at most one entry). None: the five presence bytes
  +0x6C.. cleared and 1 (a card without a save). One: +2 = 1, then 00228EB0
  every frame until it reports: 3 (a bad card) and 2 (an error) are
  returned, 1 sets +2 = 2, and +2 = 2 returns 1. Every other frame returns
  2 when the card helpers' error flag D_00275C58 is set, else 0.
- **The slot enumeration 00228EB0** (on +5): state 0 clears the presence
  bytes, GetDir's 0x480-byte table D_00821500, the cursor +6, the count
  +0x68 and the file phase +0x64. State 1 lists the directory
  (`BASCUS-97112-DS00-00/*`, D_00273980, at most 0x12 entries) and runs the
  name check 00228C90 over the entries returned: all eight files must be
  there (the header file, EX.ico, icon.sys, EX_DATA.00 .. 04; strcmp 00123020
  against the name at +0x20 of each 0x40-byte entry; their order and any
  other entry do not matter), else 3. State 2 reads each slot file in turn
  (001FE7C0: Open mode 1, 0x640 bytes into the staging block D_00822050): a
  failed command or a short read gives 001FE8D0 (the card helpers reset)
  and 3; a slot whose +0xF is 1 must have all 0x640 bytes summing to zero
  (00228C50), else 3, and is then present (+0x6C + n = 1; its record +0x74 +
  12 n = bytes 0..5 and 0xA, its word 0x50 at +8; the count +0x68 + 1); a
  slot whose +0xF is not 1 (the New Game block the writer puts in the other
  four slots) is read, accepted and not present. State 3 asks GetInfo
  (001FECB0, +0x58 the type pointer): result 0 clears the record's bytes
  +5..+7 (00225CF0) and reports 1; any other result sets the error flag and
  reports 2.
- **LOAD GAME's read 00228B60** (gated by the Sync poll): the chosen slot's
  path `BASCUS-97112-DS00-00/EX_DATA.%02d` (sprintf 00122D10 with the format
  D_00273960 and the slot +0xA) into D_00822010, then 001FE7C0 reads that
  file's 0x640 bytes straight into the live progress block D_00810700. 1
  when done, 2 on the error flag or a failed or short read, else 0. It does
  not test the check byte: the enumeration's test is the only one. (The
  decomp's comment on sub_s_EX_DATA_02d calls the sprintf a blit into a work
  buffer and the read an upload; the instructions show a path and a file
  read.)
- **The file reader 001FE7C0** is 001FE6B0's twin on the read side's
  descriptor D_00275844 and count D_00275C6C: Open (mode 1), Read (001FEB00,
  phase 5 of the helpers' D_00275C5C, over the SDK's 00114630), Close, one
  command per frame; 1 only when Read's count equals the size.

What the card screen does with the block read (the restore of the rest of
the game's state and the area entry) is in 00227300 and below, not yet
translated (section 6).

`make test-load-reference` (`tools/test_load_reference.py`) runs the
original routines over the opt_07 and a01_s4 recordings' RAM against the
translations as test-save-reference does (every callee outside the lane,
00121A28, strcmp 00123020 and sprintf 00122D10, as original code; RAM, the
scratchpad and the arguments equal at every callee entry and at the end).
The SDK is that test's scripted card model, extended with Read, GetInfo and
GetDir's table; its answers are inputs, not claims about the server. Cases:
the Read command and the reader on every phase and result; 00228C50 and
00228C90 over constructed blocks and tables (each of the eight names missing
in turn, short counts, a negative count, near-miss names); every
enumeration state; 82 whole enumerations frame by frame (no directory, saved
and New Game slots mixed, both ports, busy Syncs, a failing result or a
refused command at each of the 18 commands, a short read, a changed slot
byte, each file missing, a failing GetInfo), each result and slot record
checked against what the files imply; 34 LOAD GAME reads (every slot, both
ports, the failures), D_00810700 checked equal to the slot file. 156 of the
160 branch outcomes are taken; the four others are unreachable and listed in
the test (001FE7C0 returns only -1, 0 or 1; 00228EB0 only 0..3; 00225CF0 is
only called with 5..7). Run 2026-10-20: quick PASS (76 cases, about 1 s),
EM_TEST_FULL=1 PASS (554 cases, 11,922 callee entries equal, about 6 s).
Mutants checked (the check byte test's sense, the name check's fifth slot
name, the record's +6 source, the Open mode, the count compare, the
no-directory clear, the count increment, sprintf's slot argument, the read
error's reset 001FE8D0): all fail the quick run.

## 5. The host card's file commands (em_memcard)

The card server is the IOP's (mcserv / mcman), not EE code; the port's
stand-in is `src/game/em_memcard.c`, which answers every libmc call the save
and load code makes, at host speed, on the host card folders
`data/memcard/slot1` (port 0) and `slot2` (port 1). The EE side of each call
is the original SDK's (the decomp's C: 00114360, 00114448, 00114480,
00114708, 00114630, 00114AC0, 00114848, all ee-gcc; 00114360 and 00114708
NEARMISS): with a command pending (D_00241D68) the call returns its number
and issues nothing; otherwise the command is issued with v0 0, and the next
Sync stores its number and the result word D_0027C680. Mkdir is 00114360's
Open with mode 0x40, its pending number then set to 0xB.

| Call | Command | Result | Host |
|---|---|---|---|
| Open(port, slot, name, mode) | 2 | a descriptor 0..2 (the lowest free) | opens `slotN/<name>`; mode 1 / 2 / 3 (read / write / both), 0x200 creates; no truncation |
| Mkdir(port, slot, name) | 0xB | 0 | makes the directory |
| Close(fd) | 3 | 0 | closes the file |
| Write(fd, buf, size) | 6 | size | writes the EE bytes at the descriptor's offset |
| Read(fd, buf, size) | 5 | the bytes read (0 at the end) | the bytes reach EE memory at buf |
| GetDir(port, slot, name, 0, max, table) | 0xD | the entries stored | see below |
| Format(port, slot) | 0x10 | only a fresh card answers it (section 6.2) | the host card is formatted, so the card check never reaches it: a fail-stop there |

**Host failures** (2026-12-07, lane macos-complete-4). The host's own
errors are not the card's: a folder not writable, a full disk, a file not
readable. An Open, Mkdir, Write, Read or Close the host refuses for such a
reason completes with the result -1 (em_memcard HOST_FAILED) instead of a
fail-stop; the card helpers test only its sign (section 3), so no card
server error code is claimed by the value. A host write that stops part way
is retried for the rest and, if it still stops, answered -1 too, never with
the short count: on a short count the original's file writer 001FE6B0
returns -1 with the error flag clear, and the save writer 00228A90 then
issues no command and returns 0 for as long as it is called (200 frames
tried: a save screen that never ends). A descriptor whose command failed is
dropped by the game (D_00275840 / D_00275844 = -1, never closed); the host
reuses it when all three are taken. GetInfo's free count is 8000, or the
host volume's free KiB when that is lower, so 00228320's free-space test and
its screen 00226B90 (line 5, then 7) answer a nearly full disk. What the
original then does, run as its own instructions over the host card
(`make test-memcard-host`, "host failures"): a Mkdir refused, a Write
refused at once, a Write that stops after 0x100 bytes: the save writer
reports 2 (the card screen's failure message 0x13, the battery's 4 half-units
given back, section 6); the save after the host recovers succeeds on the
descriptors the failures left; a slot file not readable: the load
enumeration reports 3 (line 0x28). The first failure left the game's
directory made but incomplete, and a save into an existing directory writes
only the header file and its slot, so the original rejects that card (3)
until the directory is removed; then it saves and loads. This is the
original's own rule for an incomplete directory (00228C90's name check); a
real card's free-space test keeps it from starting a save it cannot finish.
The other refusals below (names, modes, descriptors) are still fail-stops.

**A card taken out** (2026-12-07, lane macos-complete-5). On the Mac the
player takes the card out by removing `data/memcard/slotN` while the game
runs, and puts it back by making the folder again (empty, a formatted card
with nothing on it, or with the game's directory copied back). What the
original answers was measured on the fork with its card re-seat (the slot
answers as empty for 3600 vsyncs, then the card comes back "not ready"):
the decomp's `build/fork_refs/card_missing/` (never committed; jobs
`nc_title`, `nc_title_b`, `nc_title_c`: LOAD GAME on the boot title with no
card; `nc_options`: the options' Load row after the card was pulled in play;
`nc_save`: pulled at a save terminal's Use; `nc_save_mid`: pulled on the card
screen's final Yes), made by `tools/card_missing_capture.py`. Measured:

- GetInfo completes with -11 and its reply buffer D_0027B5C0's type, free and
  format words all 0, which the end callback 00114930 stores (the card check
  002280F0's record +0x58 / +0x60 read 0).
- GetDir completes with -12; the save writer and the load enumeration both
  return 2 (the helpers' error flag D_00275C58), the card screen's error step
  (step 4, about 400 ticks in `nc_save_mid`), then back to the card choice.
- With no card, the card choice issues GetInfo every other tick for as long
  as the card is out (1500 ticks watched in each job) and moves on only when
  one answers.
- The card put back: its first GetInfo completes with -1 and type 2 (a card
  new to the port), the next with 0; the save then completes (`nc_save` and
  `nc_save_mid` both saved once the card was back).
- During play (no card screen) the game issues no card command, so a card
  taken out then is noticed only at the next card screen.

The port answers the same: a missing slot folder makes GetInfo complete with
-11 and zero words and GetDir with -12, where both used to fail-stop. An Open
or Mkdir with the folder missing, and a Write or Read on a file opened before
it went, complete with -1 (HOST_FAILED): the fork's save and load meet GetInfo
and GetDir first, so those were not reached there and their values are not
measured (the helpers test only the sign). The folder made again answers -1
once, then 0. The log gets one line per removal. `make test-memcard-host`,
"card taken out", runs the ORIGINAL save writer 00228A90 and load enumeration
002283B0 over a removed folder (both take their error path, nothing faults,
nothing is made), then a GetInfo as the card check issues it (-1, then 0),
then a save and a load that succeed; its direct cases check each answer.

GetDir with a plain name stores that one entry if it exists (result 1) and
nothing if not (0): 00228530 / 002283B0 / 00229A70 ask
`BASCUS-97112-DS00-00` this way. With a pattern (`D/*`, the load
enumeration 00228EB0 asks `BASCUS-97112-DS00-00/*` for at most 0x12) it
stores "." and "..", then D's entries in byte order of their names (host
names beginning with '.', such as Finder's .DS_Store, are not the card's).
An entry is 0x40 bytes with the name at +0x20; the port leaves the first
0x20 bytes (the server's dates, size, attributes) zero, which the only
reader, 00228C90, never looks at (it compares names). Every condition no
recording shows the server's answer for faults (latched, as GetInfo's
policy): a name that is not a relative path of card names (`..`, a leading
'/', a component over 31 bytes or with other characters), a wildcard at the
card's root, a GetDir that continues a listing, any other Open mode, a
missing file without create, a file in a missing directory, a directory
opened as a file, a Mkdir of an existing name, a fourth descriptor, a
descriptor not open, a Write on a read-only or a Read on a write-only one,
a size outside 0..8 MiB, and memory outside the caller's. The bytes Write is
handed are read, and the bytes Read and GetDir store are written, when the
command is issued; nothing reads them before the Sync that completes it.
`em_memcard_call(target, registers, ...)` answers any of the nine entries
by address; the options binding (em_options_live) routes the card screen's
calls through it (section 6.1).

What is a claim and what is checked. `make test-memcard-host`
(`tools/test_memcard_host.py`) runs the ORIGINAL save writer 00228A90
frame by frame on both sides of test-save-reference's harness (the
original's instructions over the a01_s4 / opt_07 recordings' RAM, and the
em_save_* translations) with em_memcard answering both sides, each on its
own host folder: RAM, the scratchpad and the arguments equal at every
callee entry, the two host cards byte-identical, and the folder holding
section 2's layout. Then the ORIGINAL code reads the card back: a second
save into the existing directory, and the card screen's load enumeration
002283B0 (GetDir, 00228EB0: the listing, the name check 00228C90, five
Open / Read / Close of the EX_DATA slots, the check byte 00228C50,
GetInfo), which must report 1 with both saved slots present and their
records equal to the saved blocks' headers; with one byte of a slot
changed, or icon.sys missing, the original rejects the card (3). Plus 89
direct calls covering every answer and refusal. Run 2026-10-20: quick
PASS (2 saves, 2 round trips, 3.7 s), EM_TEST_FULL=1 PASS (40 saves on
both recordings, every slot and port, 12 round trips, 852 libmc calls).
Eight mutants of em_memcard (Read's count, GetDir's names, its plain-name
count, the dots, Mkdir's result, the Write offset, the first descriptor)
all fail it. Since the save on a formatted card (section 6.2) these answers are recorded:
result 0, type 2, format 1, free 8000 on the empty card; GetDir's 0 and 1 for
the directory; descriptor 0 for every file (each is closed before the next
opens); Mkdir 0, Write its size, Close 0; and the 26 commands of a new directory
in the order section 2 gives. Still what the EE code accepts rather than a
recording: GetDir's entry order and its first 0x20 bytes, a save's other
descriptors, and the load enumeration over a card that holds a save. The card
tool's format stands in for the BIOS browser's, so the 8000 is mcserv's answer on
that card. The port's two ports always hold a card; the take's session had slot
2 disabled (GetInfo -11), so a press that moves the slot choice's cursor to slot
2 has no counterpart there.

## 6. The card screen past the slot choice

What the code does from the slot screen's state 2 (00225D20 calls
00227300(m) once per frame, m = D_00810040; m[0x14] is the mode, 1 save
and 2 load, m[0x48] the port chosen in 00226070). The translations are in
`src/game/em_card_original.c` (prefix em_card_; the decomp's byte-matched C,
the instructions for the NEARMISS 002280F0, 00228320, 002293B0, 002267A0 and
the asm body 00227C60). Line numbers below are the help container's group
7 lines that 001FCBD0 draws; their text is not read here.

- **00227300** draws the port's line (3 or 4), then runs the screen m[1]:
  0 the card check, 1 the load enumeration 002283B0 (section 4), 2 the slot
  list, 4 an error screen chosen by m[2]. Its result is 00225D20's: 1 back
  to the card choice, 2 out of the card screen, 3 done (00225D20 then
  returns 2, a game saved or loaded).
- **The card check 002280F0** (gated by the Sync poll, on m[2]): GetInfo
  with the format word (+0x60): a type other than 2 or a failed poll gives
  4; the format word 1 moves on; any other format word is asked again up to
  seven times (the count +0x20), then 2. Then GetDir of the game's
  directory (at most one entry): there gives 1; none gives 1 in load mode,
  and in save mode a GetInfo with the free count (+0x5C), whose result
  00228320 tests: free >= 18 + the icon's size in KiB (rounded up) gives
  1, else 3. 1 goes to the load enumeration; 2, 3 and 4 to the error
  screens 0, 1 and 2. The enumeration's 1 goes to the slot list, its 2 to
  error screen 2 and its 3 to error screen 3.
- **The slot list** draws the five rows every frame (002293B0: the number;
  an empty slot line 0, an unusable one line 1 (presence 2), a saved one
  its place name, D_002671C0[record byte 1 + the first index the area's
  entry in D_00289B40 holds], and its play time, the block's frame counter
  +0x50, as hours / minutes / seconds, plus the glyph 0x9E when the
  record's byte 6 (the block's byte 0xA) is set). Its steps m[2]:
  0 the cursor 00229170: Up / Down (the repeat word D_00810E78) move m[0xA]
  within 0..4; Cross takes the slot (in load mode only a saved one);
  Circle backs out to the card choice, Triangle out of the screen; a card
  whose GetInfo no longer reports type 2 sends the slot screen back to its
  card poll (m[0x15] = 1) at 00226070's step 1, 002267A0 (m[1] = 1).
  1 the confirmation 00227980: the question (save mode by the slot: empty
  0x14, saved 0x15, unusable 0x27; load mode 0x1A), Yes / No moved by Left
  and Right (D_00810E74 0x2000 / 0x8000; m[9] = 1 is Yes). Yes goes on
  (and in save mode takes 4 off D_00810CB2); No, Circle back to the cursor;
  Triangle out.
  2 the save or the load: save mode over an unusable slot 00229680 (the
  New Game block, line 0x22), save mode 00228A90 (line 0x10), load mode
  LOAD GAME's read 00228B60 (line 0x16). Done goes to 3; a failure to 4,
  and in save mode gives the 4 back.
  3 the done message 00227010 (line 0x12 saved, 0x18 loaded, 0x24 after
  00229680) for 45 frames, then 3; after 00229680 the card check runs
  again instead.
  4 the failure message 00227160 (0x13 / 0x19 / 0x25): Cross or Circle 1,
  Triangle 2.
- **The error screens** (m[1] = 4): 0 (the format word never 1): in save
  mode the format prompt 00227C60 / 00227DE0 (line 0xD, Cross, then line
  0x1F with Yes / No); Yes runs the libmc Format 00114D18 through 001FED40
  (the helpers' phase 0x10) and 00228070, line 0x1B while it runs; done:
  the save goes straight to slot 0 (m[1] = m[2] = 2, the presence bytes
  cleared, 4 taken off D_00810CB2); a failed format shows line 0x1E
  (00227270). In load mode screen 0 draws the slot list and runs the
  cursor, but a chosen slot does nothing there: only Circle (1), Triangle
  (2) or a card change leave it.
  1 (the free count short) 00226B90: line 5, Cross, line 7, Cross: 1.
  2 (no card of type 2) 002267A0: line 0xE (port 0) or 0xF (port 1); it
  polls GetInfo on the chosen port and the other in turn and returns 1
  once one reports type 2 (setting its flag +0x28 / +0x2C); Cross 1,
  Circle or Triangle 2. 3 (the enumeration refused the card) 00226D50:
  line 0x28, Cross or Circle 1. 00226B90 and 00226D50 take Circle as 1
  and Triangle as 2, and return 1 when the card's GetInfo stops reporting
  type 2.

D_00810CB2 is the battery charge in half-units (decomp docs/FINDINGS.md
"BATTERY"): a save takes 4 half-units, 2 on the status screen, as its
confirmation's Yes is taken (or after a format), and gives them back when
the write fails; over an unusable slot (presence 2, 00229680's path) they
are given back whether its write succeeds or fails. The block written
includes the reduced charge. The load never touches it except through the
block it reads. No routine here tests the charge before taking it (what
the save terminal checks before it opens the screen is not translated).

`make test-card-screen-reference` (`tools/test_card_screen_reference.py`)
runs the original routines over the opt_07 and dmg_05 recordings (both on
the card screen's load row) against the translations, with the save, load
and options lanes' translations as the callees they are and every other
callee as original code (RAM, the scratchpad and the arguments equal at
every callee entry and at the end). The libmc SDK is test_load_reference's
card model plus GetInfo's free and format words and Format (the card
emptied); its answers are inputs, not claims about the IOP's server.
Before each frame of a whole screen the pad words and the text's packet
pointer D_00811CD4 are poked on both sides (the main loop resets that
pointer every frame; outside the lane). Cases: every routine on its states
with the pad words, the poll results and types, the Sync gate and the
error flag (1,012 single calls, each on both recordings); 76 whole card
screens frame by frame from 00227300's first call, each ending with the
result it is built for, with a pad script made on the original alone from
the screen's state (a press every other frame): LOAD GAME of every slot
(D_00810700 checked equal to the slot file), saves to a new card and over
an existing directory (the written slot equal to the live block, its check
byte, D_00810CB2 4 lower, a new card's eight files), a declined
confirmation, Circle / Triangle out, no directory, an unformatted card
(Yes then the save, No, Triangle, a failing format), a card too full, a
card removed and put back, a rejected card, a failing read, write and
GetInfo, and the unusable slot's path (00229680, then the card check and
the save again). 444 of the 458 branch outcomes are taken; the 14 others
are unreachable and listed in the test (a GetInfo poll result other than
0 / -1 always comes with the error flag, which is tested first; switch
arms for results a callee never returns; 002280F0's repeated type test).
Run 2026-10-20: quick PASS (132 cases, about 20 s; the text leaves
001CC1E0 / 001FC770 and sprintf memoized on the original's side with every
passed argument in the key and replayed on the native side),
EM_TEST_FULL=1 PASS (1,088 cases, 108,150 callee entries equal, about 19 min). Mutants checked (the card check's
retry bound and GetDir count, the free count's bound, the number row's y,
the minutes' divisor, the load-mode Cross test, the Yes test, the done
message's 45 frames, the battery's 4, 002267A0's turn, 00227DE0's verdict,
001FED40's phase): all fail the quick run.

### 6.1 The live binding

The options binding `src/game/em_options_live.c` (docs/OPTIONS.md section
4) runs the card screen in the game. 00225D20's call of 00227300 and
00226070's call of 002267A0 (both by address through EmArea01Ui.call) are
dispatched to em_card_00227300 / em_card_002267A0 on the binding's own
state; under them:

- the eight libmc entries go to `em_memcard_call` over the binding's views
  (a range may span views, a store is made only when every byte is a
  view's): GetInfo, Sync, Open, Mkdir, Close, Write, Read, GetDir;
- sprintf 00122D10 for the three formats the code passes (D_00273998,
  D_002739A0, D_00273960: flags '-' / '0', a width, the conversions d and s;
  any other conversion faults) and strcmp 00123020 (00228C90's name check,
  which tests 0) over the views;
- the slot rows' text: 001CC1E0 with the style 0 or D_00275898, 001FC770
  with the config 0 (em_message_live then draws with the D_00264BF0
  template) or D_002671A0;
- the card code's .bss / .sbss buffers are the binding's own storage
  (GetDir's table D_00821500, the header D_00821980, the staging blocks
  D_008219D0 / D_00822050 / D_00822690, the slot path D_00822010, the row
  text D_00275C94..9F, zero at start as the boot leaves .bss); the place
  names D_002671C0 and the strings they name and D_00289B40 (built by
  001B0BA0) are em_area_title's (em_area_title_regions); the names, paths,
  formats, the line config, the style and the icon.sys image are .data
  windows the status pages' EMSP now carries (tools/export_status_pages.py,
  section 9).

**The row text overflows into D_00275C98.** 002293B0 formats the play time
`%02d:%02d:%02d` into D_00275C94, the 4 bytes before D_00275C98 (the
code addresses D_00275C94 with byte stores only; the decomp's one-byte
extern type is a label, not evidence), and D_00275C98 is the timeline
playback's eight-byte start clock (0022EC30 stores it when a timeline
starts, 0022EEF0 reads it while one plays): every saved row writes at least
nine bytes there with the NUL, so the clock's low bytes hold the row's text
afterwards (nine bytes for a play time under 100 hours, ten for 100 to 999
hours, eleven for 1000 hours or more; the longest, 9942 hours from a time
of 0x7FFFFFFF frames, ends at D_00275C9E). The binding holds D_00275C94..9F as
one 12-byte buffer of its own; the timeline's clock in the port is the
script host's (em_area11_script_host, em_area01_timeline). The two agree
whenever the clock is rewritten before it is read again, which holds if no
timeline plays while the card screen runs (not shown by a recording; listed
as an open question in docs/OPTIONS.md section 7). A play time whose text
passes D_00275C9F (a negative or corrupted time word) faults.

What runs live: in load mode (the options' load row and the title's LOAD
GAME after a death) the card check, the load enumeration (the slot files
read from data/memcard/slotN into the staging block, the name check, the
check byte), the slot rows with place names and play times, the cursor, the
confirmation, Circle / Triangle out, a card without the game's directory and
a card the enumeration refuses, and **LOAD GAME** to its end: 00228B60
reads the slot's 0x640 bytes straight into the progress block D_00810700,
then the done message 00227010 (45 frames), 00225AC0's fade-out
001AEDE0(8, 0), its wait for the fade's end, the texture restore
00200970(1) and its state 3, which returns 2 (a game loaded). On the
title the loaded game then begins (section 6.3); in the options, 0022A650's
r == 2 runs 001AEBA0, 001AF150 (the settings back from the block) and
001D2610 (bound 2026-10-28, not run end to end). Section 8 has the next step.

**The progress block is one storage** (save2 round 2). The read can store
all 0x640 bytes because every byte of D_00810700..D_00810D3F now has one
storage, EmSceneState's `progress` (em_scene_state.h): the owners that had
storage of their own were moved onto it. The area bytes D_00810700..702,
D_00810730[] and the counter D_00810750 are named members of EmSceneState
over the block (an anonymous union: their readers did not change);
D_00810811 (the opening's completion byte, was g.opening_complete);
D_00810858 / D_0081085C (health and infection, were g.status.health /
infection: the port still holds the player's +0x220 / +0x228 in these same
words, as before, so 0015CF90's and 001B07C0's copies stay identities;
g.status keeps only the HUD's display copy, set each frame as the magazine
and the reserve already were); D_00810C61 / C62 / CB4 / D3C (em_weapon's
fire mode, magazine, reserve and light, which em_weapon now keeps in the
block). The census behind it: every address of the block named in src/
outside the formerly migrated ranges; the others are per-call copies of a
binding or later areas' translations over their own images, which keep no
storage. 001AF2C0's reset (em_scene_state.h,
em_scene_progress_reset_001AF2C0, with em_pickup_reset's item stores) now
covers the whole block: besides the memset and the stores the port had, it
stores D_00810703..705 = 0xFF, D_00810858 = 100.0, D_0081085C = 0,
D_00810D20..D23 = 1, C61 = 0, C62 = 30, CB4 = 60 and D3C = 0, and clears the
area bytes, D_00810730[] and D_00810750 as the original's memset does.
`make test-continue-reset-reference` checks all 0x640 bytes (and the
button masks 001AF470 writes) against the executed 001AF2C0 from two
starting blocks with every byte set; run 2026-10-21: PASS. Mutants (703..705
left 0, D23 left 0, the memset skipping D_00810730..753): all fail it; the
D3C = 0 store dropped survives (an equivalent mutant: the memset already
cleared it). The status pages' binding keeps its own views of the area
bytes, the vitals and C61 / C62 / CB4 (per call or the frame's pointers, the
same storage in the game) and views the rest of the block; the options
binding views the whole block.

The save mode is reached from the save terminal's Yes (section 6.5) and,
since the ending was ported, from 001AD740 (AREA21's end-of-game save:
`em_scene_bindings.c` `w_00225A00` / `w_00225AC0`, the table at the top;
this said "not wired" until 2026-12-05). 002267A0 is dispatched and
runs only on the fresh card: the host card always reports a PS2 card, and
em_memcard faults on a missing one.

`make test-options-card-live` (`tools/test_options_card_live.py`, fixture
`tests/options_card_live_fixture.c`, linked from the interaction host test's
module list) runs 30 whole card screens frame by frame on both sides: the
ORIGINAL 00225AC0(0) (the card screen's state 1 with the slot screen in its
state 2, so 00227300 runs every frame) in the reference interpreter over the
opt_07 and dmg_05 recordings' RAM, every callee original code except the
seven draw and cue leaves (0020A7A0, 00207D00 / 00207E40 / 00207F80,
001CC1E0, 001FC770, 001FB9F0: each recorded with the values the original
passes and answered 0; all seven are void or their result is discarded at
these call sites), the libmc SDK answered by em_memcard on a host folder of
its own; and the game's binding (em_options_live_00225AC0 over the same
bytes, the EMSP, the message data and the area-title export) on a second
folder with the same files. Same pad words each frame (made on the original
alone, test-card-screen-reference's policy). After every frame 00225AC0's
result, the card record (0xD4 bytes), the card helpers' globals, the
whole progress block (0x640 bytes) and the binding's card buffers (D_00821500,
the header D_00821980, the staging blocks D_008219D0 / D_00822050 /
D_00822690, D_00822010, D_00275C94..9F) must equal the original's, and at
the end the two host folders. Each frame's draw and cue calls must also
equal, in order, what the binding hands on: the page draws 00207D00 /
00207E40 / 00207F80 / 0020A7A0 with their arguments, 001CC1E0's slot, x, y,
w, h, its text up to the NUL and the 8 style bytes (the original's at its
style pointer, the binding's as it decoded them), or no style, 001FC770's
x, y, text and its config's 5 words and style (or config 0), and the cues
as 0020CD40 / 60 / A0 pass them to 001FB9F0 (the wrappers run as original
code), and the fades 001AEDE0 / 001AEE10 and the texture restore 00200970
with their arguments (the oracle records them and answers 0; the fixture's
host logs them where the binding hands them on). Where the native side's log is taken matters: each draw is logged
inside a thin wrapper of the binding (em_options_live_set_trace, a
test-only log) from the very parameters it then forwards unchanged to
em_page_draw / em_message_live, so a wrong argument in a dispatcher's call
line reaches the log; the cues are logged by the fixture's host sound
callback, where they arrive. The wrappers' forward lines pass their own
parameters verbatim; what em_page_draw and em_message_live then make of
them (the packets) is their own tests'. The test asserts that the flows
compared 001CC1E0 with no style and with D_00275898, 001FC770 with the
configs D_00264CB0, D_002671A0 and 0, every page draw, the cues, the
fade-out and the restore.
001CC170 (the text width) runs as original code on the oracle but is not
called on the card screen (only 001FCE30 calls it). Flows: LOAD GAME of
each slot on both ports (on the frame the original issues the Read of
D_00810700 both blocks must hold the slot file; on each recording's first
LOAD GAME flow both sides then run the done message, the fade-out, the
fade's end, which the frame machine makes and the test hands to both sides
as D_0028A9A0 = 2, the restore and 00225AC0's state 3 returning 2; the
other LOAD GAME flows stop the frame after the Read, and EM_TEST_FULL=1
runs every one to the end), a
declined confirmation then Triangle, Circle and Triangle on the list, no
directory, a refused card (icon.sys missing) with Cross and with Triangle,
a card missing one save file (EX_DATA.03, which exercises strcmp 00123020
past a shared prefix), rows with saves 0 and 3 on port 1. The rows' play
times include 0, 59 frames, 3:59:30, 99:59:59 and 0x7FFFFFFF frames (9942
hours: the longest text). Run 2026-10-21: PASS, 30 flows, 1,382 frames
equal (16 LOAD GAME, 2 of them through the load's end; 8 end with 2, 6 with
1), 23,959 draw, cue, fade and restore calls equal (104 cues); about 12 s
of CPU warm (28 s wall under load), 30 to 50 s more on a first run (it
builds the fixture). EM_TEST_FULL=1: PASS, 2,082 frames, 43,910 calls (all
16 LOAD GAME flows to the load's end). A gap of one byte (D_00810858) in
the binding's block view fails it at the Read ("a card Read into bytes
outside the caller's memory"). Earlier mutants (round 1)
(sprintf's flags dropped, its arguments shifted, strcmp never equal,
00227300's result lost, the row text cut to 4 bytes, the card's stores
dropped; the glyph and flag bytes swapped for every style but D_00275828,
config 0 given D_00264CB0's config, the config's style dropped, its words
shifted, 001CC1E0's style always none, the style's colour low byte lost, a
cue id changed in 0020CDA0, strcmp equal after a shared 3-byte prefix; and
one on each call line: 00207D00's two arguments swapped, 00207E40's w and h
swapped, 00207F80's y0 + 1, 0020A7A0's tex0 low bit flipped, 001CC1E0's x
and y swapped, 001FC770's y + 1, the cue's second volume + 1 and its id's
low bit flipped in the sound forward): all fail it. Two equivalent mutants
survive by construction: the cue's first and second volumes swapped (every
cue passes 0x1000 for all three) and the style colour's high byte dropped
(zero in both styles the card screen uses).

### 6.2 The fork's cards: fresh and formatted

The user's decisions of 2026-10-09 (decomp HANDOFF_HISTORY.md item 9: a separate card file,
never the user's own). The fork's launcher gives every session two fresh
8 MB card files (`Mcd001.ps2`, `Mcd002.ps2` in the session's scratch
folder), which the emulator creates unformatted. The takes recorded before
the decomp's tools/ps2_card.py (test1 and run1; their start.json has no
"card" key) played on those. Replaying test1 hidden with the card record
D_00810040 and the libmc words in a table (the decomp's
build/save_yes_probe, 2026-11-01) shows what a fresh card answers:

- GetInfo, port 0 and port 1: result 0, type 2, free 0, format 0, so the
  card check takes its seven tries and shows error screen 0, the format
  prompt. The format word of an unformatted PS2 card is 0; em_memcard answers
  1 (the host card is a formatted card), the one value on which the card
  check moves on.
- The game's Format 00114D18 (Yes on the prompt): 133 Syncs busy, one per
  frame, with the command word 0x10 stored by the first of them, then result
  -2, the same on both cards (counters 13618..13751 and 14654..14787): the
  format failed (00227270's message).
- From then on that port answers type 3 with result 0, and the other port
  still answers type 2. The older note that "the card answered 3 on some
  calls and 2 on others" was this: the slot screen polls the two ports in
  turn. With both ports failed the slot choice has no card (line 0xB).
- The battery charge D_00810CB2 stayed 8: the save mode takes its 4
  half-units at the confirmation's Yes or after a successful format
  (section 6), and neither was reached.

**A formatted card** (2026-11-01): tools/ps2_card.py in the decomp writes what
a format leaves, and test1's pad replayed on that card wrote a real save
(the decomp's build/card_test/t1: replay_card_end.ps2). On a formatted card
the card check's format word is 1, so the format prompt and Format are not
reached at all, and whether -2 came from the emulator's card or the original's
server no longer matters to the port. That replay, read the same way (the
decomp's build/save_yes_probe/formatted), gives the card's answers section 5
lists. The save itself took 179 frames against the port's 50 or so: the card is
hardware time, which the port does not reproduce.

The port's save of the same route equals it byte for byte: the replay's rows
made into an EMREC recording, played by the port on a scratch host card
(tick for tick inside each segment, 17,092 ticks on the recording), and
tools/compare_card_image.py over `replay_card_end.ps2` and the host folder: all
eight files equal, the chosen slot's 0x640 bytes included, so its play time, the
world frame counter D_00810750, the battery charge (4 half-units lower), the load
pose and the check byte. That slot then loads through the boot title's LOAD GAME
(the fixture `loadgame`): AREA01 01 00 08, placed at the terminal's load pose
(167.0, 0.0, -617.9) heading 3.14159, health 95, the block equal to the slot
after the read, the handoff and the placement, and at control but for
D_00810750; the card folder unchanged.

**The fresh-card mode.** EM_TEST_CARD_FRESH=N (read only where
EM_TEST_MEMCARD_ROOT is, under an EM_STARTUP_TEST run or a replay, and refused
with EM_START_AT, so a player cannot reach it; em_memcard_set_fresh): the host
card answers as above until the counter 0x70003B64 reaches N, then as the
normal card; 1, or any value above every counter of the run, means the whole
run. GetInfo: type 2, or 3 on a port whose Format has failed, free 0, format 0;
Format: as recorded; a file command faults (the card check stops before any).
tools/watch_takes.py sets N to the first counter of the chain's first take
whose start.json has a "card" key, or 0xFFFFFFFF when there is none, so a chain
from fresh-card takes into formatted-card takes changes card at their join.
The port's counter runs behind the original's after loads, which the port
makes at host speed (test1 ends at 18,786 against 19,138), so the change comes
that much later in a playback than in the original's own counter.

### 6.3 A loaded game begins (the title)

What the original does after the card screen's result 2 on the title,
from the byte-matched C of 001AC070, 001ACEC0, 001AD1A0, 001ADF50, 001B07C0
and 001B0460 and the NEARMISS C of the frame machine 0x1AE040, and how the
port runs it (save2 round 3):

- **001AC070 state 5, r == 2**: 001AF150 (the settings D_00810118 / 119 /
  11C, D_00810120 / 122 and the screen offset 0x70003B94 / 96 back from the
  block's D_00810708 / 709 / 70C / 754 / 756, then 001AF470's button
  masks), D_00275BE0 = 1 (already 1 since state 2's load verdict), state 4.
  The port: em_frontend's load_frame runs em_options_live_001AF150 over
  the same frame on the result 2, then completes the load screen; the
  title flow goes to state 4 in that tick.
- **State 4** (the next tick): 001AB790(001ACEC0), the game task with a
  cleared record. The port: the EM_STARTUP_NEW_GAME event with id 1 calls
  em_game_reinstall_loaded_001AC070 (em_game.c): the task replaced as for
  New Game, D_00275BE0 left 1, the port's stand-ins outside the route
  cleared as for New Game, the opening not requested. On the boot's title
  (no game yet) the handoff is em_game_install_loaded_001AC070 (section
  6.4).
- **001ACEC0**: state 0 runs 001AD1A0 (screen module 3, 001D19D0) and,
  D_00275BE0 being 1, goes to state 2, which sets +8 = 3, +9 = 5: no
  001AD230 (no 001AF2C0 reset: the block is the slot's) and no 001AD360 (no
  intro movie, no AREA11 store into D_00810700). 001ADF50 (the area read,
  the load veil) loads the area of the block's D_00810700 / 701, the way a
  level exit's area move does; +9 = 1 then runs the frame machine.
- **0x1AE040 state 0**: 001B07C0(0) with D_00275BE0 == 1 places the player
  from the load pose: +0xA0 and +0xB0 = D_00810710..718, the rotation +0xC0
  = D_00810720..728 (w = 1.0 each), +0xE forced 0 (no walk-out), the vitals
  from the block; its 001B0460 clears D_00275BE0 to 0 (and the camera's
  D_008101E6). The port's bindings (w_001B07C0) now pass the block's load
  pose to em_spawn_001B07C0 (the one translation, test-spawn-place-reference)
  instead of refusing D_00275BE0 == 1; arg0 1 with D_00275BE0 == 1 is still
  refused (001B0460 cleared it at state 0). The port's New Game fixtures
  (em_game_legacy_state0_fixtures: the weapon context reset) do not run
  for a loaded placement: C61 / C62 / CB4 / D3C are the block's.

The load pose is what the terminal's 00159B90 copies there from the
player's +0xA0 / +0xC0 when its Use (00157CE0) returns nonzero, just before
a save; every save the original makes holds the pose at a save terminal.
The arrival blocks the start-point saves of section 7 are made from were
never at a terminal (D_00810710..72F are 0 in all three); loaded as they
were, the original code placed the player at (0, 0, 0) with heading 0, not
at the arrival. Since save2 round 4 the builder runs the terminal's own
step over the arrival frame before the save (section 7), so each card's
load pose is the player's pose at its arrival.

The side run **dmg_load_game** (`make test-level-smoke-damage`,
em_level_smoke_test.c, checked by tools/level_smoke_damage.py
check_dmg_load_game) plays dmg_load's way to the title after the death and
its load screen, then LOAD GAME of slot 1 on port 0 with the card screen's
policy of test_card_screen_reference (slot 0, Yes), on a copy of the
area01 start-point card (build/level_smoke_damage/dmg_load_game_card, the
run's EM_TEST_MEMCARD_ROOT, test input only), then until control in the
loaded area and 60 ticks. No recording of a load exists, so it checks the
original code's own steps: dmg_00..dmg_03 against the recordings as
dmg_flame; the title rows (the load mode, the slot choice, the screen's end
with +0 = 3 and the result 2, then one row of state 4 and none after it);
the game task after the handoff 0 -> 2 -> 3 / 5 -> 3 / 1 (never 1 or 3 / 0);
the area bytes after the handoff equal the slot's every tick; the settings
after 001AF150 equal the slot's; the placement equals the slot's load pose
and health; control in the loaded area; the card folder unchanged by the
load. Run 2026-10-21 on the round-3 card (zero load pose): PASS (AREA01
01 00 04, placed at (0, 0, 0) heading 0, health 100; about 7 minutes
alone); the mutant D_00275BE0 0 to the placement placed at entry 4's
record and failed. Run 2026-10-21 on the
round-4 card (the arrival's pose, section 7): PASS (AREA01 01 00 04, placed
at (41.0, 0.0, -565.6) heading -1.43411, health 100). Mutants: the load
pose not passed to em_spawn_001B07C0 (the binding's two copies dropped)
places at (0, 0, 0) and fails the placement check. Not rerun on this card:
D_00275BE0 0 to the placement, which would place at entry 4's record, the
same pose with walk-out byte 0, so the placement check cannot see it (its
other effect, the New Game weapon fixtures, is not checked by this run;
test-spawn-place-reference covers both arms of 001B07C0). Equivalent: a
skipped 001AF150 (the card's settings are the defaults the run already
has).

### 6.4 LOAD GAME on the boot's title

The original's title runs the same LOAD GAME before any game: 001AC070
state 2's load verdict (00225A00, D_00275BE0 = 1), state 5's 00225AC0(0)
every tick, the result 2's 001AF150 and state 4's 001AB790(001ACEC0). The
port had bound the card screen only on the title after a death, through the
AREA11 interaction host's options binding; the boot's title failed the run
there. Since save2 round 5 (em_frontend.c):

- **The card screen's binding of the boot title** (s_card): the same
  translation (em_options_live, 00225AC0 and 00227300 under it) over a GS
  memory of its own. The GS memory is the status pages' file
  (em_gs_texture) cleared (em_gs_texture_clear: no block known), since the
  boot's GS holds only the title's own uploads, which the file does not
  hold. The screen's module load (00225AC0 m[1] 2: D_00275BD8 = 1,
  001FF080(0, 0x2A)) runs the live loader's own steps; its one chunk (the
  same header and chain checks as the status runtime's page modules,
  docs/MODULE_LOADER.md finding 1) is applied as module 0x2A's step. A draw
  that needs a block the upload did not write is refused, so the screen
  faults rather than draw from a guess. That check covers the textured
  draws em_gs_texture serves (00207E40 through em_page_draw): none of them
  is refused in the run below, so every one comes from module 0x2A's
  upload. The text runs (001CC1E0 / 001FC770 through em_message_live) are
  not checked by it: their glyphs come from the port's glyph atlas, as
  they do after a death. The workers are the AREA11 binding's: the cues 0 /
  1 / 4 (0020CD40 / 60 / A0) of the system sound set, which no exporter
  produces yet (silent, reported once per cue while it has no exported
  sample, em_sfx_cue_state 0, as status_sound after a death), the colour
  fades, 001FBC50 / 001FABB0, 001D2830, 001B61C0. 00200970(1) is not
  reached on the title (00225AC0 calls it only when 0x70003B90 is 2, the
  game task's value; 001AC070 clears it every tick) and would fault. The
  binding opens at the load entry and closes after the screen's last draw,
  releasing the loader's chain before any game task binds its own.
- **The card buffers are one storage** (em_options_live.c card_bss): the
  .bss buffers D_00821500 (GetDir's table), D_00821980, D_008219D0,
  D_00822010, D_00822050, D_00822690 and the .sbss slot-row text
  D_00275C94..9F. The original has one copy of each, which keeps its
  contents across the card screen's entries. The port now holds them once
  per process, shared by the boot title's binding and the AREA11 host's
  and not freed with a binding, so closing the boot title's binding (on
  either result, also r = 1, back to the menu) and opening it again keeps
  them, as the original does; zero at process start, as the boot leaves
  the original's .bss. Before, each binding had its own copy, which
  started zero at each open. No test cancels the screen and enters it
  again yet; the one storage makes the original's behaviour hold by
  construction rather than by a check of which buffer is written first.
- **The handoff**: state 4 with id 1 runs em_game_install_loaded_001AC070
  (em_game.c): the game task replaces the title task as for the boot's New
  Game (the game state as at that New Game, game_install_state), the
  progress block kept, which is the slot's, and no opening request. The
  demo vitals, which the New Game entries store before 001AF2C0 resets the
  block, are not stored: game_demo_vitals moved out of game_install_state
  into the New Game and fixture entries, which store them as before. The
  chain then runs as in section 6.3.
- **A port binding the route had hidden**: the collision world's list
  words (the listed records' pool addresses, which 001AAD00's passes read)
  were served only by the binding AREA11's Roger makes at his first tick
  (em_area11_roger.c ready()), which stays bound for the rest of the run.
  An area entered without AREA11 had none, and its first close-out faulted
  at 001AA140 (every list slot unbound). The arrival areas' collision load
  (em_scene_bindings.c w_001AFCA0) now binds the scene pool's addresses
  when no binding is there; on the route from AREA11 Roger's stays.

`make test-title-load-game` (tools/test_title_load_game.py, the fixture
EM_STARTUP_TEST=loadgame in em_frontend.c): the boot, the attract movie
skipped by START, Down to LOAD GAME and its CROSS, then the card screen with
the policy of test_card_screen_reference (slot 0 on port 0, Yes) on a copy
of the area01 start-point card (build/title_load_game/card, test input
only), then until control in the loaded area and 60 ticks. No recording of
a load exists, so it checks the original code's steps against the slot: the
screen's end with +0 = 3 and the result 2 (+0x16), then state 4; the
handoff's area bytes equal the slot's +0..+2; the placement equals the
slot's load pose (D_00810710..718, D_00810724; start.json's too) and the
block in memory still holds it; the health equals the slot's D_00810858;
control in that area; the card folder unchanged. The whole progress block
D_00810700..D_00810D3F (the fixture's "block" lines) is compared with the
slot's EX_DATA.00 byte for byte four times: after the read (state 4,
before the handoff), after the handoff, at the placement and at control.
The first three must equal the slot in all 0x640 bytes. At control one
original write is listed and allowed: the world frame counter D_00810750,
which 001AE5E0 and 001AE6B0 (em_scene_frame.c) bump by one per world frame;
it must equal the slot's value plus the frames from the placement to
control. The chain's other steps on the block between the read and
control store only what the slot already holds in this run (001AF150 only
reads it; the area streamer 001FFCD0 stores its latches D_00810703 / 704
from D_00810700 / 701, the area the slot was saved in; 001B07C0 stores
D_00810706 back masked with 1), and the test requires that: a step that
stores anything else fails it. Negative control in the
same run: an empty card (both slots empty folders) must hand off no game.
Run 2026-10-21: PASS (AREA01 01 00 04, four presses, placed at (41.0, 0.0,
-565.6) heading -1.43411, health 100, control at engine frame 1607; the
block equal to the slot after the read, the handoff and the placement, and
at control but for D_00810750, +1; about 3 s). Mutants, each failing it:
the chunk not applied as module 0x2A's step (the load screen's draw is
refused), the demo vitals stored on the loaded install (health 75 against
the slot's 100), the arrival's pool binding dropped (the close-out fault at
001AA140), and only the demo infection stored on the loaded install
(D_0081085C = 60.0 after game_install_state: the block at the handoff
differs from the slot at D_0081085E..85F, where the health check alone had
passed it). The load screen drawn on the
boot title was looked at once (the slot choice: the LOAD title, the button
legend and the two slot rows); no recording of that screen exists to
compare it with.

### 6.5 The save terminal's Yes

The terminal's prompt is the ITEM root's BATTERY page with request 6
(0020CDC0 case 0, 00225A00 clearing the card record); its Yes leaves the page
with phase 6 (002149F0). The port (2026-11-01):

- **Phase 6** (em_status_page.c): one call of 00225AC0(1) per tick until it
  reports, then 0020E080 (0021BAE0(0), D_008106C5 = D_008106B0 = 0,
  D_002821B4 = 2), 001AFEB0, the cue 0xD and t[0..3] = 0. Its result (1 out of
  the screen, 2 a game saved) is tested only against zero by 0x1AE040; the
  inventory's module is not reloaded here, as phase 5's exit does.
- **The call** (em_status_runtime save_tick, the interaction host's save_page):
  em_options_live_00225AC0 with mode 1 over the frame em_scene_bindings_options_frame
  builds, the status frames' tick. The page core keeps per-call views of
  D_00275BD8 and the message words; they are stored before the call and loaded
  after it, or the module load's busy byte would be lost.
- **The module load** (00225AC0 m[1] 2): D_00275BD8 = 1, 001FF080(0, 0x2A), the
  status runtime's loader steps from inside a status screen, in AREA01 as in
  AREA11; the chunk is applied as the status pages' GS step. 00225AC0's
  00200970(1) (0x70003B90 is 2 in the game task) restores what it overwrote.
  At host speed the load takes 9 ticks where the take's took 18: no drive time
  is recorded for this module.
- **The draw**: the status frame's DRAW_CARD, em_options_live_render, the same
  em_page_draw stream as the options and the title's load screen, over the
  shared UI texture slot (released at the screen's end). The GPU overlay draws
  it in both profiles, not the GS field; looked at in a headless capture (the
  slot choice, the slot list with a saved row, "Save complete"); no recording
  of these frames has been compared.
- **The leaves** (em_options_live dispatch): block_copy 00121870 over the views;
  001AF2C0, em_options_001AF2C0 over the views (the card screen's only caller
  is 001AF220, so its 001AF470 and its block stores run there, as the
  original's, and 001AF220 puts the block back); the scratchpad bytes a save
  overwrites, 0x70000000..0x70000C7F, are the binding's card_bss.spad (no other
  port module holds them); the icon container D_0028A4A0 and its bytes
  0x00B1B000 (71,680 bytes, slot 4 of module 0) are EMSP windows
  (tools/export_status_pages.py); GetInfo's free count and Format are
  em_memcard's (sections 5, 6.2).
- **The return**: 0x1AE040 state 3's exit as for any status screen; the
  terminal and play go on (test1's next segments are on the recording).

Checked by: test-options-card-live's save flows (the ORIGINAL 00225AC0(1)
against the binding frame by frame: a new directory on both ports, a slot over
a directory that exists, an empty slot, a declined confirmation; the fresh card's
No, and its Yes with the failed Format, out by Cross and by Triangle; every
frame the card record, the block, the helpers' globals, the staging buffers, the
scratchpad bytes, the button masks and the draw and cue calls, and at the end
the host cards); test-status-page-reference (phase 6 against the original on the
results 0, 1, 2); `python3 tools/watch_takes.py --check test1` (the user's take:
the card screens of both visits play their segments' full length, 592 and 705
ticks, so each left the screen on the original's tick); the formatted route
(section 6.2). Run 2026-11-01: test-options-card-live PASS, 46 flows, 3,058 frames
equal, 8 saves; --check test1 17,212 ticks on the recording, 100.0%. Mutants, each
failing: 001AF2C0's C74 store dropped and block_copy one byte short
(test-options-card-live), Format's busy count 100 and its port left at type 2
(test-memcard-host).

### 6.6 Lane FIN-A's fail-stop finder (2026-11-20)

FINISH_LINE.md C01, C02, L04 and R01 ran on the port headless from the
start-point and guided cards (docs/STARTUP.md `EM_START_AT_RELOAD`,
`EM_START_AT_MENU`; test aids, never evidence: a forced pending damage of
1000 and scripted presses). What each run does: the death (0021C440's
generic arm), 001AD140's game over, 001ADF00's title, LOAD GAME's CROSS and
the slot-0 Yes, the loaded area's control and 120 ticks; the options' Quit
(Yes) to the same title and load; the options' Load row (slot 0, Yes) to the
game task's area read and 120 frames of play. Two faults were found and fixed:

- **A death on a slide right after a load** (AREA18, card g42, whose arrival
  slides): the slide 0016C6A0's 00224B80 state 0xB calls 0021D490, whose
  adapter (em_player_reaction.c helper_binding) required the reaction scene's
  D_008106F1 view before refreshing the view that binds it; no state-2
  reaction had run since the load, so it faulted. The view is now refreshed
  first.
- **LOAD GAME of the clear save (New Game+)**: the save is AREA11 entry 0
  with the load pose (0, 0, 0); its load runs 001ACEC0 state 2 and the area
  read, and AREA11's controller 00823E80 plays the opening's script, whose
  0022EC30 needs bank 0x98's clip 0 and D_0026AE00's window: the port loaded
  them only on New Game's request (em_opening_runtime), so the script host
  faulted at 0022EC30. The controller's script start (its 001BA1A0 at +4 = 1,
  +5 = 0) now requests the opening and loads its data when no New Game did
  (em_opening_runtime_begin_loaded; until lane TITLEFIX it was every +4 = 1,
  +5 = 0 tick, which also re-requested it on every later AREA11 visit, where
  the event byte is 0xFF: FINISH_LINE.md section 27). The opening then completes and control
  comes at New Game's first-control place (250.8, 229.9, 209.0), yaw 0.61087.

Not covered by the finder then: saving at a terminal beyond the first level
(C03; lane FIN-A3's finder, 6.8) and any comparison with the original (FIN-A2's captures, 6.7).

### 6.7 Lane FIN-A2's original captures (2026-11-20)

The finder's runs of 6.6 compared with the original (docs/FINISH_LINE.md section 11;
`tools/fina2_capture.py`, `tools/fina2_compare.py`, captures in decomp
`build/fork_refs/fina2/`): a death in AREA16, AREA18 (on the slide) and AREA20, the game over,
the title and LOAD GAME; the options' Quit and Load rows; LOAD GAME of the clear save. All equal
tick by tick but for the disc-read lengths and one open divergence: after a LOAD GAME's
placement the port shows the player record's +0 / +4 = 1 one frame before the original (the
original's 0015C420 sets them at the next stage; fixed by FIN-A3, 6.8). A LOAD GAME from the title after a death or
the options' Quit does not reseed rand() (the boot's load does, to 1). The fork sessions run
with slot 2 disabled: the card choice then opens with D_00810042 = 1 (the port: 0). Saving at a
terminal beyond the first level (C03, K2): 6.8.

### 6.8 Lane FIN-A3: every save terminal, K2 and the placement frame (2026-11-20)

Saving beyond the first level (docs/FINISH_LINE.md C03, section 12): the finder
`tools/fina3_save_finder.py` (docs/STARTUP.md `EM_START_AT_SAVE`, a test aid) walks to each of the
12 save terminals 00159B90 from a start card, uses it, answers the BATTERY confirmation and the card
screen (slot 0, Yes), quits through the options and loads the slot again: 12/12, no fault; each
slot differs from the card's only in the load pose, the clock D_00810750, the charge (4 half-units
spent), the check byte and play's vitals, and loads at the stored pose. Original captures K2
(decomp `build/fork_refs/fina3/k2c_a15`, `k2c_a16`, `k2c_a02`): the same walk and save on the
original give **byte-identical card files** (all eight, compared with `tools/compare_card_image.py`
against the card image kept after each run), positions equal on every row through the save, and the
loaded game equal for 1802 ticks.

The placement frame (C02): the area build no longer shows the player record's +0 / +4 = 1; the
first stage's 0015C420 sets them, as on the original (player_states_spawn_withhold /
player_states_spawn_publish). FIN-A2's captures re-proven (FINISH_LINE.md section 12).

### 6.9 The boot's card check (2026-12-07)

001AB9D0 state 3 (the boot task's first screen, after module 0x28's load) calls 0022A460(0) once a
frame until it returns 1, then fades out; the record is D_00810040. The original's routine, from
the byte-matched C:

- state 0 sets the record up (00225CF0(m, 1, 7), m[9], m[0xA], m+0x24 and the frame counter
  m+0x10 cleared, 001FE8D0);
- step 0 (00229770): GetInfo on port 0, then port 1 (each issued, then completed on a later
  frame's Sync), the type / free / format words kept per port (m+0x30 / 38 / 40 and m+0x34 / 3C /
  44) and the port flags m+0x28 / m+0x2C for a PS2 card. The verdict: a PS2 card with format word
  0 (unformatted) on either port ends the check; one with format word 1 goes to the directory
  check; no PS2 card at all goes to the no-card screen 00229C90;
- step 1 (00229C00): GetDir of the game's directory D_002738E0 on both ports (00229A70); found on
  either: done. Neither: each port's free count against 00228320 (00229960); room on either: done;
  none: the cards-full screen 0022A020.

The port runs the translation (em_card_0022A460, 00229770, 00229C00, 00229A70, 00229A00, 00229960
in em_card_original.c) on the boot title's card binding (em_options_live_0022A460; em_frontend's
card_check_frame), once a frame from the request's tick, as the original does. With the host
cards' immediate answers it returns 1 on its 13th call when a card holds the game's directory (the
live boot) and on its 14th when neither does; the original's code run over em_memcard with empty
host cards, from the fork's RAM at the check's first frame (`snap` below), also returned 1 on its
14th call, with the same libmc calls frame by frame. The record keeps the check's last state, as on the
original (until 001AF6F0 or the load verdict clears it).

The two screens (round 7, from the byte-matched C): 00229C90 (no PS2 card in either slot) and
0022A020 (neither card holds the game's directory or has room for it) draw the same window: the
blend 00207D00(1, 0), the button legend sprite 00207E40 (a 128 x 128 4-bit texture of the boot's
screen module 0x28: Cross OK, Circle BACK, Triangle EXIT, of which the panel rectangle drawn after
it leaves only OK), the four help group 7 lines (0x0B and 0x08, or 0x0C and 0x07; then 0x20
"Continue game?" and 0x02 YES / NO) and the cursor box on the choice m[9]. Cross: 0020CD40,
001FE8D0, and on the first choice m[0] = 3 and 1 (the check ends, without a save card), on the
second m[0] = 0 and 2 (the check from the start); Circle or Triangle: 0020CD60, 001FE8D0, m[0] =
0, 2; Right on the first choice / Left on the second: the cursor moves (0020CDA0). Each frame
past the Sync gate, GetInfo on port 0 and port 1 in turn (the poll count m+0x24): 00229C90 runs
the check again when a PS2 card answers; 0022A020 keeps each port's PS2 flag (m+0x28 / m+0x2C)
and runs it again when a PS2 card answers -2 / -3 (a card changed) or when a card answers another
error and neither flag is set.

The port runs both translations (em_card_00229C90 / em_card_0022A020) from the check's tree. The
host cards always answer a formatted PS2 card (type 2, format word 1; section 5), so the no-card
screen needs both cards out from the boot (EM_TEST_CARD_OUT=1, test input only); the cards-full
screen comes up for a player with no saved game and a host volume with fewer free KiB than a new
directory needs (18 plus the icon's 70, FREE_KIB; EM_TEST_CARD_FREE_KIB=N stands for it in
tests). The draws go through the boot binding's page stream (em_options_live, em_page_draw)
over its GS memory, which takes the boot module 0x28's GS step at the binding's creation (step
0x28 of status_pages.emsp, tools/export_status_pages.py: blocks 0x2A00..0x2E7F, byte-equal to the
GS local memory the fork captured on both screens, `nocard` and `full` below); em_frontend
presents the stream on the frame whose call drew it.

The original's screens (fork captures, `tools/boot_card_capture.py nocard full`, decomp
`build/fork_refs/boot_card/nocard` and `full`: both slots disabled; slot 1 holding a formatted
card filled by another directory to 40 KiB free, slot 2 disabled): the window fades in from black
(the field's brightest value rises by 4 a frame from the screen's second frame) and Cross on the
first choice, pressed on its 41st frame, ends the check the next frame (record state 3) and the
logos follow. `make test-card-check-screens` runs both in the port: the text, the cursor box and
the legend's OK as in the captured fields, the brightest value of its 20th drawn frame 86 (the
original's fields reach 82 twenty ticks after the record first shows the screen and 86 one tick
later: the fade's phase is within a frame, not compared exactly), and the same press ending the
check. The port's picture of these two screens is the page stream's overlay drawing
(as the title's load screen), not the GS model's field.

Oracle: `make test-card-screen-reference`, its boot group: 0022A460 called 24 frames from state 0
over 19 card answers (directories on either port, none with and without room, unformatted cards,
no PS2 card, one card, format words other than 0 and 1, GetInfo answering -1, busy Syncs, refused
GetInfo and GetDir, GetDir answering -1 on each port), into each screen with no press, Cross,
Circle and Right held, a0 0 and 1, a PS2 card that arrives after two or four polls; each screen
alone on each choice and press, each poll turn, GetInfo outcome (busy, 0, -2, -3, another error,
the error flag), card type and port flags; each routine's other states. Every callee entry (RAM,
scratchpad, arguments) equal to the original's, every branch outcome of the eight routines seen.

What the player sees (fork captures, `tools/boot_card_capture.py`, decomp
`build/fork_refs/boot_card/one` and `two`: a cold boot with the g74 card in slot 1, slot 2 empty or
holding the same card): every displayed field from power-on to logo A's first field is the same
opaque black field, through the whole of state 3, in both. The card check itself took 31 frames
with two cards and 22 with one there (the card server's IOP latency); the port's count is the
code's at host speed (STARTUP.md, the disc at host speed). `snap` keeps the fork's exact snapshot
at the check's first frame (state 3 sub 0 before the first call), the RAM the code-over-em_memcard
run starts from. The port draws the same black (the frontend's black frame; module 0x28's
textures are not drawn in state 3 on the original either).

## 7. Start-point saves (round 6)

What `EM_START_AT` loads (docs/STARTUP.md "Developer switches", since save2 round 6): one memory card
per start point, made by the ORIGINAL save writer from the state a fork
route recording starts its area from. `tools/build_start_saves.py`
(`make start-saves`) builds them into `build/start_saves/<name>/`, which is
git-ignored: the card holds the disc's icon and the recording's block.

| Name | Arrival state (the route manifest's first beat's source state) | D_00810700 +0..+3 there |
|---|---|---|
| `area01` | `s87/route/15_level_exit`, where `s87/route_a01`'s a01_00_train_room starts | 01 00 04 01 |
| `area00` | `s87/route_a01/a01_07_level_exit`, where `s87/route_a00`'s a00_00_descend starts | 00 00 00 00 |
| `area01-revisit` | `s87/route_a00/a00_10_progression_exit`, where `s87/route_a01r`'s a01r_00_to_train_room starts | 01 00 00 01 |

How each card is made and checked (the builder refuses and writes nothing
when a check fails):

- The arrival state is found through the route's `manifest.json` (its one
  beat named `<prefix>_00_*`, that beat's `source_state`, a folder under the
  decomp's `build/fork_refs/`). Its `eeMemory.bin` must have the SHA-256 its
  own `snapshot.json` records, the block's byte +0 must be the area the name
  says, and the block's bytes +0..+3 must equal the first beat's first
  trace row (`area4`).
- The load pose (save2 round 4, a tool choice like the arrival frame): the
  save terminal's step before its save, 00159B90 state 1 / sub-state 0
  when its Use 00157CE0 answers nonzero, run as the original's own two
  quadword copies 00102948 in the reference interpreter over the arrival
  RAM: the player record's position +0xA0 (D_00810350) into D_00810710 and
  its rotation +0xC0 (D_00810370) into D_00810720. The builder refuses when
  the copies change any other byte, when the pose is not those two
  quadwords, or when the player is not placed (+0xAC or +0xCC not 1.0).
  The block saved is the arrival's with that pose; a loaded card then
  places the player where the arrival frame has him, as a save made at a
  terminal places him at the terminal (001B07C0 with D_00275BE0 == 1, section
  6.3), standing (001B07C0 forces +0xE = 0). The poses:

  | Name | Position (D_00810710..718) | Heading (D_00810724) | The area's spawn record (D_0024D650) |
  |---|---|---|---|
  | `area01` | (41.0, 0.0, -565.6) | -1.43411 | entry 4: the same, walk-out byte 0 |
  | `area00` | (-40.347, -35.0, -1340.620) | -2.09440 | room 0 entry 0: (-40, -35, -1290), heading pi, walk-out 1 |
  | `area01-revisit` | (-40.0, -35.0, -1261.887) | 0.0 | room 0 entry 0: (-40, -35, -1275), heading 0, walk-out 1 |

  For `area00` and `area01-revisit` the arrival frame is after the area
  entry's walk-out (the route's first rows already steer from there), so
  the card starts the player where that recording's control begins, not
  at the spawn record.
- The save: 00228A90 frame by frame from its first call over that RAM and
  scratchpad (chosen slot 0, port 0, a card without the game's directory),
  test_memcard_host's `save_both`: the original in the reference interpreter
  and the translation em_save_00228A90 over a second copy, each on its own
  host card through em_memcard; RAM, scratchpad and arguments equal at
  every callee entry, the 26 card commands in the same order, the two card
  folders byte-identical, and the layout of section 2
  (test_save_reference.check_card). The writer's New Game block (001AF2C0,
  run as original code over the arrival RAM) fills the other four slots.
- The read back, over the c10 opt_07 recording's RAM (the options' load
  row; its own block differs from every start point's): the load
  enumeration 002283B0 from its first call until it reports 1, then LOAD
  GAME's read 00228B60 of slot 0, each on both sides of test_load_reference's
  harness with the host card answering, equal at every callee entry (154
  per start point). Only slot 0 is listed, with its record (bytes 0..5, 0xA
  and the word at 0x50); after the read D_00810700 holds the slot's 0x640
  bytes.
- The slot is the arrival's block with the load pose above, +0xF = 1 and
  the check byte +0x63F that makes all 0x640 bytes sum to zero; no other
  byte differs. `start.json` records the pose (`load_pose`).

Output, a host card root em_memcard can serve: `slot1/BASCUS-97112-DS00-00/`
(the eight files of section 2, the save in `EX_DATA.00`), an empty `slot2/`,
and `start.json` (the source folder, its SHA-256, the route beat, the
block's first 16 bytes, each file's SHA-256). A rebuild rewrites only the
files that differ; a folder holding anything else, or a symlink, is
refused.

What this is and is not. The original saves only at a save terminal
(00225AC0(1), docs/OPTIONS.md section 7). A start-point save holds what the
terminal's pose step and the writer's code make of the block at the
arrival frame, a frame the tool chooses; it is not a save the original
made, and the original never saves at these places. Loading one through
the title's LOAD GAME enters its area at the arrival's pose (section 6.3,
the side run dmg_load_game on the area01 card; on the boot's title,
`EM_START_AT=<name>`, `make test-start-at`).

`make test-start-saves` (`tools/test_start_saves.py`) builds all three into
a temporary folder and checks each card again from the recording files
alone (the slot from the arrival's `eeMemory.bin`, the four New Game slots
one block with +0xF = 0 and the area bytes zero, `start.json`'s hashes, the
three slots distinct; the slot's load pose the arrival's player record
+0xA0 / +0xC0 quadwords, also in `start.json`); negative controls: a slot
byte flipped and EX.ico removed make the original enumeration refuse the
card (3); an unknown name, a wrong area byte, a missing recording, a
manifest without the beat and an arrival whose player record is not placed
are refused before anything runs; a card folder with a foreign file or a
symlink is refused, a second write changes nothing and a changed file is
rewritten. An existing `build/start_saves/<name>` must equal the fresh build
(a stale card fails). Run 2026-10-21 (save2 round 4): PASS, 5.3 s. Mutants
(the writer's bytes reduced to +0xF, the listed slot, the restored block,
the area check dropped; round 4: the terminal's pose step skipped): all
fail it; the record's byte 0xA read as 0xB survives, since both are 0 in
every arrival block.

## 8. Next steps

In order (the title's loaded game is done, section 6.3; the start-point
saves' load pose, section 7, since save2 round 4; LOAD GAME on the boot's
title, section 6.4, since save2 round 5; `EM_START_AT=<name>`, docs/STARTUP.md
"Developer switches", since save2 round 6: area01 reaches control in AREA01;
area00 is placed at its load pose, then the static world refuses a run
larger than RUN_MAX at 00297710 and no control comes within 300 s;
area01-revisit is placed at its load pose, then faults at 00823CD0, both
areas still being finished on port main): a side run of LOAD GAME from
the options (0022A650's r == 2 is bound since 2026-10-28, never run end to
end); the save mode's other caller 001AD740 (AREA21's end-of-game save, with
00225D20 state 0's prompt; done since this list was written: live, the table
at the top, "The ending's clear save"); a save made over a card that already holds one,
and a load of it, in the fork, against em_memcard's GetDir answers (section 5);
the takes recorded on formatted cards (their start.json has a "card" key), which
tools/compare_card_image.py compares with the port's card when they end.

## 9. Re-exports

`python3 tools/export_status_pages.py` after merging section 6.1 or 6.5: the
status pages' EMSP carries the card code's .data windows (the icon.sys
image, the names and paths, the formats, the slot rows' line config and
style) and the icon container (D_0028A4A0 and its bytes); an EMSP without the
former makes the card screen fault at its first read of one, and without the
latter the save mode stops with the exporter's name. `python3 tools/build_start_saves.py` after the fork recordings or the save
code change (test-start-saves fails on a stale `build/start_saves`).
Otherwise none: the save code is in the boot ELF, and the tests read the
recordings in the reference `tools/reference_root.py` selects.
