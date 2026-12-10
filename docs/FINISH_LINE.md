# Finish line: what is not yet ported or not yet proven, across the whole game

Lane PORT-FINISH, 2026-11-19, against port main `82d40f49`. The user's goal
(2026-11-19): "take this project to the finish line (besides other platforms and
the launcher). Once everything is in, I will record my thorough run and then we
will run both our runs through the port. Once we confirm nothing is missing and
nothing faults, then we will work on performance."

This is the remaining-work list for that goal. Each row names what a player can
do that no kept recording has done (or that the port does not do yet), the
original addresses behind it, how a player gets there, the port's state, the
effort, how to prove it and a lane. Addresses, behaviour and counts only: no
original code, data or disassembly. Lanes fix rows from this list; this lane
fixed nothing.

## 1. Where the list comes from

1. **The whole-game census** (`WHOLE_GAME_CENSUS.md`, decomp
   `build/census_all/census.json`, port head 860b2442, 81 kept recordings:
   the guided takes g01..g80 and the user's run1 / test1). Its list (B) is empty:
   every reachable original function is translated or bound. What it does not
   say is which ported functions **no recording ever executed**. Read from the
   same JSON: **191 functions, 99,280 bytes** are ported (class P) and were
   executed by none of the 81 recordings. They are listed in Appendix A and are
   the core of sections 3 and 4 below: each is oracle-tested at best, never run
   live in the port against the original. Some of them are proven another way
   (the attract demos, 3600/3600 each since port 580c735f: 001ACA20, 001ACE70,
   001B5BC0, 00122BA8, 0016B790; the title OPTIONS by
   test-title-options: 00200A40, 00201290); the rest are open.
2. **Per-take hit lists** (decomp `build/census_all/dynamic/<take>/coverage.json`):
   which recording ran a function. Findings used below: **no recording dies**
   (0021E240, 0021D2E0, 001AD140, 001AD4E0 are hit by none of the 81; the
   only deaths are the first-level DAMAGE side runs dmg_00..08, DAMAGE.md);
   **no recording loads a game** (00228B60 by none); the save screen 00225AC0
   runs only in g80 (the clear save) and in run1 / test1; the flamethrower
   burst 001E3630, the night-vision sight 001DBD50, the radar 0022E7F0 and the
   infection latch 0015C9D0 / 001643B0 run in none; the projectile 0018AF50
   only in g79.
3. **Static reading of the port's fail-stop sites**: the AREA11 host's fixed
   binding table (`em_area11_bindings.c` `k_bindings`, which faults "callback
   with no AREA11 binding row"), the world-texture catalog gate
   (`em_world_textures_live.c` `supported()`), and the explicit untranslated
   arms the source still names (section 5).
4. **The area and subsystem docs' open items** (AREA*_PORT.md, SOUND_SECOND_HALF.md
   section 5, the decomp HANDOFF's open GS / sound items, OPTIONS.md,
   SAVE_GAME.md, DAMAGE.md section 7, CURIOSITIES.md).

Not run for this list: the original (every question that needs it is a
capture to make, section 7) and the port beyond reading its source.

## 2. Counts

**What closed means** (audit of lane FIN-SWEEP, 2026-12-07, against port main 4ac48308): a row
is closed when its behaviour is proven, by an original-instruction oracle over the translation or
by an original capture compared with the port, and no fail-stop a player can reach is left
(finder runs, the census, `tools/unfilled_slots.py`). A short take of section 7 that would only
show the same thing with a person's play is noted as optional; section 7 is lane FIN-CAPS's.
Each row's Port status now states its current truth first; the lane sections (10-31) keep the
history.

**Consolidated 2026-12-08 (lane FINISH-AUDIT, section 75)** over every lane's rows, against port main cdda48a9: each
row's status cell starts with its state and its evidence section, the older text kept after "History:".

| Priority | Meaning | Rows | Closed | Open for code | User | Deferred by rule |
|---|---|---:|---:|---:|---:|---|
| Critical | a normal playthrough will very likely hit it: a fail-stop, or core behaviour no recording has proven | 17 | 17 (C01-C13, H1, PB1-PB3) | 0 | 0 | |
| Likely | a thorough run can hit it; ported but unproven, or a static fail-stop on a less common path | 19 | 18 (L01-L08, L10-L18, PB4) | 0 | 1 (L09: closed for code, decision 5.8) | |
| Rare | off the normal path, by-design boundaries, or decisions | 13 | 10 (R01-R08, R12, R13) | 0 | 2 (R09 by hand, R11 decision) | 1 (R10, Enhanced) |
| Sound (added 2026-12-05) | the SPU2 core stage: reverb, effect return, master volumes, core routing; heard in every playthrough | 1 | 1 (S01: "done when" met, section 33) | 0 | the DIFF pair (section 33) | |
| Captures (section 7) | the short original takes | 24 | 24 (K1-K24; the optional parts of K3, K6, K7 and K20 made by section 79; own-aim plays welcome on K15, K17, K18) | 0 | | |

Open items that are not rows (the Appendix A row 001AC3B0, the return visit's snow pictures) and the optional
captures are listed in section 75; the first two are closed in section 77 (the title's drawn field, a GS item, is closed in section 78). History: before the consolidation this table counted only lane FIN-SWEEP's rows
(14 / 13 / 9 closed, L10 and L18 open).

## 3. Critical

| ID | What | Original | How a player reaches it | Port status | Effort | How to prove | Lane |
|---|---|---|---|---|---|---|---|
| C01 | **Death outside AREA11, the game over and the title after it** | 0021D800 -> 0021E240 (+5 1) -> 0021D2E0 -> 001AEDE0(4); 001AD140, 001AD4E0 (module 0x27), 001ADF00 -> 001AC070 / 001AC480 | health 0 to any enemy, fall or infection in any area but AREA11 | **Closed** (audit FIN-SWEEP 2026-12-07). Death, game over and the title after it proven against original captures outside AREA11 (FIN-A2, section 11; decomp `build/fork_refs/fina2`): k1b_g63 (AREA16 sub 1) and k1b_g42 (AREA18, a death on the arrival slide) equal on every tick from the load through the death and the game over to the title, k1_g74 (AREA20) to the title; only the disc-read lengths differ (host speed, allowed). Fail-stops: forced deaths from 24 start cards in 19 areas and at 16 points along chains g16 / g20 run without fault (FIN-A; its one fault, a slide death right after a load, fixed in em_player_reaction.c) | - | done | FIN-A (done) |
| C02 | **LOAD GAME of a save made in play** | 001AC070 states 2 / 5 / 4, 00225AC0(0), 00227300, 002283B0, 00228EB0, 00228B60, 00228C90, 00228C50, 001FE7C0, 001FEB00, 001ACEC0, 001ADF50, 001B07C0(0) from the load pose, 001B0460 | the title's LOAD GAME after a death or at boot, in every area that has a save terminal | **Closed** (audit 2026-12-07). The title's LOAD GAME after a death and at boot proven (FIN-A2 / FIN-A3, sections 11 and 13): k1b_g63 / k1b_g42 (the card screen, the load and 1802 ticks of play equal), K2's own saves from AREA15 / AREA16 / AREA02 loaded and 1802 ticks equal each, the options' Load (L04); the placement frame's +0 / +4 one-frame divergence fixed (0015C420 publishes them, FIN-A3). 00228B60 / 00228EB0 / 00228C90 / 00228C50 also by oracle (test-load-reference, section 8.1) | - | done | FIN-A (done) |
| C03 | **Saving at the save terminals beyond the first-level areas** | 00159B90 (the terminal), 0020CDC0 phase 6, 00225AC0(1), 00228A90 and its steps, 0020E080, 001AFEB0 | Use a save terminal (AREA00, 01, 02, 06, 07, 08, 13, 15, 16, 19, 21 ...: FULL_RUN_PLAN 3.5) | **Closed** (audit 2026-12-07). FIN-A3 (section 13): the finder saves at all 12 terminals (AREA00, 01, 02, 06, 07, 08, 13 x2, 15, 16, 18, 21; AREA19 has none) and loads each save, 12 / 12 without fault; K2 on the original at AREA15, AREA16 and AREA02 (decomp `build/fork_refs/fina3`): the walk, the save and the return position-equal on every row, all eight card files byte-identical (`tools/compare_card_image.py`), the loaded game 1802 ticks equal | - | done | FIN-A (done) |
| C04 | **Infection reaching 100, the infected state and its cure** | 0015D100 -> 0015C9D0, 001643B0 (+5 0xA: health capped at 60, 0021C120 / 0021C190), 001E7570 (the infection flash, node 0x80000063), 001F0060, the infected music cue (CURIOSITIES 14), the infected menu glow 001CD520, the area drain (D_008106C8 & 0x60), cure 00159620 (bed + MTS) / booster B | bites +10, other hits +15 (FULL_RUN_PLAN 3.1 rule 5): a run that does not cure reaches 100 | **Closed** (FIN-SWEEP 2026-12-07, section 35; the glow's pixels since by L18, section 44, and the GS model, sections 49 / 67; checked by the consolidation, section 75). Played or constructed on the original and equal in the port: the latch, its reaction, the drain, the infection death and the game over (section 10), the cure from the latched state (g66, 3259 rows, FIN-B2), the bites to 100 and the drain to the death, 80 s latched with the hub open, the infected minute and booster B as the cure (K3: sections 36, 55, 59, 65). The menu player's infected glow 001CD520: the port's latched hub field (`g60_hub_latched`) equals the original's own GS stream replayed through the GS model (0 pixels, section 44), and that replay equals the fork's finished buffer (0 pixels, section 49). The infected music cue 0x18 on an area change (001FAE70) and in play (001FAFD0) by oracle (test-stream-lanes-reference), and the area change while latched played since (fc_k3f_a03c03_door24, section 79: the rows equal before the load and for 371 ticks from the arrival, channel 0's release and its cue 0x18 restart on the original's counters). History: **Closed** (FIN-SWEEP 2026-12-07, section 35; the glow's pixels moved to L10). Proven: the latch 0021C270, its reaction 0021E490, the drain (001F0060, 001E7570), the infection death and the game over equal constructed captures tick by tick (FIN-B, section 10: c04_drain_death, c04_drain_low); the cure from the latched state (bed + MTS) equal for all 3259 rows of g66 (FIN-B2; one port fault fixed: the heal re-latched +0x234); by oracle: 0015C9D0 (test-player-stage-workers-reference, 119 direct cases; section 8.1), the infected music cue 0x18 on an area change (001FAE70) and in play (001FAFD0) (test-stream-lanes-reference), booster B (HEALING 002160B0 kind 4, item 0x22: test-status-pages-reference, every kind x mode x health / infection gate), the menu player's glow 0020EC80 -> 001F4BF0 -> 001CD520 (test-status-scene-reference, D_008104E4 0 / 1 / 2 / 0xFF; bound live in em_status_models.c and drawn through em_effects_live's sprite). The status hub opened while latched draws without fault (FIN-B). The glow's drawn pixels cannot be compared yet: the port draws the hub's models and the HEALING page with the renderer, not as the GS field (STATUS_FIELD.md section 5, items 3 and 4), so the glow is a picture item of L10, not a C04 behaviour. A constructed original GS capture of the latched HEALING page is kept for it (section 35) | - | done (the area change while latched played, section 79) | FIN-SWEEP (done) |
| C05 | **The sub-weapons: grenade launchers, missile launcher, flamethrower** | the fire machines 00171320, 00171E90, 001723D0, 00172860 (+275); the stance loops 001729A0, 00173000; the one-shot 001872C0 and the grenade projectile 0x18B3E0 (em_aim_fire_shots); 0018AF50 (only g79); the flamethrower 00188630 sub-weapon 4 -> 0x80000039 -> 001E3630; the equipment variants 00188C70, 00189330, 00189A20 | equip any sub-weapon from SWITCH and fire (every unit is picked up on the normal route, FULL_RUN_PLAN 3.4) | **Closed** (audit 2026-12-07). Every LOWER U.R.S. unit fires without fault from 19 cards in 15 areas (FIN-C, section 16) and in AREA21 since C12's fix (four cards, section 21); the missile launcher translated, oracle-equal and played equal (m_g50, m_g74: MISSILE, section 20; C13). By oracle (section 8.1): the fire machines and stance loops (test-aim-fire-machines-reference), the one-shot 001872C0 and the launchers' round 0018AF50 (test-aim-fire-shots-, -projectile-reference), the flamethrower burst 001E3630 (test-effect-001E3630-reference), the equipment variants 00188C70 / 00189330 / 00189A20 (test-player-equipment-variants-reference). K4 captured since: every sub-weapon fired at g50's Gunners and equal (sections 36, 42); optional: K15 (the user's own aim) | - | done (K4 made; K15 optional) | FIN-C (done) |
| C06 | **The scopes and sights live** | 001999C0's sights: night vision 001DBD50 (+001DCD40, 001DCF40), delta auto sight 001DBF00 (+001DCFF0), missile sight 001DBE20, tactical advanced 001DC960, 001DB830, 001DB9D0, 001DBCB0, 001DC020, 001DC610 (interceptor), 001DC890; the lock mark 001DD170 / 001DD2F0 / 001DD600; lock acquisition 00199220; 00183B80; 002081A0 | R2 first person with each scope fitted; R1 lock | **Closed** (audit 2026-12-07). The sights, the lock marks and lock acquisition are oracle-proven (section 8.1, weapon_equip 26 / 26: test-sight-reference, -camera-aim-, -aim-fire-reticle-, -render-context-reference; 00199220 and 002081A0 in init_io / draw2d), the five sights' packets exact (port 51b88ae2); all run without fault in every area tried (FIN-C finder), after FIN-C fixed the DELTA auto sight / interceptor lock-mark fail-stop (00199220 -> 001DD170 with a class-2 target in range; section 16). K4 captured since: the five sights' behaviour (section 42) and pixels (0 pixels: sections 65, 68), night vision in a dark room (constructed card, 0 pixels, section 69) | - | done (K4 made) | FIN-C (done) |
| C07 | **AREA11's return visit with the full arsenal** | the AREA11 host's binding table (callbacks it serves); at least the grenade projectile node 0x18B3E0 is absent | AREA17 -> AREA11 entry 3 (story route), then fire a grenade or any weapon whose nodes AREA11's first visit never spawns | **Closed** (audit 2026-12-07). Two real AREA11 fail-stops fixed by FIN-C (section 16: the radar / sight temporary 0x70003620 had no owner on the AREA11 camera; a launcher round's burst 001F1F60 could not read its parent), and 0x18B3E0 joined `k_bindings` (MISSILE, section 20); every unit, sight, the radar and the missile run on the return visit from card g49 (x_* and x_missile_g49 cards, drawn and not) without fault, on the oracle-proven translations of C05 / C06. K5 captured since (FIN-CAPS, sections 36, 42, 72): the units, the sights and hits on the return visit's one hostile, the security gun [4], all equal; a reachable fail-stop found and fixed there (the gun's lifecycle-2 swing after a cut cable, section 72), and the return visit's weather was a port defect, fixed (section 72). Not compared: the return visit's snow pictures (no GS capture there; section 75) | - | done (K5 made; the snow's pixels: section 75) | FIN-C (done) |
| C08 | **Skipping in-engine story scenes with START** | the script host's skip path (spad 3B91 = 2, the fade; AREA_SCRIPT.md "The skip path"), each area's scene scripts; the movie skip 002036E0 is proven | START during any story scene | **Closed** (FIN-SWEEP 2026-12-07, section 35). 87 skippable chains on the disc; the finder skipped scenes from every start card and in the guided chains with no fault, and the sweep's two non-skip faults are fixed (FIN-F 14, FIN-H 15). Played captures equal on every fixture row: AREA20's arrival (k6_g73, 46 / 46 rows; position, facing, health and rand() on 647 rows to control + 600), AREA15's Cindy scene skipped mid-scene (k6_g56, 44 / 44), AREA17's arrival after a LOAD GAME (k6_reload_g46_10b, 45 / 45; position on 300 rows after control); `make test-cutscene-skip` 14 / 14 with the fade step on the original's row. The two one-row differences were the fixture's sampling, not the game: it read the transition substate before step G's 001AEE70 and the facing from the record's in-stage copy (section 35). No skippable scene has a line that waits for CROSS (section 79: the script host's handlers and the message service read no pad; the one untimed line wait, op0C sub 1 with +0x1C set, is used by no script on the disc) | - | done | FIN-F / FIN-SWEEP (done) |
| C09 | **The heavy beast's other states and its grab** | 00141D20 / 00142070 family: 00143AF0, 00144C20, 001450B0, 00145210, 001453C0, 001455A0, 00145850, 00146AF0 (stalk aim test), 00146F80 (ground probe); the grab 0021BED0, 0021BF90, 0021C040 (player reaction 0x3C / 0x3D) | AREA13 group 0x82A230, AREA14 x2: let it close in | **Closed** (audit 2026-12-07). The grab (0021BED0 / 0021BF90 / 0021C040, reaction kind 3), the throw, the beasts' behaviours and the death equal capture d_g43_idle on 2402 ticks (FIN-D, section 12); every listed state but behaviour 7 ran in the finder without fault. Behaviour 7, the jump aside 00144C20 (reachable: section 26's conditions), is oracle-proven (`tools/test_level11_port_reference.py`, the `beh7 144C20` cases; section 8.1) and dispatched live (em_area01_runtime_later.inc); ~60 scripted plays never met its conditions (section 31); FIN-CAPS round 11's constructed fc_k17_g43_lead reached it on the original, equal in the port (section 64). K17 made (constructed, section 64); a played jump aside stays optional | - | done (K17 made, constructed) | FIN-D (done) |
| C10 | **Enemy states no recording reached** | flyer 001383C0: 0013B350, 0013B420, 0013B5B0, 0013B790, 0013B9A0, 001399F0 (no port code: row H1); Gunner 00147390: 0014A0D0, 0014A9A0; large creature 0012E3A0 / 0012E840: 00131510 (state 9), 0012F980, 0012FA50; pods and hives 001BECC0 / 001BF6B0: 001C1500, 001C1570 (FIN-H: translated, bound, oracle-equal; their played capture is K12); the leapers 0013D2D0's other states (00140760, 001408D0, 00140A90, 0013D980 .. 00140440; a fight in AREA03 is unrecorded, AREA15_PORT.md); AREA08 0x824460, 0x824490, 0x824870, 0x8235E0; AREA07 0x823B40; AREA13 0x824060, 0x828F30; AREA19 0x823770, 0x823CA0 | fighting enemies differently from the guided run (it avoided many) | **Closed** (audit 2026-12-07). Played and equal on the original: the flyer's dodge 001399F0, hit, flinch, grab, dive and death 0013B790 / 0013B9A0 (FLYER 17, CREATURES 26); the Gunner's grab, swipe 0014A0D0, other stagger 0014A730 and death through 0014A9A0 (FIN-D 12, LASTSTATES 31, MISSILE m_g50); the leapers' grab and both deaths 001408D0 / 00140A90 (12, 31); the large creature's state 9 00131510 and grab 00130AB0 (CREATURES2 28); the fountain emitter 001C1500 / 001C1570 (oracle and a played load, FIN-H 15). By oracle only (section 8.1): the Gunner's non-lethal 0014A9A0 branch (`tools/test_level16_beast_reference.py`), the large creature's fall 0012FA50 (test_level14 / level8 port references), the AREA07 / 08 / 13 / 19 overlay owners (15 of 16; AREA13's 0x828F30 is an empty contact played on the original, FIN-H). 0012F980 is unreachable on the disc (BOSSES 29; CURIOSITIES 53). K12, K19 and K20 made since (sections 36 / 40, 36, 66; K20 constructed) | - | done (K12 / K19 / K20 made) | FIN-D (done) |
| C11 | **Boss states no recording reached** | Section A boss 0014D260 / 0014D470: 0014D7C0, 0014DC30; Roger on the roof 00133E30 / 00134090: 001348E0 (beam), 00134DC0, 001352E0; Origin (AREA21) 00150190 / 00151770: 001504D0, 00152040; AREA21's cannon [61] 0x828700: 0x828410, 0x828E80, the projectile 0x828F30; the rounds' code pointer 0x825C60; 0x829F10, 0x829F40 (0x8297C0) | another tactic than the guided run's (longer fights, other positions, other weapons) | **Closed** (audit 2026-12-07). Played and equal: Section A's 0014D7C0 and 0014DC30 (CREATURES2 28, BOSSES 29), Roger's beam 001348E0, 00134DC0 and 001352E0 (29), Origin's second form 00152040 (HEAVY 30), the Gatling's overheat (30, L08). By oracle (section 8.1): Origin's 001504D0 (`tools/test_area21_creature_b_reference.py`), the cannon [61] 0x828410 / 0x828E80, its shell 0x828F30 and the rounds' 0x825C60 (`tools/test_area21_overlay_reference.py`). K23 made since (the cannon, placed, section 64; the sink-frame shot 001504D0, constructed, section 69; all equal) | - | done (K23 made) | FIN-D (done) |
| PB1 | AREA11: a round on water fail-stops (D_00275C20 = 0) | the water hit path in the AREA11 host (001E8B90 reading D_00275C20) | fire at the water in the first level | **closed: unreachable in the original's data (lane PORT-BUGS f5fff86f, checked again by the macOS lane round 7, 2026-12-07):** 001E7780 zeroes D_00275C20 at every area load and only AREA00, 01, 04, 06 and 19 set it again; 001E8B90 returns before reading it in AREA16 and AREA21. Every water surface a round can hit (grid attribute 0x5B in the exported grids, placement kind 0x5B in the boot ELF's D_0024D7C0 tables) lies in one of those areas; AREA11's grid has 0x5A, 0x5D and 0x78 only. The subs the census cannot read are not loadable (AREA07 / AREA08 sub 1: L06's closure, section 18), and AREA00 sub 1 is in a setting area. No code stores a kind 0x5B at run time: the decomp's other stores of 0x5B are 001B10B0's animation index (AREA04, 15 and 20 overlays) and 0016A4B0's player state byte. The fail-stop stays (the original would read the EE kernel's memory) | - | `python3 tools/water_surface_census.py` (passes) | macOS lane |
| PB2 | AREA13 east-room VU1 fault (seen in the 2026-10-31 runs, not since) | the chain page's VU1 programs (detail 2: an exponent-255 operand or an EFU zero) | AREA13 east room | **closed: the trigger reproduced, no fault in today's code (macOS lane round 7, 2026-12-07).** The faulting runs were made on 2026-10-31, before 6c116d08 (2026-11-01 15:18), which made an EFU zero (ERCPR of zero or ERLENG of a zero length) in the streak and kind-2 programs drop that one primitive instead of faulting (EM_VU1P_FAULT_OPERAND, the chain page's detail 2; the user's decision, AREA19_PORT.md item 1). a13c_01 with its path edit removed (door [17] missed, as in those runs), drawing on, then 300 s of idle play in the room after the pad's end: one EFU zero in a drop-enabled program at script frame ~438 (a private build that logs each emvup_efu_zero), which the code before 6c116d08 stopped on with exactly that detail; today the primitive is dropped and the run plays on with no fault. Not proven: that the 2026-10-31 fault was this zero (its program and frame were not logged), and the drop itself stays the port's choice, not the original's (no capture holds an EFU result) | - | the run above (scratch tool over `tools/mid_route_beats.py`, `EM_MID_ROUTE_RENDER=1`); lane PORT-BUGS 584333a9 (no fault with drawing on, to the pad's end) | macOS lane |
| PB3 | The replay tool drops a held key for one tick about once per run | the emulator-side replays of the user's takes (decomp `tools/record_original_play.py`) and the original capture tools, not the port's watch_takes / guided_chain | not the game: it blocked verifying the user's thorough run | **closed (decomp 2abe25f4 and port 5b57ffa2, 2026-11-20; checked by the macOS lane round 7):** the source ini bound every [Pad1] input to a keyboard key, and the emulator's host input layer can clear those binds on a host event, writing the controller between the timeline's vsync and the game's read (decomp FULL_RUN_PLAN.md GUIDED-38). The replays and `capture_gs_original.py` / `capture_sound_original.py` now run with no input source and every [Pad1] input unbound, so the timeline is the controller's only writer; guided sessions also check every stop's pad against the hold (`pad_interference`, `pad_strict`) | - | replays of copies of test1 (18,081 vsyncs) and run1 (181,373 vsyncs) exact on the first try with the fix (decomp 2abe25f4) | macOS lane |
| H1 | **The flyer's dodge state 3 had no port code** (FIN-H census fix; it is the dodge dash, not an attack) | 001399F0 (001386E0's +5 == 3), reached from 00139240 when the player is 50..100 units away, faced within 10 degrees, +0xA bit 7 set and the shot timer +0x32 clear | fight a flyer 001383C0 at mid range (AREA01 sub 1, AREA08, AREA13, AREA19) | **Closed** (lane FLYER 2026-11-20, section 17). 001399F0 translated beside 00139240 / 00139E00, bound, oracle-equal (233 / 233 words); played on the original (capture fl_a19c02_dodge: three dodges) and equal in the port on every tick | - | done | FLYER (done) |
| C12 | **AREA21 with the flamethrower unit fitted: the GS frame refused a world frame** (FIN-C finder) | the GS frame model (src/gs/em_gs_world.c barrier_in_span), not game code | fit the flamethrower (LOWER U.R.S. 4) and draw the weapon (R1) in AREA21 (cards g76, g79) | **Closed** (audit 2026-12-07). Not game code: the GS model now ends a span at a worker barrier as a chain, faulting if the chain's STQ grid decision would differ (lane GSSTRIP, section 21); the 8 break frames' local memory equals the GS's unbroken spans (0 words differ), the GPU model identical, the four AREA21 flamethrower cards play to the pad's end drawn and not. Against the original re-capture (AIMVIEW, section 23) the break frames differ only in the constructed card's load classes (poses, panel lights, breath, sea, flare), none in the aim camera, the player or the chain | - | done | GSSTRIP (done) |
| C13 | **The missile launcher's projectile 0018B3E0 has no port code** (FIN-C finder) | 001872C0 (00188630 mode 5) allocates a class-1 record with behaviour 0x18B3E0; 0018B3E0 (byte-matched decomp C, 222 lines): state 0 the model (001C6120(D_0028A56C[0], 0x25), 001CA6E0, 001C6150, 001AF780 per bone, anim_bone_array_setup, bone_init_default_1), the trail 0x80000038, sound 0x5DE, kind by +0xD (D_0081070B); state 1 the flight, the segment 0019A570 / 0019B6C0, the hit 001B41F0 on class-2 kind 1, the matrix and the model draw +0x4C; state 2 the blast 001EFFD0(0x8000006A), sound 0x5DF, D_00810CB6 = 0 | fit the missile launcher (all three parts 0x0C..0x0E, MULTIPLE ATTACHMENT) and fire (Square to sub 5, Circle) | **Closed** (lane MISSILE 2026-11-20, section 20). 0018B3E0 translated (em_aim_fire_missile, the model node em_aim_fire_missile_node), oracle-equal on every reachable word (test-aim-fire-missile-reference: 370 / 370, 1500 cases), bound in every area (AREA11's `k_bindings` row); the finder's missile script flies, strikes, detonates and blasts without a fault in 19 areas, drawn and not; two original captures (m_g50: a Gunner killed by the missile; m_g74: a Square detonation and a timer expiry) equal the port on every missile tick and on the struck creature | - | done (K15 optional) | MISSILE (done) |

## 4. Likely

| ID | What | Original | How a player reaches it | Port status | Effort | How to prove | Lane |
|---|---|---|---|---|---|---|---|
| L01 | The blast reactions | 0021EAD0 (+5 0x12 / 0x13), 0021EF30 (0x14); effect 0x80000023 / 001ED450 | hit requests +0x0F = 7 / 0xA / 0xB: your own grenade or missile close by, an enemy blast | **Closed** (audit 2026-12-07). The three requests +0x0F = 7 / 0xA / 0xB are lethal set-piece deaths (health 0, +5 0x12 / 0x13 / 0x14), not knock-backs; all three equal constructed original captures for 520 ticks to the game over (FIN-B, section 10: l01_blast7 / A / B). Across the boot ELF and all 19 overlays 7 is stored only by 001762E0, 0xA by 001A8970, 0xB by nothing: 0021EF30 is dead code (SLOTS, section 19; CURIOSITIES 49) | - | done | FIN-B (done) |
| L02 | Falls and landings the run never made | 0021E830 (+5 3, the heavy landing reset from 0017C580), 00221FC0 (+5 4), 00222580 (+5 5), 00222AD0 (+5 6), 0021D6C0 -> 00223C70 (+5 0xA), 002202C0 (+5 0xF), 0021E650, 0021C200; 0017C580's running landing at 0x17C744 / 0x17C7F4 | a drop below -104 (tower tops), off ladders and ledges, a running jump into a crevice | **Closed** (audit 2026-12-07). A 150 drop (+5 5, 7, the dead landing 8, the game over) equals capture l02_fall150 for 580 ticks, and the infection death runs 0021E830 equal (FIN-B / FIN-B2, section 10). By oracle (section 8.1, area_logic 20 / 20): the hits on a ladder, hanging and grabbed 00221FC0 / 00222580 / 00222AD0 and 0021E650 (test-player-major2-reference), 0021D6C0 -> 00223C70 and 0021C200 (test-player-reaction-, -stage-workers-reference), 002202C0 (also played: L03); 0017C580's running landing (test-player-fall-reference). K7 since: request 7 on a climbing player played with no write, the drop off the ladder (+5 4, 00221FC0) and the death equal on 1097 ticks (fc_k7k_a02_01_car_ladder, section 69); 00222AD0 (+5 6, a hit while hanging) and 00222580 (+5 5, a hit on AREA14's climbing face) played since, constructed, all ticks equal (fc_k7h_g47_hanghit, fc_k7f_g39_facehit; section 79) | - | done | FIN-B (done) |
| L03 | The ledge latch's other kinds | 0021FB40 / 0021FED0 ran as kind 0 in a19d_15 only; 00220B50, 00220D30, 00221060, 00221630, 002217C0, 00224FE0, 0017FB90 | ledge grabs in other places and directions | **Closed** (audit 2026-12-07). These are the creature grab 0021BF90's kinds, not ledge grabs (FIN-B2): kind 0 (the large creature, with the throw 002202C0; CREATURES2 28), 2 (Gunner), 3 (beast) and 4 (leaper, with the break-free) played and equal (FIN-D 12: d_g50_idle, d_g43_idle, d_g55_mash3), kind 1 (flyer) ran without fault; by oracle (section 8.1): 0021FED0 (+5 0xE, the holder falling; `tools/test_level12_port_reference.py`), 00224FE0 (the knees state) and 0017FB90 (the ladder pose). K20's fall made since (constructed, section 66), and the fall while it holds the player (constructed, fc_k20h_a0800_grabfall, section 79: the player released into +5 0xE, 1799 ticks equal) | - | done | FIN-D (done) |
| L04 | The in-game options' Quit and Load | 0022B420 Yes (r == 3, 001AD140); 0022A650 r == 2 (001AEBA0, 001AF150, 001D2610, the game task to 3 / 5) | SELECT -> Quit -> Yes; SELECT -> Load row -> a slot | **Closed** (audit 2026-12-07). FIN-A2 (section 11): k9b_load_g74 (the options' Load row, its card screen and 600 frames of play) and k9b_quit_g74 (Quit -> Yes -> the title -> LOAD GAME) equal but the frame-index parity; the finder runs both in 11 / 16 areas without fault (FIN-A) | - | done | FIN-A (done) |
| L05 | The radar (UPPER U.R.S.) and the lock marks | 0022E7F0, 0022E630 (from 00197D20 / 001999C0) | fit the U.R.S. cover / radar and look at it | **Closed** (audit 2026-12-07). The radar 0022E7F0 / 0022E630 is oracle-proven (section 8.1, sdk_gs), runs in AREA11 (C07's fix) and 15 other areas without fault (FIN-C), and in AREA21's aim view its rings, blip and arrow equal the original's drawn pixels (AIMVIEW, section 23; constructed card x_flame_g76: no played take fits the radar). The lock marks: C06 | - | done | FIN-C / AIMVIEW (done) |
| L06 | World-texture catalogs for subs and costumes no recording loaded | `em_world_textures_live.c` `supported()`: no catalog for AREA07 sub 1, AREA08 sub 1; the player's packet only for mode <= 2 and costume <= 2 (00200890 takes mode x costume in {0, 1, 2, 3, 0xFF}) | a load into AREA07 / AREA08 with D_00810730[7] / [8] = 1, or a costume value 3 / 0xFF | **Closed** (FIN-E 2026-11-20, section 18): not reachable / folded. No writer selects AREA07 sub 1 or AREA08 sub 1 (D_00810730[7] / [8] take only the subs a load commits; every request into those areas names sub 0, 2 or 3); 00200890 (byte-matched) tests D_00810C60 against 2 and 1 only, and `em_world_textures_live_player_packet` folds any other costume the same way | - | done | FIN-E (done) |
| L07 | Rooms, doors and routes no recording took | every door destination (area, sub, entry) of WORLD_GRAPH section 6; known: AREA11 fan [2]'s second exit to AREA01 sub 1 entry 4, AREA01's third conversation branch (script 0x82A660), AREA19 sub 1 and the parts behind entries 0, 1 / 2, 10, AREA15 sub 1's event (flag 0x23, the forced return), AREA22's room behind door [10] at rest, AREA04 overlay owners that ran on no route (AREA04_PORT.md: 0x823920 .. 0x825310) | exploring, backtracking, another order | **Closed** (FIN-CAPS rounds 14 and 15, sections 72 and 74): all 78 destinations of section 18 compared row for row: 53 played by K13 (sections 42, 45, 51, 64, 66, 69), 13 entered by the guided chain or the user's takes, 12 played in sections 72 and 74 (the last, AREA02 sub 0 entry 0, with `find_compare.py --pad-anchor`); four port defects fixed on the way (section 72: the return visit's weather, the gun's latched miss, its shot's damage; section 74: an owner-moved hip the camera reads). History: **Closed: all 78 rooms compared** (FIN-CAPS round 15, section 74; 1 left after round 14, 78 at the audit 2026-12-07). The door sweep (`tools/fine_door_sweep.py`) entered all 176 destinations from two cards each; its one fault (AREA07 door [15] / AREA18 door [18]: 001F6E80 / 001F6E40) is translated, oracle-proven and bound (FIN-E, section 18). The fan's second exit (g49) and AREA01's third conversation (route_a01 a01_s7) are recorded. Every function those rooms can run is executed by a compared recording or oracle-proven (section 8.1: 188 of 189 never-executed rows proven, the open one 001AC3B0 is the title's; proven since, section 77). Their played comparison is capture K13 (FIN-CAPS) **FIN-CAPS round 14 (section 72): the 78 reconciled, one not compared.** 53 were played by K13 (rounds 4 to 13); of section 46's 25 "code review" destinations, 13 are entered by the guided chain (1463 of 1463 exact) or the user's takes, and the other 12 are played now: 10 all equal (AREA01 sub 0 entries 3, 5, sub 1 entries 0, 5, 8, 9; AREA02 sub 0 entry 4; AREA07 sub 0 entries 9, 10; AREA11 entry 1), AREA02 sub 2 entry 0 equal but one camera word on one tick (a grab's first), AREA02 sub 0 entry 0 reached on the original only (fc_l07i's second door: the replayed pad runs ahead of the port's host-speed load). Three port defects found on the way and fixed (the return visit's weather flags; the gun's latched miss and its shot's damage) **FIN-CAPS round 15 (section 74): the last two closed.** AREA02 sub 0 entry 0 compared with `find_compare.py --pad-anchor` (the pad replay anchored on each area load's end): fc_l07i's second door 1147 ticks all equal from its arrival; fc_l07h's camera word was a port defect (an owner's move of the player's hip between two views did not reach the record the camera reads), fixed: 480 ticks all equal | - | done (K13; sections 72, 74) | FIN-E / FIN-CAPS (done) |
| L08 | The AREA21 cannon and other AREA21 owners in other states | see C11 | AREA21 outside the guided line | **Closed** (audit 2026-12-07). The Gatling's overheat 0x829F10 / 0x829F40 played and equal (h_g77_overheat, 7650 rows; HEAVY, section 30); the cannon [61] 0x828410 / 0x828E80 and its shell 0x828F30 oracle-proven (`tools/test_area21_overlay_reference.py`; section 8.1); the seat is not reached from a card. K23 made since: the cannon mounted from its seat and fired, 12 volleys (placed, fc_k23d_g77_cannon, 2399 ticks equal, section 64), the sink-frame shot (section 69) | - | done (K23 made) | FIN-D (done) |
| L09 | New sound items | SOUND_SECOND_HALF.md 5.x: ~~AREA18 0x7E6 reset late~~ (fixed by lane SOUND-3 2026-12-07: the non-loop end is the source index reaching the length minus 16, from the fork's per-voice end events; section 39), ~~the SFX envelope one sample late~~ (fixed by lane SOUND-5 2026-12-07: it steps before the sample it scales; section 33 step 4) ~~two key-on voices refused at 420286~~ (fixed by lane SOUND-6 2026-12-07: AREA18's 0x15C was missing from the registry, which now holds every global group-1 id; 5.8), AREA17 0x411 on track 0 (explained by lane SOUND-6: the original's same-exchange key-off released four voices because the pair straddled a sample, sub-sample IOP timing the port does not reproduce; 5.8, a user decision), ~~the music refill read phase (5.2)~~ (classed by lane SOUND-7 2026-12-07: the driver's NAX reads come 8-13 samples after its wake, IOP execution time; section 47), ~~the stale D_00281F30 slot 1 (5.3)~~ (fixed by lane SOUND-7: the AREA19 drum's landing cue read the record before the drum stored its landed height; section 47), ~~bank handle 0 vs 0xFFFF (5.4)~~ (fixed by lane SOUND-7), ~~the envelope gaps~~ (measured by lane SOUND-7: slow releases and loop passes equal, no exponential releases), ~~the AREA16 / AREA21 / credits windows~~ (measured by lane SOUND-7 from one continuous run: credits equal, the rest only classed items; section 47), ~~001F9BF0 at a movie's end is not run~~ (fixed by lane SOUND-8 2026-12-07: 00203350's sound prologue 001F9B20 and epilogue 001F9BF0 run at every movie, each movie end's exchange equal to the original's; section 61), ~~one field more after each movie~~ (fixed by lane SOUND-9 2026-12-07: the arming step runs the first wait's exchange and the step after the movie none, every exchange around a movie in the original's field at all eight captured movie ends; the movie player's own 0x46..0x4E and the tail's mute are sent; the movies' remaining length is disc and IOP time, 5 items 11-13; section 70), ~~the IOP's PCM input path (the movies' mono 0x3000 volume, core 1's BVOL 0 and ADMA off at a movie's end, the silent first 6,144 PCM frames)~~ (translated by lane SOUND-10 2026-12-08: commands 0x46..0x4F, the callback 0x580 and the record mixer, and the EE feed; core 1's input equals the original's on 8,848,864 of 8,848,866 samples of the E900 boot, all 8 kept movie ends stop with ADMA off and BVOL 0; 5 item 14; section 73) | everywhere sound plays | **Closed for code; one user decision** (sound lanes SOUND-3 .. SOUND-10, sections 39, 47, 61, 70, 73; every item struck in column 3 is fixed or classed; the mono movie volume is proven at the instruction level only, no mono capture). Waiting on the user: SOUND_SECOND_HALF.md 5.8, AREA17 0x411 (LAUNCHER_OPTIONS.md "A sound's key-on and key-off in one exchange": keep the port's rule, model the IOP's sub-sample timing, or a fixed choice per sound id). Not reproduced by rule: 5 item 13, the movies' disc and IOP time (CLAUDE.md, host-speed disc; the drive switch does not time a movie's stream reads yet, an optional extension). History: no lane item open; 5.8 (AREA17 0x411) is a user decision; 5 item 13 (the movies' disc and IOP time) is not reproduced by default | - | `capture_sound_original.py` windows (decomp build/sndpics) | SOUND (done; 5.8 the user's) |
| PB4 | `EM_SOUND_DUMP` runs fault with a GIF packet fault at 006673BC near g60 row ~1584 | the dump path only (without it g16 is on the row) | a comparison tool, not play; it blocked the AREA16 / AREA21 / credits sound windows | **closed (lane PORT-BUGS bf3c14a8, 2026-11-20):** not the dump: any DUMP variable refuses EM_NO_RENDER, so the run drew the picture, and AREA16's first world frame met 001DB480's water chain (001CAAC0 at a depth slot) whose A+D FRAME_1 the page walk refused; the chain is a slot-0xFFF-shaped pass and is now kept with the frame's passes (`em_rcl_page_pass`). A real fault for any player with the picture on | - | chain g16 with drawing on: g59..g68 on the row, no fault; g16 --until g61 --snd-dump g60:1334-1761: no fault (bf3c14a8; SOUND_SECOND_HALF.md 5.7). Not proven against a capture of the water itself (AREA16 picture: section 7) | macOS lane |
| L10 | GS picture residuals | GS-model residue (since GS-MODEL round 6, section 62: in the 15 pinned dumps only g61_water 400's 10 pixels, a Z start; GS_EXACT.md section 8; lane GS-MODEL); closed: the held face (a04c_00, rows 2180 / 2250), g15:3240 and g16:6150 (section 58, 63), the HEALING clock (section 63), g73:3500's glyph cell and AREA18's pages 0x1CC..0x1E3 (the card start's slot-1 / GS history, section 63) | everywhere | **Closed** (coordinator, 2026-12-08, after GS-MODEL round 7, section 67: every pinned game dump 0 pixels and 0 Z words, every conformance test bit-exact; the far-light read-back's 2 depth decisions were a FIN-SWEEP regression from 525241e2, not GS residue; fixed by FIN-SWEEP round 13, section 71: a frame without a picture now writes the GS model's memory, and the baseline entry is gone). History: **Open** (FIN-SWEEP round 5, 2026-12-07, section 44). **g73:2700 closed**: the 24 pixels were the port's: the drop shadow's silhouette ignored 001C7420's collapsed bone (the player's +0x94, 7 there), fixed; the field now equals the original's own GS stream through the CPU GS model (0 pixels), and the 25 left (max 4) are GS-model residue. **g73:3500's pixel traced**: (199,204) is texel row 20 of a tall glyph cell (001CC8A0 mode 1 writes rows 0..19 of its 32 x 32 upload; the rest of the packet is whatever the slot-1 buffer held), sampled at the text line's last row; the original's leftover byte there is 0x9D, the port's 0; with the port's 43 glyph uploads the original's stream gives the port's field exactly. An original quirk the port reproduces only with byte-identical slot-1 buffer history: kept as this explicit item. **GS-model residue** (the Original profile's display, so a picture difference the player sees; rules not known, GS_EXACT.md section 8): g42:1500 35 pixels, all perspective STQ strips (PRIM 0x03C, 8.2; the one 55 off at 223,75 is a nearest texel across a boundary); g73:2700 25 (22 STQ, 3 UV sprites 8.7 / 8.8); the hubs 4 to 6 each (Gouraud line strips PRIM 0x04A, 8.5, and one Gouraud strip pixel, 8.3). AREA18 pages 0x1CC..0x1E3: AREA14's leftovers, unsampled (round 3). **AREA16's water (001DB480) compared**: three g61 frames with the grid in view, 0 pixels off the replay (5 / 22 / 27 residue; decomp `build/gspics/orig/g61_water`). **Round 6 (section 48):** AREA15 sub 1's snow was compared after all (g13 rows 2600 / 3600 are sub 1: 13 and 11 pixels, max 4 / 2, DRAW_LIST_AUDIT.md section 4); g60's rand word at row 490 was the chain's (the status background started from .data), not the port's. **Round 7 (section 50):** compared with the replay split (the fork's stream from loop top R + 1 is the port's frame R + 2): AREA15 sub 1's class-6 icicles (g13 6000 / 7500 / 7820), the tendrils (AREA04 sub 1 g52 60 / 90, AREA02 sub 2 g51 5040, AREA03 g15 3240) and AREA08's boxes (g16 6145): the port's field equals the replay of the original's stream (0 pixels; g15 3240 1 pixel under the depth-of-field pass), the rest residue. The held face (h_a04c_gs, a new capture with GS dumps): 18,000 to 22,000 pixels off, the port's list, all under the frame's depth-of-field pass (PRIM 0x156 over the copy at TBP 0x2580): **open**, next step in section 50. **Round 8 (section 56):** split at the pass: the pass's eight sprites are the original's and the field is already 18,190 pixels apart before it (port frame 2251 pairs with the replay, FBP 0x38); the differences are effect sprites: 27 of the aura's 66 haze sprites placed elsewhere (the rand reset point of `--capture-rands`; the port's rand() calls are the original's call for call within each frame, new capture h_a04c_rand) and grey sprites and strips only the port draws (open: their drawer, next step in section 56); the particle records D_007709C0 equal (h_a04c_fx). **Round 9 (section 58): the held face, g15:3240 and g16:6150 closed.** Section 56's port-only draws were the Gunner [15]'s beams after `--capture-rands` had set each frame's rand() two frames back; with the port's own stream (the a04c jobs at shift 0) every tick from control equals the original's and port frame 2251 equals the original's stream replayed (0 pixels; 4 off the fork's, max 1: residue). From the title chain, g15:3240 and g16:6150 equal the replays of new dumps of rows 3238 / 6148 (0 pixels); their 15 (max 1) and 4 (max 27, a PRIM 0x03C texel, 8.2) are residue. Left (then): the HEALING clock (STATUS_FIELD.md 3i) and g73:3500's glyph cell (explicit). The status background's constructed writes (g60, g66) were the round-6 card-source defect; plain captures now agree (STATUS_FIELD.md 3i / 3j / 3l). **Lane GS-MODEL (section 49):** the perspective STQ rule settled for most pixels (GS_EXACT.md 4.5: S, T, Q stepped along the row in binary32 blocks); measured by replaying the original's GS stream against the fork's finished buffer, g42 rows 1500 / 1498 28 -> 14 pixels each (the rest the UV sprite passes over the copy buffer at TBP 0x2580, 8.8), g40_costume_close 119 / 161 -> 105 / 133, the hub frames 0 (their 4-6 were measured against loop top R + 2, a buffer still being drawn). **Round 2 (section 52):** STQ sprites take the UV sprite rules from binary32 corner quotients (GS_EXACT.md 3.4; g40_costume_close 632 / 183 -> 14 / 69 pixels), the 8-wide condition is "Q equal", and 8.8 is closed for the game (the depth-of-field passes draw exactly from the original's memory: g42's residue is all before the pass); left: GS_EXACT.md 8.1, 8.2's row start (every in-game pixel left: g42 26 / 15, g61 3 / 2 / 23, g40 14 / 69), 8.3-8.5, 8.7. **Round 3 (section 54):** AREA17's haze frames are 8 / 16 pixels (max 1) against a software-renderer recapture (`fc_l15c_g47_haze_face_sw`); section 53's 38k came from stops read under the hardware renderer. 8.2 narrowed with designed captures (probes 17-19, test part I): the start is exact where the plane's products are, the binary32 block stepping is itself open (p19 rl6 4,956 words); 8.9 new (STQ coordinates of 2^15 texel/16 and more: not reached in game). **Round 4 (section 57):** one in-game harness for every lane (`make test-gs-replay-residue`, tools/gs_replay_residue.py: counts pinned, last writers per pixel); Q-equal STQ triangles take the affine rule (GS_EXACT.md 4.5: U, V in 16.16 fixed point, groups of four; designed captures 11,768 -> 653 words), in game g61_water 400 23 -> 20 and haze +6500 16 -> 14, the rest unchanged (Q-varying triangles: 8.2). **Round 5 (section 60):** every STQ triangle is set up in binary32 (GS_EXACT.md 4.5: factor divisions by a binary32 determinant, a per-half base vertex, stable Y sort, left vertex of a top-tied pair), found with flip probes 20 and 21 (test part J); the conformance tests 736 -> 788 bit-exact (432 -> 52 colour values), the designed STQ sets 653 -> 1 word, in game 178 -> 28 pixels (g42 2 / 3, g61 1 / 0 / 15, g40 2 / 3, g73 0 / 2, haze 0 / 0); left: 6 pixels under 0x03C strips, g61 400's copy-buffer class (8.8), g40's copy fans, g73's UV-strip swap, 8 words in five Q-equal tests. **Round 6 (section 62):** the in-game pixels were not STQ: three rules from the same binary32 setup, the colour and fog row start (GS_EXACT.md 3.2), the triangle edges (3.1: the long edge restarts at the middle vertex's Y; g42_l10b's 55-level pixel) and UV triangles under the affine rule (4.7; g73:3500's "swap"); conformance 788 -> 799 of 906 bit-exact (colour values 52 -> 16; 8.3, 8.4 and 8.7 closed, p7_lvl ct32_3 / small_3 too), in game 28 -> 11 pixels in 15 dumps (the harness reads any FBP: FIN-SWEEP round 9's four dumps pinned, all 0); g61_water 400's 10 are a Z start (a far-vertex sliver, GS_EXACT.md 8.1), not the copy buffer; then the affine rule's half texel comes off the base vertex before the row start's sums (GS_EXACT.md 4.5; the five Q-equal tests' 8 words; flip probe 22's 125 triangles pin W0, lanes and group step) and the short edge restarts at the middle vertex's Y as the long edge does (3.1; g40:2700's last pixel; probe 23's 400 triangles): conformance 803 of 906 (9 colour values, the Gouraud lines), in game 10 pixels in 15 dumps, all g61_water 400's Z; left: that Z (8.1), the Gouraud lines (8.5). **Round 10 (section 63): the non-GS-model items are closed.** The HEALING clock was the pairing (the port's UI+0x20 equals the original's at the paired frame; the latched page's fields c35128..c35130 are 0 pixels off the plain latched capture `c04_cure_latched`, with the capture's rand() words in the chain: tools/finb_chain_rands.py). The held face's row 2180: port frames 2180 / 2181 are 0 pixels off the fork's finished buffers (new job h_a04c_gs2179). g73:3500's byte 0x9D is a leftover written before g73's first row (unchanged at rows 0 / 1500 / 3000 / 3500 in the original's slot-1 buffers; an EVENT-page texture word), so a card-started comparison cannot hold it: the comparison, not the port; AREA18's pages are the same class. **Left: GS-model residue only** (lane GS-MODEL). **GS-MODEL round 7 (section 67): the GS-model residue in game is 0.** Z takes the binary32 STQ setup (binary64 gradients over the binary32 factors, binary32 lane offsets, the block step added once per block, no step along the row when the three Z are equal in binary32; GS_EXACT.md 3.3) and Gouraud lines step colour and F in binary32 per pixel (3.6): conformance 803 -> 906 of 906 bit-exact (1,158 of 1,158 with the repeat capture), g61_water 400's 10 pixels and the 15 dumps' 3,191 Z words -> 0, every far-light Z read-back exact (g75..g77); a held-out designed capture (probe 24) settled the equal-Z rule and three orders, and leaves 3,168 Z32 words one LSB up at one ulp below an integer (GS_EXACT.md 8.1; not drawn by the game, whose Z is 24-bit) | M | `capture_gs_original.py` + `compare_gs_frame.py` (decomp build/gspics) | GS-MODEL (done); FIN-SWEEP (done) |
| L11 | Area-load frame counts against the original | the load chain 001FF080 / 001FFCD0 / the bank transfers | every area load | **Closed** (FIN-E 2026-11-20, section 18: 32 of 32 area loads of chains g16 / g18 / g20 take the original's frame count with the recorded drive timing; FIN-CAPS 2026-12-07, section 36: the whole run g01..g80, 271 of 271 load segments). At host speed (the default) loads are shorter: disc time, the drive switch's business. History: the recorded drive replay is a comparison aid; the per-load frame count against the original is open (watch_takes writes no trace; use guided_chain's) **FIN-E 2026-11-20 (section 18): closed for the area loads.** `tools/fine_load_frames.py` over the chains g16 / g18 / g20 (with the recorded drive timing): 32 of 32 area loads take the original's frame count exactly; at host speed (the default without the drive replay) loads are shorter, as the 2026-09-27 decision allows. The ending's handoff is not equal: row L13 **FIN-CAPS 2026-12-07 (section 36): whole run.** `tools/fine_load_frames.py --takes` over watch_takes' stitched.rec / played.rec (g01..g80, one chain): with the recorded drive timing 271 of 271 load segments take the original's frame count (107 of 107 that change the place), so every code-driven load frame matches; at host speed (no drive or bank replay, drive timing off) the 53 loads reached are all shorter (4849 original frames against 1635; e.g. AREA0B -> AREA01 302 -> 94), the difference being disc time, the drive switch's business (How to prove, then: guided_chain traces over the kept takes.) | - | done (`tools/fine_load_frames.py`, `--takes`) | FIN-E / FIN-CAPS (done) |
| L12 | Stale "not ported" claims to re-check | AREA04_PORT.md "Not translated: 0x824320, 0x8245F0, 0x825510"; AREA13_LATER.md "none of the beasts' callees are bound"; STATUS_HUB.md "DATABASE, SPR4, MAP fault"; STATUS_PAGES.md "passcode pages not translated"; SECOND_HALF_AREAS.md 5 first bullet ("only AREA14 runs there yet") | n/a | **Closed** (FIN-E 2026-11-20, section 18): AREA04_PORT.md, STATUS_HUB.md, STATUS_PAGES.md and SECOND_HALF_AREAS.md corrected against the census; AREA13_LATER.md by FIN-D | - | done | FIN-E (done) |
| L13 | The ending's handoff to the credits, 66 frames short | g80: after the last boss the game task's +A goes 2 -> 3 and the area bytes become 0B 00 00 (chain g20 row 74233 -> 74312) | finishing the game | **Closed** (ENDING 2026-11-20, section 25: not code, the comparison aid read the ending's 50 drawn-nothing frames as a load; the handoff takes 31 / 31; re-verified by FIN-CAPS, section 36: segment 1460 27 / 27 with the drive replay). Module 0x37's reads are disc time (host speed by default). History: the original takes 79 frames from the last row before to the first after, the port 13 even with the recorded drive timing (every area load is equal, L11); the chain resyncs there (EM_START_AT_PHASES) and stays on the row to the end FIN-E (found) **ENDING 2026-11-20 (section 25): closed.** Not code: the comparison aid read the ending's 50 drawn-nothing frames as a load (labels 49 behind), so the drive replay missed module 0x37's two reads (host speed: 10 frames against 28). The aid now counts those frames and anchors the load at its end; every +A / +B step of 001AD740 lands on the take's counter (slot-0 tick log), the handoff takes 31 / 31; module 0x37's reads (busy 6 / 12) are disc time: host speed by default, measured under the drive switch **FIN-CAPS 2026-12-07: re-verified** in the whole-run check (section 36): the handoff segment (segment 1460, L, AREA0B) takes 27 / 27 with the drive replay; nothing left (How to prove, then: which reads or waits the original makes there (the credits' module / movie open; guided take g80's drive table) against the port's; timing unchanged until then.) | - | done | ENDING / FIN-CAPS (done) |
| L14 | Worker slots that no code fills (a lead) | 50 `w_<address>` worker fields the port's translations call or `NEED` but that no source assigns by name (`->w_X =` / `.w_X =`; a name scan, lane FIN-E): 001002E0 0010BAA0 0010BBC0 0010BBE0 0010BC00 0010F8F8 0010F968 00110B80 00110E58 00110F60 001110B0 00119450 001194B8 001195A8 00119870 001199F0 0011A608 0015C1F0 00182B30 00182D70 00183240 00183250 001833F0 00183440 001834E0 001AC3B0 001AC480 001ACA20 001AF8E0 001B0EA0 001B5940 001C1EA0 001CE300 001D0660 001D4750 001D52E0 001D7B30 001D8FD0 001DFE40 001E0DF0 001E2270 001E2280 001F0310 001F9660 001F9CF0 001FCB90 00200360 00200A40 0021B1B0 0021B500 | wherever their caller's arm runs | **Closed** (SLOTS 2026-11-20, section 19). None reachable: 37 are filled positionally (the name scan's false leads), 8 sit in unbuilt files, 5 are dead; `tools/unfilled_slots.py` (`make test-unfilled-slots`, in the sweep) finds 22 slots no host fills, 21 dead (ledger `tools/unfilled_slots.json`) and 001AEDE0 bound as a guard | - | done | SLOTS (done) |
| L15 | AREA17 card g47 drawn: the chain page refuses a GIF packet | the frame's chain page walk (em_chain_page, "GIF packet fault at 0057A5FC (0000004C)", "the page cannot be walked as the original's (at 001CB800)") | EM_START_AT=g47 drawn (not with EM_NO_RENDER), the Roger scene (the player's +4 = 4), about 1000 frames from control | **Closed** (the fault: PAGEWALK, section 22; the pixels: K16, 114,688 of 114,688 pixels equal at all three haze frames with the camera on [58], section 72; the list: the background grid's ERLENG was a port defect, fixed, section 59; the shadow proxies exported in strip order, section 65, and the eleven re-exported `*_shadow.emdl` files section 65 lists are in main's assets/ (all eleven written 2026-12-07 22:44, after that commit; npc2e / npc32 unchanged, as listed)). History: **Closed for the fault; pixels not compared** (audit 2026-12-07). The list was AREA17's creature haze 001E04E0, now filed as a pass of its own (PAGEWALK, section 22); the haze is oracle-proven (section 8.1, test-area17-creature-reference); a headless fail-stop exits with status 1; the drawn sweep plays 201 / 201 cards and the arsenal cards without a fault. Its pixels against the original: capture K16 (FIN-CAPS). FIN-CAPS round 4 (section 42): the haze frames captured, but the ring is out of view there; the pixel proof stays open **FIN-CAPS round 8 (section 53):** the ring is in view (its fans read the copy buffer at the disc's far rim, rows 3..24); fc_l15b_g47_haze_face 6521 ticks equal; the model residue there is class 8.8 (38k pixels, for GS-MODEL); the port differs inside the ring's box by up to 49 levels: open, next the port's stream of those frames **FIN-CAPS round 9 (section 55): the ring and the snow over it are the original's.** The port's own GS stream (EM_GS_STREAM_DIR) of the three haze frames against the original's field 0 (fc_l15b and the software-renderer fc_l15c, the same streams): the same primitive count (28,751 / 28,768 / 28,758), the 706 fans reading TBP 0x2580 identical vertex for vertex (positions, colour, ST, Z); section 53's pairing was two frames early (the dump's field 0 is the list of loop top F + 2). Left in the list: the background grid (001E1E60's VU1 grid, TEX0 0x30C0) ST 1..9 ulps on 4,479 vertices, and 464 untextured triangles into the copy buffer with the same vertices in another order (no pixel effect expected); the pixels are GS-MODEL's (section 54: 8 / 16 px) **FIN-CAPS round 10 (section 59): the grid was a port defect, fixed.** The port's upload (D_00253570 and dmem 0x204..0x207) is the original's: with it, the EFU's ERLENG as 1 / sqrt((x*x + y*y) + z*z) with every step truncated as the VU's (lane products and sums, VSQRT, VDIV) reproduces the original's grid ST on all 1,024 vertices of each of the three fields; the port's old model (1 / sqrt in double, truncated) matched 224. em_vu1_page_programs.h's ERLENG (grid, streak, floor, ripple) and both Python oracles now use the fitted rule. The 982 untextured triangles into FBP 0x12C are the shadow silhouette's proxy mesh (001D9EE0, em_gfx_offscreen.c gsw_silhouette): the original kicks the proxy's strips, the port the EMDL's triangles, which export_native.py stores with the first two vertices swapped on odd strip positions (464 of them); the GS model's triangle setup is order-independent (no pixel effect). Closing it needs the proxy exported in strip order (export_native.py and the native builder's step, then a re-export) **FIN-SWEEP round 11 (section 65): closed.** The shadow proxies are exported in strip order (decomp export_native.py `--strip-order` through export_shadow_proxy.py; the native builder's step_shadow_proxy, ab_mesh_skinned_order), 12 steps re-proven identical (compare_native --python) and re-pinned; with the new files the port's FBP 0x12C triangles at h_a04c_gs2179's frame equal the original's field-0 list vertex for vertex (688 / 688; 358 / 688 before), the field unchanged (0 pixels off the fork's buffer before and after). The eleven new `*_shadow.emdl` files are the user's to install | - | done (K16, section 72) | PAGEWALK / FIN-CAPS / FIN-SWEEP (done) |
| L16 | R1 from a constructed card in AREA21: the camera cut to the aim view one weapon-raise late (lane GSSTRIP, section 21) | the aim camera switch on R1 (0017A970 / 0017AAD0 draw, the camera's aim mode) | R1 from card x_flame_g76 | **Closed, not a port difference** (AIMVIEW 2026-11-20, section 23): the capture pressed every pad row 5 frames early; re-captured, the camera block, +4..+7 and +0x230 equal on all 120 ticks and the aim cut falls on the same frame; a played R1 (g79 row 643, chain g20) equals the original to 114,656..114,679 of 114,688 pixels | - | done | AIMVIEW (done) |
| L17 | The AREA21 radar is not drawn in the aim view (lane GSSTRIP, section 21) | the radar drawers 0022E7F0 / 0022E630 (L05) in AREA21 | radar fitted (CA5 = 6), R1 in AREA21 | **Closed, not a port difference** (AIMVIEW 2026-11-20, section 23): the same 5-frame offset; aligned, the port draws the radar from f116, the original's first radar frame, its rings, blip and arrow equal | - | done | AIMVIEW (done) |
| L18 | The status hub and its pages drawn as the GS field (STATUS_FIELD.md section 5, items 3 and 4) | the hub's 2D layer (em_status_hub_ui) and its models (001AF7C0, 001CB5B0, 001C62C0, 001C6380, 001CB480; 001B0000 on MAP), HEALING 002160B0 with the gauge 00208AD0 / 002082B0, MAP 00208040, DRAW_OTHER, the page transitions | every player opens START | **Closed** (FIN-SWEEP round 5, 2026-12-07, section 44; STATUS_FIELD.md 3i to 3l). Every page and the hub are drawn as the GS field, each compared with an original capture: HEALING 0 pixels (3i), the count-up hub 4 (3j), MAP 0 at three rows (3k), the MAIN hub away from the count-up 5 (decomp `build/gspics/orig/g60_hub`, `g60_hub_bg3860`), a costume's hub 4 (D_00810C60 = 2 in AREA14, chain g40, `g40_hub_costume2b`), the infected glow's frames 6 (001CD520's sprite the list's last primitive, `g60_hub_latched`, the original's rand word seeded): each of those pixels one level, and the port's field equal to the original's own GS stream replayed through the CPU GS model on every one (0 pixels), so they are GS-model residue (row L10). The transitions are frame for frame on the original's: MAP's open and close (3k, `g02_map_open` / `g02_map_close`) and the hub's open, ITEM, its page and the close (3l, `g60_hub_trans`). The GPU fallback for hub frames that drew a glow (walk_glows) is removed. DRAW_OTHER has no live path. Found on the way: writing D_00810C60 or the infected byte inside an area makes the port fail-stop on the player's texture (the original samples leftovers of its own history there). **Round 6 (section 48): no player reaches that fail-stop** (00214570 only turns 1 into 2, and a costume-1 area's packet already covers the blocks costume 2 reads; the infected latch blocks START until its rebind), and the restore 00200970(1) now sends the live packet: a page closed in a costume or while infected left costume 0's texels in the player's first 128 GS blocks (1,123 pixels of the player), a port bug fixed | - | done (STATUS_FIELD.md 3i to 3l; sections 44, 48) | FIN-SWEEP (done) |

## 5. Rare

| ID | What | Original | How a player reaches it | Port status | Effort | How to prove | Lane |
|---|---|---|---|---|---|---|---|
| R01 | New Game+ from the clear save | 001AD740's second-playthrough start (D_0081070A: enemies' HP and damage raised, 50 shells, 30 grenades, 10 napalm ... ; the knife and all-tags bonuses) | LOAD GAME on the clear save (the user's NG+ card `g80_area21_ending/card_end.ps2`) | **Closed** (audit 2026-12-07). FIN-A fixed the clear save's LOAD GAME fault (the AREA11 opening's camera track, em_opening_runtime_begin_loaded); FIN-A2 (section 11) k11_ngplus (a copy of card_end.ps2): the opening, control at the same place and ~5900 ticks of neutral play equal on every tick (position, player state, health, fade, 0x70003B8D) aligned on the opening's fade-in; the original waits 21 frames longer before it (the disc), rand() not reseeded. K11 is that capture (k11_ngplus) | - | done | FIN-A (done) |
| R02 | The kill plane | 0015D460 (y < -200, state 1) | falling out of the world where no floor kills first | **Closed** (FIN-SWEEP 2026-12-07, section 35). 0015D460 and the game over equal the constructed capture r02_kill (FIN-B, section 10) on every compared tick, the height included: the 0.24 FIN-B saw on the entry tick was its aid's poke landing inside the loaded game's placement hold (the cause FIN-B2 found for l02_fall150); poked after the hold (frame end 80) the port moves 0.24 down on the entry tick as the original does, health 0 at +2, the game over at +67 | - | done | FIN-B / FIN-SWEEP (done) |
| R03 | The module loader's bank-set streamer | 00200360 (+8 == 2), from 001FF0D0 | unknown | **Closed, unreachable** (SLOTS 2026-11-20, section 19): its only trigger 001FEFE0 needs script op 0x11 mode 0 / 1; the game's one op 0x11 record is mode 2 (WHOLE_GAME_LEDGER section 7; CURIOSITIES 50) | - | done | SLOTS (done) |
| R04 | SPU2 noise (NON != 0) | the SPU2 voice's noise bit | a sample that sets it | **Closed, unreachable** (FIN-G 2026-11-20, section 24): the NON mask is set only by 00115850 on a tone with flags bit 0x02; none of the 5,771 tones in the 116 banks has it; the refusal stays as the guard | - | done | FIN-G (done) |
| R05 | The area script's sine for large angles | 0011C7B0's branches beyond 0x4016CBE3 | op01 kind 8 (the boot door program 0x24D900's record 0x24DA00) passes the player's facing (-pi..pi) to 0011E2A8 | **Closed** (FIN-F 2026-11-20, section 14): the live script host binds w_0011E2A8 to the full SDK sine (em_sdk_math_original, equal to the original instructions on 202,891 arguments); the -1 beyond 3pi/4 is the oracle's cross-check only | - | done | FIN-F (done) |
| R06 | Fail-stops kept on purpose | 0019DB50's no-span path (AREA03X_PORT.md); a clip lane with exponent 255 (AREA06_PORT.md); ERLENG of zero in the grid / floor / ripple VU1 programs (AREA19_PORT.md 1) | degenerate geometry | **Closed, none reachable** (FIN-G 2026-11-20, section 24): 0019DB50 needs a segment corner to corner of the area's collision box; the clip lane needs a non-finite word no game arithmetic makes; the ERLENG operands never came within 18.8 / 44.3 units of zero over 74,000 captured vertices | - | done | FIN-G (done) |
| R07 | Owners with no static reference | AREA17 0x8235E0, 0x823860 and the group 0x823580 / 0x8236F0 / 0x823800; AREA08 0x8235E0 (no static ref) | unknown | **Closed** (FIN-G 2026-11-20, section 24): AREA17's five owners are unreachable (no record, script, table or code names them); AREA08 0x8235E0 is reachable (script 0x825880 op09) and ported, oracle-tested and bound | - | done | FIN-G (done) |
| R08 | The boot card check's screens | no card 00229C90, full card 0022A020 (the check 0022A460 and its five routines: translated and live since 2026-12-07, SAVE_GAME.md 6.9) | a real card missing or full (the port: no save and under about 88 KiB free on the host volume) | **Closed** (macOS lane round 7, 2026-12-07; port 17edcee4): both screens translated (em_card_00229C90 / em_card_0022A020) and live: drawn through the boot binding's page stream over the boot module 0x28's GS step (byte-equal to the fork's GS memory on both screens), Cross on YES ends the check as on the original | - | `make test-card-screen-reference` (boot group: 400 cases, every callee entry, every branch outcome of the eight routines); `make test-card-check-screens` (both screens live, test inputs EM_TEST_CARD_OUT / EM_TEST_CARD_FREE_KIB); fork captures decomp build/fork_refs/boot_card/nocard and full | macOS lane |
| R09 | Vibration on a real controller | 001B61C0 (proven), the host actuator (`em_gamepad_mac.m`) | vibration on in OPTIONS | **Waiting on the user (a check by hand in the thorough run).** The game side is proven: 001B61C0 requests the recorded small motor on a hit (DAMAGE.md section 2; the dmg runs). Only the host actuator (`em_gamepad_mac.m`, the macOS lane's file) is unproven, and only a person holding a pad can feel it. The run needs: vibration on in OPTIONS, a controller with motors on macOS, a few hits taken; say whether the pad rumbles on each. History: **User / platform, not a code row** (audit 2026-12-07): the game side 001B61C0 is proven (DAMAGE dmg runs); the host actuator (`em_gamepad_mac.m`, the macOS lane's file) can only be felt by hand on a real pad | - | the user, by hand on macOS | user |
| R10 | GPU renderer gaps | AREA21's sea grid list +0x1E8, the DOF pass 001DDE10 | `EM_GPU_RENDERER=1` (Enhanced) | **Deferred by user rule (Enhanced).** Not Original-profile work: the Original profile draws both items in the GS model; only the Enhanced GPU path skips them. History: **Enhanced only; user decision** (audit 2026-12-07): the Original profile draws both in the GS model; the GPU path (EM_GPU_RENDERER=1, Enhanced) skips them. Not Original-profile work | - | n/a | later (Enhanced) |
| R11 | The streak / kind-2 zero-operand primitive | AREA19's VU1 programs (AREA19_PORT.md 1) | AREA19's streak rooms (common, but already handled) | **Waiting on the user's decision** (LAUNCHER_OPTIONS.md "A streak or particle exactly on the camera plane": (a) keep the port's drop of that one primitive, (b) the emulator's IEEE values, (c) measure a real PS2 first, (d) another rule). The port draws (a) today, the orchestrator's choice, not the original's; the user asked (2026-12-07) for it to be explained again, with a picture, at a later checkpoint. History: **User decision** (audit 2026-12-07): dropped by the orchestrator's choice; the user may veto (memory: streak decision open) | - | user decision | user |
| R12 | CURIOSITIES content a player can reach | 22 (AREA01's third conversation branch), 23 (the fan's second exit), 26 (the gun's return visit after a load, "the AREA17 path and a save loaded after it were not traced") | optional content | **Closed** (FIN-SWEEP 2026-12-07, section 35). 23 (the fan's second exit) and 26 (the gun's return visit after a load) are on the guided run and replayed on the row (g49; g18 chain; FIN-E, section 18); 22 (AREA01's third conversation 0x82A660) was captured on the original (route_a01 a01_s7_npc_third_talk) and its skip compared; the unskipped conversation now plays row for row against that capture on the current build (`tools/test_level_smoke_area01.py --side a01_s7`: PASS, 27 live phases, a01_s7's 981 frames, the drive replay serving 373 of 373 reads) | - | done (section 35: the kept capture against the port from start point a01_s7) | FIN-SWEEP (done) |
| R13 | Function-pointer fields not named `w_<address>` that no host fills (a lead) | 23 fields `tools/unfilled_slots.py`'s method finds when widened to every function-pointer field (lane SLOTS, local scratch): EmAimFireReticle / EmAimFireTarget `store`, EmAimFireWorldLive `map`, EmArea00OvlHooks / EmArea01OvlHooks / EmLevel15ParticlesHooks `bytes`, EmArea01CollisionHost `address` / `identity`, EmFaceAttachWorkers `trace`, EmDoorOriginalRuntimeHooks `kickoff` / `script_start` / `script_tick` / `transition`, EmModuleLoaderSdk `upload_001CCB10`, EmStatusRuntimeHooks `module_begin` / `module_ready` / `other_page_tick` / `other_page_render`, EmPlayerMajor5GlideWorkers `crawl` / `drop` / `floor` / `request` / `table32` | where their reader runs | **Closed** (ENDING 2026-11-20, section 25): no door path reads the four door-runtime hooks (only tests call em_door_original_runtime_tick / _load); `tools/unfilled_slots.py` scans every function-pointer field (ledger `tools/unfilled_pointers.json`: 25, 16 boundary + 9 dead, none reachable) | - | done | ENDING (done) |

## 6. Lanes

Every lane of 2026-11-20 has finished and merged (FIN-A .. FIN-H, FLYER, SLOTS, MISSILE, GSSTRIP,
PAGEWALK, AIMVIEW, ENDING, CREATURES, CREATURES2, TITLEFIX, BOSSES, HEAVY, LASTSTATES; their results
are sections 10-31). Lane PORT-BUGS finished at merge 22c62879; its rows PB1-PB4 now belong to the
macOS lane. Owners since 2026-12-07:

| Lane | Rows | Owns (files) |
|---|---|---|
| FIN-SWEEP (branch fin-sweep-2) | the tables of sections 2-5: every C / H / L / R row below that is not listed for another lane; open: none since 2026-12-08 (section 75; L10 closed by section 71, L18 by section 44) | the files each fix needs, outside the two lanes below |
| macOS (branch macos-complete-7) | PB1-PB4, R08, S01, L09, sections 32-34 | memory card and card screens, SPU2, the platform layer |
| FIN-CAPS | section 7 (the short original takes), L11, L13 | capture tools and their comparisons |
| native-assets | none of these rows | src/assetbuild/, tools/setup_assets* |

A port-side fail-stop finder (headless, `EM_NO_RENDER=1` / `EM_START_AT=<start save>` with
scripted input; a state forced for the test is a test aid, never evidence) is still the first
step for any new row.

## 7. Captures to make on the original (short takes for the user)

Each is a short take with `tools/record_original_play.py` (decomp, kept forever),
started from a save state or the user's own card. The thorough run can cover
many of them on purpose; whatever it does not cover is a short separate take.

**Status (lane FIN-CAPS, 2026-12-07; section 36; consolidated 2026-12-08, section 75).** Each row's last cell
starts with its state, the older text kept after "History:". Every K row is closed: captured on the original
(pad only, or constructed with every write listed in the capture; constructed cards are labelled) and played by
the port equal. Parts that no capture has made are marked "optional" with what the user's thorough run (or a lane)
would do; none of them blocks a row.

| K | Take | Proves |
|---|---|---|
| K1 | Die to an enemy in two later areas (e.g. AREA13, AREA19); the game over; the title; LOAD GAME; a slot; 30 s of play | C01, C02; **Closed** (FIN-CAPS): besides FIN-A2's constructed deaths, two deaths to enemies played on the original: fc_k1_g50_death (AREA01 sub 1, the Gunners' swipes and a grab to health 0, the game over; 2969 ticks all equal in the port) and h_g78_deck (AREA21, Origin's second form, section 30); the title, LOAD GAME and the slot are k1b_* (section 11) |
| K2 | Save at the terminals of three later areas (e.g. AREA15, AREA16, AREA21); title; LOAD GAME each | C02, C03; **Closed** (FIN-A3, section 13: AREA15, AREA16, AREA02 saved, card files byte-identical, each load 1802 ticks equal) |
| K3 | Let bugs bite to infection 100; play 60 s infected (drain, music, the status screen); cure at a bed with an MTS vaccine, then once with booster B | C04; **Closed** (FIN-CAPS / FIN-SWEEP, sections 36, 55, 59, 65, 79). Played on the original and equal in the port: the bites to 100, the latch and the drain to the death (fc_k3_a08_bites, 3999 ticks), 80 s latched with the hub open 49 s of it (fc_k3c, 4799 ticks), the infected minute with its seizures and death (fc_k3d, 4055 ticks), booster B taken from HEALING (fc_k3e, 3999 ticks; the status-page module reads served by `--loader-replay`, section 65); the MTS cure is FIN-B2's c04_cure_latched. The area change while latched, with the EE sound state captured (section 79): fc_k3f_a03c03_door24 (card a03c_03, the levels recording's own pad through door 24 into AREA04), the rows equal up to the load and for 371 ticks from the arrival; channel 0's infected cue 0x18 released at the door and restarted on the new area's first frame on the original's counters. History: **Mostly closed** (FIN-CAPS): fc_k3_a08_bites (card a08_00, no constructed byte): AREA08's bugs bite the infection 30 -> 45 -> 85 -> 100 (at +851, +1370, +1740), the latch caps the health at 60 and the bites drain it to the death and the game over; 3999 ticks all equal (health, player state, position, rand, pad; the infection steps on the same ticks); the cure from the latched state is FIN-B2's c04_cure_latched. **Left (user):** booster B as the cure, an area change while latched (cue 24), 60 s of infected play with the status screen: the bites kill a standing player 16 s after the latch, so these want a player who fights the bugs off **FIN-CAPS round 8 (section 53):** fc_k3c_a07_boosterb (a07_00, booster B's count written): 80 s latched, the hub open 49 s of it; **the port differs from +795** (the pad word two ticks after the hub opened while latched, rand() from the close at +886): open, a port difference to trace; booster B not yet used (the menu route needs to wait on the hub bytes) **FIN-CAPS round 9 (section 55): the +795 difference was the comparison, not the port** (the pad script's clock skipped the frames the hub's open / close step no hook, and the status background D_002655A0 was one step behind from the LOAD GAME card screen): with EM_START_AT_FRAMES and the original's background, fc_k3c's 4799 ticks are equal (4 pad words on no-hook frames only). **The infected minute:** fc_k3d_a07_boosterb, 60 s latched play with no hub: the drain, the two seizures (+5 11 / 12) and the death (+5 3 at +3388), 4055 ticks equal. **Booster B used:** fc_k3e_a07_boosterb (the hub opened at +2400, health 8): HEALING's booster B taken (D_00810C86 1 -> 0), health counted up to the latch's 60; every tick equal through +2750, rand() differs in two 18-tick windows of status pages and the reported health during the count-up (the port's trace reads the record's +0x220, the original's capture D_00810858: by design they differ until the commit, em_status_pages_live.c); left: the count-up's D_00810858 in the port's trace, and the two page windows **FIN-CAPS round 10 (section 59): both closed, no port bug.** The port's reload trace reports the counted D_00810858 while 0020CDC0's count-up runs (em_status_runtime_counted_health): fc_k3e's health column equal on all 3999 ticks. The two rand() windows are the status-page module loads (0020CDC0 phase 3 waits on D_00275BD8 for 001FF080's read; 0020A7A0 does not step meanwhile): 22 / 21 frames in the original, 13 / 12 in the port, whose screen-module reads are answered at host speed (the Original profile's disc policy; the drive switch's measured table has no rows for these modules), so the background's layer-1 pulse draws 18 frames early. With the original's background at control (rebuilt from a scout's CREATURES_WATCHW) the rest is equal. Comparison-only next step: add these module reads to the drive switch's MEASURED table or a drive replay **FIN-SWEEP round 11 (section 65): closed.** The two loads' reads recorded on the fork (a scout of fc_k3e with the loader's two log probes, decomp `build/fork_refs/fincaps_loader_bg`, kept; its pad equal to the kept capture's): headers busy 6 and 1 fields, chunks of 49 and 161 sectors busy 3 and 8 (the same header reads take 1 or 6 in the guided takes, so a fixed table row would not be exact). Served by the drive switch's comparison-only replay (`find_compare.py --loader-replay`, every read at the recording's own counter) with the original's background at control (`--status-bg-watch`) on the FINB_POKES build: the rand() windows are gone, all 3999 ticks equal but the one pad word of the hub's opening frame (a no-hook frame, section 55). The Original default stays host speed |
| K4 | From a late save with the full arsenal: equip and fire every weapon and sub-weapon in each stance; R1 lock; R2 with every scope; night vision in a dark room; the radar | C05, C06, L05; **Closed** (FIN-CAPS / FIN-SWEEP, sections 36, 42, 65, 68, 69): every sub-weapon fired at g50's Gunners (899 ticks each, all equal), the five sights with R2 / L1 / L2 and shots (section 42), their pixels (the missile sight 0 pixels, section 65; night vision, DELTA and the interceptor 0 pixels after a port fix, section 68), night vision in a dark room (constructed card x_night_a08_00, 0 pixels at three rows, section 69); the radar is section 23's. History: **Units closed, sights open** (FIN-CAPS): every sub-weapon fired on the original at g50's Gunners from constructed cards and played equal in the port (899 ticks each, all fields): grenade launcher 1 (fc_k19_g50_gl1) and 2 (fc_k4_g50_gl2: 8 rounds), the flamethrower under LOWER 4 (fc_k4_g50_flame) and under the DELTA auto sight (fc_k4_g50_delta: a tank loaded, fuel 100 burning down, up to 8 bursts), the interceptor unit (fc_k4_g50_icpt: 5 rounds), the gun light (fc_k4_g50_light); before them the missile (m_g50 / m_g74) and the shotgun (ls_g50_stagger). **Left:** R2 with each scope, night vision in a dark room and the radar on the original (FIN-C's port finder runs them without fault); the same jobs with an R2 policy would make them **FIN-CAPS round 4 (section 42): the sights played and equal.** R2 / L1 / L2 and shots with each of the five sights (sight_zoom / _night / _delta / _interceptor / _missile) and the units on x_gl1 / x_gl2 / x_delta / x_icpt_g50: the camera block D_008101E0..4F (the zoom word D_00810248 0 -> 1.0 -> 0), the eye / target, the player, position and rand() equal on all 899 ticks of each; the radar was already section 23's. **Left:** night vision in a dark room (it ran in AREA16's bed room) and the four other sights' pixels **FIN-SWEEP round 11 (section 65): the pixels compared.** New jobs fc_k4g_sight_{night,delta,interceptor,missile} (the fc_k4s route, GS rows 100 / 170 / 297 with the GIF stream, software renderer 13; 302 ticks equal in each). The GS model replaying the original's own stream equals the fork's buffer at all twelve rows (0 pixels; the interceptor's r100 / r170 were 2 pixels each, max 1, before GS-MODEL-6's merge, 0 after). **The missile launcher's fields are exact** (port frames R .. R + 2 against the fork's three stops, 0 pixels at all three rows, the shot frame included). Night vision, DELTA and the interceptor: the sight overlays are equal and the frame's list is the original's primitive for primitive (night 6,233 of 6,235), but the original's LOAD GAME of these three cards ends on the other frame index D_00810E80 than the port's (the copy passes read the other buffer), so the scene's glows differ by 105 to 2,668 pixels: the card start's phase, not a port difference (section 65). **Left:** night vision in a dark room (no start card stands in one), and a same-index comparison of the three (a capture whose load ends on the port's index, or a chain from New Game) **FIN-SWEEP round 12 (section 68): the three sights' pixels exact.** Captures fc_k4h_sight_{night,delta,interceptor} (the fc_k4g jobs with two more idle ticks on the card screen, card_idle 62) end the original's LOAD GAME on the port's frame index; the port's fields equal the fork's finished buffers at rows 100 / 170 / 297 of all three (0 pixels; the GS model replaying the original's streams 0 at all nine), 303 ticks equal. The glow colour was a port bug (fixed): the render context's 0015D2F0 read the camera's one-frame-old copy of the player record, so 001D1C50 reset night vision's fog preset one frame early; with the live record every primitive's colour equals the original's list at the nine dumps. **Left:** night vision in a dark room: no kept recording takes the scope (the guided run left AREA08's g[2]; WHOLE_GAME_LEDGER rows 145 / 190), so no route reaches one with it; only a constructed card in AREA08 would **FIN-CAPS round 13 (section 69): night vision in a dark room exact:** the constructed card x_night_a08_00 (AREA08 sub 0, fog from 0 to black at 300, item 0x09 and CA7 = 9), card_idle 62: 462 ticks equal and the port's fields 0 pixels at rows 260, 330 and 457 (night vision on) |
| K5 | K4's tour in AREA11 on the return visit (entry 3) | C07; **Closed** (FIN-CAPS, sections 36, 42, 72): the units and the sights on the return visit, and shots at its one hostile, the security gun [4] (no creature is there): grenade, interceptor, missile and shotgun hits all equal, the flamethrower's no-hit equal; a reachable port fail-stop fixed on the way (the gun's lifecycle-2 swing after a cut cable). History: **FIN-CAPS 2026-12-07: the units played and equal** (section 36: fc_k5b_g49_gl1 / _flame / _icpt / _missile / _shot, constructed cards over g49, AREA11 entry 3): each fires its sub-weapon (a grenade and its blast, the flamethrower's tank and 8 bursts, an interceptor round and its blast, a missile and its blast, a shotgun shell) and the handgun, 899 ticks from control all equal. **Left:** shots at the return visit's creatures (the captures fire at nothing) and the sights (as K4) **FIN-CAPS round 4 (section 42): the sights on g49 played and equal** (fc_k4s_x_gl1_g49 / _x_icpt_g49 / _x_missile_g49: R2 / L1 / L2, shots; the camera block and zoom, 899 ticks each). **Left:** shots at the return visit's creatures **FIN-CAPS round 14 (section 72): closed; one port fail-stop fixed.** AREA11's return visit has no creature: its one hostile is the security gun [4] (lifecycle 4, flag 0x30 0xFF) and its cable [5]. Hits on the gun, constructed cards over g49 placed on the roof: the grenade (+0x36 0x50 and the alert block at +777), the interceptor unit (the same round and hit), the missile (two hits, 0x118) and the shotgun shell (two, 0x19): fc_k5c_g49_gl1 / _icpt / _missile / _shot, 899 ticks each **all equal** with the gun's and cable's records and hits (the placement's own row aside). The flamethrower cannot hit it (its bursts write no damage; the hazard passes 001A9000 / 001A97B0 skip a class-4 record whose +3 is 0x1A: fc_k5c_g49_flame from the yard, no hit, equal). Rounds cannot reach the cable (they end on the pillar's face); the knife at its foot cuts it. **Port bug fixed:** the gun's lifecycle-2 swing (only after a cut, on the return visit) was unbound and faulted at once; bound, fc_k5c_x_cut_g49 (a first-visit cut: the swing every tick, 599 ticks) and fc_k5c_g49_cut (the cut on the return visit) equal |
| K6 | START-skip each story scene of a few areas, including an arrival scene and a scene replayed after a reload | C08; **Closed** (FIN-F, section 14; FIN-SWEEP, section 35: k6_g73, k6_g56 and k6_reload_g46_10b equal on every fixture row). No skippable scene has a line that waits for CROSS (section 79), so there is nothing more to capture. History: **Closed for the skips** (FIN-F, section 14: decomp build/fork_refs/finf/); the one-row residuals listed under C08 stay with that row; a line waiting for CROSS is not captured |
| K7 | Be grabbed by the heavy beast and break free; a grenade blast close by; a fall from a tower top; ladder and ledge falls; ledge grabs in other places | C09, L01, L02, L03; **Closed** (sections 36, 64, 66, 69, 79). Captured and equal: the grab and throw (CREATURES2), the Gunner's grab to +5 0xE (fc_k1_g50_death), a 40-unit drop with its landing (fc_k12_a04c_fountain), a 150 fall (FIN-B's l02_fall150, constructed: the tower-top fall), the jump aside (K17), request 7 on a climbing player with the drop off the ladder +5 4 (00221FC0) and the death (fc_k7k_a02_01_car_ladder, played with no write, 1097 ticks, section 69); "ledge grabs elsewhere" are the creature grab's kinds (L03, closed). The two hit states, constructed (section 79): 00222AD0 (+5 6) from a pending hit written while the player hangs from a ledge (fc_k7h_g47_hanghit, 999 ticks equal) and 00222580 (+5 5) from one written while he climbs AREA14's face (00181180's only caller is the face climb 00168050; fc_k7f_g39_facehit, 1499 ticks equal). History: **Partly closed**: the large creature's grab and throw (CREATURES2), the Gunner's grab ending in +5 0xE and the death (fc_k1_g50_death), the 40-unit drop off AREA04 sub 1's platform with its landing (+5 5 then 8: fc_k12_a04c_fountain, equal); **left (user):** a fall from a tower top, hits on a ladder / while hanging (L02's 00221FC0 / 00222580 / 00222AD0), ledge grabs elsewhere, the jump aside (K17; **closed by FIN-CAPS round 11, section 64**) **FIN-CAPS round 12 (section 66): request 7 on a climbing player not reached** (it is stored only by 001762E0, AREA02's car; three played captures of the car against the player, on the ladder, standing and walking into it, all equal: push / request 0x0C, never 7); the port's 001762E0 body translated (it fail-stopped) and proven by the probe oracle (136 cases) **FIN-CAPS round 13 (section 69): request 7 on a climbing player played, equal; K7's car part closed:** round 12's captures started from a02_02, where the LOAD GAME places the car at its stop (no car ran); from card a02_01 (the switch, then the ladder) the car's hull passes 2.3 units behind the climber: +0x0F 7 (row 950), the drop +5 4 (row 951), health 0; the port equal on all 1097 rows up to the game over's load. **Left (user):** a fall from a tower top, ledge grabs elsewhere, and whichever of L02's 00221FC0 / 00222580 / 00222AD0 no capture has run |
| K8 | Fight each enemy type to death with other weapons; each boss with another tactic | C10, C11, L08; **Closed** (sections 26-31; K17 section 64, K20 section 66, K23 sections 64 and 69). History: **Closed but K17, K20, K23** (sections 26..31 and FIN-CAPS' fc_k19_g50_gl1) |
| K9 | In game: SELECT -> Load -> a slot; SELECT -> Quit -> Yes | L04; **Closed** (FIN-A2, section 11: k9b_load_g74, k9b_quit_g74) |
| K10 | The fan's second exit on the AREA11 return; AREA01's third conversation; doors the guided run skipped | L07, R12 (FIN-E 2026-11-20: the fan's exit and the third conversation are recorded already; see K13); **Closed** (FIN-CAPS adds the last part): the third conversation 0x82A660 played unskipped in the port from card a01_s7 with the original's pad (`mid_route_beats.py a01_s7`, new beat over decomp `build/fork_refs/s87/route_a01/a01_s7_npc_third_talk`, 981 frames): PASS, the end position within 4.0 and the game block D_00810700..D_00810D3F equal to the original's end snapshot (the beat's path steering waits 3 x 31 frames at the NPC, the run's only aid) |
| K11 | (only if NG+ is in scope) LOAD GAME the clear save, 5 minutes | R01; **Closed** (FIN-A2, section 11: k11_ngplus) |
| K12 | AREA04 sub 1 (card a04c_00 or the guided g72 end): shoot each fountain 001BECC0 until it bursts (its +0x34 60 HP); stay near while it erupts | C10's emitter 001C1500 / 001C1570 played, its particles' draw (section 15); **Closed** (FIN-CAPS): fc_k12_a04c_fountain (card a04c_00, the handgun from the floor): fountain [21] struck to 0 at +655 (state 2, the emitter), closed at +865; the port with the capture's rand() words (`find_compare.py --capture-rands 1`) equals [21] on all 2399 ticks; the player parts at +846 by a bug [11] the card's load already runs one step ahead from +13 (a card-start difference, section 36); the particles' GS frame was not captured **FIN-CAPS round 2 (section 40): closed fully.** The player's part at +846 was a port defect, not the card: the port's 0015C420 left out the infected player's node 0x80000048 at an area build; fixed, fc_k12_a04c_fountain plays 2399 ticks all equal with the port's own rand() (no capture words) |
| K13 | The rooms behind doors no take entered (section 18's list, 78 destinations), first AREA07 sub 0 entry 1 and AREA18 entry 1 (the room-list release 001F6E80 / 001F6E40: walk through AREA07's door [15] and AREA18's door [18] and back), AREA22 door [10], AREA19 sub 1 entries 0 / 2 / 3, AREA04 sub 1 entry 5 from AREA20; a few seconds in each room | L07; **Closed** (FIN-CAPS rounds 4-13, sections 42, 45, 46, 51, 64, 66, 69: 53 destinations played and equal, three port defects fixed on the way in rounds 4 and 6; L07's other 25 by the guided chain, the user's takes and sections 72 and 74). History: **Open (user or a later lane)**: no room captured; the route policy (creatures_capture `walk` / `face` / `press` 0x4000) can walk to a door, but AREA07's door [15] from card a07_00 (at (332.6, 239.7, 589.1)) was not reached: the room's creatures knock the player (32 health) back on the way **FIN-CAPS round 2 (section 40):** placed by a position write at door [15] (332.6, 239.7, 589.1) with Use pressed, the original's player takes action +5 0x24 and walks 25 units through, with no area-byte change in 900 ticks; the room move to entry 1 is not reached that way (the door's own trigger needs reading); the 78 rooms stay open **FIN-CAPS round 4 (section 42): AREA07 entries 1, 3 and 4, AREA18 entry 1, AREA19 sub 1 entry 0, each both ways; two port defects fixed.** The door is pool [36] at (420.5, 220, 655.5) (round 2's point was no door); played from a07_00 (walk, Use, back): entries 0 -> 1 -> 2 equal, then the port lacked the room's lights at entry 2 (001F6EB0 read handles nothing filled); fixed, fc_k13c_a07_door6 1499 ticks all equal. AREA18's slider (g44, placed): both room moves on the same ticks. AREA19 sub 1's door id 8 (a19d_00, placed in front of it: the door stands on a floor 10 units above the card's walk): entry 1 -> 0 -> 1, player, position and rand() equal on all 1499 ticks. AREA07 sub 0 entries 3 and 4 (door id 5, played from a07_00): the port kept the player's +0 at 3 after a room move that dropped pending damage (001B07C0's +0 = 1 was never stored); fixed, fc_k13i_a07_door5 1499 ticks equal (the camera block one ulp apart on 6). **FIN-CAPS round 5 (section 45): six more, played with no write, all equal:** AREA02 sub 1 entry 3, AREA03 sub 1 entry 3, AREA08 sub 0 entries 1, 2 and 4, AREA15 entry 2 (AREA15's camera word D_00810234 one ulp apart from the load to the first room move). No class closure (entry-keyed code in ten overlays). **Left:** 65 destinations (section 45's list; each a door step and, where a walk is blocked or a lock gates, a placement or a lock write) **FIN-CAPS round 6 (section 46): both one-ulp camera words were a port defect, fixed** (a game placed at low health started the idle 13 frames late, from a 12-frame blend out of clip 0: 001B07C0's +0x235 never reached the record 0015C420 reads); all 25 kept FIN-CAPS captures the stock build replays now equal or as recorded, fc_k13i and fc_k13k all equal including the whole camera block. The entry-byte reader review for AREA01, 02, 07, 11, 16, 18, 22 is written down (section 46): AREA16 sub 1 entries 2 and 4 are entry-keyed (00191D40) and need their own captures; AREA01 sub 0's slider id 4 sits behind a wall at z about -575 from card a01_05 (two more waypoint scouts stopped there); by section 45's rule the review covers 25 of the 65 (AREA01, 02, 07, 11, AREA16 sub 0 and sub 1 entry 1, AREA22: code, not captures). **Left:** 40 (section 45's list less those 25), AREA16 sub 1 entries 2 and 4 among them **FIN-CAPS round 7 (section 51): nine more played, all equal:** AREA16 sub 1 entries 2 and 4 (00191D40's entry-keyed clamp; rand() equal only under the disc-drive timing switch: the scene's talking face), AREA13 entry 10, and four lock-gated rooms from cards whose lock bit was already set: AREA04 sub 1 entries 3, 4, AREA19 sub 1 entries 2, 3, AREA00 sub 0 entries 3, 4. AREA19 sub 0 entry 12 and sub 1 entry 6 are lift rides (00193EB0, 00196970), not doors. **Left:** 31 (section 51's list) **FIN-CAPS round 11 (section 64): 16 more, all equal** (AREA00 sub 0 entries 1, 2, 11 (11 up to the game over its fall ends in), sub 2 entry 11; AREA03 sub 1 entries 4, 5 after the seal shot; AREA04 sub 0 and sub 1 entries 11, 12; AREA06 sub 1 entries 1, 2; AREA08 sub 3 entry 1; AREA19 sub 0 entries 3, 4, 5), most placed at the door's own spawn point with the lock byte written where gated. **Left:** 15 (section 64's list) **FIN-CAPS round 12 (section 66): played, all equal:** AREA19 sub 0 entry 1, AREA00 sub 1 entry 0 (from AREA01; after the host-speed area load, compared from each side's arrival), AREA21 entries 1, 2, 4, AREA04 sub 1 entry 5 (from AREA20; the same), AREA19 sub 1 entry 6 and sub 0 entry 12 (the two ladders, not lifts: 00196970 / 00193EB0; the same), AREA19 sub 0 entry 7 (placed), AREA08 sub 0 entry 6 (under `--drive`: the arrival's scene), AREA04 sub 0 entry 7 (AREA13's lift; from each arrival), AREA08 sub 0 entry 7 (placed). **Left:** AREA00 sub 0 entries 6, 7 and 12 (section 66: door 3's Use not reached from the placement; entry 12 needs the player on e11's side, whose arrival point has no floor) **FIN-CAPS round 13 (section 69): the last three played, all equal; K13 closed:** entry 12 (placed 4.3 west of slider [58] on a floor, its lock written: 1199 ticks equal), entries 6 and 7 (door [51] with its D_0081075B write: the leaf's middle is its Use point; entry 6 from the south, the barricade broken by melee, entry 7 from the north: 2399 ticks equal); the first approach parted only because the tools send a stick byte 128 as 0x7F (a 48-ring edge), now replayed as sent |
| K14 | AREA19 sub 0 (card a19c_02, the three flyers): kill a flyer (8 hits of the handgun; it dodges a laser at 50..100 units, so shoot it close); let one fall to the floor and vanish | C10's flyer death 0013B790 (the fall) and 0013B9A0 (the free), section 17; **Closed** (CREATURES, section 26: c_a19c02_focus, 8999 ticks equal). History: **Made by lane CREATURES (section 26: c_a19c02_focus); no longer needed from the user** |
| K15 | With the missile launcher fitted (MULTIPLE ATTACHMENT 0x0C..0x0E; Square selects it): fire missiles at enemies in two or three areas, detonate one in flight with Square, let one fly until it ends; once from the AREA11 return visit | C13 / C05 / C07 played with the user's own aim (the constructed captures m_g50 / m_g74 prove the code already; section 20); **Closed by constructed captures** (m_g50 / m_g74, section 20; ls_g55_missile, section 31; fc_k5c_g49_missile, section 72). **Optional, for the user's thorough run:** missiles at enemies in two or three areas, one detonated with Square, one left to fly out. History: **Covered by constructed captures** (m_g50 / m_g74, ls_g55_missile); the user's own aim is welcome in the thorough run, not required |
| K16 | AREA17 (card g47, the Roger scene), stand still until the creature 00133E30 [58] cries (sound 0x84B) and its haze ring grows (001E04E0, about 70 frames): its move 0's phase 1, which the port's own course reached once in 3000 frames and the original's not in 3000 (the move comes every ~430 frames); the player more than 94 units from (340, 270) | L15 (the haze pass, pixel proof); **Closed** (FIN-CAPS round 14, section 72): with the camera on [58] the port's fields at the three haze frames equal the original's (114,688 of 114,688 pixels each); the logic 6521 ticks equal but the constructed heal writes' windows (section 40). History: **Left (user):** fc_k16_g47_idle (card g47, 36000 ticks asked) ended at the player's death to the creature at about +5460 with no haze on either side (the port with a haze probe: 001E04E0 never ran); a player who keeps away from its attacks in the far mode for several thousand frames is needed **FIN-CAPS round 2 (section 40): played.** Constructed fc_k16_g47_heal (health and +0x220 rewritten to 100 every 30 ticks, each write in capture.json): the creature's move 0 phase 1 and the haze 001E04E0 ran six times on the original (414 calls, 69 frames each, from +6463); the port with the same writes: 29,999 ticks equal (player state, position, rand(), [58]'s state and HP every tick) but two 30-tick health windows where a hit shares its tick with a write (the aid's order) and [58]'s +0x414 / +0x418 on +1..+13. **Left:** L15's pixel proof (a GS capture of those frames: capture_gs_original.py with the same writes) **FIN-CAPS round 4 (section 42):** the haze frames' GS memory captured (fc_l15_g47_haze, the same run to the row); the port's fields 85..92 % (the snow, the fire's glow, the player's figure); the creature and its ring are out of the camera's view there. **Left:** the pixel proof with the camera on [58] **FIN-CAPS round 14 (section 72): closed, 0 pixels.** The port (fc_l15b's card, pad and heal writes, the poke build, `--gs --field 0 --gs-add 1`: the counter-keyed dump one frame on, so the compare tool's own pairing, stop 2 in FRAME_1's buffer) against the software-renderer capture fc_l15c_g47_haze_face_sw with the camera on [58] and its ring: **114,688 of 114,688 pixels equal, alpha included, at all three haze frames** (+6480, +6500, +6520); 6521 ticks equal but the heal windows. A card_idle 62 recapture (fc_k16b_g47_haze_face, the load three ticks later) plays the same rows but draws other fields (88 to 91 %): the picture depends on the load's end phase, and the port's load matches the default card screen's |
| K17 | AREA14 (g43, the heavy beasts): let a beast stalk you, then run straight away from it at full stick so that it is within 15 units behind you while you run (it jumps aside: behaviour 7) | C09's 00144C20 (section 26); **Closed (constructed)** (FIN-CAPS round 11, section 64: fc_k17_g43_lead, behaviour 7 at +507, all 2399 ticks equal). **Optional, for the user's thorough run:** a played jump aside (run straight away from a stalking beast in AREA14). History: **still open after lane LASTSTATES** (section 31: the conditions and why ~60 scripted plays missed; a human player, who can see the beast and the ground, is the better bet) **FIN-CAPS round 11 (section 64): closed (constructed).** fc_k17_g43_lead: the player written each tick 29 units ahead of a stalking beast on its heading until his gait is 3, then 12 ahead (section 53's design, every write in capture.json): [17] takes behaviour 7 (00144C20 steps 0 .. 3) at +507; all 2399 ticks equal in the port (both beasts' records, rand(), the camera; the 29 write frames' own position samples aside) |
| K18 | AREA03 / AREA15 leapers: kill a leaper (100 HP; the handgun does 5 a hit) once while it stands and once while it leaps | C10's leaper 001408D0 / 00140A90 (section 26); **Closed** (LASTSTATES, section 31: ls_g55_missile, both deaths equal). **Optional, for the user's thorough run:** a leaper killed with the player's own weapon. History: **done by lane LASTSTATES** (section 31: ls_g55_missile, both played and equal; a kill with your own weapon is still welcome in the thorough run) |
| K19 | AREA01 sub 1 (the Gunners): stagger a Gunner without killing it so that it falls back and gets up (25 damage within 25 ticks, e.g. two shotgun hits, while it is not in its other stagger) | C10's Gunner 0014A9A0, its non-lethal branch (its clip 0x2D and the return to +4 1); **Closed** (FIN-CAPS, section 36: fc_k19_g50_gl1, three non-lethal staggers, all 899 ticks equal; the swipe, the other stagger and the death are section 31's). History: **the swipe 0014A0D0, the other stagger 0014A730 and the death through 0014A9A0 are done** (section 31: ls_g50_swipe, ls_g50_stagger, MISSILE's m_g50). The swipe needs no full health: section 26's D_008104D8 is the infection, and a wall at the player's back makes the Gunner swipe; **Closed** (FIN-CAPS): fc_k19_g50_gl1 (constructed card x_gl1_g50: grenade launcher 1): the rounds (0x2000, 80 damage) send Gunner [13] through 0014A9A0's non-lethal branch three times (250 -> 220 -> 140 -> 60, +4 2 +5 1 steps 0..2, back to +4 1 +5 6), the fourth kills it; 899 ticks all equal (every Gunner's +4 / +5 / +6, HP, position, +0x1F0..+0x27F) |
| K20 | AREA08 / AREA16 / AREA19: lead a large creature (0012E3A0) off a drop of 10 units or more (stand below a ledge it walks to); once while it holds you | C10's 0012FA50 (state 4) and the grab's +5 0xE (0021FED0) (section 28); **Closed (constructed)** (FIN-CAPS round 12, section 66: fc_k20_a0800_fall, all 899 ticks equal; round 17, section 79: fc_k20h_a0800_grabfall, the fall while it holds the player, 1799 ticks equal). History: **Left (user)**: not attempted beyond a look at AREA08 sub 0 (the creatures' floor is flat at 220, boxes only); the drop needs a place where a large creature follows the player off 10 units or more **FIN-CAPS round 11 (section 64): not reached; the condition read:** 001328D0 enters the fall only when none of four downward 15-unit probes finds a floor, the floor is 10 or more below and the vertical speed is below -0.5, so the drop must be deeper than the probes' reach; a constructed form needs a pool-record write field in the poke build **FIN-CAPS round 12 (section 66): closed (constructed):** fc_k20_a0800_fall, [13] written 40 up on a08_00; the fall +5 4 (0012FA50) and its landing; all 899 ticks equal |
| K21 | AREA00 sub 2 (Section A): after the arena's script, keep more than 25 units from the boss for a minute or two (it rolls state 1 or 2 every 180 ticks) | C11's 0014DC30 (section 28); **Closed** (BOSSES, section 29: b_k0102_state2, 2399 ticks equal). History: **done by lane BOSSES** (section 29: b_k0102_state2, played and equal) |
| K22 | AREA21, Origin's second form (00151590): stand on the deck (below y 75) and be 100 or more from it when it turns at the end of its pool (it walks into its z bound 80 / 200, turns, then takes state 2) | C11's 00152040 (section 29); **Closed** (HEAVY, section 30: h_g78_deck, equal on every compared row). History: a LOAD GAME of card g78 has no second form on the deck; **done by lane HEAVY** (section 30: h_g78_deck, played and equal) |
| K23 | AREA21 during phase 1: hit the first form with an x5 round (or a cannon shell) in the last frame of its sink after a knock-under (its sink ends in 001504D0 instead of rising again: section 30 for the one-frame window); use the cannon [61] (pool [59] at (100, 63, 69), east of the deck; mounted with action 0x39; it removes itself 255 frames after phase 2 spawns) | C11's 001504D0, L08's 0x828410 / 0x828E80 / 0x828F30 (sections 29, 30); **Closed** (HEAVY, section 30: the overheat, h_g77_overheat; FIN-CAPS round 11, section 64: the cannon, placed, fc_k23d_g77_cannon; round 13, section 69: the sink-frame shot, constructed, h_g77_sinkshot, all 6650 rows). History: the overheat is **done by lane HEAVY** (section 30: h_g77_overheat); **Left (user)**: unchanged (section 30) **FIN-CAPS round 11 (section 64): the cannon closed (placed):** fc_k23d_g77_cannon, the player placed on the seat point, mounts (+0x1F0 0x39) and fires 12 volleys with turns; all 2399 ticks equal (player, rand(), the cannon's record). **Left:** the shot in the sink's last frame (001504D0) **FIN-CAPS round 12 (section 66): read, not reached:** the end test, the one-tick window and the mailbox timing written down; the shell ends at y < 10 and no Gatling hit landed below y 41.7 while the end tick has the origin at -130 or lower; **left:** a constructed mailbox write branched from take g77 **FIN-CAPS round 13 (section 69): closed (constructed):** h_g77_sinkshot writes a flagged hit (0x8032) into the first form's mailbox between the ticks before its sink's end tick; the sink ends in 001504D0 (+5 1) at row 4740 instead of the rise; the port (chain g20, the branch, the write by the poke build) equal on all 6650 rows and every record sample |
| K24 | AREA19 sub 1: walk into the fire [39] (0x823D10, at about (848, 377, 920)) while it burns, without the status that 0021BB00 tests; once with it | the contact 0x823CA0 (section 8.1): the player's +0xF = 0xC and the burning record 0x80000027 from 001EFE00; **Closed** (lane macos-complete-5: the contact without a status, a played branch take, k24_fire; FIN-CAPS round 11, section 64: with a status (the hard landing), constructed, fc_k24v_a19d00_fall2, all 1499 ticks equal). History: **made by lane macos-complete-5 (2026-12-07), without the status:** a 478-tick pad-only branch take from the guided g11's end (decomp `build/guided_branches/k24_fire/`, its replay exact; per-tick log `k24_log.json`): two contacts with the burning fire at counters 165890 and 166002, the player's +0x1F0 1 (walking: 0021BB00 answers 0) before each, then +0xF = 0xC, the fire's +0x204 60 counting down, the knock-back +0x1F0 = 0x3E and the health 75 to 73 to 71; the port plays g01..g11 plus k24_fire (`watch_takes.py --check --root` over that folder, whose g01..g11 link to the kept takes): 164,521 ticks compared, all on the recording, k24_fire's segments included, its end position (866.86, 370.00, 915.33) the original's (the play log compares position and heading, not the health). **Left:** the contact with a status 0021BB00 answers 1 (one of the kinds it lists at +0x1F0 while touching the fire) **FIN-CAPS round 8 (section 53):** CROSS on the fire's floor is action 6, not a jump (0015EC50 is a ledge drop and there is no ledge there); fc_k24s2_a19d00_leap's four walking contacts all equal (2399 ticks). Next: a ledge in the collision, or a position write above the fire so the player falls into it **FIN-CAPS round 9 (section 55):** written above the fire at 16 and 50 units (fc_k24t / fc_k24u_a19d00_fall): the contact comes the next tick at either height (+0xF 0xC, the knock-back 0x3E) with +0x1F0 still 0, so the fire's volume reaches far above its floor and a fall from above never touches it falling; both runs equal in the port (1499 ticks, `--poke-shift 2`). Next: two writes (high beside the fire, then over it while falling) or a ledge **FIN-CAPS round 11 (section 64): closed (constructed).** A fall is +0x1F0 0x0B (0021BB00 answers 0); 0017C580's hard landing (a drop of 50 or more: +5 8 +6 3, +0x1F0 0x0F) is a status. fc_k24v_a19d00_fall2: written 62 up beside the fire, the hard landing at +905, x written over the fire at +920: no contact effect for 108 ticks while the landing lasts, then the burns at +1028 / +1125 (+0xF 0xC, knock-back, 62 -> 60 -> 58); all 1499 ticks equal in the port |

## 8. Appendix A: ported, never executed by any of the 81 recordings

From decomp `build/census_all/census.json` (class P, `executed` false; port head
860b2442; re-run at cc6c83e0 on 2026-12-07, section 8.1: 189 rows, 001FEFE0 and
00200360 having left as class D, ledger-unreachable). Overlay rows are runtime addresses (link vram + 0x40). `*` marks a
function the census found translated but with no address constant in the port:
several of those are bound through tables keyed by a state number (the +5
states in `em_player_closure_live.c`, for example), so `*` is not a fault, only
"check the binding". Proven another way: the attract demos (001ACA20, 001ACE70,
001B5BC0, 00122BA8, 0016B790; ATTRACT_DEMO.md, WHOLE_GAME_LEDGER), test-title-options (00200A40,
00201290), the main loop's reference test (001AAE40, verified-unbound by
design). Rows of sections 3-5 name the player-reachable groups.

- **AREA06** (1, 64 bytes): 00823B10
- **AREA07** (1, 220 bytes): 00823B40
- **AREA08** (4, 824 bytes): 008235E0, 00824460, 00824490, 00824870
- **AREA13** (2, 132 bytes): 00824060, 00828F30
- **AREA19** (2, 116 bytes): 00823770, 00823CA0
- **AREA21** (6, 2,612 bytes): 00825C60, 00828410*, 00828E80, 00828F30, 00829F10*, 00829F40*
- **boot actor_anim** (19, 6,796 bytes): 00177B80*, 00178440*, 00178620, 0017B420, 0017D040*, 0017D080, 0017E1D0*, 0017FB90, 00180040, 00180200, 00180790, 00183240, 001834E0, 00183B80, 001872C0, 00188180*, 00188C70, 00189330, 00189A20
- **boot anim_runtime** (1, 48 bytes): 001CAF70
- **boot area_logic** (20, 18,688 bytes): 0021C040, 0021C200, 0021D6C0*, 0021E650*, 0021E830*, 0021EAD0, 0021EF30, 0021FB40, 0021FED0, 002202C0, 00220B50, 00220D30, 00221060, 00221630, 002217C0, 00221FC0*, 00222580*, 00222AD0*, 00223C70, 00224FE0
- **boot draw2d** (1, 272 bytes): 002081A0
- **boot entity_logic** (26, 16,496 bytes): 00131510, 001348E0, 00134DC0, 001352E0, 001399F0, 0013B350, 0013B420, 0013B5B0, 0013B790, 0013B9A0, 00143AF0, 00144C20, 001450B0, 00145210, 001453C0, 001455A0, 00145850, 00146AF0, 00146F80, 0014A0D0, 0014A9A0, 0014D7C0, 0014DC30, 001504D0, 00152040, 0015AAF0
- **boot entity_sys** (2, 192 bytes): 001AF150, 001B0BA0
- **boot entity_update** (8, 7,580 bytes): 0016B790*, 0016B8A0*, 00171320, 00171E90, 001723D0, 00172860, 001729A0*, 00173000*
- **boot frame_main** (13, 5,548 bytes): 001AA8D0*, 001AAE40, 001AB430*, 001AB650, 001AB7E0, 001AB9D0, 001ABC60, 001ABE10, 001AC3B0, 001ACA20, 001ACE70, 001AE900*, 001AEA50*
- **boot frame_update** (3, 1,088 bytes): 0015C9D0*, 0015D460*, 001643B0*
- **boot fx_render** (1, 48 bytes): 001F6E80
- **boot hud_objects** (1, 124 bytes): 001ECE70
- **boot init_io** (6, 3,948 bytes): 0018B3E0, 0018CA90, 00191530, 00193660, 00199220, 00199770
- **boot input_io** (2, 220 bytes): 001B5BC0, 001B62A0*
- **boot lowmem** (11, 3,552 bytes): 00101630*, 00101898*, 00110E58*, 00110F60*, 001110B0*, 00111C28, 00114630, 0011DE60*, 00122BA8, 0012F980, 0012FA50
- **boot math_vector** (4, 1,456 bytes): 001B1CE0, 001C1500, 001C1570, 001C2420
- **boot obj_registry** (1, 2,728 bytes): 001D0F20
- **boot render_vif** (1, 152 bytes): 001D3DA0
- **boot save_memcard** (7, 3,716 bytes): 00200A40, 002288A0, 00228B60, 00228C50, 00228C90, 00228EB0, 00229680
- **boot sdk_gs** (2, 1,448 bytes): 0022E630, 0022E7F0
- **boot stream_archive** (1, 296 bytes): 001E7570
- **boot stream_cd** (2, 396 bytes): 001FE7C0, 001FEB00
- **boot stream_music** (2, 220 bytes): 001FA6A0*, 001FA6E0
- **boot ui_menu_lib** (2, 776 bytes): 0020BBE0, 0020BC50
- **boot ui_screens** (8, 3,168 bytes): 00211240, 00211310, 002117D0, 002255C0*, 002267A0, 00226B90, 00226D50, 00227160
- **boot unknown_01** (1, 616 bytes): 001A9480
- **boot unknown_02** (1, 708 bytes): 001B73A0
- **boot unknown_04** (1, 1,156 bytes): 00201290
- **boot weapon_equip** (26, 12,876 bytes): 001DB830, 001DB9D0, 001DBCB0, 001DBD50, 001DBE20, 001DBF00, 001DC020, 001DC610, 001DC890, 001DC960, 001DCD40, 001DCF40, 001DCFF0, 001DD170, 001DD2F0, 001DD600, 001DDB70, 001DEDE0, 001DEDF0, 001DF600, 001DF9D0, 001E00F0, 001E0240, 001E04E0, 001E3620, 001E3630

### 8.1 Proof status (lane macos-complete-4, 2026-12-07; open rows updated by lane macos-complete-5)

**The list at today's head.** The section 9 rule re-run with the decomp's
`tools/game_census.py port` and `report` over port cc6c83e0 (the recordings'
dynamic data unchanged: 81 takes; outputs kept outside the decomp's build tree):
189 rows, the same as the stored census of 2026-11-20 apart from 001FEFE0 and
00200360, class D there (ledger: unreachable) and now struck from the list
above. Two tool fixes made it run: the port's `tools/unfilled_slots.py` now
includes `build/gen` (em_data_root.c's generated include), and the decomp's
`_slots_no_host_fills` must keep only the `w_<address>` keys of that scanner's
`fills` / `reads` (it now returns other function pointers too; the decomp edit is
the orchestrator's, the lane patched it in its wrapper).

**Method.** `tools/appendix_a_oracles.py` runs every reference test that names a
row's address with `tools/oracle_fetch_trace` on PYTHONPATH, which records the
rows' entry addresses each original-instruction interpreter fetches, and lists per
row the passing tests that executed the ORIGINAL entry (an overlay row only in a
test that names it). Whether such a test compares the port's translation of that
row, or runs it as original code on both sides, was then read from each test (a
lane entry, a translation symbol, a case list); the counts below are rows whose
translation a passing test compares while the original's instructions run.

| Group | Rows | Proven by an oracle | Proven otherwise | Open |
|---|---:|---:|---:|---:|
| save_memcard | 7 | 7 (test-save-reference: 002288A0, 00229680; test-load-reference: 00228B60, 00228C50, 00228C90, 00228EB0; test-options-reference and test-title-options: 00200A40) | | 0 |
| weapon_equip | 26 | 26 (test-sight-reference, -camera-aim-, -aim-fire-reticle-, -render-context(-live)-, -area00-hud-, -area17-creature-, -effect-001E3630-reference; 001DEDF0 inside 001DEDE0's translation) | | 0 |
| entity_logic | 26 | 25 | 0015AAF0: an empty function (byte-matched C); its word is compared by test-area01-exitb-reference; contact route added (below) | 0 |
| entity_update | 8 | 8 | | 0 |
| area_logic | 20 | 20 (test-player-reaction-reference among others; 0021D6C0 inside 0021C440's translation, test-player-stage-workers-reference, whose coverage assertion runs every reachable instruction of it) | | 0 |
| AREA06, 07, 08, 13, 19, 21 | 16 | 15 (AREA07's 00823B40 by test-area08-route-reference's AREA07 pass; AREA19's two new, below) | AREA13 00828F30: an empty function, its contact matched on the original (lane FIN-H, card a13c_03) | 0 |
| actor_anim | 19 | 18 (001834E0: test-player-floor-reference's major5 cases; 00188180: the crawl node 00188340's kind-0 step, test-level9-port-reference's `crawl 188340 0 ...` cases) | 00183240: an empty function (byte-matched C); the original's dispatch to it is compared by test-player-floor-reference | 0 |
| frame_main | 13 | 10 (001AB9D0, 001ABC60, 001ABE10 and 001AB650: test-boot-screens-reference, below; 001AC3B0: its part 4, section 77) | 001ACA20, 001ACE70 (the attract demos); 001AB430 (the original's stores against the port's and the fork's boot RAM, test-boot-screens-reference, below) | 0 |
| frame_update | 3 | 3 (0015C9D0: test-player-stage-workers-reference's 119 direct cases; 0015D460: test-player-floor-reference's stage cases) | | 0 |
| lowmem | 11 | 5 (00101630 and 00101898 in test-gs-blocks-reference's 001D0F20 run and pieces; 0011DE60 in test-sdk-math-original-reference) | 00122BA8 (attract demos); 00114630 (the host card boundary em_memcard, test-memcard-host); 00111C28 (the disc's file search: its answers equal the original's in every capture, below); 00110E58, 00110F60, 001110B0 (the pad server's boundary, not reachable in the port, below) | 0 |
| init_io, input_io, ui_screens, ui_menu_lib, draw2d, sdk_gs, stream_cd, stream_archive, hud_objects, fx_render, unknown_01, unknown_04 | 28 | 28 | | 0 |
| math_vector, entity_sys | 6 | 6 (001AF150: test-options-reference with EM_TEST_FULL=1; 001B1CE0: test-actor-collision-reference's list sweep, new, past the 0x40 cap) | | 0 |
| stream_music, obj_registry, render_vif, anim_runtime, unknown_02 | 6 | 5 (001FA6A0, 001FA6E0: test-iop-stream's EE oracle; 001D0F20: test-gs-blocks-reference A; 001D3DA0: test-owner-draw-reference F; 001B73A0: test-area-script-reference's op19 scenarios) | 001CAF70: no code gives an owner kind 6 (below) | 0 |
| **All** | **189** | **175** | **13** | **1** |

Quick mode throughout, except `make test-memcard-host` and
test-options-reference, test-player-stage-workers-, -player-floor-,
-main-loop-and-gap-, -owner-services-, -startup-load-gaps- and
-scene-frame-reference, which were also run with EM_TEST_FULL=1, and passed. One test
fails under the tracer (test_area01_render_reference's fault cases inspect the fetch
path); it passes untraced. test-startup-load-gaps-reference's full mode failed on its
own assumption: it expected AREA11's overlay-init words in every route capture, but
15_level_exit holds AREA01's. The check now applies while AREA11 is resident.

**Fixed by this lane** (each a fault a player could hit):

- **Touching AREA19's fire stopped the game.** 0x823D10 stores +0x34 = 0x823CA0
  and 0x823780 stores 0x823770; the contact pass 001A8660 calls a record's +0x34
  when the player touches it, and the port had no route for either ("a +0x34
  contact ... with no binding"). Both are translated (em_level13_port_area19.c,
  byte-matched C: the burning reaction 0x80000027 through 0021BB00 / 001EFE00; an
  empty function), checked by test-level13-port-reference (cases `ov 823CA0 ...`,
  `ov 823770`; two mutants fail), dispatched by em_area01_runtime_a19.inc and
  accepted by area01_contact in AREA19 (LEVEL13_PORT.md). The live contact was
  captured on the fork and played by the port, equal (section 7, K24, lane
  macos-complete-5).
- **0015AB00's record** stores +0x34 = 0x15AAF0, an empty function, which
  area01_contact did not accept: now it returns at once there.
- **The memory card on the host** (the player situations of the save_memcard
  rows). A host disk or permission failure on a card command fail-stopped the
  game; it now completes the command with a failing result, so the original's own
  failure path runs (SAVE_GAME.md section 5, "Host failures"; test-memcard-host
  runs the ORIGINAL save writer and load enumeration over it). Card full: the free
  count is the host volume's when lower than 8000 KiB, so the original's
  "not enough space" screen 00226B90 shows (test-card-screen-reference's "card too
  full"). Corrupt: a changed slot byte, a missing icon.sys, an unreadable slot file
  or an incomplete directory make the original reject the card (line 0x28; no
  fault). Unformatted and missing: not reachable on the host card (its format word
  is 1; the boot makes both folders); the fresh-card mode replays the fork's
  unformatted cards (SAVE_GAME.md 6.2); a card folder removed during play is a
  card taken out (2026-12-07): the fork measured the no-card answers with its card
  re-seat (GetInfo -11 and zero words, GetDir -12, the card back -1 once; decomp
  build/fork_refs/card_missing), em_memcard answers them instead of a fail-stop and
  test-memcard-host runs the original save writer and load enumeration over a
  removed folder (both take their error path) and the card put back (SAVE_GAME.md
  5, "A card taken out"). Overwrite: a save into
  an existing directory and over a saved slot, test-save-reference, the
  test-memcard-host round trips and lane FIN-A3's K2 captures (byte-identical
  cards).

**The `*` rows.** A `*` row is translated with no address constant: the
translation is called directly by its caller's translation. Of the 34 `*` rows,
001AB430 is open; 00110E58, 00110F60 and 001110B0 are the pad server's boundary,
answered from a fork measurement since 2026-12-07 (below); every other is proven above.

**The open rows, round 5 (lane macos-complete-5, 2026-12-07).** In the tests that
named them these rows were hooks or workers, a scripted stand-in on both sides. Now:

- **001AB9D0, 001ABC60, 001ABE10** (the boot's card check screen and three logos):
  `make test-boot-screens-reference` runs the ORIGINAL boot task 001AB7E0 from its
  step 1 frame by frame, every callee hooked (the fades, the screen-module load
  001FF080, the card check 0022A460 and its draws, the logo draw 001ABF90, the bank
  loads 001FF1E0, the audio levels, the hand-off 001AB790), against em_startup's
  boot flow on the same scripted inputs (the fade state, the loader's busy flag, the
  card check's answer): the calls with their arguments, the screen drawn and the
  logo countdowns, every frame to the hand-off (quick: one script, 986 frames;
  EM_TEST_FULL=1: 18 scripts, 17,166 frames; three mutants of em_startup, a module id, a fade speed and a countdown, fail it).
  It found three frames where em_startup's screen differed from the original's draw
  (the card screen one frame early after the module load, not on the frame its
  check ends, and logo C one frame late at step 5); em_startup now follows the
  original. **The card check screen (lane macos-complete-6, 2026-12-07):** its
  picture is black on the original: fork captures from power-on
  (`tools/boot_card_capture.py`, decomp `build/fork_refs/boot_card/one` and `two`)
  show every displayed field through 001AB9D0 state 3 as the same opaque black
  field, with one card and with two, so the port's black frame is the original's
  (the render heads 001D1C50 / 001D1EA0 / 001D1EF0 draw nothing visible there).
  The check itself, 0022A460 and its five routines, is translated and live, once a
  frame as the original (SAVE_GAME.md 6.9; `make test-card-screen-reference`, boot
  group): the screen now lasts the code's 13 or 14 calls at host speed instead of
  one, and the record D_00810040 keeps the check's last state. Its no-card and
  cards-full screens stay untranslated (row R08).
- **001AB650** (the task table's reset): the same test runs the original over random
  records and compares every byte of the three records with em_task_init's (and
  nothing else in RAM is written).
- **00111C28** (the disc's file search, an IOP RPC): the port answers it from the
  exported directory (em_iop_stream's search_file); test-iop-stream-reference's
  capture evidence compares its answers, the stream start sectors D_00282188 /
  D_0028218C, with every captured original image.
- **00110E58, 00110F60, 001110B0** (libpad's mode queries, main-mode set and actuator
  alignment, RPCs to the IOP's pad server): reached when the Mac's controller is pulled
  out and put back (lane macos-complete-6, 2026-12-07). Measured on the fork
  (`tools/pad_pull_capture.py`, decomp `build/fork_refs/pad_pull/`; the fork has no
  unplug command, so the pad's absence is `[Pad1] Type=None` on a state launch, and its
  return a launch of that run's last frame with the pad configured): pulled out, the
  state word D_00810E4C answers 6 once, 7 for ten frames, then 0, and 001B5F40 resets
  its phases (the reads stop, the outputs zero); put back, 0 for 52 frames, then the
  negotiation with busy frames (state 5) between: the current id 4 (a fresh pad is
  digital), the main-mode set, phase 1, then 0 with the actuator flag, the id 7, the
  actuator alignment, phase 2, phase 4 and the reads (88 frames in all). em_frame.c
  answers the same at host speed: 0 from the frame the controller detaches, and on the
  next attachment (or the first mapped key: the keyboard takes over) state 6 and the
  same answers with no busy or detection frames, so the phases run 0, 1, 0, 2, 4 on
  four frames (`make test-frame-input`). Two answers the block does not show are not
  measured: the extended id (00110E58 mode 2; 0, which keeps the id) and the mode
  table's count (mode 4; 2, only its nonzero is tested). `FIDELITY_FEATURES.md` "A
  controller pulled out".
- **001CAF70** (model kind 6's draw method): no code gives an owner kind 6.
  `tools/scan_model_kinds.py` reads the boot ELF and the 19 overlays (read only) for
  every call of the kind setters 001CA5E0 / 001CA5F0 and the kind each passes: kinds
  1, 2, 5, 7, 8, 10 (001CA5E0) and 3, 9, 11, 12 (001CA5F0), and two calls whose kind is
  set before a branch, kind 0 in their decomp C (001437E0, 001455A0); 001CA6E0 passes
  0. No word holds a setter's address or 001CAF70, and 001CAF70's address is formed
  only inside 001CA5F0's own table. So em_area01_model_draw's missing kind-6 arm is
  unreachable on the disc; nothing to write.
- **001AB430** (the boot's reset; lane macos-complete-6, 2026-12-07):
  `make test-boot-screens-reference` runs the ORIGINAL 001AB430 over the ELF image with
  every byte it may store poisoned first (0010C648 and 001FC9B0 hooked, each called
  once) and allows no store but its own: the settings D_00810118..23 equal to
  em_scene_settings_001AB430's, the resource table's 0xAF words zero but D_0028A734 =
  0xB00000, D_00810E80, D_00821058, D_00275C78 and the scratchpad's 0x70003B90 /
  0x70003B64 zero, the fade and letterbox blocks and the fade state (001AEA50,
  test-fade-packets-reference's), its stack; then the fork's RAM at the boot's card
  check (decomp `build/fork_refs/boot_card/snap`) holds the same twelve settings bytes
  (a mutant of em_scene_settings fails it). The table's words are the resource table
  exporters' (they start from the disc's loads, not from this reset); the counters and
  flags start at zero by construction. The row stays `*`: no native function of its
  own.
- **001AC3B0** (the title flow's teardown before the intro movie; compared with a
  capture, 2026-12-07): the fork from power-on (`tools/boot_card_capture.py title`,
  decomp `build/fork_refs/boot_card/title`, the three task slots, D_00821058,
  D_00275C78 and D_00282157 every tick) runs 001AC070 step 1's four states on four
  consecutive ticks (the read phase already 0, so state 1 requests the movie at once),
  the E900 movie inside the request's tick (the main loop's blocking movie call: the
  request is never seen at a tick boundary), and 001AC070 step 2 on the third tick
  after the request. Counted from logo C's countdown (001AB7E0 step 4 state 1) the
  stop comes at +368, the request at +369, step 2 at +372; the port's newgame-control
  boot gives the same (its screen lines: logo C at engine frame 758, the movie's
  request tick 1127; movie_tick's code puts the stop one tick before it and the menu's
  state 0 three ticks after). Not
  an instruction oracle; the first drawn title frame was not compared (the capture
  keeps no fields past the card check). **Proven since (FIN-CAPS round 16, section
  77):** `make test-boot-screens-reference` part 4 runs 001AC070 with the original's
  001AC3B0 under the frame machine's movie phase (the movie request played inside its
  tick, as the main loop's movie step does) against the translation, with the read
  phase D_00282157 held 0, 1, 3 or 17 ticks: the calls, the movie byte D_00821058,
  the selector D_00275C78 and the task slots equal on every tick. It found the
  translation did not wait for D_00282157 (state 1 requested the movie at once);
  em_startup now waits as the original does. The title's first drawn field is
  compared in section 77 (not GS-exact: the port draws a composed picture).

The tracer does not see every interpreter: test-gs-blocks-, test-iop-stream-,
test-area-script-, test-owner-draw-, test-sdk-math-original-,
test-player-stage-workers-, test-player-floor- and test-level9-port-reference's are
not seen. Those rows were settled by reading the tests: their lane entries, direct
cases and coverage assertions.

Next: none for the rows. 001AC3B0 is oracle-proven (section 77); the title's drawn
field was a GS item, not a row, and is closed (section 78: the title is drawn through
the GS model, every captured field 0 pixels).

## 9. Re-running this list

The never-executed set is a query over the census, native arm64 macOS, decomp
root (after `tools/game_census.py port` / `report` for a newer port head; after
`dynamic --takes <new>` when a new recording, such as the user's thorough run,
is kept):

```
python3 -c "import json; d=json.load(open('build/census_all/census.json'))['rows']; \
print('\n'.join(k for k,r in sorted(d.items()) if r['cls']=='P' and not r['executed']))"
```

Which take ran a function: the `hits` lists of
`build/census_all/dynamic/<take>/coverage.json` (integer entry addresses per
600-vsync chunk). Once the user's thorough run is kept, run `dynamic` over its
takes and strike every row of sections 3-5 whose functions it executed.

## 10. Lane FIN-B results (2026-11-20)

Port-side fail-stop finder: a private build with `tools/finb_poke.patch` (FINB_POKES: vitals,
the player's height, record bytes written at a frame end; a test aid, never committed into src/)
from card g66 (AREA16 sub 1, the bed room, no enemies) with a neutral pad, and the guided chain
g16 to g66 for the cure. Nothing faulted: the latch, the drain to death by infection, the death
and game over, the status hub opened while latched (rendered and EM_NO_RENDER), the kill plane,
the three blast requests and a 150 drop.

Original side: **constructed captures** (labelled: the same writes on the fork, from the kept
take g66_area16_bed's start state, each written byte in `capture.json`), decomp
`build/fork_refs/finb/<job>/` (kept): `tools/finb_constructed_capture.py`, compared with
`tools/finb_compare_capture.py` aligned on the event (health, infection, height and the frame
machine per tick; PC tables for the functions named in C04 / L01 / L02 / R02).

| Job | Writes (tick 30, or 3) | Ticks compared | Result |
|---|---|---:|---|
| c04_drain_death | +0x220 = 11, D_00810858 = 11, +0x22C = 60 | 2400 | equal: 0021C270 latch, 0021E490 (+5 2) 130 ticks, drains at +430 / +670 / ... (001F0060, 001E7570), the death at +1631 through 0021E830 / 0021D2E0, game over at +2118 |
| c04_drain_low | the same with 39 | 1100 | equal; 0015C9D0 not entered on either side (+0x235 bit 0 was already set from the card's 25) |
| c04_cure_latched | +0x22C = 60 at g66 row 3, the take's pad | 3259 | equal after FIN-B2 (below): the drift FIN-B saw at +146 was the comparison aid; with the constructed run's own rand() words the port follows it to the bed, the latch clear (0015C750) and the heal; one port fault fixed (+0x234 re-latched at the heal) |
| l01_blast7 / B / A | +0 = 3, +0x0F = 7 / 0xB / 0xA, +0x224, +0x78 / +0x7C = 1 | 520 each | equal: health 0, +5 0x12 / 0x14 / 0x13, sub-states to 8, game over at +393 |
| r02_kill | +0xA4 / +0xB4 = -250 | 520 | equal but the height: the original's entry tick moves 0.24 down (0015D460 from +1, health 0 at +2, game over at +67 in both). **FIN-SWEEP 2026-12-07: equal, the height too**, poked after the loaded game's placement hold (section 35) |
| l02_fall150 | +0xA4 / +0xB4 = 250 | 580 | equal after FIN-B2 (below): +5 5 at +4, 7 at +75, the landing 8 at +91 (death 0021D2E0), game over at +277; FIN-B's "hover" was its aid poking inside the loaded game's placement hold |

### FIN-B2 (2026-11-20): the two open divergences

Port aid: the private build's `tools/finb_poke.patch`, plus (scratch only) a per-frame-end dump of
the whole player record and D_00810706/707; port scratch `build/finb2/`. Original side: FIN-B's kept
captures (decomp `build/fork_refs/finb/`), no new capture needed.

- **L02 l02_fall150: a test-aid artefact, no port fault.** The original's write lands mid-play (the
  take's start state); the port's poke at frame end 30 after a LOAD GAME of card g66 landed inside the
  loaded game's placement hold (the stage holds the player for ~35 frames after control: +4/+5 stay
  1/0, the height stays where the poke put it), so its fall started ~35 frames late. Poked at frame end
  80 (after the hold) the port equals the capture tick by tick for 580 ticks: x, y, z, health,
  infection, +4..+6 and the record's head bytes (but +0x0A / +0x0D, stale bytes the take's start
  state carries and a LOAD GAME clears; no stage reads them here). The +0xA4 / +0xB4 inputs are
  the same state on both sides: 0015BCF0 copies +A0 over +B0 at its start, so the original's +B4
  write is overwritten and only +A4 (the port's g.pos[1]) counts. After the game over the frame
  machine's steps match in length (ta 3: 240 / 239 frames, ta 4: 64 / 64) but the game-over
  module's load is 12 frames shorter in the port (the disc answers at host speed, allowed).
- **C04 c04_cure_latched: the comparison aid, then one real port fault (fixed).** The constructed
  original run draws a different rand() stream from the tick after its write (the latch reaction
  draws), while `tools/guided_chain.py` re-seeds the port every row from the unconstructed take g66:
  the port's walk then left the original's (+146 / +294). With the capture's own rand() words in
  EM_START_AT_RANDS (scratch `build/finb2/c04_constructed.rands`) the port equals the capture for all
  3259 rows of g66 (position within 0.01, health, infection, the per-frame rand() draw count; one
  rand() row at 2888 inside the status page, which the unconstructed chain shows too), through the
  MTS at the bed (0015C750 clears +0x234 at row 2822) and the heal. Under it the record bytes showed
  the fault: at the heal (row 3245, the HEALING page's 0015C700 caller) the port set +0x234 = 1
  again, and 0015CF90 then set D_00810707 = 1 (the original: both 0). Cause: the page's caller
  re-publishes the record's vitals from the port's mirrors (player_states_vitals_publish), and
  g.pd_infected was still the latch's 1 because 0015C750 ran in a status-page frame with no player
  stage after it. Fix: em_player_closure_live_0015C750 and player_pose_0015C700 refresh g.pd_infected
  / g.pd_low from the record (player_states_vitals_latch_sync); the same stale mirror also fed the
  pages' D_008104E4 and the infected music's cue between the MTS and the next stage. After the fix
  the latch bytes, D_00810706/707 and +4..+6 equal the capture on every row but two single-row
  sampling offsets at status-page transitions (2823, 3245).

Captures the user's thorough run should still include: a cure from the latched state (bed + MTS
and booster B), an area change while latched (cue 24), a fall from a tower top, being hit on a
ladder / while hanging / while grabbed, ledge grabs in other places and directions.

## 11. Lane FIN-A2 results (2026-11-20)

Original captures (Claude driving the fork, hidden; kept in decomp `build/fork_refs/fina2/<job>/`,
`capture.json` lists every memory write): `tools/fina2_capture.py` boots the fork state
slot01_title with a card image holding exactly the save the port's `EM_START_AT=<card>` loads
(`tools/ps2_card.py` over `build/start_saves/<card>/slot1`) and plays the port fixture's
closed-loop policy (the boot title's LOAD GAME, the card screen's slot-0 Yes, then per job the
forced death of `EM_START_AT_RELOAD` (**constructed**: the pending damage +0x224 = 1000.0, the
port aid's own write), the options' rows of `EM_START_AT_MENU`, or plain play). The port runs the
same job with `EM_RELOAD_TRACE` (docs/STARTUP.md); `tools/fina2_compare.py` cuts both at the same
events (the load's rand() reseed L1, the death D, the title T, the card screen S, the second
control L2) and compares every tick of each segment (health, the player's +0 / +4 / +5, position,
rand(), area, task bytes, fade, pad, frame-index parity) and the loaded progress blocks.

| Job | What | Result |
|---|---|---|
| k1b_g63 | AREA16 sub 1 (card g63): load, kill at 61 free frames, death, game over, title, LOAD GAME, 1800 ticks | **equal**: L1 63 ticks, D 701 ticks (rand() too), the card screen 335 of 336 rand rows, L2 1802 ticks (seeded): only the +0 / +4 frame below; the blocks equal but D_00810750 (one frame) |
| k1b_g42 | AREA18 arrival slide (card g42), the death on the slide at 31 free frames | **equal**: L1 656 ticks (the slide, the death on it, the game over) with position and health equal on every tick, rand() to the game over screen's disc read; L2 1802 ticks equal |
| k1_g74 | AREA20 arrival (card g74), kill at 60 (one frame early against the port: the aid's count) | the death to the title equal with rand() one row shifted (299 of 300); L2 seeded equal 629 ticks, then the clock-dependent paths part (the kill frame's offset moves 0x70003B68) |
| c02_hold_g74 | g74 with UP held from the card screen's end | rand-aligned, the first moving frame and every position to the release equal |
| k9b_quit_g74 | AREA20: SELECT, Up, CROSS, Right, CROSS (Quit, Yes) at the port's frames, the title, LOAD GAME, 600 ticks | **equal**: L1 677 ticks (the options screen, the Quit, the fade; rand() 676 of 677), L2 602 ticks (seeded) |
| k9b_load_g74 | AREA20: SELECT, Up x3, CROSS (the Load row), the card screen, slot 0 Yes, 600 frames | **equal**: L1 276 ticks (rand() 275), the card screen's rand() equal, L2 600 ticks with no seeding (this load keeps the stream aligned) |
| k11_ngplus | LOAD GAME of a copy of the guided run's clear save (g80 card_end.ps2), the AREA11 opening, 7200 ticks | **equal** aligned on the opening's fade-in (the original waits 21 frames longer for its data): 7159 ticks (the opening's 1256, control at (250.8, 229.9, 209.0), ~5900 of neutral play) with position, player state, health, fade and 0x70003B8D equal on every tick; rand() differs (not reseeded) |

What differs, and why (none is a fault):
- **The title's CROSS**: the capture's policy presses it one frame after the port fixture's (the
  fixture's input lands at the title's own boundary); the frames after it shift by one, nothing else.
- **Load lengths**: the game over screen's, the title's and the area's disc reads take longer on
  the original (D->T 752 against 701 ticks, S->L2 ~610 against ~330); the screens' own lengths
  (the game over's 177 ticks, the fades' 63) are equal. The disc answers at host speed (user
  decision 2026-09-27).
- **The player's +0 / +4 one frame early after a LOAD GAME's placement (fixed by FIN-A3, section 13)**: on the
  original the placement frame (001B07C0(0), task +0xB = 1, the fade-in's start) leaves the player
  record's +0 and +4 at 0 and they become 1 the next frame (0015C420 at the first stage); the port
  shows them at 1 in the placement frame. Every other byte compared, the rand() stream and the
  first moving frame (c02_hold_g74) are equal, so nothing ran a frame early; a reader of +0 in that
  one frame (a hit test) would differ. Not fixed: the port's spawn values are published by
  player_states_spawn_values at the area build (em_scene_bindings state0_001AF8E0) and the record
  is shown from the placement; moving it to the first stage needs the New Game and area-change
  paths re-proven (chains) as well.
- A LOAD GAME after a death or from the options does **not reseed rand()** (the boot's does, to
  1): the loaded game's stream depends on how long the title and the load took, so the port's
  host-speed disc gives other values; the comparison seeds the port's at the second control
  (`EM_RELOAD_SEED2`, the original's word).
- The fork sessions keep slot 2 disabled (the guided run's config); the card screen then opens its
  card choice with D_00810042 = 1 where the port (two host cards) has 0; one CROSS more leads to
  the same slot list. With slot 2 enabled the original's check of port 0 ended on error screen 0
  (a fork-session question, not followed).

## 12. Lane FIN-D results (2026-11-20)

**Port-side finder** (a test aid, not evidence): a private build (scratch `build/find/`, never
committed) with function-entry instrumentation of the creature and boss translation files, a log of
every address the area runtime is asked for, the player's +4 / +5 / +6 / +0xD per frame, each
0021BF90 call's hit +3 and creature, and FIN-B's pokes plus one for a creature record's halfword (its
HP); ~40 headless runs (`EM_NO_RENDER=1`) from the start cards g41, g43, g46, g47, g50, g52, g55, g57,
g60, g62, g65, g66, g73, g75, g77, g78, g79 and boss with a neutral pad, a fight pad (R1 held, SQUARE
tapped, a CROSS / CIRCLE mash every 400 frames), a mash pad, and the guided takes' pads steered to the
creatures (`EM_START_AT_PATH`); health kept up by pokes, creature HP lowered to reach deaths. **No
fault in any run**, so no source change. Reached for the first time in the port: the heavy beast's
behaviours 0 .. 6 and 8, its stage +4 2 (+5 0 / 1 / 2) and last frame +4 3; the flyer's hit and flinch;
the leaper's 00140760; the grab kinds 1 .. 4. The grabbing creature's +3 per kind: flyer 001383C0 4
(kind 1), Gunner 00147390 7 (kind 2), heavy beast 00141D20 6 (kind 3), leaper 0013D2D0 5 (kind 4).

Not reached (left for the user's thorough run or capture K8): behaviour 7 of the beast (00144C20, the
jump aside: 001429D0 takes it only when D_0081050C == 3, the difficulty-indexed byte whose writer is not
in the decomp C), grab kind 0 (the large creature's 00130AB0, AREA19 / AREA16: it stayed in behaviour
0 / 1 at 115 .. 133 units), the flyer's death, the Gunner's +5 8, the large creature's +5 3 / 4 / 9,
pods and hives, the leaper's 001408D0 / 00140A90, every boss state C11 names (standing still and
firing at g46 / g47 / g77 .. g79 / boss) and the AREA21 Gatling's overheat and the cannon [61] (a card
start does not reach the seat at the original's row).

**Original captures** (Claude driving the original, played not constructed: no memory written),
decomp `build/fork_refs/find/<job>/` (kept): `tools/find_capture.py` boots the title, LOAD GAMEs the
same start save the port's `EM_START_AT=<card>` loads (FIN-A2's card and card-screen policy) and plays
the job's pad from control; `tools/find_compare.py <job>` runs the port on the same job and compares
every tick from control: health, the player's +0 / +4 / +5, position, rand(), the pad word, and each
creature record's +4 / +5 / +6, HP and position. Alignment (measured, both sides deterministic): the
port's rows from its control row + 1 (FIN-A2's finding), the creature rows (`EM_START_AT_TRACE`, written
at the script step) on the engine counter + 1, and the port's `EM_START_AT_PAD` row 0 reaches
D_00810E70 at its control row + 6 (the capture's `delay` 3 for a pad that presses).

| Job | Card, pad | Ticks | Result |
|---|---|---:|---|
| d_g43_idle | AREA14 entry 1 (g43), neutral | 2402 | **equal**: the beast closes in, grab kind 3 at +520 (+5 0xD), the throw +563 (0xE), release +728, a hit +965, death +1108; both beasts' records equal while listed; rand() equal to +1743, then the port 13 frames ahead (the game-over module's load at host speed, allowed) |
| d_g50_idle | AREA01 sub 1 (g50), neutral | 2402 | **equal**: the flyers and Gunners, three hits, a Gunner's grab kind 2 at +937, the throw +1064 |
| d_g55_mash3 | AREA03 (g55), CROSS / CIRCLE mash | 2399 | **equal**: the leaper's leaps, its grab kind 4 at +258, the break-free by the shake count at +415, and the play after it |

d_g55_mash and d_g55_mash2 (kept) are the two setup captures whose pad reached the game 3 ticks early
and 1 tick late; they fixed the `delay`.

## 13. Lane FIN-A3 results (2026-11-20)

**C03, the finder (port only; test aids, never evidence).** `EM_START_AT_SAVE=<x>,<y>,<z>,<rot>[,<charge>]`
(docs/STARTUP.md; src/game/em_frontend.c save_tick) walks from a start card's control to the
terminal's use place (8.8 units in front: 00157CE0's 001B6F00 alignment), faces it, presses CROSS,
answers the prompts closed-loop (the BATTERY page's Yes / No in the message block's mode 4, the card
screen's slot 0 and Yes), and after 60 frames of control runs the options' Quit, the title and LOAD
GAME of slot 0 of the read-write card copy. `tools/fina3_save_finder.py` runs every terminal and
checks the slot the save wrote (only the pose D_00810710..72F, the clock D_00810750, the charge
D_00810CB2 4 half-units less, the check byte, and play's vitals differ from the card's; all bytes sum
to zero), the other files unchanged, and the loaded game placed at the stored pose:

| Terminal | Card | Aids |
|---|---|---|
| AREA00 s2 [22] | k01_01 | move to the 16-unit place (a wall) |
| AREA01 s0 [20] | a01_05 | move |
| AREA02 s1 [3] | g51 | none |
| AREA06 s0 [43] | a06_02 | charge 8 (every AREA06 card has 0) |
| AREA07 s0 [19] | a07_00 | move |
| AREA08 s0 [33] | a08_00 | move |
| AREA13 s0 [21] | g72 | move |
| AREA13 s0 [22] | a13_01 | charge 8 |
| AREA15 s0 [15] | a15_00 | none |
| AREA16 s1 [5] | g67 | none |
| AREA18 s0 [20] | g44 | move |
| AREA21 s0 [37] | g79 | move; the first Use went to the recharger [38], the second to the terminal |

12/12 PASS, no fault: the save path (0020CDC0 phase 6, 00225AC0(1), 00228A90) and its load hold at
every terminal. What the finder learnt about the original's screens: the terminal's Use opens a
text, then the status page with request 6 (D_008106B0 = 6) and the BATTERY confirmation (message
mode 4, phase 1, the cursor on No: LEFT, CROSS), then the card screen; a CROSS with nothing in reach
can open a DATABASE page (request 3) that closes on TRIANGLE.

**K2 (original captures; decomp `build/fork_refs/fina3/<job>/`, kept).** `tools/fina3_capture.py`
boots the title with the card, replays the port finder's walk and Use open loop (its `save: pad`
lines; pad of port frame f before original step f - 2, the aid's move after step f + 1, measured on
k2b_a21), then mirrors the prompt policy on the original's memory (its presses land two ticks after
the port's: the decision reads the state after the step), the options' Quit, the title, LOAD GAME
and 1800 ticks; the card image after the run is kept (card_after.ps2). Compared with
`FINA_LANE=fina3 tools/fina2_compare.py` (port trace from the finder with EM_RELOAD_TRACE,
EM_RELOAD_SEED2 = the original's word at its row before the second control) and
`tools/compare_card_image.py`:

| Job | Terminal | Result |
|---|---|---|
| k2c_a15 | AREA15 [15] (a15_00) | position equal on every row from control through the walk, the save, the return to play and the Quit; card files byte-identical (8 of 8); L2 1802 ticks equal but the frame-index parity |
| k2c_a16 | AREA16 [5] (g67) | the same; L2 1802 ticks equal but the parity |
| k2c_a02 | AREA02 [3] (g51) | the same; L2 1802 ticks equal |

Not compared row for row: the prompt segment's rand() and screen bytes (the presses are two ticks
apart by construction, and the status module's load is shorter at host speed). Kept but not used:
k2_a15 (before the C02 fix: the pad mapping one row off), k2b_* (the walk's pad one row late),
k2b_a21 / k2c_a21 (the Use went to the recharger; the mirror does not re-use the terminal as the
port's finder does). Expected differences, as section 11: D_00810750 (the clock) one frame apart at
each control, disc-read lengths, the frame-index parity after a title (it follows the load lengths).

**C02's +0 / +4 (fixed).** The original's area build (001AF5C0's wipe) leaves the player record's +0
and +4 at 0 until the first stage's 0015C420 (+4 = 1 with its spawn values, +0 = 1 at 0015C6A4); the
port published them at the build. Now the build withholds them (player_states_spawn_withhold in
state0_001AF8E0) and w_0015BCF0's first call publishes them (player_states_spawn_publish) before the
entry stance. Re-proven on FIN-A2's captures (port C2's placement frame (0, 0, 0) on both sides):
k1b_g63 (EM_START_AT_RELOAD=60) and k1b_g42 (30): L2 1802 ticks equal; k9b_quit_g74 / k9b_load_g74:
L1 equal (rand 676 of 677), L2 602 / 600 ticks equal but the parity. The port's kill count is now
the original's minus one (its control comes on the original's row). The comparison seed
EM_RELOAD_SEED2 is now set at the end of the placement frame (the first stage's draws use it).


## 14. Lane FIN-F results (2026-11-20): skipping story scenes (C08), the script sine (R05)

**Inventory.** A scene is skippable while 0x70003B91 == 1; it rises at an op07 record with sub 1 / 3 / 8
(the frame module's scope event) or 10 / 12 (the cinematic module), or at op13 (001B7670) sub 1, and
001AE6B0 promotes it to 2 on START or SELECT while D_0028A9A0 == 0. A local static walk of every script
chain (the exporters' SCRIPT_ENTRIES and the decomp C's 001BA1A0 entries; addresses and counts only)
finds **87 skippable chains**: AREA00 6, AREA01 8, AREA03 1, AREA04 11, AREA06 1, AREA07 2, AREA08 3,
AREA11 8, AREA13 7, AREA14 5, AREA15 15, AREA16 2, AREA17 6, AREA19 5, AREA20 2, AREA21 5 (AREA02,
AREA18, AREA22 none); each ends in one op18 landing. The guided run played in the port
(`watch_takes.py --check --root ../extermination-decomp/build/guided_play g01_title_newgame` with a private
log of every 3B91 change) meets **51 distinct skippable scenes** through AREA06 (the replay leaves the
recording there); the g16 / g18 / g20 chains and the start cards cover the later ones (AREA16, AREA20,
AREA21). The original's scans of the guided takes (`tools/finf_skip_capture.py scan`, decomp
`build/fork_refs/finf/scan_<take>/`) agree where taken: g46 1 rise (the AREA17 arrival), g47 none,
g56 1 (Cindy, rows 3032 / 3047 accepting / 7326 end), g62 none, g73 2 (AREA04 sub 1 and the AREA20
arrival).

**Port-side finder** (`tools/finf_skip_finder.py`, a test aid, never evidence): every start card
(`--cards`, 200 cards, LOAD GAME, a neutral pad, START 10 frames after the first accepting frame of the
scene the load starts), the seven cards whose load starts a scene again at + 1, + 300 and + 900, and
the guided chains with the fixture's press. **No skip faulted.** Control returns 34 .. 36 frames after
the promotion everywhere, with +0x20C = -1 on 1 .. 3 rows. Two non-results: a15b_01 (AREA15 sub 1,
0x8277C0's op13 part) holds 0x70003B8D = 3 and the player's +4 = 4 after the scene's end with or
without the skip (the next step waits on the pad; the fixture's 120-frame control limit fails it);
a19d_11 + 900 is past the scene's end. Faults the sweep found that are **not skip faults** (no
skippable scene was running; new rows for the coordinator):

- card a04c_00 (AREA04 sub 1 entry 2), a neutral pad: ~545 frames after control the owner 001BECC0
  (`em_level15_fountain`) calls 001C1500, which no live table binds (`em_area01: unbound worker
  001C1500 from live composition`); 001C1500 and 001C1570 (the particle emitter's init and step) have
  no translation in the port, though the census lists them as ported (class P);
- card a13c_03 (AREA13 sub 9, the route beat "blast"): `001AAD00: the collision close-out faulted at
  001A8734` soon after control (not investigated: the card may need its route beat's aids).

**Original captures** (Claude driving the original, played: no memory written; decomp
`build/fork_refs/finf/<job>/`, kept): `tools/finf_skip_capture.py skip <job>` replays a kept guided take
exactly and ORs START into its pad for 2 ticks at the job's tick (the take's pad goes on after it, as
the port's fixture ORs its press into the same pad); `reload <job>` LOAD GAMEs a start card
(fina2_capture's policy) and presses START during the scene the load starts. `tools/finf_skip_compare.py`
runs the port on the same job (a guided chain from its card, or a LOAD GAME of the card) and compares
the fixture's rows aligned on the promotion (3B91, 3B8D, the substate, the player's +4 / +5 / +1F0 /
+20C / +2F3 / +34 / +204, D_008101E4, position and facing bits), control's row, the story bytes
D_00810758..760 / D_008107D8..7E7 at control and at the run's end, and the chain trace from the
accepting row on (position, facing, health, rand()), with the capture's own rand() words
(`--capture-rands`: the chain otherwise reseeds from the unskipped take). Alignment, measured: a take
timeline entry reaches the game 3 ticks later (`lead` 3), and the capture's `delay` d pairs with the
port's EM_SKIP_DELAY d - 1 (k6_g73 at d - 0 showed a walk step and every rand() draw one frame late in
the port; at d - 1 all equal).

| Job | Scene | Port run | Result |
|---|---|---|---|
| k6_g73_a20_arrival_10 | AREA20 arrival 0x826830 after a real area change (g73), START at + 10 | chain g20 `--until g73`, scene 2, delay 9 | **equal**: 45 of 46 fixture rows (the 46th is the known fade step), control + 36 both, story bytes at control and + 600; position, facing, health and rand() on all 647 rows from the accepting row to control + 600 |
| k6_g56_cindy_1500 | AREA15, Cindy takes the program disk (0x826E70, 71 s, its lines advance alone), START at + 1500 mid-scene | chain g18 `--steer g41 --until g56`, scene 10, delay 1499 | **equal**: 43 of 44 fixture rows (the known fade step), control + 34 both, story bytes at control and + 600; position, facing, health and rand() on all 2,135 rows from the accepting row through 1,500 frames of the scene, the skip and the landing (the player placed at (958.5, 240, 901) facing -1.937) to control + 599 |
| k6_reload_g46_10b | AREA17's arrival 0x826A20 replayed after a LOAD GAME of card g46, START at + 10 | `--card g46`, delay 10 | 43 of 45 fixture rows: the fade step and the landing row's facing +0xC4 one row late in the port (the trace's g.yaw is on the row); control + 35 both; story bytes equal at control and + 300; position equal after control; rand() parts 5 frames after the load (the disc at host speed: the arrival waits fewer frames, allowed). **FIN-SWEEP 2026-12-07: 45 of 45** (the fixture's sampling, section 35) |
| k6_g46_intro_10 | AREA17's arrival in the guided take g46 | kept, not compared: the g18 chain's scene 2 at delay 12 is the pair (not run) | - |
| k6_reload_g46_10 | (stopped at the accept wait: a 1-byte read; kept) | - | - |

The guided run's own skip (g46, AREA17's intro) stays the reference for the chain: g18 `--steer g41`
replays it on the row in the gate. A scene with a line waiting for CROSS was not captured (the guided
run's scenes advance alone; the NPC talks of AREA01 are K1's, AREA_SCRIPT.md).

**R05 (closed).** The live script host (`em_area11_script_host.c`) binds w_0011E2A8 to the full SDK
sine (`em_sdk_math_original`, every branch of 0011C7B0 and 0011CE20, equal to the original
instructions on 202,891 arguments, SDK_MATH_ORIGINAL.md). `em_area_script_sin_0011E2A8`, whose -1
beyond 0x4016CBE3 the row named, is the oracle's cross-check and on no live path. Reachability: the
ease's argument is pi*t - pi/2 with t in (0, 1] (all 39 ease records, op00 kind 1 / op01 kinds 6 / 7,
have integral durations 40..480); op01 kind 8 passes the player's facing (-pi..pi) and the boot door
program 0x24D900 uses it at 0x24DA00, so a door used facing beyond 3pi/4 does reach the other branches,
through the full sine.

## 15. Lane FIN-H results (2026-11-20): the emitter, AREA13's contact, the census's false "ported"

**1. Card a04c_00: the emitter 001C1500 / 001C1570 (C10).** Cause: the fountain 001BECC0 (AREA04 sub 1,
records [21] / [22]) starts its particle emitter when struck (+0x34 HP to 0, state 2): 001C1500 sets the
work block +0x1F0 up, 001C1570 steps it (kind 0: after 120 ticks the life +0x214 falls by 1/90; four
particles a tick through 001CFB50 / 001CFBE0, the LCG seed +0x224 reloaded every tick; kind 1: a spawn
0x80000025 every fifth tick). Neither had port code; the runtime stopped at `unbound worker 001C1500`.
Fix (port 402b44d2): both translated from the byte-matched decomp C into `em_level15_fountain` (14 new
hooks), bound through the generated later dispatch and the bridge. Proof: the original-instruction oracle
`tools/test_level15_fountain_reference.py` (1148 cases, 102 of them the emitter's: calls, ordered
accesses, whole memory, poisoned starts and the fail-stop contract equal; 25 / 25 and 283 / 283 reachable
words). The card's sweep run now plays on: the fountains erupt and close (state 3) and the game goes on.
Played capture: `find_capture.py h_a04c_idle` (decomp `build/fork_refs/find/h_a04c_idle/`, LOAD GAME
of a04c_00, a neutral pad, 2420 ticks, the records' +0x1F0..+0x22F, GS memory at rows 2180 / 2250 /
2330 under the software renderer: `build/gspics/orig/h_a04c_idle/`): **in the original nothing strikes
the fountains within 2420 ticks** (the player is never hit); the port, with its own rand() after the
load, is hit at +1971 and the fountains are struck at +2161 (a different rand() stream after the load,
allowed by the card rules). Fed the capture's rand() words (`find_compare.py --capture-rands 1`), the port
matches the original's course: no hit, the fountains stay in state 1, the player's state equal on all
2422 ticks; health and the fountains' animation word +0x1F0 change one tick earlier in the port (10 and
46 samples; the load's frame phase, as in the other card captures). So the emitter's played proof and
its particles' GS frame need the fountains shot on purpose: **capture K12** (section 7). Left: K12.

**2. Card a13c_03: `001AAD00: the collision close-out faulted at 001A8734`.** Real, not a test aid: the
route beat "blast" places AREA13's effect 0x828F40 (record [31]) whose collision entry's contact word
+0x34 is 0x828F30, an empty function (byte-matched decomp C func_overlay_AREA13_00828EF0); a player who
stands where the card puts him touches it 482 ticks after control and 001A8660 calls the word. The
port's contact list (em_scene_bindings.c `area01_contact`) knew AREA13's other empty contact 0x8284E0
only. Fix: 0x828F30 joins it in AREA13 (one line; the runtime's dispatch_a13 already served it as empty;
kept minimal beside lane PORT-BUGS's AREA13 work). Proof: `find_capture.py h_a13c_idle` (decomp
`build/fork_refs/find/h_a13c_idle/`, 900 ticks, a neutral pad): the original's blast reaches the player
at +482 and kills him (+4 / +5 = 2 / 19, health 0); the port now plays the same: no fault, the same
death one tick earlier (the load's frame phase; position equal before it, rand() parts at the load).

**3. The census's false "ported".** Cause (decomp `tools/game_census.py`, branch finh d814401a,
ec8abf78): the port scan counted (a) a call shim, a function named after an address whose body only
forwards a call to it (`l15f_c_001C1500` calling `o->h->w_001C1500`, `m15f_w_001C1500` building
`{.function = 0x001C1500u}`), as a translation and its constant as a binding; (b) a bare 00xxxxxx token,
a call macro's pasted name (`C(001C1500, ...)`), as a binding; (c) sources the Makefile never builds
(`em_level5_state.c`). Fixed: shims are blanked before both scans, bare tokens are names, only built
translation units count; em_area01_state's mid_init is the alias of the four area inits the dead module
named (AREA07 0x823970, AREA14 0x823740, AREA16 0x824420, AREA17 0x823B80). Re-run against the port:
four rows leave (P): 001C1500 and 001C1570 (now translated: P again), 00117BA0 (the SDK sound range: (C),
its one caller em_level11_port_00118418 is on no live path), and **001399F0, the flyer 001383C0's state
3 (its ranged attack: 50..100 units, facing within 10 degrees): no port code, a likely fail-stop: row
H1**, not translated here (context). WHOLE_GAME_CENSUS.md regenerated: P 2488, B 1 (001399F0), C 546.

**4. The card sweep again** (`tools/finf_skip_finder.py --cards <every build/start_saves folder> 1 10`,
a neutral pad, 3000 frames, after both fixes, port 54a1cba6): 207 folders; 6 are no start point
(a02c_00, a02c_01, a04e_00, a04e_01, k00, k01: EM_START_AT refuses them by name); of the 201 cards **none
fail-stops**: 6 skips PASS, 194 play to the pad's end without a skippable scene (a04c_00 and a13c_03
among them), and a15b_01 is section 14's known non-result (the scene's end waits on the pad).

**Gate** (both commits): `make -j8 INC=1` zero warnings; test-start-at, test-newgame-control,
test-norender-equal, test-fast-from PASS; `watch_takes.py --check test1` 17212 / 17212; g20: g73
4191 / 4192, g74 3736, g75 3864, g76 6383, g77 12864, g78 15530, g79 6603, g80 28171; g16 all on the
row; g18 `--steer g41` g42..g58 all on the row.

**Left:** H1 (001399F0, the flyer's state 3: translate + oracle + K8); K12 (shoot a fountain in AREA04
sub 1 on the original: the emitter's played proof and its particles' GS frame, with
`find_capture.py` / `find_compare.py --gs` and `compare_gs_frame.py finh_<job>`).

## 16. Lane FIN-C results (2026-11-20): the arsenal (C05, C06, C07, L05)

**What the cards hold.** `tools/finc_arsenal.py inventory` reads every start card's block: the items
D_00810C64..C72 (the SPR4 pages' flags: C64..C68 the LOWER U.R.S. units, C69 / C6A the UPPER rail,
C6B..C6D the SCOPE MOUNT, C6E..C72 the MULTIPLE ATTACHMENT items 0x0A..0x0E), the fitted CA4..CA7 and
the counters CA8..CB0. No played card holds the whole arsenal: the guided run fits only the shotgun
unit (CA6 = 1, sub 3) from g40 on and, at its end (g80), LOWER 3; it owns C65, C67, C68 (the
flamethrower), the radar C6A, the zoom scope C6C and two of the launcher's three parts (C71, C72).
The other units exist only on the constructed sight_* cards. What the player's buttons do (decomp C
of 0017A970 / 0017AAD0, em_aim_fire_control): R1 draws, Circle fires, Square switches the fitted
LOWER unit's sub-weapon (CA6 1 -> sub 3 and 2 -> sub 1 on a press, 3 -> sub 2 and 4 -> sub 4 held;
CA4 = 2 -> sub 5), Cross toggles it, R2 the sight.

**The finder** (a test aid, never evidence). `finc_arsenal.py cards` builds constructed cards
`x_<variant>_<base>` (build/finc/cards, the CONSTRUCTED mechanism of build_start_saves; the port reads
them with EM_START_AT_DIR, em_start_at's new x_ rule): the base card's own state with every arsenal
item owned (C64..C72 = 1), the counters 20 shells / 18 grenades / 5 fuel tanks / 0 fuel / 6 missiles,
and one of eight fittings as the SPR4 pages commit them (shot, gl1 + radar + zoom, gl2 + night
vision, flame + radar, light + night vision, delta + flame, interceptor + gl1, missile); every byte is
listed in the card's start.json. `run` plays one pad script from control (R1, Square held, Circle
taps with the stick turning, Circle held, R2 with Circle taps, L1 / L2, Cross, L3, Square, Circle,
R1 released; 1300 frames, drawn, headless) with `EM_ARSENAL_TRACE` (new, test logging: the player's
+4..+7 / +0x1F0 / +0x274 / +0x275, CA4..CB4, health, the pool counts of 0018ABA0 / 0018AF50 /
0018B3E0 / 001E3630 per frame). Bases: the guided cards g42, g43, g46, g49 (AREA11 return), g50..g53,
g56, g57, g58, g60, g61, g63, g72, g73, g74, g76, g79 (15 areas). 152 cards, about 170 runs.

**Faults found and fixed** (port, this lane's commit):

| Where | Fault | Cause | Fix |
|---|---|---|---|
| AREA11 return (g49): the radar (CA5 = 6) or the DELTA sight in R2 | `em_sight_live: callee 00102948 refused: an SDK operand` (C07) | the drawers' temporary 0x70003620 (between the camera's 0x70003610 and 0x70003630) has an owner on the shared host (the collision face's four quadwords) but none on AREA11's camera, whose 0x70003600 / 3610 / 3630 were three separate arrays | em_camera_live keeps 0x70003600..0x7000363F as one block (s3600, s3610, s3620, s3630), as the shared host binds them |
| AREA11 return: any launcher round (sub 1 / sub 2) | `aim/fire: original 001F1F60 faulted at 007A9A40` (C07) | the round 0018AF50's trail burst 001F1F60 reads its parent's +0x70 / +0xC0 / +0x100 through a copy of the shared actor view, which AREA11 does not have | em_aim_fire_runtime's actor_snapshot composes a record the composition allocated from its own fields (every byte owned and written, or it faults); em_aim_fire_world_live then takes the three quadwords the burst reads, each a view only when known |
| every area with a class-2 target in range: the DELTA auto sight or the interceptor (CA4 0 / 1) | `aim/fire: original 00199220 faulted at function 001DD170` (C06) | the stance's lock acquisition draws its lock marks with the reticle 001DD170, whose vf23 the composition treated as unknown | vf23 = the fog quadword, as em_sight_lock binds 00199770's marks: vf23 reaches only the reticle's w lane (0x7000360C and vf2.w / ACC.w after the call); the packets and every other byte are vf23-independent (test-sight-lock-reference). The original's ambient vf23 at this call is not measured (open: K4) |

After the fixes (the full sweep before them found only the faults above; after them every fitting
re-ran on g49, five on g72, and the DELTA / interceptor fittings on the seven bases where they had
faulted) every fitting but the missile launcher runs to the pad's end in every base area, and in
AREA21 every one but those with the flamethrower fitted (C12): the shotgun, both launchers (0018AF50 rounds), the flamethrower (00171E90, a tank loaded by
state 0, 0x80000039 -> 001E3630 bursts), the gun light, the five sights, the lock marks and the radar,
in AREA11 on the return visit too (g49: all seven fittings PASS).

**Still failing** (new rows): **C13**, the missile launcher (sub 5) in every area: 001872C0 spawns
0x18B3E0, which has no port code (a model-bearing node; plan in the row). **C12**, AREA21 (g76, g79)
with the flamethrower unit fitted: the GS frame model refuses a triangle strip split by a kick and
restarted with a PRIM of the same attributes (a barrier inside a span), about 100 frames after R1; a
GS-model fix, not game code.

**C07 restated.** AREA11's return visit runs on the AREA11 host (`em_area11_bindings`), and its
`k_bindings` already serves every node the arsenal spawns but 0x18B3E0 (C13): 0x18AF50, the marker,
the bursts, 0x1E3630. The two AREA11-only fail-stops above are fixed; when C13 lands, 0x18B3E0 must
join k_bindings too.

**Captures.** None made by this lane (the machine was loaded by other lanes; the emulator was not
started). K4 / K5 stand, and the finder's cards are a way to make them constructed: the fork from a
guided state with the same patches (listed per card) and the same pad script, compared on the arsenal
trace. Particularly wanted: the vf23 at 00199220's 001DD170 (the DELTA sight near a Gunner), and a
missile flight once C13 is translated.

**Gate** (the commit): `make -j8 INC=1` zero warnings; test-start-at (68 refusals, `EM_ARSENAL_TRACE` listed
compatible), test-newgame-control, test-norender-equal, test-fast-from PASS; `watch_takes.py --check test1`
17212 / 17212; g20: g73 4191 / 4192, g74 3736, g75 3864, g76 6383, g77 12864, g78 15530, g79 6603, g80
28171; g16 g59..g68 all on the row; g18 `--steer g41` g42..g58 all on the row; test_sweep 404 PASS.

**Left:** C13 (0018B3E0), C12 (GS lane), K4 / K5 (captures), and the finder's coverage limits: one
pad script per card (no crouch, no ladder, no water), the fire machines' later states (the six-round
burst of sub 2, the flamethrower's long hold) only as far as the script reaches them.

## 17. Lane FLYER results (2026-11-20): the flyer's dodge 001399F0 (H1), its played states (C10)

**1. 001399F0 (H1): translated, bound, oracle-equal.** What it is: the flyer 001383C0's behaviour 3
(001386E0's +5 == 3) is a **dodge dash**, not an attack: 00139240 (behaviour 2, +6 1) takes it when
the player is 50..100 units away (planar), the R1 laser is on the flyer (+0xA bit 7, set by 00185760),
its shot timer ent +0x32 is clear and it faces the player within 10 degrees. +6 0 picks a random
heading (2 pi ((rand >> 18) & 0xFF) / 255, a negative one turned by pi when the probe 0019A570 10 below
it hits), speed 9 falling by 1.7 a tick, clip 5 and the trail 0x8000000D (001EFF10); +6 1 moves the
flyer by (speed, 0, 3.5) turned by (0, +0xC4, heading), a blocked step (0019A440) stops at the blocked
point less half the unit step; at speed <= 0 back to behaviour 2, shot timer 120, clip 4, the trail
ended. Port: `em_level13_port_001399F0` in em_level13_port_creature.c from the byte-matched decomp C
(the access order read from its instructions), four new hooks (001028D0, 001028E8, 0019A440,
001EFF10), bound through the regenerated `em_mid_route_bridge.inc` (tools/gen_mid_route_bridge.py) and
`em_area01_runtime_later.inc` (tools/gen_later_dispatch.py: the new case 0x001399F0; both generated
files regenerated, no hand edit). Proof: tools/test_level13_port_reference.py, 26 new designed cases
(`flyer_cases`, 9 in the default run): 233 / 233 reachable words, calls, ordered accesses, whole
memory, poisoned starts and the fail-stop contract equal (default 492 cases, EM_TEST_FULL=1 861, all
identical). A mutation that swaps two of the trail vectors' stores fails 13 of 26 cases. The census
(decomp tools/game_census.py port + report against this worktree): no B row left; the flyer's static
call tree (304 functions from 001383C0) is P except three SDK host services (C).

**2. Played on the original, equal in the port.** `tools/flyer_capture.py` (new): find_capture.py's
session (title, LOAD GAME of the port's start card, the card screen policy, control; hidden, the run
lock) with a **closed-loop pad**: the policy reads the player, the camera (D_008105D0 / E0: the stick
is camera-relative), the flyers and the laser lock D_008106E0 after every tick and picks the row (snap
the heading toward the target with the stick, hold R1, steer the gun's yaw / pitch (pitch inverted)
until the lock, then let 0017AF70 steer; `kill` also fires CIRCLE). Played, not constructed: no memory
written; the rows it pressed are the capture's pad.ema, which `find_compare.py <job>` replays in the
port (find_compare: lane FLYER jobs, their `dir` and `shift`; `--cap <dir>` for a scouting run).
Alignment on card a19c_02 (measured): **no rand feed and no + 1 shift**: the port's rand() stream and
control row already pair with the original's (FIN-D's + 1 and FIN-H's `--capture-rands 1` misalign
this card: every creature parted by tick 150).

| Job (decomp build/fork_refs/flyer/) | Card, policy | Ticks | Result |
|---|---|---:|---|
| fl_a19c02_dodge | a19c_02 (AREA19 sub 0, flyers [25] .. [27]), `dodge` | 2199 | **equal on every tick** (health, the player's +0 / +4 / +5, position, rand(), pad, each flyer's +4 / +5 / +6, HP, position and its behaviour block +0x1F0 .. +0x26F): three dodges (+5 3) at +1266 and +1436 ([26]) and +1794 ([27]), each 7 ticks, back to behaviour 2 with the shot timer 120; no fault |
| fl_a19c02_kill | a19c_02, `kill` | 5999 | **equal on every tick**: six hits (+4 2: 0013B420 then the flinch 0013B5B0, HP 40 -> 35 / 30 / 25), three grabs (+5 5) with one hold and throw of the player (+4 2, +5 13 / 14, grab kind 1), a dive (+5 4); no fault |

Scouting runs (scratch, deleted): the first policies held R1 without steering the gun (the laser
stays level: no lock on a flyer 50..100 above) and ignored the camera (the stick walked the player
into a wall); a 60-unit `kill` variant hit less (two hits in 6000 ticks).

**Left:** the flyer's death 0013B790 / 0013B9A0 (8 hits on one flyer; the scripted fire hit six times
in 6000 ticks, spread over the three): **capture K14** (or the user's thorough run). C10's other
creatures (Gunner 0014A0D0, 0014A9A0; the large creature 00131510, 0012F980, 0012FA50) were not
attempted (context).

## 18. Lane FIN-E results (2026-11-20): rooms and routes (L06, L07, L11, L12, R12)

**1. The door sweep (L07).** `tools/fine_door_sweep.py` (a fail-stop finder, never evidence) reads every
door destination of the world graph (decomp `route_census.py graph`, WORLD_GRAPH.md section 6: the doors'
area changes and room moves, lifts included, the overlays' and the boot's 001B0C60 requests: 176
destinations) and enters each from the start cards that stand in the door's source area (two per area and
sub, the first and the last in route order): `EM_START_AT=<card>` (the original LOAD GAME), then at control
+ 10 the test aid `EM_DOOR_SWEEP=<area>,<sub>,<entry>` (`src/game/em_door_sweep_test.c`) posts the request a
door's commit posts, 001B0C60(area, sub or 0xFF, entry) (3B8D = 3, the fade 001B0C00(4), B8 = 1, B5 / B6 /
B7), and the port loads the destination and runs 300 frames with a neutral pad (`EM_DOOR_SWEEP_NEXT` chains a
second door). The aid ignores locks and story gates. A room move is posted as an area change into the same
area and sub: the bare room-move bytes (B8 = 2) with no door program holding the player are refused by the
port's takeover bookkeeping (`em_player_pose_host`, "the takeover's end hook refused": all 202 bare runs),
which is right, since no door posts them that way. Results, headless (`EM_NO_RENDER=1`):

| Runs | Destinations | Result |
|---|---|---|
| 154 area changes | 98 | 153 reach the destination and run 300 frames with no fault (the 16 whose arrival scene outlasts 300 frames ran 3000: no fault; control returns in 12, the other 4 wait on a press: AREA00 from AREA01, AREA17 from AREA14, AREA15 from AREA19 sub 1); a19s1e5 from card a15b_01 never gets control (the card's scene waits on the pad, section 14) and passes from a15b_00 |
| 202 room moves (as reloads) | 78 | 194 pass; **AREA07 sub 0 entry 1 and AREA18 entry 1 fault** (below); 6 from card g80 never leave the clear save's state (the request is not taken there: a card limit, the same rooms pass from g76) |

**The fault: 001F6E80 / 001F6E40 unbound.** The effect barrel's 001F6EB0 (every frame) keeps a room's
point-light list for two areas: key 0x700 (AREA07 sub 0, list 0x25D500, handle D_0025D524) and 0x1200
(AREA18, list 0x25D6C0, handle D_0025D6E4). At spawn entry 1 with the handle registered it calls 001F6E80
(release the list: 001F6D60, then 001F66F0); at any other entry with the handle -1 it calls 001F6E40
(release and register again). Neither had a binding in the barrel's worker table, so walking through
AREA07's door [15] or AREA18's door [18] into entry 1 failed: `em_scene: FAULT at 001F6E80`. No take
entered either room. Fix: `em_effect_kinds_001F6E80` translated from the byte-matched decomp C, both bound
in `em_effects_live.c` (the same room-list path as 001F66F0 / 001F6640); the original-instruction oracle
`tools/test_effect_kinds_reference.py` now runs 001F6E80 beside 001F6E40 over every list key with randomised
handles and latch bytes (quick and `EM_TEST_FULL=1`: PASS, 27 functions fully executed). Both rooms now
load, and going back out (`EM_DOOR_SWEEP_NEXT` to entry 2: 001F6E40) plays on, headless and drawing.
The whole-game census listed 001F6E80 as "bound" (class P): the worker slot `w_001F6E80` and its `NEED`
fail-stop name the address, but nothing filled the slot. That is a census false "ported" of a kind FIN-H's
fix (section 15) does not catch: a worker-table slot no binding assigns (decomp `tools/game_census.py`;
for the orchestrator).

**Drawing on** (`--render`, one card per destination; PORT-BUGS found a fault only visible with drawing on):
180 of 180 runs pass (every destination once, room moves as reloads, the two fixed rooms included).

**Never recorded.** 78 of the 176 destinations are at no guided take's location event and no start card
(`fine_door_sweep.py report`, local `build/fine/visited.json`): AREA00 sub 0 entries 1-4, 6, 7, 11, 12, sub 1
entry 0, sub 2 entry 11; AREA01 sub 0 entries 3, 5, 8, 9, sub 1 entries 0, 5, 8, 9; AREA02 sub 0 entries 0, 4,
sub 1 entries 2, 3, sub 2 entry 0; AREA03 sub 1 entries 3-5; AREA04 sub 0 entries 7, 11, 12, sub 1 entries 3,
4, 5, 11, 12; AREA06 sub 1 entries 1, 2; AREA07 sub 0 entries 1-4, 7-10, 12, sub 3 entry 1; AREA08 sub 0 entries
1, 2, 4, 6, 7, sub 3 entry 1; AREA11 entries 1, 2; AREA13 entry 10; AREA15 sub 0 entry 2; AREA16 sub 0 entries 2,
3, sub 1 entries 1, 2, 4; AREA18 entries 1, 2; AREA19 sub 0 entries 1, 3, 4, 5, 7, 12, sub 1 entries 0, 2, 3, 6;
AREA21 entries 1, 2, 4; AREA22 entries 3, 4. All of them load and play in the port (above); none is proven:
**capture K13** (section 7). (The user's takes run1 / test1 and the levels route captures are not in this
list's source, so some of these may be recorded there.)

**2. L06 (closed).** AREA07 sub 1 and AREA08 sub 1 are selected by nothing: D_00810730[area] holds only the
sub a load committed (001AD360 / 001AD740 / 001AF220 store D_00810701); 001AD010 commits B6 or that byte;
every door, lift and 001B0C60 request into AREA07 / AREA08 names sub 0, 2 or 3 or the lookup; op11 is
AREA00's only, and AREA15's 0x823C80 writes areas 0, 1, 2, 4 and 6. Their placement tables hold as many
records as sub 0's (38 / 37). So no catalog is exported. The costume: 00200890 (byte-matched) tests
D_00810C60 against 2 and 1 only, so a value 3 or 0xFF sends the mode's costume-0 packet (D_0028A4B0 /
D_0028A4C0); `em_world_textures_live_player_packet` folds those values to costume 0 the same way. The
byte's writers store only 0, 1 and 2 (001AF2C0, 001B07C0, 00214570), so this is a boundary, not a route.

**3. L11 (closed).** `tools/fine_load_frames.py g16 g18 g20` reads each guided chain's trace: across a
load the script frame `t` steps by the original's frames (the recording's rows) and the engine counter `c`
by the port's. With the recorded drive timing (guided_chain's default), **32 of 32 area loads** (g16 6,
g18 24, g20 2; 201..383 frames each) take exactly the original's frame count. At host speed the port's
loads are shorter, as the user's 2026-09-27 decision allows. One step that is not an area load differs:
g80's handoff to the credits (the game task's +A 2 -> 3, the area bytes to 0B 00 00) takes 79 frames in
the original and 13 in the port (new row **L13**; not changed here).

**4. L12 (closed).** Every claim checked against the code and the census (decomp
`build/census_all/census.json`): AREA04_PORT.md (0x824320, 0x8245F0, 0x825510 and the "did not run" owners:
translated or ledgered, all executed), STATUS_HUB.md (DATABASE / SPR4 / MAP pages translated and executed),
STATUS_PAGES.md (the passcode pages 002072C0 / 00207350, request 6 00225A00, page 8: translated, no fault arm
left, executed in g08 / g80), SECOND_HALF_AREAS.md (all six areas run on the shared host); AREA13_LATER.md
was already corrected by FIN-D. The docs now say so.

**5. R12.** 23 (the fan's second exit): guided take g49 took it (`_a11_fan_exit`, AREA01 sub 1 entry 4 at
tick 3488) and the g18 chain plays it on the row. 26 (the gun's return visit): g48 recorded the AREA17 cable
and the flag-0x30 scene 0x828C70 (flag 0x30 = 0xFF), g49 the return visit with the gun in its return
lifecycles, card g49 is the save loaded after it (FIN-H's 201-card sweep loads it without a fault), and g18
plays both on the row. 22 (the third conversation, 0x82A660): captured on the original (decomp
`build/fork_refs/s87/route_a01/a01_s7_npc_third_talk`, 983 frames, the Use with D_008107D9 = 0x81) and its
skip compared in the port (`test_cutscene_skip.py`, a01_s7); left: a played, unskipped comparison.

**6. Original captures.** None made by this lane: entering a room on the original needs the player walked
to the door (no scripted walk to an arbitrary door exists in the capture tools), and a request written into
the original's memory would skip 001B0C00's fade and stream calls. The rooms are listed for the user as
**K13**.

**Gate** (port 49d13acd): `make -j8 INC=1` zero warnings; test-start-at, test-newgame-control,
test-norender-equal, test-fast-from PASS; `watch_takes.py --check test1` 17212 / 17212; g20: g73 4191 / 4192,
g74 3736, g75 3864, g76 6383, g77 12864, g78 15530, g79 6603, g80 28171; g16 g59..g68 all on the row; g18
`--steer g41` g42..g58 all on the row; `test_sweep.py` 404 PASS; `test_effect_kinds_reference.py` quick and
`EM_TEST_FULL=1` PASS.

**Left:** K13 (the 78 rooms, first AREA07 entry 1 and AREA18 entry 1); L13 (the ending's handoff, 66 frames
short); L14 (50 worker slots no code fills, found by a name scan after 001F6E80: triage); a played comparison
of AREA01's third conversation; the door sweep's cards cannot reach AREA00 sub 1, AREA07 sub 1 or AREA08 sub 1's room moves (no
card there; sub 1 of AREA07 / AREA08 is unreachable, AREA00 sub 1 is the short state between the switch's op11
and AREA15).

## 19. Lane SLOTS results (2026-11-20): worker slots no code fills (L14)

**1. The tool.** `tools/unfilled_slots.py` (`make test-unfilled-slots`; in `test_sweep.py` as
`unfilled_slots`, ~20 s) asks clang for the AST of every source the Makefile builds and, per struct
with `w_<address>` fields, finds the slots some code reads (a member access that is not a store) and
the slots some code fills (a non-null value in any initializer of that struct: positional,
designated, nested, array element, compound literal; or a store to the field). A slot read and
never filled is listed; each must be in the ledger `tools/unfilled_slots.json` with a verdict
(`dead:` or `boundary:` and its evidence), so a NEW unfilled slot, a stale entry or a verdict of
another kind exits 1. Validated on the known case: with em_effects_live.c's 001F6E80 store removed
it reports `EmEffectManagerWorkers|w_001F6E80`. `--hosts` lists, per struct, the hosts that leave a
slot another host fills (3,259 slot gaps in 95 hosts of 27 structs: mostly designated
partial hosts by design, a lead and not a verdict; not triaged here).

**2. The 50 of row L14.** The name scan (`->w_X =` / `.w_X =`) missed positional initializers.

| Verdict | Count | Slots |
|---|---:|---|
| false lead: filled positionally | 37 | the startup-gap workers (`EmSlgDisplay/Bank/Pad/Sound/State0/NodeStart/ScriptActorWorkers`: em_display_env_live, em_sound_bank, em_frame, em_stream_live, em_scene_bindings, em_area01_door_live / em_area11_door, em_area01_runtime / em_area11_roger), `EmSpawnWorkers` 0015C1F0, `EmRclWorkers` / `EmRvrAreaWorkers` 001C1EA0 001D52E0 001D8FD0 001E2270 001E2280, `EmEffect001F77B0Workers` 001CE300, `EmArea01RenderVifWorkers` 001D4750, `EmPacketChainAreaFogWorkers` 001D7B30, `EmManager8257A0Workers` 001DFE40, `EmFrameKickWorkers` 001E0DF0, `EmRvrMessageWorkers` 001FCB90, `EmLoadVeilWorkers` 0021B1B0 0021B500 |
| dead: the reading file is not built | 8 | em_area01_render_frame.c (00182B30 00182D70 00183240 00183250 001833F0 00183440 001834E0; the live 0015B610 is em_player_stage_live), em_level5_state.c (001F0310; the live area init is em_area01_state's mid_init) |
| dead: on no live path | 5 | 001AC3B0 001AC480 001ACA20 00200A40 (`EmSlgFlowWorkers`, below) and 00200360 (below) |
| reachable | 0 | |

**3. What the AST scan adds: 22 slots no host fills in any struct.** 21 are dead, one is bound:

- `EmSlgFlowWorkers` (13: 001AB790 001AC3B0 001AC480 001ACA20 001AEDB0 001AF150 001D1EF0 001D2830
  001D2880 001FBC50 00200A40 00225A00 00225AC0): the struct is built only by
  `tools/test_startup_load_gaps_reference.py`; `em_slg_001AC070` has no caller in a built source.
  The live title flow (001AC070) is em_frontend / em_scene_bindings.
- `EmLevel15ParticlesHooks` (5: 00102918 001029C0 001CCF70 001CFAE0 001CFBE0): em_level15_particles
  (0015A750) is an UNWIRED duplicate; the live 0015A750 is `em_area08_route_0015A750` through the
  later runtime dispatch.
- `EmGunRestWorkers.w_001B0FD0`: read only by em_security_gun_rest's `delegate()` relay; its one
  live caller (`em_area11_gun_live_tick`) is entered only for lifecycles 4 and 1 (em_area11_bindings
  `tick_gun`), which never reach `delegate()`.
- `EmSceneWorkers.w_001FEFE0` and `EmStatusSceneWorkers.w_00200360`: 0x1AE040 state 6 calls
  001FEFE0 only when D_008106CE != 2, and 001FEFE0 is the only requester of the loader's state 2
  (00200360). D_008106CE's only writer is script op 0x11 (001B7700; modes 0 / 1 store 1, mode 2
  stores 2), and the walk of every script chain of the boot ELF and the 19 overlays (decomp
  `route_census.py` `_wg_scripts`) finds one op 0x11 record: AREA00's switch, 0x82A600, mode 2
  (001FF030, bound). Both never ran in the 81 recordings; WHOLE_GAME_LEDGER section 7 rows them
  `unreachable`; decomp CURIOSITIES 50. (The "AREA04.BIN op 0x11 record" of FOURTH_LEVEL_ROUTE
  section 8 / CURIOSITIES 35 is not a script record; both corrected.)
- `EmCamSpecialsWorkers.w_001AEDE0` (**bound**, em_camera_live.c `sp_001AEDE0`): 00195130's state 4,
  AREA13's pan, ends in 001AEDE0(4, 0). The state is entered only outdoors in AREA13 when the
  player's hit code +0x0F is 0xB, and no code in the boot ELF or any overlay stores 0xB there (every
  byte store to +0x0F, 3,598 functions of disassembly read locally, stores a constant: 1, 2, 4, 6, 7,
  8, 9, 0xA, 0xC, 0x63, or sets bit 7); 0021EF30, the 0xB reaction, never ran (L01; decomp
  CURIOSITIES 49). The other directors reset the camera's state byte with its action byte, so no
  stale state 4 was found either, but the action-6 clear in 0018BC20 keeps the state byte, so the
  slot is bound rather than left as a fail-stop: the live 001AEDE0 the scene and script hosts bind
  (`em_frame_fade_start_colour(1, ...)`). The pan itself is the oracle-checked translation
  (`test_camera_area11_specials_reference.py`: every one of 184 branches both ways, the 001AEDE0
  call hooked and compared; PASS after the change). No recorded path reaches it.

**4. The census.** Decomp `tools/game_census.py port` (branch `slots`) now imports this tool and
blanks the address constant on any line that names a slot no host fills (the empty slot's call
site, as `NEED(w_00200360, 0x00200360u)`): such a line had made 001F6E80 read as bound. Against
this branch, two rows change: 001FEFE0 and 00200360 leave P ("bound") for D (the ledger's
`unreachable`); no other row changes.

**Gate** (port 86d8fb46): `make -j8 INC=1` zero warnings; test-start-at, test-newgame-control,
test-norender-equal, test-fast-from PASS; `watch_takes.py --check test1` 17212 / 17212; g20: g73
4191 / 4192, g74 3736, g75 3864, g76 6383, g77 12864, g78 15530, g79 6603, g80 28171; g16 g59..g68 all on
the row; g18 `--steer g41` g42..g58 all on the row; `test_sweep.py` 405 PASS (with `unfilled_slots`);
`test_camera_area11_specials_reference.py` PASS; `make test-unfilled-slots` PASS (21 unfilled, all
ledgered). Headless cards (`finf_skip_finder.py --cards a13c_00,a13c_03,a13d_00,a13d_07 1 10`, a neutral
pad): no fault. Decomp branch `slots` dd5af26b (census rule, CURIOSITIES 49 / 50).

**5. Wider than L14.** The same method over every function-pointer field (not only `w_<address>`)
finds 23 more read and never filled: new row **R13** (mostly NULL-guarded optional hooks; the door
runtime's four hooks are the one set not traced). R03 (00200360) is closed by item 3.

**Left:** none from L14; R13 (a lead). The `--hosts` list (per-host partial fills) is a lead for later
lanes, not a fault list. CURIOSITIES 49 open point: a +0x0F store through a wider store or block copy is not
covered by the scan.

## 20. Lane MISSILE results (2026-11-20): the missile launcher (C13, C05, C07)

**The model (scope item 1).** The missile's model is the global library's 0x25
(001C6120(D_0028A56C[0], 0x25), a block model: 2 blocks, 1 bone). It is exported already:
the library chain that writes `assets/scene_snow/roger/resources.emrs` (roger_banks, coat_face,
cable_scene, area00 / area02 / area04 / mid / boss / later library, tools/asset_exporters.json)
ends with `export_later_library.py`, which fills every gap between the library spans, so the
model lies in one of its read-only spans. **No exporter change and no re-export were needed.**
(Running `export_roger_banks.py` alone rewrites the file as the first link of that chain only:
every later area then faults at its library models. Re-export the whole chain, in the
asset_exporters.json order, or none of it.)

**The translation (item 2).** `src/game/em_aim_fire_missile.c`: 0018B3E0 from the byte-matched
decomp C and the original instructions (header comment: the four states, every callee, the
indirect +0x4C draw through `call`), over the EmAimFireTarget host as em_aim_fire_projectile.
Proof: `tools/test_aim_fire_missile_reference.py` (`make test-aim-fire-missile-reference`, in the
sweep): 1500 cases over the captured AREA11 images, the model / slot leaves 001C6120, 001CA6E0,
001C6150, 001AF780, anim_bone_array_setup, bone_init_default_1, 001029C0 and the SDK leaves
running their original instructions on both sides; 19857 ordered stores and callee entries, the
whole RAM and scratchpad equal; **370 of 370 reachable words** executed and 40 branch outcomes
taken both ways (the three dead words after unconditional branches and the two taken edges of the
"+0x1F0 == -1" tests, a zero-extended byte, are named in the test and checked to be exactly the
unexecuted ones); 81 callee failure cuts. A mutation check (four one-token mutants: the blast
sound id, the kind-1 scale, the +0x09 store, the slot-count compare) kills all four.

**The binding (item 3).** `src/game/em_aim_fire_missile_node.c`: the model node's bytes (+0x44 /
+0x4C read only after 001CA6E0, the +0x110 words as the behaviour stores them, the popped slot's
+0x00..+0x3F and +0x90..+0xCF as the typed EmOwnerBone) and its workers: 001CA6E0 (kind 0: +0x4C
= 001CAA00, the model from the Roger export added to its own bank), 001C6150, 001AF780 /
anim_bone_array_setup on the one slot stack during its tick, bone_init_default_1 (001C62C0), the
draw 001CAA00 (em_owner_draw_live_001CAA00 over the node's owner view) and 001AF800 at the free
(em_area11_boxes' chain). em_aim_fire_runtime: the settle accepts 0x18B3E0 and hands the record
to the node module; pool_field owns its +0xD0..+0x10F and +0x1F0 (written before read); the
tick runs it with D_00275B40 = its own +0x110 (as the walk's 001CB590). em_aim_fire_live
dispatches 0x18B3E0; em_aim_fire_binding routes a missile node's 001CA6E0 before the burning
creature's model switch; em_aim_fire_world_live serves 001EFFD0 (the blast 0x8000006A:
em_area00_fx_001EFFD0, its 001EF9D0 back through the composition; the blast node is 001E4CE0's,
variant 7). em_area11_bindings: the k_bindings row (every area's aim records bind through it, the
AREA11 return visit included) and the node module's attach. The trail 0x80000038 is the burst
001F1F60 (its mode 1 reads the missile's +0x70).

**The finder (item 4).** `tools/finc_arsenal.py run --variants missile --pad missile` (new
`--pad missile`: from frame 200, R1, Square to sub 5, a missile, Square taps 20 and 46 frames
after launch, Square again and a second missile left to fly; the detonation button is the mask
D_70003B74 = the pad word's Square, not the fire button). 27 cards (`finc_arsenal.py cards
--bases ... --variants missile`; the 19 FIN-C bases plus a00_04, a07b_00, a08_00, a15_00, a22_01,
g44, g47, g48), headless, with EM_NO_RENDER and drawn: **no fault, 25 cards fire and 19 areas
fly a missile to its end**: AREA00 (a00_04), 01 (g50), 02 (g51), 03 (g53), 04 (g52, g58, g73), 06
(g60), 07 (a07b_00), 08 (a08_00), 11 return (g49), 13 (g72), 14 (g43), 15 (a15_00), 16 (g61, g63),
17 (g48), 18 (g42, g44), 19 (g56, g57), 20 (g74), 21 (g76, g79), 22 (a22_01). Each missile goes
state 0 -> 1 -> 2 -> 3 and frees itself, its blast node lives 55 frames; strikes on a creature
(001B41F0 on a class-2 kind 1) in a07b_00, a08_00, g50, g56, g79; Square detonations (D_00810CB6 1
-> 2) in g49, g74. g46 / g47 (AREA17, the Roger scene: the player stays in +4 = 4) never fire;
g47 drawn shows a pre-existing chain-page fault (row L15). One earlier g50 run with FIN-C's
arsenal script stopped at 001399F0 (row H1, the flyer's state 3: lane FLYER's). The arsenal
trace (EM_ARSENAL_TRACE) now carries D_00810CB6, the 001E4CE0 count and the first missile record
(`em_aim_fire_runtime_missile_view`, test logging).

**The captures (item 5).** `tools/missile_capture.py` (new; FIN-D's find_capture pattern): the
fork from slot01_title, the title's LOAD GAME of the constructed card's save (its bytes are the
original writer's over the guided state; the card's start.json lists every byte the
construction changed: D_00810C64..C72 = 1 (every arsenal item), D_00810CA4..CA7 = 02 FF FF FF
(the missile launcher as the MULTIPLE ATTACHMENT page commits it), D_00810CA8..CB1 = 20 shells, 18
grenades, 5 tanks, 0 fuel, 6 missiles; nothing is written into memory), then the missile script.
Kept in decomp `build/fork_refs/missile/`:
* `m_g50` (AREA01 sub 1, the flyers and Gunners): the first missile kills the Gunner [15] (behaviour 0x147390; lane LASTSTATES' correction) 50 ticks
  after launch (HP 250 -> 0), the second hits a wall.
* `m_g74` (AREA20): the first missile is detonated by Square 72 ticks after launch (D_00810CB6 2,
  state 2 from the flight), the second flies until its timer ends (+0x28 0xB3 -> -1).

`tools/missile_compare.py <job>` runs the port on the same card and pad and compares from each
side's control row: **both captures are equal on every missile tick** (m_g50 137 ticks, m_g74 256:
the record the pool hands out, +4, +0x0D, +0x1F0 (the sound's track byte), +0x20 (the trail
record), +0x28, +0x34, +0xB0..+0xB8 and +0x70..+0x78 bit for bit, D_00810CB6, the counter
D_00810CB0, the count of live blast nodes), and m_g50's struck Gunner [15] (+4 / +5 / +6, HP,
position) is equal on all 1099 ticks. Only rand() differs (from the load, as every card capture)
and in m_g50 the player's health changes one tick earlier in the port at +467 (a creature's hit,
the load's frame phase). Not fed the capture's rand() words: the port's own stream already plays
the same course; with `--capture-rands` the words are offset against this job's control row and
the aim parts (the compare is kept without them).

**Not done:** the lock-mark vf23 capture (FIN-C's open question: the ambient vf23 at 00199220's
001DD170 with the DELTA sight near a Gunner) needs a breakpoint read of a VU0 register in the
fork; not attempted (the missile launcher and the DELTA sight cannot be fitted together).

**Gate** (the commit): `make -j8 INC=1` zero warnings; test-start-at, test-newgame-control, test-norender-equal, test-fast-from PASS; test-aim-fire-live, test-aim-fire-world-live PASS; `watch_takes.py --check test1` 17212 / 17212; g20: g73 4191 / 4192, g74 3736, g75 3864, g76 6383, g77 12864, g78 15530, g79 6603, g80 28171; g16 g59..g68 all on the row; g18 `--steer g41` g42..g58 all on the row; test_sweep 405 PASS (the new missile oracle among them).

**Left:** K15 (the user's own missile play), K4 / K5 for the other units, L15 (g47 drawn), the
lock-mark vf23 capture.

## 21. Lane GSSTRIP results (2026-11-20): the barrier inside a span (C12)

**The packets.** `x_flame_g76` faults one frame after R1. The frame's ops (a temporary dump, scratch):
object unit 00C24900 (an AREA21 model drawn every frame; em_owner_draw_live -> em_gfx_object_unit)
kicks its strip as the object kernel's template does (PRE PRIM 0x03C, per vertex TEX0 ST RGBAQ XYZF2);
triangles 250 and 251 of its 290 carry TEX0_1 = 0 (TW = TH = 0: the one texel at GS address 0, the
first pixel of FBP 0; STATIC_WORLD.md / LEVEL8_PORT.md already show zero TEX0s in the original's vertex
records). The port writes each strip triangle as PRIM plus its three vertices (PRIM again and the last
two repeated); for the GS that is one span (a PRIM rewrite and the same TEX0 again end none, GS_EXACT.md
3.7). In a frame whose field is FBP 0 the recorder orders each of the two reads after the bands that
drew block 0 (a barrier); when block 0 was drawn since the last barrier (seen in the FBP-0 frames right
after R1 with the flamethrower unit fitted: 4 frames, then again from about frame 540, R2) the second
barrier falls with the first triangle queued, and the parser refused ("a barrier fell inside a span").

**The GS behaviour.** The GS has no barrier: the strip goes on, one span. A barrier is the workers'
ordering only. The model's span decides one thing of its own, the STQ grid (3.7); texels are read from
memory with every earlier primitive drawn (4.8), whatever the span.

**The fix** (src/gs, port commit below). `barrier_in_span` (em_gs_world.c, used by the direct worker and
the parse alike): a measured end right after the barrier still ends the span there
(span_ends_after_barrier, unchanged); otherwise the span ends at the barrier as a boundary of the model's
own (`em_gs_span_break`, em_gs_raster.c: span_end as an unmeasured boundary, a chain). If the chain's
grid decision would differ from the unbroken span's, the frame faults (strict: "the grid decision depends
on") instead of drawing other pixels. The GPU model's stream replay (em_gs_gpu_pack.c) breaks the same
way; the live GPU path draws the parser's list, so it follows. `make test-gs-world` strip_barrier_case
(new; it fails on the old code): TEX0_1 = 0 strip triangles reading the field's first block, varying and
constant Z, the same memory directly, listed and with 3 workers; one Z then another faults.

**Evidence.**
- The 8 frames dumped around the first breaks (EM_GS_STREAM_DIR, seq 198..205 of `x_flame_g76`, 4 with a
  break) drawn on one EmGs with every barrier ignored (the GS's unbroken spans; a scratch differential):
  the 4 MiB local memory equals the live frame's (6 workers, list, breaks) in all 8, 0 words differ, no
  span fault.
- The GPU model: those 8 frames identical (gs_gpu_replay; the two TEX0 = 0 triangles go to the CPU as
  feedback spans) and port main's 66 dumped frames identical.
- **The original** (tools/gsstrip_capture.py, new: LOAD GAME on the card in the fork, FIN-A2's card
  policy, FIN-C's pad, software renderer; decomp build/gspics/orig/gsstrip/x_flame_g76/r100..r118 and
  build/fork_refs/gsstrip/x_flame_g76, kept). The card's bytes over the g75 arrival state: C64..C72 = 1
  (every unit owned), CA4..CA7 = FF 06 04 07 (flamethrower, radar), CA8..CB0 = 20 / 18 / 5 / 0 / 6
  (card_start.json). The rand() words align frame for frame (port f<F> = the original's loop top
  control + 2 + F), and with EM_START_AT_FIELD=0 the fields before R1 (f100..f105) equal on 104,675 ..
  108,382 of 114,688 pixels (the player's and the NPC's pose and the blinking panel lights differ). The
  break frames (f107, f109, f111, f113) are **not comparable**: right after R1 the original cuts to the
  aim camera at once (from loop top control + 104) while the port plays about six frames of the weapon
  raise in the old camera (f106..f111 match no original stop: at most 5,325 pixels), and in the aim view
  the original draws the radar (CA5 = 6) where the port draws none (f118 against loop top +116). Both are
  outside the GS model: new rows for the orchestrator (the R1 aim-camera cut; the radar in AREA21).

**Finder** (`finc_arsenal.py run --bases g76,g79 --variants flame,delta`, drawn and `--norender`): all
four cards play to the pad's end, no fault (sub 4 fires: 4 / 2 tanks, 001E3630 bursts peak 8 / 5).

**Gate** (the commit): `make -j8 INC=1` zero warnings; test-start-at, test-newgame-control, test-norender-equal, test-fast-from PASS; every test-gs-* target PASS (test-gs-world with the new case); the GPU replay of port main's 66 dumped frames identical; `test_gs_second_half_reference.py` full PASS (13 points pixel for pixel); `watch_takes.py --check test1` 17212 / 17212; g20: g73 4191 / 4192, g74 3736, g75 3864, g76 6383, g77 12864, g78 15530, g79 6603, g80 28171, and the same drawn (EM_PICTURE_DUMP=1) with no fault; g16: g59..g68 all on the row; g18 --steer g41: g42..g58 all on the row; test_sweep 404 PASS.

**Left:** the original pixel comparison of a break frame (after the two rows above, or from a state
where R1 is already held); the two new divergences (R1's aim-camera cut, AREA21's radar); **both closed by lane AIMVIEW (section 23): this capture pressed the pad 5 frames early against
the port, the port's camera and radar equal the original's; the break frames compared there**.

## 22. Lane PAGEWALK results (2026-11-20): drawing-only faults (L15), the drawn card sweep

**L15's cause.** The packet the page could not walk is AREA17's creature haze 001E04E0 (decomp
src/func_001E04E0.c, byte-matched; port em_area17_creature_haze.c), drawn by 00133E30's move 0
(00134300) in phase 1 while the player stands more than 94 units from (340, 270) (ctl+0x5C,
00134090). Its list opens with 001D6B10(3, 0x258000, 8, 8)'s packet, whose GIF A+D writes FRAME_1
(register 0x4C: render into the texture page 0x258000), then 15 CNT rows of strips and 001D1F20 /
001D1FF0's packets, which REF the frame's draw environment back (the GS block, 0x19 quadwords): the
shape of a slot-0xFFF pass and of AREA16's water chain (PORT-BUGS, bf3c14a8). It reaches 001CAAC0
through the runtime's two-argument route (em_area01_live's light service ->
em_owner_draw_live_001CAAC0_packet), which filed a non-unit list on the page by depth but did not
register it as a pass, so the walk met FRAME_1 outside a pass and refused it.
**Fix:** `own_environment` (em_owner_draw_live.c): a non-unit list whose first CNT carries a VIF
DIRECT whose PACKED A+D packet writes FRAME_1 sets its own draw environment and is registered with
`em_rcl_page_pass` after the depth insertion, as the water's; the GS model draws it in pass mode at
its depth position. Lists without their own environment are unchanged.

**Why the chain never met it.** The haze is a rare idle event: in move 0's step 1, phase 0 turns to
phase 1 only while the clip word +0x2C is clear and the clip frame is at most 130 (step 0 picks clip 6,
or clip 0 one time in 16, by rand()); then the cry 0x84B and the ring easing from 10 to 80, ~70 frames
of 001E04E0. With the card's neutral pad and the port's own rand() after the load it came at +1045
(frames 2668..2736), at the creature's third move-0 visit. The guided takes never rolled it: chain g17
drawn through g48 (with a haze counter, test logging) ran 001E04E0 zero times over g45..g48 (37589
frames, every take on its row as before), and the original's own course from the card (captures
pw_g47_idle 1200 ticks and pw_g47_long 3000 ticks, decomp build/fork_refs/pagewalk/; the port fed its
rand() words keeps the creature [58]'s states equal and runs 001E04E0 zero times in those 3000) never
reaches phase 1 either.

**Pixel proof: open (K16).** No original recording holds the haze. The GS memory of pw_g47_idle at
rows 1000 / 1050 / 1080 / 1110 (decomp build/gspics/orig/pagewalk/pw_g47_idle/, software renderer)
shows the scene's camera without the haze; the port's fields there are not equal (29..52 % at the
same row): the port's cinematic runs ~21 frames ahead at host disc speed (with
EM_PS2_DISC_DRIVE_TIMING=1 it lands within a frame: 42..65 %), and the rest is the character's
shading and pose, the snow and rand(). These frames are not the haze's and are not a proof either
way; L10-type residuals of a card start. A capture that rolls the haze (K16) is the proof.

**The scene's timing from a card.** From the same card and pad the scene places the player at
(134.5, 219.6, 271.9) at +2572 in the port and +2594 in the original (pw_g47_long), then both at
(126.5, 220.0, 271.0) near +2900: the same course ~22 frames early, as the cinematic's frames above
(the disc at host speed, allowed by the 2026-09-27 decision); not a new row.

**Fail-stop exits (item 2).** A fault latched outside the game task (the frame close's chain page)
stopped the task silently and the headless process idled until a finder's cap. em_scene_bindings'
stopped task now prints the task's own line "em_scene: FAULT at ... (fail-stop)" once and, in a
headless run, requests the quit; main returns 1 when the scene faulted in a headless run. Checked:
the unfixed g47 card now exits with status 1 at the fault (20 s) instead of hanging.

**The drawn card sweep (item 3).** `tools/pagewalk_sweep.py` (new; a discovery tool): every folder of
build/start_saves, LOAD GAME headless with the picture drawn (no EM_NO_RENDER), a neutral pad for 3000
frames from control. 207 folders: 6 are no start point (a02c_00, a02c_01, a04e_00, a04e_01, k00, k01,
refused by name), **201 / 201 play to the pad's end with no fault line** (2.6 h of CPU, 4 at a time).
FIN-C's arsenal cards drawn (`finc_arsenal.py run`, its default pad, the 152 cards x_<variant>_<base>
of its 19 bases and 8 fittings): 148 play to the end; 4 stopped in the GS frame ("a barrier fell
inside a span": x_flame / x_delta on g76 and g79, AREA21 with the flamethrower) on a binary from
before lane GSSTRIP's merge: that is C12, fixed by GSSTRIP (section 21); on the rebased branch the four
play to the end (the flamethrower fires 2..4 tanks). The missile script (`--pad missile --variants
missile`, lane MISSILE's 27 bases): 27 / 27 to the end, no fault. No other fault message anywhere.

**Tools.** `tools/pagewalk_sweep.py` (the drawn sweep). `find_capture.py` takes a job's `dir`
(captures in decomp build/fork_refs/<dir>/, GS memory in build/gspics/orig/<dir>/<job>/) and the jobs
pw_g47_idle / pw_g47_long; `find_compare.py --gs` names such points `<dir>/<job>:<row>`;
`compare_gs_frame.py` writes their diff picture with the slash replaced. The card's alignment:
`find_compare.py pw_g47_long --capture-rands -1 --shift 0` (the creature [58] equal on every
compared tick; the default shift 1 and offset 1 are one tick off for this card).

**Left:** K16 (a capture that rolls the haze: the pixel proof of L15's pass).

**Gate** (the commit, rebased on main 4db2c5cf): `make -j8 INC=1` zero warnings; test-start-at,
test-newgame-control (locked_ticks 1301, 9.599849), test-norender-equal, test-fast-from,
test-unfilled-slots PASS; `watch_takes.py --check test1` 17212 / 17212; g20: g73 4191 / 4192, g74
3736, g75 3864, g76 6383, g77 12864, g78 15530, g79 6603, g80 28171, and the same drawn
(EM_PICTURE_DUMP=1) with no fault; g16: g59..g68 all on the row; g18 --steer g41: g42..g58 all on the
row; g17 --steer g45 drawn: g46..g58 all on the row (g45 667 / 1819, the card stretch), no fault;
test_sweep 406 PASS (area01_light_live's bridge stubs em_rcl_page_pass, now reached from
caac0_packet).

## 23. Lane AIMVIEW results (2026-11-20): R1's aim cut (L16) and the AREA21 radar (L17)

**Verdict: neither is a port difference.** Both came from the first GSSTRIP capture's pad timing,
not from the camera or the radar.

**The cause.** The port reads `EM_START_AT_PAD` row f in its iteration f + 4 (D_00810E70 holds it
after that step, measured: em_start_at presents the row at t - 2, two frames before the game's
pad word shows it), and
the port's iteration t is the original's from loop top control + 2 + t (the rand() words, GSSTRIP).
tools/gsstrip_capture.py pressed each row so that the original read it at loop top control + 2 + f,
5 frames earlier: in the first capture (decomp build/fork_refs/gsstrip/x_flame_g76) the R1 stance
0x1D and the camera action 1 (D_008101E0 = 1, 00197D20) start at the port's iteration 99, in the
port at 104. 001607D0 enters the stance in the same iteration that first shows R1 in D_00810E70, in
both. Everything after R1 was compared 5 frames apart: the port's
"old camera" frames f106..f111 were the original's f101..f106, and at f118 the port's raise had
not yet reached the radar (it appears 17 frames after the stance).

**The fix (tools only).** `tools/gsstrip_capture.py`: `PORT_READ = 5` (each row is pressed where
the port reads it), the per-tick table also holds the camera block D_008101E0..E7 and the player's
+0x230, and `GSSTRIP_LANE` picks the capture folder. `tools/capture_gs_original.py`:
`GSPICS_TIMEOUT` (a loaded machine timed out a GS read at 120 s). `EM_ARSENAL_TRACE` (test logging)
now also writes the pad words, the player's +0x230 / +0x236 and the camera block bytes.

**Evidence.**
- **The card, re-captured** with the fixed mapping (decomp build/fork_refs/aimview/x_flame_g76 and
  build/gspics/orig/aimview/x_flame_g76, r100..r118, kept): the camera block D_008101E0..E7, the
  player's +4..+7 and +0x230 equal the port's on every one of the 120 ticks from control (port
  after-step t = the original's loop top control + 3 + t; the stance and the camera action 1 at t
  104 in both, the camera state 1 -> 2 at t 120 in both), with the port's pad unchanged.
- **A played take** (no constructed state): g79's R1 at row 643 (AREA21, the guided run's shotgun),
  chain g20 drawn (`--gs-dump g79:636..660`) against the original at rows 638..652
  (`capture_gs_original.py`, decomp build/gspics/orig/aimview/g79_area21_phase3, kept): every field,
  the aim cut at row 647 included, equals on 114,656 .. 114,679 of 114,688 pixels, largest channel
  difference 2..6 (scattered single pixels before R1 as after it: the residual class of
  test_gs_second_half_reference's pins, DRAW_LIST_AUDIT.md section 4).
- **The radar** (CA5 = 6): with the port's pad moved 5 frames earlier against the first capture
  (the same alignment by the other side), the port draws the radar from f116, the original's first
  radar frame; inside its ellipse (9,883 pixels) the 369..404 differing pixels are the window and a
  panel light behind the translucent radar, which differ in f114 / f115 before the radar too; its
  rings, blip and arrow are equal. No played take fits the radar: the guided run keeps CA5 = 5
  (cards g73..g80), so the constructed card is the only evidence, as for L05.

**The break frames of C12** (`x_flame_g76`, the port's own pad, against the re-capture): f107
114,342, f109 110,804, f111 105,067, f113 99,547 of 114,688 equal (f100..f118: 97,288 .. 114,342).
No difference touches the aim camera, the player or the GS model's chain: they are the classes a
constructed card's LOAD GAME start does not reproduce, all visible before R1 as well: the NPC's and
the idle player's pose (f98..f100: about 6,500 pixels, gone once the stance resets the player's
clip), the blinking panel lights, the breath puff (f109), the sea through the windows and the lens
flare's brightness in the aim view. Each depends on a count the load runs (the original's disc
load is longer: section 11 "Load lengths"); none is in a played take's frames (above). Not
followed further here: a card start is a test aid, not evidence.

**Gate** (the commit; src/ gains test logging only): `make -j8 INC=1` zero warnings; test-start-at, test-newgame-control, test-norender-equal, test-fast-from, test-unfilled-slots PASS; `watch_takes.py --check test1` 17212 / 17212; g20: g73 4191 / 4192, g74 3736, g75 3864, g76 6383, g77 12864, g78 15530, g79 6603, g80 28171, and the same drawn (EM_PICTURE_DUMP=1) with no fault; g16: g59..g68 all on the row; g18 --steer g41: g42..g58 all on the row; test_sweep 406 PASS.

**Left:** none for L16 / L17. The card-start classes above are a property of a constructed card
(not a row); a radar capture from a played state would need the user's thorough run to fit it.

## 24. Lane FIN-G results (2026-11-20): the rare edges (R04, R06, R07)

No src/ change: all three rows are settled by reading local data, and nothing reachable was
left unported. Tools (new, read the decomp's local extraction and captures, print counts,
locations and distances only): `tools/scan_sound_tone_flags.py`, `tools/scan_grid_no_span.c`,
`tools/scan_vu1_erleng_margin.py`, `tools/scan_owner_references.py`.

**R04, SPU2 noise: unreachable.** `em_spu2_output` refuses a nonzero NON mask (command 0xD of the
IOP exchange). The only writer of the driver's NON image (D_0027F740 +0x10) that sets bits is
00115850: a note-on whose tone record has flags bit 0x02 sets the voice's bit and queues command
0x33 (00115E50 and 001176E0 only clear it; the flush in 001152D8 sends it). The scan walks every
program (music and SFX regions) of every bank of the 40 SShd containers of the extraction
(115 banks) and the one loose bank (chunk01 f00_id06): 5,771 tones, flag bits seen 0x01 (442),
0x20 (44), 0x80 (5,179); **no tone has 0x02**. No other code writes the image or sends 0xD
(001157F0's callers, 00119400's two wrappers send 0x20 / 0x21). The SFX exporter's reason 5
(`noise`) therefore never fires on the game's data; the refusal in em_spu2_output (an
experimental opt-in comparison path that the Original profile never selects) is a guard, not a
gap. No capture or implementation needed.

**R06a, 0019DB50's no-span path (also 0019D330 / 0019D770, one grid walker shape): not
reachable by a player.** The path needs all six direction spans to cover the whole node table.
The span of direction i depends on one axis's two keys only (0019F1A0 ranks each point per
table), so the condition separates per axis: the lower endpoint must rank below the table's low
bound and the upper above its high bound. `scan_grid_no_span.c` takes every boundary coordinate
of every grid (34 EMCL files, plus and minus one ulp) as a key and computes, per axis, the
largest span any key pair can give: it equals the node count only for a key within a few units
of the area's collision box face at one end and of the opposite face at the other, in **all
three axes at once** (slack at an end: 0 to 361 units; the minimum such segment is the space
diagonal between those slices: 157 units in AREA03 sub 2, 174 AREA07 sub 3, 209 AREA16 sub 0,
271 AREA15 sub 0, 326 AREA19 sub 1, 361 AREA06, up to 1,212 AREA01 and 1,760 AREA13). Query
endpoints are actor positions inside the level (the camera, sight and climb queries), so the
segment would have to run from one box corner to the opposite corner; an actor sits at the
extreme y of the box (ceiling top, lowest floor face) only at a floor or ceiling vertex. The
drawbridge EMCL has no rank section. Not proven impossible for a constructed query; the
original itself walks its caller's registers there (CPU garbage over millions of cells), so a
reachable case would also have crashed the original. Kept as the fail-stop.

**R06b, 001CE860's clip lane with exponent 255 (AREA06's strip): not reachable.** The lane is
the result of the VU0 multiply-accumulate chain (`a6_transform`). In `em_ee_float.h` a finite
operand pair never gives exponent 255 (overflow lands on +-0x7F7FFFFF); the lane can be 255
only if the point or the cull / view matrix word already is (Inf or NaN). The strip points come
from game float arithmetic (EE COP1 saturates to +-MAX) and no static table holds one; a
non-finite word could only come from raw integer data read as a float. No recording ever
latched fault 6 there. Kept as the fail-stop.

**R06c, ERLENG of zero:**
- *Grid* (`emvup_grid_program`, the background): d = x row0 + y row1 + zoom row2 with the view
  matrix rows (a rotation with one row doubled, invertible) and zoom the render context's
  +0x2468: 480.0 at every 001D25F0 call but two (224 / tan(fov) and scale / tan(angle / 2), both
  nonzero and finite). d = 0 would need x = y = zoom = 0; x, y run from -256 / -112 in steps.
  Unreachable by construction.
- *Floor and ripple* (AREA01's floor fields and ripple surface; the AREA00 surface program has
  the same vertex): d = point - VF16 (the packet's light / origin row). Over every floor and
  ripple run of the 18 AREA01 captures (144 + 19 runs, 20,736 + 54,720 vertices), **zero operands
  0, smallest |d| 18.8 (floor) and 44.3 (ripple) units**. A zero needs a lattice vertex exactly
  at the origin row's x, y and z. Kept as the fail-stop (the streak programs already drop
  that one primitive, AREA19_PORT.md 1); not met by any recorded state, and no state was
  built that can make it.

**R07, owners with no static reference:**
- **AREA17 0x8235E0, 0x823860, and 0x823580 / 0x8236F0 / 0x823800: unreachable.** Searched as
  aligned words in the boot ELF and all 19 overlays, and as LUI / immediate constants in all
  their code: 0x8235E0 and 0x823860 occur nowhere in AREA17 (their only words are in the boot
  table D_00259C74[0] (0x30-stride records, indexes 29 / 30; the table is indexed by the area
  number, so it is area 0's, 001EF9D0) and in AREA08's and AREA21's own images); 0x8236F0 and 0x823800 occur only in the 0x2C-stride record words at 0x82848C and 0x8284B8,
  0x823580 at 0x828460, which sit 0x2C apart, the size of a deferred record (three consecutive records of one item at
  0x828438).
  **No word or constant anywhere names 0x828438 or any of the three record addresses** and the
  area's deferred list (the only way an item loads) holds one item, 0x826280, which spawns none
  of the five. All 43 + 6 placement and deferred records carry explicit behaviors (none zero) and
  none is one of the five; the script walk of the area (route_census `_wg_scripts`) has no
  op 9 record naming them; the static census has no caller. They are leftover owners of
  effects that nothing spawns (cut or unused content; CURIOSITIES candidate: a group of three
  effect emitters at 001EFD20 effects 0 and 1 and a ring on 001D04B0, and two matrix packets on
  001D04B0 / 001CFB50, all unspawned). The port translates them and has them behind the hook
  block; nothing to bind.
- **AREA08 0x8235E0: reachable, already ported** (the row's "no static ref" was stale: the
  census's table gives it "script 0x825880 op09 record 0x825A00"). Script 0x825880 is started by
  0x823630 (a code constant at 0x823770), the door owner 0x823870's helper (door [6], when its
  +0x0B bit 2 is set), and the script's two op 9 callbacks are 0x823580
  and 0x8235E0 (the +0x110 object's +0x7C by -0.2 / +0.2). The port has both
  (`em_area08_route_00823580` / `_008235E0`, oracle-tested against the original instructions in
  `test_area08_route_reference.py`: rise / fall over the float classes, NaN included) and binds
  them (em_area01_script_live.c case 0x823580 / 0x8235E0 and `dispatch_a08`). Never executed by a
  recording (C10): a recording gap, not a port one.

**Gate.** Docs and tools only (no src/): leak scan and `check_no_disassembly.py --staged`.

**Left:** none. For decomp `docs/CURIOSITIES.md`: AREA17's five unspawned owners above (a
deferred item with no list entry, and two owners nothing names): `unreachable`, evidence the
scans in this section; and the absence of any NON (noise) tone in the game's 116 banks.

## 25. Lane ENDING results (2026-11-20): the ending's handoff and the door runtime's hooks (L13, R13)

**1. L13 (closed): what the 66 frames were.** In chain g20 the step from the credits' end to
the pictures (task 0's +A 2 -> 3, the area bytes 0B 00 00) showed 79 original frames against
the port's 13. Neither part is the game's code:
- 49 frames were the comparison aid's. 001AD740's state 0 and state 1's 0x30 wait draw nothing
  (no hook steps for 50 frames after the ending script); EM_START_AT_PHASES read the gap as a
  load it could not anchor ("not anchored"), so the labels ran 49 behind through the credits.
- 18 frames were module 0x37's two disc reads (header INDEX.IDX 0x37, busy 6; chunk 273
  sectors, busy 12; guided take g80's drive table, decomp `build/drive_replay_guided`). The
  replay keys a read on the recording's counter within 2; 49 behind, it served neither, and
  the load ran at host speed, 10 frames against the take's 28.

**2. Fix.** The comparison aid (em_start_at.c, em_frontend.c's frame tail): per frame it notes
whether a load or the ending's task ran; a gap of more than 8 frames in the ending with no load
is counted on the clock (EM_START_AT_FRAMES); module 0x37's load is anchored at the frame whose
start first saw the load over (the recording's row 20000), not at the first step, which comes
two frames later (picture 1's first draw). The drive switch (em_module_loader MEASURED) now
holds module 0x37's two reads, so the switch alone loads it in the take's 28 frames (chain g21
`--no-loader-replay`: the same 30-frame step gap as with the replay). No game code changed.

**3. Proof (the take's rows).** Chain g20 with EM_AREA_CHANGE_LOG: every change of task 0's
+A / +B from the first +9 = 3 tick lands on the take's counter offset (rows 8244 + 0, 1, 49,
11663, 11727, 11728, 11757, 19022, 19086, 19515, 19579, 19580; D_00275BD8 over rows 19973 ..
19999 in both). The trace's +9 / +A / +B equal the take's on every traced g80 row from 8200
except the last two (28266 / 28267: the card save, hardware time, SAVE_GAME.md 6.2). The loader
replay serves 60 of 82 entries, all at the recording's counter, 0 reads with no entry (before
58, 2 off the counter, 2 with none). The resync at 74312 is now a no-op but for the two
drawn-nothing frames (labels 74314 on), and the card module's anchor at 82156 lands exactly
(82154 -> 82156 before). `tools/fine_load_frames.py g20`: 3 of 3 loads equal, the handoff
31 / 31 (the tool now skips the ending's first frames, a head row to an end row).

**Decision (code vs drive).** Every step of 001AD740 at the handoff is code and was already the
original's; only module 0x37's reads are disc time: host speed by default (10 frames), the
take's 28 under the PS2 disc-drive timing switch (LAUNCHER_OPTIONS.md, FIDELITY_FEATURES.md
"The ending", MODULE_LOADER.md 1.7, AREA21_PORT.md "Ending 4", STARTUP.md).

**4. R13 (closed): no door path reads the four hooks.** EmDoorOriginalRuntimeHooks `kickoff` /
`script_tick` / `script_start` / `transition` are read only by em_door_original_runtime.c's four
relays, which reach 001BC350's driver (em_door_original_tick) only through
em_door_original_runtime_tick / _load; no built game source calls those (tests/door_original_test.c
and tools/test_door_original_runtime.py do). The one host that opens the runtime, AREA11's fence
door (em_area11_door.c), opens it for its resources alone and runs 001BC350 with its own bound
workers (h_kickoff, script_tick, script_start, h_transition); the other areas' doors
(em_area01_door_live.c) never touch the runtime. Every relay also fail-stops on NULL.
`tools/unfilled_slots.py` now scans every function-pointer field not named `w_<address>` in the
same clang pass (ledger `tools/unfilled_pointers.json`; `make test-unfilled-slots` and the sweep
check both ledgers): 25 read and never filled, SLOTS's 23 plus EmStaticWorldDraw `kick` and EmSwc
`trace` (NULL-guarded taps); 16 `boundary:`, 9 `dead:`, none reachable. WHOLE_GAME_LEDGER.md
section 7.

**Gate** (the commit): `make -j8 INC=1` zero warnings; test-start-at, test-newgame-control,
test-norender-equal, test-fast-from, test-unfilled-slots PASS; `watch_takes.py --check test1`
17212 / 17212; g20: g73 4191 / 4192, g74 3736, g75 3864, g76 6383, g77 12864, g78 15530, g79
6603, **g80 28169 / 28169** (2 fewer compared than 28171: rows 20000 / 20001 have no port step;
before, the step standing for row 20002 was compared as row 20000); g16 g59..g68 all on the
row; g18 `--steer g41` g42..g58 all on the row; `test_sweep.py` 406 PASS.

**Left:** the card screen's save at g80's end (+A 5 still at the take's row 28266; card hardware
time, SAVE_GAME.md 6.2); card module 0x2A's reads (busy 1 and 8 in g80's table) are not in the
measured table (the switch loads it at host speed; the replay serves them). **The title chain is not
exact on main:** `watch_takes.py --check --root ../extermination-decomp/build/guided_play g01_title_newgame`
leaves the recording at segment 1197 (AREA06 sub 1, guided take g60 row 340: heading 0.393 off,
then 22.25 away after the next load) and stops there, 522,459 of 522,522 compared ticks; segments
1..1196 exact. The same run of a binary built from main 7df1fb6f without this lane's changes
leaves at the same segment, offset and numbers, so it came in with a merge after 2026-11-19's
1464 / 1464 (IOP_STREAM.md), not from this lane (its changes act only under EM_START_AT and on
module 0x37's reads). Chain g16 (card g59) plays g60 on the row; the continuous play's state
before g60 differs. For the orchestrator: bisect the merges since then. **Found and fixed: section 27** (lane TITLEFIX: a stale
opening request from the AREA11 return held D_008106B3).

## 26. Lane CREATURES results (2026-11-20): the flyer's death, C09's byte, the other creature states

**Tool.** `tools/creatures_capture.py` (new): flyer_capture.py's session (title, LOAD GAME of the port's
start card, control; hidden, the run lock) with more closed-loop policies: `flee` (stand, then run from
the nearest heavy beast; `near` / `far` hysteresis, `burst` / `creep` for a slow walk away first),
`shoot` (the 'kill' aim at the job's records, with R1 then R1 + SQUARE to select the fitted LOWER unit)
and `focus` (the 'kill' aim **held on one record until it dies**: 'kill' re-targets whenever its flyer
flinches or leaves 150 units, which spread fl_a19c02_kill's six hits over three flyers). Played, not
constructed: no memory written. `tools/find_compare.py` reads its jobs (the same layout as FLYER's).
Captures in decomp `build/fork_refs/creatures/<job>/` (kept forever).

| Job | Card, policy | Ticks | Result |
|---|---|---:|---|
| c_a19c02_focus | a19c_02 (AREA19 sub 0, flyers [25] .. [27]), `focus`, shift 0, no rand feed | 8999 | **equal on every tick** (health, the player's +0 / +4 / +5, position, rand(), pad, each flyer's +4 / +5 / +6, HP, position and +0x1F0 .. +0x26F): eight hits on [27] (seven: 0013B420 then the flinch 0013B5B0; the eighth lethal), the death **0013B790** (+4 2 +5 2) at +2694 and the free **0013B9A0** (+4 3) at +3299; then [25] down to 15 HP. 423 samples have no port row: the freed record [27] reused by other nodes (+3 0, another callback), which the port's trace does not list by kind; no fault |

**C09: D_0081050C is not a difficulty byte.** It is the player record +0x25C (0x008102B0 + 0x25C): the
gait step 0..3 of 0017BC40 (the walk / run blend), written by about 75 byte stores in the player code
(0x00161000 .. 0x0021F600: 0, 1, 2, copies of +0x23F, the blend's step up / down; a scan of the boot
ELF and the 19 overlays for stores to it, by constant base and by +0x25C offset). Measured on the
original (scouting, played): a full stick gives gait 1 / 2 / 3 after 0 / 6 / 15 ticks and 0 on
release. So the beast's jump aside 00144C20 is reachable: 001429D0 (behaviour 2) takes it when the
beast is within 15 units, the player inside its 45-degree front cone, the gait is 3 and the player's
heading is within 45 degrees of the beast's (he runs straight away from it), and the landing probe
0019AD00 is clear. The same byte picks per-gait entries in 001B3F10, 001418F0, 0013D980, 001333F0,
001469B0, 0014BB10 and AREA02's 00824D10, whose decomp comments still call it a difficulty index
(**follow-up**: correct those comments in the decomp, behind its build gate; the decomp's CURIOSITIES 47 is updated, decomp branch `creatures`). Six scouting plays from
g43 (scratch, deleted) reached behaviour 2 within 13.8 units while the player walked, and gait 3 while
he ran, never both: the stalking beast (about 0.2 .. 0.5 a tick) is slower than the running player
(about 0.8), and standing within 27 units at gait 0 makes it attack instead. Left to **K17**.

**Conditions read from the decomp C for the states not reached** (for K18 / K19 and the thorough run):
- The leaper's hit check 00141A30: a lethal hit gives +4 2 +5 2 (00140A90) when its block +0x80 bit 1
  is set and the hit has neither 0x8000 nor 0x2000, else +5 1 (001408D0); a hit with 0x2000, or 25
  damage within the 25-tick window (or a 0x8000 hit) gives the stagger +5 0 / 1 by that bit. Played on
  g55 (scouting): the handgun does 5 a hit every 16 ticks, five in a row stagger it (+5 0, already
  proven), and the player (60 HP) dies before twenty hits kill one.
- The Gunner's 0014BE20 is the same rule (+4 2 +5 1 = 0014A9A0 on a stagger with its +0x81 bit 1 clear,
  or on a death with +0x87 clear); 250 HP, so the handgun never staggers it. Its swipe 0014A0D0 (+5 8)
  comes from 00147B50 at 20 units in its front when the player's health D_008104D8 is 100 (or its grab
  probes 0014C130 are blocked); the g50 card has 55, so it grabs instead. (Lane LASTSTATES' correction,
  section 31: D_008104D8 is the infection, not the health; g50's infection is 46 and its health 55.)
- The shotgun selection by R1 + SQUARE works on g55 (the shell count CA8 falls), but the scripted aim
  did not land a shotgun hit; not pursued.

**Not attempted (context):** the large creature 0012E3A0 / 0012E840 states and grab kind 0 (AREA19),
the AREA07 / 08 / 13 / 19 overlay owners, every C11 boss state and L08's cannon / overheat: K7 / K8.

**Gate:** no `src/` change (tools and docs only); `make -j8 INC=1` builds (zero warnings) for the
comparison.

## 27. Lane TITLEFIX results (2026-11-20): the title chain's segment 1197 (a stale opening request)

**1. The cause.** Merge 359ffcef (lane FIN-A, commit d606415a, "AREA11 opening: load its
timeline data when a loaded game starts the controller") called
`em_opening_runtime_begin_loaded` from em_area11_bindings.c's tick_opening on every tick with
the controller 00823E80 at +0x04 = 1, +0x05 = 0. After the opening that is the controller's
standing state on every AREA11 visit: state 1 asks 001BA1C0 for event 0x39 (D_00810791), finds
it 0xFF and returns before its switch, every frame. On the guided run's AREA11 return (take
g49, AREA11 entry 3, title-chain segment 1058) the call therefore requested the opening again
(run.log: a second "opening: original AREA11 controller 0x00823E80 ready", no "complete"), and
`em_opening_runtime_busy()` stayed 1 for the rest of the run. That is one of the port's legacy
gates of D_008106B3 (em_player_frame.c, em_player_0015BCF0); with it set, 001AE7E0 classifies
no START, so g60's START at row 311 (the take's task +B 1 -> 3, the status screen, at row 313)
opened nothing and the stick-left of rows 337.. turned the player instead: heading 0.393 off
(pi/8) at row 340, the stop at segment 1197. No START was pressed between g49 and g60
(take.rec: 0 START rows in g48..g59), which is why nothing showed for 139 segments, and why
chain g18 (`--steer g41`, through g49 to g58) and chain g16 (card g59, after the return) stayed
on the row.

**2. Fix.** The request moves to the script's start: tick_opening's 001BA1A0 worker (the
controller's state 1, +0x05 == 0, after 001BA1C0 found the event byte not 0xFF), before the
script host starts, so the timeline's data are still in place before the script's first
0022EC30. New Game's own request is pending there (begin_loaded returns at once); the clear
save's New Game+ starts the script and gets its data as before. Proof: the NG+ run (EM_START_AT=g80
on a copy of the clear save, `EM_START_AT_RELOAD=8600`, `EM_RELOAD_TRACE`: the opening, control,
the death, LOAD GAME into the opening again) gives a per-frame trace byte-identical to main's
(12,641 frames), so FIN-A2's k11_ngplus comparison (section 11) holds unchanged.

**3. Guard.** (a) A fail-stop: an area build (state0_001AF8E0) with the opening requested, its
controller run since the request and no completion (`em_opening_runtime_stale`; the original's
controller completes, +0x05 = 2, before AREA11 is left) stops the game with a FAULT at 00823E80
and a line saying so. New Game's request (made before AREA11's build) is not stale, and no
path leaves AREA11 mid-opening: 0x70003B8D is 2 from the opening's placement to its end (the NG+
trace, frames 1603..2903), so 001AE7E0 opens neither the options (Quit / Load) nor the status
screen there, and the player has no control to die. (b)
`make test-area11-return` (`tools/test_area11_return.py`, ~30 s, in `test_sweep.py`): chain g11
from card g49 through g50's area change, every compared row on the row, no fault and no opening
request. Against main's code (63cf4d3c) with only the fail-stop added it fails in the same
~30 s: the request at g49's AREA11 entry ("opening: original AREA11 controller ... ready", run.log
line 64), then at the AREA01 build (g49 row 3148) "em_scene: FAULT at 00823E80 (code 3)".

**4. How it was found (cheaper than bisecting).** g60's take.rec shows the player standing still
from row 310, START (0x0008) at rows 311-312 and the task's +B 1 -> 3 at row 313: the port's
leaving at row 340 was a status screen that did not open (the port's played.rec: +B stays 1 after
the same START). The gates of 001AE7E0 led to D_008106B3's port-side terms; the opening's
`em_opening_runtime_busy()` was the one a merge since 2026-11-19 had touched. A per-frame digest
trace of main and of 213fe171 (scratch builds, never committed) was started as a fallback and not
needed.

**Gate** (the commit): `make -j8 INC=1` zero warnings; test-start-at, test-newgame-control,
test-norender-equal, test-fast-from, test-unfilled-slots and the new test-area11-return PASS;
`watch_takes.py --check test1` 17212 / 17212; g20: g73 4191 / 4192, g74 3736, g75 3864, g76 6383,
g77 12864, g78 15530, g79 6603, g80 28169 / 28169; g16: g59..g68 all on the row; g18 `--steer
g41`: g42..g58 all on the row; `test_sweep.py` 407 PASS (406 + area11_return). **The title chain**
(`watch_takes.py --check --root ../extermination-decomp/build/guided_play g01_title_newgame`): exact on
all 1464 segments, **674,917 / 674,917 ticks** (the 2026-11-19 count; ENDING's label change does
not touch watch_takes' comparison), one opening request (New Game's) in the whole run.

## 28. Lane CREATURES2 results (2026-11-20): the large creature's grab and state 9, the Section A boss

**Tool.** `tools/creatures_capture.py` gains two played policies (the original driven from its memory each
tick; no memory written): `approach` (walk to the nearest record of the job, or to its local point
(`side`, `front`) on its heading +0xC4, and stand; `mash` = CROSS / CIRCLE every 3 ticks while the player
is held, +5 0xD) and `route` (a list of steps: `go` to a point, `face` a bearing, `press`, `idle`, `control`,
`gountil` a byte value, `spawn` = wait for a record of a behaviour, found by a pool scan). Jobs with
`dir='creatures2'` write decomp `build/fork_refs/creatures2/<job>/` (kept forever). A SIGTERM now ends a
run through the session's exit (its emulator shut down, the run lock freed). `tools/find_compare.py`
compares them as before (each job's `shift` is 0: the port's control row pairs with the original's).

| Job | Card, policy | Ticks | Result |
|---|---|---:|---|
| c2_a0800_grab | a08_00 (AREA08, health 100; the large creatures [13] / [14], +0xD 0), `approach` to the grab's reach (front 9, side 1.5) | 3999 | **equal on every tick** after the fix below: [14]'s grab misses (00130AB0 step 2 -> 5), [13]'s grab takes the player (+4 2 +5 0xD, **kind 0: 0021FB40**, 0x3C) at +876, holds him 300 ticks, the throw **+5 0xF (002202C0)** at +1288; [14]'s grab at +2218, the player dies at +2482 (health 0), the game over. Creature rows compared to +2976 (the port's trace stops at the game over) |
| c2_a0800_mash | a08_00, the same with `mash` | 3999 | **equal on every tick**: the shake count frees him (0021FB40's D_008106BD; 00130AB0 step 3 -> 5), back in control at +1155 without +5 0xE |
| c2_boss_conveyor | boss (AREA04), `route`: a04b_g2's path up the conveyor, Use at the reader [50], its script, the creature [163] (+0xD 3) spawns; down the conveyor below y 47 and back | 5974 | **equal on every tick**: **state 9 (00131510) twice, all four steps** (+2275 .. +3342, +3811 .. +4323), bites and spits (states 5, 6), the death at +4213 and the game over |
| c2_k0102_sectiona | k01_02 (AREA00 sub 2), `route`: Cross up the step at (-13, -1606), into the arena quad (x -60 .. -48, z -1622 .. -1581), script 0x82ABC0, D_00810803 2 | 2999 | **equal on every tick**: the Section A boss [91] leaves its wait (state 4) at +1027 and runs **state 1 (0014D7C0)** steps 0 .. 3 (two hits on the player, +5 0x10), back to state 0; the player dies at +1968. State 2 (0014DC30) not rolled |

**Fix (port, `em_player_closure_live.c`): the reaction lane's clip calls re-read the root.** 001749A0 and
anim_clip_arbiter both reach anim_clip_init, whose anim_sample_bones writes the root node; the original's
next read of *(*D_00275B40 + 8) in the same call sees the new clip's root. 002202C0's state 1 re-bases +0x21C
on it right after the 0x26 hand-over (decomp src/func_002202C0.c); the port read the root sampled before
the call, so the throw's first step of state 2 moved the player 2.2 units too far (c2_a0800_grab +1369:
x 399.36 against the original's 397.16). The binder now re-reads root4 / root8 after each request and
arbiter of the reaction lane (re_request, re_arbiter). The routine and its oracle are unchanged (the
oracle treats the clip calls as workers, so it could not see the side effect).

**The large creature's other states, read from the decomp C:**
- **State 3 (0012F980, the climb onto a ledge)** is entered only by 00132FB0, which refuses in areas 7, 8,
  0x10, 0x12, 0x13 (D_00810700) and for a creature with +0xD bit 1. Every 0012E3A0 the cards load is in one
  of those areas or has the bit: AREA04's (the boss, +0xD 3), AREA07 / AREA08 (+0xD 0), AREA16 (0x80),
  AREA19 (1, 0x41, 0x81, 0xC1). So no placement seen can climb: **probably dead in the shipped game**
  (a static scan of every area's placement tables would settle it; not a CURIOSITIES entry yet).
- **State 4 (0012FA50, the fall and landing)** follows state 3, or 001328D0's fall test: no floor within 10
  below while falling faster than 0.5 a tick, outside states 3 / 4. Not reached (a creature led off a drop
  of 10 or more): **K20**.
- **The grab's +5 0xE (kind 0's 0021FED0)** comes only from 0021C040, which the large creature calls through
  001339E0 when it falls (state 4 by 001328D0) while holding the player (+0x65): **K20**. A hit cannot
  free the player (00133A20 ignores hits while +0x65 is set); the mash frees him without 0xE (above).
- **The grab's conditions** (00133640, 00130AB0): within 24 units, in the 45-degree front cone, height gap
  under 13, sight; the table 0x245120 rolls the grab on 6 of 16 values (else the bite, state 5); then the
  player must be inside the reach quad 0x244F90 (local x -2.75 .. 5.75, z -2 .. 18) with a height gap of 6
  or less, and the five sight probes 0x245140 (20 ahead) clear, when the wind-up clip ends (step 2).
  In AREA19 sub 1 (a19d_01) every wind-up missed: the hall's bugs bite during it, and the probes hit the
  hall; AREA08's open floor takes it.
- **L03's 00224FE0 and 0017FB90 are not the creature grab:** 00224FE0 is the player's +5 0x15 (the fall to
  the knees; entered from a scripted scene, 001741D0) and 0017FB90 the ladder pose setup (00175CF0). Not
  pursued here.

**The Section A boss (0014D260 / 0014D470), from the decomp C:** state 4 (0014E2C0) waits for
D_00810803 2 (the arena script); then state 0 (0014D5F0) picks state 3 within 25 units, else state 1
(0014D7C0) or 2 (0014DC30) by rand() bit 7 each time its 180-tick timer ctx+0x50 runs out. State 1 is
proven above; state 2 is the other roll of the same pick: **K21**.

**Not attempted (context):** Roger on the roof (001348E0, 00134DC0, 001352E0), Origin (001504D0,
00152040), AREA21's cannon [61] and the overheat (L08), K17 .. K19 with heavier weapons, and the AREA07 /
08 / 13 / 19 overlay owners: left as before (K8 and section 26's K rows).

**Gate (src/ changed):** `make -j8 INC=1` zero warnings; test-start-at, test-newgame-control,
test-norender-equal, test-fast-from, test-unfilled-slots PASS; `watch_takes --check test1` 17212 / 17212;
`guided_chain.py g20` g73 4191 / 4192, g74 3736, g75 3864, g76 6383, g77 12864, g78 15530, g79 6603, g80
28169 / 28169; `g16` g59 .. g68 on the row; `g18 --steer g41` g42 .. g58 on the row; `test_sweep.py` 406 PASS.

## 29. Lane BOSSES results (2026-11-20): Roger's other states, the Section A boss's state 2, the climb no creature takes

**Tool.** `tools/creatures_capture.py`'s `route` policy gains the steps `walk` (as `go`, a knockback or a scene
waited out), `skip` (START a set time after the player's action byte is 0x41: an intro skip), `climb` (Cross until
a ledge climb starts, the stick forward while hanging), `unstick`, `shoot` (flyer_capture's 'kill' aim at one
record until it breaks), `chase` (walk toward a record while farther than a distance) and the job keys `watch`
(log the records of these behaviours too), `detour` (a walk first) and `drive`; `CREATURES_RANDLOG=1` logs every
rand() call of a scouting run (a probe on 00122BB8). Jobs with `dir='bosses'` write decomp
`build/fork_refs/bosses/<job>/` (kept forever). `tools/find_compare.py --drive` (or a job's `drive`) runs the
port with the optional disc-drive timing switch.

**Card g47's comparison setting: the disc-drive switch, no rand feed.** g47's LOAD GAME replays AREA17's arrival
scene; at host disc speed the port's scene runs ~21 frames ahead (section 22) and its rand() draws part from the
original's, so PAGEWALK fed the capture's words (`--capture-rands -1`). That feed keeps the frame's first value
only: in b_g47_disc the head sprite and aura draws (001E2560, 001F1180), timed from values drawn in the
scene, came on other frames, so Roger's beam rolled one repeat more at +251 (rand order compared per frame from a probe
log). With `EM_PS2_DISC_DRIVE_TIMING=1` and the port's own rand() the streams stay together: pw_g47_long is now
**equal on all 3002 ticks** (rand included) and the two jobs below too. Use `--drive` (shift 0) for card g47.

| Job | Card, policy | Ticks | Result |
|---|---|---:|---|
| b_g47_disc | g47 (AREA17, Roger [58], 1000 HP), `route`: the intro skipped, the ring, two ledge climbs, the arc's breakable fixtures [25] / [23] / [22] shot with the handgun (g46 waited for missiles to break them), the ramp, the disc; then toward Roger and stand within 30 | 2599 | **equal** (player, position, health, rand, Roger's states / HP / position and +0x1F0 .. +0x26F) but Roger's +0x34 / +0x38 on ticks +1 .. +13 (below): **00134DC0 (state 3) steps 0 .. 3** at +587 (the missiles of 001370C0 0x2A / 0x26 break fixtures [19] / [20] / [22]), state 4, **001352E0 (state 5) steps 0, 1, 2, 5** at +1692 (the player near the disc's centre, within 50: the lunge's hit, health 15 -> 0), the death and the game over; Roger's state 2 (the beam) at +180. rand differs from +2436 (the game over's screens) |
| b_g47_idle | g47, stand still (the arrival scene plays out, then the player stands at its end) | 7170 compared (9000 played) | **equal** but the same +1 .. +13 and rand from +6095 (the game over): far-mode rolls 4 x6, **001348E0 (state 2, the beam) x4** (steps 0 .. 3, both bursts), **00134DC0 x2**; the missiles kill the player at +5460 |
| b_k0102_state2 | k01_02 (AREA00 sub 2, [91]), c2_k0102_sectiona's route after a walk to (15, -1640) (its footsteps move the rand() of 0014D5F0's first pick; standing first does not: the boss wakes on the same frame) | 2399 | **all equal**: **0014DC30 (state 2) twice**, steps 0 .. 3 (+1239, +1978), each hitting the player (+5 0x10) |

**Residual (not fixed): Roger's distance / angle to the player's +0xB0 on +1 .. +13 of card g47.** 00133E30 stores
the planar distance and bearing from Roger to D_00810360 (the player's +0xB0) every tick: on the scene's first 13
ticks the original's point is (363.42, 368.56), the load pose (363.62, 368.13) in the port; from +14 equal. The
player's +0xA0 (0x810350) is equal throughout and nothing reads the two words before they are rewritten. A
card-start row of the arrival scene, like section 22's; not chased here.

**0012F980 (the large creature's state 3, the climb onto a ledge) is unreachable in the shipped game.** Only
00132FB0 sets its state 3 (from state 2, 0012F100; no other function writes it), and it refuses areas 7, 8, 0x10,
0x12, 0x13 and a creature with +0xD bit 1. Every 0012E3A0 record in the boot ELF and the 19 overlays (a word scan
of the behaviour 0x0012E3A0, and of code building it with a lui / addiu pair: none): AREA04 x1 (+0xD 3), AREA07 x4
and AREA08 x4 (+0xD 0), AREA16 x2 (0x80), AREA19 x5 (1, 0x41, 0x81): refused by the bit or the area. Decomp
CURIOSITIES 53 (a note, branch `bosses`). 0012FA50 (state 4) stays reachable by a fall (K20).

**Origin (AREA21), read from the decomp C, not reached:**
- **00152040** (the second form 00151590 / 00151770, state 2): 00151940 (state 0) takes state 1 (00151E50, a
  turn to 0 or pi) when 00153180 clamps the creature at its z bounds (D_00246728 / D_0024672C: 200 / 80; x 105 /
  85) while it faces that way; at the turn's end it takes state 2 when st+0x58 is 0 (the player below y 75) and
  the player is 100 or more away, else state 0. The guided run fought it from the Gatling seat (y >= 75), so
  st+0x58 was 1. A scouting LOAD GAME of card g78 (the deck, after the first form) stood 6000 ticks with no
  00151590 record in the pool: the second form is not there after a load. **K22**.
- **001504D0** (the first form 0014EC00's +4 2, state 1): 00150260 (+4 2 state 0, the sink after a knock-under)
  ends in state 1 instead of rising again (+4 1) when the creature has HP and its hit mailbox +0x36 holds an x5
  hit (0x8000) at the sink's end; +4 2 does not take hits, so the x5 round must land during the sink. The
  guided run stopped firing once it sank. **K23** (from the seat).
- **L08**: the overheat 0x829F10 / 0x829F40 and the cannon [61] need the seat; from a card that is the west
  tower, the zip line and the mount (route steps not built here). **K23**.

**Not attempted (context):** K17 .. K19 (the heavy beast's jump aside, the leaper deaths, the Gunner swipe /
stagger / death).

**Gate:** no `src/` change (tools and docs only); `make -j8 INC=1` builds with zero warnings for the comparisons.

## 30. Lane HEAVY results (2026-11-20): branches of the guided takes (K22, K23's overheat)

**Tool.** `tools/heavy_capture.py` (new): an ORIGINAL capture **branched from a guided take**. The states behind a long
continuous play no card start reproduces (card g78 has no second form; the Gatling seat needs the tower, the zip line and
the mount, and phase 1 is not on any card) were reached by the guided run itself, and every kept take replays exactly from
its start state. A job starts the fork from the take's start state with its card (record_guided_run's GuidedSession,
'replay', hidden, the run lock), checks the start machine against start.json, replays the take's input log to the job's
vsync `at` as an input_timeline (exact: the replayed rows equal the take's), then appends the job's pad to the same
timeline one entry per step (a cleared timeline keeps the pad, and a tick-by-tick pad_set replay of the log left the take's
rows at row 507). Steps: `hold`, `idle`, `until`, `fn` (`aimfire`: scouts.g79_track's Gatling aim at a record, fire held
or on target). Played, not constructed: no memory written. Output decomp `build/fork_refs/heavy/<job>/` (kept forever):
the session's input log, rows / movie tables, take.rec (record_original_play.write_rec), the 'fa' / 'cr' tables and
trace.json (capture_from_take's beat layout). `tools/guided_chain.py --branch <job>` (new option) plays the chain with that
beat in place of the take (`--until` the take), feeds the takes' rand() only up to the branch (the port's own stream after
it, so rand() is compared, not given) and writes build/guided_chain/heavy_<job>/; `tools/heavy_capture.py --compare <job>`
then compares the job's records row by row (the port's script frame = the take's row).

| Job | Branch, pad | Rows | Result |
|---|---|---:|---|
| h_g78_deck | take g78 at row 0 (g77's end: the deck after the phase-2 scene), neutral 6000 ticks | 6000 | **equal**: the chain from card g73 (g73 .. g77 on the row as the gate's run) and the branch's 3129 compared rows on the row (position, heading, area, rand() unfed) to the game over; the second form [118]'s +4 / +5 / +6, HP, position and +0x1F0 .. +0x26F equal on all 3129 rows: its turn (+5 1, 00151E50) at rows 749 and 1211, **+5 2 (00152040) at row 1318** (steps 0 .. 3, the player 141 away on the deck), +5 3 / 4 and their hits; the player dies at row 2433 (health 0); rand() differs from row 2850 (the game over's loads at host speed, as FIN-D's) |
| h_g77_overheat | take g77 at row 4450 (seated on the Gatling [62], pool [60]), `aimfire` at the first form [8] with SQUARE held 1000 ticks, then neutral 2200 | 7650 | **equal on all 7650 rows** (the chain's rows, rand() unfed after 4450) and every record sample of the gun [60] (+0x1F0 .. +0x24F: the heat +0x22C) and the first form [8]: the stream of hits knocks the creature under before each leap's top (no spray), the heat passes 900 at row 5353: **+0 2, +5 2, 0x829F10**, the player off the seat (+0x302), **0x829F40** each of the 1800 cool-down ticks, +5 0 again at row 7153. (Fire held with no aim was thrown off by a blob at +782, heat ~780: scouting, scratch) |

**Origin's first form, 001504D0, read again (decomp C):** state 2 move 0 (00150190) runs the knock-back 00150260 **then**
the tally 001513B0, and the tally clears the mailbox +0x36 on every frame that holds a hit (in the 30-frame grace, or after
it as a state-2 hit). A knock-under by an x5 round (0xA000) leaves the mailbox set, but the tally of the same frame's next
update clears it. So 00150260's end test (the clip flag 0x1000 and y <= -130: HP and +0x36 & 0x8000 -> +5 1, 001504D0)
sees an x5 only when the round lands in the frame window between the previous tally and that end frame: one frame, deep in
the sink. Not reached (the x5 hull records of phase 1 not located; a checkpoint search over the round's arrival frame is the
way): **K23**.

**The cannon [61]** is pool record [59] (0x828700) at (100, 63, 69) during phase 1 (gone 255 frames after phase 2 spawns);
its seat is action 0x39. The way up to it was not found (not scouted by the guided run either): **K23**.

**Not attempted (context):** K17 (the heavy beast's jump aside: a checkpoint search of the run's start), K18 / K19 (the
leaper deaths, the Gunner swipe / stagger / death with heavier weapons; no take ends near the Gunners at health 100: g68's
end has 85).

**Gate:** no `src/` change (tools and docs only); `make -j8 INC=1` builds with zero warnings for the comparisons; the two
branch runs played g73 4191 / 4192, g74 3736, g75 3864, g76 6383 and g77 12864 (the deck run) on the row, as the gate's g20.

## 31. Lane LASTSTATES results (2026-11-20): the Gunner's swipe and stagger, the leaper deaths; K17 still open

**Tools.** `tools/laststates_scout.py` (new): a checkpoint search over a creatures_capture job's policy parameters on
the original (one session, a fork checkpoint at control, each candidate restored and played with the job loop's own pad
timing until a record reaches a goal: `+5=7`, `+4=2`, `dead`; scratch only, nothing kept). A found candidate becomes a
creatures_capture job and is captured straight: that capture is the evidence. `tools/creatures_capture.py` gains the
policy `aside` (K17's stalk-and-run, with the modes `tap` / `go`, `zig`, `circle`, `overtake`, `orbit`), the route step
`wall` (walk a bearing until the player stops: a wall at his back) and jobs in `dir='laststates'` (decomp
`build/fork_refs/laststates/<job>/`, kept forever). Constructed cards (`x_<variant>_<base>`, `tools/finc_arsenal.py
cards`, the start.json lists every changed byte) now load in `fina2_capture.card_for` and `find_compare.py` (its
EM_START_AT_DIR). Played, not constructed: no memory written in any capture.

| Job | Card, policy | Ticks | Result |
|---|---|---:|---|
| ls_g50_swipe | g50 (AREA01 sub 1, the Gunners [12] .. [15]), `route`: control, walk east (bearing 90) to the wall at (54.5, 0, -542.5), stand | 1499 | **all equal** (player, position, health, rand, pad, every Gunner's +4 / +5 / +6, HP, position, +0x1F0 .. +0x26F): [15]'s **swipe 0014A0D0 (+5 8) steps 0 .. 3** at +611 (the swipe hits at +659), later the grab (+5 0xD) |
| ls_g50_stagger | g50, `shoot` with the shotgun (R1 + SQUARE; c_g50_shoot's) | 599 | **all equal**: [13] takes 25 (250 -> 225) and runs **0014A730 (+4 2 +5 0)** steps 0 / 1 at +94, back to +4 1 +5 6 at +156 |
| ls_g55_missile | x_missile_g55 (lane MISSILE's construction on g55: the missile launcher fitted, 6 missiles), `shoot` (R1, R1 + SQUARE: sub 5) | 899 | **all equal** (rand too): the missile's blast kills the leapers [9] / [10] (100 -> 0): **001408D0 (+4 2 +5 1)** steps 0 / 1 at +114, **00140A90 (+5 2)** steps 0 .. 2 at +165, the free (+4 3) at +602 |

The Gunner's death through **0014A9A0** was already in lane MISSILE's `m_g50` (section 20 called its record [15] a
flyer: it is a Gunner, behaviour 0x147390): +4 2 +5 1 steps 0 / 1 at +298, +5 2 at +354, the free at +952, equal in the
port on all 952 paired ticks (re-run here with `missile_compare.py m_g50`).

**Corrections (read from the decomp C).**
- The Gunner's swipe (00147B50 -> +5 8) needs, besides the player within 20 in its 89-degree cone, **either the
  infection D_008104D8 at 100 or a blocked grab probe**: 0014C130 draws three lines from the Gunner to 21 units ahead at
  heights 3, 10 and 20 (table 0x245C30); any hit on the level picks the swipe. D_008104D8 is the infection (port
  test_status_ui_leftovers, capture_boss_fight), not the health (section 26 said health). So a wall at the player's back
  is enough.
- 0014A9A0 (+4 2 +5 1) runs for a stagger only with the Gunner's +0x81 bit 1 clear; otherwise 0014BE20 picks **0014A730**
  (+4 2 +5 0), which the shotgun reaches (above). 0014A9A0's non-lethal branch (HP left: clip 0x2D, then +4 1 with +5 8
  within 20 units or +5 6) is not reached: **K19** (reworded).
- The leaper's death runs **both** 001408D0 and 00140A90: a lethal hit gives +5 1 (bit 1 of its block +0x80 clear, or a
  0x8000 / 0x2000 hit) or +5 2 directly; +5 1 (001408D0) ends in +5 2 (00140A90). K18 is done.

**K17 (00144C20, the heavy beast's jump aside): not reached.** About 60 scouted plays from g43 (each a checkpoint
restore). The conditions (001429D0, the stalk, step 2): the beast within 15 (planar), the player inside its 45-degree
cone, the gait byte 3, the player's heading within 45 degrees of the beast's, its landing probe 35.5 ahead clear; and
001464B0 must return 0 (its ground probe 33.5 ahead). What the plays showed:
- the walk (a part stick: gait 1, any magnitude from about 0.45) moves at the stalk's own pace (about 1.25 a tick), and
  the run (gait 3, about 2.9) is faster; gait 3 needs about 15 ticks of full stick from a stand, and a stand turned
  through a large angle first turns in place (about 25 ticks, gait 0). The beast closes only while the player stands,
  and gait 0 within 15 .. 27 in its cone makes it charge (step 4); best: gait 3 at 15.0 behind (`aside`, burst 15).
- within 20 the stalking beast stops turning (its +0x28 timer), so the player must be on its line when it comes within
  20; facing it at 35 .. 40 in its cone sends it to behaviour 8. Circling (the player's turn is about 14.5 degrees a
  tick) and overtaking it from beside / behind (`overtake`, `orbit`) reached gait 3 within 11.7, but outside its cone.
- on g43's slope the beast's own probes end the stalk after 100 .. 200 ticks (step 3, the turn; step 5, a leap; step 4).
Left to the user (K17); a human player who sees the beast and the ground is more likely to time it.

**Not attempted (budget):** K20 (the large creature's fall 0012FA50, kind 0's 0021FED0) and K23 (Origin's 001504D0,
the cannon [59]); they stay K rows.

**Gate:** no `src/` change (tools and docs only); `make -j8 INC=1` builds with zero warnings for the comparisons. No
emulator left running; the run lock is free.

## 32. Open verification debts recorded by the 2026-12-05 doc audit (not player-facing rows)

Found by reading, not by a run; none is fixed here. Each is one line; the owning doc carries the detail.

- ~~**The player-facing drive model was never re-measured on the debugging fork.**~~ Settled 2026-12-07 (lane macos-complete-3) with divergences recorded: over the fork's 79 guided-take drive tables the model gives the fork's seek fields on 14,824 of 14,957 reads (99.11%); the classes and the 17-field rule hold, with three recorded divergences (the unmeasured 1605..72123 gap, |d| 15..22, seven reads after a loader read including the opening's) in IOP_STREAM.md "Drive model" (`tools/drive_model_fork_check.py`). The switch stays off in the Original profile; the model is unchanged.
- ~~**The EE float model's vectors were recorded on PCSX2 v2.6.3 and never re-recorded on the fork.**~~ Settled 2026-12-07 (lane macos-complete-3): all 33,800 vectors re-executed on the fork from their own inputs are identical on every written lane (EE_FLOAT_MODEL.md section 1; `tools/ee_float_fork_replay.py`; the fork's records in decomp `build/startup-reference/ee_float/fork_20261207/`).
- ~~**`tools/reference_mode.parallel_map` defaults to min(8, cores - 2) workers whatever the load.**~~ Settled 2026-12-07 (lane macos-complete-2): `reference_mode.default_jobs()` lowers that default to the cores the last minute's load leaves idle (`os.getloadavg`), never below 2; `EM_TEST_JOBS` still overrides; results do not depend on the count (case order). The decomp's `docs/PIPELINE_PERF.md` section 4 proposal is done.
- ~~**The slide oracle answers sine, cosine and atan2 with the host libm on both sides.**~~ Settled 2026-12-07 (lane macos-complete-2), and the same pattern removed from nine more oracles. The slide and climb oracles now run the SDK routines' original instructions on the measured model (no hook) and bind the native workers to `em_sdk_math_original` with the error-path workers bound as `em_collision_world` binds them live (`tools/sdk_math_host.py`); the bounded oracles that cannot run the SDK's instructions (floor, probe, stage workers, hull shove, reaction, recovery, pose host workers, and the shared `player_callback_oracle`) answer their hooks with `em_sdk_math_original`, which `test_sdk_math_original_reference` proves against the instructions, on both sides. Evidence: all 49 `-k player -k pose_host` sweep tests pass; slide 2,739, climb 3,052, floor 12,371, probe 310 SDK calls per quick run; flipping the last bit of the native sine, cosine or atan2 fails the slide test, and putting host libm back on the native side fails slide (`pad_x`), climb (`rotation1`) and floor (`slope`) by one unit in the last place, a difference the old tests could not see. Left as it is: `test_player_reentry_reference`'s translation-order check (its docstring says call order only, no native comparison of the values), and host trig used only to build test inputs (coll_move, radar, background, recovery's ledge geometry, climb's probe geometry).

## 33. Sound: the SPU2 core stage is back on the roadmap (user, 2026-12-05)

**Status 2026-12-07 (lane SOUND-6): the "done when" below is met.** The Original output goes
through the core stage, the comparison with the original's output is recorded with its residual
(step 4, `SPU2_OUTPUT.md` "The stage in the Original output") and the fidelity entries are
updated. Residual: the movie wrapper's master mute at a movie's tail (85 ms), the movies' silent
first 6,144 frames, core 1's DIFF pair pending the user's review (LAUNCHER_OPTIONS.md); a
whole-run output comparison needs the IOP tick phase (L09).

**Row S01, priority Critical (every playthrough hears it).** The Original profile's sound had no
SPU2 core stage: no reverb, no effect return, no core master volumes, no routing between the two
cores. The port's sound is exact at the command level (what the game asks the sound hardware to
do), but the last stage that turns those commands into what the player hears is the port's own
dry mix, not the original's.

**Why it was missing.** A first core stage was written on 2026-10-20 in the review lane from
Sony's SPU2 manual and removed the next day, before that lane was merged, under a source rule
("no leaked/NDA documentation") that an agent had inferred from a project goal. The user was not
aware of the removal, has withdrawn the rule ("it's ok if it references Sony manuals, that means
it's basing it off hard facts") and asked for the work to be put back on the roadmap.

**Where the removed work is.** Local branches in this repository, kept so nothing has to be
rewritten: `archive/codex2-spu2-core-stage` (`2fea21d3`: `em_spu2_output_core` and its unit test,
the stage bridge's core stage / VMIX router / two-core MMIX chain, `tools/spu2_stage_route.py`,
the compare tool's cores experiment, the measure tool's `--cores`, the register decodes in
`tools/spu2_stage_state.py`) and `archive/codex2-spu2-removal` (`d7335c3a`: its diff is the
removal). `SPU2_OUTPUT.md` "Sources and clean-room boundary" has the detail; its "Integration
still required on main" list is the rest of the work.

**Steps.**
1. ~~Restore the archived core-stage code and tools onto main (re-apply the removed parts of
   `d7335c3a` against today's tree; the lane's other six commits are already on main as the
   squash `6c045348`). Keep it behind the comparison-only switch until step 4.~~ Done
   2026-12-07 (lane macos-complete-2): restored, comparison-only, `make test-spu2-output` and
   `make test-spu2-a2-tools` pass (`SPU2_OUTPUT.md` "Restored").
2. ~~Check every decode and the mixer order against Sony's SPU2 manual, citing the sections
   (MMIX / ATTR bits, AVOL / BVOL, effect area, master volumes, core 0 into core 1 routing).~~
   Done 2026-12-07 (macOS lane round 7) against the user's copy of the *SPU2 Overview* v6.0
   (decomp `build/sony_manuals/`, ignored): every rule agrees, and the original
   initialization's words decode consistently (core 0 MMIX 0x0FF0, core 1 0x0FFC: core 0's
   output reaches core 1's dry path only; AVOL 0x7FFF on core 1); the rate tables check the
   model's rate parameterization (`tests/spu2_dsp_test.c`). Not settled by the manual: the
   ATTR bits, the effect's internal structure, saturation and inter-core latency, the
   exponential decrement's rounding (`SPU2_OUTPUT.md` "Step 2" names the source for each).
   The fork's `spu2_regs` reads zero (no register values from it), but its core 0 effect work
   area in `spu2_ram` is live: the per-stage oracle for step 3.
3. Reverb: the effect settings the game sets (`tools/export_spu2_effects.py`), the reverb work
   area and its history, the effect-return volume commands at their sample boundary.
   **Begun 2026-12-07 (macOS lane round 7):** the model's effect feedback path equals the
   original's core 0 effect memory word for word over two title intervals (the fork's
   `spu2_ram`, zero input; `make test-spu2-reverb-memory`, `SPU2_OUTPUT.md` "Step 3"); round 8
   found that memory's words are all -1..1, so it proves addresses, alternation and rounding,
   not the coefficients' magnitudes, and the audio tap at the same moment shows a one-LSB
   residue the model's output path does not give (not matched). Left:
   the input path (downsampling, vLIN / vRIN) and the output path (upsampling, EVOL) with a
   sounding wet input, then the EVOL commands' sample boundary.
   **Lane SOUND (2026-12-07):** an isolated original voice (the title's cursor sound,
   `tools/capture_spu2_voice.py`) is reproduced sample for sample on both sides by the new
   `em_spu2_voice` and the core 0 master -> core 1 AVOL -> core 1 master chain (`make
   test-spu2-voice`; `SPU2_OUTPUT.md` "Voice path"): the voice renderer step 4 needs exists
   (comparison-only), and it shows two live differences, the port's ADPCM decoder truncating
   where the fork rounds and the linear interpolation. The input path is solved from the effect
   memory with that voice's wet send: the reflections are exact on all 760 steps, the
   downsampler is the half-band family but not the model's rounding or taps (`SPU2_OUTPUT.md`
   "Step 3: the input path"). Left: the downsampler, then the output filter and EVOL from the
   tap minus the proven dry path; the fork lane's per-stage taps will separate them.
   **Lane SOUND-2 (2026-12-07): the two live differences are fixed in the Original output**
   (section 37): every ADPCM decode the port plays from rounds, every live renderer uses the
   Gaussian over i..i+3 with Q15 products, and the live SFX path equals the tap over the
   isolated voice (with the core chain added, which is not live yet). **The input downsampler is
   matched**: each tap's product rounded half up, then summed, is inside the original's bounds on
   all 5,572 steps of seven intervals (`make test-spu2-effect-input`). Left for step 3: the output
   path (upsampler, EVOL) from the tap minus the proven dry path.
   **Lane SOUND-3 (2026-12-07): the output path is matched, and with it the whole effect loop for
   mode 4** (section 39): the upsampler rounds each doubled tap's product half up, EVOL is 0x5998
   (the title menu's 0x16, decomp `func_001AC480`; the only value that fits), the return is mixed
   one sample after its input into core 0's dry sum; from one memory read the model equals the
   original's effect memory at 207 later reads and the tap on all 331,454 samples of 165,768 frames
   (`make test-spu2-effect-output`). Step 3 is done for the game's mode 4 at the levels measured;
   saturation, other modes and core 1's effect are not exercised by any capture yet.
4. Compare against the original: the fork's SPU2 tap over the kept recordings (per stage where
   the tap allows, whole mix otherwise), then wire the core stage into the Original output and
   drop the dry mix. Re-measure the two result rows that were withdrawn with the code.
   **Begun (lane SOUND-3, 2026-12-07):** the stage itself exists and is proven on the isolated
   title voice (`src/game/em_spu2_core.*`, run by `make test-spu2-effect-output`; not wired).
   What wiring needs (producers as per-core dry / wet sums, VMIX words, EVOL / MVOL write
   timing, the startup and movie sound's routing, envelope / loop proofs) is listed in
   `SPU2_OUTPUT.md` "Step 4: the core stage".
   **Lane SOUND-4 (2026-12-07): the stage equals the fork over AREA18 gameplay** (core 1's
   effect sending): both cores' effect memory at all 127 reads and core 1's output on all
   201,800 samples of a 2.15 s window, run on the fork's per-core dry / wet sums (`make
   test-spu2-core-gameplay`). Three rules the title voice never reached: the all-pass passes on
   the unsaturated difference, the upsampler's doubled centre tap saturates to 32767, and core 1
   applies its DIFF source pair to the opposite channels from core 0 (the fork's decode: the game
   writes the same words to both cores; the console's decode is unknown). Left: the port's own
   producers' sums against those columns (the startup and movie routing), register writes at
   their event-log sample (this window has none), then wiring.
   **Lane SOUND-5 (2026-12-07): the SFX producer's voices equal the original's core 1 sums**
   over an AREA11 window where every core 1 voice is keyed inside it (`make
   test-spu2-sfx-voices`: 199,402 samples and 24,528 ENVX reads), after one live fix: the envelope
   steps before the sample it scales (`SPU2_OUTPUT.md` "The envelope steps first"). Sony's SPU2
   Overview does not document the effect's tap registers, so the core 1 DIFF pair stays a user
   decision (LAUNCHER_OPTIONS.md).
   The stage also equals the fork over an AREA11 window with core 0's effect sending and an EVOL
   write inside it (247 memory reads, 395,598 samples): a register write takes effect from its
   event-log sample, EVOL scaling the return as it is mixed (`em_spu2_reverb_return`). Left for
   wiring: core 0's stream voices, the startup and movie routing, MVOL writes (none captured).
   **Lane SOUND-6 (2026-12-07): the stream voices equal the original's core 0 sum** over the
   AREA18 window, core 0 silent until the stream's key-on, its DMA'd buffers captured per vsync
   (`make test-spu2-stream-voices`: 103,306 samples; the streams are dry only). One live change:
   the stream envelope steps first, as the SFX one (this window cannot see the order).
   **The startup and movie routing (lane SOUND-6):** a cold boot's capture shows the movie on core
   1's sound data input (dry, BVOL 0x7FFF, the PCM x 0x7FFF), the startup sounds on core 0 voices
   4..9 (dry and wet), the masters' mute / restore at their samples; the stage with the new input
   path equals the fork's output over the whole E900 boot (`make test-spu2-movie-route`: 8,848,866
   samples). The port sends no master command at the movie's tail yet (85 ms that still play).
   **Lane SOUND-6: wired.** The live mixer runs every producer's per-core integer sums through
   `em_spu2_core` (`em_spu2_live`; SFX, streams, startup sounds as buses, the movie as core 1's
   input, EVOL from the 0x16 commands at the backend's frame); `EM_SOUND_DRY_MIX=1` keeps the dry
   mix for comparisons. On the comparison windows the dry mix differed from the original's
   output on 206,131 / 398,243 samples (AREA18 / AREA11, per side) and 5,000,295 frames (the E900
   boot), the stage on 0 (`SPU2_OUTPUT.md` "The stage in the Original output"). Left: the movie
   wrapper's 0x28 master commands, the movies' silent first 6,144 frames, a whole-run output
   comparison (it needs the IOP tick phase, SOUND_SECOND_HALF.md 5).
   **Envelope, releases, sustain, pitches (lane SOUND-6):** two longer windows with the event
   log's reads (AREA11 g02 rows 0..1500, both cores; AREA17 g46 rows 230..600, after its bank
   DMAs) put the SFX voices equal to the original's per-core sums on 0 of 1,569,629 and 0 of
   408,578 core samples and all 325,019 ENVX reads (`make test-spu2-sfx-voices`), with 99
   key-ons, 24 key-offs, 28 pitch values and three looping samples. One live fix: the
   envelope's rate counter is not emptied at the decay-to-sustain change, so the first rate-0x7F
   sustain step comes 30,720 samples into the sustain, not 32,768 (`SPU2_OUTPUT.md` "Loops,
   releases and the sustain"). Left: a SFX voice playing past its loop end (none in the windows),
   exponential releases, slow releases (the key-off's counter).
5. ~~Update `FIDELITY_FEATURES.md` (three entries say "no reverb or core master volumes in the
   Original output") and `LAUNCHER_OPTIONS.md` with the evidence.~~ Done 2026-12-07 (lane
   SOUND-6).

**Done when** the Original profile's output goes through the core stage, the comparison with the
original's SPU2 output is recorded with its residual, and the three fidelity entries are updated.

## 34. macOS completion (lane macos-complete, 2026-12-07)

The user's release shape: players download `Extermination.app` from a GitHub release (no game
data in it), give their own disc image on first launch, and play; performance work comes after.
`MACOS_APP.md` has the design, the build and the tests. This section is the list of what the
macOS version needs to be called complete, done and left. Out of scope here: performance, the
launcher (option UI), other platforms, the game rows of sections 3 to 5 (their own lanes).

**Done (with the evidence).**

| ID | What | Evidence |
|---|---|---|
| M01 | Per-user data folder `~/Library/Application Support/Extermination` (assets, `data/memcard`, the log) for the app; `EM_DATA_DIR` for any folder; a checkout unchanged (`src/em_data_root.c`) | `make test-app` 1-2 (the bundle finds itself, makes the folder, logs there); `make test-newgame-control` in the checkout unchanged (9.599849, locked_ticks 1301) |
| M02 | "Game data missing / incomplete / out of date" check at launch: the 413 files of `tools/asset_required.txt` compiled in, the install stamp's format (`EM_ASSETS_FORMAT`) | `make test-app` 1 and 4 (missing, outdated stamp, a missing file) |
| M03 | First-launch setup window: what the app needs and why, choose the disc image (or drop it on the window or the app icon), clear errors (not a disc image, raw .bin, not a PS2 disc, another game with its product code and region, a modified image), progress with the step, failure with the log and Try Again, then the game starts | `make test-disc-check` (every error class on synthetic images, SHA-1 vectors, the local image); layout checked offscreen, light and dark, idle and building (`EM_SETUP_SNAPSHOT`); not yet clicked through by hand (M-left 3) |
| M04 | The install: disc check, free space, `em_assets_build` into a staging folder, required-file check, stamp, swap by renames (an old install stays usable until the new one is complete) (`src/em_data_install.c`) | `make test-app` 2: installs through the stub's dry run and passes the New Game control test from the data folder |
| M05 | `em_assets_build` stub (`src/assetbuild/em_assets_stub.c`, runs `tools/setup_assets.py`) so the flow works before the native builder; `make app-zip` refuses to package it | `make test-app`; `make app-zip` without `APP_ALLOW_STUB=1` stops |
| M06 | `Extermination.app` target: Info.plist (bundle id, version, build, commit, macOS 11+, high resolution, graphics switching), ad-hoc signature, universal option, zip | `make app` (`plutil -lint`, `codesign --verify --strict`); `make app APP_ARCHS="arm64 x86_64"`: zero warnings; the x86_64 slice under Rosetta passes the New Game control test equal to arm64 (9.599849, the same position) |
| M07 | CI draft `.github/workflows/macos-app.yml` (macOS runner, never a disc): zero-warning build, data-free tests, universal app, test zip artifact; tagged draft release refused while the stub is linked; signing / notarization hook `tools/macos/sign_and_notarize.sh` | not run (needs pushing; the orchestrator pushes) |
| M08 | Menu bar (About, Hide, Quit Cmd-Q; Window: Minimize, Zoom, Enter Full Screen Ctrl-Cmd-F); no Command shortcut on Hide / Minimize because Command is a game key | by construction; `make test-mac-platform` (the shell's quit request) |
| M09 | Quitting: in the app Cmd-Q, the close button and Escape ask first (Escape in full screen leaves full screen); every quit, the Dock's and logout's included, waits for a memory-card save in progress (`em_frame_set_quit_gate`, `em_memcard_changing`) | `make test-mac-platform`; the gate is host-only (newgame-control unchanged); not exercised by a save-time quit yet (M-left 3) |
| M10 | Held keys released when the window loses focus; a controller reads neutral while another app is in front | `make test-input` (focus-lost case) |
| M11 | Keyboard letters and digits by physical position (AZERTY / QWERTZ / Dvorak play the same keys as US) | `make test-mac-platform` (AZERTY events) |
| M12 | No display sleep while the game is in front (controller play) | by construction (`NSProcessInfo` activity) |
| M13 | Full screen remembered with the window's size and place; pointer hidden while playing | by construction; by hand (M-left 3) |
| M14 | A fail-stop or an unreadable file in the app ends the run with an alert (what happened, the log's last lines, Show Log) instead of a stopped picture; the log is `extermination.log` in the data folder | by construction; a checkout keeps the stopped task |
| M15 | "Rebuild Game Data…" in the application menu (the player's app only): confirm, the game quits through its normal path (a save in progress finishes), the app starts itself again and the setup runs over the existing data, in its rebuild form (Cancel goes back to the game; the old data stays in use until the new data is complete) | `make test-app` 4 (`EM_APP_REBUILD_ON_EXIT=1` stands for the item: the relaunch, the setup over good data, the game again, the window's rebuild form offscreen); the menu click and the relaunch on a shown window are part of M-left 3 |
| M16 | Audio device changes: the output unit is `kAudioUnitSubType_DefaultOutput` (`src/audio/mac/em_audio_mac.c`), which follows the system's default device and resamples to it, so unplugging headphones or switching output in Control Center moves the sound without a restart | by construction (Apple's default-output unit); not exercised by hand (M-left 3) |
| M17 | One copy per data folder: an exclusive lock on `<root>/.em_lock` for the run (released by the kernel at exit, closed across the rebuild's exec); a second copy on the same folder brings the running one to the front (or says the folder is in use) and exits 1, so two copies never write the same memory cards or staging folder | `make test-app` 6 (a held lock refuses a launch, names the holder's pid, leaves the log untouched; the next launch runs) and 4 (the rebuild's relaunch takes the lock again) |

**Left.**

| ID | What | Who / needs |
|---|---|---|
| M-left 1 | The native asset builder: link it (`ASSETBUILD_SRC`), then a setup from a real unmodified disc image on a clean account, end to end | the native-asset lane; then this lane's check |
| M-left 2 | Developer ID signing and notarization (without it Gatekeeper blocks the downloaded app; right-click > Open works around it) | **user**: Apple Developer account and the six secrets (`MACOS_APP.md` "Signing") |
| M-left 3 | By-hand pass on a real screen: the setup window clicked through, Cmd-Q / Escape / close confirmations, a quit on the save screen, full screen on and off (and remembered), Cmd-Tab with a key held, a controller connected mid-game and with another app in front, an audio output switch (AirPods / USB) during play (the default output unit follows the system's default device by design), a second display | user or a later lane with a visible session (tests here are headless only) |
| M-left 4 | App icon | **user**: only our own art may be used (no game-derived art without approval) |
| M-left 5 | Older macOS: built for 11.0+, run only on this Mac's macOS; Intel Macs: the universal build compiles and its x86_64 slice passes newgame-control under Rosetta, never run on Intel hardware or through the level smoke | a test machine or VM |
| M-left 6 | Rumble on a real controller (R09): the game side is proven, `em_gamepad_rumble` records the request but drives no motor (CoreHaptics mapping wants a pad in hand) | a lane with a pad |
| M-left 7 | Release versioning (`APP_VERSION`, 0.1.0 now), the GitHub release text, and the README's player instructions (README.md is the user's file) | **user** |
| M-left 8 | Nice to have: key rebinding (a launcher option candidate, `LAUNCHER_OPTIONS.md`). (Dropping an .iso on the setup window or the app icon is built, M03, and "Rebuild Game Data…", M15; the icon drop and Open With are untested: they need Finder) | later |

Platforms (user decision, 2026-12-07): the Mac release is arm64 only (M1 and later) and iOS stays supported; making `make app`, CI and Info.plist arm64-only (M-left 5's Intel half dropped by decision) and the iOS check are **deferred** by the user until the rest of this list is done ("Dont worry about iOS now or the icons").

## 35. Lane FIN-SWEEP results (2026-12-07): the audit, C08, R02, R12, C04

**The audit** (one commit, 8a413408): every row of sections 3-5 this lane owns was re-read against its
lane section, the captures it names (decomp `build/fork_refs/fina2`, `fina3`, `finb`, `find`, `finf`,
`flyer`, `creatures*`, `bosses`, `heavy`, `laststates`, `missile`, `gsstrip`, `aimview`) and the oracle
tests section 8.1 lists. Rows whose only remaining item was "never live in a recording" are closed where
an original-instruction oracle compares the translation and the live dispatch calls it (checked:
00144C20, 0014A9A0, 001504D0, 0021FED0 in em_area01_runtime_later.inc / em_player_closure_ledge.inc);
the oracles behind them were rerun and pass (test_level11 / 12 / 14_port_reference.py,
test-level16-beast-, -area21-creature-b-, -area21-overlay-, -player-major2-, -player-reaction-,
-player-stage-workers-, -player-fall-, -effect-001E3630-, -stream-lanes-, -status-pages-reference). A
short take of section 7 that would show the same behaviour with a person's play stays listed as optional
(lane FIN-CAPS). Result: 32 of the lane's 40 rows closed, 5 open (C04, C08, L10, R02, R12), 3 the user's
(R09, R10, R11).

**C08: both one-row differences were the skip fixture's sampling.** `em_opening_control_test.c` printed
each row from the world frame's render (inside step E), while the original's captures read the loop top:
- the transition substate D_0028A9A0 steps 3 -> 2 in step G's 001AEE70, after the render, so the port's
  row showed the step one row late; the translation of 001AEE70 and its setters is the byte-matched C's;
- the facing came from the player record's +0xC4, which between stages is the port's in-stage copy: the
  player view (em_area01_player_view.c `projected`) projects g.pos / g.yaw into +0xA0..+0xBF / +0xC4 when
  an owner opens it and restores the in-stage values after its commit, the next stage reloading them
  from g. After a LOAD GAME of card g46 the AREA17 overlay 0x823BA0 places the player one row after
  control (through 001C6380's view commit), so +0xC4 read one row late; g.yaw is on the original's row.
  The fixture's position was already g.pos.

Fix (test instrumentation only; no game module changed): the fixture takes each world frame's row at the
end of its main-loop step (`em_frame_after_step`, chained; the state trace's after-step hook now chains
too) and prints the facing from g.yaw. Evidence: `finf_skip_compare.py` k6_reload_g46_10b 45 / 45
fixture rows (was 43), k6_g73_a20_arrival_10 46 / 46 and its trace equal on 647 rows (position, facing,
health, rand() with `--capture-rands`), k6_g56_cindy_1500 44 / 44 and its trace equal on 2135 rows (`--capture-rands --run 600`); `make test-cutscene-skip` with
`EM_TEST_FULL=1` 14 / 14, the 3 -> 2 step on the original's row in all 14 (rel 32), which the test now
asserts.

**R02: the 0.24 was the poke, not the port.** FIN-B's port run poked the height at frame end 30 after a
LOAD GAME of card g66, inside the loaded game's placement hold (FIN-B2's finding for l02_fall150). With
`tools/finb_poke.patch` in a private build and `FINB_POKES=80:posy:-250` (after the hold), the port
equals r02_kill on every compared tick (`finb_compare_capture.py r02_kill <trace> down 520`: 0 rows
differ): -250.24 on the entry tick as the original, 0015D460 from +1, health 0 at +2, the game over at +67.

**R12: the third conversation, unskipped.** `tools/test_level_smoke_area01.py --side a01_s7` (the
first level, AREA01's beats a01_arrival..a01_05, then the side beat a01_s7: the third talk with the
NPC, script 0x82A660, played out) passes on this build: 27 live phases checked against the captures,
a01_s7's 981 frames against route_a01 a01_s7_npc_third_talk, the drive replay serving 373 of 373
recorded reads. Its last pass was 2026-10-19 (LEVEL_SMOKE.md); this rerun puts it on the current game
code. With 23 and 26 already on the guided run, every reachable CURIOSITIES entry the row names is
compared.

**C04: closed for its behaviour; the glow's pixels are L10's.** The row's last item was the menu
player's infected glow (0020EC80 draws 001F4BF0's 001CD520 sprite at the player model's bone slot 2
when D_008104E4 is 1). Its translation is oracle-proven (test-status-scene-reference) and bound live
(em_status_models.c's sprite worker to em_effects_live's 001CD520). Its pixels cannot be compared with
an original field yet, because the port does not draw the status hub's models, or the HEALING page,
as the GS field: the renderer draws them at host resolution (STATUS_FIELD.md section 1 and section 5,
items 3 and 4; FIDELITY_FEATURES "The hub and the other pages are still drawn by the renderer"). That
is a picture gap shared by every status frame of those pages, so it moved to L10.
- Original reference, kept: `tools/capture_gs_original.py g66_area16_bed 2760 2800 --write
  3:0x8104DC:00007042 --out <decomp>/build/gspics/orig/c04_cure_latched` (new `--write`: FIN-B's
  constructed start, +0x22C = 60 after 3 vsyncs, listed in run.json; all six stops on the take).
  Row 2800 is the HEALING page opened while latched: health 9 / 60 and the gauge's red arc. Row
  2760 is black: the page's module-load frames.
- Port side, for when those pages are in the GS field: a private build with `tools/finb_poke.patch`,
  `FINB_POKES=c32330:pend_inf:60` (the engine counter of g66 row 3 in this chain; with c32331 the
  latch came a row late), `tools/guided_chain.py g16 --until g66` with `EM_START_AT_RANDS` built
  from the capture's rand column (FIN-B2's aid), `EM_START_AT_FIELD=0` (the capture's e80 ^ e88 at
  its loop tops) and `EM_GS_DUMP_AT=c<counter>` (new: a status frame steps no head hook, so a
  script-frame key never dumps one; the counter key does). Then `tools/compare_gs_frame.py <run>
  g66_area16_bed:2800 --orig-take c04_cure_latched` (new `--orig-take`). Today the dump holds the
  last world field (0.61 % of pixels equal), which is what "not in the GS field" means.

## 36. Lane FIN-CAPS results (2026-12-07): the K captures made on the original, L11 over the whole run, L13

**How.** Every capture is a closed-loop pad on the fork (`tools/creatures_capture.py`, jobs `fc_*`, dir
`fincaps`: decomp `build/fork_refs/fincaps/<job>/`, kept forever): the title's LOAD GAME of a port start
card, then the job's policy reads the original's memory each tick and only presses buttons (no memory
written: played, not constructed). Cards named `x_<variant>_<base>` are constructed (`tools/finc_arsenal.py
cards`: the arsenal bytes listed in each card's start.json). The port then plays the capture's pad from the
same card (`tools/find_compare.py <job>`): health, the player's +0 / +4 / +5, position (0.01), rand(), the pad
word, and each listed record's +4 / +5 / +6, HP and position (and its +0x1F0 span where the job names one)
per tick from control. The session ran under the run lock on fork engine 0.11.0 (hidden), between the
other lanes' sessions; no emulator was left running.

| Job (card) | Ticks | Result |
|---|---:|---|
| fc_k1_g50_death (g50) | 2969 | **all equal**: the walk to the wall, two swipes (55 -> 40 -> 10), the Gunner's grab (+5 0xD, kind 2) ending in +5 0xE and health 0 at +1023, the game over (K1, C01) |
| fc_k3_a08_bites (a08_00) | 3999 | **all equal**: AREA08's bugs; the infection steps 30 -> 45 -> 85 -> 100 at +851 / +1370 / +1740 on both sides (the original's +0x22C increments 15 / 40 / 15 on the same ticks); at 100 the latch caps the health at 60, the bites drain it to 0 (the death, +0x230 0x26) and the game over (K3, C04) |
| fc_k19_g50_gl1 (x_gl1_g50) | 899 | **all equal**: Gunner [13] 250 -> 220 -> 140 -> 60 through 0014A9A0's non-lethal branch three times (+4 2 +5 1 steps 0..2, then +4 1 +5 6), killed by the fourth round (K19, C10) |
| fc_k4_g50_gl2, _flame, _icpt, _delta, _light (x_*_g50) | 899 each | **all equal**: grenade launcher 2 (8 rounds), the flamethrower (LOWER 4, and under the DELTA auto sight: a tank loaded, fuel burning, up to 8 bursts), the interceptor (5 rounds), the gun light; the Gunners' staggers 0014A730 / 0014A9A0 and HP (K4, C05) |
| fc_k12_a04c_fountain (a04c_00) | 2399 | fountain [21] **equal on every tick** with the capture's rand() words (`--capture-rands 1`): its eruption at the player's approach, the handgun hits, state 2 at +655 (the emitter 001C1500 / 001C1570), state 3 at +865; the route's 40-unit drop off the platform lands equal (+5 5 at +128, 8 at +164). The player parts at +846 (0.018, then a slide): a bug [11] (0012A5D0) is one step ahead in the port from +13 after the card's load (the bugs' timers read the world clock, which a LOAD GAME starts elsewhere; SECOND_HALF_AREAS section 5's card class) and pushes him; the original's [11] is 102 away then. Not the fountain's code (K12) |
| fc_k5b_g49_gl1, _flame, _icpt, _missile, _shot (x_*_g49, AREA11 entry 3) | 899 each | **all equal**: 60 idle ticks after control (a LOAD GAME's placement hold drops earlier presses: the first fc_k5_* captures, kept, fired the handgun only), then R1, R1 + SQUARE for the unit's sub-weapon and 16 shots in two directions: a grenade and its blast, the flamethrower's tank (fuel 100 -> 96, 8 bursts), an interceptor round and its blast, a missile and its blast, a shotgun shell (K5, C07) |
| fc_k16_g47_idle (g47) | 7428 compared | the haze did not come: the creature's attacks kill the standing player at about +5460, and the capture stops at the title; [58] equal but 13 samples, rand() parts at the scene (the drive switch on, as b_g47_idle); a port build with a probe on 001E04E0 saw no call (K16 stays) |

**Rows closed or narrowed** (section 7's cells): K1, K12, K19 closed; K5 to shots at creatures and the sights; K3 to booster B, cue 24 and 60 s of
infected play; K4 to the sights (R2 scopes, night vision, the radar); K7 partly (the grab's 0xE, a 40-unit
landing); K10's last part (the third conversation played unskipped: beat a01_s7 PASS); K2, K6, K9, K11 were already closed by earlier lanes and are marked so. L11 closed over the whole run; L13 re-verified (below).

**Left for the user (why).** K3's booster B / cue 24 / infected minute (the bites kill a standing player 16 s
after the latch: a player fights the bugs off, walks to another area, opens the status screen); K5's shots at the return visit's
creatures (the captures fire at nothing near entry 3's arrival) and its sights (as K4); K7's tower fall, ladder / hanging hits and ledge grabs (each needs a
place found and a timed press); K13 (78 rooms: the route policy can walk to a door, but AREA07's door [15]
from a07_00 was not reached: the room's creatures knock the 32-health player back); K16 (staying alive in
AREA17's far mode for thousands of frames); K17 and K23 (sections 30, 31); K20 (no drop near a large
creature found: AREA08 sub 0's floor is flat at 220); K24's contact with a status from 0021BB00's list (its
kinds include the ledge climbs 8 / 0x11; no capture put one at the fire; not attempted here).

**L11 over the whole run.** `tools/fine_load_frames.py --takes STITCHED PLAYED [HOST]` reads watch_takes'
recordings (the original's stitched.rec and the port's played.rec, whose phase column marks a load) and
lists every load segment's frame count on both sides. The guided chain g01..g80 played with the recorded
drive and bank timing (`watch_takes.py --check --root`): 271 of 271 load segments equal, 107 of 107 where
the place changes, so the code-driven frames all match. The same chain at host speed (`--no-drive-replay
--no-bank-replay --env EM_PS2_DISC_DRIVE_TIMING=0`) reaches 53 loads before it leaves the recording at an
AREA13 scene (segment 256, 21.93 away: the pad was timed to the original's disc-paced scene, so a host-speed
replay of a PS2-timed chain can only be compared up to the first disc-timed scene); all 53 are shorter, none
longer (4849 original frames, 1635 port; AREA0B -> AREA01 302 / 94, AREA02 -> AREA04 323 / 83, AREA04 ->
AREA0D 338 / 109, AREA00 sub 0 -> 1 90 / 9): disc time, the optional drive switch's business. L11 closed.

**L13.** Closed by lane ENDING (section 25); the whole-run check above re-verified the handoff segment
(segment 1460) 27 / 27 with the drive replay.

## 37. Lane SOUND-2 results (2026-12-07): the live voice path (S01, L09)

**Changed in the Original output** (branch `sound2`; decomp branch `sound2` for its own decoder):
- **The ADPCM decode rounds** (`(s1 f0 + s2 f1 + 32) >> 6`) in every decoder the port plays from:
  `em_iop_stream` (streams), the SFX registry exporter and its native step, the startup-audio /
  opening / Roger media exporters (now `tools/spu2_adpcm.py`, not the decomp's decoder) and their
  native steps (`ab_audio.c`). Re-proven native = Python and re-pinned: startup_audio,
  opening_media, roger_media, sfx_registry, area00/01/02/04/06/13/19/22_sfx, sfx_registry_final.
  **Main's assets must be re-exported** for these steps (the files change).
- **The Gaussian over i..i+3** with ENVX and the volume as floored Q15 products in the SFX
  renderer, the stream voices (the next block's first three samples decoded ahead) and the
  startup sounds (`em_spu2_gauss.h`). A non-looping voice is silent once i + 3 passes its last
  sample; the voice record's end and its ENVX feedback are unchanged (L09 item 8 is still open).

**Evidence**: `make test-spu2-voice` "live": the registry exporter's decode of the capture's
sample, keyed and rendered by the port's own SFX driver, plus the core chain, equals the fork's
tap over the isolated title cursor sound (1,900 samples, both sides, key-on at the same sample as
the model); the old truncating decode is caught (374 differences). `SPU2_OUTPUT.md` "The live
voice path" has the detail, why the earlier proofs passed with a truncating decoder (they compared
against decodes written with the same formula), and the tests updated.

`make test-spu2-stream-voice`: the stream backend's voice walk equals the proven voice model over
the same memory (loops, a non-repeating end, three pitches; 0 of 12,400 samples differ).

**The reverb's input downsampler is matched** (comparison-only, the reverb is not live): each
tap's product rounded half up, then summed, is inside the bounds the original's effect memory puts
on every step, 5,572 of 5,572 over seven tick intervals (`make test-spu2-effect-input`; the old
floored sum: 2,043).

**Still open in S01**: no isolated stream voice on the fork (the stream path equals the proven
model, not a stream capture); the core stage (step 4: reverb with its input downsampler and output path, EVOL, the
master volumes and core routing) is not in the live output; envelope curves and the rate-0x7F
step; loops and other pitches. **L09**: unchanged; item 8 needs the fork's per-voice end events
(lane FORK-SPU2).


## 38. Lane FIN-SWEEP round 2 (2026-12-07): L18 started (HEALING), L10 unchanged

**New row L18** (section 4): the status screens drawn as the GS field, split out of L10 by the
coordinator because every player opens START.

**HEALING closed** (STATUS_FIELD.md 3i). 00208AD0's ring builder 002082B0 is translated
(`em_uip_002082B0`) and proven against the original instructions in `make
test-ui-packet-reference` (52 records under EM_TEST_FULL=1, 2 to 256 vertex pairs, the bytes, the
cursor and the stores; 4 of 4 mutations killed). The page is bound to the GS field; its leaves and
the gauge's reach the slot-1 packets at their call time. Against constructed original captures
from g66: the live list equals the original's at every byte but the DMA tags' unsent words once the
status clock UI+0x20 is aligned, and the port's prompt frame is 0 of 114,688 pixels off the
original's displayed field. The one difference before alignment (the gauge's sweep bands, 3 clock
steps) is the status screen's open-to-page frame count: the page modules load at host speed.

**Comparison aids.** EM_GS_DUMP_AT's json gives `bg` / `bg_steps` / `ui_clock`;
`capture_gs_original.py --write rROW:ADDR:HEX` writes them at a row's loop top. A `c<n>` field is
frame n - 1's list, and a constructed row's list may land in the other buffer from the port
frame's: compare equal FRAME_1s (STATUS_FIELD.md 3i). When a frame differs, replaying the captured
list (`--ram`'s s1.ee) through the CPU GS model, alone and with the port's slot-1 bytes substituted,
separates a list difference from a GS-model difference in seconds. Here the model drew the
original's list exactly.

**Left on L18:** the hub's 2D layer and its models through the object kernel's GS output (C04's
glow on the menu player among them), MAP (00208040 and 001B0000's models), DRAW_OTHER and the page
transitions; per page: capture its list, bind its leaves, then compare a constructed capture as
above. **L10** is unchanged this round: its residuals still need the DRAW_LIST_AUDIT section 4
trace, and its never-compared items still need captures. No Python exporter changed, so the native
asset steps need no change.

## 39. Lane SOUND-3 results (2026-12-07): the effect's output path (S01), the stale sweep fact

**The reverb's output path is matched (S01 step 3; comparison-only, the reverb is not live).** From
fx row 192's effect memory of the isolated title voice (decomp `build/fork_refs/spu2_voice/
title_cursor`), the model with the exact input reproduces the original's effect memory word for
word at all 207 later reads (3.45 s, words up to ~5,000: the reflections, combs and all-pass stages
at real levels) and, with the upsampler rounding each doubled tap's product half up, EVOL 0x5998
and the return mixed one sample after its input into core 0's dry sum, the fork's tap on all
331,454 samples of 165,768 frames, both sides: the whole sound, its end and the effect's decay
(`make test-spu2-effect-output`; the floored upsampler: 61,254 differences). EVOL 0x5998 is the title menu's own 0x16 (decomp
`src/func_001AC480.c` state 0) and the only value the tap allows. The title residue of round 8
(the (-2, -1) / (-1, -2) alternation) is the same rule's output. `SPU2_OUTPUT.md` "Step 3: the
output path".

**The area11_sfx sweep's stale fact (fixed).** `tools/test_area11_sfx_reference.py` failed on main
because the second-half exporters' attachment-aware wrapper (`export_second_half_common.
_attachment_aware`) kept the slots it had found attached in one scope (`_ATTACHED`, keyed by slot
only) for every later scope: AREA04 sub 0, bound after the AREA17 take's scope in the registry
export, was told its group 3 bank 0 is "the fitted attachment's bank" although its captures show
handle 3's header 0x1800030 without SShd magic. The wrapper now clears the list at each scope's
binding. Every scope's capture-built refusal text then equals `tools/sfx_disc_facts.json` except
AREA02 sub 2, whose recorded text had itself been made by the leak (its captures, the s87 route
sets a04e / a02c, show the same header 0x1800030 without magic and no attachment): its facts row
is corrected (and the native builder's embedded copy, `src/assetbuild/ab_data.c`, regenerated by
`tools/assetbuild/gen_data.py`). The text reaches the registry's report (`sfx_registry.json`):
native = Python re-proven for sfx_registry and sfx_registry_final (`compare_native.py --python`,
4 of 4 files identical); main's installed report already carries the corrected wording (it was
made by a capture-mode run), so no sound changes.

**The core stage module (S01 step 4, begun; not in the Original output).** `src/game/
em_spu2_core.{c,h}`: the two cores with MMIX routing, core 0 into core 1 through AVOL, each
core's effect with its one-sample return latency, the masters. The reference test above runs this
module, configured as the original's initialization leaves the hardware, and it equals the tap on
every sample (the return without its latency: 200,898 differences); the live SFX driver renders
the stage's per-core dry / wet buses (`em_sfx_driver_render_bus`, the applied EON kept in
`driver->eon`), and for the capture's voice its bus equals the model's on all 40,000 frames.
Wiring it into `em_bgm.c` needs
the producers split into per-core dry / wet sums and evidence this lane could not get without the
fork (`SPU2_OUTPUT.md` "Step 4: the core stage" lists it); the Original default is unchanged.

**What this lane needs from the fork (lane FORK-SPU2):** register-access sample times (MVOL /
EVOL writes against the tap), per-core stage taps over gameplay (core 0 apart from core 1),
per-voice end events (L09 item 8) and a working `spu2_regs` (the VMIX words live, not from the
initialization oracle).

**L09 item 8: the non-loop end rule (fixed in the Original output).** The fork's event log
(pcsx2-agent 0.12, branch spu2-taps; `capture_sound_original.py ... --spu --events --stages`, decomp
`build/sndpics/orig/g42_area18_area14/spu_events_r0_130`, kept) puts every KON write and every
voice's end on the tap's sample axis: 0x7E6 ends on the first output sample whose source index,
counted from the KON, reaches 10,192 - 16, at pitches 0x540 and 0x3EE, every repetition; a looping
sample's ENDX in the window sits at the same place. `em_sfx_bank.c` ends a non-looping voice there
(before: the index passing the last sample, 46 output samples later for 0x7E6). On chain g18's
g42 0..600 (same card start, both builds, `compare_sound_ticks.py`) the late reset at 419783 is
gone (vo 59 -> 47, envx 57 -> 45 differing ticks); the key-on at 420286 is still two voices
short, which is not the end rule. `test_area11_sfx_runtime.py`'s independent model takes the same
rule. The voices' sound changes only at their quiet ends.

**L09 item 8, the rest (lane SOUND-6, 2026-12-07).** The key-on at 420286 is AREA18's 0x15C, a global
sound no earlier recording had requested, so the registry lacked it and `em_sfx.c` dropped it
silently. The registry exporter and the native builder now add every global group-1 id (201 ids;
`SFX_REGISTRY_FIRST_LEVEL.md` section 2), and an id the registry lacks is reported. Chain g18
(`--steer g41`, `--iop-align`), g42 0..600: ser 47 -> 0, tlr 38 -> 0, vo 47 -> 1, envx 45 -> 1,
cur 84 -> 37 differing ticks. AREA17's 0x411 is a same-exchange key-on / key-off pair that the
original let through at 438395 (the key-off landed in the next SPU2 sample, so four voices released
and freed track 0); the port loses every such key-off, the common outcome. Sub-sample IOP timing,
not reproduced (`SOUND_SECOND_HALF.md` 5 item 8); the comparison of g46 keeps its 180 ticks.

**Gameplay register values from the stage tap (same capture).** In AREA18 both masters are 0x3FFF
(the stage's 32,766) and EVOL is 0x1999 on both cores (the title's 0x5998 is the menu's), AVOL
0x7FFF, BVOL 0: so EVOL changes with the game's state, and the core stage must take every 0x16 at
its sample. A first attempt to prove the stage on this window's per-core voice sums found core 0's
and core 1's effect returns too quiet in the first 400 samples to fix the cursor; a longer search
window is the next step.

## 40. Lane FIN-CAPS round 2 (2026-12-07): the card-start class was a port defect; constructed captures

**The card-start class, settled: a port defect, fixed.** Round 1's K12 part (bug [11] one step ahead from +13
after a LOAD GAME) was not the card and not the world clock: 0x70003B68 and D_00810750 are equal on both
sides at control (the capture now reads both: `clock` / `wfc` in the fa table; the port's EM_RELOAD_TRACE
writes `clk` / `wfc`). A probe on every rand() call (CREATURES_RANDLOG) against the port's EM_RAND_TRACE
showed the port drawing one rand() fewer every frame: the glow 001F4BF0 ran 8 times a frame on the original,
7 in the port, and the missing caller was 001F8350, the infection node 0x80000048. The original's 0015C420
(the player's init at every area build, decomp src/func_0015C420.c, byte-matched) ends with
`if (+0x234) +0x1C = 001EFE00(0x80000048, player)`: an infected (latched) player gets the node back after
every load. The port's 0015C420 (em_area11_spawn_player_children_0015C420) stopped after 001F0120(0x3B), so
a loaded or area-changing infected player had no particle node and every later random draw was one off. Now
translated. Evidence: fc_k12s_bugs (a04c_00, infected) 399 ticks and fc_k12_a04c_fountain 2399 ticks **all
equal without the capture's rand() words** (the stream equal from control); the round-1 captures still all
equal (K1, K3, K19, K4 delta, K5 flame); test-start-at and test-newgame-control PASS; the whole guided chain g01..g80 (`watch_takes.py --check --root`, the recorded drive timing; g80 starts infected) 676,358 ticks compared, all on the recording, 1463 of 1463 segments exact, no fault; the mid-route singles on
infected cards (a04c_00, a07_00, a03c_03) fail at the end-block health byte with and without the fix (a
pre-existing class of the single-beat runs, not this change; a04c_02 PASS). The infected start cards are
a03c_03, a04c_00..02, a07_00, area14k, g80, k01_03..05. A port card loaded on the original behaves as the
original's own: no card field differed (the writer is byte-identical, SAVE_GAME.md section 7).

**Constructed captures** (the coordinator's rule: a write only places the player; the code under test runs
unmodified). `tools/creatures_capture.py` jobs take `pokes` [(frame, field, value)], `heal` (first, every,
value: health D_00810858 and the record's +0x220) and `place` (frame, x, y, z: both position copies); each
write is listed in capture.json. `tools/find_compare.py` gives the port the same writes through
`tools/finb_poke.patch` (FINB_POKES, a private build, never in src/; now posx / posz and 4096 writes) at the
port's control + frame + `--poke-shift 3` (the original shows a write made before step f on row f + 3).

| Job (card) | Ticks | Result |
|---|---:|---|
| fc_k16_g47_heal (g47) | 29,999 | heal every 30 ticks: the haze 001E04E0 ran six times on the original (probe log, 69 frames each, from +6463); the port equal on every tick (player state, position, rand(), [58]) but two 30-tick health windows (+13143, +20283) where a hit lands in a write's tick (the aid's order, not the game) and [58]'s +0x414 / +0x418 on +1..+13 (K16) |
| fc_k13_a07_door15 (a07_00), scouting only | 900 | placed at door [15] with Use: action +5 0x24, 25 units through, no room move (K13 open) |

**Left (why).** K3's booster B, cue 24 and infected minute, K4 / K5's sights (R2 with each scope, L1 / L2
zoom, the DELTA / interceptor / missile sights: find_compare does not compare the camera block or the
zoom D_00810248 yet; section 23's x_flame_g76 already has the radar), K7's falls and ledge grabs, K13's rooms,
K20, K24's status variant, K17 / K23: not reached in this round (the round went to the defect above and the
write tooling); each is now a constructed job of the same kind. L15's pixel proof: a GS capture of
fc_k16_g47_heal's haze frames.

**Round 3: the infected single beats' health byte is the beats' start, not the port.** The single
beats a04c_00, a07_00, a03c_03 (and a03c_01 in the chain) end with another health than their recording
(a04c_00: port 49, recording 44). They have never passed (AREA03X_PORT.md's beat table, lane N1
2026-10-31: "health 44 by a low byte", "health 58 for 56", "health 70 for 90"), and they fail the same at
main of 2026-11-20. Their recordings are continuous plays (levels-recordings-20261030-1, from the area's
arrival); the beat starts from a LOAD GAME of the card and steers the walk. For a04c_00 the recording takes
one 10-point hit at row 176 (m1F0 0x3E) and nothing more until its -2 at the end; the port takes one 5-point
hit, then the same -2 (51 to 49). The original itself, started by a LOAD GAME of the same card
(fc_k12_a04c_fountain, section 40 above), takes 5-point hits every 182 ticks while latched (+220, +372, +554, ...),
and the port equals it on every one of 2399 ticks, health included. So the original from the card behaves
as the port; the 10-point hit belongs to state the card does not carry (the recording's history: its
creatures and the latched drain's timing). Not fixed in src/: nothing in the port differs from the original
there. Next step for whoever wants these beats green: name the unsaved state (a capture of the recording's
source state against the original's LOAD GAME of its card) and add it to `EM_START_AT_RESTORE`'s copy (a
comparison aid), or re-record the beats from a LOAD GAME.

## 41. Lane FIN-SWEEP round 3 (2026-12-07): the count-up hub in the GS field, L10 narrowed

**The hub** (STATUS_FIELD.md 3j). The original's hub list (g66 row 2900, walked from the capture's
RAM) is the head, slot 1 (0020A7A0's background and 00209DF0's 2D layer), then channel 0's model
units (object-kernel CALLs), then channel 3: the models come after the 2D layer. The port now builds
that list live: em_status_hub_ui's stream reaches the packet sink in the original's call order, with
00208750's marker strips (`em_uip_00208750`, proven against the original instructions in `make
test-ui-packet-reference`: 8 cases quick, 29 under EM_TEST_FULL=1; 4 of 4 mutations killed), and
every 001CB580 draw of the hub walk is the original's 001CB4F0 sequence
(`em_owner_draw_live_001CB4F0`), whose unit the field's list walk replaces with the object kernel's
GS output. DRAW_HUB claims the field only when every model was such a unit; otherwise the GPU
renderer draws the frame as before (the menu player's costume and infected variants, which have no
raw export).

**A port bug fixed.** During the count-up after HEALING's Yes, the original's menu player reads the
counting vitals (its tint, and its clip 0x0A at or below 35 health); the port's walk read the
record's, so the menu player kept the old infection's tint and the low-health clip until the commit.
The host's walk now takes the hub's vitals.

**Proof.** Chain g16 -> g66; the port's state after c35228 equals the original's at loop top 2901
in the menu player's pose and tint, the status clock and the trail ring; only the background counter
differs (module loads at host speed). With that counter written into the original
(`build/gspics/orig/g66_hub_bg35228`), the port's fields c35230 and c35231 are 4 of 114,688 pixels
off, each one level; the original's own GS stream of that frame replayed through the port's CPU GS
model is 0 pixels off the port's field, so the 4 are GS-model residue (GS_EXACT.md section 8).
New aids: EM_GS_DUMP_AT's json carries the trail ring, each dump writes the status models' pool,
EM_STATUS_GS_DUMP_FROM and EM_STATUS_GS_KICK_DIR.

**DRAW_OTHER** has no live path: the host sets no other-page hooks. **MAP**: the list is captured
with its RAM (decomp `build/gspics/orig/g02_map/r4000`); slot 1 holds the 2D layer and two clip
units (object kernel, then the clip program 0x002354A0), which em_object_unit parses; the page, its
00208040 sink and 001CB480's clip units are not bound yet.

**L10.** The replay split (the fork's GS dump, field 0, through the CPU GS model) separates the
port's list from GS-model residue. g73:3500: one pixel is the port's (199,204, under the last text
line's shadow quad; the 21 quads are byte-equal, so it is a glyph upload or texel at TBP 0x1B00, not
traced yet); the rest is residue (two glyph texel pixels of GS_EXACT.md 8.7 and one-level pixels).
g73:2700: 24 pixels are the port's, the shadow strip's (PRIM 0x07C) alpha at its edge (x 334..346,
y 175..177); 25 are residue (max 4). AREA18's GS pages 0x1CC..0x1E3 hold AREA14's textures in the
original (byte-identical to its memory at g41 row 30): leftovers the port's chain does not carry
(g18 starts from the g41 card), sampled by nothing, so not a picture difference.

**Left:** L18's MAP binding and comparison, the hub's variant models (a raw export of D_0028A584 /
588 / 58C / 590 from an asset exporter, mirrored in the native builder), the page transitions; L10's
g42:1500 trace, the g73:2700 shadow edge and the g73:3500 texel, and the never-compared items.
No Python exporter changed this round.

## 42. Lane FIN-CAPS round 4 (2026-12-07): K13's room moves (two port defects fixed), the sights, L15

**How.** As sections 36 and 40 (`tools/creatures_capture.py` jobs, `tools/find_compare.py`; decomp
`build/fork_refs/fincaps/<job>/`, kept). New this round: the route step `('door', record, dist, n)` (walk to
a door record's front on the player's side along its heading +0xC4, face it, Use until its sub-state
leaves 0); the per-tick table and the port's EM_RELOAD_TRACE now hold the area bytes, the camera block
D_008101E0..4F (with the zoom word D_00810248) and the eye / target D_008105D0..EF, and find_compare
compares them (`area`, `cam8`, `zoom`, `camblk`, `eye`); `--bin` runs the private FINB_POKES build of a
second worktree from this checkout; a job's `gs` frames keep the original's GS memory at its fa rows
control + F + 1..3 (`build/gspics/orig/<job>/`), and `find_compare.py --gs` dumps the port's field at the
paired engine counter. The emulator sessions ran under the run lock between other lanes' sessions.

**K13: AREA07's door [15] was never at the placed point, and the port had a defect behind it.** The
world graph's AREA07 [15] (001BC350, id 6: room move e2 / e1) is pool record [36] at (420.5, 220, 655.5),
yaw 90; round 2's placement (332.6, 239.7, 589.1) stood at no door (the player fell to the floor and walked
off by action 0x24; pool [15] is another record). Played from card a07_00 with no write (walk east, the
door step, Use, then back through it): the room move to entry 1 at +559 and back to entry 2 at +1025 on
both sides, and then the rand() stream parted 3 ticks after the return. A probe on every rand() call
(CREATURES_RANDLOG) against the port's EM_RAND_TRACE: the original's point-light sway 001D7C30 starts
drawing two words a tick at entry 2, the port's never did. 001F6EB0 (byte-matched) keys AREA07 sub 0 and
AREA18 on D_0025D524 / D_0025D6E4, the +0x24 handles of the room lists 0x25D500 / 0x25D6C0: at entry 1
with a handle it releases the list (001F6E80), at any other entry with -1 it registers it again
(001F6E40). The port's barrel read those two words from a globals struct nothing filled (always 0, "a
handle"), so a room left through entry 1 stayed without its lights. **Fixed** (`em_effects_live.c` reads
both from the lists window, the one copy 001F6E80 / 001F6E40 write); fc_k13c_a07_door6 now plays **1499
ticks all equal** (area bytes, player, position, rand(), the doors' records); test-effect-manager(-reference),
test-effect-kinds-reference and test-newgame-control PASS. FIN-E's door sweep (section 18) could not see it:
its runs were fail-stop checks with no comparison, and the return to entry 2 drew nothing wrong, only less.

**K13: a second defect at AREA07 entry 4.** fc_k13i_a07_door5 (a07_00, played: walk to door id 5, the
world graph's pool [35] at (359.0, 649.5), yaw -90, Use, then back through it) reaches entries 3 (+461)
and 4 (+924), both on section 18's list, on the same ticks on both sides. From +925 the player's +0 was 1
on the original and 3 in the port: the creatures had hurt the player in the second transit (+787, +0 = 3
with a pending damage), and 001B07C0(1), the room move's placement, drops a pending damage or infection
(+0x224 / +0x22C) and writes the event byte +0 = 1. The port computed that byte (EmSpawnIo b000) but
`spawn_commit` never stored it ("no port storage, 1 in every capture"), so the port's player stayed at 3,
the gates that need +0 == 1 (0021BD10, 001A8840, 001A8970) stayed shut, and the original's later hit
(+975, 30 -> 28) and its knock-back (+1303, +4 / +5 2 / 0x0B) never came. **Fixed** (`em_scene_bindings.c`
`spawn_commit` stores it to the live record); fc_k13i now equal on all 1499 ticks for health, the player,
position, rand(), pad and area bytes; the camera block's word D_00810240 alternates one ulp (259.50015 /
259.50018) on 6 ticks of the first door's slide (+191..+199), the eye equal.

| Job (card) | Ticks | Result |
|---|---:|---|
| fc_k13c_a07_door6 (a07_00), played | 1499 | AREA07 sub 0 entry 0 -> 1 (+559) -> 2 (+1025) through door id 6: **all equal** after the fix (before it, rand() from +1028) |
| fc_k13e_g44_door18 (g44), placed | 1799 | AREA18's slider id 0 (pool [28] at (456.3, 100, 189)); the player placed 7 units in front at frame 200 (a walk from the arrival stops at a box at (421.7, 195) and the hold's gunner: fc_k13f scouting), then Use both ways: the room moves 0 -> 1 (+392) and 1 -> 2 (+822), the player's states and position equal to +1089; rand() parts at the write (+203: the original's creatures 00128614 / 0012B494 draw on the tick the player appears, the port's do not; the aid's write order, as section 40's heal windows) |
| fc_k13d_g44_door18 (g44), kept | - | the same with the write at frame 40, inside the arrival's slide (+5 0x1C): the original's slide step moves the written position on, the port's write lands after it; not a comparison |
| fc_k13g_a19d00_doors (a19d_00), played | 2999 | AREA19 sub 1's door id 8 (the world graph's [52], pool [62] at (969.7, 380, 859.3)): the walk to its front stops at (966.7, 370, 877.2), the door standing on a floor 10 units up (a step or a climb first); no room move; the 2999 ticks all equal (a stand at a wall) |
| fc_k13i_a07_door5 (a07_00), played | 1499 | AREA07 sub 0 entry 0 -> **3** (+461) -> **4** (+924) through door id 5 (pool [35]), both rooms no take entered: **all equal** after the second fix (before it, the player's +0 from +925, health from +975, rand() from +1126); D_00810240 one ulp apart on 6 ticks |
| fc_k13h_a19d00_door8 (a19d_00), placed | 1499 | the same door with the player placed 7 units in front of it (frame 40, standing), Use both ways: AREA19 sub 1 entry 1 -> **0** (+257, a room no take entered) -> 1 (+578) on both sides; the player, position, rand() and area bytes **equal on all 1499 ticks**; the camera block and eye differ from the write (+43) to the room move (+257): the original's camera chases the placed player one step before the port's write lands (the aid's order), and the room move's camera reset ends it |

**K4 / K5: the sights, played.** Twelve jobs `fc_k4s_<card>` (one route: R2 40 ticks, R2 + L1 60, R2 20,
R2 + L2 90, three R2 + CIRCLE shots, then R1 with L1 / L2 and two shots; 899 ticks from control) on the
AREA16 start points sight_zoom (CA7 8), sight_night (CA7 9), sight_delta (CA4 0), sight_interceptor (CA4
1), sight_missile (CA4 2) and on x_gl1_g50, x_gl2_g50, x_delta_g50, x_icpt_g50 (AREA01 sub 1) and
x_gl1_g49, x_icpt_g49, x_missile_g49 (AREA11's return visit): **all equal on every tick**, the camera block
D_008101E0..4F bytewise (its action 1 and states 0 -> 1 -> 2 -> 3, the scope's zoom word 0 -> 1.0 in 0.02
steps under L1 and back under L2), the eye / target within 0.01, the player's +4 / +5 (the scope stance
+5 0x1E, the aim 0x1D), position, rand() and pad. The logic only: the four sights other than the zoom
scope are still not compared as pixels (FIDELITY_FEATURES "The weapon sights' packets"); the night vision
ran in the AREA16 bed room, not a dark room.

**L15: the haze frames captured, the pixel proof still open.** fc_l15_g47_haze replays fc_k16_g47_heal (card
g47, the idle pad, the same health writes) to +6600 under the software renderer and keeps the GS memory at
fa rows control + F + 1..3 for F = 6440 (before the haze), 6470, 6490, 6510, 6528 (decomp
build/gspics/orig/fc_l15_g47_haze/, kept). The replay is the kept capture's run: rand() and position equal
on all 6599 rows from control. The port with the same writes (`find_compare.py fc_l15_g47_haze --gs
--poke-shift 3 --bin <the FINB_POKES build>`): 6529 ticks equal (player, position, rand(), the camera block,
the eye), [58] apart from its known +0x414 / +0x418 on +1..+13 (section 40). The fields: best alignment
(the original's loop top F + 1 or F + 2, the other buffer of the pair) 97,910 .. 105,313 of 114,688 pixels
(85..92 %), no alignment exact (port counters F - 4 .. F + 4 tried at F = 6490). The differing pixels
are the snow (the flakes' places and the near flakes' discs), the fire's glow on the left and the
player's figure: section 22's residual class for this card, not the haze. The creature [58] and its ring
are not in view in these frames (the camera looks past the player, away from the disc centre), so they
prove nothing about 001E04E0's pixels. Next: the same run with the player turned toward (340, 270) before
+6463 (a 'face' step; check first that the turn keeps the creature's far-mode rolls), or a GS read of
the haze's own primitives (the port's draw list per owner against the original's GS packets).

**The whole guided chain, once at the end.** On the branch with both fixes and main merged (58ab90e6):
`watch_takes.py --check --root ../extermination-decomp/build/guided_play g01_title_newgame` (the
recorded drive timing) compared 676,358 ticks, all on the recording, **1463 of 1463 segments exact**, the
port exit 0 and no fault: the same as round 2 (section 40), so neither fix changes a compared tick of
Claude's run (both were exact before them too). test-newgame-control and test-spawn-place-reference PASS.

**Not reached this round (why, and the next step).**
- **K3** (booster B as the cure, cue 24, 60 s of infected play with the status screen): needs status-screen
  navigation (the HEALING / ITEM pages' cursor) on a latched card; a07_00 is latched (the K13 runs above
  played 1499 latched ticks equal, two room moves included, but a room move is not the area change cue 24
  wants). Next: a 'menu' route step driven by the page record (D_008106B0..) and a lift or door with
  bit 7 (an area change) from a07_00 or a04c_00.
- **K7** (tower fall, ladder / hanging hits, ledge grabs elsewhere), **K20** (a large creature led off a drop),
  **K17** (the heavy beast's jump aside), **K23** (the one-frame sink window): unchanged; each wants a place
  found and a timed press (sections 30, 31). Not attempted this round.
- **K24's status variant**: 0021BB00 answers 1 for +0x1F0 kinds 8..0xA, 0x11..0x13, 0x14, 0x15 / 0x16,
  0x18 / 0x19, 0x1B / 0x1C, 0x1E..0x20, 0x23..0x26, 0x28, 0x2E, 0x2C (unless +0xD 2) and 0x0F outside the
  fall's (1, 8, 2 / 4 / 5); the reachable one at the fire [39] is a fall (0x0F) or a ledge climb (8 /
  0x11) through its volume. Next: a running jump (Cross at a run, 0015EC50) from the ledge above the fire.
- **K13's other rooms** (71 destinations left): the door step and a placement reach any door whose record
  is known; each is a two-minute job. The next ones: AREA22 door [10] (pool [28] at (115, 239, 281.5),
  lock bit 3 from the reader [9]), AREA04 sub 1 entry 5 from AREA20.

## 43. Lane FIN-SWEEP round 4 (2026-12-07): MAP in the GS field, its transitions, the variants, g42:1500 split

**L18, MAP closed** (STATUS_FIELD.md 3k). The page 0020F950 is bound (with its 00208040 flat
triangle as em_uip_00208040, a sink the page set gained) and 001CB480's draw is translated
(em_owner_draw_live_001CB480): 001C7420 on channel 1 (the slot-1 list, the em_uip builders'
cursor, so the units land in call order), then 001D3BA0's kernel and clip passes; it emits no GS
state of its own (no 001D1F80), so the list's state stays in force and em_status_gs_page
skips D_00815360's state block for such a unit. The models come from module 0x1E's bank
(D_0028A570) through the live loader. Proof: the guided chain from New Game through the MAP take
(port counters equal the original's), fields c7172 / c7173 against row 3960, c7210..c7213
against row 4000 and c7242 / c7243 against row 4030: 0 of 114,688 pixels each; every MAP frame
(counters 7170..7251) has its two units and is presented as a field. A walk whose units did not
all build hands the frame back to the renderer (no partial field).

**The page transitions at the MAP take** (decomp `build/gspics/orig/g02_map_open`, rows 3927 /
3940 / 3955; `g02_map_close`, rows 4040 / 4043 / 4046 / 4048, RAM and GS dumps, kept): port tags
7139..7168 are black pictures (the all-black target's present hash), tag 7169 a zero field, tag
7170 the first MAP field: the original's black buffers at loop tops 7141..7171 and its MAP buffer
at 7172. At the close the last MAP field (c7251) is 0 pixels off, tags 7252..7259 are black on the
original's black buffers at loop tops 7254..7261, and the first world frame (c7261, the fade's first
step) is 0 pixels off loop top 7262. Rule: the port's dump c(n) is the buffer the original completes
at loop top n + 1; a present-log tag t is c(t + 1); a frame presented without a GS field leaves the
GS model's memory stale, so compare its present hash. Not measured: the hub's own transitions
(0020EE50 state 3).

**The variants.** D_0028A584 / 588 / 58C / 590 (D_0028A490[0x3D..0x40]) already had raw exports
(tools/export_player_model_variants.py, loaded into the player's bank at 0xFC01C0, 0x10029C0,
0x104A9C0, 0x10991C0, the table's words), so no Python exporter or native step changed and main's
assets need no refresh. The host's unit hook builds them as D_0028A57C. A walk that drew
001F4BF0's glow (001CD520) stays on the renderer: where the sprite stands in the slot list is not
compared. Neither a costume's hub nor the glow frames are compared by pixels.

**The MAIN hub away from the count-up**: not compared. No kept capture shows it: g66 goes bed,
HEALING, count-up hub; the census places the START hub in route beat aim_05_burst_fire, whose
states are old-format. It takes the proven field path (the same leaves and units as the count-up).

**L10, g42:1500 is GS-model residue.** The steered chain (`guided_chain.py g18 --steer g41 --until
g42`, g42 on the row through row 1502) dumped rows 1500..1502; decomp `build/gspics/orig/g42_l10`
(row 1500, stops 1501..1503) and `g42_l10b` (row 1498, stops 1499..1501), both with RAM and the GS
dump, kept. The port's frame of row 1500 is 35 pixels off the original's (34 by one or two levels,
one by 55 at 223,75); the original's own GS stream for that frame through the CPU GS model gives
the port's field exactly (0 pixels), so all 35 are the GS model's. The 55 is one texel of a
perspective-textured, Gouraud, fogged triangle strip (PRIM 0x03C, STQ) sampled one texel over:
an open GS-model texel item, not the port's list. Row 1502's frame: 39 pixels, max 2, the same
split (0 pixels port against replay). Row 1501's frame (the other buffer): 27 pixels, max 1.

**Not done:** g73:2700's 24-pixel shadow edge and g73:3500's texel at TBP 0x1B00 (round 3's port
items). A prim-level comparison needs the port's GS register stream for a world frame;
EM_GS_STREAM_DIR passes over frames with their own CLUT loads (every world frame tried at g73:2700
was the 0x80038 target's), so that needs a new dump switch. The never-compared items are unchanged.

**Gates** (each commit): `make -j8 INC=1` zero warnings; check_no_disassembly clean;
test-newgame-control, test-ui-packet-reference, test-status-gs-page, test-status-pages-reference,
test-status-runtime, test-status-hub-ui-reference, test-status-models, test-start-at PASS.
No Python exporter changed this round.

## 44. Lane FIN-SWEEP round 5 (2026-12-07): L18 closed, the shadow's collapsed bone, g73:3500 traced

**L18 closed** (STATUS_FIELD.md 3l). New original captures (decomp
`build/gspics/orig/`, kept): `g60_hub` (START pressed from the g59 card start
at row 311: rows 314 / 324 / 347 with RAM and GS dumps), `g60_hub_bg3860`
(constructed: the port's background record written at row 326),
`g60_hub_trans` (24 loop tops around the hub's open, ITEM, EQUIPMENT and the
close), `g40_hub_costume2b` (AREA14, D_00810C60 = 2) and `g60_hub_latched`
(the infected latch written at row 165). Results: the MAIN hub 5 pixels off,
a costume's hub 4, the glow frame 6, each one level and each 0 off the
original's own GS stream replayed through the CPU GS model; the transitions
black for black and picture for picture at every captured loop top (present
hashes: EM_PRESENT_PX's field hash is FNV-1a 64 over the field's 8-byte words,
so every frame can be checked, not only the dumped ones). The glow
(001CD520) is the list's last primitive in both, with the original's rand
word seeded (its colour comes from rand()), so the hub's GPU fallback for a
walk that drew a glow is removed. New aids: guided_chain's `--gs-dump c<n>`
(engine counters, for the status frames whose rows the chain does not map),
a `--set EM_START_AT_FIELD=` that is kept, and the chain `g40` (`--steer
g40`). The hub frames are aligned by the menu player's yaw (pool record
+0xC4), not by counters: the g40 chain's offset differs before and after a
load.

A finding: the player's texture packet (00200890) is chosen at area loads by
D_00810707 / D_00810C60. Writing either in the middle of an area makes the
port fail-stop ("a texture that reads GS memory no upload wrote", TEX0
0x20038C559D421C20, TBP 0x1C20 / CBP 0x1C62), where the original samples
leftovers of its own history. 00214570 (item 0x19) can change D_00810C60
from 1 to 2 inside an area: a rare path no recording reached; it would hit
the same fail-stop. Not investigated: g60's rand word differs at row 490
inside the status page.

**L10: g73:2700's shadow edge was the port's, fixed.** EM_GS_STREAM_ALL=1
(new) writes the port's GS register stream of any displayed world frame
(the frames with their own CLUT loads, which EM_GS_STREAM_DIR passed over,
as version 2), and a written frame's tail goes beside it (`k<seq>.gstail`;
STARTUP.md). The stream's seq counts the GS frame's kicks: the frame is
found by its memory after (f2702 = seq 3067). Its head and ops through the
CPU model from its memory before give its memory after exactly. Prim by prim
against the fork's dump (field 0 after the original's clear sprite: 14,986
each), the silhouette pass into the 128 x 128 target (FRAME 0x2012C, 395
primitives) differed: in the original nine vertices of one bone all fall on
one point. 001C7420 (decomp `src/func_001C7420.c`) gives the actor's
collapsed bone (halfword +0x94) the zeroed scratch matrix with only the
node's translation row; the player's +0x94 is 7 at g73:2700 (decomp
`build/gspics/orig/g73_l10_ram2700/r2700/s1.ee`, a new RAM capture), and
the port's silhouette used the node's whole matrix. em_shadow_live's
w_silhouette now builds 001C7420's matrix for that bone (the player's and
every actor's call). The field is 0 pixels off the replay (was 24), and
the 25 left against the fork's own picture (max 4) are residue. The other
stream differences are not pictures: TEX0's CLD bits, ST at TBP 0x2256
(0..8 ulps lower in the port, Q equal; swapping the original's ST into the
stream changes no pixel) and the order of a triangle's first two vertices.

**L10: g73:3500's pixel traced.** The pixel (199,204) is a texel of a tall
glyph cell: 001CC8A0 mode 1 writes rows 0..19 of its 32 x 32 PSMT4 upload
(six bytes of each row pair), and the rest of the IMAGE data is whatever the
slot-1 buffer held at that place (the original's: packet bytes of earlier
frames, GIF tags among them; the port's: mostly zero). The text sprite
samples row 20 at the line's last row: upload 7's byte 323 (texels 6 and 7
of row 20) is 0x9D in the original, 0 in the port. With the port's 43 glyph
uploads in the original's stream, the replay gives the port's field
exactly. The port reproduces it only with a byte-identical slot-1 buffer
history (every slot-1 builder byte-exact over the frames before): kept as
an explicit item of L10, an original quirk.

**L10: the GS-model residue, classified** (decomp-side replays; the last
primitive that set each pixel's colour): g42:1500 35 pixels, all
perspective-textured strips (PRIM 0x03C, GS_EXACT.md 8.2); g73:2700 25 (22
STQ strips, 3 UV sprites of the full-screen passes, 8.7 / 8.8); the MAIN
hub 5 and the costume hub 3 (Gouraud line strips PRIM 0x04A, 8.5) and one
Gouraud strip pixel (0x14C, 8.3). The CPU GS model is what the Original
profile displays (GS_EXACT.md section 9), so these are picture differences a
player sees, one level each but the STQ texel. None of the open rules of
GS_EXACT.md section 8 was settled this round: the in-game pixels are too few
to separate the hypotheses those designed captures did not (8.2 has no
structure by lane, block or row; 8.5's values sit within 0.002 of an
integer); they stay the explicit rows of L10 and GS_EXACT.md 8.

**L10: AREA16's water compared.** Chain g16 to g61 (`--set
EM_START_AT_FIELD=0`, the capture's field parity; with the other parity
half the field differs) against decomp `build/gspics/orig/g61_water` (rows
40 / 200 / 400 with GS dumps): port rows 42 / 202 / 402 each draw the grid's
1,922 triangles (31 strips of 62, PRIM 0x01C on the render target at TBP
0x2580) and are 0 pixels off the original's stream through the CPU GS
model; 5, 22 and 27 pixels (at most 5 levels) off the fork's picture,
residue.

**Left:** L10's never-compared items (AREA15 sub 1's class-6 draw and
snow, the tendrils 001546C0, AREA08's boxes, the held face a04c_00), the GS model's section-8 rules, and the
glyph cell's leftover row (needs the slot-1 history). No Python exporter
changed this round.

## 45. Lane FIN-CAPS round 5 (2026-12-07): K13, six more rooms played

**How.** As section 42, with one new route step: `('doorat', x, z, dist, n)` is the door step on the live
door record (behaviour +0x10 001BC350 or 001BB860) nearest the world graph's position, so a job needs no pool
index (decomp `route_census.py graph`, local `build/s87/census/world_graph.json`). Each job: a start card in
the door's area, walk, face, Use, 400 ticks behind the door, back through it; no memory written. Captures:
decomp `build/fork_refs/fincaps/<job>/` (kept). Compared with `tools/find_compare.py <job>` (health, the
player's +0 / +4 / +5, position, rand(), pad, area bytes, the camera block and the eye).

| Job (card) | Ticks | Result |
|---|---:|---|
| fc_k13j_a03b05_door26 (a03b_05) | 1499 | AREA03 sub 1 hinged id 2 (pool [42]): entry 2 -> **3** (+296) -> 2 (+717) on both sides; **all equal** |
| fc_k13k_a15_door13 (a15_00) | 1499 | AREA15 slider id 1 (pool [19]): entry 1 -> **2** (+270) -> 1 (+700) on both sides; all equal but the camera word D_00810234 (block +0x54): 288.99997 on the original, 289.0 in the port, from control to +120 (the door's camera re-seat ends it). One ulp, the same class as fc_k13i's D_00810240; not traced this round |
| fc_k13m_a08_door1 (a08_00) | 1499 | AREA08 sub 0 hinged id 5 (pool [18]): entry 0 -> **1** (+441) -> **2** (+906); **all equal** |
| fc_k13n_a08_door0 (a08_00) | 1499 | AREA08 sub 0 hinged id 4 (pool [17]): entry 0 -> 3 (+453) -> **4** (+969); **all equal** |
| fc_k13o_area02_door6 (area02) | 1499 | AREA02 sub 1 hinged id 2 (pool [9]): entry 1 -> **3** (+305, the walk-out +4 / +5 5 / 1); the way back was not pressed in the run (entry 2 not reached); **all equal** |
| fc_k13l_a1901_door32 (a19_01) | 1499 | AREA19 sub 0 door id 5 (pool [69]): the walk to its front did not arrive (the player knocked back, +4 2); no room move; all equal |
| fc_k13p_a0105_door17 (a01_05) | 1499 | AREA01 sub 0 slider id 4 (pool [40]): the walk stopped short; no room move; all equal |

**No class closure.** A room move's generic path (the door, 001BC150, 001AD010's B8 = 2, the frame machine's
state 4, 001B07C0(1), 001B0460, 001F6EB0) is now equal in seven areas. Closing the rest as a class would need
the per-entry code to be the same too, and it is not: the entry byte D_00810702 is read by overlay functions
of AREA00, 03, 04, 06, 08, 13, 14, 15, 19 and 21 (decomp `grep -l D_00810702 src/overlays`) and by boot
functions besides the path (0016D130, 0016DE40, 0018B9C0, the 0019xxxx group, 001A9000, 001BC960, 001BDFC0,
001E3D90, 001E7CB0, 001F6BB0, 001FC280, 0022DCD0). A sound rule: a destination is covered when its area's
overlay has no D_00810702 reader and each boot reader above is shown to treat that entry like a played one.
That review is the next step for AREA01, 02, 07, 11, 16, 18 and 22.

**Left (65).** AREA00 sub 0 entries 1-4, 6, 7, 11, 12, sub 1 entry 0, sub 2 entry 11; AREA01 sub 0 entries
3, 5, 8, 9, sub 1 entries 0, 5, 8, 9; AREA02 sub 0 entries 0, 4, sub 1 entry 2, sub 2 entry 0; AREA03 sub 1
entries 4, 5; AREA04 sub 0 entries 7, 11, 12, sub 1 entries 3, 4, 5, 11, 12; AREA06 sub 1 entries 1, 2;
AREA07 sub 0 entries 7-10, 12, sub 3 entry 1; AREA08 sub 0 entries 6, 7, sub 3 entry 1; AREA11 entries 1, 2;
AREA13 entry 10; AREA16 sub 0 entries 2, 3, sub 1 entries 1, 2, 4; AREA19 sub 0 entries 1, 3, 4, 5, 7, 12,
sub 1 entries 2, 3, 6; AREA21 entries 1, 2, 4; AREA22 entries 3, 4. Next, by kind:
- **Ungated generic doors, a walk from a card:** AREA01's slider id 4 (pool [40]) needs waypoints from a01_05;
  AREA19 sub 0 door id 5 needs the room's creature handled first (a19_01); AREA07 sub 0 sliders id 2, 3, 4
  (entries 7-10, 12) and AREA06 sub 1 id 1 (g60, 232 units) are walks from a07_00 / g60; AREA11 id 0 (g49,
  85 units below the card's floor), AREA13 id 4 (a13_02, 465 units), AREA16 sub 1 ids 4, 5 (g63).
- **Lock-gated** (AREA00 bits 2 / 4 of D_00810841, AREA03 D_00810844 bit 3, AREA04 D_00810845 bits 3 / 6,
  AREA16 D_00810851 bit 1, AREA19 D_00810854 bits 0 / 3, AREA22 D_00810857 bit 3 from the reader [9] with
  item 0x23 / 0x24): a card past the lock, or a constructed lock write; the port side needs FINB_POKES to
  learn a byte field (tools/finb_poke.patch).
- **Area changes into the list** (AREA00 sub 1 entry 0, AREA01 entries 0, 3, 5, AREA02 entries 0, 4, AREA04
  sub 0 entry 7 and sub 1 entry 5 from AREA20's door [2]): a card in the source area and the door step.
- **Overlay doors** (0x825170, 0x823580, 0x823870, 0x826E60 / 0x826BB0: "see text" gates): read each
  trigger first.
- AREA19 sub 0 entry 12 and sub 1 entry 6 have no door in the world graph: find their writer.

**Not reached this round:** L15's pixel proof, K3, K7, K20, K17, K23 and K24's status variant (section 42's
next steps stand). No port code changed this round, so the whole guided chain was not run again; section 42's
1463 of 1463 stands for this branch's port code.

## 46. Lane FIN-CAPS round 6 (2026-12-07): the one-ulp camera words were a port defect (the load's idle row), the entry-byte review

**The two camera words (fixed).** Section 45's D_00810234 (block +0x54, AREA15) and section 42's D_00810240 (+0x60,
AREA07) are both made from 0019A910 probes that start at the player's +0xB0 / +0xB4: 0018B9C0's one-shot seat calls
0018CE60(cam, player +0xB0, 5) on the control tick (+0x54 = the ceiling hit - 1), and 0018D330 probes from +0xB4 + 4
(+0x60). +0xB0 is the hip (0015BCF0's tail stores bone 1's world position). A scouting run of fc_k13k on the original
with the scratchpad block 0x700039C0 read every row (CREATURES_XSPANS, below) showed 0018CE60's input was the hip
(943.76, 250.79, 913.49); the port's was (943.48, 250.90, 913.10), and the port's hip reached the original's control
value only 13 frames later and then ran 13 frames behind it. The ceiling hit itself was computed alike from each
input (the EE float model in em_coll_probe / the camera solver is not at fault). Cause: the original's +0x20C at control
is 0x0A and 00161020's idle request of clip 0x0A returns at once (001749A0 with flags 0 and an equal +0x20C); the
port's was 0, so the request started a 12-frame blend from clip 0's default pose. 0015C420 sets +0x20C =
D_00248A00[+0x235] (the table reads 0, 0x0A, 0x4B, 0x55, 0x14 in the original's memory), and +0x235 is the row
001B07C0 stores from D_00810706 & 1 (bit 0: low health; the card's health is 27). The port's 001B07C0 translation
handed +0x235 to the port's mirror (g.pd_low) but never to the record, and the port's 0015C420 default hard-coded
clip 0. **Fixed:** `spawn_commit` stores +0x235 into the record (em_scene_bindings.c), and
`player_pose_rebuild_default` takes D_00248A00[+0x235] (em_player_pose_host.c). After the fix the port's hip equals the
original's bit for bit on the first 99 ticks of fc_k13k, and fc_k13k and fc_k13i are equal on all 1499 ticks,
including the whole camera block. Player-facing: a game loaded (or an area entered) at low health now starts the hurt
idle at its first frame, as the original does, instead of blending into it and running 13 frames late.

**The whole guided chain** with the fix (`watch_takes.py --check --root`, g01..g80, the recorded drive timing): 676,358 ticks compared, all on the recording, **1463 of 1463 segments exact**, no fault; test-newgame-control PASS (9.599849).

**Every kept capture again.** The stock build replays 25 of the 48 kept FIN-CAPS captures (the rest need constructed
cards or writes). All equal except as already recorded: fc_k16_g47_idle (rand() after the death, section 36),
fc_l15_g47_haze / fc_k16_g47_heal (their writes need the poke build), and the placed jobs fc_k13b / d / e / h. The
poke build (tools/finb_poke.patch in a second worktree, removed after) gave fc_k13b, fc_k13e and fc_k13h the same
counts with and without the fix (the write-order residuals of sections 40 and 42), and fc_k16_g47_heal its heal
windows' health only.

**The entry-byte reader review (section 45's rule) for AREA01, 02, 07, 11, 16, 18 and 22.**
- Overlays: none of the seven areas' overlays reads D_00810702 (by name, by 0x00810702, or as D_00810700[2]; their
  uses of D_00810700 index the lamp bits D_00810841, the area tables D_0024D7C0 / D_0024D820 or test the area and
  sub only). Every overlay function is C (no INCLUDE_ASM), so the search covers them all.
- Boot readers outside the room-move path, by what gates them:
  - another area: 0016D130 and 001921D0 / 001A9000 / 001E3D90 (AREA00), 0016DE40 (AREA00, 03, 08 sub 3, 19 sub 0:
    position zones that write the entry), 00193EB0, 00195130 (AREA13), 001D5370 and 0022DCD0 (AREA13 sub 0, AREA19
    sub 0), 001E7CB0 and 001F6BB0 (AREA19);
  - AREA18 entry 0 only: 0018B9C0 (the camera's +6 = 0 instead of 8; entry 0 is played);
  - AREA16 entry 0 only: 001912B0 / 00191210 (camera clamps; entry 0 is played);
  - **AREA16 sub 1 entries 2, 4 and 6: 00191D40** (a camera height clamp above 100 units): entry-keyed;
  - per-entry data through one code path: 001FC280 (the room's sound from the entry's spawn record +0x20) and
    00197390 (camera mode 15's row D_0024A6C8[entry]; the port binds it for AREA13 only, a fault elsewhere);
  - the doors' first state (001BDFC0 hinged, 001BC960 slider): outside AREA04, an arrival at entry 1 with the door's
    +3 == 1 opens it in state 4; AREA07 / AREA08 entry 0 (hinged) and AREA13 entry 0 / AREA04 entry 7 (slider) are
    the other keyed cases. The entry-1 branch is the same code in every area and was played (round 4: AREA07 sub 0
    entry 1, AREA18 entry 1).
- **Result:** by section 45's rule these destinations are covered by the review (code, not a capture): AREA01 sub 0
  entries 3, 5, 8, 9 and sub 1 entries 0, 5, 8, 9; AREA02 sub 0 entries 0, 4, sub 1 entry 2, sub 2 entry 0; AREA07
  sub 0 entries 7-10, 12 and sub 3 entry 1; AREA11 entries 1, 2; AREA16 sub 0 entries 2, 3 and sub 1 entry 1; AREA22
  entries 3, 4 (25). What the rule cannot see: a defect in one entry's data (its spawn record, its lights for
  001F6EB0, its sound word), which round 4's light fix showed can exist; a capture of each would still be stronger.
  **Not covered: AREA16 sub 1 entries 2 and 4** (00191D40), which need their own capture (a walk from g63).

**K13 walks.** AREA01 sub 0's slider id 4 (world graph AREA01 door 4, (128.6, 0, -610), room move e9 / e8): two
scouting plays from a01_05 with a waypoint first ((89, -610) and (128, -574)) both stopped at z about -569 / -574,
x 81.6 and 127.4, as fc_k13p did at (89.3, -574.0): a wall runs along z about -575 between the card's floor and the
door. Next: the spawn records of AREA01 sub 0 entries 8 / 9 (which side of the door each is) and a way round from the
collision file, or a card on the far side.

**Tool.** `creatures_capture.py`: `CREATURES_XSPANS=name:hexaddr:hexlen,...` adds memory spans to every row of the
fa table from the title on (scouting: what a load-time call left in the scratchpad, the player record's words).

**Not reached this round:** the other K13 walks (AREA07 sliders 2 / 3 / 4, AREA19 sub 0 id 5's creature, AREA06 id 1,
AREA11 id 0, AREA13 id 4, AREA16 sub 1 ids 4 / 5), the lock-gated doors, the area changes into the list, the overlay
doors' triggers, AREA19 sub 0 entry 12 / sub 1 entry 6's writer, L15's pixel proof, K3, K7, K20, K17, K23 and K24's
status variant (section 45's next steps stand for each).

## 47. Lane SOUND-7 (2026-12-07): the rest of L09

Order: L09 5.2-5.4, the AREA16 / AREA21 / credits windows, the envelope gaps (a voice past its loop end,
slow and exponential releases); AREA17's 0x411 stays as decided (lane SOUND-6: the port keeps the common
outcome of a same-exchange key-off, `LAUNCHER_OPTIONS.md`).

- **5.4, the bank handle (fixed).** The original's boot leaves +0x22 / +0x24 / +0x26 of every voice record 0
  (owner +0x06 0xFFFF); only 00118EC0's reap writes 0xFFFF there. `em_sfx_driver_init` wrote 0xFFFF, so the
  stream voices (state 1) did not hold handle 0 and a bank free of handle 0 would not have been refused.
  `compare_sound_ticks.py` now compares the stream voices' bank handle (SOUND_SECOND_HALF.md 5.4).
- **5.2, the music refill read phase (classed: hardware timing).** The fork times every NAX read of the
  driver's scan: 8 to 13 samples after its wake (the thread first runs its ring), about where it keyed the
  stream (9.3); the port keys and scans at the wake. Only a NAX half crossing within an ADPCM block of the
  wake can then be seen a tick apart: three of g42's 22 crossings, one every ~197 counters, and g42's two
  lane differences are 197 counters apart and follow such a crossing by the refill chain's 20 ticks
  (SOUND_SECOND_HALF.md 5.2).
- **Envelope gaps.** A new fork window (g42 rows 200..600, ENVX reads only: core 0 carries the music and
  core 1 two loops keyed before the window) holds five rate-14 releases and six SFX voices playing past
  their loop ends: all 55,794 ENVX reads equal the model, and they settle the key-off rule (a key-off empties
  the rate counter; `EM_SFX_MUTATE_KOFF_CARRY` puts 87 reads off). A loop pass's samples are exact by
  construction (the exporter refuses a loop body whose third pass differs from its second); exponential
  releases occur nowhere (no registry entry sets the mode bit; the stream releases linearly). `make
  test-spu2-sfx-voices` now asks each mutation to fail on some window (SPU2_OUTPUT.md "Slow releases and
  loop passes").
- **5.3, D_00281F30 slot 1 (fixed).** The slot's last writes are two AREA19 drum landings at g12 counters 165656 and
  165665 (one-row captures of g04..g12, then a bisection). A fork watch table on 001FC580 against the port's
  001FBF50 inputs at the same calls: listener, camera and D_0081027C equal to the bit, the drums' +0xB0 not (372.34
  and 370.72 high in the port, 370.0 in the original: the landed height). 00156620 stores the landing before its
  cue; the port's drum ticks on a copy of the record that the box host stores after the tick, and the host's
  001FBF50 read the record. `h_sound_call` (`em_area11_boxes.c`) now passes the owner's working position; the
  g12 window from the title then has D_00281F30 equal on all 601 ticks (it differed on all 601).
- **The windows (AREA16, AREA21, the ending, the credits).** One run of the whole guided chain from the title
  (`--iop-align`, 669,691 ticks, all on the recording) dumped every window, so none starts from a card any more
  (SOUND_SECOND_HALF.md section 3, "The whole guided run"). The credits (g80 21000..21600): every key equal. The
  ending scene (g80 100..700) and AREA21's Gatling phase (g77): only the refill read phase (5.2, 4 and 12 ticks).
  AREA20's arrival (g73): only the allocator cursor. AREA16's arrival (g60): the cursor and one voice end a tick
  apart (525369). AREA17 (g46): its 180 ticks of D_00281B70 / C30 are the decided same-exchange case (0x411 on
  track 1 after the key-off the original took at 438395; the port keeps the common outcome). AREA21's arrival
  (g75): the cursor and D_00275B2C (below).
- **The cursor and the serial gap are the same-exchange case.** A capture of the whole of AREA01's take g03 (decomp
  `build/sndpics/orig/g03_area01/r0_22512`) holds 98 voices keyed on and off in one exchange; the original took
  the key-off for 8 (about the 1 in 7.4 lane SOUND-6 predicted) and each of the run's 9 missing key-ons in g03
  follows one of them (the flame's loop re-keyed after its released voice). The voices then sit in other places,
  which is all the windows' cursor differences are. The decision stands (`LAUNCHER_OPTIONS.md` now counts it).
- **Found: the port's movie end does not run 001F9BF0** (SOUND_SECOND_HALF.md 5 item 10). The original's movie
  player ends with it: it frees the stream and lane voices, sets both cores' volume words and runs 001F9820 again
  (D_00282154..56 and D_00275B2C cleared, four stream voices taken afresh). After the AREA21 movie the port keeps
  D_00275B2C at 57 (the original 0) until the next lane-0 cue, 359 ticks; the lanes and cues are equal and the
  movie end's own exchange lies outside the compared windows (g75 rows 1767..1884 are now captured for it). Open:
  translate 001F9BF0 and run it where 00203350 does.

## 48. Lane FIN-SWEEP round 6 (2026-12-07): the player's packet after a page, g60's rand word, AREA15 sub 1's snow

**The latent fail-stop of section 44: not reachable by a player; a real bug next to it, fixed.**
00200890 picks the player's texture packet from module 3's slots by D_00810707 / D_00810C60:
slot 8 (mode 0, costume 0) writes GS blocks 0x1B80..0x1BFF, slots 9..0xC write 0x1B80..0x1C7F, and
no page module and not the library slot 0x35 (0x1D00..0x247F) touches them (the disc replay of
tools/export_disc_textures_gs.py over each). The costume and infected models read 0x1C20 and up.
- *Reachability.* 00214570 changes D_00810C60 only from 1 to 2, and an area with costume 1 loaded
  slot 0xB, which covers every block costume 2 reads (AREA14's item 0x19, k01_03, is the only
  natural path). The infected byte (record +0x234 = D_008104E4) and D_00810707 change together
  (0021C270, 0015C750, 0021E830); between the latch and its rebind (0021C190) D_008106F1 holds
  D_008106B3 at 1 (0015BA50), so 001AE7E0 refuses START, and a page a pickup opens reaches the hub
  only through 00200970(1), which sends the live packet. Only a poke of one of those bytes reaches
  the fail-stop; it stays (the original reads leftovers of its own GS history there).
- *The bug.* 0020CDC0 leaves every page through 00200970(1) = 00200830(D_0028A564) + 00200890().
  The port's restore was the status pages' exported step, made for mode 0 / costume 0: slot 0x35
  and slot 8. A page closed in a costume (AREA14, AREA17) or while infected wrote costume 0's
  texels over the player's first 128 blocks, and nothing sent the right packet again until the
  next area load or rebind. The host's PLAYER_TEXTURE event now sends 00200890 over the live
  views after the step (em_area11_interaction_host.c), so the GS model holds the original's
  blocks. Proof: a constructed run from card g40 (AREA14, D_00810C60 = 2; START, ITEM, back to
  the hub, close: `guided_chain.py g40 --until g40 --set EM_START_AT_PAD=<file>` with pad lines START 0x8 at
  frame 100, the stick left at 150, cross 0x4000 at 160, triangle 0x1000 at 280): before, blocks 0x1B80..0x1BFF held slot 8 and the world
  field 470 frames later differed in 1,123 player pixels (max 64); after, all 256 blocks are
  slot 0xA, as the original's memory at g40 row 2700 after its own page closes (new capture
  decomp `build/gspics/orig/g40_costume_close`, rows 2700 / 3400 with GS dumps, kept). The
  item-0x19 close itself was already right (0020E0C0's 0015C7B0 sends the packet again).
  The hub after the 1 -> 2 change (backing out of the page) now samples slot 0xA as the
  original's does; not pixel-compared (no take backs out there).

**g60's rand word at row 490: the comparison aid's, fixed.** Chain g16's card source is g58's
end.p2s, whose guided_play folder has no RAM image, so guided_chain never set
EM_START_AT_STATUS_BG and the status background D_002655A0 started from the ELF's .data (layer 0 at
140.5 where the original's g60_hub row 314 holds 84.0, the g58 end RAM's value). Its pulse timers
draw rand(): the EQUIPMENT page's frame 489 drew once more. guided_chain now takes the source
take's end RAM from the route tree (snapshot.json derived_from names the same end.p2s); g16
through g60: 1474 of 1474 rows on the row, no rand() difference. A lead, not checked: round 3's
"only the background counter differs (module loads at host speed)" at g66 (chain g16) may be
the same defect; the constructed captures g60_hub_bg3860 / g66_hub_bg35228 stay valid.

**L10, AREA15 sub 1's snow: compared already.** g13 rows 2600 and 3600 (DRAW_LIST_AUDIT.md section
4, the continuous chain from the title) are in sub 1 (the capture's area bytes 15 / 1 / 0; the
table said sub 0) with the snow drawn: 13 and 11 pixels, max 4 and 2, the GS model's residue
(not split by a replay: those captures have no GS dump). Its
class-6 draw [3] was not identified in those frames.

**Not done this round (next steps):** the class-6 draw [3] of AREA15 sub 1 (find a g13 / g23 row
with [3] on screen, capture with --gs-dump, compare and split), the tendrils 001546C0 (a g52 /
g53 row in AREA03 sub 1, chain g11), AREA08's boxes (g16_area08 has no chain card: a card or a
continuous chain is needed), the held face (a04c_00: decomp build/gspics/orig/h_a04c_idle has rows
2180 / 2250 without a run.json); the GS-model rules of GS_EXACT.md 8.2 / 8.3 / 8.5 / 8.7 / 8.8
(unchanged since round 5) and the g73:3500 glyph cell (needs the slot-1 history).

**Gates** (each commit): `make -j8 INC=1` zero warnings; check_no_disassembly clean;
test-newgame-control, test-status-gs-page, test-ui-packet-reference, test-status-hub-ui-reference,
test-status-runtime, test-status-pages-reference, test-status-field-reference, test-start-at PASS.
No Python exporter changed.

## 49. Lane GS-MODEL (2026-12-07): the perspective STQ row stepping, the in-game residue re-measured

**Rule settled: STQ in triangles is stepped along each row in binary32 (GS_EXACT.md 4.5, 8.2).** The
"noise" of 8.2 was arithmetic: at the row's first drawn pixel S, T and Q take the plane value rounded
to binary32; the pixels go in blocks of 4 aligned to window x, the start block's lanes the start plus
(lane - start lane) x f32(dV/dx), and each next block adds f32(4 dV/dx) in binary32. With Q equal at
the three vertices (measured with Q = 1, p5_s) the blocks are 8 wide. Found by reading the p5 address
texture as S itself (Q = 1): the reference's S drifts linearly from the row start, and each test's
drift slope contains the 8-wide sum's prediction (all six s_gen tests) and excludes the 4-wide one; with
Q varying the 4-wide sum fits (sq_gen 1,506 -> 70). Conformance (906 tests): 703 -> 733 bit-exact,
colour values off 1,874 -> 272 (p5 1,734 -> 184, p7 83 -> 28, GSCAP texture 10 -> 12, p8_class 0 -> 3;
18 tests worse by 1..35, 77 better), Z unchanged; strict mode refuses nothing new. The 4-lane / 8-lane
shape is a binary32 SIMD loop's: very likely PCSX2's software renderer's arithmetic, not the GS's (the
GS manuals do not document its internal precision); the Original profile follows the fork as for 3.7.
**Covered by an existing decision:** this is a reference artefact of the same kind as the span rule
(3.7). The user's decision of 2026-10-09 makes the fork the pixel reference (GS_EXACT "The fork is the
pixel reference"), so the model follows the fork here too; no new question (coordinator, 2026-12-07).

**In-game residue, re-measured** (the original's GS stream of field 0 of each kept dump, through the
model from the dump's starting memory, against the fork's buffer at the third stop, where that frame is
finished and displayed; every kept dump in decomp build/gspics):

| Capture | Before | After | What is left |
|---|---|---|---|
| g42_l10 row 1500 / g42_l10b row 1498 | 28 / 28 (max 2 / 1) | 14 / 14 (max 1) | x 351 and 397 at rows 27 + 32k: the UV sprite passes (PRIM 0x156) over the copy buffer (TBP 0x2580), 8.8 |
| g61_water rows 40 / 200 / 400 | 7 / 0 / 70 (max 1 / 0 / 5) | unchanged | the same passes: x 264..267, rows 5..8 + 32k at row 400 |
| g40_costume_close rows 2700 / 3400 | 119 / 161 (max 1) | 105 / 133 | under STQ fans (PRIM 0x5D) and blended sprites; not split further |
| g02_map row 4000 | 434 (max 1) | unchanged | not in the field (another buffer); not traced |
| gsdump g73 rows 2700 / 3500, the hubs (g60_hub, g40_hub_costume2b, g60_hub_latched, g66), g61 row 200 and the other dumps | 0 | 0 | |

Two corrections to sections 41-48: the hubs' 4-6 pixels (8.5 Gouraud line strips, 8.3) and g42's
55-off texel were measured against the buffer at loop top R + 2 (compare_gs_frame's stop 2), which in
these dumps is still being drawn or holds the previous frame (stop 2 against stop 3 of the same buffer:
60,004 to 105,469 pixels apart); against the finished buffer the original's own stream through the model
gives the hubs exactly (0 pixels) and g42 28 with max 2, so 8.3 and 8.5 have no in-game pixel in the kept
dumps. g73 2700 was measured on the gsdump capture (0 pixels); the 25 of section 44 were orig/g73's,
which has no dump.

**Not settled, with the next step:**
- 8.2's rest (229 values in the STQ tests): the row start is 1-6 ulps off the plane rounded once, in no
  pattern a binary32 plane from vertex 0 or an edge walk fits; s_gen_2's rows past S = 0.5 drift
  differently. Next capture: STQ triangles with Q constant other than 1 (the 8-wide condition) and S
  planes whose row starts land within an ulp of a 1/16 boundary at varied offsets, read through p5's
  address texture.
- 8.8, the UV sprite passes (g42 14, g61 77): the off pixels repeat every 32 rows at fixed columns, so
  the copy (field to the 256 x 256 buffer at 0x258000) or the blend's column / row coordinate at those
  positions. Next: replay the dump up to the copy sprite and compare the copy buffer with a fork stop
  taken right after the copy (a capture stop inside the frame), then the blend alone.
- 8.1 (Z), 8.3, 8.4, 8.5, 8.7: no in-game pixel in the kept dumps; unchanged.
- The GPU GS model (EM_GS_GPU) sent STQ triangles to the CPU model (em_gs_gpu_pack.c) until its
  kernel stepped rows the same way: exact, slower on that optional path. Since 2026-12-10 (PERFORMANCE.md
  P30) the packer steps the rows with the model's own code and the kernel takes them again.

**Method, reusable:** a numpy harness over the conformance captures' batch.json (the A+D writes) and the
decoded address readings, scoring a hypothesis family per test in seconds, then the same rule in the C
model behind a temporary switch for the 906 tests and the in-game dumps. Scratch only; removed.

**Gates:** `make` zero warnings; check_no_disassembly clean; test-newgame-control,
test-gs-raster-reference (quick and EM_TEST_FULL=1), test-gs-world, test-gs-swizzle, test-gs-display,
test-gs-fog-conformance, test-gs-texture-reference, test-gs-memory-reference, test-gs-blocks-reference,
test-dof-pass-reference, test-status-field-reference, test-status-gs-page, test-ui-packet-reference,
test-status-hub-ui-reference, test-shadow-original-reference PASS; test-gs-gpu builds (no streams here:
skipped). No emulator run, no capture made, no Python exporter changed.

## 50. Lane FIN-SWEEP round 7 (2026-12-07): L10's never-compared items, the status background's constructed writes retired

**The method** (the replay split): the fork's GS dump from loop top R + 1 (`capture_gs_original.py --gs-dump`,
`r<R>/s1.gs.zst`) replayed through the port's CPU GS model over `s1.vram` (tools/test_status_field_reference's
`replay`) draws the field that is whole at loop top R + 3, in the buffer the stream's FRAME names: the port's
dump of script frame **R + 2** (not R + 1: in these captures the next frame's buffer is the other one). When the
port's field equals that replay, every pixel left against the fork's picture is GS-model residue (GS_EXACT.md
section 8, lane GS-MODEL's). Measured before main's STQ row stepping (section 49) on both sides.

**The tendrils 001546C0: compared, the port's list is the original's.** A method scout (a scratch print of every
001CB140 method unit with its position; never committed) over chain g11 and the title chain found the kind-10
units (001CB1F0) on screen in AREA04 sub 1 (g52 rows 30..104, 24 units), AREA02 sub 2 (g51 rows 5021..5055,
8 units), AREA19 sub 1 (g14 rows 1336..6613) and AREA03 sub 0 (g15 rows 3215..3271); none in g53's AREA03 rooms.
New original captures (decomp `build/gspics/orig/g52_area04_area03` rows 60 / 90 and `g51_area02_area04` row
5040, with GS dumps and RAM, kept): chain g11 (`guided_chain.py g11 --until g52 --gs-dump ...`) gives 20 / 12 / 14
pixels off the fork's pictures (max 2 / 1 / 1), and the port's fields f12593 / f12623 / f11460 are **0 pixels**
off the replays of the original's own streams (21,055 / 18,467 / 8,437 primitives): residue only.
AREA03 sub 0 (decomp `build/gspics/orig/g15_tendrils` row 3240, GS dump; the port from the title chain,
`watch_takes.py --check --gs-dump`): 27 pixels off the fork's picture (max 1); the port's field is 1 pixel (one
level, at (255, 212)) off the replay, under the depth-of-field pass's sprites (see the held face below), not
traced.

**AREA15 sub 1's class-6 draw [3] (001CB2B0, 0x826850 with +0xD = 0xD at (937.9, 356.0, 971.5)).** The scout
found it drawn in g13 rows 5123..7734 and 7804..7865 (the B Wing scenes; the scout stopped before g23).
New capture decomp `build/gspics/orig/g13_class6` (rows 5200 / 6000 / 6800 / 7500 / 7820, GS dumps): the object
is the sphere-mapped icicles over the doorway; rows 6000 and 7500 draw 437 and 391 of its 711 PRIM 0x05C
triangles (TEX0 the 256 x 256 copy at TBP 0x2580) on screen, row 7820 136.
The port from the title chain (the same run): rows 5200 / 6000 / 6800 / 7500 / 7820 are 0 / 20 / 28 / 13 / 0
pixels off the fork's pictures (max 0 / 2 / 10 / 1 / 0), and at 6000, 6800, 7500 and 7820 the port's field is
**0 pixels** off the replay of the original's stream (21,769 / 17,312 / 27,169 / 8,780 primitives): the class-6
unit (the frame's copy, the highlight strip and the model) draws what the original draws; the rest is residue.

**AREA08's boxes.** g16_area08 has no chain card; the continuous chain from the title (`watch_takes.py --check
--gs-dump`) is the card. The scout's only AREA08 frames with kind-10 units are g16 rows 6141..6157 (sub 3, 5
units). Capture decomp `build/gspics/orig/g16_boxes` (rows 6145 / 6150, GS dumps).
The port from the title chain: row 6145 is 16 pixels off (max 2) and its field **0 pixels** off the replay
(5,875 primitives); row 6150 is 33 pixels off (max 24, not traced: that row's GS dump did not survive the
capture, so it has no replay).

**The held face (a04c_00): compared; the port's list differs (open).** `h_a04c_idle` had no GS dump, so a new
job `h_a04c_gs` (tools/find_capture.py: the same LOAD GAME and idle pad, `gs_dump` keeps the fork's dump at rows
2180 / 2250; decomp `build/fork_refs/find/h_a04c_gs` and `build/gspics/orig/h_a04c_gs`, kept). Port side:
`find_compare.py h_a04c_gs --gs --capture-rands 1 --field 0` (new `--field`: the capture's parity; with the
other parity 15 to 20 % of the pixels are equal, with 0 81 to 85 %; new `--env EM_X=V` for comparison-only
variables). The course is the capture's (the fountains and the player's state equal; health one tick earlier
in 9 samples, section 15). Fields: 2180 / 2250 are 21,717 / 18,152 pixels off (max 51 / 131), all in one
patch: the yellow haze around the player and a band at the top left. Split at 2250: the replay of the
original's stream is 19 pixels off the fork's field (max 1), the port's field 18,194 off the replay, so **the
difference is the port's list**, not the GS model. Every differing pixel lies under the frame's full-screen
pass, PRIM 0x156 sprites sampling the 256 x 256 copy (TBP 0x2580, ALPHA 0x44, TEST 0x51001): the slot-0xFFF
depth-of-field pass (001DDE10, CHAIN_PAGE.md section 6.2), and the port's EM_GS_STREAM files of these frames do
not contain that pass (their memory after differs from the dumped field by 15,000 to 19,000 pixels: the passes
are drawn after the stream's end). Next step: dump the frame with the passes (or replay the original's stream
up to the 0x156 sprites) and compare the destination alpha and the copy before the pass: either the pass's
input (alpha written by the haze's draws) or the pass's own sprites differ. The face itself (row 0x1B) is a few
pixels at this camera inside the same patch.

**The g66 lead (round 6): confirmed, two constructed writes retired.** Round 3's "only the background counter
differs (module loads at host speed)" at g66 and round 5's g60 hub write were the card-source defect section 48
fixed (the background D_002655A0 from the ELF's .data). Now, with no write: the port's D_002655A0 after c35228
equals the original's at loop top 2901 byte for byte, and after c3859 the original's at loop top 325; the port's
fields against the plain captures are 7 and 6 pixels off (`g66_heal_hub` r2900: c35228 / c35230) and 5 and 6
(`g60_hub` r324: c3859 / c3860), each one level. `g66_hub_bg35228` and `g60_hub_bg3860` are no longer needed as
evidence (kept: captures are never deleted). STATUS_FIELD.md 3j and 3l carry the corrections, and 3i the
HEALING one: its background write was the same defect; its "3 clock steps" (UI+0x20) were not re-measured: the
unlatched chain's UI+0x20 runs 32 / 34 / 35 / 36 after c35127 / c35129..c35131 against the latched capture's 33
at loop top 2801, so the pairing of port frames with that capture comes first (it needs the latched port run,
the private FINB_POKES build of section 35). No port code wrote either value (only the captures were
constructed), so nothing in src/ is removed.

**The g73:3500 glyph cell** stays explicit: no sound way to reproduce the slot-1 buffer history was found.

**Tools.** find_capture.py: job `h_a04c_gs`, a job's `gs_dump`. find_compare.py: `--field`, `--env`. No port
code changed; no Python exporter changed (no native asset step to mirror).

**Gates:** `make -j8 INC=1` zero warnings (main merged); check_no_disassembly clean; test-newgame-control PASS. No port code changed (tools and docs only), so no status or shadow test is touched.

## 51. Lane FIN-CAPS round 7 (2026-12-07): K13, nine more rooms played, the two lift entries' writers

**How.** As sections 42 and 45: a start card, the route steps (`walk`, `doorat`, `gountil`, `shoot`), Use at the door,
a few hundred ticks behind it, back; no memory written. Captures: decomp `build/fork_refs/fincaps/<job>/` (kept).
Compared with `tools/find_compare.py <job>` (health, the player's +0 / +4 / +5, position, rand(), pad, area bytes, the
camera block and the eye). New in `creatures_capture.py`: a job's `poolscan=(radius, every)` prints the live pool records
near the player with their behaviour words (scouting: what stands in a walk's way).

| Job (card) | Ticks | Result |
|---|---:|---|
| fc_k13q_g63_a16s1 (g63) | 3999 | AREA16 sub 1: entry 0 -> **2** (+431, the slider id 4 southward), the middle room's scene (counter 0x31 0 -> 1, the guided g66_middle's way), the west room, the slider id 5 eastward: 3 (+1624), back west: **4** (+1954). All fields equal on both room moves, the camera block included (00191D40's clamp for entries 2 and 4), but rand() from +1052: the scene's talking face (001D0720's mouth step, seven draws) steps first at +1052 in the port and at +1058 in the original, then on every mouth step apart. With the disc-drive timing switch (`find_compare.py --drive`, EM_PS2_DISC_DRIVE_TIMING=1) **all 3999 ticks are equal**: the talk's start follows the disc's answer time, the hardware timing the Original profile does not reproduce by default (CLAUDE.md "Two profiles") |
| fc_k13s2_a13d07_door4 (a13d_07) | 1499 | AREA13 sub 0 hinged id 4: entry 5 -> **10** (+235); **all equal**. (The 'door' step's front point (1069, 877.8) is out of reach, the walk stops at (1066.1, 874.1): fc_k13s_a13d07_door4, kept, no room move; this job walks north from the spawn, faces the door and pulses Cross. The way back was not pressed.) |
| fc_k13u_a04e01_door3 (a04e_01) | 1799 | AREA04 sub 1 hinged id 3 (D_00810845 bit 3, set on the card): entry 8 -> **4** (+330) -> **3** (+755); **all equal** |
| fc_k13v_a19d19_door3 (a19d_19) | 1499 | AREA19 sub 1 hinged id 3 (D_00810854 bit 3, set on the card): entry 8 -> **3** (+264) -> **2** (+727); **all equal** |
| fc_k13w_a0004_door2 (a00_04) | 1499 | AREA00 sub 0 hinged id 2 (D_00810841 bit 2, set on the card): entry 0 -> **3** (+276) -> **4** (+703); **all equal** |
| fc_k13t_a1902_door5 (a19_02) | 1499 | AREA19 sub 0 hinged id 5: the walk to its front is hurt back (+4 2) every 150..370 ticks at about (738, 1075); no room move; all equal |
| fc_k13t2_a1902_door5 (a19_02) | 2499 | The same with the room's two creatures (behaviour 0012A5D0, pool [28] and [29], found by `poolscan`) shot first: both go down (+0 3 at +325 and +437), but the hurts at the door's front go on; no room move; the player's fields all equal (the port's run does not list [28] / [29], so their rows were not compared) |
| fc_k13r_a01r01_door4 (a01r_01) | 2499 | AREA01 sub 0 slider id 4 from the south: the walk east stops at once at (35.1, -644.1); no room move; all equal |

**Port change.** `EM_START_AT` refused the built cards a04e_00 and a04e_01 (route_a04e: in `build_start_saves.py`, missing
from the start-point table): added to `src/game/em_start_at.c`. A tool gap, not a play defect.

**The slider id 4 of AREA01 faces x.** Spawn e8 is at (143, -609.7) east of it and e9 at (115.5, -609.7) west, so the
door's front points are (121.6, -610) and (135.6, -610); fc_k13p's card a01_05 (77, -563) is north of the wall along z
-575 and a01r_01 (32.2, -645.5) is walled in to the east. AREA01's entries are covered by section 46's review; a capture
needs a way round from the collision file (the e9 side's room) or a card in that room.

**AREA19 sub 0 entry 12 and sub 1 entry 6 are lift rides, not doors.** 00196970 (a lift record's step) tests the player
inside 8-unit circles: at (855.1, 851.3) in sub 0, the player's y reaching 314 calls 001B0C60(0x13, 1, 6): **sub 1
entry 6**; the circle at (925.1, 859.7) gives sub 1 entry 7 (played: card a19c_07). 00193EB0 in sub 1 (the event codes
6..9 / 0x2C / 0x2D at its second record's +0x230) calls 001B0C60(0x13, 0, K) by that record's +0xA0 / +0xA4 / +0xA8: x < 872 and y <= 356 K =
0xD (played: cards a19d_08..16), z > 900 and y <= 356 K = 0xB, else y <= 365 **K = 0xC: sub 0 entry 12** (spawn
(925, 310, 860), under sub 1's (925, 363, 859): the ride down at 925). Next: ride the 855 lift up from a sub 0 entry-13
card and the one at 925 down from a19c_07, after reading 00193EB0's callers (what its second record is and what
sends those event codes).

**Lock bits on the kept cards** (the saved block's bytes D_00810841.. at EX_DATA.00 + 0x141..): AREA00 bit 4 only on
k00/k01 (sub 2, entry 0, 200 units from the slider id 4); AREA03 bit 3, AREA04 bit 6 and AREA22 bit 3 on no card (their
lock writers need reading, or a constructed write with the poke build learning a byte field); AREA19 bit 0 (sub 0's
slider id 0, entries 5 / 6) only on g56 / g57 (a long walk from g56 at (1022, 265, 1103)).

**Left (31).** AREA00 sub 0 entries 1, 2, 6, 7, 11, 12, sub 1 entry 0, sub 2 entry 11; AREA03 sub 1 entries 4, 5; AREA04
sub 0 entries 7, 11, 12, sub 1 entries 5, 11, 12; AREA06 sub 1 entries 1, 2 (the door at y 60 west of the pit, which
sub 1 has no beam over: not attempted); AREA08 sub 0 entries 6, 7, sub 3 entry 1; AREA19 sub 0 entries 1, 3, 4, 5, 7,
12, sub 1 entry 6; AREA21 entries 1, 2, 4. Next steps: section 45's by kind, the lift rides above, and for AREA19 sub 0
entry 7 what hurts the player at the hinged id 5's front once the two creatures are down (records 001EA240 [132] at
(740.3, 199.7, 1074.8) and 001E2E80 [131] stand there in the scouting scan).

**Not reached this round:** L15's pixel proof, K3, K7, K20, K17, K23 and K24's status variant (section 42's next steps
stand). The port's only change is the start-point table (no game logic), so the whole guided chain was not run again;
section 46's 1463 of 1463 stands for the game code.

## 52. Lane GS-MODEL round 2 (2026-12-07): STQ sprites take the UV sprite rules, the B = 8 condition, the depth-of-field passes are exact

**Rule settled: STQ sprites (GS_EXACT.md 3.4).** Each corner's coordinate in texels is its quotient
rounded to binary32 times the texture size, f32(S / Q) * 2^TW (rows: T, 2^TH), after the vertex grid
and with the second vertex's Q; the UV sprite rules (the 16.16 column rule from the left corner, the
binary32 row accumulation from the top corner) then run from those corners. Measured on a new fork
capture of designed sprites (decomp `build/gs_model2_capture/probe_stq2.py`, kept as
`build/fork_refs/pixels/b16/gscap16`, test_gs_raster_reference part H): 240 sprites, S or T varying, Q
1 / 0.75 / 1.5 / 3 / 0.4, corners in either order, starts left of or above a scissor: every one of
29,554 decoded columns and 14,835 decoded rows; the exact affine S / Q before left 137 columns and 160
rows off (548 and 1,280 colour words), the triangles' binary32 block stepping 116 at best. Found in
g40_costume_close: AREA14's additive glow sprites (PRIM 0x056, ALPHA Cs + Cd) were 622 of row 2700's
632 off pixels.

**Rule settled: the B = 8 condition of 4.5** is "Q equal at the three vertices", whatever its value
(20 triangles with Q 1 / 0.75 / 1.5 / 3 / 0.4 at every vertex: 928 colour words off with it, 1,919 with
"Q = 1 only", 2,264 with B 4 everywhere; the 928 are 8.2's open row start, pinned per test).

**8.8 is not the UV passes.** Fork captures of the original cut right before 001DDE10's
depth-of-field pass (the slot-0xFFF CALL patched to END at 001D21E0 of the iteration that kicks the
dumped field, the dof_capture "before" variant; lane scratch script, one capture per row) split each
frame at the pass. g42 rows 1500 / 1498: the model's stream up to the pass leaves 28 / 15 pixels
against the original's buffer before it (the copy buffer equal), and the pass's packets from the
original's memory leave 0 / 0 against the finished buffer; g40_costume_close row 2700 1. The "x 351
and 397 at rows 27 + 32k" pattern of section 49 is not in these dumps; every residue pixel's last
colour-changing writer before the pass is an STQ primitive.

**Conformance:** the 906 tests unchanged (733 bit-exact, 272 colour values off: no conformance test
had an STQ sprite with a gradient); new part H: 30 STQ sprite tests bit-exact (both batches; with the
rule before 548 / 1,280 words off: the mutation it catches), 20 Q-equal triangles at their counts.

**In-game residue** (the original's GS stream of field 0 through the model from each dump's starting
memory, against the fork's buffer at the third stop, FBP 0, the drawn field; this lane's harness
counts pixels whose R, G or B differ):

| Capture | Before | After | Last writer of what is left |
|---|---|---|---|
| g40_costume_close row 2700 | 632 (max 4) | 14 | STQ triangles (0x03C, 0x03B), one pass pixel |
| g40_costume_close row 3400 | 183 (max 3) | 69 | STQ triangles 0x03B (53), strips 0x03C |
| g42_l10 row 1500 | 28 (max 1) | 26 | STQ strips 0x03C (8.2) |
| g42_l10b row 1498 | 15 (max 57) | 15 | STQ strips 0x03C; the 57 is one nearest texel at 223,75 |
| g61_water rows 40 / 200 / 400 | 3 / 2 / 23 | 3 / 2 / 23 | STQ strips 0x03C, a fogged STQ strip 0x07C |

Section 49's table counted these dumps differently (14 / 14, 7 / 0 / 70, 105 / 133); its scratch
harness is gone, so those numbers cannot be reproduced; the table above is this lane's, measured the
same way before and after the change.

**Not settled, with the next step:**
- 8.2's row start (229 values in the conformance tests, 928 in probe 16, and every pixel left in the
  table above): next, S planes designed so each row's start lies within one ulp of a 1/16-texel
  boundary at known offsets from each vertex, read through the address texture.
- 8.1 (Z), 8.3, 8.4, 8.5, 8.7: no in-game pixel in the kept dumps; unchanged.

**Gates:** `make` zero warnings; check_no_disassembly clean; test-newgame-control,
test-gs-raster-reference (quick and EM_TEST_FULL=1), test-gs-world, -swizzle, -display,
-fog-conformance, -texture-reference, -memory-reference, -blocks-reference, test-dof-pass-reference,
test-status-field-reference, test-status-gs-page, test-ui-packet-reference,
test-status-hub-ui-reference, test-shadow-original-reference, test-gs-gpu PASS. The GPU pack
(em_gs_gpu_pack.c) takes the same sprite rule. Emulator: three fork captures under the run lock (the
pre-pass cuts, the probe, the probe's first batch again for a fence the first run missed), sessions
stopped.

## 53. Lane FIN-CAPS round 8 (2026-12-07): L15's haze found in view, K24's Cross is no jump, K3's hub while latched differs

**How.** As sections 42..51 (`creatures_capture.py` jobs, `find_compare.py`; captures kept in decomp
`build/fork_refs/fincaps/<job>/`, GS stops in `build/gspics/orig/<job>/`). New in `creatures_capture.py`: `gsdump=True`
(the fork's GIF stream from loop top F + 1, `r<F>/s1.gs.zst`, as `capture_gs_original.py --gs-dump`), `watchb` (bytes
logged on change, read as aligned words), the route steps `pad` (a pad row held n ticks) and `leap` (a full stick toward
a bearing, CROSS once the player's x passes a value), and the poke field `boosterb` (D_00810C86; the private poke build
learned `item_<type>`, a byte of D_00810C64, in its scratch copy only: `tools/finb_poke.patch` is unchanged). Two
captures stopped at once on an unaligned byte read (fc_k24s_a19d00_leap, fc_k3b_a07_boosterb: about 20 s, kept as
captures are; the jobs were renamed and run again).

| Job (card) | Ticks | Result |
|---|---:|---|
| fc_l15b_g47_haze_face (g47, fc_k16_g47_heal's writes) | 6599 | the player turned toward (340, 270) at +6410 (`face` 102.2), GS memory and GIF streams at +6480 / 6500 / 6520 ([58]'s move 0 phase 1 from +6405, as fc_l15). **6521 ticks equal** in the port (`--poke-shift 3`, the poke build), [58] included. The turn does not move the camera (the stand's camera is fixed: the field is the same as fc_l15's) |
| fc_k24s2_a19d00_leap (a19d_00) | 2399 | four runs west at the fire [39] with CROSS at x 880 / 876 / 872 / 884: CROSS on this floor is the player's action 6 (+0x1F0 6, 25 ticks), not a jump; four contacts with the burning fire at x 865 (+0xF 0xC, the knock-back 0x3E), with +0x1F0 1 or 0 (0021BB00 answers 0). **All 2399 ticks equal** |
| fc_k3c_a07_boosterb (a07_00, booster B's count written 1 at +40) | 4799 | latched (D_00810707 1, D_008104E4 1 from the load); the hub opened at +793 and, a second TRIANGLE reopening it, stayed open +948..+3897 (49 s latched with the status hub); the open-loop ITEM / HEALING presses fell in play (the hub was closed): booster B not used. **The port differs from +795** (below) |

**L15: the haze is in view; the model residue split; the port's pixels not yet proven.** Correction to section 42: the
creature's ring is drawn in these frames. In the original's GIF stream of field 0 (`gs_dump_prims.py --pixel 330,8`),
after the copy of the field into the 256 x 256 buffer (PRIM 0x116 into FBP 0x12C), textured fans (PRIM 0x5C) read that
copy (TEX0 TBP 0x2580, ALPHA 0x44, RGBA alpha 0x43) at the disc's far rim: x 327..414, rows 3..12 at +6480, growing to x
301..469, rows 6..24 at +6520 (the ring's refraction over the rim, top of the field). **Model residue (for lane
GS-MODEL):** the original's own stream of field 0 through the CPU GS model (scratch harness: `em_gs_gif` over the dump's
GIF transfers from `s1.vram`, the registers starting at the model's reset values, not the dump's state; checked on
gsdump g73 r2700: 3 pixels, max 4) against the fork's finished buffer (stop 3): **38,028 / 38,788 / 38,377 pixels**
(+6480 / 6500 / 6520; 33,349 of +6500's one level), spread over the whole field: this card's field ends with the
full-field UV sprite passes over the copy buffer (PRIM 0x156, TBP 0x2580, alpha 0x3E, four passes), class 8.8, much
larger here than g42's 14 (measured on main 9aad514a, before section 52's sprite change). **Port against that replay:**
13,722 / 15,886 / 14,855 pixels (the port's field at the paired counter; pairing with the next field is far worse,
94k): the snow (flake places), the fire's glow, the player's figure (section 22's class) and, inside the ring's box
(rows 0..25, x 290..479), 1,942 / 3,239 / 3,489 pixels up to 49 levels (100..439 over 8), where the fork differs from
the replay by at most 5. So the port's ring (or the snow over it) differs there. **Next:** the port's own stream of
these frames (`EM_GS_STREAM_DIR`, `EM_GS_STREAM_FIRST`) with its fans of TBP 0x2580 against the original's #27982..
(vertices, ST, RGBAQ), or the snow drawn off for both (the haze and the snow are separate owners).

**K24's status variant: not reached; why.** 0015EC50 is the drop off a ledge (the player's +5 6), not a jump, and the
fire's floor (y 370 around x 850..905, z 915..920) has no ledge in front of it: CROSS there gives action 6. The kinds
0021BB00 answers 1 for need a ledge drop, a fall or a climb through the fire's volume. Next: find a ledge edge above or
beside the fire in AREA19 sub 1's collision (the drop's exclusion boxes in 0015EC50 and its height table say where a
drop is allowed), then a `walk` to it and CROSS; or the constructed way: a position write that puts the player above
the fire (y about 385) so that he falls (+0x1F0 0x0F, not the jump's (1, 8, 2 / 4 / 5)) into its volume.

**K3: a port difference with the status hub open while latched.** First difference at +795, two ticks after the hub
opened: the port's pad word reads 0x0800 where the original's reads 0; at +886 (the hub's close by TRIANGLE) the
original's reads 0x0010 and the port's 0, and rand() differs from there (the player's +0 3 at +904 in the original
only). The hub's open and close were compared only as GS frames before (section 44, g60_hub_trans), so the latch (or a07_00)
is a candidate condition, not a finding. Not traced this round (time). Next: `find_compare.py fc_k3c_a07_boosterb --rand-trace` from +880,
and the pad word's writer while the hub is open (which word find_compare's `pad` is, and who writes it in the hub);
then a menu route that waits on the hub bytes (D_00810131 / 132 = 1) before the ITEM picks, so booster B is used.

**Not reached this round:** K7, K17, K20, K23 (section 42's next steps stand; K17's constructed form: a position write
every tick that keeps a running player within 15 units in front of a stalking beast, with find_compare reading the writes
from capture.json), K13 (section 51's 31). No port code changed (tools only), so the whole guided chain was not run.

## 54. Lane GS-MODEL round 3 (2026-12-07): the haze frames are the renderer, 8.2's row start narrowed, STQ coordinate overflow measured

**AREA17's haze residue (section 53) was the capture's renderer, not the model.** Every stop of
`fc_l15b_g47_haze_face` was read under the hardware renderer (its s1..s3.json say `renderer` 17;
creatures_capture.py takes the renderer from GUIDED_REPLAY_RENDERER, which that run did not set). The same job
under the software renderer (`fc_l15c_g47_haze_face_sw`: section 53's spec, GUIDED_REPLAY_RENDERER=13, lane
scratch wrapper; decomp build/gspics/orig, kept) against the original's own stream through the CPU model:

| Capture | Section 53 (hardware stops, main 9aad514a) | This lane, current model |
|---|---|---|
| haze_face +6480 | 38,028 | hardware stops 38,032; **software stops 8 (max 1)** |
| haze_face +6500 | 38,788 | 38,793; **16 (max 1)** |
| haze_face +6520 | 38,377 | 38,376; software stream not kept (the fork's `gs_field` read timed out after 180 s at stop 3) |

The 8 / 16 left sit at rows 0..9 near the ring's refraction strips (PRIM 0x05C, STQ) and at five scattered
points; writers not traced. Rule for every GS comparison: a stop whose json says `renderer` 17 is not the pixel
reference.

**The in-game harness, restated** (round 2's was gone; rebuilt in the lane's scratch): the dump's field-0 GIF
transfers concatenated into one `em_gs_gif` call and one flush, from s1.vram, against stop 3's FBP 0 field
(R, G, B). Two findings: (1) calling `em_gs_gif` + `em_gs_flush` per dump transfer instead changes the result
(g40_costume_close 2700: 532 pixels against 14) because each flush ends a span (3.7); the Original profile's
binding decides its own flushes, so a harness must say which it uses; (2) starting registers from the dump's
GS state (its 425-byte header read by value matching: PRMODECONT .. PABE at 12..76, context 1 and 2 at 124 / 220,
12 slots each) or from reset values, and memory from the state or s1.vram, changes no count in the kept dumps.
Counts on main 57378b2b (unchanged by this lane, which changed no model rule): g42 1500 / 1498 26 / 15, g61
40 / 200 / 400 3 / 2 / 23, g40_costume_close 2700 / 3400 14 / 69, gsdump g73 2700 / 3500 3 / 4 (section 49
recorded 0 for g73 with a harness that is gone).

**8.2, the row start: narrowed, not settled** (GS_EXACT.md 8.2). Three fork captures of designed packets
(decomp build/gs_model3_capture/probe_stq3..5.py; kept as build/fork_refs/pixels/b16/gscap17..19; the fence
page equal in each):
- Probe 18: S planes whose residue to the 1/16-texel grid grows 1/8 ulp a pixel, so each row's reading flips
  where the reference's S crosses the grid and names it to about an ulp. Dyadic dS/dx: 49 of 49 tests exact at
  Q = 1 (three geometry classes, three vertex orders, clipped starts); 16 of 17 at Q = 2, the 17th off only
  below the middle vertex (rl1_o0, 60 words).
- Probe 19: the same with a full-mantissa dS/dx: 69 of 75 exact; rl6 4,956 words, ra0 308, rsc0 159. In rl6 the
  8-pixel step is -16 2^-14 + 0.4 ulp; the model's binary32 block sum drops the 0.4 every block and the
  reference keeps it (from x 141 on it reads at or above the exact plane). So the stepping is open as well as
  the start, and the conformance tests' "start offsets" (tq0_0: a 0..27-ulp sawtooth by row) are equally a
  per-row drift.
- Ruled out with the scratch numpy harness (bit-exact with the C model on every count it shares): start planes
  from the top vertex, vertex 0 or the last one in three sum orders with exact, binary32-divided or reciprocal
  gradients and 1024 offsets; a plane constant at the window origin; a left-edge walk; stepping from column 0,
  the bounding box or 8..64-aligned starts; RZ / RU / RD block sums; multiplied instead of accumulated steps;
  a uniform change of dS/dx. Closest: fixed point with 26 fraction bits and a truncated step (p19 10,528 -> 790,
  p16 928 -> 783, but p5_s 93 -> 173): a lead.
- Pinned: test_gs_raster_reference part I (probes 18 and 19 at their counts; mutation "B = 4 always" fails it
  in three batches).

**Measured, not modelled: STQ coordinates of 2^15 and more** (GS_EXACT.md 8.9). From U16 = 2^15 the reference
keeps fewer low bits (depending on TW and Q), and from 2^19 (32,768 texels) it reads texel 0 at every TW. The
model keeps the exact floor. No STQ vertex in the kept dumps comes near (largest U16 2,815).

**Not settled, with the next step:** 8.2: probe 19's design with step fractions of both signs around half an ulp
a block and S in several binades, which separates the block sum's rounding from the start; then the start below
the middle vertex (rl1_o0's geometry at Q 1, 2, 4). 8.9: a sweep of the low bits by TW, Q and magnitude. In-game
residue unchanged: g42 26 / 15, g61 3 / 2 / 23, g40 14 / 69, haze 8 / 16.

**Gates:** `make` zero warnings; check_no_disassembly clean; test-newgame-control, test-gs-raster-reference
(quick and EM_TEST_FULL=1), test-gs-world, -swizzle, -display, -fog-conformance, -texture-reference,
-memory-reference, -blocks-reference, -gpu, test-dof-pass-reference, test-status-field-reference,
test-status-gs-page, test-ui-packet-reference, test-status-hub-ui-reference, test-shadow-original-reference PASS.
No model or GPU-pack change (no rule settled). Emulator: four runs under the run lock (probes 17, 18, 19; the
haze job, about 16 minutes), each stopped by its own tool; no session of this lane left.

## 55. Lane FIN-CAPS round 9 (2026-12-07): K3's difference was the comparison, booster B used, L15's ring is the original's

**How.** As section 53. New in `find_compare.py`: `--frames` (EM_START_AT_FRAMES: the pad script's clock counts the frames
no hook steps, as guided_chain does), `--status-bg <RAM image>` (EM_START_AT_STATUS_BG: D_002655A0 at the script's start),
`--gs-stream first:count` (the port's own GS frames, EM_GS_STREAM_DIR from kick `first`) and `--gs-add n` (the GS dumps n
frames later). New in `creatures_capture.py`: the route steps `waitb` (idle until a byte has a value), `padunless` (a row
unless a byte already has a value: TRIANGLE out of the pages without reopening the hub) and `healpick` (DOWN to a HEALING
kind's entry from the counts D_00810C82..86); `CREATURES_WATCHW=<hex>,..` logs aligned words on change; a job with `gs`
stops now runs under the software renderer (13) and every capture.json records its renderer (section 54's finding).
`tools/finb_poke.patch` gained round 8's `item_<type>` field. Captures kept in decomp `build/fork_refs/fincaps/`.

| Job (card) | Ticks | Result |
|---|---:|---|
| fc_k3c_a07_boosterb (round 8's capture, compared again) | 4799 | **all equal** but 4 pad words on frames no hook steps, with `--frames` and the original's D_002655A0 (below) |
| fc_k3d_a07_boosterb (a07_00, booster B 1 at +40, the hub at +3600) | 5199 | the infected minute: the drain from health 28, the seizures (+5 11 at +1050, 12 at +1382), the death (+5 3 at +3388), D_00810707 2 at +3527: **4055 ticks equal**; after it the route's presses fell on the game over, where the script clock lags 13 frames (a no-hook gap longer than `--frames` counts) |
| fc_k3e_a07_boosterb (fc_k3d's route, the hub at +2400) | 3999 | the hub opened at +2593 (waited on D_00810131 / 132), ITEM, HEALING, booster B (the only kind held), the confirm (D_00810135 4), LEFT, CROSS: D_00810C86 1 -> 0, the count-up to 60 (the latch's cap), the hub again and TRIANGLE out. Equal through +2750; see below |
| fc_k24t_a19d00_fall / fc_k24u_a19d00_fall (a19d_00, the player written at (865.5, 386 / 420, 918.5) at +845) | 1499 | the fire's contact the next tick at either height (+0xF 0xC, +0x1F0 0x3E, then 0xD), +0x1F0 0 at the contact: the status variant not reached. **Equal in the port** (`--poke-shift 2`; one position sample at the write's own frame) |

**K3: no port bug.** Section 53's first difference had two causes, both in the comparison:
1. The pad script's clock. The two frames the hub's open (and close) step no hook did not advance the script in find_compare's runs, so
   every later row came two frames late (START held 793..796 instead of 793..794, TRIANGLE at 887 instead of 885). With `--frames` the
   rows land on the original's ticks; the held word still repeats the last row on the no-hook frames themselves (4 words in fc_k3c: no
   game effect, every other field equal).
2. The status background D_002655A0 (0020A7A0's layers, never reset: section 48). Read in the original at control (`CREATURES_WATCHW`
   over its words): layer 0's x 140.0, layer 1's phase 147.5, layer 2's 57.5; the port's were 140.5 / 147.25 / 57.25, one step
   behind: the port's LOAD GAME card screen stepped it 230 times, the original's 231 (the card screens' press timing is each driver's own).
   Layer 1's pulse then fired a frame late (port 2605 against 2604: the windows of one rand() call that came and went). With the
   original's words (`--status-bg`, a RAM image built from them) all 4799 ticks are equal.
So the hub's open, the 49 s of hub while latched and its close are frame for frame the original's.

**K3: the infected minute and booster B.** fc_k3d plays the minute with nothing open: drain, seizures and the death are equal tick for
tick (4055). fc_k3e uses booster B through the guided run's HEALING recipe with its waits; equal to +2750. Left, both in the comparison
rather than proven port faults: (a) two 18-tick rand() windows (port one call ahead, +2751..2768 and +3113..3130, then equal again)
on the HEALING page and the count-up hub, the same class as the background above (another page's step count); not traced this round;
(b) the health column during the count-up: the original's capture reads D_00810858 (counted up 1 per 3 ticks from +2823), the port's
trace reads its one health word, the player record's +0x220, which by design keeps its value until the commit
(em_status_pages_live.c `counting`); both reach 60 at the commit. Next: report the page's counted value in the port's trace while
`counting`, and the page's background steps.

**L15: the ring and the snow over it are equal; the residue was the pairing and the renderer.** The port's own GS frames (kicks 6582,
6602, 6622 = counters control + F + 2) against the original's field 0 of r6480 / r6500 / r6520 (fc_l15b, and the software-renderer
fc_l15c of section 54: the same GIF streams): the same primitive counts (28,751 / 28,768 / 28,758) and the 706 fans that read the
copy buffer (TBP 0x2580, from #27986) identical in every vertex (XYZ, RGBA, ST). Section 53 paired the port's field at F with the
original's replay of field 0, which is the list of F + 2: the ring's alpha steps 4 a frame (0x87, 0x83, 0x7F, 0x7B at kicks 6579..6582),
hence the box's differences. What still differs in the list: (1) the background grid (001E1E60's VU1 grid kernel, TEX0 0x30C0, the
first ~1,400 primitives): ST off by 1..9 ulps on 4,479 vertices, every frame; a port list difference, not traced (its input matrix
D_00253570 from the context's +0x2380, or the kernel); (2) 464 untextured triangles into the copy buffer (FBP 0x12C, TEST 0x3000D) with
the same three vertices in another order. Pixels: section 54 (8 / 16 px, GS-MODEL).

**K24's status variant: not reached.** A write over the fire puts the player inside its contact volume at once, at 16 or 50 units up:
the contact fires before any fall action. Next: two position writes (high beside the fire, then over it after the fall has started),
or a ledge in AREA19 sub 1's collision.

**Not reached this round:** K7, K17, K20, K23 (section 42's next steps; K17's constructed design in section 53), K13 (section 51's 31).
No port code changed (tools only), so the whole guided chain was not run.

**Library lessons.** (1) A replay's pad script must advance on every engine frame, including frames no hook steps (status-page open /
close, death fades): otherwise every later input lands late and looks like a port difference. (2) A never-reset UI animation state
(here the status background's timers) carries the title / card-screen history into every later page: compare from the original's
words, not from the image .data starts with. (3) A GS dump's field 0 is the list built a frame or two after the stop that starts the
dump: pair primitive lists by content (counts, a moving effect's step) before reading pixel differences.

## 56. Lane FIN-SWEEP round 8 (2026-12-07): the held face split at its depth-of-field pass

**The pairing, corrected.** At h_a04c_gs row 2250 the original's GS dump (from loop top R + 1) draws field 0 into
FBP 0x38: its replay over `s1.vram` equals the fork's FBP 0x38 at stop 3 within 4 pixels (max 1). The port's frame
of that buffer is script frame **2251** (FBP 0x38; f2250 draws FBP 0), 18,190 pixels off the replay; every port
frame from 2247 to 2253 is 18,000 to 20,500 off its buffer's original, so the difference is not a pairing offset.
Round 7's "the port's EM_GS_STREAM files leave the pass out" was wrong: the stream's kick seq is not the script
frame (here seq = f + 96); `EM_GS_STREAM_FIRST=2340 EVERY=1 ALL=1` gives k002346 (f2250) and k002347 (f2251),
whose memory after equals the dumped fields byte for byte, and whose ops replayed through the CPU model (the
head, then the ops, the head's environment again at each env op) give the memory after exactly (0 words).

**The depth-of-field pass is not the cause.** Both streams cut right before 001DDE10's first copy sprite (PRIM
0x116; original GIF offset 2,669,024, port op 210,946): the field (FBP 0x38) is already **18,190 pixels** apart
(the whole difference), destination alpha equal everywhere, and the Z buffer differs in 2,604 pixels inside
(0..127, 0..63). The pass itself is the original's: the eight sprites' Z (0x3529, 0x1AD2, 0xA5C, 0x711), alpha
0x3E, TEST 0x51001, ALPHA 0x44 and the copy's TEX0 are equal (the copy's TBP is the field's, 0x700, on both
sides once the parity matches).

**What differs before the pass** (the two lists matched primitive by primitive on (PRIM, box); about 2,000
model triangles also failed to pair, in boxes the scratch walker places off the field on one side, not checked:
the diff has no pixels there). The effect sprites, inside the differing patch: (a) The aura's haze (001F1180's sprites,
PRIM 0x076, TEX0 TBP 0x2090, ALPHA 0x44, yellow): 66 on both sides, 39 identical, 27 at other places (batches
of eight with the same alphas shifted by about 30 pixels): the yellow haze the diff shows. (b) The port draws,
and the original does not (no such primitive in any of the dump's six fields, nor at row 2180): 72 grey sprites
of the same texture in four columns (alphas 3..0x23, RGB 0x1E2828..0x212D2D), 68 black strips (PRIM 0x07C, TBP
0x2078, ALPHA 0x44), 128 strips PRIM 0x05C (TBP 0x22CD, ALPHA 0x68) and 20 triangles PRIM 0x07C (TBP 0x20A0).

**Ruled out.** The effect manager's 0x80 particle records D_007709C0 equal the original's at every sampled frame
(f10, 100, 1000, 2180, 2250 against new capture `h_a04c_fx`, its per-tick `fx` table; D_00275C44 runs 6 apart, a
load-time count). The rand() calls: new capture `h_a04c_rand` (table `rn`, every call of 00122BB8 with its state
word and caller) against the port's EM_RAND_TRACE: in all 2,264 port frames the port's calls are an exact prefix
or extension of the original's sequence from the same state (never a mid-frame divergence; per frame the same
callers: 001F4BF0, 001F4A10, 001F54E0, 001F6210, 001E7D20, 001F1180, ...); the counts differ at the frame
boundary only (port shorter by 1..3 trailing 001F6210 draws in 612 frames, longer in 965). With
`--capture-rands` the port's state is set at each script frame's start, so a call that falls on the other side
of that point draws another value: the haze's 27 moved sprites follow from that, not from a port list difference.

**Open, with the next step.** (b) is a real port difference. Next: find the drawer of the grey columns (the
sprites come right before the aura's, at port primitives 20,776..20,912, and the 0x05C strips at 20,812..20,976):
dump the port's frame with a scratch per-owner marker around 001F0720's lane draws and 001F6210's area model
sprites, and capture the original's lane-3 ring (0x76D9C0 + 0x60 * slot, 32 slots) beside `fx` at the same rows.
Then the haze comparison needs the rand reset at the original's loop top (EM_START_AT_RANDS `pre_draws`), or a
free run from a state on both sides.

**Not reached:** g15:3240 (one pixel under the same pass: the pass is now known exact in this card, so the pixel
is before it; split the stream the same way), g16:6150 (needs a new GS dump of that row), the HEALING clock
(STATUS_FIELD.md 3i: the latched FINB_POKES private build, unchanged), g73:3500's glyph cell (explicit, unchanged).

**Tools.** find_capture.py: jobs `h_a04c_rand` (`rand_calls`: a PC-triggered table on 00122BB8, an inline probe
with no observer effect; its `fa` rows equal h_a04c_gs's in all 3,036 rows) and `h_a04c_fx` (`fx_records`: the
particle records per tick), both kept in decomp `build/fork_refs/find/`. EM_GS_DUMP_AT writes `<name>.particles`
(the same records from the port; docs/STARTUP.md). No new environment variable; no exporter changed.

**Gates:** `make -j8 INC=1` zero warnings; check_no_disassembly clean; test-newgame-control and test-start-at PASS
(em_start_at.c's dump is the only port code changed; no GS, status, shadow or UI code touched). Emulator: two
fork captures under the run lock (78 s and 80 s), sessions closed by the tool.

## 57. Lane GS-MODEL round 4 (2026-12-07): one in-game harness, Q-equal STQ triangles are affine (16.16 fixed point), the haze traced

**The in-game harness is a tool** (`tools/gs_replay_residue.py`, `make test-gs-replay-residue`; GS_EXACT.md 7 "The
in-game replay"). Rounds 1-3 rebuilt it in scratch and twice counted differently. It replays each kept dump's field-0
GIF transfers in ONE `em_gs_gif` call and ONE flush from `s1.vram`, compares FBP 0 with the fork's finished buffer at
stop 3, refuses stops whose json says `renderer` 17, and with `-v` lists each off pixel's last four writers through a
new diagnostic hook (`EmGs.draw_hook`, NULL on every live path; one test per primitive). It reproduced every count of
rounds 2-3 on the first run (g42 26 / 15, g61_water 3 / 2 / 23, g40_costume_close 14 / 69, gsdump g73 3 / 4, haze
8 / 16) and pins them: a model change that moves them fails the target until the pins and GS_EXACT state the new
numbers. Quick run three dumps (about 1 s), EM_TEST_FULL=1 all eleven (about 4 s); missing dumps are skipped. Its
summary names the last writer below field-wide overlays: g42's 0x044 "writers" were the full-field blend strips
carrying an STQ triangle's difference (0x03C), not a rule of their own. g73:3500's two pixels off by 171 are a
coverage swap at an edge of two UV strips (0x154), not STQ.

**Rule settled: Q-equal STQ triangles take the affine rule (GS_EXACT.md 4.5).** With Q equal at the three vertices
the reference does not step S, T, Q in binary32: it steps U = f32(S / Q) * 2^TW (and V) as the UV sprite's columns,
16.16 fixed point, W0 = trunc((f32(U(xd, y)) - h) * 2^16) at the row's first drawn pixel, groups of four aligned to
window x mod 4, step trunc(f32(dU/dx) * 2^18), lanes trunc(f32(k dU/dx) * 2^16). Round 3's "26 fraction bits, step
truncated" lead was this rule in S instead of U (2^-26 in S is 2^-16 in U at TW 10, Q 1), with 8 instead of 4 per
group. Found and scored with a numpy harness over the designed captures' register writes (exact with the C model on
every count it shares), then the C model. Each part is pinned by the readings: once the steps are known, every pixel
of a row bounds W0, and with the rule's G and L 196 of the 197 Q-equal triangles have a consistent W0 in every row
(floored steps leave 256 rows inconsistent, rounded 123).

| Set | Before | After |
|---|---|---|
| p16_tri_q (20 triangles, Q 0.4 .. 3) | 928 | 55 |
| p19_row / p19_row2 | 10,528 / 159 | 238 / 72 |
| p18_row / p18_row2 | 0 / 60 | 0 / 31 |
| p5_s | 93 | 257 (s_gen_1 12 -> 226; the others 81 -> 31) |
| all 906 tests | 733 bit-exact, 272 colour values | 736, 432 (the rise is s_gen_1's) |
| in game (the harness) | g61_water 400 23, haze +6500 16 | 20, 14; the other nine dumps unchanged |

Mutations the test kills: the rule off (12 failures), the group step rounded (4), the start not rounded to binary32
(27), the groups aligned to xd (6); the harness also fails on each. The GPU pack compiles the CPU model in, so the
GPU path takes the same rule with no change of its own. Per-pixel cost: an add and a shift per pixel instead of a
binary32 division (faster on that path).

**Not settled, with the next step** (GS_EXACT.md 8.2):
- The affine rule's start: f32(U(xd, y)) in 1,640 of the 1,746 rows the readings pin; in 106 the reference takes the
  next binary32 value, by up to 1.6 units of 2^-16 texel before rounding. No plane from a vertex (any of the three,
  top, left; three sum orders; exact, divided or reciprocal binary32 gradients, or the gradient moved up to 6 ulps),
  origin plane, left-edge walk (multiplied or accumulated, per half or not) or aligned-group start fits. A lead: in
  p19_row2 rsc0 (xd fixed at the scissor column) the needed error changes sign at the middle vertex's row, as rl1_o0
  in round 3: the start depends on the triangle half. Next: per-half setups scored on the same pinned rows.
- p5_s s_gen_1: its step needs -88,852 where trunc(4 f32(dU/dx) 2^16) gives -88,851 (exact -88,851.98): a gradient
  about 2 binary32 ulps larger than the exact one rounded; an approximate reciprocal in the setup would do it (the
  fork runs on ARM, whose reciprocal estimate is documented). Next: model the estimate plus refinement steps and
  test it on the pinned rows.
- Q-varying triangles (the binary32 S, T, Q stepping, B 4): every in-game pixel left; not studied this round. Next:
  a probe that reads S at Q varying, then the same per-row pinning.
- 8.9: not reached (no in-game vertex near 2^15 texels); a 32-bit 16.16 W would explain its overflow at 2^15 texels
  under the affine rule, but its low-bit loss from 2^11 texels does not follow from it; not modelled (low priority,
  as assigned).

**The haze frames' 8 / 14 pixels traced** (harness `-v`): under the field-wide blend sprites (PRIM 0x156 over the copy
at TBP 0x2580) the ring's refraction triangles (PRIM 0x05C: STQ, blended, sampling the copy buffer) at x 275..283,
rows 0..3, over scene STQ triangles (0x03C, 0x07D); the rest are scene STQ triangles (0x03C fogged, 0x01C) at isolated
points. All 8.2 (Q varying).

**Gates:** `make` zero warnings; check_no_disassembly clean; test-newgame-control, test-gs-raster-reference (quick and
EM_TEST_FULL=1), test-gs-world, -swizzle, -display, -fog-conformance, -texture-reference, -memory-reference,
-blocks-reference, -gpu, test-dof-pass-reference, test-status-field-reference, test-status-gs-page,
test-ui-packet-reference, test-status-hub-ui-reference, test-shadow-original-reference, test-gs-replay-residue (quick
and EM_TEST_FULL=1) PASS. No emulator run, no capture made (the existing captures pinned the rule).

## 58. Lane FIN-SWEEP round 9 (2026-12-07): the held face is exact (section 56's draws were the rand reset), g15:3240, g16:6150

**The held face: closed.** Section 56's port-only primitives have one drawer, the AREA04 sub 1 Gunner [15] (00147390):
a scratch per-owner marker around the chain page's primitives (uncommitted) put the 68 black strips (PRIM 0x07C, TBP
0x2078) on 001F0720's lane program (D_00233290: ring lane 0, written by 001F0460(0)), the 0x05C strips and the lines on
the streak program (0x230800: the bolt 001E2BA0), the extra 0x076 sprites on the sprite program (0x231770: the hit
0x80000003 and the flash node), and the 0x07C TBP 0x20A0 / 0x20A4 triangles on class-2 units; every one comes from
00148B40's 001B3C30 beam (state +5 = 6), in the port 152 times, once every 8 frames from script frame 1028. New capture
`h_a04c_g15` (find_capture.py: [15]'s head, health, position and work block +0x1F0..+0x27F beside the fountains, and
the ring lanes D_0028F700 + 0x4DBEC0 with their indices D_0081F950 per tick, table `ln`; decomp
`build/fork_refs/find/h_a04c_g15`, kept): the original's [15] never reaches state 6 in the 2,262 ticks. With
`--capture-rands 1` the port's [15] parts from it at tick 3, on its first rand() roll (0014AFA0's +0x8E timer): that
frame's state came from the reset, not from the frame before. Without the reset and with the rows paired at shift 0,
**every tick from control is equal** (`find_compare.py h_a04c_g15` / `h_a04c_gs` / `h_a04c_idle`: health, position,
rand(), the pad, [15], [21] and [22] with their work blocks; 2,262 / 2,253 / 2,422 ticks): after this card's LOAD
GAME the port's rand() stream and control row already are the original's, and the reset set every frame's state to
the one of two frames earlier. So section 56's grey sprites, strips and the 27 moved haze sprites were the comparison,
not the port. The a04c jobs now carry `shift` 0 (find_capture.py), and find_compare.py's `--capture-rands` says to
check the plain run first.

The picture, the port's own run (`find_compare.py h_a04c_gs --gs --field 0`): `compare_gs_frame.py finh_h_a04c_gs
--all`: row 2250 3 pixels off the fork's (max 3), row 2180 57 (max 2) (measured before the merge of section 57's model; frame 2251's split below was measured again after it, unchanged). The split (the original's dump from loop top
2251, FBP 0x38, replayed through the CPU GS model from s1, as GS-MODEL's gs_replay_residue.py does): port frame 2251
is **0 pixels** off the replay, and the replay 4 pixels (max 1: (290,23), (493,32), (507,139), (76,191)) off the
fork's finished buffer: GS-model residue (GS-MODEL lane). Row 2180's dump starts 13 primitives into its field (22,210
against 22,223), so its replay is not a reference; port frame 2181 is 30 pixels (max 2) off the fork's buffer there.
The DOF pass, the aura's haze and the particle records need nothing more: the frame is the original's.

**g15:3240 and g16:6150: closed (the port's fields are the original's streams).** The port from the title chain
(`watch_takes.py g01_title_newgame --root <decomp>/build/guided_play --check --gs-dump g15:3240,g16:6145,g16:6150
--env EM_GS_DUMP_MEM=1`, about 50 minutes on a loaded machine) against the fork's pictures (`compare_gs_frame.py
watch_g01_title_newgame <point> --orig-take ...`): g15_area03:3240 15 pixels (max 1), g16_area08:6145 6 (max 1),
g16_area08:6150 4 (max 27; new capture `g16_boxes6150`, as section 50's dump of that row did not survive). The split:
the watch chain's dump of row R is the field the original draws from loop top R - 1 (its list of row R; a dump from
loop top R + 1 pairs with the port's R + 2, section 50), so two new captures keep the streams of rows 3238 and 6148
(`capture_gs_original.py g15_area03 3238 --gs-dump --out .../g15_tendrils3238`, `g16_area08 6148 --gs-dump --out
.../g16_boxes6148`; decomp `build/gspics/orig/`, kept; every stop renderer 13). Replayed through the CPU GS model from
s1 (`gs_replay_residue.py`'s replay; both fields at FBP 0): the port's fields s447_726 (g15 row 3240) and s493_273
(g16 row 6150) are **0 pixels** off the replays (7,758 and 5,873 primitives). The replays are 15 (max 1) and 4 pixels
off the fork's finished buffers: GS-model residue. g16's one large pixel, (488, 183) 27 levels, is a perspective STQ
triangle's texel (PRIM 0x03C #565, under the field-wide 0x044 overlay), the class of g42's 55 (GS_EXACT.md 8.2); the
other three are one level. Section 50's one pixel at g15:3240 is gone with the GS-MODEL lane's model changes. For the
GS-MODEL lane's pins: `orig/g16_boxes6148:6148` 4 pixels (max 27), `orig/g15_tendrils3238:3238` 15 (max 1),
`orig/g16_boxes6150:6150` 12 (max 1), `orig/h_a04c_gs:2250` 4 (max 1) at FBP 0x38 (the tool reads FBP 0: that dump's
field is 0x38).

**Not reached:** the HEALING clock (STATUS_FIELD.md 3i: the latched FINB_POKES private build, then pair the port's
frames around c35127..c35133 with c04_cure_latched's loop tops by `ui_clock`; unchanged); g73:3500's glyph cell stays
the explicit item.

**Tools.** find_capture.py: job `h_a04c_g15` (`lanes`: table `ln`, the ring lanes and their write indices per tick)
and `shift` 0 on the a04c jobs; find_compare.py's `--capture-rands` note. No port code changed (the per-owner marks
were a scratch patch, removed); no environment variable; no exporter.

**Library lesson.** A per-frame reset of a comparison input (here rand()) can itself make the difference it is meant
to remove: before resetting a state from the original's table, run without the reset and check whether the port's
own stream already matches (an all-equal tick comparison at the right row pairing); a reset placed even one frame off
replays draws and sends rand-driven actors elsewhere, which then looks like port-only drawing.

**Gates:** `make -j8 INC=1` zero warnings; check_no_disassembly clean; test-newgame-control PASS (no port code
touched, so no other target applies). Emulator: four fork captures under the run lock (h_a04c_g15 41 s, three GS
stops with dumps: g16_area08 6150, g15_area03 3238, g16_area08 6148), sessions closed by the tools.

## 60. Lane GS-MODEL round 5 (2026-12-07): STQ triangles are set up in binary32 (the "noise" of 8.2 settled)

**Rule settled: every STQ triangle's attributes are set up in binary32 (GS_EXACT.md 4.5 "The binary32 setup and row
start").** The vertices are sorted by Y (stable); det = f32(f32(e1x e2y) - f32(e1y e2x)) over the edges from the top
vertex; four factors f32(e2y / det), f32(-e1y / det), f32(-e2x / det), f32(e1x / det); per attribute the gradients
f32(f32(e1v fa) + f32(e2v fb)) and f32(f32(e1v fc) + f32(e2v fd)); the row start at the first drawn pixel is
f32(f32(VB + f32(dV/dy (y - YB))) + f32(dV/dx (xd - XB))) from the top vertex above the middle vertex's row and from
the middle vertex from it on (the left one of a top-tied pair). The S, T, Q stepping (Q varying) and the affine 16.16
rule (Q equal) both start from it and step with its gradients. It replaces the exact plane rounded once (round 1's
start) and the exact gradient rounded once: the round-4 open start (106 of 1,746 rows) and s_gen_1's group step
(-88,852) were both this setup.

How it was found: two designed captures on the fork's software renderer (decomp `build/gs_model5_capture/
probe_stq6.py`, `probe_stq7.py`; kept in `build/fork_refs/pixels/b16/gscap20`, `gscap21`; test_gs_raster_reference
part J, all 223 tests bit-exact). Through probe 5's address texture S = cQ + R, c on the 1/16-texel grid and R a plane
growing about 1/8 ulp a pixel: each row's reading flips once, where the reference's S / Q crosses c, which pins the
reference's arithmetic at that pixel to about an eighth of a binary32 ulp. Probe 20 (Q planes full-mantissa and dyadic,
S equal at the vertices, flips near the first pixel, scissor-clipped starts) separated S's error from Q's and the
start from the stepping; probe 21 (top- and bottom-flat triangles in every submission order, the middle vertex on a
row and 1/16 off it) settled the sort, the tie and the half boundary. A numpy harness pinned each row's start
interval first, then the C model.

| Measure | Before (round 4) | After |
|---|---|---|
| all 906 conformance tests | 736 bit-exact, 432 colour values | 788, 52 (Z unchanged, 16,569) |
| p5_s / p5_q | 257 (s_gen_1 226) / 91 | 7 / 0 |
| GSCAP persp + level_class, p3_stq, p7, p8_class | 7, 3, 28, 3 | 0, 0, 2, 0 |
| p16_tri_q, p18, p19 (designed Q-equal) | 55, 31, 310 | 1 (tq4_1), 0, 0 |
| probe 20 (123 tests, 3,814 rows) / probe 21 (100 tests) | 607 rows off / not run | 0 / 0 |
| in game (`make test-gs-replay-residue`, 11 dumps) | 178 pixels | 28 |

In game per dump (round 4's in brackets): g42_l10 1500 2 (26), 1498 3 max 55 (15), g61_water 40 / 200 / 400 1 / 0 / 15
(3 / 2 / 20), g40_costume_close 2700 / 3400 2 / 3 (14 / 69), g73 2700 / 3500 0 / 2 (3 / 4), haze +6480 / +6500 0 / 0
(8 / 14). The pins and GS_EXACT 7 / 8.2 state them.

Mutations, each switched on in a scratch copy of the model and each failing test_gs_raster_reference (tests exact of
906 in brackets, or the probe part that fails): the start's sum rounded once (753), lanes from the start formula per
lane (756), the base always the top vertex (749), "y <= Ym" for the half (p21_mid 24 tests off), the tie base the
sort's middle vertex (p21_tie 16 off) or the right vertex of the pair (32 off), the sort tie by X ascending (p21_tie
8 off), factors as f32(1 / det) times the edges (690), the gradient rounded once from exact products (767). Also ruled
out with the harness: fused multiply-adds, the x term summed first, a left-edge walk, the left edge as the lower base.
The GPU path is unchanged: em_gs_gpu_pack still hands STQ triangles to the CPU model (test-gs-gpu PASS). Cost: four
binary32 divisions per STQ triangle instead of the double plane; nothing per pixel.

**Left, with the next step** (GS_EXACT.md 8.2 "Round 5"):
- 8 words in five Q-equal tests (p5_s s_s3_1, s_vhalf_1, s_v1000_1, s_c2_1; p16 tq4_1), single mid-row pixels where
  U moves 8 units of 2^-16 texel a pixel, so one unit of W0, a lane offset or the group step moves the flip an eighth
  of a pixel. Next: a flip probe in U itself (the affine rule's variable) to separate the three.
- In game: g42 1500 / 1498 and g61_water 40 (6 pixels) under fogged STQ tristrips (0x03C); next: read those
  triangles from the dumps (`gs_replay_residue.py -v`) and check each row against the rule. g61_water 400's 15 sit
  under refraction triangles sampling the copy buffer at TBP 0x2580, which already differs in 12 words (8.8's class);
  g40's 5 under copy fans (0x05D) and one line strip; g73 3500's 2 the known UV-strip coverage swap.
- 8.9 (STQ coordinates of 2^15 texel/16 and more): unchanged, not reached in game.

**Gates:** `make -j8 INC=1` zero warnings; check_no_disassembly clean; test-gs-raster-reference (quick 788 / 906 and
EM_TEST_FULL=1 1,019 / 1,158, 0 failures), test-gs-replay-residue (quick and EM_TEST_FULL=1, new pins),
test-gs-world, -swizzle, -display, -fog-conformance, -texture-reference, -memory-reference, -blocks-reference, -gpu,
test-dof-pass-reference, test-status-field-reference, test-ui-packet-reference, test-shadow-original-reference,
test-newgame-control PASS, before and after merging main. Two fork captures made (probes 20 and 21, the software
renderer 13 in their snapshots); no emulator left running.

## 61. Lane SOUND-8 (2026-12-07): the movie's sound prologue and epilogue (001F9B20, 001F9BF0), L09 item 10 closed

**Fixed: every movie now runs 00203350's sound prologue and epilogue (SOUND_SECOND_HALF.md 5 item 10).**
The original's movie player opens with 001FBC50 and 001F9B20 and ends, after its two closing vblank waits, with
001F9BF0: the stream voices freed (0011A470 for each voice 00119890 reports in state 4, 0x3F for each bit of the lanes'
voice masks), both cores' masters 0x3FFF (0x28) and effect mode 4 (0x15), then 001F9820 again (D_00282154..56 and
D_00275B2C cleared, four stream voices taken afresh). The port's movie path ran `em_sfx_stop_all` at the start and
nothing at the end, so after the AREA21 movie D_00275B2C stayed 57 (the original 0) for 359 ticks.
- *Translation.* 001F9B20, 001F9BF0 and the leaves the port lacked (0011A470, 0011A5C8, 00119810, plus 00119978 and
  0011A4D0) from the decomp's byte-matched C into `em_stream_lanes_original.c`; the voice records through two new
  workers (`em_sfx_voice_alloc_view` / `_set_alloc` after the New Game's registry load, the raw D_0027CCC0 view
  before it; the allocator wrapper keeps both views in step). `em_frontend.c` runs them where 00203350 does (the only
  movie path: the title's and the game task's movies alike). The IOP side gained 0x28 (MVOLL / MVOLR) and 0x15 (libsd
  sceSdSetEffectAttr with depths 0, then sceSdSetCoreAttr(core | 2, 1); Sony's libsd reference), the SPU2 stage the
  master change; the fork's SPU2 event log at g75's movie end shows the same writes (IOP_STREAM.md, SPU2_OUTPUT.md).
- *Proof.* `make test-movie-sound-reference` (new, about 1 s): the original instructions of 001F9BF0, 001F9B20 and
  their leaves against the native module, 104 cases over 4 RAM images (every command, the lanes, the records'
  +0x00 / +0x1A; a logical instead of arithmetic mask shift and an ignored voice state both fail it), plus 95 checks
  against g75's movie end captured with fork watch tables on both functions (decomp
  `build/sndpics/orig/g75_area20_area21/spu_ev_r1878_1884`, kept). test_iop_stream_reference covers 0x28 and 0x15.
- *The continuous run* (`watch_takes.py --check --root .../guided_play g01_title_newgame --snd-dump ... --iop-align`,
  the port at this lane): new original captures of every movie end the guided run plays (g01 262..270, g02
  17032..17040, g04 8546..8554 and 11096..11104, g05 2444..2452 and 14982..14990, g11 3174..3182, g13 5117..5125,
  each with `--watch-pc 0x001F9BF0`; decomp `build/sndpics/orig`, kept). At all nine movie ends (the eight and
  g75's) the original calls 001F9BF0 once, and the port's epilogue exchange equals the original's command for command
  (21 commands), as do the prologue's stream commands. The dump now keeps a movie tick's last exchanges with commands
  (`em_stream_live_exchange_tail`; compare_sound_ticks.py compares them).
- *The AREA21 arrival (g75), re-measured from the title with `--iop-align` (604,566 ticks, all on the recording).*
  Rows 1884..2484: only the allocator cursor differs (245 ticks from the load row 605901: the voices' places, item 8);
  D_00275B2C is equal on all 601 ticks (it differed on 359). Rows 1767..1884 (the movie and its approach): lanes,
  cues, clip, ring, voices, serial and cursor equal on all 118 ticks; only the movie tick's exchanges and the next
  row's differ (below). The run's tenth movie, the boot's attract movie (skipped), takes the same path and has no
  capture.

**Found, open (SOUND_SECOND_HALF.md 5 item 11): one field more after each movie.** In the original the movie's last
vblank arrives inside 00203350, 001F9BF0 runs and the main loop reaches its next top in the same field; the epilogue's
exchange follows that top. The port starts the next iteration on a new field, so the epilogue's exchange lands one
row early (before the top) and every later tick runs a field later relative to the movie's end; the commands are
equal. The fix belongs in `em_frame.c` (the step after a movie's end takes no new field) and moves the frame
comparisons keyed on post-movie fields, so it is left for the movie-timing owner. Measured beside it: from the
prologue's exchange to the epilogue's the port's movies are 11 to 23 fields shorter than the original's (g01 9,627 /
9,650, g02 4,740 / 4,751, g04 1,613 / 1,626 and 1,520 / 1,532, g05 764 / 775 and 1,788 / 1,800, g11 628 / 641, g13
733 / 746): about the movie wrapper's silent start and its muted tail, which the port's movie path does not play.

**Still not sent:** the movie wrapper's own commands while a movie plays (0x46..0x4E, and a 0x28 with zero masters six
fields before the end: the tail's mute; SPU2_OUTPUT.md). At two movie starts (g04 11098, g05 2446) the port keys a
sound's voices on and off in the prologue's exchange where the original re-sends key-offs of three held voices; the
pre-change build does the same (a run of port main), so it is the tracks' history (item 8), not this lane.

**Task 3, the key-on serial gap (SOUND_SECOND_HALF.md 5 item 8).** Whole-window captures of g04 rows 8546..11104
(AREA00) and g05 rows 2444..14990 (AREA02) against port dumps of the same rows from the title. Every step up of the gap
follows a same-exchange key-off the original took: g04's four (24 -> 29: 53575 +2, 53632, 53930, 53982) come 20 ticks
(80 for the pair) after the took cases at 53495, 53612, 53910 and 53962, the looped sound keying again after its
released voice; g05's one (64157) 20 ticks after 64137. The other took cases (one in g04, eight in g05) are sounds
that key nothing afterwards. No other case found. The only steps down are the two movie starts above (-2, -1).

**Tool (task 2).** `tools/capture_sound_original.py --watch-pc PC` (with `--watch-span NAME:ADDR:LEN` and
`--watch-reg NAME`) adds a fork watch table sampled each time the EE reaches PC, replacing lane SOUND-7's scratch copy.
The tool lives in the port repo (the brief named the decomp); it is committed here.

**Gates:** `make -j8 INC=1` zero warnings; check_no_disassembly clean; test-newgame-control, test-movie-sound-reference,
test-iop-stream, test-stream-lanes, test-spu2-voice, test-area11-sfx, test-startup-audio, test-replay-audio,
test-spu2-movie-route, -stream-voices, -sfx-voices, -core-gameplay, -output, test_sound_second_half_reference (quick)
PASS, before and after merging main. Fork captures as listed (all kept); no emulator left running.

## 62. Lane GS-MODEL round 6 (2026-12-07): the colour start, the edges and UV triangles from the binary32 setup; the in-game residue was not STQ

**The harness reads any field** (`tools/gs_replay_residue.py`): the compared buffer is the one the CRTC shows at stop
3 (DISPFB2's FBP and FBW), so AREA04's a04c field at FBP 0x38 is read where it is drawn (before, the tool read FBP 0
and reported 13,967 meaningless pixels for `h_a04c_gs`). FIN-SWEEP round 9's four dumps are pinned (section 58:
`orig/g16_boxes6148:6148`, `orig/g15_tendrils3238:3238`, `orig/g16_boxes6150:6150`, `orig/h_a04c_gs:2250`): with
round 4's model they give section 58's 4 (max 27) / 15 / 12 / 4 pixels exactly, and round 5's binary32 setup had
already taken all four to 0 (section 58 measured before that merge), the 27-level texel (PRIM 0x03C #565) included.
Quick mode now runs g42_l10b 1498, g61_water 400 and h_a04c_gs 2250 (about 1 s).

**The in-game pixels were not STQ texels.** Each pixel read with `-v`, then a scratch replay of the dump that moves
one quantity of the last writer at that pixel (U16 / V16, the 8.7 colour or fog weight, or the pixel left out) or
perturbs the field before a copy, and looks for the change that makes the dump exact (GS_EXACT.md 8.2 "Round 6"):
five were the Gouraud colour start one 1/128 off (g42 1500's two, g42b 1498's (274, 106), g61_water 40's one,
g61_water 400's (317, 112) cluster through the copy buffer), one an edge (g42b 1498's 55-level (223, 75) lies exactly
on a long left edge below the middle vertex; the reference leaves it out and starts the row at 224, which also moves
(253, 75)), g73 3500's two were UV strips, and g61_water 400's other 10 a Z start (below). Three rules follow, all
from round 5's binary32 setup (sorted vertices, factors over a binary32 determinant, the per-half base):

- **The colour and fog weight's row start** (GS_EXACT.md 3.2): V7 = floor(128 * f32 row start) instead of the exact
  plane; the block step and lanes unchanged. Closes 8.3 (GSCAP `gouraud_rand_3`, `gouraud_strip`'s starts, p8_gif
  `pk_junk_adc_ad_nop`) and, with the fog weight, p7_lvl `ct32_3` and `small_3` (task item 5's two values).
- **The edges** (GS_EXACT.md 3.1): each edge's x in binary32 from its slope f32(dx / dy); above the middle vertex
  from the top vertex, from the middle vertex's Y on the long edge restarted from its binary32 value there. Closes
  8.4 (p4_misc `cov_nd_0`, `cov_nd_2`), GSCAP `gouraud_strip`'s coverage and `z_range16`.
- **UV triangles** (FST 1, GS_EXACT.md 4.7) take the affine rule of the Q-equal STQ triangles (16.16 U, V in groups of
  four) over u = U / 16. Closes 8.7 (24 values in five tests) and g73 3500's "coverage swap" (max 171).

Each was scored first in a scratch copy of the model switched by an environment variable over the 906 tests and
the 15 dumps (the conformance captures are the recorded register writes), then written into the model; each part
is mutation-checked (GS_EXACT.md 3.1, 3.2, 4.7 list the mutations and which tests kill them). Not separated by any
data: the colour's block step from the binary32 gradient, the top half's edges evaluated exactly, U's gradient
rounded once from the exact one.

| Measure | Before (round 5) | After |
|---|---|---|
| conformance, 906 tests | 788 bit-exact, 52 colour values, 16,569 Z | 803, 9, 16,568 |
| with the repeat capture (EM_TEST_FULL=1), 1,158 tests | 1,019 | 1,038 |
| designed STQ sets (p16, p18-p21) | 1 word (p16 `tq4_1`) | 0 |
| new designed captures: probe 22 (125 affine), probe 23 (400 coverage) | - | 0 / 0 |
| in game, the 11 dumps of round 5 | 28 pixels | 10 |
| FIN-SWEEP round 9's four dumps (new pins) | (35 with round 4's model) 0 | 0 |
| g42_l10 1500 / g42_l10b 1498 / g61_water 40 / 400 | 2 / 3 (max 55) / 1 / 15 | 0 / 0 / 0 / 10 |
| g40_costume_close 2700 / 3400, g73 3500 | 2 / 3, 2 (max 171) | 0 / 0, 0 |

**g61_water 400 is not the copy buffer (task item 4).** The copy at TBP 0x2580 is made twice in the field (UV sprites
0x116, #10791 and #12726); the refraction triangles (0x01C) sample #10791's copy, and the final copy's 12 differing
words are #12726's copy of the differing field, a consequence. The cause: field pixel (264, 5) before #10791, where
the reference draws a sliver with a far vertex (#2242, PRIM 0x03B, a vertex at (2296, -1914), Z 938,209) whose Z
there is 17,734 against the model's 17,706.9, so it passes GEQUAL over #1906 (17,715) where the model's fails (leaving
#1906 out at that one pixel makes the 10 exact). GS_EXACT.md 8.1's Z start; the binary32 setup applied to Z gives +75
there and breaks p4_z, so it stays open (next: 8.1's designed capture, with a far-vertex sliver).

**Model and GPU.** `tri_edges` / `tri_span` (coverage), `col_setup` / `col_start128` (colour, fog) and `uv_affine`
(UV triangles) in em_gs_raster.c, used by draw_triangle and the specialized sp_tri alike; the exact-plane row start
and the UV planes are gone. The GPU packer takes its row spans and colour starts from the same functions; it now
hands UV triangles to the CPU model as it does STQ triangles (GS_GPU_DESIGN.md 18.2). Cost: a few binary32 operations
per row instead of a 128-bit division per attribute; four binary32 divisions per Gouraud or fogged triangle.

**The five Q-equal tests (task item 3): the half texel comes off first** (GS_EXACT.md 4.5). All 8 words sat where U
is just above 256 and the reference read W one unit lower: the affine rule's row start takes h (1/2 bilinear) off the
base vertex's value before its binary32 sums, so they round at the magnitude of U - h, not U's (W0 = trunc(f32(f32(
f32(UB - h) + y term) + x term) 2^16) instead of trunc((f32 start - h) 2^16)). p5_s's four and p16 `tq4_1` exact,
nothing else changes (906: 799 -> 803; 1,158: 1,034 -> 1,038). Then the flip probe in U, designed and captured after
the rule (probe 22, decomp `build/gs_model6_capture/probe_aff.py`, kept in `build/fork_refs/pixels/b16/gscap22`,
test part J; software renderer, the fork's own session): 125 affine triangles whose U crosses a step along a slanted
line at 0.2 .. 6 units of 2^-16 texel a pixel, so each row's flip names W to a unit; U - 1/2 just below 128 / 256 /
512 with U above (p22_pow), dU/dx a binary32 whose f32(3 dU/dx) rounds across a unit (p22_lane), general ones
(p22_gen). All exact with the rule; as C mutations, round 5's start fails 529 rows in 39 tests, h off after the y term
352 rows, the x term first 22, the lane offsets from the exact 3 dU/dx (no binary32 product) 50 rows in 19 tests, lanes
floored 47 / rounded 37 rows, the group step 4 trunc(dU/dx 2^16) 1,096 rows; W0 floored ties here and fails
GSCAP `persp_0`. So W0, the lane offsets and the group step are each pinned. Not separated: h off every vertex value
before the setup (differs only for U below about 2^-8).

**g40_costume_close 2700's last pixel was the short edge** (GS_EXACT.md 3.1). (13, 195), max 4, sits under three
additive STQ sprites (0x056) that add the same in both; the base below them differs because a fogged STQ triangle
(#10075, PRIM 0x03C) draws it in the model and not in the reference (leaving that one pixel out makes the dump exact;
no texel or colour move does). Its short edge below the middle vertex has slope 1/11 and passes exactly through
(13, 195): from the middle vertex's own x the binary32 edge is 13.0 (drawn), from the top short edge's binary32 value at
the middle vertex's Y (12.562502, as the long edge restarts) 13.000002 (not drawn). The rule: the short edge restarts
too. Probe 23, designed and captured after it (decomp `build/gs_model6_capture/probe_cov.py`, kept in
`build/fork_refs/pixels/b16/gscap23`, test part K): 400 flat triangles whose short edge passes through a pixel
centre, 280 placed where the two starts differ: the restart draws all exactly; the old start misses 889 pixels in all
280; the restart value rounded once (fused multiply-add) 158 in 56. Nothing else moves (906 tests, 14 other dumps).

**Left, with the next step:** g61_water 400's 10 (the Z start above, GS_EXACT.md 8.1: f32 setups from every base and
vertex order, double sums and fixed-point gradients were scored at that pixel and none gives the reference's +27; a
designed capture of far-vertex slivers is the next step), the Gouraud lines (8.5, 9 values; a binary32 line attribute
tried, lines_y 4 -> 3 only), the conformance Z starts (8.1).

## 59. Lane FIN-CAPS round 10 (2026-12-07): the EFU's ERLENG was a port defect (L15's grid), K3's leftovers are the comparison

**How.** The port's GS stream of L15's first haze field (kick 6582 = fc_l15b's r6480, `find_compare.py --gs-stream 6582:1`
on the private poke build, which also printed the grid program's dmem 0x200..0x207 at every change) against the original's
field 0 (`s1.gs.zst`), primitives paired by index (28,751 each) and the grid's vertices keyed by their XY. A scratch Python
kernel of 001E1E60's grid program on the port's upload, with the EFU's ERLENG under several rules, against both streams.
K3: a scout of fc_k3e (`CREATURES_SCOUT`, its pad equal to the kept capture's) with `CREATURES_WATCHW` over D_002655A0's 24
words and `CREATURES_RANDLOG=1`; the port with `--frames --status-bg` (an image of those words at control) and `--rand-trace`,
the poke build's per-row background state (`bgs` / `bgb`) against the original's logged words.

| Item | Result |
|---|---|
| L15 grid (001E1E60, TEX0 0x30C0) | inputs equal; **the EFU's ERLENG differed: fixed** (below). The original's ST is reproduced on 1,024 of 1,024 vertices in each of r6480 / r6500 / r6520 |
| L15 copy-buffer triangles | the shadow silhouette's proxy mesh (001D9EE0); a list-order difference from the asset's triangle winding, no pixel effect; not changed (below) |
| K3 count-up health | the port's trace reports the counted D_00810858 (`em_status_runtime_counted_health`, `em_status_pages_live_counted_health`): fc_k3e's health equal on 3999 / 3999 ticks |
| K3 rand() windows | the status-page module loads' frames (host-speed disc in the port): comparison, not a port bug |

**The ERLENG rule.** The grid's d = VF28 x + VF29 y + VF30 zoom, P = ERLENG(d), ST = VF27 + (d P) VF26. With the port's
own upload (the camera is fixed at the stand: dmem unchanged from counter 8135) the old model (1 / sqrt over exact double
squares, truncated) gives the port's stream exactly and the original's on 224 of 1,024 vertices (ST 1..12 ulps off on the
rest: 4,479 vertex records). The rule 1 / sqrt((x*x + y*y) + z*z) with the three products and two sums by the VU lane rule
(truncated, in that order), the root as VSQRT (truncated) and the reciprocal as VDIV (truncated) gives the original's on all
1,024, in all three fields. Alternatives, for the record: sum order x + (y + z) 972, (x + z) + y 950, a round-to-nearest
reciprocal 572, a round-to-nearest root 609, the float sum then a double 1 / sqrt 588. The port's `emvup_erleng`
(em_vu1_page_programs.h: the grid, streak, floor and ripple programs) now computes it with the programs' own lane
operations (the host path inside its FP environment, the model path on em_ee_float.h); `tools/chain_page_model.py` and
`tools/test_background_reference.py` use the same rule. A zero sum stays not established (drop or fault as before; a
vector whose squares all flush now counts as zero). Measured on the fork, as every float rule of the port is.
Tests: test-background-reference, test-chain-page-reference, test-vu-page-host-differential, test-level2-floor-vu-reference,
test-area00-surface-vu-reference, test-grid-water-reference, test-level2-dynamic-vu-reference, test-level2-kind6-vu-reference,
test-static-world-draw-reference, test-vu-host-lanes, test-chain-page-gpu, test-gs-world PASS; test-chain-page (an
assertion at chain_page_test.c:426) and test-static-world-gpu (a link error, em_data_root_kind) fail the same without
this change.

**The copy-buffer triangles.** FBP 0x12C, TEST 0x3000D, PRIM 0x004, RGBA 0xFFFFFF80: the three silhouettes of the frame
(294 + 294 + 394 = 982 triangles, the same in both lists). The original kicks the proxy mesh's strips through the object
kernel (one strip, each triangle the last three vertices); the port draws the EMDL's index triangles one PRIM each
(`gsw_silhouette`), and the decomp's `export_native.py` stores a strip's triangle at an odd vertex count with its first
two vertices swapped (its winding normalisation), hence 464 triangles with the same vertices in another order. The GS
model's triangle setup (em_gs_raster.c draw_triangle: the area sign normalises the edges and planes, the top vertex is
chosen by position) does not depend on the order, so nothing drawn differs. To make the list equal: export the shadow
proxies (export_shadow_proxy.py through export_native.py, and the native builder's `step_shadow_proxy`) in strip order,
then re-export them; not done this round.

**K3's rand() windows.** In fc_k3e the background D_002655A0 (0020A7A0) steps on every status frame in both, except while
0020CDC0's phase 3 waits for a page module (t[2] 1: 001FF080(0, sel), then D_00275BD8 == 0): the original's gaps are +2627..+2650
(the ITEM page, 22 frames) and +2689..+2711 (21), the port's 13 and 12. The port's screen-module reads are answered at host
speed (CLAUDE.md "the disc drive answers at host speed (loads, module loads ...)"); with `--drive` the gaps are the same,
because the switch's MEASURED table (em_module_loader.c) has no rows for these modules. So the port's background is 18 steps
ahead after the second load and its layer-1 pulse (one rand() call) fires at +2751 against the original's +2769, and again
+3113 against +3131. Not a port defect under the Original profile. Comparison-only next step: the page modules' reads in the
drive switch's table (or a drive replay of this capture).

**The whole guided chain** (port code changed): `watch_takes.py --check --root ../extermination-decomp/build/guided_play
g01_title_newgame` on 37565edd: segments 1463 / 1463 exact, 676,358 of 676,358 ticks.

**Not reached this round:** K7, K17, K20, K23 (section 42's next steps; K17's constructed design in section 53), K24's status
variant (two position writes, or a ledge in AREA19 sub 1's collision), K13 (section 51's 31).

**Library lessons.** (1) An emulator's EFU (ERLENG) is the VU's own float pipeline: products and sums truncated in a fixed
order, a truncated root and a truncated reciprocal, not an exact 1 / sqrt; fit it on a kernel whose inputs you control
and whose output lands in a GS stream (texture coordinates are a good witness: they carry every bit). (2) A per-page
animation that pauses while a module loads makes rand() windows that look like logic differences; check the module-load
frames (disc policy) before tracing callers.

## 63. Lane FIN-SWEEP round 10 (2026-12-07): the HEALING clock was the pairing, the held face's row 2180 is exact, g73:3500, the open-item audit

**The HEALING clock (STATUS_FIELD.md 3i): closed, no port difference.** In a second worktree with
`tools/finb_poke.patch` (never committed), the latched chain `guided_chain.py g16 --until g66` with
`FINB_POKES=c32330:pend_inf:60`. Two corrections to round 9's plan:
- The rand() words are needed, and they must be the constructed capture's. Without EM_START_AT_RANDS the
  chain parts from the takes in g60 (row 274's hit; the card's first frame already draws differently), so the
  per-frame words are not optional here (round 9's lesson applies to cards whose own stream is already the
  original's, as a04c_00's). With the take's words, the latched g66 parts from the latched capture at row 4
  (the player turns by pi/8, takes hits and dies at row 1312): the take's words are the unlatched run's, and
  from the write the original draws its own stream (FIN-B2's rule). New `tools/finb_chain_rands.py` copies the
  chain's words with g66's rows taken from decomp `build/fork_refs/finb/c04_cure_latched` (row r = the
  capture's tick with the take's first counter + r; it refuses a file whose rows before the write differ).
  With them every g66 row (3259) equals the capture's position, health and infection. `c32330` is g66 row 2 in
  today's chain, which starts with the title's dwell one tick longer (section 35's counter is unchanged).
- The pairing: port counter = original counter - 520164 in g66. The port's UI+0x20 runs 1 after c35096 up to
  33 after c35128, one per frame (a scratch per-frame print); the original holds 33 at loop top 2801, the start
  of c35129: equal. Section 50's 32 / 34 / 35 / 36 were the same series; round 2's "3 clock steps" paired
  c35133 with row 2800, four frames late.
The fields, against the plain latched capture `c04_cure_latched` (row 2800; no background or clock write):
`--gs-dump c35128,c35129,c35130,c35131` (the whole chain with the GS model drawing took 536 s; nothing faster
was needed): c35128 equals s1 / s2 at FBP 0, **c35129 (row 2800's list) equals s2 at FBP 0x38**, c35130 equals
s3 at FBP 0, each 0 of 114,688 pixels. The constructed captures `c04_heal_bg35131_*` are no longer evidence
(kept).

**The held face's row 2180: closed, 0 pixels.** h_a04c_gs's dump of row 2180 begins with the field's clear
sprite (its field 0 is whole; round 9's 22,210 / 22,223 were counts of different things). New job
`h_a04c_gs2179` (find_capture.py, the dump of row 2179; decomp `build/fork_refs/find/h_a04c_gs2179`,
`build/gspics/orig/h_a04c_gs2179`, kept; 2,184 ticks from control all equal in the port). The port's own run
(`find_compare.py h_a04c_gs2179 --field 0 --env EM_GS_DUMP_AT=2180,2181`): f2180 (FBP 0) and f2181 (FBP 0x38)
are each **0 pixels** off the fork's finished buffers (r2179 s3 FBP 0, r2180 s3 FBP 0x38). Round 9's 30 pixels
were before section 60's binary32 setup. For these job dumps the fork's dump from loop top R + 1 pairs with the
port's frame R + 1 (section 56; the find jobs run at shift 0), not R + 2 as the chains' (section 50). (These two
dumps replayed from their stop-1 memory are not the finished buffers, about 61,000 pixels apart, max 11: the
stop-1 memory is not the stream's start there; the port-against-fork comparison does not need the replay.)

**g73:3500's glyph cell: closed, the comparison (the card start), not the port.** New capture decomp
`build/gspics/orig/g73_slot1_hist` (capture_gs_original.py `--ram`, rows 0 / 1500 / 3000 / 3500, kept) against the
port's render-context slot-1 buffers 0x358700 and 0x3EDE60 (2 x 0x95760 bytes) at chain g20's f3499..f3501 (a
scratch dump beside EM_GS_DUMP_AT in the private worktree, never committed). The original's two buffers are full
to their ends (about 410 glyph uploads each, a frame building about 44): leftovers of frames with far more 2D
packets. The byte upload 7 leaves unwritten and the text line samples (row 20, texels 6 / 7: 0x9D, the third byte
of the word 0x9D422250) is part of a sprite packet with TEX0 0x200453A59D422250, the EVENT page's background
texture (em_status_pages_item.c EV_BG), and **the 16 bytes at that address are the same at rows 0, 1500, 3000
and 3500 in both buffers**: they were written before g73's first row, in the history before the card's save
point. 752 copies of that TEX0 word lie in the buffers at row 0, none in the port's: the port's g73 starts
from card g73's LOAD GAME, whose slot-1 history is the port's own boot, title and load. In g73 the glyph uploads
land 16 bytes later from row 3000 on (0x358770 against 0x358760), so the unwritten rows read another phase of
the same old bytes. Nothing in g73 wrote them at the four samples, so no g73 frame of the port can differ there; a run that carries
the history (the title chain) would need the EVENT page's packets at those addresses from the earlier frame that
left them; the port's status pages are built into the same slot-1 buffers by the translated page builders
(em_status_gs_page's slot-1 window), so the class is the card start's, as AREA18's pages below. Closed for L10.

**AREA18's GS pages 0x1CC..0x1E3: closed, the same class.** AREA14's textures the original keeps there are
leftovers of the earlier area, sampled by no primitive (section 41, round 3); chain g18 starts from card g41's
LOAD GAME. Not a picture difference.

**What L10 holds now:** GS-model residue only (lane GS-MODEL-6: GS_EXACT.md section 8, section 60's list).

**The open-item audit (item 4).** Rows and items with no owner, or an owner that is not running, with a proposed
next step:
- K4 (sights): night vision in a dark room and the pixels of the four other sights; the behaviour is equal (section
  42), the pictures were never captured. Next: a FIN-CAPS job with GS rows (find_capture `gs` / `gs_dump`) at an R2
  frame per sight from the fc_k4s cards, then this section's split. Owner proposed: FIN-CAPS.
- K13 / L07: 31 rooms (section 51's list). Owner in the row: "user or a later lane"; proposed FIN-CAPS, a batch
  per round as sections 45 / 46 / 51.
- K24: the fire contact under a status 0021BB00 answers 1; section 55's next step (two writes, or a ledge).
  Proposed FIN-CAPS.
- L15's last item: the shadow proxy exported in strip order (export_native.py and the native builder's step, then a
  re-export; no pixel effect: the triangle setup is order-independent). No owner; proposed the native-assets lane
  (an exporter change must be mirrored natively, CLAUDE.md "Build").
- K3's comparison-only next step (section 59): the status-page module reads in the drive switch's measured table or
  a drive replay. No owner; proposed SOUND / the drive-replay maintainer (it is a comparison aid, not port work).
- L09 item 5.10 (001F9BF0 at a movie's end): owned (SOUND, after the runs). K7, K17, K20, K23: the user's
  (marked). R09, R11: user decisions; R10: Enhanced, later.
No other open row lacks an owner.

**Port bugs:** none found this round. **No port code changed** (the slot-1 dump and the per-frame clock print were
scratch in the private worktree).

**Tools.** `tools/finb_chain_rands.py` (new: a chain's words file with one take's rows from a FIN-B constructed
capture); find_capture.py job `h_a04c_gs2179`. No environment variable; no exporter.

**Library lessons.** (1) A constructed capture that writes memory draws its own rand() stream from the first write:
a port run that makes the same write must take the capture's words, not the take's (the take is the unconstructed
run); with the take's words the run parts within a few frames and looks like a port defect. (2) Leftover bytes in
a reused packet buffer: before calling such a pixel a port difference, read the original's buffer at the card's
first row; bytes already there come from before the start point, so a card-started comparison cannot have them.
(3) Pair a page's frames by an observable that steps once per frame (here the status clock), not by a remembered
offset: the "3 clock steps" were a four-frame pairing error.

**Gates:** main merged (8b70b31f); `make -j8 INC=1` zero warnings; check_no_disassembly clean; test-newgame-control
PASS (no port code changed, so no module's targets apply). Emulator: two fork captures under the run lock
(h_a04c_gs2179 573 s, g73_slot1_hist), sessions closed by the tools; none left running.

## 64. Lane FIN-CAPS round 11 (2026-12-07): K24's status variant (the hard landing) and K17's jump aside reached (constructed), K23's cannon, 16 K13 rooms

**How.** As sections 42..59 (`creatures_capture.py` jobs, `find_compare.py`; captures kept in decomp
`build/fork_refs/fincaps/<job>/`). The port side of a constructed job runs the private FINB_POKES build
(`tools/finb_poke.patch` over a scratch copy of the branch; never committed into src/). New in `creatures_capture.py`:
the route steps `lead` (K17, below) and `shootat` (the `shoot` step on the live record of a behaviour nearest a point:
a lock writer's seal from the world graph), and a policy's closed-loop writes (`policy.pokes`, written before the step
like `pokes` and listed in capture.json's `writes`; `find_compare.py` replays that list for a job with `dynpokes`).
Scouting first in the port: the poke build's scratch copy also wrote the player's +6, +0xF, +0x1F0 and +0xD into its
reload trace, so a write's effect was found in the port (11 s a run) before the one emulator run.

| Job (card) | Ticks | Result |
|---|---:|---|
| fc_k24v_a19d00_fall2 (a19d_00, two writes) | 1499 | the player written 62 units up beside the fire [39] at +845 (885.5, 432, 918.5): the fall (+5 5, +0x1F0 0x0B) and at +905 0017C580's hard landing (+4 1 +5 8 +6 3, +0x1F0 0x0F, 5 damage: health 67 -> 62); at +920 x alone written over the fire (865.5): **no contact effect for 108 ticks** while the landing lasts (0021BB00 answers 1: +0xF stays 0, no knock-back, the fire's +0x204 unset); at +1028 the landing ends (+0x1F0 0) and the contact 0x823CA0 fires (+0xF 0xC, knock-back 0x3E, health 62 -> 60), again at +1125 (58). **All 1499 ticks equal** in the port (`--poke-shift 2`; the two position samples on the writes' own frames, as section 55) |

**K24's status variant: closed (constructed).** The fall itself is no status: it is +0x1F0 0x0B (00179680), which 0021BB00
answers 0 for, so sections 53 / 55's falls into the fire burned at once. The kinds 0021BB00 answers 1 for are the
ledge, hang and ladder kinds and 0x0F outside the jump / landing sub-states (1, 8, 2 / 4 / 5); 0017C580 (the landing)
writes 0x0F with +6 = 3 for a drop of 50 units or more that is not a gait-3 landing facing the stick (+6 = 1 below
-104, the fatal one; 0xA for an infected player; 2 / 4 / 5 the excluded ones). So a hard landing beside the fire and a
write of x over it puts the player in the fire's volume in that kind: 0x823CA0 calls nothing until the landing's clip
ends. Equal on both sides, including the two burns after it. Played (no write) the same would need a 50-unit drop
next to the fire; AREA19 sub 1 has none there (section 53).

**K17 (00144C20, the heavy beast's jump aside): closed (constructed).** Section 53's design, built as the route step `lead`:
from card g43 the player stands until a beast stalks (001429D0, +5 2 step 2) within 60; then every tick his x / z are
written 29 units ahead of it on its heading +0xC4 (outside the 27-unit test where a standing player makes it charge)
while a full stick along that heading turns him and brings the gait byte D_0081050C up, and from gait 3 on 12 units
ahead (inside its 15-unit test and its 45-degree cone, his heading its heading). Each write is the policy's, in
capture.json (find_compare replays the list: `dynpokes`).

| Job (card) | Ticks | Result |
|---|---:|---|
| fc_k17_g43_lead (g43, 29 x 4 writes) | 2399 | [17] stalks at +468, the lead from +478 (59.4 away), gait 3 at +506: **[17] takes behaviour 7 at +507, 00144C20's steps 0 .. 3** (+507, +508, +528, +549), back to the stalk at +587, then its other states ([16] and [17]: the stalk, the charge +5 6, +5 3) and the player's later hits (+4 2 +5 0x10 at +1069 ..). **All 2399 ticks equal** in the port (`--poke-shift 2`, the job's `shift` 0): health, the player, rand(), the camera block and eye, both beasts' +4 / +5 / +6, HP, position and +0x1F0 .. +0x26F; 29 position samples differ, the writes' own frames (as section 55) |

So the conditions of section 31 were right, and the hard part for a player was only the geometry (keeping a gait-3
run inside 15 units ahead of the beast on its line); the original's 00144C20 and the port's translation agree on it.
The port's run with the same writes takes the jump at counter 2154 (+507), steps 1 / 2 / 3 on the same ticks.

**K13: 16 more of section 51's 31 destinations.** The first rows are played; where a walk stopped at a wall, a second job places the
player at the door's own spawn point (the room move entry on his side; a door's spawn point is where the game puts a
player who comes through it) with one write, and where the door is locked writes its lock byte (D_00810841.., read by
001BB860 / 001BC350 on every Use, so a write after the load is what a player's earlier seal or switch leaves).

| Job (card) | Ticks | Result |
|---|---:|---|
| fc_k13x_a0001_door1 (a00_01) | 1499 | AREA00 sub 0 hinged id 1 (pool [103]): entry 0 -> **1** (+278) -> **2** (+699); **all equal** |
| fc_k13y_a0806_door6 (a08_06) | 1499 | AREA08 sub 3 hinged id 6 (pool [16]): entry 2 -> **1** (+252) -> 2 (+715); **all equal** |
| fc_k13z_a0400_door6 (a04_00) | 1799 | AREA04 sub 0 hinged id 6: the walk east stopped at (465.7, 354.7) (a wall; the infected player's seizures +5 0xB / 0xC); no seal hit, no room move (kept) |
| fc_k13aa_a03b05_door3 (a03b_05) | 1799 | AREA03 sub 1 hinged id 3: the walk stopped at (560.4, 710.5) (entry 2's room); no seal hit (kept) |
| fc_k13ab_a03b02_door3 (a03b_02) | 1799 | AREA03 sub 1 hinged id 3 (pool [45]) from the door's e4 side: the new `shootat` step on the seal 001581A0 (pool [44] at (604.2, 32.7, 772.6)): hit at +173, D_00810844 0 -> 8 (the lock bit 3, as a player opens it); then the door: entry 0 -> **5** (+491) -> **4** (+912); **all equal** (played, no write) |
| fc_k13ac_a0400_door6 (a04_00) | 1799 | AREA04 sub 0 hinged id 6 by the north: the walk east stopped at (465.9, 371.2) (the same wall at x 466); no room move; all equal (kept) |
| fc_k13ad_g56_door4 (g56) | 2399 | AREA19 sub 0 hinged id 4 from g56 (the same floor, y 265): the walk stopped at (1009.8, 865.4); no room move; all equal (kept) |
| fc_k13ah_a0001_slider4 (a00_01; lock 0x10, placed at e12) | 1499 | AREA00 sub 0 entry 0 -> **11** (+244); there the player falls through to his death (+4 6) and the game over; equal to +778, where the two sides part in the game-over load (rand after health 0, the host-speed disc class of section 53; `--drive` the same) |
| fc_k13ai_k0101_slider4 (k01_01; placed) | 1499 | AREA00 sub 2: entry 0 -> **11** (+244) -> **12** (+674); **all equal** |
| fc_k13ae_g60_door1 (g60; placed) | 1499 | AREA06 sub 1: entry 0 -> **2** (+268) -> **1** (+687); **all equal** |
| fc_k13af_g56_slider0 (g56; placed, the lock bit already set on the card) | 1499 | AREA19 sub 0: entry 0 -> **5** (+244) -> **6** (+677); **all equal** |
| fc_k13aj_a0400_door6 (a04_00; lock 0x40, placed) | 1499 | AREA04 sub 0: entry 0 -> **12** (+245) -> **11** (+752); **all equal** |
| fc_k13ak_a04e01_door6 (a04e_01; lock 0xED, placed) | 1499 | AREA04 sub 1: entry 8 -> **12** (+245) -> **11** (+709); **all equal** |
| fc_k13al_g56_door4 (g56; placed at e3, fc_k13ad's walk having stopped short) | 1499 | AREA19 sub 0: entry 0 -> **4** (+250) -> **3** (+714); **all equal** |
| fc_k13am_a1902_door5 (a19_02; placed at e8) | 1499 | AREA19 sub 0 hinged id 5 (no gate in the world graph): the player walks in place at the door's front from +74 and is hurt at +912 and +1236 (section 51's creatures there); no room move; all equal (kept) |

**K13 left (15 of section 51's 31):** AREA00 sub 0 entries 6, 7, 12, sub 1 entry 0; AREA04 sub 0 entry 7, sub 1 entry 5;
AREA08 sub 0 entries 6, 7; AREA19 sub 0 entries 1, 7, 12, sub 1 entry 6; AREA21 entries 1, 2, 4. AREA19 sub 0 entry 12
and sub 1 entry 6 are the lift rides of section 51; entry 7 is door id 5 above (blocked at its front: the next try is the
e7 side or the creatures [131] / [132] removed first). The rest take the same recipe (the door's spawn point, its lock
byte where gated), one emulator run each.

**K23's cannon: closed (placed).** In AREA21 the frame machine's 00160220 calls 001AAC00, which hands objects of subtype
0x4A to 001AA8D0: the seat test is the player's y within 3 of the cannon's and his x / z within 3.5 of (cannon x +- 13,
cannon z); a pass returns 2 / 3, and Use there gives +0x1F0 0x39 (the mount). The cannon itself is 0x828700 (decomp
func_overlay_AREA21_008286C0; the port's `src/game/em_area21_overlay_cannon.c`).

| Job (card) | Ticks | Result |
|---|---:|---|
| fc_k23c_g77_cannon (g77; placed beside the cannon, then a `face` step) | 2399 | the turn walked the player off the cannon's platform: he fell to y -9.5 and drowned (kept) |
| fc_k23d_g77_cannon (g77; placed on the seat point (113, 63, 69), no turn) | 2399 | Use at +91: the player +5 0x23, +0x1F0 0x39; the cannon (pool [55] on this card) +5 1 at +91, +6 1 at +152; then **12 volleys** (+7 1 -> 2 -> 3 -> 4 -> 0: both barrels, 0x828E80's shells) from +223 to +1008, and the stick's turns (the aim step +0x224 rising and clamping, 0x829310); **all 2399 ticks equal** in the port: the player, rand(), the area bytes and the cannon's record (states, position and its work block +0x1F0 .. +0x22F) on every tick the port's trace lists it (all but one) |

The other K23 part (a round or a shell in the last frame of the first form's sink, so the sink ends in 001504D0) stays
open: a one-frame window (section 30). A constructed form would time a cannon volley from this seat on the form's sink;
the shell's flight time from the barrel and the sink's frame count are the two numbers to read first.

**K20 (the large creature's fall 0012FA50): not reached; its condition read.** 001328D0 (the creature's collision probe)
switches it to state 4 only when none of four downward probes (D_00244FE0's offsets, a 15-unit ray each) finds a floor,
the floor under its centre (001B2F70) is 10 or more below it and its vertical speed is below -0.5: the creature must
walk off an edge with no floor within the probes' reach, not only 10 units down. The 10-unit step in front of AREA19 sub
1's door id 8 (section 42) is too shallow for that. A constructed form would write the creature's record over a drop
(the port's poke build has no pool-record field yet: em_actor_pool keeps translated records, so a write needs each
behaviour's position storage). Not done this round.

**K7: unchanged but K17.** The hits on a ladder / while hanging: 0021C440 clears a pending hit while 0021BB00 answers 1
(the ladder and hang kinds) unless the request is 7 (a blast), and the only +5 4 entry is a blast (request 7) during
action 0x17; the +5 5 / 6 entries are elsewhere (not traced). They stay oracle-proven (L02); a capture needs a blast on a
hanging or climbing player. The tower-top fall is FIN-B's l02_fall150 (constructed, section 10).

**Port defects: none found this round** (no src/ change): every capture above is equal in the port or parts only where
a known class says (AREA00's game-over load, host-speed disc).

**Not reached this round:** K20 (condition above), K7's hits on a ladder / while hanging (a blast on a hanging player),
K23's sink-frame shot, K13's 15. Item 5 of the brief (the shadow proxy's strip order, the status page's module reads) and
K4 moved to lane FIN-SWEEP-11.

**Lessons (for the library).** (1) A rare AI branch that some 60 scripted plays missed was reached by a closed-loop write:
the capture policy computes the player's position each tick from the creature's live record and logs every write, so
the port replays the same list. (2) Scout a write's effect in the port first (an 11-second run with extra trace fields),
then spend one emulator run. (3) A door's own spawn point is a clean placement for reaching a room, and a lock byte the
door reads on every Use can be written after the load. (4) Before designing a status test, read which state byte the
event really sets: the "fall" was not the status, the landing was.

## 65. Lane FIN-SWEEP round 11 (2026-12-07): the sights' pixels, the shadow proxies in strip order, K3's module loads timed

**K4: the four other sights' pixels.** New creatures_capture.py jobs `fc_k4g_sight_{night,delta,interceptor,missile}`:
the fc_k4s route (R2 and the shots) from the sight cards, GS rows 100 / 170 / 297 with the GIF stream (`gsdump`), the
software renderer 13 for these jobs only (decomp `build/fork_refs/fincaps/fc_k4g_*` and `build/gspics/orig/fc_k4g_*`,
kept). The port from the same cards and pad: 302 ticks equal in each (find_compare.py; `--field 0` puts the port on the
capture's field relation). For these find-style jobs the fork's dump from loop top R + 1 pairs with port frame R + 1
(section 63).

| Sight | the GS model replaying the original's stream vs the fork's buffer | the port's fields vs the fork's |
|---|---|---|
| missile launcher | 0 / 0 / 0 pixels | **0 pixels** at all three rows (frames R .. R + 2 against stops s1..s3, the shot frame included; again after the merge) |
| night vision | 0 / 0 / 0 | 105..122 (r100, r170), about 1,100 (r297); overlay equal |
| DELTA auto sight | 0 / 0 / 0 | 219..343, about 1,400; overlay equal |
| interceptor unit | 0 / 0 / 0 (2 / 2 / 0, max 1, before GS-MODEL-6's merge 37d843f2) | 218..340, about 2,700; overlay equal |

(The three's port numbers were measured before the merge.) Where the three differ: the scene's glows (the bed device's green lights, a red light) under the copy passes. The
port's own GS stream (EM_GS_STREAM_DIR) against the original's field-0 list: primitive for primitive the same content
(night vision 6,233 of 6,235), except the copy passes' TEX0 TBP and one glow sprite's colour (G 0x44 against 0x42, night
prim 5985). The copy passes (the depth of field 001DDE10 and night vision's) read the buffer being drawn, which the frame
index D_00810E80 selects at step B (001D1AE0 sets the render context's +0x9C; 001D6930's copy TBP is 0x700 or 0). In the
original the three cards' LOAD GAME ends one counter earlier than the missile card's (stops at counters 2167 / 2168 /
2169 against 2168 / 2169 / 2170, DISPFB2 FBP 0 / 0x38 / 0 against 0x38 / 0 / 0x38); the port's load is the same length
for all four (f100 at counter 1756, index 0, in each). So at the content-matched frame the original draws the other
buffer: a card-start phase, not a port difference (the missile, on the same index, is exact). Tried and dropped: a
comparison aid that flips the port's index at control faults the GS frame (the list kicked at step V was built a frame
earlier with the old index, so it no longer draws the buffer the next display environment shows; a mid-run flip cannot
be consistent), and `--drive` leaves the load's length unchanged. Left: a same-index comparison of the three (a capture
whose LOAD ends on the port's index, or the sights reached in a chain from New Game), the glow colour (it may be the same
phase), and night vision in a dark room (no start card stands in one).

**L15: the shadow proxies in strip order (closed).** The original kicks a proxy's strips through the object kernel,
each triangle its strip's last three vertices; the decomp's `export_native.py` swapped the first two on odd strip
positions (its winding normalisation). New `--strip-order` (`load_mesh_sections(..., strip_order=True)`), passed by
`export_shadow_proxy.py` (decomp 6a336fe4); the native builder's `step_shadow_proxy` uses `ab_mesh_skinned_order(..., 1)`
(src/assetbuild/ab_model.c). `compare_native.py --steps <the 12 shadow steps> --python`: 12 / 12 identical;
`check_exporter_pins.py --update` for player_native, player_shadow, roger_shadow and the nine NPC shadow steps;
test-asset-parity PASS. A full native export into a new folder (`build/em_assets --out build/fs11/em_assets_l15`)
differs from main's assets in exactly the eleven `*_shadow.emdl` files (the JSON differences are the existing metadata
stamps). With them the port's FBP 0x12C triangles at h_a04c_gs2179's frame (kick 2276) equal the original's field-0
list vertex for vertex (688 / 688; 358 / 688 with the old files), and the field is unchanged (0 pixels off the fork's
r2179 buffer before and after: the triangle setup does not depend on the order). Tests: test-shadow-original,
test-shadow-original-reference, test-shadow-actor-route-reference, test-area01-shadow-live-reference PASS
(test-scene-no-shadow fails on its source reachability scan the same without the change).

**K3: the status-page module loads timed (closed).** The two rand() windows of fc_k3e (section 59) came from the
page modules' reads at host speed. Recorded on the fork: a scout of fc_k3e with `CREATURES_PROBES=00112440,00200740`
(sceCdRead's entry and 00200730's poll return, record_drive_replay_guided.py's loader probes; inline, no observer
effect) and `CREATURES_WATCHW` over D_002655A0's 24 words (decomp `build/fork_refs/fincaps_loader_bg/fc_k3e_a07_boosterb`
and an earlier probes-only copy `fincaps_loader`, both kept; pad and probe log equal to each other and the pad to the kept
capture's). Six reads: the ITEM root's header (busy 6 fields) and 49-sector chunk (3), a zero-sector read, then the next
page's header (1) and 161-sector chunk (8), a zero-sector read. A fixed row in the switch's MEASURED table would not be
exact: the guided takes' recordings time the same header reads 1 or 6 (the drive's state). So the capture's own reads go
to the drive switch's comparison-only replay:
- `find_compare.py --loader-replay <scout root>` writes the reads as `L` lines and sets EM_PS2_DISC_DRIVE_TIMING,
  EM_PS2_DRIVE_REPLAY and EM_START_AT_COUNTER0 (the original's control counter + 1: at that offset all four timed reads
  are served at the recording's own counter; at 0 or + 2 each is one off, at - 2 none is served);
- `--status-bg-watch <scout root>` builds section 55's background image from the scout's first watch row;
- the stream lanes now take a replay file of `L` lines alone (em_stream_live.c `replay_set`: the streams keep the
  measured drive and the counters map as before; with stream reads nothing changes).
On the FINB_POKES build (booster B's count is a constructed write): without the replay 36 rand() words differ (the two
windows); with it all 3999 ticks are equal but the one pad word of the hub's opening frame (+2595, a no-hook frame,
section 55). The zero-sector reads complete at their first poll and are not looked up (the report's "4 of 6 served").
The Original profile's default is unchanged (host speed; the replay is a developer switch).

**Port bugs:** none found this round. **Port code changed:** the native builder's shadow step (strip order), the stream
lanes' replay parser (an `L`-only file), find_compare.py (`--loader-replay`, `--counter0-add`, `--status-bg-watch`),
creatures_capture.py (the four fc_k4g jobs).

**Assets for the user to install** (generated, never committed): from `build/fs11/em_assets_l15/` of this worktree into
main's `assets/`: player_shadow.emdl, roger_shadow.emdl, npc2a_shadow.emdl, npc2b_shadow.emdl, npc2c_shadow.emdl,
npc2d_shadow.emdl, npc2f_shadow.emdl, npc30_shadow.emdl, npc31_shadow.emdl, npc33_shadow.emdl, npc34_shadow.emdl.

**Library lessons.** (1) A port GS stream file named after a kick holds the frame after the dumped one; pair streams by
content before calling a list different. (2) A card's LOAD GAME can end on either frame index; when the copy passes read
the buffer being drawn, the same content then lands on the other buffer and the glows differ: check the index at the
paired frame before tracing; a frame index cannot be flipped mid-run when the kicked list was built a frame earlier.
(3) Strip meshes: keep the source's strip order in an exported triangle list (a winding normalisation reorders
vertices; harmless to an order-independent rasterizer, but it breaks a vertex-for-vertex stream comparison). (4) Drive
timing of a module read depends on the drive's state (the same header 1 or 6 fields): record a capture's own reads with
inline probes instead of a fixed table.

**Gates:** see the commits (check_no_disassembly clean, `make -j8 INC=1` zero warnings, test-newgame-control,
test-asset-parity, the shadow tests, test-stream-lanes, test-iop-stream, test-new-game-switch). Emulator: two fork scouts
of fc_k3e under the run lock (122 s, 622 s) and the four fc_k4g captures, sessions closed by the tools; none left running.

## 66. Lane FIN-CAPS round 12 (2026-12-07): K13's last rooms, K20's fall, K23, K7

**How.** As section 64 (`creatures_capture.py` jobs, `find_compare.py`; captures kept in decomp
`build/fork_refs/fincaps/<job>/`; the port side of a constructed job runs the private poke build, `tools/finb_poke.patch`
over a scratch copy of the branch). New in `creatures_capture.py`: the `doorat` step takes an optional list of behaviours
(the overlay doors 0x823580 / 0x825170 / 0x823870 / 0x826BB0 / 0x826E60 and the lifts), the `door` step faces the door
from where its walk stops when something stands on the front point (20 ticks without moving, within 4 units), the
`ladder` step (face, Use until the ladder entry +5 0xB / the climb 0xC, then the stick held until the area bytes change),
the poke fields `b<address>` (a story flag or counter byte D_00810758..D_00810840) and `r<index>_<offset>` (a pool
record's float); the poke build learned `prf_<index>_<offset>`, written through the AREA01-live actor view (the bytes the
translated behaviours run on, as `em_scene_restore_bugs` writes them). New in `find_compare.py`: `--resync` compares
again from each side's own control row after the first area change, because a door into another area loads it at the
host's disc speed (CLAUDE.md) and the port arrives earlier (213 / 257 ticks here; `--drive` does not change it).

**K13.** Each destination's door was read first (decomp C) for its gate:

| Job (card) | Ticks | Result |
|---|---:|---|
| fc_k13an_a19c06_door2 (a19c_06), played | 1499 | AREA19 sub 0 door id 2 0x823580 (room move e1 / e2; open while D_00810854 bit 2 is set, as on the card): entry 2 -> **1** (+267) -> 2 (+687); **all equal** |
| fc_k13ao_a01rv_door128 (area01-revisit), played | 1999 | AREA01's door [46] 0x823580 (-35.5, -1276.5) into AREA00: area (1, 0, 0) -> **(0, 1, 0)**, AREA00 sub 1 entry 0, at +265 on both sides; equal to +359; the arrival's control (+4 1) at +688 in the original, +475 in the port (the area load at the host's disc speed, CLAUDE.md; `--drive` the same); from each side's arrival control (`find_compare.py --resync`, new) **all 1311 ticks equal**, rand() and the camera block included |
| fc_k13ap_g76_doors (g76), played | 2399 | AREA21's overlay doors 0x826BB0 [29] (59, 198) and 0x826E60 [26] (141, 214), Use on each: entry 3 -> **4** (+258) -> **1** (+686) -> **2** (+1008); **all equal** (AREA21 entries 1, 2 and 4) |
| fc_k13aq_g74_door2 (g74), played | 1499 | AREA20's door [31] (80, 68.8) into AREA04: (20, 0, 0) -> **(4, 1, 5)**, AREA04 sub 1 entry 5, at +297 on both sides; equal to +421; the arrival's control at +680 / +423 (the host-speed load); from there **all 819 ticks equal** (`--resync`) |
| fc_k13as_a19d08_ladder855 (a19d_08), played | 1499 | AREA19 sub 0's ladder at (855.1, 851.3) up (Use, the stick up; 00196970 at y 314 inside its circle): (19, 0, 13) -> **(19, 1, 6)** at +617 on both sides, after a +4 2 +5 4 pause on the ladder at +397..+475 on both; equal to +721; the sub load at host speed (arrival control +1023 / +819); from there **all 476 ticks equal** |
| fc_k13at_a19c07_ladder925 (a19c_07), played | 1499 | AREA19 sub 1's ladder at z 859.5 down (00193EB0: x >= 872, z <= 900, y <= 365): (19, 1, 7) -> **(19, 0, 12)** at +286 on both; equal to +390; arrival control +719 / +506; from there **all 780 ticks equal** (the player arrives on the ladder, +5 12) |
| fc_k13ar_a13b05_lift (a13b_05), played | 2399 | AREA13's lift [10] 001BD560 toward AREA04 sub 0 entry 7: the outer button taken (action 0x41, +4 4 for 208 ticks), but the walk into the car stopped 2.8 units short of the inner button point (at z 1273.6) and stood there; no ride (retried as fc_k13ar2 with the walk ending where it stops) |
| fc_k13aw_a1902_door5 (a19_02), placed at e8 | 1499 | AREA19 sub 0 hinged door id 5 [68] (739.5, 1081.8): the walk stopped 1.54 short of the front point (records [131] / [132] stand there) and the step faced the door from there: entry 8 -> **7** (+296) -> 8 (+759); with the poke build (`--poke-shift 2`) **all equal** but the placement's own row (+42, the write sampled a row apart; with shift 3 the camera block parts instead) |
| fc_k13ax_a0802_door2 (a08_02), played | 2999 | AREA08 sub 0 door id 2 [22] 0x823870 (291.5, 618.5): Use plays script 0x825880 (flag 0x17 = 1, +127), [12]'s script sets counter 0x17 to 1 (+694); four walks to the door bumped back (+4 2), then through: entry 3 -> **6** (+2193), where a scene starts at once (+4 4 from +2196 to the end); **all 2999 ticks equal under `--drive`** (stock: rand() from +2268, inside the scene: the host-speed disc class). Entry 7 (the way back) not reached in the run |
| fc_k13au_a0001_door3 (a00_01; flag 3 written, placed at e6) | 1499 | AREA00 sub 0 door id 3 [98] 0x825170: the walk stopped on the raised floor at (122.2, -46, -1445.6), 5.7 from the front point, outside the step's 4-unit facing window; no Use (retried as fc_k13au2 with the front point 10 out) |
| fc_k13av_a0001_slider4 (a00_01; lock 0x10, placed at e12) | 1499 | AREA00 sub 0 slider id 4: entry 0 -> 11 (+243) as fc_k13ah, but the way back took its side at once (still east of the slider) and walked for the far front point; the player fell at e11 (+309, +4 6) (retried as fc_k13av2, the way back from the arrival's control) |
| fc_k13ar2_a13b05_lift (a13b_05), played | 2399 | AREA13's lift [10] 001BD560: the outer button (+71, action 0x41, +4 4 to +280), into the car (the walk ends within 3 of the inner button point), the inner button facing +x (+472), the ride: (13, 0, 1) -> **(4, 0, 7)** at +996 on both sides, AREA04 sub 0 entry 7; equal to +1079; the arrival at the host's speed (control +1321 / +1081); from there **all 1078 ticks equal** (the car's arrival move, then four creature hits) |
| fc_k13au2_a0001_door3 (a00_01; flag 3 written, placed at e6) | 1499 | the front point 10 out: the walk stops 2.76 short on the raised floor (y -46, the door's floor is -60), the step faces the door and presses Use for 241 ticks twice: the door's +5 stays 0 (no kickoff). Entries 6 / 7 stay open: the placement at e6 does not stand where the door's Use reaches |
| fc_k13av2_a0001_slider4 (a00_01; lock 0x10, placed at e12) | 1499 | entry 0 -> 11 (+243); the way back from the arrival's control: the walk stops 2.0 short (it does not move off e11's point), Use pressed from +263, not taken, and at +309 the player falls (+5 5) from e11 to his death (+4 6 at +389) as in fc_k13ah. Entry 12 by this slider needs the player on e11's side, where the arrival point has no floor under it |
| fc_k13ay_a0802_door2back (a08_02; flag and counter 0x17 written, placed at e6's arrival) | 1499 | AREA08 sub 0 door id 2 from the east: (8, 0, 3) -> **(8, 0, 7)** at +247, AREA08 sub 0 entry 7 (the placement leaves the entry byte at 3); with the poke build (`--poke-shift 2`) **all equal** but the placement's row (+42) |

**K20 (constructed).** `fc_k20_a0800_fall` (a08_00): the idle large creature [13] (0012E3A0) at (384.1, 220, 630.5)
written 40 units up (+0xB4 and its copy +0xA4 = 260 at frame 60, `r0d_b4` / `r0d_a4`; the poke build's `prf_d_b4` /
`prf_d_a4`). Its idle has no gravity, so it hangs there until its next move: at +194 001328D0 finds no floor under its
four 15-unit probes, the floor 40 below and the vertical speed below -0.5, and takes **+5 4, the fall 0012FA50**
(+6 1 at +195, the landing +6 2 at +217), then its walk again (+5 0 at +296, +5 1 at +298). Compared with the poke
build (`find_compare.py fc_k20_a0800_fall --bin <poke build> --poke-shift 3`): **all 899 ticks equal** (the player, rand()
and [13]'s +4 / +5 / +6, HP, position and its +0x1F0..+0x26F bytes); with `--poke-shift 2` the one row of the write
differs (the port's write lands a row earlier in its trace). Why constructed: no place was found where a player leads a large
creature off a drop deeper than its probes reach (section 64); the write puts it in the state such a drop leaves.

**K23 (the sink-frame shot): read, not reached.** The first form [8] (0014EC00) runs its knock-under as +4 2 through
00150190: +5 0 is 00150260 and then the tally 001513B0 in the same tick. 00150260's state 1 ends when the clip-end flag
(ctl +0 & 0x1000) comes with +0xB4 <= -130; at that tick HP 0 gives +5 2, a mailbox (+0x36) without bit 0x8000 the rise
(+4 1, mailbox cleared), and bit 0x8000 **+5 1, 001504D0**. The tally clears the mailbox after it every tick, so the bit
must be stored between the creature's previous tick and that one, by a hit whose owner runs later in the pool walk, in
the one tick the clip ends. Measured in `h_g77_overheat` (lane HEAVY): the three knock-unders 4543 -> 4740, 4861 -> 5056
and 5309 -> 5504 (195 to 197 ticks) end with [8]'s origin at y -130.2, -163.4 and -229.9; through 925 ticks of
continuous aimed Gatling fire (the gun's +5 1 from 4428 to 5353) its 20 hits all landed with the origin at y 41.7 or
above, none on a descent below that. The cannon's shell (0x828F30) flies 32 ticks at 8 a tick along the barrel, then
falls (0.05 a tick, capped at 7) and splashes when y < 10 (+4 2 +5 1), so it cannot reach a body whose origin is 140 units
under the surface. **Left:** whether any hit reaches the body at that depth depends on 001B41F0's test against the
hull, which no capture showed; the constructed form is a halfword mailbox write (bit 0x8000) in the end tick of a
knock-under branched from take g77 (`heavy_capture.py` needs a write step, and `guided_chain.py --branch` the poke
build's path, with a `prh_` halfword field in `tools/finb_poke.patch`). In the port's own 4000-tick idle of card g77 the
first form never appeared (it comes with the take's play), so the comparison must run as a branch of the take.

**K7 (a blast, request 7, on a climbing or hanging player): not reached; a port gap closed.** 0021C440 takes request 7
(+0x0F = 7) as +5 4 (the drop off the ladder, health kept in +0x224) only during the climb (+0x1F0 0x17), and as the
lethal +5 0x12 otherwise (L01); hanging has no case of its own. 7 is stored only by 001762E0 (L01's audit), when one of
the player's own probes (00176390's kind 2, or 00176DC0's three wall probes during the climb) leaves a 0x700031D4 owner
of type 0x54 in AREA02 (D_00810700 == 2). Three played captures from a02_02 (the car [32] running east along z ~9 from
x -284), each **equal on every tick** in the port:

| Job | Ticks | What the original did |
|---|---:|---|
| fc_k7a_a02_ladder | 999 | the ladder at (129, 43.8): on it (+5 0xB at +127), the climb (+5 0xC, action 0x17) from +186 at y 3.1, held there 800 ticks while the car passed about 35 units south: no request, no hit |
| fc_k7b_a02_rails | 899 | standing at the card's point (121, 0.1, 12) on the rails: the car pushes him 8.2 units west (+4 2 +5 0, action 0x3E at +257); +0x0F stays 0 |
| fc_k7c_a02_walkin | 899 | walking west into the oncoming car: five knock-backs (+4 2 +5 0 at +281, +393, +505, +617, +714), each with +0x0F = **0x0C**, not 7 |

So in these plays the car's contact is a push or request 0x0C and no probe produced request 7; on the only ladder beside
the rails the player hangs 35 units from the car's track. The constructed request 7 was closed by FIN-B (L01: l01_blast7,
on the ground). **Port gap closed:** the port faulted wherever 001762E0's body would run (em_collision_world's
`pw_target_shove` and the ladder entry's `le_wall_001762E0` were fail-stops in area 2). Translated from the decomp's
byte-matched C into `src/game/em_player_target_shove.h` (+0 bit 0 set: +0 = 2, +0x0F = 7, +0x70 = 00102760 of the vector
from the owner to the player, w 0), bound in both places (the owner from the probe's hit), and proven by
`test_player_probe_reference.py`: the original's 001762E0 runs inside its 00176390 / 001764E0 cases and the native body's
+0x0F and +0x70..+0x7F equal the original's stores in 136 cases (the probe position at the first call; later calls store
nothing because +0 is then 2).

**Left after round 12.** K13: AREA00 sub 0 entries 6 and 7 (door id 3: from the e6 placement the walk stops on the raised
floor at y -46 and the door never takes the Use; next, read 001BBE40's Use reach and place the player where the door's
own probe sees him, or reach e6 by a played route) and entry 12 (slider id 4 from e11's side, whose arrival point has no
floor: the player stands 66 ticks and falls; next, check whether any route stands on e11's side without arriving there).
K23: the constructed end-tick mailbox write branched from take g77 (a write step in `heavy_capture.py`, the poke path in
`guided_chain.py --branch`, a `prh_` halfword field). K7: nothing a player can reach found; the next step would be a
search of AREA02's ladder and hang nodes within reach of the car's track (x -284..211, z ~9).

**Gates** (each commit): `check_no_disassembly.py --staged` clean, `make -j8 INC=1` zero warnings, test-newgame-control
PASS (9.599849), test-player-probe-reference PASS (136 shove bodies), test-player-ladder-entry-reference PASS; after
merging port main (713a313d) the same, and fc_k7c / fc_k13ao re-compared (equal). Emulator: 19 creatures_capture jobs
under the run lock, sessions closed by the tool, none left running; captures kept in decomp `build/fork_refs/fincaps/`.

**Lessons.** (1) A door into another area loads at the host's disc speed, so a per-tick comparison parts at the
arrival; compare again from each side's own control after the area change (`--resync`) before calling it a divergence.
(2) A closed-loop walk needs a stall rule: one capture spent 800 ticks walking into a lift car's wall 2.8 units from its
point; a placement or a side test taken one tick early (still on the far side of a slider) sends the next step the wrong
way. (3) A one-row difference at a write's own tick is the poke shift, not a defect; try the neighbouring shift before
reading anything into it, and keep the one that leaves the camera block equal.

## 67. Lane GS-MODEL round 7 (2026-12-07): Z and lines from the binary32 setup; every conformance test exact; a held-out Z capture

**Z in triangles** (GS_EXACT.md 3.3, 8.1). Hypotheses were scored with numpy over the suite's recorded register
writes before any C changed (the 100 Z tests, 1,884,160 values). Z takes round 5's binary32 STQ setup: the sorted
vertices, the binary32 determinant and factors, the per-half base vertex; after the factors everything is binary64
(dZ/dx = (Zm - Zt) fa + (Zb - Zt) fb with exact differences; row start (ZB + dZ/dy ty) + dZ/dx tx), the lane offsets
are binary32 products f32(d f32(dZ/dx)), and the block step 4 dZ/dx is added to each lane once per block. The suite's
16,568 Z values (the top-vertex / f32(1/A) start of 2026-09-27) went to 0, and with them g61_water 400's 10 pixels: the
far-vertex sliver's Z is exactly what the binary32 factors give. Each part was changed alone (14 forms, GS_EXACT.md 3.3
lists the counts: the factors in binary64 41,772, a binary32 gradient 42,986, binary32 Z differences 23,271, ...).

**Lines** (GS_EXACT.md 3.6, 8.5). Colour and F step in binary32 one pixel at a time from the first pixel drawn
(g = f32(f32(c1 - c0) / f32(len)), first f32(c0 + f32(g s)), then f32(v + g)); Z steps in binary64. The 9 colour
values of `lines_x`, `lines_y` and `gouraud_line` went to 0 (the product from v0 leaves 8, the binary64 value 9).

**A held-out capture, probe 24** (decomp `build/gs_model7_capture/probe_z.py`, kept in
`build/fork_refs/pixels/b16/gscap24`; test part L). Designed after both rules, by differential selection: 10,200
candidate tests run through the C model and 21 mutants of the rules, 1,090 kept where a mutant draws a different
buffer, plus controls: far-vertex slivers (0.06 .. 3 px wide, vertices up to 2,900 px away), triangles with one vertex
300 .. 2,900 px away, general triangles in Z32 / Z24 / Z16, Z32 planes of small rational gradients over 2.6e9 .. 3.6e9
with the vertices where the plane is an integer (the computed Z sits within rounding of an integer, so the floor reads
the order of the sums), Gouraud lines short and long with Z32 Z, fogged lines in both IIP, and short lines read at
their first pixel. Captured once under the run lock (8 batches, about 1 s each, the fork's software renderer, session
closed by the harness, none left running). It found one more rule and settled three choices the suite could not:
- **No step along the row when the three vertex Z are equal in binary32** (Z32 above 2^24): every pixel of the row
  takes the row start. 12 random triangles had 3,605 values off without it, 0 with it (the designed planes' 71 such
  31,773 -> 0); for any equal pair instead the suite breaks (31,551).
- The factors over the binary32 determinant (an exact determinant: 0 in the suite, 18,233 values in 100 probe-24
  slivers and far triangles).
- The block step added to the lanes once per block (the product kb * 4 dZ/dx: 8,152 designed-plane values, the
  rule 3,116), and the lane offset before the block steps (after them: 76 more); the start's y term first (x first:
  87 more).
- Lines: the start's two roundings f32(c0 + f32(g s)) (one rounding: 40 tests), the divided gradient (the reciprocal:
  55), per-pixel steps (the product from v0: 166), F like colour in both IIP.

| Measure | Before (round 6) | After |
|---|---|---|
| conformance, 906 tests | 803 bit-exact; 9 colour, 16,568 Z values | **906; 0; 0** |
| with the repeat capture | 1,038 of 1,158 | **1,158 of 1,158** |
| in game, 15 dumps (pixels) | 10 (g61_water 400) | **0** |
| in game, Z words (now compared) | 3,191 | **0** |
| probe 24 colour (1,090 tests) | (not captured) | all exact |
| probe 24 Z | 43,582 words in 323 tests with the rule as the suite settled it | **3,168 in 193** (pinned, 8.1) |

**Left** (GS_EXACT.md 8.1): probe 24's 3,168 Z words, all the reference one LSB higher where the model's binary64
value lies one ulp below an integer (Z32 values of 2^31 and more on the designed planes; 52 words on lines). 185 row
starts of 11,544 go up, 329 at the same one-ulp distance do not, none at two ulps; no start form tried moves them (sum
orders, fused multiply-adds, base vertices, exact evaluation, per-row / per-band / per-stride stepping, a fixed bias),
and in one triangle the up rows alternate with the row's parity. The game draws Z24 (ulp 2^-29 at most), where no dump
shows it. Next: a capture whose planes put the start one ulp below an integer in many rows of known parity and base,
and lines whose first pixel and step are read apart.

**The GPU path** (GS_GPU_DESIGN.md): the pack takes Z from the same `z_setup` / `z_start` (block step and binary32
lanes per triangle, the row start per row), and `fx_zpix` steps the lane with the soft binary64 add once per block.
`make test-gs-gpu` over 13 frames dumped from test-newgame-control: 0 differ. Those game frames do not tell the
block-step order apart (the product form also passes): the GPU's order rests on construction and the CPU model's tests.

**The in-game Z read-back** (tools/test_far_light_readback_reference.py, step K's 8x8 Z transfers of the far light,
AREA21_PORT.md): with the round's Z every in-phase transfer's Z is exact, g75 / g76 / g77 6,322 transfers
(EM_TEST_FULL=1; before: g75 1 one LSB off, g76 297 one LSB and 8 more, g77 213 and 324). The pins take 0 (an
improvement, GS_EXACT.md 3.3). g76's 2 transfers with another depth decision (ticks 3973 and 6450, blocks (511, 0) and (508, 0): the original reads Z 0xFFFFFF, the port nothing drawn; tests/sweep_baseline.json had them under GS-MODEL) are not the GS model: a bisect over main's first-parent merges 2098e8a0..09fec67c (the quick run's decision count) is good through 76592aed and bad from 525241e2, FIN-SWEEP round 2's merge that draws HEALING as the GS field (page 002160B0 bound, 00208AD0's leaves through the sink; STATUS_FIELD.md 3i), hours before the first GS-MODEL round. A regression to fix there: the decision pin stays 0 and the baseline entry moves to FIN-SWEEP with this evidence (removing it would leave the sweep failing on a known item).

**Gates** (after merging main c5eb5661): `make -j8 INC=1` 0 warnings; test-gs-raster-reference 906/906 quick and
1,158/1,158 with EM_TEST_FULL=1; test-gs-replay-residue quick and full (every pin 0); test-gs-world, -swizzle,
-display, -fog-conformance, -texture-reference, -memory-reference, -blocks-reference; test-dof-pass-reference,
test-status-field-reference, test-ui-packet-reference, test-shadow-original-reference; test-newgame-control
(9.599849); test-gs-gpu over streams regenerated from it (0 of 26 frames differ).

## 68. Lane FIN-SWEEP round 12 (2026-12-07): K4's three other sights exact on the same frame index, the glow was a stale player view

**The capture on the port's index (option a).** The original's LOAD GAME end is quantized by its disc reads. Scouts of
the fc_k4g night vision job with more idle ticks on the card screen (fina2_capture.py `card_idle`, default 60;
creatures_capture.py `CREATURES_CARD_IDLE` for scouts; scratch, not kept): 61 is
absorbed (control on the same tick), 62, 63 and 64 move control 3 ticks later, 65 5, 67 7, 70 10. The frame index
D_00810E80 flips every tick, so 62 ends the load on the other index, the port's. New jobs
`fc_k4h_sight_{night,delta,interceptor}` (the fc_k4g jobs with `card_idle=62`), software renderer 13 for the jobs only
(33.7 s, 19.6 s, 22.5 s; decomp `build/fork_refs/fincaps/fc_k4h_*` and `build/gspics/orig/fc_k4h_*`, kept). Stops: r100
at counters 2170 / 2171 / 2172 with D_00810E80 0 / 1 / 0 and DISPFB2 FBP 0x38 / 0 / 0x38 (the missile card's fc_k4g
stops are 2168 / 2169 / 2170 with the same index and FBP). A scouting run now writes its GS stops into the scout folder,
never over a kept job's.

**The pixels (closed).** The port from the same cards and pad with `--field 0` (find_compare.py): 303 ticks from control
equal in each. Port fields against the fork's finished buffers, pairing as the missile's (section 65): f100 against stops
s2 / s3 at FBP 0, f101 against s3 at FBP 0x38, f170 / f171 the same, f297 against s2 / s3 at FBP 0x38, f298 against s3 at
FBP 0 (the DISPFB2 of those stops).

| Sight | the GS model replaying the original's stream vs the fork's buffer | the port's fields vs the fork's |
|---|---|---|
| night vision | 0 / 0 / 0 pixels | **0 pixels** at rows 100, 170, 297 |
| DELTA auto sight | 0 / 0 / 0 | **0** |
| interceptor unit | 0 / 0 / 0 | **0** |
| missile launcher (fc_k4g, again) | 0 / 0 / 0 | **0** |

So section 65's 105 to 2,700 pixels were the card start's phase, as it said.

**The glow colour: a port bug (fixed).** With the index equal the field matched, but the port's GS stream still differed
from the original's field-0 list in one sprite's colour at every dump: the status scene's glow (001F4BF0, an alpha-0
sprite, so no pixel shows it) at night r100 G 0x42 against 0x44, r170 0x4F against 0x51, r297 against 0x6F. The glow is
drawn after 0021B9A0's mode-1 restore and faded by 001CD520 mode 2 with the fog value; the fog preset differed. In the
original night vision's clear path in 001999C0 latches the preset pair at 0021B9A0(4, 0, 1e6) and (5, 0, 1e7), and
001D1C50 calls 0021B9A0(0) only when 0015D2F0() is not 2 or D_008106C6 is not 2. 0015D2F0 reads the player record's +4,
+5, +0x1F1 and +0x318. A fork probe of 0021B9A0 with spans over D_008106C6 and the record's +0x1F0 / +0x318
(scratch) shows no mode-0 call at tick 839 (the port's frame 82), with +0x318 3 at that loop top
and 0 at 840. The port called mode 0 at that frame: its render context bound D_008102B0 to the camera's copy of the record
(em_camera_live_player_bytes, refreshed at the camera stage), so 001D1C50 (after 0015BCF0, whose 0015BA50 had cleared
+0x318 in the live record, before the camera stage) read last frame's +0x318 = 3, returned 0 instead of 2, and reset
the latched preset from night vision's (1e6, 1e7) to (65, 528) one frame early. Fix: the render context's workers take
the live record (`EmRclWorkers.player_record`, em_scene_bindings.c's `rcl_player_record`: player_states_actor()), which
w_0015D2F0 reads; the D_008102B0 view stays the camera's (the +B0..+BC reads after the camera stage, CAMERA_LIVE.md
section 5). With it the port's streams at the nine dumps (kicks 217 / 287 / 414 of each job) equal the original's list
primitive for primitive in colour, frame and TEX0 (the overlay is in the .gstail), the four fields are still 0 pixels,
and fc_k4s_sight_{zoom,night,delta,interceptor,missile} (899 ticks) and fc_k4g_sight_night (339) are all equal.

**Night vision in a dark room.** No kept recording takes the night vision scope: the guided run left AREA08's g[2] in
its box (decomp FULL_RUN_PLAN.md S16), and no human take owns item 0x09 (WHOLE_GAME_LEDGER rows 145 / 190). So no chain
take passes a dark room with it available; only a constructed card in AREA08 would stand in one (FIN-CAPS' job).

**Port bugs fixed:** the render context's 0015D2F0 read a one-frame-old player record (above). **Port code changed:**
em_render_context_live.{h,c}, em_scene_bindings.c; tests: tools/test_render_context_live_reference.py (the ctypes
mirror of EmRclWorkers), tests/area11_interaction_host_test.c (two missing initializers; that test still fails to link
on symbols other lanes moved, as before); tools: fina2_capture.py (`card_idle`), creatures_capture.py (the fc_k4h
jobs, CREATURES_CARD_IDLE, scouts' GS folder).

**Library lessons.** (1) A load's end is quantized by its disc reads: to move it by one frame index, sweep the idle ticks
before it (one may be absorbed). (2) A mirror of a record taken at one stage and read by an earlier stage of the next
frame is one frame stale; a latch fed by it (here a fog preset) diverges one frame and shows only in an alpha-0 sprite's
colour: compare stream colours, not only pixels. (3) A scouting run must not write into a kept capture's folder.

**Gates:** check_no_disassembly clean, `make -j8 INC=1` zero warnings, test-newgame-control, test-render-context-live-reference,
test-render-context, test-sight-live. Emulator: the scouts and three fc_k4h captures under the run lock through the
decomp's tools, sessions closed by the tools; none left running.

## 69. Lane FIN-CAPS round 13 (2026-12-07): K13's last three rooms, K23's sink-frame shot, K7's car, K4's night vision in a dark room

**How.** As sections 64 and 66 (`creatures_capture.py` jobs, `find_compare.py`, captures kept in decomp
`build/fork_refs/fincaps/<job>/`, the poke build for constructed jobs). New in `creatures_capture.py`: a job's `stall`
rule (a `walk` that has moved and then moves less than 0.05 in that many ticks ends with a `walk stall` event; it counts
only after the first movement, because a card holds the player still for about 72 ticks), the `doorat` step's 7th item
(aim at the middle of a hinged door's leaf, door + (-5 cos yaw, +5 sin yaw): 00183EF0 measures the Use reach from
there, not from the door's position), the `smash` step (the live records of a behaviour within a radius, nearest first:
walk to 4 units from the box, Circle, Circle, Square, Square as a00_09 broke the barricade; a box still standing after
them is skipped), and the `cells` log (a collision hull's bounds by uid, 001A2370's table at 0x70003250, and the record
whose +0xE high byte carries the uid). New in `find_compare.py`: `as_sent` (below).

**A replay fix: the stick bytes as sent.** The capture tools send a stick byte 128 to the emulator as 0x7F
(`s.step(..., lx=0x7F if lx == 128 else lx, ...)`), while `pad.ema` keeps 128. On a ring edge that matters: the row
(128, 80) reached the original as (127, 80), and 001B5CC0's distance sqrt(2305) is past its 48 ring (level 1), where
(128, 80) sits on it (level 0). The first approach to door [51] parted there by 0.05 units (fc_k13bd and fc_k13bf, +294:
the port's player latched gait 0 into +0x23F and its +0x230 went to 1, so the camera's idle timer, 00193448, counted in
the port only). Measured, not guessed: fc_k13bg logged the player's words +0xC0..+0x25F (the first difference is +0x23F
at the row of the (128, 80) stick), fc_k13bh the pad block (D_00810E64 = 0x80, 0x50 and D_00810E57 still 1 on that
frame). `find_compare.py` now plays rows with one axis at 128 and the other deflected as sent (127); the centred stick
stays 0x80 (level 0 either way). No port code changed; fc_k13bc, fc_k7a and fc_k7c compare as before.

**K13: closed, the last three rooms played, all equal.**

| Job (card) | Ticks | Result |
|---|---|---|
| fc_k13bc_a0001_slider4w (a00_01), placed | 1199 | AREA00 sub 0's slider [58] (id 4, 001BB860, reach 10 from its centre (-185.7, -1492.2)) from the west: placed at (-190, -60, -1492.2), 4.3 from the centre on a floor, lock D_00810841 bit 4 written; Use at +84, **entry 12** at +236 on both sides, arrival control (-173.7, -60, -1492.2) +237 on both; **all 1199 ticks equal** but the write's own row (+42, `--poke-shift 2`) |
| fc_k13bf_a0001_door3n (a00_01), played with one write | 2399 | door [51] (id 3, 0x825170 at (123, -60, -1458.3)) opens when D_0081075B is 0xFF (set at the entry-5 arrival; written at +40): from the south (the leaf's middle, (118, -1458.3)) Use at +310, **entry 6** at +452; e6's arrival (118, -60, -1445) is inside the barricade (eight 001551B0 boxes, records [28..35] in sub 0), so the `smash` step broke all eight (887 ticks: Circle for the upper boxes, Square for the floor boxes; a broken box frees its record), then Use from the north at +2031 and **entry 7** at +2193 on both sides, control at (118, -60, -1480.1); **all 2399 ticks equal** (player, position, rand(), the camera block and eye) |
| fc_k13bd_a0001_door3s (a00_01) | 2399 | the same door from the south (entry 6 at +452); kept: the walk east from e6 climbed the boxes and the `face` step walked 16 units off, so no melee met a box |
| fc_k13be_a0001_door3n (a00_01) | 1799 | entry 6, then the north door step 9 from the leaf: the walk stood on the boxes at y -46, 3.8 short; no Use (kept) |
| fc_k13az / fc_k13ba / fc_k13bb (a00_01) | - | kept failures: the door step 10.1 from the leaf's middle (no Use); the slider's side taken before the placement (went through from the east); placed at e12 and back to e11: the arrival point has no floor (the player falls at +309 and dies), and a stick east from there moved nothing before the fall |

Entry 11's arrival point (-197.7) is 12 units from the slider's centre, past its reach of 10 (D_002755E8 = {10, 8}),
and has no floor; the floor ends between x -190 and -197.7. So the west side is only reachable by a placement; with it
the room move is the slider's own. That leaves no K13 destination open.

**K23: the sink-frame shot, constructed, equal.** `heavy_capture.py`'s new `arm` step runs a test before every tick;
`sinkend` writes the first form's mailbox +0x36 between two ticks when the record still sinks (+4 2 +5 0 +6 1) with its
clip-end flag (+0x1F0 word & 0x1000) set and its origin y at -130 or lower, so the next tick is the end test's tick
(00150260 state 1). The value 0x8032 has the form 001B41F0 stores for a flagged hull part ((p5 | p6 * 5) | 0x8000, here 0x32):
the tally 001513B0 takes 0x32 * 5 and sees bit 0x8000 in the same tick. The write is listed in
capture.json `writes` (the take's row, the field `prh_8_36`); `guided_chain.py --branch` turns it into `FINB_POKES=t<chain
frame>:prh_8_36:<value>` (the poke patch's new `t` key: the frame end before script frame n; its new `prh_` field: a
pool record's halfword), played with `EM_MID_ROUTE_BIN=<the poke build>`.

| Job | Branch, pad | Rows | Result |
|---|---|---:|---|
| h_g77_sinkshot | take g77 at row 4450 (h_g77_overheat's branch and aim), `sinkend` armed, `aimfire` 1000, neutral 1200 | 6650 | the write before row 4740 (k 290, y -130.24); [8] HP 910 -> 660 and **+5 1 (001504D0) at row 4740 instead of the rise**, then its rise from that branch (+4 1 at 4907); the port (chain g20 to g77 with the branch, the write at chain frame 23790): **all 6650 rows on the row** (position, heading, area, rand() unfed after 4450), the records [60] and [8] (+4 / +5 / +6, HP, position, +0x1F0 .. +0x24F) **equal on every paired row**; the port's trace shows the mailbox 0x8032 on row 4739 and 0 on 4740 (consumed) |

Both runs of this branch report a port-only hit at row 3533 and 462 [8] samples (rows 906 .. 2856, before the branch)
without a port row; h_g77_overheat, rerun with the stock build today, reports the same two (the take's rows carry no hit
field, and the trace lists [8] only under its listed behaviour), so neither comes from the write. The other way
(measuring 001B41F0's reach to show no hit can land) is not needed: a hit with bit 0x8000 on the end tick is taken.

**K7: request 7 on a climbing player, played, equal; round 12's three captures had no car.** The car runs only once,
from the switch [31]'s script. A LOAD GAME with D_00810761 set places it at its stop: on card a02_02 the port's trace
(equal on all 899 ticks of fc_k7j) lists the two 0x823930 records [83] (-80.2, 0, 5.2) kind 0xB and [84] (210.9, 0, 9.1)
kind 0xA, standing, and hull 46's bounds stayed at the spawn place for 900 ticks (fc_k7e / fc_k7f, the `cells` log). So
round 12's fc_k7a .. fc_k7c (all from a02_02) never met the car; their pushes (request 0x0C) came from something else,
not identified. The car's own run, played from card a02_01 with no write:

| Job (card) | Ticks | Result |
|---|---|---|
| fc_k7k_a02_01_car_ladder (a02_01), played | 1499 | (capture frames; the compare's rows are frame + 2) the beat a02_01's path to the switch [31], Use at frame 398 (D_008107E1 1, then 3 at 522, the player at (121, 0.1, 12)); north to the ladder (+5 0xB at 586, (129, 0.1, 43.8)), one step up and held in the climb (+5 0xC, +0x1F0 0x17, (129, 3.1, 48.9)) from 645. The car (pool [55], hull uid 46, the `track` log) runs from (-320, 0, 10) to its stop near (210, 0, 9), z between -0.7 and 10; at frame 948 it is at x 140.9 and its hull spans x 101.8 .. 190.1, y 2.6 .. 27.3, z -29.7 .. 46.6 (the climber at z 48.9): **+0x0F = 7 at frame 948** (row 950), **+4 2 +5 4 at 949** (row 951, 0021C440's drop off the ladder), health 90 -> 0 (row 952), the fall to (129, 0.05, 35.3). The port: **all 1097 ticks equal** from control (player, position, rand(), the camera block), the hit, the drop and the death included; rand() parts at +1098 .. +1103 and from +1224 in the game over's load (the host-speed disc class of section 53; `--drive` the same) |

Any other player (standing or hanging: any +0x1F0 but the climb's 0x17) takes request 7 in 0021C440 as +5 0x12, the
death FOURTH_LEVEL_ROUTE.md recorded for a player standing on the rails at (121, 0, 12). Kept: fc_k7d .. fc_k7j (fc_k7g stalled in the emulator call after the
ladder grab and was stopped after 550 s; fc_k7h logged [32], which on that card is another record).

**K4: night vision in a dark room, 0 pixels.** Every AREA08 sub's fog record (D_00251C50, keys 0x800 .. 0x806) starts
at 0 and is black at 300, where sight_night's AREA16 bed room has 65 .. 528. New constructed start `x_night_a08_00`
(`build_start_saves.py`: the lift's arrival into AREA08 sub 0, a08_00's source state, with sight_night's two bytes:
item 0x09 owned and CA7 = 9; written into `build/finc/cards`, the port's EM_START_AT_DIR for x_ cards).

| Job | Ticks | Result |
|---|---|---|
| fc_k4n_x_night_a08 | 300 | the sight route from control: the arrival (+4 4, at (381, 220, 700)) holds the player to frame 188, the stance (+5 0x1E) at 251; all 300 ticks equal; the load ended on the other frame index (D_00810E80), so its fields differ from the port's by about 1,000 pixels and are not the pixel reference (kept; captured under the card's first name x_night_a08, the same bytes) |
| fc_k4p_x_night_a08_00 (card_idle 62) | 462 | the same with section 68's card idle (the load ends on the port's frame index) and 220 ticks of idle after control (the stance at frame 411); stops r260 / r330 (the dark room, no scope yet) and **r457, night vision on, 46 frames into the stance** (the N. V. SYS display); all 462 ticks equal; the port's fields f259 .. f261, f329 .. f331, f456 .. f458 against the fork's stops at the same FBP: **0 pixels different at all three rows** (a 512x224 field each) |

So K4's last piece is closed with a constructed card; the port needed no change (section 68's render-context fix is in
this branch since the merge of c5eb5661).

**Port bugs.** None found: the first door [51] approach's 0.05-unit difference was the replay's stick byte (above).
**Port code changed:** none. **Tools:** creatures_capture.py (stall rule, leaf aim, `smash`, `cells`, `track`, the
fc_k13* / fc_k7* / fc_k4n / fc_k4p jobs), find_compare.py (`as_sent`), heavy_capture.py (`arm`, `sinkend`, the
`writes` list, h_g77_sinkshot), guided_chain.py (`--branch` writes, `--poke-shift`), finb_poke.patch (`t` key, `prh_`
field), build_start_saves.py (`x_night_a08_00`).

**Lessons.** (1) A capture tool's own input mapping is part of the input: here 128 went to the emulator as 0x7F, and
on a stick ring's edge that changed the level the game read; replay what was sent. (2) A hinged door's Use reach is
measured from its leaf's middle; read the reach and height tuning before placing a player. (3) A stall rule must start
counting after the first movement (a card holds the player still for ~72 ticks). (4) A LOAD GAME can place a one-shot
mover at its end: check that the mover runs in the capture (track it by behaviour) before reading anything from
contacts with it.

**Gates** (each commit): `check_no_disassembly.py --staged` clean, `make -j8 INC=1` zero warnings, test-newgame-control
PASS (9.599849); after merging port main (c5eb5661, then d5b1d06e before the K4 commit) the same. Emulator: creatures_capture and heavy_capture runs under
the run lock through the decomp's tools; one stalled session (fc_k7g, its own PID) stopped by its PID and waited out; none
left running. Captures kept in decomp `build/fork_refs/fincaps/` and `build/fork_refs/heavy/h_g77_sinkshot`.

## 70. Lane SOUND-9 (2026-12-07): movie timing (L09 item 11), the movie player's own sound commands, the movies' length

Order: SOUND_SECOND_HALF.md 5 item 11 (one field more after each movie), the movies' length, then the
wrapper's own commands (0x46..0x4E and the tail's 0x28 mute). Fixed from the decomp's C (00203350,
001AAE40, 002034C0's 00206210, 00206520, 00206320, 002036E0's feed end, the SDK packers 0011A758..0011A918).

**Item 11: the exchange's field (fixed).** The original's 001009C8 always waits for the next vblank, and the
sound thread makes one RPC 0x64 exchange per vblank before the main thread's work after the wait. The port's
step runs its vblank and exchange at the top, standing for the previous iteration's P vblank. Inside the
blocking movie every vblank's exchange belongs to its own step, so the port ran one exchange too few at the
movie's start and one too many after its end: the epilogue (001F9BF0) left one row early. `em_frame.c` now runs
the first wait's exchange right after the prologue in the arming step and none at the next step's top (that
step only samples the sound state for the dump: `EmFrameSoundService.top`). The field toggles and vblank
counts, and so the field rule (GS_EXACT.md 10.4), are unchanged. Evidence: `make test-movie-exchange-order`
(new, `tools/test_movie_exchange_order.py`): on all eight kept movie-end captures (decomp `build/sndpics/orig`,
g01 262..270, g02 17032..17040, g04 8546..8554 and 11096..11104, g05 2444..2452 and 14982..14990, g11
3174..3182, g13 5117..5125) the original's exchanges between loop tops equal its vsyncs, the prologue is the
movie iteration's first exchange, 00206210's 0x46 its third, the last movie exchange empty, the epilogue the
first after the next top, step W in that top's field; then `em_frame.c` with stubs must put each command group
in the same exchange for movies of 2, 3, 4, 7 and 27 vblanks (the build before the fix fails). The guided run's
dump (`watch_takes.py --snd-dump g01:262-270,g02:17032-17040`) puts the epilogue in rows 1579 and 20247 as in
the original, and `compare_sound_ticks.py` finds every key of g02's nine rows equal, the movie row included.
`tests/fade_test.c`'s blocking-movie assertions follow the new order (and gained two stubs it needed at HEAD).
**The comparison tools:** none compensated for the extra field (watch_takes pairs by the engine counter and
skips take.rec's movie rows; guided_chain, mid_route_beats, find_compare, the drive replays and
record_beat_rands have no movie or vblank alignment), so none changed.

**Item 12: the wrapper's own commands (sent).** 00206210's set-up (0x46, 0x48 x 2 with the IOP buffer
D_00275B4C, 0x4E 8), 00206520's key-on at the gate (0x4D x 2, 0x4A x 2: 0x7FFF / 0 or, with the output-mode
byte D_0081011C set, 0x3000 / 0x3000; 0x4B 3), 002036E0's tail mute (two 0x28 with zero masters when its feed
loop ends) and 00206320's stop (0x4A x 2 zero, 0x4C 3, 0x49 x 2, 0x47), with the sound object D_002DF800, are
translated (`em_stream_lanes_original.c`) and run from `em_frontend.c` movie_pump where 00203350 runs them. The
IOP driver counts 0x46..0x4E (its PCM input path stays a boundary, IOP_STREAM.md); the mute's 0x28 reaches the
SPU2 stage's masters, which the movie's PCM passes through. Evidence: `make test-movie-sound-reference` runs the
original instructions of the four functions and nine packers (every instruction but one word of compiler
padding) against the native module in 816 cases over three RAM images (captured and random objects, both
output modes, six IOP buffers, packer arguments on both sides of each bound, 64-bit registers for the `long`
parameters): commands, return values and the object equal; on the eight movie-end captures the native
set-up, key-on, mute and stop equal the original's exchanges command for command (136 commands).

**The movies' length (documented).** The 11 to 23 fields the guided run's movies take more in the original are
not counted by the movie code, which the port already reproduces (two opening waits, the gate, the paired
sends, the end stall, two closing waits): they are disc and IOP waits before the gate (00113C68's search in
002034C0, 00113C38 and the ring's first fill, 00203990) and, in E007 and E010, one field of the teardown's
stream stop (00203C90's loop on 00113CD0). At g02 (E001) the original counts 4,751 exchanges from prologue to
epilogue, the port 4,741 (4,740 before item 11). Not reproduced in the Original profile (disc at host speed);
the drive switch does not time movie stream reads yet (SOUND_SECOND_HALF.md 5 item 13 has the next step).

**Left.** The key-on's exchange position inside a movie (the original's comes after the opening's disc time);
the mono setting's 0x3000 movie volume (IOP side, untranslated); core 1's BVOL 0 and ADMA off at a movie's end
(SPU2_OUTPUT.md). L09 has no lane item open; 5.8 stays a user decision.

**Lessons** (decomp `docs/LIBRARY_INBOX.md`, sound9): a step model that runs the vblank's exchange at the step's
top inverts its ownership inside a blocking call that consumes vblanks; count the original's exchanges between
loop tops at every movie end. An oracle that loads arguments as sign-extended ints hides `long` parameters'
64-bit compares: pass whole registers.

**Gates** (each commit): `check_no_disassembly.py --staged` clean, `make -j8 INC=1` zero warnings, test-newgame-control,
test-movie-sound-reference, test-iop-stream, test-stream-lanes, test-spu2-voice, test-startup-audio, test-replay-audio,
test-spu2-movie-route, test-attract-demo, test-movie-exchange-order, test-fade, test-movie-field, the main loop's
reference and frame audit; after merging port main (c5eb5661) the same, then the AREA11 level smoke and
test-level-smoke-audio PASS, and the whole guided chain from the title (`watch_takes.py --check --root
../extermination-decomp/build/guided_play g01_title_newgame`): 1463 of 1463 segments, 676,358 ticks exact, as before.
After merging port main again (2c0a65c9: the GS raster model and the capture tools, no game logic) the gate tests above pass again.
No emulator was run (the eight movie-end captures were already kept).

## 71. Lane FIN-SWEEP round 13 (2026-12-08): the far-light read-back after the status screen, a frame without a picture still writes the GS memory

**The regression** (tests/sweep_baseline.json `far_light_readback`, section 67's bisect: good through 76592aed, bad
from 525241e2, which drew HEALING as the GS field). g76's 2 transfers with another depth decision, ticks 3973 and 6450
(blocks (511, 0) and (508, 0)): the original reads Z 0xFFFFFF in all 64 pixels, the port read 0. Both are the first
world tick after the status screen closes: take.rec's frame state (task 0's +0xB) is 3, 5, 1 at ticks 3971..3973 and
6448..6450, and the port's chain has the same states at its frames. Step K (001D7410) of tick 3973 reads the local
memory the kick of tick 3972 left, and tick 3972 is 0x1AE040's state 5 (decomp `anim_frame_top_b`, the status
frame's close; port em_status_frame.c): 001AEDB0, 001D1EF0, 0018C0D0, 001FAE70 and 001AEE40(0x20), which starts the
transition, so the same iteration's 001AEE70 (byte-matched C) appends its fade REF to slot 1: a sprite over the
whole field with Z 0x0FFFFFF0 (Z24: 0xFFFFFF). No world is drawn in that iteration. The port presented that frame
as before (GS_EXACT.md section 11, "Frames that draw nothing") but ran its list nowhere, so the GS model's memory
still held the last status field's Z: 0 (the original's HEALING and count-up hub fields hold Z 0 in both blocks too:
decomp `build/gspics/orig/c04_cure_latched/r2800`, `g66_heal_hub/r2900`, all three stops). Before 525241e2 the
HEALING frames were drawn by the GPU renderer, so the memory still held the world frame from before the screen
opened (Z 0xFFFFFE..., a nonzero decision word): right by accident. 525241e2 did not break HEALING; it removed the
accident. The port's world frames with the fade (ticks 6451..6459 at (466, 31), Z 0xFFFFFF) were already exact: the
fade's packet and Z clamp are the original's.

**The fix** (GS_EXACT.md section 11, "The memory of a frame without a picture"). Step V in an iteration with the
render context bound, no world frame recorded and no list frame (no status field, load veil or background frame,
no GPU draw) runs the kicked list's head (em_rcl_kick_head) and then its slot-1 segment whole through the GS model
onto its local memory alone: `em_gs_frame_live_kick` -> new `em_sgp_memory_frame` (em_status_gs_page.c: the head,
then `slot1_gif`, 2D layer included) -> new `em_gfx_gs_memory_gif` (Metal and the offscreen backend; d3d12 and
Vulkan have no GS model and do nothing) -> new `em_gs_world_gif_memory` (checked and run as a list frame's GIF data,
`gif_direct`; the field, the frame handed and the presentation unchanged). A frame that shows its buffer's kept
field again keeps that buffer's PSMCT32 pages (the presentation's overlay pass draws its colour, and the next
showing of that buffer is checked against the memory); Z and every other block take what the list wrote. A world
body begun and dropped for a movie (em_gfx_gs_world_drop) is dropped by it as by the next frame's begin. Not
modelled: such a frame's slot 0 (the port records no draws there; the fork's lists of these frames hold none).

**Evidence.** `python3 tools/test_far_light_readback_reference.py` (the chain g20 through g76 with the raster, against
the software renderer's recording): g75 1251 of 1251 and g76 **1548 of 1548** in-phase transfers exact (was 1546 and
2 with another decision); the port's transfers at script frames 16523 and 19000 now read 0xFFFFFF in all 64 pixels,
as the original's. The baseline entry is removed (tests/sweep_baseline.json is empty). STATUS_FIELD.md's pixel
results stand: test-status-field-reference, test-status-gs-page, test-status-hub-ui-reference,
test-status-pages-reference pass; test-gs-replay-residue (every pin 0) and test-newgame-control pass.

**Port code changed:** em_gs_frame_live.c, em_status_gs_page.{h,c}, em_gfx.h, em_gfx_metal.m, em_gfx_offscreen.c,
em_gfx_vk.c, em_gfx_d3d12.c, src/gs/em_gs_world.{h,c}; tools/test_far_light_readback_reference.py (the pin comment);
docs AREA21_PORT.md, GS_EXACT.md 11, STATUS_FIELD.md 3i.

**Library lesson** (decomp docs/LIBRARY_INBOX.md): a port that presents "frames that draw nothing" from a kept
picture must still apply their lists to its model of GS local memory; a later local -> host transfer (a Z read-back)
reads what the clear and the slot-1 draws (a fade's far Z) wrote. A bisect can land on a commit that removed an
accident (a stale frame that happened to agree) rather than one that added a bug: read what the failing read
actually reads before fixing the bisected change.

**Gates** (each commit, and again after merging port main 2c0a65c9, then d62c8414): `check_no_disassembly.py --staged` clean;
`make -j8 INC=1` zero warnings; far_light_readback PASS (tools/test_far_light_readback_reference.py run directly: another lane's sweep held the
shared sweep lock; no baseline entry);
test-status-field-reference, test-status-gs-page, test-status-hub-ui-reference, test-status-pages-reference,
test-gs-replay-residue, test-newgame-control (9.599849) PASS. No emulator run: the original's side is the kept
software-renderer recording (decomp `build/fork_refs/far_light_readback/g76_area21_prep.json`) and the kept status
captures read above.

## 72. Lane FIN-CAPS round 14 (2026-12-08): K5's shots at the return visit's hostile, the gun's swing bound, K16's pixels, L07's rooms reconciled

**How.** As sections 64, 66 and 69 (`creatures_capture.py` jobs, `find_compare.py`, captures kept in decomp
`build/fork_refs/fincaps/<job>/`, the poke build for placed jobs: `--bin <poke build> --poke-shift 2`, so every tick
but the placement's own row compares). New in `creatures_capture.py`: the `gunat` step (aim at a fixed point: the body
turned toward it, R1 20 ticks, the kill aim's yaw / pitch steered on the gun node's +0xA0 / +0xC0, a button pressed
2 ticks on target or after 150 aiming ticks, then R1 let go 40 ticks before the next aim: after a shot the kill aim's
pitch no longer follows the stick). New in `find_compare.py`: a record's `hit` (its +0x36 halfword) is compared.
New in the port (comparison only): AREA11's records in the creature trace (`em_area11_bindings_trace_image`: the
node's +0x28 / +0x2A / +0x34 / +0xA0, which live in the node, not the record image). New constructed card:
`x_cut_g49` (build_start_saves.py: g49 with area 11's taken bit 0x50, as the first visit's cut leaves it).

**K5: closed.** AREA11's return visit (entry 3) has no creature behaviour; its one hostile is the security gun 0x825940
(pool [4] on g49, lifecycle 4 because event flag 0x30 is 0xFF) with its cable 0x827490 [5] and lamp 001C5680 [40].
A hit is the gun's +0x36 (consumed the next tick into the alert block, +0x208 = 480).

| Job (card) | Ticks | Result |
|---|---:|---|
| fc_k5c_g49_gl1 (x_gl1_g49), placed on the roof at (469.9, 270, 290) | 899 | walks west to the parapet (stalls at x 456.6), aims at (387, 224, 295.5) and fires the grenade launcher: four rounds (the 0018AF50 round leaves above the sight's line; one family passes 11 above the gun, the other hits the pillar), the fourth **hits the gun at +777** (+0x36 0x50, alert 480); **all 899 ticks equal** (player, position, rand(), camera, the gun's and cable's state, position, HP and hit) |
| fc_k5c_g49_icpt (x_icpt_g49) | 899 | the interceptor unit fires the same round on the same path (no lock target): the same hit at +777; **all equal** |
| fc_k5c_g49_missile (x_missile_g49) | 899 | two missiles hit (+0x36 0x118, at +306 and +485); **all equal** |
| fc_k5c_g49_shot (x_shot_g49) | 899 | two shells hit (+0x36 0x19, at +336 and +606); **all equal** |
| fc_k5c_g49_flame (x_flame_g49), placed on the yard north of the pillar (387, 184.8, 305) | 899 | the flamethrower's bursts at the gun 47 units up: no hit, as the code says (below); **all equal** |
| fc_k5c_x_cut_g49 (x_cut_g49) | 599 | the gun after a first-visit cut: the cable's lifecycle 0 reads taken bit 0x50 and puts the gun in lifecycle 2, whose swing runs every tick (+0x1FC toward -pi/2) and drives the lamp; **all 599 ticks equal** (gun and lamp) |

The flamethrower cannot hit the gun: its burst (001E3630) writes no damage; damage comes from the hazard passes, and
001A9000 takes class-4 targets only with +3 in {6, 0xA, 0xC, 0x18, 0x1C, 0x1E, 0x1F, 0x2A, 0x50} while 001A97B0 takes
class-7 targets (the list 001B1D60 fills). The gun is class 4 with +3 0x1A. Rounds cannot reach the cable: the first
visit's aim_10 (decomp CAPTURES_C10.md) put six rounds on the pillar's face at the strand's x, the cable unhurt; the
knife at its foot cuts it (aim_11), here fc_k5c_g49_cut on the return visit.

**Port bug fixed: the gun's swing (lifecycle 2) on the return visit.** Its lamp view r_child_220, the bone copy
00102958 and the scratch word 0x70003A20 were not bound (SECURITY_GUN.md 5.1 listed it as a fail-stop), so a return
visit after the cable was cut, on either visit, stopped the game at once ("an unbound worker or view was reached",
FAULT at 007ACCDC): reachable by any player who knifed the cable on the first visit. Bound in em_area11_bindings.c's gun
workers from the original's use (the lamp record at the gun's +0x220 found in the pool, its live slot 3 and node +0xA0;
00102958 copies the gun's bone 3 +0x90 into the lamp's slot 3; 0x70003A20 goes to the player closure's store when
written). Evidence: fc_k5c_x_cut_g49 and fc_k5c_g49_cut equal (above); test-security-gun-rest-reference,
test-script-door-fan(-reference) and test-area11-return pass.

**K16: the haze's pixels with the camera on [58], closed.** The port played fc_l15b_g47_haze_face's card, pad and
heal writes (the poke build) with `--gs --field 0 --gs-add 1` and its fields were compared with the software-renderer
stops of fc_l15c_g47_haze_face_sw (section 54: the camera behind the player looking at the creature [58], its ring
in view):

| Haze frame | Port field (counter) | Against | Result |
|---|---|---|---|
| +6480 | c8180 (FRAME_1 FBP 0) | stop 2, FRAME_1's buffer | **0 pixels** (114,688 equal, alpha included) |
| +6500 | c8200 | stop 2 | **0 pixels** |
| +6520 | c8220 | stop 2 | **0 pixels** |

The dumps are keyed by engine counter (`c<control's counter + F>`); a field is whole at the frame end after its row,
so `--gs-add 1` (FIN-CAPS round 9's option) puts the port's dump on the compare tool's own pairing; without it the
three dumps equal stop 1's buffer at FBP 0x38 instead (114,688 each: the field of the row before). Logic: 6521
ticks equal but the heal writes' 18 health windows (section 40). The frame index: a recapture with card_idle 62
(`fc_k16b_g47_haze_face`, kept; the LOAD GAME ends three ticks later, D_00810E80 flipped at the stops) plays the same
rows (6521 ticks equal) but its fields are other pictures (88 to 91 % against the port at any stop and buffer, also
one frame on): the drawn picture depends on the load's end phase beyond the compared rows, and the port, which loads
at host speed, draws the default (card_idle 60) phase's pictures exactly. So here the default capture is the one on the
port's index, unlike the K4 sight cards of section 68.


**L07: the 78 rooms reconciled (item 3).** Section 18's 78 destinations: 53 were played by K13 (sections 42, 45, 51,
64, 66, 69). Section 46 left 25 covered by the entry-byte review only; 13 of them are entered by a compared recording:
the guided chain (1463 of 1463 takes exact) enters AREA02 sub 1 entry 2 (g51), AREA07 sub 0 entries 7, 8, 12 and
sub 3 entry 1 (g19), AREA16 sub 0 entries 2, 3 (g62 / g67) and sub 1 entry 1 (g67), AREA22 entries 3, 4 (g31); the
user's takes run1 / test1 enter AREA01 sub 0 entries 8, 9 and AREA11 entry 2. The other 12, played now with K13's
recipe (placed jobs on the poke build, `--poke-shift 2`; a move into another area compared from each side's arrival
with `--resync`, the port loading at host speed):

| Job (card) | Destination | Result |
|---|---|---|
| fc_l07a_a0700_slider3 (a07_00, placed) | AREA07 sub 0 entries 10, then 9 (slider id 3 both ways) | room moves at +432 / +763 on both; **1499 ticks equal** but the placement row |
| fc_l07b_k0101_door15 (k01_01) | AREA01 sub 1 entry 0 (from AREA00) | the same load tick; **513 ticks equal** from the arrival |
| fc_l07c_g49_door0 (g49, placed) | AREA11 entry 1 (door [0] on the return visit) | **1199 ticks equal** but the placement row, the security gun's seven hits on the player included (after the three fixes below) |
| fc_l07d_g51_door5 (g51) | AREA01 sub 1 entry 5 | **499 ticks equal** from the arrival |
| fc_l07e_area02_door5 (area02) | AREA01 sub 0 entry 5 | **536 ticks equal** from the arrival |
| fc_l07f_a0400_slider35 (a04_00) | AREA02 sub 0 entry 4 | **566 ticks equal** from the arrival |
| fc_l07g_g50_slider4 (g50, placed) | AREA01 sub 1 entries 8, then 9 | room moves at +245 / +582 on both; **all equal** |
| fc_l07h_g50_door11 (g50, placed) | AREA02 sub 2 entry 0 | 480 ticks from the arrival equal but one camera word on one tick: D_00810240 at +280, the first tick of a creature's grab (+4 2 +5 13), 41.755 against 42.793, equal again after. **Open** |
| fc_l07i_a0201_door22 (a02_01, placed, both seal bits written) | AREA01 sub 0 entry 3, then AREA02 sub 0 entry 0 | the first door: the same load tick, equal through the arrival until the replayed pad's next press (+33: the pad is indexed by time and the port's load is 208 ticks shorter); the second door is reached on the original only (+878). **AREA02 sub 0 entry 0 not compared** |
| fc_l07j_a0105_door14 (a01_05, placed) | AREA02 sub 0 entry 0 alone | kept, but door [14] stayed shut (sub-state 0 after 241 ticks, also in a scout with the seal bit D_00810843 written): the placed approach does not reproduce fc_l07i's |

**Port bugs fixed (item 3).**
- **The return visit's weather (em_area11_bindings.c tick_weather, em_snow_runtime.c).** 001E55F0 reads D_008106C8
  every call (001B0070); the port's AREA11 branch used the manifest's load-time flags (0x10) instead. The first visit
  has 0x20081910 (the 0x10 group), but the return visit's spawn records give 0x20089944: the 0x40 group, whose new
  intensity target is 65 + 30 r (not 60 + 15 r) with the burst timer, and whose 0x0C000060 bits make 001E55F0 draw
  001E5AC0, not 001E67C0's tiles. AREA11's branch also never stored D_008106BF (the intensity), which 001DE920 (the
  return visit's particle packet, 160 rand() a tick) reads for its spread: the port read 0. Found from fc_l07c's
  one-call rand() split at +1057 (the port called one extra rand() in counter 0xA74: the weather's second retarget
  came early). A scout with the intensity byte and D_008106C8 (`CREATURES_XSPANS`) showed the original's
  intensity climbing to the 65 + 30 r target from the same random value, exactly over 330 ticks. Now the flags are
  read live, the 0x0C000060 case takes the outdoor call (its 001E5AC0, as AREA13's), and the 001E67C0 branch stores
  D_008106BF. Evidence: fc_l07c all equal; the K5 jobs (section 72 above) unchanged; test-area11-return (g49 4841 of
  4841 and g50 on the row), test-weather-reference, test-snow-tiles-reference and test-newgame-control pass. The
  return visit's snow pictures are not compared (no GS capture there).
- **The gun's latched miss (em_area11_gun_live.c `composition()`).** In lifecycle 1 the gun stores a scratchpad word
  (0x70003910) the aim / fire composition does not map; the composition latched that address as its fault, and the
  next read (0x700031A0) failed, stopping the game when the gun saw the player ("FAULT at 700031A0"). The module
  serves that word, so a miss on a clean call (no depth, no earlier fault) is cleared.
- **The gun's shot on the player (em_area11_gun_live.c `player_vitals()`).** The shot writes the player record's
  +0x224 = 5.0 and +0 |= 2; between stages the record's +0x220..+0x22F live in one storage elsewhere
  (EmAimFireLive's vitals), and the stage's vitals load overwrote the write: no damage, and the +0 mark stayed set, so
  every later shot skipped the player. Those four words are now served from that storage. Evidence: fc_l07c (health
  55 to 20 over seven hits on the original's ticks); test-security-gun-rest-reference passes.

**Left (item 3):** AREA02 sub 0 entry 0's comparison (a door step after a host-speed area load needs the pad shifted
by the load's length, or a card in AREA01 sub 0 whose approach opens door [14]); fc_l07h's camera word on the grab's
first tick.

## 73. Lane SOUND-10 (2026-12-08): the IOP's PCM input path (L09; the movies' volume and route, BVOL 0 and ADMA off at a movie's end)

**What was translated.**
- **IOP side.** From the decomp's C, with the driver module read locally:
  - the sound driver's handlers for 0x46..0x4F (dispatcher targets 0x1060..0x15F4);
  - its channel-1 callback 0x580 and the record mixer 0x3030 (`em_iop_stream.c`);
  - core 1's Auto DMA, modelled on the input area's 256-sample halves (Sony, SPU2 Overview v6.0 2.2.1 p. 28;
    BVOL 2.2.2).
- **EE side.** The movie player's feed (`em_stream_lanes_original.c`, bound in `em_stream_live.c`, run from
  `em_frontend.c`'s movie pump): 002063B0, 00206470, 00206500, 002065D0, 00206770, 00206810, 00206970 and
  0011A938, over the sound object D_002DF800, the EE ring D_006FE540 and the IOP buffer D_00275B4C. Faults stay
  faults: a division by zero, the mixer's end-offset path, and modes 0 and 3 of 002065D0.
- **Removed.** The host stand-in `em_movie_sound` and the stage's 0x7FFF input factor. Core 1's input is now the
  driver records' mix, and BVOL, MMIX and the ADMA come from the commands.
- **Full description.** IOP_STREAM.md "The PCM input path" (and the command table rows); SPU2_OUTPUT.md;
  SOUND_SECOND_HALF.md 5 item 14.

**What it fixes, with evidence.**
- **The movies' volume and route, stereo and mono.**
  - Stereo: 00206520 sets records 0 / 1 to (0x7FFF, 0) / (0, 0x7FFF).
  - Mono (D_0081011C set): both records get 0x3000 / 0x3000, so both blocks go to both sides.
  - The 0x7FFF the SPU2 tap showed on the movie input is this record volume, applied by the mixer before the
    SPU2.
  - `make test-iop-stream`: every handler and the callback against the driver's own instructions, the mono
    words included.
  - `make test-movie-sound-reference`: 318 new feed cases against the EE's instructions (the oracle traps a
    division by zero, which the original never checks).
  - Mono is proven at the instruction level only. No mono capture was taken, because the stereo capture already
    pins the mixer and the mono case differs only in the words.
- **Placement, against the fork's boot capture** (decomp `build/fork_refs/spu2_voice/boot_movie`, kept).
  `make test-iop-pcm-input` (new: `tools/test_iop_pcm_input_reference.py`, `tests/iop_pcm_input.c`, about 9 s).
  - **How it runs.** It scripts every driver tick and RPC exchange at its tap sample, calls the movie
    functions natively and feeds the decoder's PCM.
  - **Result.** The port's core 1 input equals the original's on 8,848,864 of 8,848,866 samples. The other 2
    are inside the stop's tick: the port runs a tick's commands at its first sample, the original's ADMA write
    comes 2 samples later, and the masters are already 0 there.
  - **What it pins.** The first boundary 244 samples after the tick that ran 0x46 (the original's start 6
    samples into that tick, then 238), the 256-sample grid and the 768-sample latency.
  - **The silent first 6,144 PCM frames.** 002065D0's first pass after the key-on reads a stale driver offset of
    0 and overwrites them. They hold sound, so SPU2_OUTPUT.md's "all -1..0" is corrected.
  - **Mutations.** The records' volume ignored: 4,703,179 differences. One half less latency: 7,613,732.
- **BVOL 0 and ADMA off at a movie's end, from the same code path** (00206320's 0x47).
  - The boot capture: the port's BVOL writes at samples 1,090,036 and 8,813,714, the event log's at 1,090,042
    and 8,813,716.
  - All 8 kept movie ends (decomp `build/sndpics/orig`): the port stops with ADMA off and BVOL 0, and the
    offsets after the stop are 0 at all 8. The offsets at the stop equal the original's at 5, are one half
    apart at 1 (g11, a late loop top), and are not in the capture at 2.
  - **Finding.** At the movie ends the original's loop top reads a status reply one exchange old. The backend
    does not model this; the check compares the stop exchange's reply.
- **The Original output, end to end.**
  - `make test-spu2-movie-route`: the stage over the records' mix equals the fork's output (0 differ; the
    decoded PCM unscaled: 4,697,491; masters held through the mute: 4,092).
  - `tools/test_replay_movie_audio.py` (rewritten; in `make test-movie-field`): the replayed New Game movie's WAV
    is silent until 1,860 frames after the key-on step's first frame, then holds PCM frames 6,144..25,267 bit for
    bit as the stage plays them, then the tail mute's silence. The dry mix also passes.

**The New Game switch's state test** (`tools/test_new_game_switch.py`). The movie's PCM now lives in modelled
memory.
- **What differs.** The two routes play different movies (the title route also plays the intro) and skip the
  game-task movie at different frames (31 vs 133 steps). So the EE ring, the IOP buffer, the driver's staging,
  the Auto DMA's halves and counters, the PCM command count and the running SIF DMA id (with the sound bank's
  copy D_002821A0) differ.
- **What changed.** The image gains a `movie_leftovers` block that names exactly these ranges
  (`em_stream_live_movie_leftovers`, `em_iop_stream_pcm_leftovers`), and the test accepts them with that reason.
  The next 0x46 clears the staging and the Auto DMA's start resets the halves. The `iop` DWELL count rises to 5
  for `adma.next` (a sample of the IOP clock).

**Not done.**
- Goal 3, the movie stream's read and stop timing under the drive switch (SOUND_SECOND_HALF.md 5 item 13). The
  Original default is unchanged (host speed).
- The reply's age at the movie ends (above).
- A mono capture.
- No emulator was run: the kept boot capture and the 8 kept movie ends were enough.

**Port main's guided chain (found here, not this lane's code).** After merging port main 38bce6c6, the guided
chain stops at segment 25 of 1464. The status GS page faults: "a slot-1 DMA tag other than CNT / NEXT / REF /
REFS: tag 00368CD0". Port main alone (38bce6c6, built in a scratch worktree) stops at the same tick with the
same message. That is fin-sweep-13's new `em_sgp_memory_frame` path for frames without a picture (section 71),
whose gates did not include the chain. It still stops there after merging port main c88dd17f. This lane's own
commit before the merge (16d8c737, built in a scratch worktree) passes the whole chain: 1463 of 1463 segments,
676,358 ticks exact, as SOUND-9 left it. So the movie feed's SIF DMAs and the frontend's movie changes moved no
frame and no exchange. The status GS page fault is for its owner lane (fin-sweep-13).

**Two baseline entries owned by this lane** (coordinator, 2026-12-08). Both came from SOUND-9 (15c2a8cd) and were
on `tests/sweep_baseline.json`; both are now removed.
- **`make:new-game-switch`.** The word at +0x401fd0 is the driver's host count `pcm_input_commands` (15c2a8cd
  added it). The title route runs the intro movie's PCM commands too, 30 against the switch's 15. It is now one of
  the named `movie_leftovers` ranges above, and the test passes.
- **`make:unfilled-slots`.** `EmStreamLanesWorkers|w_00204080` is 00206210's "D_00275B4C < 0" branch. It gets a
  ledger entry in `tools/unfilled_slots.json` with the proof:
  - the only live caller passes `S.irx_buffers[2]`, written once at the boot by `em_iop_stream_boot_buffers`;
  - `iop_heap_alloc` returns a block below 0x200000 or faults, and a fault fails the boot before any entry can
    run;
  - so the argument is never negative in the port.

**Library lessons** (decomp `docs/LIBRARY_INBOX.md`, sound10):
- a stale RPC status at a stream's start;
- anchoring a capture's event cycles once and rounding up to samples;
- unsigned range checks;
- route-dependent leftovers in state tests.

**Gates** (after merging port main 38bce6c6, and again after c88dd17f and cdda48a9; the chain stops at the same
status GS page fault on each merged tree):
- `check_no_disassembly.py --staged` clean; `make -j8 INC=1` zero warnings.
- PASS: test-newgame-control (9.599849), test-movie-sound-reference, test-movie-exchange-order, test-iop-stream,
  test-stream-lanes, test-spu2-voice, test-startup-audio, test-replay-audio, test-spu2-movie-route,
  test-attract-demo, test-fade, test-iop-pcm-input (new), test-movie-field (the replay audio check),
  test-new-game-switch, test-unfilled-slots.
- The guided chain, as above: 1463 / 1463 on the lane's own commit; on the merged tree it stops at main's status
  GS page fault.

## 74. Lane FIN-CAPS round 15 (2026-12-08): L07's last two rooms, the pad anchored on the area load's end

**How.** As section 72 (`creatures_capture.py` jobs, `find_compare.py`, the poke build for placed jobs with
`--poke-shift 2`, captures kept in decomp `build/fork_refs/fincaps/`). New scouting option in `creatures_capture.py`:
`CREATURES_MEMWATCH=<hex addr>:<hex len>,...` logs every write that changes those bytes from control, with its
PC and return address (the fork's memwatch; `memwatch.json` in the scout's folder).

**`find_compare.py --pad-anchor N` (new).** The pad script is indexed by frames from control. The port loads an
area at the host's disc speed (CLAUDE.md), so after a door into another area the original's next presses reached
the port's player that much later after its arrival. That is why fc_l07i's second door was never taken in the
port (section 72). The option anchors the replay on each of the first N arrivals (an area, sub or entry change
followed by control). It plays the job, takes the port's arrival in the script's own clock (the trace's `t`, which
stands still through the port's load: fc_l07i's first door, the arrival at row +462 is script frame 365 against
the original's 670), and moves the pad rows from the original's arrival on by that difference. A row carrying the
original's pad state at the arrival is added, and rows of the load's frames that would land after the moved
arrival are dropped. It then plays again and puts the anchor on the row with the first pad change after the
arrival on both sides (fc_l07i: +2 rows; fc_l07f and fc_l07h: 0). After the runs it compares from control and
again from each arrival, each side from its own. Comparison only: the pad's presses keep their distance from the
load's end, as a player waits for the room to appear.

| Job | Destination | Result |
|---|---|---|
| fc_l07i_a0201_door22 (`--pad-anchor 2`) | AREA01 sub 0 entry 3, then AREA02 sub 0 entry 0 | from the first arrival: equal through +302, the second door at +208 on both; from the second arrival (AREA02 sub 0 entry 0): **1147 ticks all equal**. L07's last room |
| fc_l07f_a0400_slider35 (`--pad-anchor 1`, a check) | AREA02 sub 0 entry 4 | 566 ticks all equal from the arrival, as before |
| fc_l07h_g50_door11 (`--pad-anchor 1`) | AREA02 sub 2 entry 0 | **480 ticks all equal** from the arrival after the fix below (before: the camera word D_00810240 on one tick) |

**Port bug fixed: the camera's ceiling word on the grab's first tick (em_area01_player_view.c).** D_00810240 is
the camera block's +0x60, which 0018D330 sets from an upward probe at the player's +0xB0 (the hip, D_00810360).
At fc_l07h's +280 the beast's 00149B50 grabs the player and calls 00182F90, which adds the move to the player's
+0xA0, +0xB0 and the scratchpad hip. A scout with the player's two quads and a memwatch on +0xB0 showed it in the
original: the grab tick's write of +0xB0 comes from 00182F90 called from 0x00149E30, before the camera stage,
and the camera's value (41.755) follows from that hip. In the port the live host runs 00182F90 between two
player views: the pose host's hip and the position moved, and the next view projected the moved hip into the
record. But the view's commit restored the record's own +0xB0, which the camera reads (em_camera_live's
player_refresh). So the camera probed from the old hip for one tick (42.793) until the next player stage
rewrote it. The original has one word there. The commit now keeps a hip the view holds unlike the record's own
(an owner's move: 00182F90's align, 00183010's push) in the record as well. Evidence: fc_l07h all 480 ticks
equal from the arrival (the camera block bytewise); test-area01-player-view-reference,
test-area01-runtime-reference, test-area11-return and test-newgame-control pass; the guided chain
`g17 --steer g45` (AREA14's ride, whose callback 0x825C40 pushes the hip every frame, through g58) as section 22
recorded it: g45 667 / 1819 (the card stretch), g46..g58 all on the row. After the merge of main (lane
MAKE-TARGETS' fixes) test-area01-frame-counter-view and test-player-states-host build and pass too.

**L07: closed.** All 78 destinations of section 18 are compared row for row: 53 by K13, 13 by the guided chain
or the user's takes, 12 by sections 72 and 74.

## 75. Status after consolidation (2026-12-08)

Lane FINISH-AUDIT, against port main cdda48a9. No code changed. Every C / H / L / R / K row was re-read with the
sections it cites and every later section that names it (a grep of the row id), and its state was taken from what
those sections show, not from the row's label. Each status cell now starts with that state and its evidence; the
older text stays after "History:". Sections 73 and 74 belong to other lanes and are unchanged.

**Rows whose state or cell changed.**

| Row | The cell said | Now | Evidence |
|---|---|---|---|
| C04 | Closed, but "the glow's drawn pixels cannot be compared yet"; lane a bare FIN-SWEEP | **Closed**, lane done | sections 44 (`g60_hub_latched` equals the original's stream replayed), 49 (the replay equals the fork's buffer) |
| L07 | Closed, with rounds 14 / 15 run together | **Closed** (restructured) | sections 72, 74 |
| L09 | "no lane item open; 5.8 is a user decision" | **Closed for code; one user decision** (5.8) | sections 39, 47, 61, 70 |
| L11 | "the per-load frame count against the original is open" (the closure sat in the lane cell) | **Closed** | sections 18, 36 |
| L13 | "the port 13 even with the recorded drive timing" (the closure sat in the lane cell) | **Closed** | sections 25, 36 |
| L15 | "Closed for the fault; pixels not compared" | **Closed** | sections 22, 59, 65, 72 (the eleven shadow files installed) |
| L18 | Closed; lane a bare FIN-SWEEP, effort L | lane done | sections 44, 48 |
| R09 | "User / platform, not a code row" | **Waiting on the user** (a hand check; what the run does) | DAMAGE.md section 2 |
| R10 | "Enhanced only; user decision" | **Deferred by user rule (Enhanced)** | user rule |
| R11 | "User decision" | **Waiting on the user's decision** (the four options) | LAUNCHER_OPTIONS.md |
| R12 | Closed; lane a bare FIN-SWEEP, effort S | lane done | section 35 |
| K3 | "Mostly closed ... Left (user)" | **Closed for C04; one part never captured** (optional) | sections 36, 55, 59, 65 |
| K4 | "Units closed, sights open" | **Closed** | sections 42, 65, 68, 69 |
| K5 | "the units played ... Left: shots" | **Closed** | section 72 |
| K6 | "Closed for the skips" | same, plus the CROSS line marked optional | sections 14, 35 |
| K7 | "Partly closed ... Left (user)" | **Closed for its rows; two hit states never captured** (optional) | sections 64, 66, 69 |
| K8 | "Closed but K17, K20, K23" | **Closed** | sections 64, 66, 69 |
| K13 | "Open (user or a later lane)" | **Closed** | sections 42-69, 72, 74 |
| K14, K18, K21, K22 | "made / done by lane ..." | **Closed** | sections 26, 31, 29, 30 |
| K15 | "Covered by constructed captures" | **Closed by constructed captures**; own aim optional | sections 20, 31, 72 |
| K16 | "Left (user)" | **Closed** (0 pixels) | section 72 |
| K17 | "still open after lane LASTSTATES" | **Closed (constructed)** | section 64 |
| K19 | "the swipe ... are done" before "Closed" | **Closed** | section 36 |
| K20 | "Left (user)" | **Closed (constructed) for the fall**; the hold optional | section 66 |
| K23 | "Left (user)" | **Closed** | sections 64, 69 |
| K24 | "made ... without the status ... Left" | **Closed** | section 64 |

C05, C06, C07, C09, C10, C11, L02, L03, L08 and R01 were already closed; their "Optional: K..." notes now say which
captures were made since. Section 2's counts table now covers every lane's rows; section 6 lists no open row for
FIN-SWEEP; section 7's status paragraph is current.

**Still open for code work.** No row is. Two items outside the rows were (both closed by FIN-CAPS round 16,
section 77):

| Item | What is left | Next step | Needs an original capture |
|---|---|---|---|
| 001AC3B0 (Appendix A, section 8.1's one open row: the title flow's teardown before the intro movie) | **Closed** (section 77): test-boot-screens-reference part 4 runs the original's 001AC3B0 under the movie phase against em_startup (it found the D_00282157 wait, fixed). The title's first drawn field is compared (decomp `build/gspics/orig/boot_title`): GS-exact since section 78 (001AC7F0 through the GS model; every captured title field, the cursor states and the idle fade-out 0 pixels) | none | no (made) |
| AREA11's return-visit snow (found by section 72's fix) | **Closed** (section 77): g49 rows 300 and 2400 pixel-exact (114,688 of 114,688) after two fixes: the flag-0x30 manager's D_008106C8 published before 001C1DC0 / 001FAE70 (a second weather node), and the weather clamp's gate read from the byte 0x70003B8D | - | no (made) |

**Optional captures** (each row is closed by an oracle or a constructed capture; a lane can make these without the
user, and none blocks the finish line):

| Row | Part never captured | Next step | Needs an original capture |
|---|---|---|---|
| K3 (C04) | ~~an area change while latched, with a sound capture~~ **made** (section 79: fc_k3f_a03c03_door24) | - | made |
| K7 (L02) | ~~00222AD0 (+5 6) and 00222580 (+5 5)~~ **made** (section 79: fc_k7h_g47_hanghit, fc_k7f_g39_facehit) | - | made |
| K20 (L03) | ~~a large creature's fall while it holds the player~~ **made** (section 79: fc_k20h_a0800_grabfall) | - | made |
| K6 (C08) | ~~START while a line waits for CROSS~~ **none exists** (section 79) | - | no |
| L09 item 13 (optional switch work) | the drive switch does not time a movie's stream reads (the Original default answers at host speed, by rule) | record each movie's stream-read and stop timing with the drive replay recorder and serve them to the field model's opening and teardown (SOUND_SECOND_HALF.md 5 item 13) | yes (the fork's drive tables) |

**Waiting on the user.**
- **R11, the streak decision**: (a) keep the port's drop of the one primitive whose VU1 operand is zero, (b) the
  emulator's IEEE values, (c) measure a real PS2 first, (d) another rule (LAUNCHER_OPTIONS.md). The user asked on
  2026-12-07 for it to be explained again, with a picture, at a later checkpoint.
- **L09, SOUND_SECOND_HALF.md 5.8**: a sound's key-on and key-off in one exchange (AREA17 0x411): keep the port's rule
  (the key-off is lost), model the IOP's sub-sample timing, or a fixed choice per sound id (LAUNCHER_OPTIONS.md).
- **S01, core 1's reverb DIFF source pair** (section 33): follow the emulator, decode core 1 like core 0, or measure
  a real PS2 first (LAUNCHER_OPTIONS.md).
- **R09, by hand in the thorough run**: vibration on in OPTIONS, a controller with motors on macOS, a few hits
  taken; say whether the pad rumbles on each (the game side, 001B61C0, is proven).
- **The thorough run's optional plays** (welcome, not required): K15 (missiles at enemies in two or three areas,
  one detonated with Square, one left to fly out), K17 (run straight away from a stalking heavy beast in AREA14 until
  it jumps aside), K18 (a leaper killed with the player's own weapon), K7 (a fall from a tower top; a hit while
  hanging from a ledge), K20 (a large creature led off a ledge, once while it holds the player); the constructed
  forms of K7's and K20's parts are made (section 79), and K6's CROSS line does not exist. Then the goal's next step: the user's thorough run and Claude's guided run
  through the port.

**Deferred by user rule.**
- **R10** (Enhanced): the GPU renderer path's sea grid +0x1E8 and the DOF pass 001DDE10; the Original profile draws
  both in the GS model.
- **R08** (the macOS lane's row): not deferred work: closed by the macOS lane round 7 (port 17edcee4; both screens
  translated, live and byte-equal to the fork's GS memory; `make test-card-screen-reference`,
  `make test-card-check-screens`). A real memory card is platform: the port's host volume stands in. The macOS lane's
  other rows (PB1-PB4, S01, L09) are closed as their cells say.
- Out of the finish line by the user's rule (no rows): other platforms, iOS, icons, signing, the launcher, Enhanced.

Not rows and not open: section 32's four verification debts are all settled; section 67's 3,168 Z32 words of probe
24 are a conformance case the game never draws (its Z is 24-bit; GS_EXACT.md 8.1).

## 76. Lane CHAIN-FIX (2026-12-08): the guided chain stopped at g02's map pick-up; the slot-1 walk of a frame that drew its picture

**The regression.** On port main from 38bce6c6 (the merge of section 71) the whole guided chain
(`watch_takes.py --check --root ../extermination-decomp/build/guided_play g01_title_newgame`) stopped in its 25th
segment, frame 7170, with "status GS page: fault: a slot-1 DMA tag other than CNT / NEXT / REF / REFS: tag 00368CD0"
(16d8c737 on sound10: 1463 of 1463). The frame is the third of g02's map pick-up script (take rows 3957..4045, beat
br_01_map_item), and every frame of that script faulted the same way, with and without `--render`.

**The cause.** Two things together. (1) Section 71's `em_sgp_memory_frame` runs in every step V with no world frame
recorded, and it walked the kicked list's slot-1 segment before `em_gfx_gs_memory_gif` decided whether the frame
reaches the GS model's memory at all. The pick-up script's frames are drawn by the GPU renderer (the backend's
"drew a picture" test is true on all 82 of them, both modes), so the walk's result was thrown away, and before
38bce6c6 nothing walked these frames. (2) The walk refused the tag it found, and the refusal rested on a label:
"001D2300's segments hold none". The tag is a CALL (id 5) to 0x0023C750, the VU1 object kernel, preceded by a REF
of 8 quadwords of D_00816440 and a REF of 1 quadword of D_00275674's block. That is 001D38A0 -> 001D37D0 ->
vif_append_ref_tag (001D2090, byte-matched C: a REF of one quadword, then a CALL tag of qwc 0 to the kernel)
appending an object unit to channel 1. The segment is sent by the VIF1 channel in source-chain mode (001D21E0,
byte-matched), and that walker takes CALL and RET (two-deep address stack) and END. So this is a tag kind the
original's walker accepts, on a frame whose list the port's model does not take.

**The fix** (em_status_gs_page.c, em_gfx.h and the four backends). New `em_gfx_gs_memory_wanted` (Metal: a GS model
and no picture drawn; offscreen: a GS model, no recorded world frame or shown field; d3d12 / Vulkan: 0). The same
test `em_gfx_gs_memory_gif` already made, now asked before the walk, so a frame that drew its picture some other way
is not walked. `slot1_gif` now walks CALL / RET / END as the VIF1 source chain does (as `list_gif` already did): a
CALL pushes the tag after its data and jumps, RET pops (an empty stack ends the transfer), END ends, and the
segment-bound checks apply at depth 0 only. A picture-less frame whose slot 1 CALLs a VU1 kernel still stops, now
with a message naming why ("a slot-1 CALL's target is not in the render context's storage (an object unit's VU1
kernel: this walk runs no VU1 program)"): running such a unit's VU1 output into the memory would be `unit_gif`'s
job, and no recording has reached that case. GS_EXACT.md section 11 is updated.

**Port code changed:** src/game/em_status_gs_page.c, src/em_gfx.h, src/gfx/metal/em_gfx_metal.m,
src/gfx/offscreen/em_gfx_offscreen.c, src/gfx/d3d12/em_gfx_d3d12.c, src/gfx/vulkan/em_gfx_vk.c; docs GS_EXACT.md 11.

**Gates:** the whole guided chain (the command above, the recorded drive timing): 676,358 ticks compared, all on
the recording, **1463 of 1463 segments exact**, no fault (67 minutes); `make test-far-light-readback-reference` PASS (every transfer's point, source and status;
in phase its decision, coverage and Z; the flare calls); the sweep's far_light_readback is the same script (`tools/test_far_light_readback_reference.py`, its 900 s cap; the
sweep itself waited on another lane's sweep lock, so the make target's run stands for it); test-newgame-control PASS (9.599849);
`make -j8 INC=1` zero warnings; `check_no_disassembly.py --staged` clean; the staged index builds in isolation.
No emulator was run.

## 77. Lane FIN-CAPS round 16 (2026-12-08): the return visit's snow pixel-exact, 001AC3B0 under an oracle, the title's field

**The return visit's snow (section 75's item).** Section 72 made the return visit take the 0x40 weather group live,
but its pictures were never compared. Captures (software renderer only during each capture, restored after; all
kept in decomp `build/gspics/orig/`): `g49_snow_gs` (take g49 rows 300 and 2400, GS memory, GS stream and RAM),
`g49_snow_ram` (rows 0, 100, 200, RAM), `g48_wx_ram` (g48 rows 19880 .. 26826, RAM), `g49_wx_bisect` (rows 600 ..
2100, RAM) and `g49_area11_area01` (rows 300, 1200, 2400). The port's side is the continuous chain
`guided_chain.py g17 --steer g45 --until g49` (g45 to g49 in one run): a chain started from card g49 cannot have
the original's weather history, because how many weather nodes the area holds depends on the loads before it.
Two port defects, both fixed:

- **A second weather node from a stale flag word (em_area11_bindings.c, flag30_publish_c8).** The AREA11 flag-0x30
  manager (00823CA0, em_flag30_manager_tick) keeps D_008106C8 in a working copy and stores it back after its calls.
  In the original, its own store comes before 001C1DC0 (state 0: `&= 0xF1FFFF8F`; the script's end: `|= 0x40`, then
  001C1DC0 and 001FAE70). Both callees read the word: 001C1EA0 picks the weather group that 001EFD20 spawns, and
  001FAE70 picks its cue. The port called them with the old word, so the return visit's load spawned one more
  001E55F0 node than the original. The manager now publishes its copy to the scene before either call. Evidence: the
  pool's weather nodes are slots [27] at the load, [15] by g48 row 25255 and [14] by row 26790 in both games (g48
  rows 19892, 25262, 26795). Their blocks (+0x1F0: phases, drifts, intensity, target, rate, seed, burst wait) are
  byte-equal at g48 rows 19892, 25262, 26795 and 26826 and at g49 rows 0, 100, 200 and 300. The rand() difference at
  g49 row 165 is gone; g49 is on the row to its end (4841 compared rows).
- **The weather's target clamp read the frame variant, not the byte (tick_weather).** 001E55F0 clamps its target to
  90 while the scratchpad byte 0x70003B8D is non-zero, reading the byte during the pool walk. The port passed "this
  frame runs the cutscene variant" instead. A script in the same walk sets the byte one tick before the variant
  changes, so at g49 row 1707 the original clamped nodes [14] and [27] one tick earlier than the port. Node [15]'s
  target was under 90, which is why it alone stayed equal. Intensity then differed by about 0.009 at row 1800, and
  phases and drifts by about 1e-3 at row 2400. Found from `g49_wx_bisect`: equal at rows 600 .. 1500, apart from row
  1800. The port's trace showed both targets set to 90 at row 1708 with s8d (the byte) non-zero from 1707. The tick
  now passes the byte.

Result (`compare_gs_frame.py fc16_g17wx4 --all --orig-take g49_snow_gs`): **both fields are pixel-exact**,
114,688 of 114,688 at rows 300 and 2400, against the original's buffer in the other bank. The chain runs on the
other frame index throughout (the report's "frame index D_00810E80: ... in the other bank"), so the port's FRAME_1
names the buffer the original's FBP 0 holds. The tool's first line pairs the same bank and reads 1.5 % / 30 %; its
`best alignment` is the comparison. Before the clamp fix row 2400 was 57,050 exact, with every difference under
8 and the haze's circles visible in the diff. The run also needs the original's field relation:
`--set EM_START_AT_FIELD=1` here (the g45 card's own state gives 0; the host-speed loads change it by g49). With 0,
row 300 is 11,646 exact.

Regression: test-area11-return, test-weather-reference, test-snow-tiles-reference, test-script-door-fan(-reference),
test-security-gun-rest-reference and test-newgame-control pass. The New Game route's first 20,000 ticks
(`watch_takes.py --check --ticks 20000 --root ../extermination-decomp/build/guided_play g01_title_newgame`: AREA11's
opening and its scenes) are exact on all 5591 compared ticks. test-movie-field, test-attract-demo,
test-new-game-switch, test-movie-exchange-order and test-startup-load-gaps-reference pass. The chain
`g17 --steer g45` to g58 (fc16_g17full): g45 667 of 1819 (the card stretch, as before), g46 .. g58 all on the
row. Its only rand() difference is g48's at row 12782, which was already there; the g49 row 127/165 rand()
difference of earlier runs is gone.

**001AC3B0 under an instruction oracle (section 8.1's last row).** `make test-boot-screens-reference` part 4 runs
the title task 001AC070 with the original's 001AC3B0 instructions under the frame machine's movie phase. The movie
request plays inside its tick, as the main loop's movie step does. Every callee is hooked: 001AEDB0 the fade,
001FBC50 the sound stop, 001FABB0 the lanes' stop, 001AC480 the menu, 001D1EF0 and 001D2830 quiet. Stores are
allowed only to the task slots, the movie byte D_00821058 and the selector D_00275C78, which is poisoned first. The
native em_startup runs beside it, with the read phase D_00282157 held 0, 1, 3 or 17 ticks. The calls, the movie
byte, the selector and the slots are equal on every tick, and the movie comes at the stop + 1 + the gate. The
oracle found a translation defect: state 1 requests the movie only once D_00282157 is 0, and the port requested it
at once. EmStartupInput now carries d282157 (em_stream_live_read_phase()) and movie_tick waits on it. Without that
wait the test fails at gate 3. test-title-menu-reference's harness initializer gained the field. test-startup and
test-title-menu-reference pass.

**The title's first drawn field.** New `boot_card_capture.py titlegs` job: the `title` job plus the GS memory at
loop tops R + 1 .. R + 3 for R = D + 0, 1, 2, 3, 16, 62, 116. D is the first loop top with the title menu 001AC480
in sub 2 after the movie phase. Captures go to decomp `build/gspics/orig/boot_title/` (D = 1282; the job refuses
to overwrite). Rows 1282 .. 1285 have partial stops: the first run's stop table let one tick serve one row, and the
job now keeps every row a tick serves. The port's side is the boot with no test (`EM_HEADLESS=1`, the movie played
whole) and `EM_GS_DUMP_AT=c<counter>`; the port's title is first drawn at engine frame 1132 (the loads at host
speed).
**The title is not GS-exact.** The port draws it as a composed 512 x 448 picture
(`assets/startup/title_<cursor>.emui`, exported by the decomp's `tools/export_startup.py`) through the overlay, not
the GS model, so the port's GS field holds no title at all. The composed picture's lines of either parity against
the original's field (rows 1344 and 1398, either buffer): 65.7 % of the pixels equal, 74 % within 2, mean
difference 5.2. The text and cursor line up; the difference is the logo art's sampling. The original draws 001AC7F0
into the 224-line field: 001ABF90's four quadrant TEX0 words, then three 00207E40 sprites of 256 x 128 with the
cursor's TEX0. **Next step (done, section 78):** draw 001AC7F0 through the GS model, as the card screens'
pages are (R08), and compare against `boot_title` with the scratch pairing above (the port's c<counter> dumps
against each stop and buffer).

**Not done this round (optional, section 75):** K3 (an area change while latched, with a sound capture), K20 (a
large creature's fall while it holds the player), K7 00222AD0 (a pending hit while hanging) and K6 (whether a
skippable scene has a line that waits for CROSS).

## 78. Lane TITLE-GS (2026-12-08): the title screen through the GS model, every captured field pixel-exact

Section 77's open GS item, closed. The port drew the title as a composed 512 x 448 picture
(`title_<cursor>.emui`) through the overlay, so its GS field held no title (65.7 % of the pixels equal).

**What changed.** The title menu's frames now go through the Original profile's GS model the way the original
draws them (`src/game/em_title_gs.{h,c}`, STARTUP.md "The title in the GS field"):
- Screen module 1's PSMCT32 upload (chunk01, blocks 0x2A00..0x2FFF) is sent to the GS model's memory when
  001AC480 sub 0 requests it. The logos' modules 0x28 / 0x29 are sent at their own requests too. The blocks come
  from a new asset, `assets/startup/screen_modules.emsb`: per module, the GS blocks its upload writes. It is
  written by the decomp's `tools/export_startup.py` and by the native `startup_screens` step, identical; the
  step's pin was renewed.
- Each tick that 001AC480 calls 001AC7F0 (sub 2, 3, 4), the frame's slot 1 takes 001AC7F0's packets through the
  status page's builders: 001ABF90's 00207D00(1, 0) and four 256 x 256 sprites, then 00207D00(1, 0) and the
  three menu sprites. Their TEX0 words come from the decomp's byte-matched `func_001AC7F0.c`, selected by the
  cursor byte +0xF.
- 001AC070's tail 001D2830(3, 1) selects the black clear, and the fade 001AEE70 appends its REF. Step V kicks
  the list and `em_sgp_kick` draws it whole.
- The render context is loaded from the first iteration but bound only at the area load. So the status page's
  builders take a boot claim (`em_sgp_title_claim`): one frame's builders and screen-effect REFs write slot 1
  before the bind. After a death or quit the bound path draws it.
- The Metal backdrop fill and the composed picture are skipped on those frames. The overlay picture stays as
  the fallback: the GPU renderer, or an install without `screen_modules.emsb`.

**Evidence (0 pixels on every captured field, both buffers).**
- The first drawn field and the fade-in: `boot_card_capture.py titlegs` (decomp `build/gspics/orig/boot_title`,
  D = 1282) against port dumps at `EM_GS_DUMP_AT=c<counter>` (port counter c is original row c + 150; the port's
  first title draw is engine frame 1132).
  - Loop tops 1284..1288, 1299..1301, 1345..1347 and 1399..1401: 14 of 14 stops, 114,688 of 114,688 pixels
    equal. This covers row 1282, the first drawn field, and the fade-in from f3 to 00.
  - Loop top 1283 (row 1281) has no port title frame, as expected: nothing is drawn yet, and both of the
    original's buffers are black there.
- The cursor states and the idle fade-out: a new job, `boot_card_capture.py titlemenu` (decomp
  `build/gspics/orig/boot_title_menu`, `build/fork_refs/boot_card/titlemenu`).
  - The job presses Down at D + 150, 200, 250 (the third is clamped at 2) and Up at D + 300, each for two ticks.
    It stops at rows P + 0..2 and P + 20, then at the idle fade-out (sub 4, F = 2787) rows F + 0..32.
  - The port side is `EM_TITLE_PAD=150:40,200:40,250:40,300:10` (a comparison aid in em_frontend.c, with
    EM_GS_DUMP_AT only).
  - 51 of 51 distinct stops are 114,688 of 114,688 equal: cursor 0 -> 1 -> 2 -> (clamped) -> 1, the frames
    around each change, and the fade-out from 08 to 90.
- The pad timing the comparison needs was measured on the fork: a pad set before tick n is read in tick n + 2,
  and the cursor byte moves at loop top P + 3. Pressing two frames early or late moves each cursor change's 2
  fields and every fade-out field (max 8 / 12: the 1200-tick timer runs from the last press).

**Gates.**
- `make -j8 INC=1` builds with 0 warnings. test-newgame-control gives 9.599849.
- These pass: test-boot-screens-reference, test-title-menu-reference, test-startup, test-attract-demo,
  test-movie-field, test-asset-parity.
- test-new-game-switch passes after three changes:
  - The title route's state image now holds the title's slot-1 packets in the arena (175 words; the original's
    buffers hold them at New Game too). The switch draws no title, so the test accepts arena words only where
    the switch's word is 0, and prints the count.
  - G.packets, a diagnostic count since the boot, joins the reviewed DWELL words.
  - em_title_gs's file is freed at the New Game handoff, and the status kick dump skips the boot title's frames.
    Neither leaves host state behind.
- A quit to the title from g74 (`EM_START_AT_MENU=quit`, the reload fixture) draws the bound path's title
  through the GS model and passes `reload: PASS`.

**Left.**
- The confirm fade-out (sub 3, after CROSS) is not captured. It is the same 001AC7F0 draw and the same fade REF
  as the compared idle fade-out (sub 4); only the fade's cause differs.
- The title after a death or quit (the bound render context) is drawn through the GS model but not compared with
  an original capture.
- The card check's two screens are still drawn by the overlay (FIDELITY_FEATURES "The boot").


## 79. Lane FIN-CAPS round 17 (2026-12-08): the optional captures K3, K6, K7 and K20

Section 75's four optional rows. Each one is now made or answered. The port needed no fix. Captures are in the decomp's
`build/fork_refs/fincaps/<job>/` (all kept, failed tries included). The port side uses
`tools/find_compare.py <job>`, with the private poke build where a job writes memory (`--bin <poke build>
--poke-shift 2`, made with tools/finb_poke.patch).

| Job (card) | Ticks | What it plays | Result |
|---|---:|---|---|
| fc_k7h_g47_hanghit (g47) | 999 | K7 00222AD0. It follows b_g47_disc's route to the second ledge. The new `hanghit` step presses Cross into the hang (+5 9 from +519), then releases the stick. After 40 hanging ticks it writes a pending hit, +0x224 = 5. 0017F240 enters +4 2 +5 6 at +559 and returns to the hang at +631. A second +5 6 follows at +767, and the hang resumes at +839 | **all 999 ticks equal**, and the player's state changes are the same list on both sides |
| fc_k7f_g39_facehit (g39, a new start point) | 1499 | K7 00222580. 00181180 has one caller, the face climb 00168050 (+5 0xE on AREA14's 0x33 face, which Use enters through 0015D4C0). The player is placed at take g39's Use point (385.04, 432.05, 1274.16) at tick 40. He turns to -154.6 degrees and presses Use: +5 0xD at +72, 0xE at +131. The stick is held up for 150 ticks, then released. After 20 ticks in 0xE the job writes a pending hit: +4 2 +5 5 at +283, back to 0xE at +362 | **equal** but one row: the position at +42, the placement's tick. The port's row shows the write one tick before the original's row does. From +43 on, every row is equal |
| fc_k20h_a0800_grabfall (a08_00) | 1799 | K20's hold. It uses c2_a0800_grab's approach. [13] grabs (+5 7), holds the player from +876 (+4 2 +5 0xD), and on the first tick of its +6 4 is written 40 units up. 0012E840 runs the fall test 001328D0 after every state, so the fall 0012FA50 (+5 4) takes it while it holds the player. The player is released into +4 2 +5 0xE (0021FED0) at +993 and gets control back at +1218 | **equal** but one row: [13]'s height at +987, the write's tick (the same one-tick lead) |
| fc_k3f_a03c03_door24 (a03c_03) | 999 | K3. The infection is latched (D_00810707 1, D_008104E4 1). The job plays the levels recording a03c_03_door24's own pad through door 24 (Use at +125). Channel 0's infected cue 0x18 is released during the door's fade (+206). The area changes 3 -> 4 at +267. After 355 black load frames, 001FAE70 restarts cue 0x18 on the new area's first frame (+625), and control returns at +627 | rows **equal** up to the load. The port's load is 253 frames shorter (host-speed disc, the Original profile's rule). From each side's arrival (`--pad-anchor 1`), **371 ticks all equal**, including the infected drain's health step |

**K3's sound.** The job's `sound` option adds capture_sound_original.py's two fork tables, the EE sound state at
every loop top and every RPC 0x64 exchange. They are written to the capture's `sound/` folder.
`find_compare.py --snd-dump 0-900 --drive` runs the port with EM_SOUND_DUMP and keys its rows on the original's
counters (EM_START_AT_COUNTER0). Two keying rules apply:
- A dump row is the script frame's head hook. Rows before the load are labelled one counter on.
- The script's clock does not count a load's frames. The rows after a load are re-keyed so that the port's first
  world frame after it pairs with the original's row before control.

The result is `sound_cmp.jsonl`. `tools/compare_sound_ticks.py <work>/sound_cmp.jsonl <capture>/sound` pairs 640
ticks (268 before the load, 372 after). Equal on all of them:
- the channel 0 lane;
- the cues and the music clip;
- the voice ring and D_00281B70 / C30;
- the delayed cues;
- the cursor and serial.

Channel 0 releases cue 24 at 2208 and restarts it at 2627 (lane steps 1 -> 2 at 2647) on the original's counters.
The differences that remain:
- **Three music refill reads one tick later in the port.** These are lanes 3 / 4 (12 ticks), at counters 2093, 2721
  and 2918. The last two are 197 apart. This is SOUND_SECOND_HALF.md section 5 item 2, the IOP's refill-read phase:
  hardware timing, not reproduced.
- **One voice and one track request end a tick later.** vo / envx on 4 ticks from 2769; tlr at 2997.
- **Two exchange rows that are artifacts of the window.** The first row (2001) carries the card's earlier history.
  The load's row (2627) lists every exchange since the port's previous replay tick, which covers the whole load.

Without `--drive`, the refill reads follow the host-speed disc and part from the first rows (110 lane ticks). The
drive switch is a comparison aid here only; the Original default stays host speed.

**K6: no skippable scene has a line that waits for CROSS.** Read statically (addresses and counts only):
- The script host's 27 handlers (the table 001BA1F0 indexes) and their direct callees read no pad, and neither does
  the message service.
- The one line wait that is not timed is op0C (001B7D60) sub 1 with the record's +0x1C nonzero. It waits for bit 15
  of D_00282224, a bit no code in the boot ELF sets (001FDB80 only clears the word). The 19 area overlays hold 70
  op0C sub-1 records, and every one has +0x1C 0, so each returns at once.
- The only overlay code that reads the pad is AREA21's two mounted guns (008286C0, 00829780), and they are not
  scenes.

So there is nothing to capture. A scene's lines advance on their own, as the guided run's did.

**Kept tries (not evidence):**
- fc_k7h0_g47_hanghit_pullup: the hit was written while the stick was held up. The pull-up (+6 3) tests no hit.
- fc_k7f0_g39_facehit_walk: the walk pressed into the face at (387.9, 1273.1) and never turned.
- fc_k7f1_g39_facehit_takepad: the take's own pad from the card went elsewhere. The card's camera is not the
  take's, so the stick pointed another way.
- fc_k7f2_g39_facehit_face6: pressed against the face, the player stops turning at -162.4, outside the
  6-degree tolerance.
- fc_k3f0_a03c03_door24_keyerror: a tool error.

**Tools.**
- **creatures_capture.py:**
  - The `pendhp` / `pendinf` fields (+0x224 / +0x22C; the poke build's pend_hp / pend_inf).
  - The `lift` write (a record's height on its first tick in a state).
  - The steps `hanghit`, `pendat` and `takepad`. `takepad` replays a kept take's input timeline; it is only exact
    when the card's camera is the take's.
  - `face`'s optional tolerance.
  - The `sound` tables.
- **find_compare.py:** `--snd-dump A-B` and the re-keying (`snd_keyed`).
- **heavy_capture.py:** the `pendhit` arm. It is unused: card g39's chain is not row-exact, so it was dropped for
  the card-to-card job.
- **Start point g39** (AREA14, the face's ledge):
  - em_start_at.c;
  - build_start_saves.py, from a new route set made by capture_from_take.py (`route_g39`);
  - guided_chain.py's chain g39.
- **capture_from_take.py:** resolves an old moved state path through reference_root.recorded_path.

## 80. Lane LSIDE-FIX (2026-12-08): the side smoke's MAP stopped on a model bank kept across a module reload

**The regression.** `make test-level-smoke-side` (and `test-level-smoke-full`, which runs it) stopped in the side beat
status_pages at smoke frame 5496 (port frame 6872): "001CB480's model does not parse (or another model lies at its
address) (019BB3C0)", then 0020F950 (MAP) faulted in 001CB480, and the scene coordinator stopped the game task at
0020CDC0 (code 2, the status pages' worker failed). Bisected over port main's first-parent merges with that beat
alone: 58ab90e6 passes (`status_pages: PASS ... pages=MAP,SPR4,DATABASE,EQUIPMENT,EVENT,HEALING`), 19f9dbe5 (the merge
of lane FIN-SWEEP 4, "MAP drawn as the GS field", 1f1d589a) fails, and so does every merge after it. Today's
status-page changes (sections 71, 76, 78) are not the cause; the slot-1 tag fault section 76 fixed stood in front of
this one on the side route.

**The cause.** FIN-SWEEP 4 made MAP's model draws (001CB480, the kind-7 method 002101C0 installs) build their units
through `em_owner_draw_live_001CB480`, which places each model in a port bank (`L.status_bank`, shared with the hub's
001CB4F0) by its original address and a pointer to its bytes in the screen-module loader's storage. The bank was never
emptied. The side beat opens MAP, leaves it and opens it again; the second module 0x1E load rewrites the same
interval, and `em_module_loader`'s `region_for` gives that read fresh host storage and frees the old. The bank still
held the freed pointer at 019BB3C0, so `em_world_models_add` saw "another model at its address" and refused the
reloaded (identical) model. A diagnostic run showed the stale bytes already reused by another allocation (they compared
unequal to the reloaded model), so before the refusal this was a read of freed memory. The original has no such bank:
001CB480 and 001CB4F0 read the model at its address on every call, so the reload is invisible to them.

**The fix** (src/game/em_owner_draw_live.c). The status draws' bank is a per-frame parse of the memory they read:
`status_frame_begin` empties it (and the frame's unit list, as before) on a frame's first 001CB4F0 / 001CB480 draw, and
`em_owner_draw_live_reset` empties it too. Within a frame a second, different model at one address still faults, as
before. A frame whose memory did not move parses the same bytes to the same entries, so every frame drawn before is
unchanged; the bank can also no longer fill up over a long game (64 models, 512 skeleton records). No original worker
was missing, and no fail-stop was relaxed. STATUS_FIELD.md (the MAP section) says so.

**Port code changed:** src/game/em_owner_draw_live.c; docs STATUS_FIELD.md, FINISH_LINE.md 80.

**Gates:**
on the branch from port main 20901915: `make test-level-smoke-side` PASS (status_pages, panel_no_battery,
fence_door_side1; aim 8, damage 6, branch 10, options 9, audio 3 side runs; 36 min); `make test-level-smoke-full` PASS
(20 live phases through a01_arrival, then the side runs again: aim 11, damage 6, branch 10, options 9, audio 3; 46 min),
so `test-level-smoke-branch` passes inside both; test-newgame-control PASS (9.599849);
`make test-far-light-readback-reference` PASS; `make -j8 INC=1` zero warnings; `check_no_disassembly.py --staged`
clean; the staged index builds in isolation. After merging port main (make-targets-2 had baselined the two targets)
the entries `make:level-smoke-side` and `make:level-smoke-full` are taken off tests/sweep_baseline.json. No emulator
was run.

## 81. Lane BASELINE-ZERO (2026-12-08): the player frame 0015BCF0 under its strict oracle; the SPU2 observation patch regenerated

Two entries of `tests/sweep_baseline.json` closed; both are removed from it.

**`make:level14-player-frame-strict`.** The strict original-instruction oracle for the player frame
(`tools/test_level14_player_frame_reference.py`: the complete original wrapper, decomp `src/func_0015BCF0.c`, against the
live owner, its callees symmetric scripted boundaries) failed 1,384 of 1,384 cases; an expected-failure wrapper pinned
the signature. Read against the original and the report, **both sides were wrong**, the port in the part that matters:
- **The port** ran 0015BCF0's tail in another order. The original, after 0015BA50: +BC = 1.0, the skeleton step,
  0015CF90, 0015CBA0, 00187350, the -200 check, the loop-sound stop, the copies. The owner ran the -200 check and the
  stop first, 0015CBA0 before the skeleton step and 0015CF90 last, outside the wrapper. The 0011A070 argument mismatch
  (425 cases) was this order. It also published Euler X and Z at 0x70003B50 as zero; the original publishes the record's
  +C0 quadword, which the translated states write (the fall's lean, the 10/12/19 closures, the floor's pitch).
  Fixed in em_player.c (the original order; `em_player_stage_kill_stop`, the tail's second half, em_player_floor.c),
  em_player_frame.c (0015CF90 not run twice: `player_states_vitals_ran`) and em_player_pose_host.c
  (`player_pose_finish_palette(staged)` publishes the staged record's X, Z, W; Y stays g.yaw, stored at +C4).
- **The oracle** reported "final +B0 keeps the feet" in every case. Not an owner defect: `stage_position_publish`
  has loaded +B0 from bone 1's node since 1ef869d4, but the bridge never mapped the node records into the pose host.
  The bridge now maps them at 0x007D5840 (as `em_player_record_pose_attach` does). With only the bridge fixed,
  main's unchanged owner shows no +B0 difference.
- The reorder probably changed nothing on the routes: the top-level bodies of 0015CBA0, 00187350, 0015CF90,
  001C68C0 and 001C6960 touch none of +4, +5, +B4, +275, +31A..+31C. The guided chain could not have seen it (it
  compares position, heading, area bytes, rand() and vitals). The order is now the original's either way.

Now 1,384 of 1,384 PASS, 44/44 outcomes; `--mutant` and main's old owner both fail all 1,384. The expected-failure
wrapper is retired (CLAUDE.md "Retiring tests" 4: the strict oracle supersedes it); `test-level14-player-frame-reference`
runs the strict oracle, `test-level14-player-frame-strict` is gone, test_sweep.py runs the oracle directly.
LEVEL_ORACLE_AUDIT.md part B and the eleven level-route docs say so.

**`make:spu2-a2-tools`.** SPU2_OUTPUT.md's "Exact observation patch for main" (still a proposal, not in `src/`) is
regenerated against c1140f65: `frame_end` at the end of `spu_sample_bus` (the voice sum both render loops share),
`register_write` after every applied write, now MMIX / MVOL / BVOL too (supported since the core stage), the EVOL effect
view unchanged. `tools/prepare_spu2_observer.py`'s private mix-range hook now goes into both ring readers on each side
(em_iop_stream_mix / _mix_bus_input, em_sfx_mix / _mix_bus). A synthetic ASan/UBSan check of the patched copy: one
`frame_end` per sample over 4,004 samples (silent ones included), the applied EVOL returns, nothing after clearing.

**Port code changed:** src/game/em_player.c, em_player.h, em_player_frame.c, em_player_floor.c, em_player_floor.h,
em_player_pose_host.c, em_game_internal.h; tests level14_player_frame_bridge.c, player_states_host_test.c (a
0015CF90 stub), player_pose_host_test.c, area11_interaction_host_test.c; tools test_level14_player_frame_reference.py,
prepare_spu2_observer.py, test_sweep.py, test_player_pose_host_reference.py (removed:
test_level14_player_frame_expected_failure.py).

**Gates:** `make -j8 INC=1` zero warnings; test-newgame-control PASS (9.599849); the guided chain's first 20,000 ticks
(`watch_takes.py --check --ticks 20000 --root ../extermination-decomp/build/guided_play g01_title_newgame`): 18,420 of
18,420 compared ticks on the recording, every segment exact; test-level14-player-frame-reference,
test-level14-shared-player-reference, test-spu2-a2-tools, test-iop-stream, test-spu2-voice, test-player-states-host,
test-player-pose-host, test-area11-interaction-host PASS; the full reference sweep (`tools/test_sweep.py`, quick mode) 417 of 417 PASS (card_screen after its serial retry); `check_no_disassembly.py --staged` clean; the
staged index builds in isolation. No emulator was run.

## 82. Lane LSIDE-FIX round 2 (2026-12-08): the other two address-keyed caches in em_owner_draw_live

Section 80 found the status draws' model bank holding host pointers into storage that a reload had freed. The two
other caches in src/game/em_owner_draw_live.c that keep host pointers by original address were audited the same way.

**`L.library` (001CA940's bank; reloaded: fixed).** It is filled by `em_owner_draw_live_001CA940_library` (001F3E30's
mode 0 through em_aim_fire_runtime and em_area01_live) and was never emptied. Its entries point into two storages:
(1) em_area11_boxes' world model bank file (slot 0x43, D_0028A59C: AREA06's beam pieces, AREA13's world-bank pieces),
which `em_area11_boxes_bind_world_bank` frees and replaces at every area reset (001AF8E0 in the scene coordinator's
state 0: every area change, LOAD GAME, a game started again from the title). Instrumented runs showed the AREA11 ->
AREA01 change replacing it, and an AREA06 load from a card installing the same bank twice with new storage each time.
(2) The Roger export (`em_area11_roger_resource`), loaded once and never freed. After a reload the kept entries
pointed into freed memory: the same model drawn again on a later visit would be refused as "another model at its
address" ("the library model does not parse"), the range lookup `em_world_models_bytes` could return a stale entry's
freed bytes, and the bank (64 models, 512 records) could fill up over a long game. The original reads the model at
its address on every call. **Fix:** the bank now holds one frame's models. It is emptied at the frame's first 001CA940
and by `em_owner_draw_live_reset`, through two new helpers in em_owner_draw_original.c, `em_world_models_frame` and
`em_world_models_empty`. The status bank of section 80 uses them too. Within a frame a different model at one address
still refuses. The Roger entries re-parse the same bytes each frame, so no frame draws differently.

**`method_model` (the draw methods' model table; not reloaded within its life: comment).** It was already emptied
every frame (`method_frame`), and its only reader, `em_owner_draw_live_page_method_bytes` (the chain page's walk at
step V), answers only for the frame that drew it. Its bytes are AREA01 live's `resource()` views: module-loader
storage, or the Roger export's library and door banks. A free inside its one frame would need a slot-2 disc read,
after slot 0's draws in step E, over a drawn model's interval. Measured with every loader free and area-bank install
logged against that frame's owner and method unit counts: the status_pages side run, the level smoke through
a01_arrival, and the AREA06 / AREA13 mid-route chains with drawing on (12 beats, 16,000 library draws) gave 36 frees
and installs, all in frames with no owner unit and no method unit. Area banks are read while the area loads (the pool
draws nothing); screen modules load into their own buffer from 0x019A3F40 while the status screens own the frame. The
comment above `method_frame` now says so (the old one claimed the table "stays").

**Test:** `make test-owner-draw` (ASan/UBSan), new case `test_frame_reload`. A model is added from malloc'd storage,
that storage is freed and the model copied to new storage, as the area reset does. The bank kept in the same frame
refuses the copy (the fault). The next frame's bank takes the new storage and its range lookup returns the new bytes.
Within that frame another model at the address still refuses. A bank kept by frame never fills over 256 frames.

**Port code changed:** src/game/em_owner_draw_live.c, src/game/em_owner_draw_original.{h,c}, tests/owner_draw_test.c.

**Gates:**
`make -j8 INC=1` zero warnings; test-newgame-control PASS (9.599849); `make test-owner-draw` PASS (ASan/UBSan, with
`test_frame_reload`); `make test-level-smoke-side` PASS (status_pages, panel_no_battery, fence_door_side1; aim 8,
damage 6, branch 10, options 9, audio 3 side runs); `check_no_disassembly.py --staged` clean; the staged index builds
in isolation. The guided chain was not run here (another lane was running it on main). The AREA06 / AREA13 mid-route
beats used for the measurement fail their end-block checks (1 of 12 pass), as before this change: a06_04 fails
identically on port main's binary (daa2c45b). No emulator was run.

## 83. Lane BEATS (2026-12-08): the mid-route beats on main; a06_04 and a06_05 were not a regression

The task: `tools/mid_route_beats.py a06_04` and `a06_05` fail on port main (daa2c45b), while the guided chain (1463
segments) is exact; find the change that broke them and fix it.

**Every beat on main and before the window.** All 39 chains and the 20 beats in no chain (`--single` form, 179 beat
results) were run on main daa2c45b and on 6f123884 (2026-12-06 23:29, before every first-parent merge of 2026-12-07 and
-08). The pass set is identical: 55 of the 176 results both runs have pass on both (a01u, a01u_s0, a03, a13b_arrival,
a13d, a13d_hatch, a15, a15a, a15b, a15c, a19, a22, a22b, bosst in full; a06_00 in a06 and a06b, a01v_00, a03c_00,
a03d_00, a04d_00, a08_00, a13b_01..03, a13b_04 of a13b_lift, a13c_00..02, a19b_00 of a13d_hatch, a19c_00, a19d_00,
a04b_g2, g63, g64), and no result passes before and fails on main. Main adds a01_s7 (new on 2026-12-07, PASS): 56 of
179. Seven results changed text but fail both times, each nearer the recording on main: a04c_01 (a timeout before, an
end report now), a04c_02 (not reached before), a04e_00 / a04e_01 (the card was refused before), a07_00, a13c_04 .. 06.
g77 and g79 time out the same way on both (the player dies: g77 at pad frame 5700 with infection 100, g79 at 800). The
other failures are the creature and card differences the area docs already list (AREA06_PORT.md "Where AREA06
stands", LEVEL2_CRASHES.md, AREA16_PORT.md). LSIDE-FIX's 1 of 12 for the AREA06 and AREA13 chains (section 82) is this
same state.

**a06_04 and a06_05 from their own cards: the same failure since 2026-11-20 at least.** Bisected by hand over three
points, each built and run with the same tool: aaa50ba1 (2026-11-20), 6f123884 (2026-12-06), c1140f65 (2026-12-08,
the parent of baseline-zero) and main give byte-identical problem lines (a06_04: the end 165.20 from the recording,
the end block a new game's; a06_05: D_00810707 00 / 01, D_0081085A 90 / 70, D_0081085E b4 / c8). On main after
lside-fix-2 (79812f84) too. No merge of the window is involved.

**The cause is the card start, not port code.**
- a06_04: with `EM_START_AT_TRACE_KINDS` over the cable 0x823B50 and `EM_START_AT_TRACE_SPAN=1f0:10`, the card run's
  cable starts at +0x1F8 = 2 with the +0x1F4 counter at 0x43; the recording's source state (a06_03's end) has 1 and
  0xE2. The card restarts the cable (its phase is RAM, not save data: AREA06_PORT.md), the player is held at
  (-353.7, -608.7) under it from script frame 102 (the path steering waits, the script clock stands), the counter
  reaches 0 at engine frame 1815 and the first spark takes health 80 -> 72 three frames later; more sparks empty it,
  the game over returns to the title (001AC070 again at engine frame 4632), and the end block is the restarted game's.
  The recording passes the same place at row 98 with the counter at 0x80 and walks on. Running the beat with the
  source state's records restored (`EM_START_AT_RESTORE`, the a08 mechanism) does not help: anchor mode drops the path
  and the run ends 117 units off.
- a06_05: the recording takes a second hit at row 570 (health 72 -> 60, infection 90 -> 100, the turn byte
  D_00810707); the card run, whose room objects start at their load state rather than at a06_04's end, takes only the
  first and ends at 72 / 90.
- **The original's path:** `python3 tools/test_level_smoke_area01r.py --run --until a06_05` on main's binary (daa2c45b,
  binary sha256 607d1ccc...) plays New Game through 68 live phases, and check.log has "a06_04: PASS 526 native rows ...
  ending camera bytes and progress block equal to saved RAM" and the same for a06_05 (1011 rows). The port does what
  the original does where the recording's state is the port's state.

No port code changed: there is no defect to fix, and the beats' expectations are the original's (the recordings' end
RAM); only a card cannot reach them. Changing the expectations would hide the card's limit, so they stay FAIL.

**Tool changes (tools/mid_route_beats.py).**
- `CARD_LIMITS`: a06_04 and a06_05 print a "known (its card)" line with the reason above under their FAIL when run
  from their own card (not in a chain), so the next lane does not chase them. Pass/fail is unchanged.
- The pad row limit follows em_start_at.c's `PAD_MAX` (65536, since the guided chains) instead of 4096: g78 (7,501 pad
  changes) stopped on the tool's assertion before the binary ran, on main and before the window alike. It now runs:
  it plays to its script's end with no fault and fails its end check (81.67 from the recording, seven end-block
  ranges), a beat result to read later rather than a tool stop.

**Gates** (on 79812f84, main with lside-fix-2; the change is a Python tool and docs): `make -j8 INC=1` zero warnings;
test-newgame-control PASS (9.599849); test-level14-player-frame-reference PASS (1384 / 1384); test-area11-return PASS;
the guided chain's first 20,000 ticks (`watch_takes.py --check --ticks 20000 --root ../extermination-decomp/build/guided_play
g01_title_newgame`): 18,420 of 18,420 compared ticks on the recording, all 40 segments exact; every beat that passed
on main passes with the changed tool (the 30 runs holding them, 117 results: 56 of 56 PASS, the rest unchanged FAIL); `check_no_disassembly.py --staged` clean; the staged index builds
in isolation. No emulator was run.


## 84. Lane FIN-CAPS round 18 (2026-12-08 .. 10): every failing mid-route beat proven against the original's own card run

Section 83 left 120 of 179 mid-route beat results failing from their cards, with a06_04 / a06_05 explained by hand
(the card restarts room state the save does not carry). This round asks the original instead of arguing: does the
original, LOADing the same card and playing the same pad, end where the port ends?

**Method (tools/beat_card_proof.py, new).**
1. `pad <run>`: the port from the run's card with the beat's pad and path steering, but none of the comparison-only
   state anchors (EM_START_AT_RAND / RANDS / RESTORE / CLOCK / LOADS / FADE). `EM_START_AT_PAD_OUT` (new, em_start_at.c)
   logs the pad the game read, keyed on the trace row's place (it survives a game over's counter reset); that becomes
   build/beat_proof/<run>/pad.ema, with marks.json (each beat's end frame, each area arrival, the game over).
2. `creatures_capture.py bp_<run>`: the fork LOADs the same card and plays that pad (route step 'ema'). After each area
   load the rows are re-anchored on the original's own arrival (it arrives 106 to 226 frames later than the port with
   the drive switch); the progress block and the position are sampled at each beat's end frame, keyed on the port's
   frame. Kept in decomp build/fork_refs/beatproof/bp_<run>/ with marks.json and port_pad.ema beside it.
3. `find_compare.py bp_<run>`: the row-by-row comparison from control (rows up to the first area load).
4. `check <run>`: the original's card run against the recording (mid_route_beats.check_end), and the port from the
   card with the port's own effective pad (`EM_START_AT_FRAMES=2`: the script's clock counts every engine frame, a
   load's too; `EM_RELOAD_TRACE_BLOCKS`: progress blocks on the rows after control) against the original's card run at
   each beat's end: the progress block (OWNED aside), the position (0.01), and the frame counter D_00810750 as the
   alignment check.
A game over ends a proof: what follows runs on screen-module loads whose length the drive switch does not model.
Every port run takes the comparison-only disc-drive switch (EM_PS2_DISC_DRIVE_TIMING=1). At host speed, voice and
face timing parts: a19c parts at +10693 (a talking face's first draws follow a voice stream's start); with the switch
all 19,432 rows are equal.

**Results (45 runs captured; the end checks re-run on the rebuilt binary).** "EQUAL" means the port's card run equals
the original's at every beat end the proof reaches.
- EQUAL at every end, the original's card run also failing the recording (CARD_PROOF): a01u_s1, a01v, a03b, a03c,
  a03d, a04b, a04d, a04e, a06, a06_04, a06_05, a06b, a07, a07b, a08, a13, a13b, a13b_lift, a13b_s0, a13c, a19b, a19c,
  a19d, boss, bossg, g46, g47, g48, g61, g62, g65, g66, g67, g72, g73, g74, g75, g76, g77, g78, g79, a02c
  (42 runs).
  Where the original's own card run dies (a03b, a03c, a06_04, a07, a07b, a08, a13b, a13b_lift, a19d, bossg, g46,
  g47, g62, g66, g74, g77, g79), the beats after the game over are not reached.
- EQUAL, and the original passes the recording too: a15c (the run already passed; not in CARD_PROOF).
- **a04c: a04c_00 EQUAL, a04c_01 / 02 differ.** The rand() stream parts at +9488 by one draw: the port's status
  background (em_status_background_step, 0x20A810's pulse) draws on the status page's first frame, the original's does
  not. That pulse runs only while the page is up and keeps its phase across visits; how many page frames have run
  depends on how long each screen-module load took before the page came up, and the drive switch does not time those
  loads. The streams never rejoin, and the creatures follow the values (the player's position parts at +10722). Same
  class as the status-page transients in a13, a15c, k01 and boss (166 / 170 isolated rows that rejoin). Not code.
  **Closed by lane FIN-A04C (section 86):** the load length was the cause; the drive switch now times every
  screen-module load (the guided takes' fork recordings) and a04c is EQUAL at all three ends (in CARD_PROOF since).
  The a13 / boss transients are another mechanism: the background's state at control is one step behind the
  original's (the LOAD GAME card screen ran 230 frames against 231); with it one step on, both are rand()-exact.
- **k01: k01_01 .. 03 EQUAL, k01_04 differs** (0.12 units, D_00810A2C 00 / 10, at the game over frame). After the
  AREA14 arrival (port +2998, the original 213 frames later) every row is equal until a scripted placement while
  the player is held (+4 = 4, no pad change): the port moves the player at +4199, the original at +4200, and the
  player's release (+4 4 -> 1) comes one frame early too (+4386). From there every event is one frame early (the
  infection ticks every 240 frames, the death). rand() stays equal through the held stretch, so the frames are
  aligned. Cause not found this round; found in section 85 (disc-drive timing: the arrival scene's voice read takes
  7 seek fields on the original, 6 in the drive switch's model), and with the original's drive timing k01 is EQUAL.
- a02c: the port refused EM_START_AT=a02c_00 / a02c_01: tools/build_start_saves.py builds both cards but
  em_start_at.c's table never listed them. Added (area byte 0x02). With them: a02c_00 and a02c_01 EQUAL; the original's
  own card run stays near (439, 85), 544 / 550 units from the recording's ends, as the port's does (CARD_PROOF).

**One-frame camera word at a04b +13369: a port bug, fixed.** At the lift's end the script places the player at
(545, 55, 282.2), and for that one frame the overhead-ceiling word D_00810240 (0018D330's probe 0019A910, 200 units up
from the hip +B0 = D_00810360) was 96.9485 in the port and 97.0026 in the original. The fork's write watch on +A0 / +B0
from that frame (`CREATURES_MEMWATCH_AT`, new) shows the original's order: 00182F90 runs twice (the script's two
placements), each adding target - A0 to +A0 and to +B0, so the hip reaches (535.4531, 66.2455, 282.7047) before
0018D330 probes; the ceiling there is 97.00. In the port the hip at the probe was (545.4531, 55.1455, 284.8047): the
first placement's feet. Two port defects: (1) player_pose_align (00182F90) moved the pose host's hip but not the
record's own +B0, which 0018D330 reads; (2) player_pose_face (001B9C10 sub 8, which the script host's view store
runs before the second placement) republishes the pose, and record_place puts the feet into the record's +B0 for the
animate step; the face kept the pose host's hip but not the record's +B0. Both fixed in em_player_pose_host.c (the
align adds the delta to the record's +B0; the face puts the record's +B0 quadword back). The a04b check stays EQUAL at
all five ends, and the row comparison's first camera difference moved from +13369 to the AREA13 arrival (+16439, where
the rows are not aligned).

**Open.** ~~k01's one-frame-early scripted placement in AREA14~~: closed in section 85 (not code: the drive switch's
model serves the arrival scene's voice read one seek field fewer than the original's; with the original's own drive
timing every row is equal and k01 is in CARD_PROOF). ~~a04c's status-page draw~~: closed in section 86 (the page modules' load length; the drive switch now times
screen-module loads, and a04c is EQUAL with it on).

**Tool changes.**
- em_start_at.c: `EM_START_AT_PAD_OUT=<file>` (the effective pad log), `EM_START_AT_FRAMES=2` (the script clock
  counts every engine frame), the a02c_00 / a02c_01 start points.
- em_frontend.c: "engine %u" on the pad end / pad mark report lines; `EM_RELOAD_TRACE_BLOCKS=<rows>` (progress
  blocks keyed on the rows after control).
- tools/creatures_capture.py: the 'ema' route step with arrival re-anchoring, end blocks keyed on the port's frame,
  the bp_<run> jobs and the beatproof folder; scouting: `CREATURES_MEMWATCH_AT=<frame>` (arm the write watches at that
  frame, not at control) and `CREATURES_MEMWATCH_FILE=1` (the fork's records to a file; the fork writes every watch's
  records into the first watch's file and stops at 4 MiB, 43,690 records, so arm late and watch few words).
- tools/beat_card_proof.py (new): `pad`, `check`, `against_capture`.
- src/game/em_player_pose_host.c: the a04b fix above.
- tools/mid_route_beats.py: `CARD_PROOF` (42 runs): a run named there is checked against its capture (the port from
  the card with the same pad must equal the original at every beat end; beats after the original's game over count as
  not reached). Without the capture (disc-derived, never committed) the run falls back to the recording, as does
  `EM_MID_ROUTE_RECORDING=1`. CARD_LIMITS names the proof.

**Gates.** `make` 0 warnings; test-newgame-control PASS (9.599849); test-level14-player-frame-reference PASS (1384 /
1384); test-area11-return PASS; the guided chain's first 20,000 ticks (`watch_takes.py --check --ticks 20000 --root
../extermination-decomp/build/guided_play g01_title_newgame`): 18,420 of 18,420 compared ticks on the recording, all
segments exact (the same on the binary before the a04b fix). `mid_route_beats.py` on the 30 runs that hold the 56
results passing on main, plus a04b: 94 of 119 results PASS and none FAIL; the other 25 are beats after the original's
own game over (a03c_03, a08_02 .. 06, a19d_02 .. 20), not reached. `check_no_disassembly.py --staged` clean; the staged
index builds in isolation. Captures kept in decomp build/fork_refs/beatproof (the runs redone after the rebuild: their
earlier folders sit beside them as *_pre_rebuild).

## 85. Lane FIN-K01 (2026-12-10): k01's one-frame-early placement is the drive model's seek length, not code

Section 84 left k01_04 differing: after the AREA14 arrival every row of the port's card run equals the original's
until the port moves the held player at +4199 and the original at +4200; the release and every later event follow one
frame early. The original answered it.

**Where the frame comes from.** Write watches on the original from the arrival (`CREATURES_MEMWATCH_AT`, decomp
build/fork_refs/scout_k01_r1 .. r3, scouting) and the port's owner trace (`EM_START_AT_TRACE_KINDS` with
`EM_START_AT_TRACE_SPAN=1F0:10`) give the arrival scene's script (owner [5] 0x823760, pool slot 29, script 0x826800)
step by step in both. The first record is 001B82D0 sub 0xC (em_interaction_cinematic_command module sub 12): phase 0
requests the scene's voice stream (001FD4C0), phase 3 waits until the stream-ready byte D_008106F4 is 1, then starts
the fade-in (16 a frame) and advances. Its phases 0..3 run on the same frames in both; the wait ends one frame sooner
in the port (frame 3026, the original's 3027), and every later record of the script runs one frame early from there
(the 370-frame countdown, the wait ending at 4198, the pose align 00182F90 placing the player, the release at the
script's end). rand() stays equal because nothing in the scene draws on the script's clock.

**Why the stream is ready a frame sooner.** The read sequencer's bytes sampled at every loop top on the original
(001FA0D0's phase D_00282157, lane D_00282158, the lane records D_00281FD0; `CREATURES_XSPANS`) against the port's
reads: the area music's read (sector 718677, the first stream read after the area load, 17 seek fields) is abandoned by
the scene's stream stop, the voice read waits for the drive in both and is issued on the same frame (3017), 43,662
sectors past the drive's position. That distance lies in the gap the model never measured (between the fast seek's
1,604 and the full seek's 72,124 sectors, IOP_STREAM.md "Re-derived on the debugging fork"): the model serves the full
seek's 6 fields; the original took 7 (8 polls in phase 2). The read completes one poll later, D_008106F4 becomes 1 one
frame later, and the scene starts one frame later. Not code: the port's code waits on the same byte at the same place;
the drive's seek length is PS2 hardware timing (port CLAUDE.md, "hardware timing is not reproduced"), which the
comparison-only drive switch approximates with one value per distance class.

**Proof.** The original's own drive timing served to the port through the comparison-only drive replay
(`EM_PS2_DRIVE_REPLAY`, IOP_STREAM.md "Drive replay"): a second capture of the same job with the sequencer columns
(decomp build/fork_refs/beatproof_drive/bp_k01, 13,133 rows, disc-derived, never committed) gives 340 reads after
control; tools/beat_card_proof.py `drive_table` keys each on the port's frame (the capture's frame from control less the
original's 213 extra load frames before the AREA14 arrival; reads during those frames are left out) and
`EM_START_AT_COUNTER0` maps the port's script frame onto them. With it the port serves 330 of the 340 (2 other than the
model: the voice read's 7, one more; 19 matched inside the ±2 window, the contiguous refills' known one-field issue
spread; the 10 not reached and one of the 3 port reads with no entry follow the game over, whose screen load the
switch does not time; the other 2 are music reads the scene abandons, which the extraction leaves out), and every row
from the AREA14 arrival to the port run's end (+12004, past the game over at +11791) equals the original's: position, rand(), the
player's +4, health. Without the replay the model's 6 fields put the scene a frame early as before.

**Results.**
- `beat_card_proof.py check k01`: k01_01 .. 04 EQUAL against the original's card run (k01_04 was 0.12 units off and
  D_00810A2C 00 / 10). The original's own card run still fails the recording at all four ends (k01_04 248 units off at
  its game over), as the port's does.
- k01 joins `CARD_PROOF` (tools/mid_route_beats.py): `mid_route_beats.py k01` 4 PASS, k01_05 not reached (after the
  original's game over). `against_capture` takes the run's drive capture whenever it exists (only k01 has one); a run
  without it keeps the model, so the other CARD_PROOF units are unchanged.
- No port code changed: the drive model stays as it is (changing it is the switch owner's decision; one more read in
  the unmeasured gap, 43,662 sectors at 7 fields, joins the divergences IOP_STREAM.md lists).

**Tool changes.** tools/beat_card_proof.py: `drive_table` (the original's reads from a `beatproof_drive` capture, keyed
on the port's frames; the capture command in its comment) and its use in `against_capture`; tools/mid_route_beats.py:
CARD_PROOF k01.

## 86. Lane FIN-A04C (2026-12-10): a04c's status-page draw was the page modules' load length; the drive switch times screen-module loads

Section 84 left card run a04c differing from a04c_01 on: rand() parted at +9488 by one draw, the status background's
pulse (0020A7A0, em_status_background_step) firing on a page frame in the port where the original's had not fired.

**Cause, proven from the original's capture (bp_a04c).** The background steps on every status-page frame except while
the page waits for its module (D_00275BD8 set); layer 1's pulse draws rand() when its phase reaches 180 (0.25 a step).
The reload trace now logs D_00275BD8 and the pulse layers' phase and timer (`"bd8"`, `"bg"`, em_frontend.c) beside the
capture's `bd8` column. Both runs open the status screen on the same frames (+8526, +9361, +9456; the pad closes each
visit on the same frame) and the background is 147.25 / 57.25 at control in the port; what differs is each visit's
module wait:

| Visit (module) | Original D_00275BD8 frames | Port before | Port now |
|---|---:|---:|---:|
| +8526 (0x22) | 8529..8553 (25) | 8529..8538 (10) | 25 |
| +9361 (0x23) | 9364..9387 (24) | 9364..9373 (10) | 24 |
| +9456 (0x1F) | 9496..9513 (18) | 9496..9504 (9) | 18 |
| +9456 (0x23) | 9557..9575 (19) | 9557..9566 (10) | 19 |

The port ran 15 + 14 = 29 more background steps before the third visit, so layer 1 reached 180 at +9488 (29 steps
from 172.75 at +9460); the original, 29 steps behind, reached it after the 0x1F wait, at +9538, 50 frames later.
The port at the time answered these loads at host speed even with the drive switch on: the switch measured only
modules 0x21, 3 and 0x37 (MODULE_LOADER.md 1.7). So the draw follows from load length, case (a), not from a page frame
the port runs for a code reason.

**The switch extended (comparison and option only; the Original default is unchanged).** The guided takes' fork
recordings (decomp `build/drive_replay_guided/<take>/<take>.loader`, with each take's stream `.reads`) hold every
screen-module read's busy polls. Two rules cover them (MODULE_LOADER.md 1.7 "The screen-module rule"):
- the header read is busy 1 field when the drive's head (where its last read of any kind ended, the music stream's
  refills included, in time order) is within 14,496 sectors of it, else 6: 247 of 248 header reads (63 near: 1;
  184 far: 6; one far 7). The idle gap and the distance from the loader's own last read do not decide it;
- the chunk read right after it is busy by its sector count alone (24 / 30: 2, 49: 3, 129 / 145: 7, 161 / 177: 8,
  193: 9, 241: 11; 254 of 254).
`em_module_loader.c` `screen_module_busy` applies them to a screen module's reads (modules 0x1E..0x31: the status pages
and the other screens) that neither the replay nor the MEASURED table covers. Not to the game module (3) or the
attachment modules 0x32..0x35: they load inside an area load (all 95 recorded attachment loads follow an area read),
whose other reads stay at host speed, and timing them alone made g48's and g67's area loads 7 frames longer than the
runs their card proofs' port pads were made from, so both stopped being aligned at their ends. The head comes from the stream drive's model (`em_iop_stream_drive_head`,
`em_stream_live_drive_head`, the binder's head hook). With it the four waits above are the original's frame for frame,
and the LOAD GAME card screen's module 0x2A wait too (23 frames, both). The same arithmetic gives the page waits earlier
captures recorded but the switch did not model (AIMCAP's 28 / 18 / 23 rows, LAUNCHER_OPTIONS.md; not re-run).

**Result.** a04c: a04c_00, a04c_01 and a04c_02 EQUAL against the original's card run; rand() equal on every row from
control to the first area arrival (11,603 rows) but one, +9538, where the original's pulse fires a frame before the
port's and the streams rejoin the next frame. a04c joins CARD_PROOF (tools/mid_route_beats.py). Every CARD_PROOF unit and
a15c re-run against its capture with the rule (44 units, 101 beat ends): all EQUAL; rand() to the first arrival as
before the rule but a04c (1 row), g48 (1 row, 1,258 before) and a04d (374, 388 before).

**The other status-page transients are another mechanism.** a13's 166 and boss's 170 isolated rand() rows are not
module loads (a13's long visit +7203..+8873 loads no module; the rule changes neither count). They are the
background's state at control: the original's is one step ahead. With the port's own words advanced one step at
control (`EM_START_AT_STATUS_BG`, comparison only) a13, boss and a04c are rand()-exact on every row to their first
arrival (11,260 / 8,367 / 11,603) and every beat end stays EQUAL. The step comes from the LOAD GAME card screen,
which steps the background from its first frame (mc state 01 00) to its exit (mc state 03 02 03 01): 231 frames in
the original's capture, 230 in the port's run. Inside it the card record's first step (D_00810040 +2 from 0 to 1) took 9 frames in the
original and 3 in the port, and the drivers' presses fall differently (section 55 found the same 230 / 231 on fc_k3c). That is
the memory card's and the capture driver's timing, not the disc and not a code path; not changed here. a15c was
already exact (0 rows).

**k01's far seek (the orchestrator's request).** FIN-K01 found k01's voice read 43,662 sectors past the head taking 7
seek fields where the stream drive model serves 6. Measured over the guided takes' 14,778 stream reads with a known
head (decomp `build/drive_replay_guided`): in the model's unmeasured gap (1,605..72,123) 36 reads, 2 fields up to
14,496 (19 of 20; one 6 at 9,432), and from 26,678 on 11 reads of 6 and 5 of 7 (36,284 7, 37,756 6, 40,928 6, 41,988 7,
42,004 7, 44,412 7, 44,746 6, 53,990 7). Over all 868 reads beyond 1,604 the 7s are spread through every distance
(13 of 252 in the measured full class, 77 of 580 beyond it), and neither the target sector, the head's sector nor the
idle gap before the read separates 6 from 7. A distance rule that gives k01's read 7 would serve the wrong value to most
recorded reads near it, so the model is unchanged; k01 keeps FIN-K01's drive replay (section 85). Proposed lane: a
fork capture with logging probes on the stream read's issue (00112610) and its completion poll, with the EE cycle, over
a stretch with many far seeks, to test whether the issue time inside the field decides 6 or 7 (the loop top is
vsync-locked in every take: its phase does not vary). If it does, that is the EE's timing within the frame, which the
port does not reproduce, and the replay stays the comparison tool. The same capture can settle the model's 2-or-6
boundary between 14,496 and 26,678 (the nearest-range rule serves 2 up to 36,864, where the fork took 6).

**Gates.** `make -j8 INC=1` 0 warnings; `make test-newgame-control` PASS 9.599849 (locked_ticks 1301: the switch is
off there); `make test-start-at` PASS; the guided chain's first 20,000 ticks (`watch_takes.py --check --ticks 20000`,
drive replay on) 18,420 of 18,420 compared ticks on the recording, every segment exact; `check_no_disassembly.py
--staged` clean.

**Port code changed.** em_module_loader.c / .h (the screen-module rule, the head hook), em_iop_stream.c / .h
(`em_iop_stream_drive_head`), em_stream_live.c / .h (`em_stream_live_drive_head`), em_scene_bindings.c (the head
hook), em_frontend.c (the reload trace's `bd8` and `bg`), tools/mid_route_beats.py (a04c in CARD_PROOF). Docs:
MODULE_LOADER.md 1.7, LAUNCHER_OPTIONS.md, FIDELITY_FEATURES.md.
