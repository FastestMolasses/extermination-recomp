#!/usr/bin/env python3
"""The middle of the route to the first boss, beat by beat, from start cards.

AREA22 (a22_00..02, SIXTH_LEVEL_ROUTE.md), AREA01's upper floor (a01u_00..02,
a01u_s0 / s1) and AREA06 (a06_00..05, SEVENTH_LEVEL_ROUTE.md), and the way
back (a06b, a01v, a22b: EIGHTH_LEVEL_ROUTE.md). The New Game route smoke
compares them row for row through a04b_03 (tools/test_level_smoke_area01r.py);
here any beat runs alone, from the start-point card built from its fork recording's source state (tools/build_start_saves.py,
EM_START_AT): the boot title's LOAD GAME of that state's progress block,
placed at the recorded player position, then the beat's recorded pad
(EM_START_AT_PAD, the recorder's effective pad: no recorded corrections on
these beats) steered along the recorded path (EM_START_AT_PATH).

A loaded game is not the recording's machine state (the RNG, the timers,
the actors' states and the camera come from the area load, not from the
route), so these runs are not row-by-row comparisons. What each run checks:

  1. no fail-stop: the run reaches the pad script's end without a fault
     line (a worker fault, the loader's, the stream lanes', the GS head's);
  2. the beat's end state: at the script's end the progress block
     D_00810700..D_00810D3F equals the recording's end snapshot, but for
     the bytes a loaded game or the run's clock owns (the frame count
     D_00810750..53, the load pose D_00810710..2F, the loaded flag +0x0F and
     the check byte +0x63F); every other difference is listed by offset;
  3. the end position is within END_RADIUS of the recording's last row
     (the steering keeps the route, not the exact float path).

A run named in CARD_PROOF is checked against the original instead (FINISH_LINE.md section 84): the
original LOADed the same card on the fork and played the port's effective pad (tools/beat_card_proof.py,
decomp build/fork_refs/beatproof/bp_<run>/), and the port from the card with that pad must equal it at
every beat's end (the progress block but OWNED, the position, the frame counter). EM_MID_ROUTE_RECORDING=1
checks such a run against the recording as before.

Usage (native arm64 macOS; build/extermination and make start-saves first):

  python3 tools/mid_route_beats.py --list
  python3 tools/mid_route_beats.py                       # every chain, in route order
  python3 tools/mid_route_beats.py a22 a06               # some chains
  python3 tools/mid_route_beats.py --single a22_02       # one beat from its own card

Output: build/mid_route/<beat>.log (the run; a FAIL's problems beyond the first three, cut to 300
characters, in <log>.<beat>.problems.txt; EM_VERBOSE=1 prints them all), build/mid_route/pads/ (the
pads and paths, disc-derived: never committed).
"""
import json
import math
import os
import re
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import reference_root as refs  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
BIN = Path(os.environ.get('EM_MID_ROUTE_BIN', str(ROOT / 'build/extermination')))
OUT = ROOT / 'build/mid_route'
# The host switches of a run: headless, unpaced, silent; tools/watch_recording.py
# replaces them to show the same run in a window.
HOST = dict(EM_HEADLESS='1', EM_UNCAPPED='1', EM_MUTE='1')
# A beat's checks read no picture: skip the draws (EM_NO_RENDER, docs/LAUNCHER_OPTIONS.md; proof:
# tools/test_norender_equal.py). EM_MID_ROUTE_RENDER=1 draws as before.
if os.environ.get('EM_MID_ROUTE_RENDER') != '1':
    HOST['EM_NO_RENDER'] = '1'
# Seconds without a new pad frame line before a run gives up (None: the timeout
# alone). A player who died stops the script's clock.
STALL = None
END_RADIUS = 4.0
PAD_MAX = 65536
BLOCK, SIZE = 0x810700, 0x640
# The block bytes a loaded game or the run's clock owns (see the docstring).
OWNED = set(range(0x10, 0x30)) | set(range(0x50, 0x54)) | {0x0F, 0x63F}

A04B_ROUTE = 'levels-recordings-20261018-10/s87/route_a04b'
A13_ROUTE = 'levels-recordings-20261018-10/s87/route_a13'
BOSS_ROUTE = 'boss_fight_20261030/s87/route_a04b'
A13B_ROUTE = 'levels-recordings-20261018-11/s87/route_a13b'
A13BS_ROUTE = 'levels-recordings-20261018-18/s87/route_a13b'
A13C_ROUTE = 'levels-recordings-20261018-11/s87/route_a13c'
A13D_ROUTE = 'levels-recordings-20261018-12/s87/route_a13d'
A19_ROUTE = 'levels-recordings-20261018-10/s87/route_a19'
A19B_ROUTE = 'levels-recordings-20261018-13/s87/route_a19b'
A19C0_ROUTE = 'levels-recordings-20261018-14/s87/route_a19c'
A19C_ROUTE = 'levels-recordings-20261018-17/s87/route_a19c'
A19D_ROUTE = 'levels-recordings-20261018-19/s87/route_a19d'
A15_ROUTE = 'levels-recordings-20261018-19/s87/route_a15'
A15B_ROUTE = 'levels-recordings-20261018-19/s87/route_a15b'
A15C_ROUTE = 'levels-recordings-20261018-25/s87/route_a15b'
A03_ROUTE = 'levels-recordings-20261018-26/s87/route_a03'
A03B_ROUTE = 'levels-recordings-20261030-1/s87/route_a03b'
A08_ROUTE = 'levels-recordings-20261030-1/s87/route_a08'
A03C_ROUTE = 'levels-recordings-20261030-1/s87/route_a03c'
A04C_ROUTE = 'levels-recordings-20261030-1/s87/route_a04c'
A07_ROUTE = 'levels-recordings-20261030-1/s87/route_a07'
A03D_ROUTE = 'levels-recordings-20261031-1/s87/route_a03d'
A04D_ROUTE = 'levels-recordings-20261031-1/s87/route_a04d'
A07B_ROUTE = 'levels-recordings-20261031-1/s87/route_a07b'
A04E_ROUTE = 'levels-recordings-20261102-1/s87/route_a04e'
A02C_ROUTE = 'levels-recordings-20261102-1/s87/route_a02c'
# Constructed starts (docs/EIGHTEENTH_LEVEL_ROUTE.md "Constructed starts"): the k01 beats run on
# from the original's LOAD of the constructed card k01; the cards below are their source states.
K01_ROUTE = 'levels-recordings-20261102-1/s87/route_k01'
# AREA17 from Claude's guided run (lane PORT-LIVE2): the kept takes g45 .. g48 as a route set
# (tools/capture_from_take.py; each beat's end is its take's end.p2s, its rows and pad the take's).
G17_ROUTE = 'guided-20261117/s87/route_g17'
# AREA16 from the same run (lane PORT-LIVE-A16): the kept takes g59 .. g68 as a route set
G16_ROUTE = 'guided-20261117/s87/route_g16'
# The endgame from the same run (lane PORT-LIVE-A2021): the kept takes g72 .. g80 as a route set
G20_ROUTE = 'guided-20261117/s87/route_g20'
# beat: (start card, route recording, beat folder). A group's first beat
# starts from the group's arrival card; a01u_s1 starts where a01u_00 does.
BEATS = {
    # lane FIN-CAPS (R12 / K10): AREA01's third conversation 0x82A660 played, not skipped
    'a01_s7': ('a01_s7', 's87/route_a01', 'a01_s7_npc_third_talk'),
    'a22_00': ('area22', 's87/route_a22', 'a22_00_door7'),
    'a22_01': ('a22_01', 's87/route_a22', 'a22_01_corridor'),
    'a22_02': ('a22_02', 's87/route_a22', 'a22_02_progression_exit'),
    'a01u_00': ('a01u', 's87/route_a01u', 'a01u_00_gap_jump'),
    'a01u_s0': ('a01u_s0', 's87/route_a01u', 'a01u_s0_pickup'),
    'a01u_01': ('a01u_01', 's87/route_a01u', 'a01u_01_catwalk_event'),
    'a01u_02': ('a01u_02', 's87/route_a01u', 'a01u_02_progression_exit'),
    'a01u_s1': ('a01u', 's87/route_a01u', 'a01u_s1_door18_back'),
    'a06_00': ('area06', 's87/route_a06', 'a06_00_beam'),
    'a06_01': ('a06_01', 's87/route_a06', 'a06_01_crate_door2'),
    'a06_02': ('a06_02', 's87/route_a06', 'a06_02_keypad'),
    'a06_03': ('a06_03', 's87/route_a06', 'a06_03_room_out'),
    'a06_04': ('a06_04', 's87/route_a06', 'a06_04_beam_collapse'),
    'a06_05': ('a06_05', 's87/route_a06', 'a06_05_door3_locked'),
    'a06b_00': ('a06b', 's87/route_a06b', 'a06b_00_trigger_jump'),
    'a06b_01': ('a06b_01', 's87/route_a06b', 'a06b_01_door1'),
    'a01v_00': ('a01v', 's87/route_a01v', 'a01v_00_catwalk_east'),
    'a01v_01': ('a01v_01', 's87/route_a01v', 'a01v_01_gap_jump'),
    'a01v_02': ('a01v_02', 's87/route_a01v', 'a01v_02_door18'),
    'a22b_00': ('a22b', 's87/route_a22b', 'a22b_00_to_door7'),
    'a22b_01': ('a22b_01', 's87/route_a22b', 'a22b_01_door6'),
    # AREA04's second visit (the fork continuation; EIGHTH_LEVEL_ROUTE.md):
    # to the first boss. The creature is spawned by the run's event [3]
    # script when the chain plays a04b_03; a04b_04 ends in AREA13.
    'a04b_00': ('a04b_00', A04B_ROUTE, 'a04b_00_door45'),
    'a04b_01': ('a04b_01', A04B_ROUTE, 'a04b_01_npc'),
    'a04b_02': ('a04b_02', A04B_ROUTE, 'a04b_02_door45_out'),
    'a04b_03': ('a04b_03', A04B_ROUTE, 'a04b_03_reader'),
    'a04b_04': ('a04b_04', A04B_ROUTE, 'a04b_04_lift'),
    # The first boss (tools/capture_boss_fight.py): from a04b_03's end the
    # fight, the drop, the lift with flag 0x12 = 0xFF.
    'a04b_s5': ('a04b_03', BOSS_ROUTE, 'a04b_s5_fight'),
    'a04b_s6': ('a04b_03', BOSS_ROUTE, 'a04b_s6_drop'),
    'a04b_s7': ('a04b_03', BOSS_ROUTE, 'a04b_s7_lift'),
    # The intended win: the SHOTGUN UNIT fitted (card boss, a04b_g2's source).
    'a04b_g0': ('a04b_02', BOSS_ROUTE, 'a04b_g0_shotgun'),
    'a04b_g1': ('a04b_02', BOSS_ROUTE, 'a04b_g1_door45'),
    'a04b_g2': ('boss', BOSS_ROUTE, 'a04b_g2_reader'),
    'a04b_g3': ('boss', BOSS_ROUTE, 'a04b_g3_fight'),
    'a04b_g4': ('boss', BOSS_ROUTE, 'a04b_g4_drop'),
    'a04b_g5': ('boss', BOSS_ROUTE, 'a04b_g5_lift'),
    # AREA13 (NINTH_LEVEL_ROUTE.md): a13_05 ends in AREA19 (no host yet).
    'a13_00': ('area13', A13_ROUTE, 'a13_00_door8'),
    'a13_01': ('a13_01', A13_ROUTE, 'a13_01_door14'),
    'a13_02': ('a13_02', A13_ROUTE, 'a13_02_door17'),
    'a13_03': ('a13_03', A13_ROUTE, 'a13_03_item27'),
    'a13_04': ('a13_04', A13_ROUTE, 'a13_04_hatch'),
    'a13_05': ('a13_05', A13_ROUTE, 'a13_05_shaft'),
    # AREA13's second load (TENTH / ELEVENTH / TWELFTH_LEVEL_ROUTE.md, lane M1):
    # a13b_05 ends in AREA04 entry 7; a13d_07 ends at hatch [63], the beat
    # before AREA19's entry 10 (a19b is lane J1's).
    'a13b_00': ('a19_02', 'levels-recordings-20261018-10/s87/route_a13b', 'a13b_00_ladder_up'),
    'a13b_01': ('a13b_01', A13B_ROUTE, 'a13b_01_door17'),
    'a13b_02': ('a13b_02', A13B_ROUTE, 'a13b_02_button15'),
    'a13b_03': ('a13b_03', A13B_ROUTE, 'a13b_03_door8'),
    'a13b_04': ('a13b_04', A13B_ROUTE, 'a13b_04_lift_call'),
    'a13b_05': ('a13b_05', A13B_ROUTE, 'a13b_05_lift_ride'),
    'a13b_s0': ('a13c_00', A13BS_ROUTE, 'a13b_s0_roof_ladder'),
    'a13c_00': ('a13c_00', A13C_ROUTE, 'a13c_00_recharger'),
    'a13c_01': ('a13c_01', A13C_ROUTE, 'a13c_01_to_machine'),
    'a13c_02': ('a13c_02', A13C_ROUTE, 'a13c_02_battery'),
    'a13c_03': ('a13c_03', A13C_ROUTE, 'a13c_03_blast'),
    'a13c_04': ('a13c_04', A13C_ROUTE, 'a13c_04_cure'),
    'a13c_05': ('a13c_05', A13C_ROUTE, 'a13c_05_boom'),
    'a13c_06': ('a13c_06', A13C_ROUTE, 'a13c_06_south'),
    'a13d_00': ('a13d_00', A13D_ROUTE, 'a13d_00_stair'),
    'a13d_01': ('a13d_01', A13D_ROUTE, 'a13d_01_ladder405'),
    'a13d_02': ('a13d_02', A13D_ROUTE, 'a13d_02_block890'),
    'a13d_03': ('a13d_03', A13D_ROUTE, 'a13d_03_jump'),
    'a13d_04': ('a13d_04', A13D_ROUTE, 'a13d_04_ladder426'),
    'a13d_05': ('a13d_05', A13D_ROUTE, 'a13d_05_ladder432'),
    'a13d_06': ('a13d_06', A13D_ROUTE, 'a13d_06_door20'),
    'a13d_07': ('a13d_07', A13D_ROUTE, 'a13d_07_hatch63'),
    'a19b_00': ('a13d_07', A19B_ROUTE, 'a19b_00_arrival'),
    # AREA19 (lane J1): the entry-9 rooms, entry 10's side and sub 1. The
    # arrival by the hatch [63] (a19b_00) and door [50]'s AREA15 scene are
    # the other lanes'.
    'a19_00': ('area19', A19_ROUTE, 'a19_00_duct'),
    'a19_01': ('a19_01', A19_ROUTE, 'a19_01_pickup_g2'),
    'a19_02': ('a19_02', A19_ROUTE, 'a19_02_duct_back'),
    'a19b_01': ('a19b_01', A19B_ROUTE, 'a19b_01_ledge'),
    'a19b_02': ('a19b_02', A19B_ROUTE, 'a19b_02_ladder1023'),
    'a19c_00': ('a19c_00', A19C0_ROUTE, 'a19c_00_bar840'),
    'a19c_01': ('a19c_01', A19C_ROUTE, 'a19c_01_bar841'),
    'a19c_02': ('a19c_02', A19C_ROUTE, 'a19c_02_use7'),
    'a19c_03': ('a19c_03', A19C_ROUTE, 'a19c_03_slide'),
    'a19c_04': ('a19c_04', A19C_ROUTE, 'a19c_04_walkway'),
    'a19c_05': ('a19c_05', A19C_ROUTE, 'a19c_05_door27'),
    'a19c_06': ('a19c_06', A19C_ROUTE, 'a19c_06_ladder959'),
    'a19c_07': ('a19c_07', A19C_ROUTE, 'a19c_07_door52'),
    'a19d_00': ('a19d_00', A19D_ROUTE, 'a19d_00_beastA'),
    'a19d_01': ('a19d_01', A19D_ROUTE, 'a19d_01_ceiling'),
    'a19d_02': ('a19d_02', A19D_ROUTE, 'a19d_02_lockB'),
    'a19d_03': ('a19d_03', A19D_ROUTE, 'a19d_03_beastB'),
    'a19d_04': ('a19d_04', A19D_ROUTE, 'a19d_04_alcove'),
    'a19d_05': ('a19d_05', A19D_ROUTE, 'a19d_05_valve37'),
    'a19d_06': ('a19d_06', A19D_ROUTE, 'a19d_06_g3'),
    'a19d_07': ('a19d_07', A19D_ROUTE, 'a19d_07_cage'),
    'a19d_08': ('a19d_08', A19D_ROUTE, 'a19d_08_west'),
    'a19d_09': ('a19d_09', A19D_ROUTE, 'a19d_09_westdeck'),
    'a19d_10': ('a19d_10', A19D_ROUTE, 'a19d_10_area82E050'),
    'a19d_11': ('a19d_11', A19D_ROUTE, 'a19d_11_bar858'),
    'a19d_12': ('a19d_12', A19D_ROUTE, 'a19d_12_post'),
    'a19d_13': ('a19d_13', A19D_ROUTE, 'a19d_13_bar1195'),
    'a19d_14': ('a19d_14', A19D_ROUTE, 'a19d_14_roof'),
    'a19d_15': ('a19d_15', A19D_ROUTE, 'a19d_15_deckB'),
    'a19d_16': ('a19d_16', A19D_ROUTE, 'a19d_16_ladder694'),
    'a19d_17': ('a19d_17', A19D_ROUTE, 'a19d_17_seal_far'),
    'a19d_18': ('a19d_18', A19D_ROUTE, 'a19d_18_seal'),
    'a19d_19': ('a19d_19', A19D_ROUTE, 'a19d_19_flights'),
    'a19d_20': ('a19d_20', A19D_ROUTE, 'a19d_20_door50'),
    # AREA15 (FOURTEENTH / FIFTEENTH_LEVEL_ROUTE.md): sub 0's way out, sub 1's
    # event, the forced return, the two scripts, the bed, door [14].
    'a15a_00': ('area15', 'area15_arrival_20261030/s87/route_a15a', 'a15a_00_arrival'),
    'a15_00': ('a15_00', A15_ROUTE, 'a15_00_door14'),
    'a15b_00': ('a15b_00', A15B_ROUTE, 'a15b_00_event'),
    'a15b_01': ('a15b_01', A15B_ROUTE, 'a15b_01_return'),
    'a15b_02': ('a15b_02', A15B_ROUTE, 'a15b_02_scripts'),
    'a15b_03': ('a15b_03', A15C_ROUTE, 'a15b_03_bed'),
    'a15b_04': ('a15b_04', A15C_ROUTE, 'a15b_04_door14'),
    # AREA03 sub 0's lift (the last recorded beat).
    'a03_00': ('a03_00', A03_ROUTE, 'a03_00_elevator'),
    # The sixteenth level (SIXTEENTH_LEVEL_ROUTE.md).
    'a03b_00': ('a03b_00', A03B_ROUTE, 'a03b_00_door13'),
    'a03b_01': ('a03b_01', A03B_ROUTE, 'a03b_01_duct_west'),
    'a03b_02': ('a03b_02', A03B_ROUTE, 'a03b_02_duct_east'),
    'a03b_03': ('a03b_03', A03B_ROUTE, 'a03b_03_item2a'),
    'a03b_04': ('a03b_04', A03B_ROUTE, 'a03b_04_back'),
    'a03b_05': ('a03b_05', A03B_ROUTE, 'a03b_05_slider'),
    'a03b_06': ('a03b_06', A03B_ROUTE, 'a03b_06_lift'),
    'a08_00': ('a08_00', A08_ROUTE, 'a08_00_door17'),
    'a08_01': ('a08_01', A08_ROUTE, 'a08_01_magazine'),
    'a08_02': ('a08_02', A08_ROUTE, 'a08_02_switch'),
    'a08_03': ('a08_03', A08_ROUTE, 'a08_03_slider'),
    'a08_04': ('a08_04', A08_ROUTE, 'a08_04_ceiling'),
    'a08_05': ('a08_05', A08_ROUTE, 'a08_05_terminal'),
    'a08_06': ('a08_06', A08_ROUTE, 'a08_06_back'),
    'a03c_00': ('a03c_00', A03C_ROUTE, 'a03c_00_slider'),
    'a03c_01': ('a03c_01', A03C_ROUTE, 'a03c_01_duct'),
    'a03c_02': ('a03c_02', A03C_ROUTE, 'a03c_02_seal'),
    'a03c_03': ('a03c_03', A03C_ROUTE, 'a03c_03_door24'),
    'a04c_00': ('a04c_00', A04C_ROUTE, 'a04c_00_event'),
    'a04c_01': ('a04c_01', A04C_ROUTE, 'a04c_01_door73'),
    'a04c_02': ('a04c_02', A04C_ROUTE, 'a04c_02_lift'),
    'a07_00': ('a07_00', A07_ROUTE, 'a07_00_switch'),
    'a03d_00': ('a03d_00', A03D_ROUTE, 'a03d_00_seal'),
    'a03d_01': ('a03d_01', A03D_ROUTE, 'a03d_01_door24'),
    'a04d_00': ('a04d_00', A04D_ROUTE, 'a04d_00_event'),
    'a04d_01': ('a04d_01', A04D_ROUTE, 'a04d_01_door73'),
    'a04d_02': ('a04d_02', A04D_ROUTE, 'a04d_02_lift'),
    'a07b_00': ('a07b_00', A07B_ROUTE, 'a07b_00_switch'),
    'a07b_01': ('a07b_01', A07B_ROUTE, 'a07b_01_sub2'),
    'a07b_02': ('a07b_02', A07B_ROUTE, 'a07b_02_duct'),
    'a07b_03': ('a07b_03', A07B_ROUTE, 'a07b_03_sub3'),
    'a07b_04': ('a07b_04', A07B_ROUTE, 'a07b_04_terminal'),
    'a07b_05': ('a07b_05', A07B_ROUTE, 'a07b_05_back'),
    'a07b_06': ('a07b_06', A07B_ROUTE, 'a07b_06_duct'),
    'a07b_07': ('a07b_07', A07B_ROUTE, 'a07b_07_lift'),
    'a04e_00': ('a04e_00', A04E_ROUTE, 'a04e_00_hall'),
    'a04e_01': ('a04e_01', A04E_ROUTE, 'a04e_01_door41'),
    'a02c_00': ('a02c_00', A02C_ROUTE, 'a02c_00_seal'),
    'a02c_01': ('a02c_01', A02C_ROUTE, 'a02c_01_door22'),
    'k01_01': ('k01_01', K01_ROUTE, 'k01_01_slab'),
    'k01_02': ('k01_02', K01_ROUTE, 'k01_02_item26'),
    'k01_03': ('k01_03', K01_ROUTE, 'k01_03_item19'),
    'k01_04': ('k01_04', K01_ROUTE, 'k01_04_face'),
    'k01_05': ('k01_05', K01_ROUTE, 'k01_05_plateau'),
    'g46': ('g46', G17_ROUTE, 'g46_area17_ramp'),
    'g47': ('g47', G17_ROUTE, 'g47_area17_roger'),
    'g48': ('g48', G17_ROUTE, 'g48_area17_cable'),
    'g61': ('g61', G16_ROUTE, 'g61_area16_water'),
    'g62': ('g62', G16_ROUTE, 'g62_area16_sub1'),
    'g63': ('g63', G16_ROUTE, 'g63_area16_recharge'),
    'g64': ('g64', G16_ROUTE, 'g64_area16_booth'),
    'g65': ('g65', G16_ROUTE, 'g65_area16_vaccine'),
    'g66': ('g66', G16_ROUTE, 'g66_area16_bed'),
    'g67': ('g67', G16_ROUTE, 'g67_area16_out'),
    'g72': ('g72', G20_ROUTE, 'g72_area13_area04'),
    'g73': ('g73', G20_ROUTE, 'g73_area04_area20'),
    'g74': ('g74', G20_ROUTE, 'g74_area20_tag8'),
    'g75': ('g75', G20_ROUTE, 'g75_area20_area21'),
    'g76': ('g76', G20_ROUTE, 'g76_area21_prep'),
    'g77': ('g77', G20_ROUTE, 'g77_area21_phase1'),
    'g78': ('g78', G20_ROUTE, 'g78_area21_phase2'),
    'g79': ('g79', G20_ROUTE, 'g79_area21_phase3'),
}
GROUPS = {'a22': ('a22_',), 'a01u': ('a01u_',), 'a06': ('a06_',), 'a06b': ('a06b_',), 'a01v': ('a01v_',),
          'a22b': ('a22b_',), 'a04b': ('a04b_0',), 'boss': ('a04b_s',), 'bossg': ('a04b_g',),
          'a15a': ('a15a_',), 'a15': ('a15_',), 'a15b': ('a15b_',), 'a03': ('a03_',),
          'a13': ('a13_',), 'a19': ('a19_',), 'a19b': ('a19b_',), 'a19c': ('a19c_',), 'a19d': ('a19d_',),
          'a03b': ('a03b_',), 'a08': ('a08_',), 'a03c': ('a03c_',), 'a04c': ('a04c_',), 'a07': ('a07_',),
          'a03d': ('a03d_',), 'a04d': ('a04d_',), 'a07b': ('a07b_',), 'a04e': ('a04e_',), 'a02c': ('a02c_',), 'k01': ('k01_0',)}
# Legacy-mode notes that are not faults: 001D1EF0 / 00200830 (every load), and
# AREA11's two (em_scene_bindings UM_00199C50 / UM_001CB590: the first level has
# no reader of the collision scratch metadata, and its walk's current-actor store
# has no bone-palette tail), which an AREA11 load from a card reports (chain g11).
FAULT = re.compile(r'FAULT|faulted|fault:|the game task is stopped|refused|Assertion|'
                   r'(?<!Mkdir, )fail-stop|reached without port code: (?!001D1EF0|00200830|00199C50|001CB590)')


def beat_dir(beat):
    _card, route, folder = BEATS[beat]
    return refs.capture(route) / folder


# Beats whose card is the LOAD GAME of an area request (lane PORT-LIVE-A17): the source state
# holds the next area's bytes with its load still ahead (g46: g45's end, AREA17 entry 0), so the
# card's own load has run before control. The recording's rows up to the original's placement
# (001B07C0: the first row whose position leaves row 0's) and the two frames after it are dropped:
# the port places the player at the frame before control and starts the script two frames after
# its placement. Row k of the trimmed beat is the recording's row k + skip.
REQUEST_CARDS = {'g46'}


def request_skip(rows):
    """The rows a request card's load and placement take: the placement row + 2."""
    placed = next(i for i in range(1, len(rows)) if rows[i]['pos'] != rows[0]['pos'])
    assert all(r['ph'] in ('L', 'P') for r in rows[:placed + 1]), 'a request card\'s load holds play'
    return placed + 2


def trace(beat):
    t = json.loads((beat_dir(beat) / 'trace.json').read_text())
    assert not t.get('teleports'), (beat, 'reference contains teleports')
    assert not t.get('v263_pad_corrections'), (beat, 'a recorded pad correction: not modelled here')
    assert len(t['rows']) == t['frames'] + 1, (beat, 'truncated reference')
    if beat in REQUEST_CARDS:
        skip = request_skip(t['rows'])
        held = [r for r in t['inputs'] if r['f'] <= skip]
        assert all(r['buttons'] == 0 and (r['lx'], r['ly']) == (127, 127) for r in held), (beat, 'input in the load')
        rows = [dict(r, f=r['f'] - skip) for r in t['rows'][skip:]]
        inputs = [dict(held[-1], f=0)] + [dict(r, f=r['f'] - skip) for r in t['inputs'] if r['f'] > skip]
        # the rand() word of the first kept row (TRACE_RANDS' convention: script frame 0 takes it)
        t = dict(t, rows=rows, inputs=inputs, frames=t['frames'] - skip, first_counter=t['first_counter'] + skip,
                 skip=skip, skip_rand=t['rows'][skip]['rand'])
    return t


# Neutral frames before a beat's first row in a run from a card: AREA13's
# lift replays its door script at a loaded game's arrival (the recording's
# row 0 is past it, the player locked), so the recorded walk waits for it.
LEAD = {'a13_00': 210, 'a08_00': 195, 'a07_00': 195, 'a07b_00': 195, 'a03c_00': 210}


# Steering only (no pad byte changes): a recorded press made at the very edge of
# a Use's reach. a13c_01's Cross on door [17] stands 0.1 inside it: a card's
# player standing 0.2 short of the row misses, so the rows aim further in.
# a13c_05's walk along [44]'s platform stops pushing a corner the steered walk
# overruns into the drop west of it: the rows stop 2 units east of the corner.
PATH_EDIT = {'a13c_01': ((140, 166, 772.5, 1256.0),),
             'a13c_05': ((846, 934, 811.5, 1129.5),)}


def prepare(name, beats):
    """The chain's EMA1 pad (each beat's recorded commands, placed at its
    first counter relative to the chain's first beat), its path (the
    recorded x, z per row; a counter gap between beats holds the last
    position) and the marks (each beat's last row but the last beat's)."""
    traces = [trace(b) for b in beats]
    base = traces[0]['first_counter']
    pads = OUT / 'pads'
    pads.mkdir(parents=True, exist_ok=True)
    rows, sent, path, marks = [], None, [], []
    lead = LEAD.get(beats[0], 0)
    if lead:
        r0 = traces[0]['rows'][0]
        path = [(r0['pos'][0], r0['pos'][2], r0['yaw'])] * lead
        rows.append((0, 0, 127, 127))
        sent = (0, 127, 127)
    for b, t in zip(beats, traces):
        off = t['first_counter'] - base + lead
        # a beat may start on the previous beat's last counter (row 0 = that
        # row: the sixteenth level's recordings)
        assert off >= len(path) - 1, (b, 'beats overlap', off, len(path))
        del path[off:]
        while len(path) < off:
            path.append(path[-1])
        for r in t['inputs']:
            value = (r['buttons'], r['lx'], r['ly'])
            if value != sent or (rows and rows[-1][0] == r['f'] + off):
                rows.append((r['f'] + off, *value))
                sent = value
        rows_path = [(r['pos'][0], r['pos'][2], r['yaw']) for r in t['rows']]
        for lo, hi, x, z in PATH_EDIT.get(b, ()):
            rows_path[lo:hi + 1] = [(x, z, yaw) for _x, _z, yaw in rows_path[lo:hi + 1]]
        path += rows_path
        marks.append(off + t['frames'])
    last = marks.pop()
    # PAD_MAX: em_start_at.c's row limit (65536 since the guided chains; g78 sends 7,501 changes)
    assert rows and len(rows) <= PAD_MAX and all(0 <= f <= last for f, *_ in rows), name
    pad = pads / f'{name}.pad'
    pad.write_text('\n'.join([f'EMA1 1 {last} 1'] + [f'{f} {b:x} {lx} {ly}' for f, b, lx, ly in rows]) + '\n')
    path_file = pads / f'{name}.path'
    path_file.write_text('\n'.join(f'{i} {x!r} {z!r} {y!r}' for i, (x, z, y) in enumerate(path)) + '\n')
    return pad, path_file, marks, traces


def source_rand(beat):
    """The recording's rand() state word (*D_0024295C + 0x58) in the beat's
    source state: the creatures draw the recording's stream from control
    (EM_START_AT_RAND, comparison only)."""
    t = json.loads((beat_dir(beat) / 'trace.json').read_text())
    if beat in REQUEST_CARDS:
        return int(trace(beat)['skip_rand'], 16)
    ram = (refs.recorded_path(t['source_state']).resolve().parent / 'eeMemory.bin').read_bytes()
    block = int.from_bytes(ram[0x24295C:0x242960], 'little')
    return int.from_bytes(ram[block + 0x58:block + 0x5C], 'little')


# The beats whose source state holds the bugs where the route left them, not
# at a load's placements (0012A5D0 nodes chase the player): the comparison
# anchor EM_START_AT_RESTORE gives them the source state's records and clock
# at script frame 0 (docs/STARTUP.md; comparison only).
RESTORE = {'a08_01', 'a08_02', 'a08_03', 'a08_04', 'a08_05', 'a08_06', 'a07_00', 'a07b_00', 'a07b_01', 'a07b_02',
           'a07b_03', 'a07b_04', 'a07b_05', 'a07b_06', 'a07b_07'}


# The actions whose motion the stick or a script drives directly, where steering
# only harms: hangs 32, 34, 40; the crawl 44, 45, 46 (a junction turns on the
# stick); the slide 48. A beat may add its own: a13c_04's cure (62, 65), whose hit
# the steering drags back. Not generally: elsewhere 62 is a bite's recoil, which
# the steering keeps on the recording's path.
RAW_ACTIONS = (32, 34, 40, 44, 45, 46, 48)
RAW_BEAT = {'a13c_04': (62, 65)}


def raw_rows(beats, traces, lead):
    """The script frames of RAW_ACTIONS: the stick is the recorded one there."""
    out, base = [], traces[0]['first_counter']
    for beat, t in zip(beats, traces):
        off = t['first_counter'] - base + lead
        at = None
        actions = RAW_ACTIONS + RAW_BEAT.get(beat, ())
        for r in t['rows']:
            if r.get('m1F0') in actions:     # a guided take's rows carry it at row 0 only
                at = r['f'] if at is None else at
                end = r['f']
            elif at is not None:
                out.append((at + off, end + off + 2))
                at = None
        if at is not None:
            out.append((at + off, end + off + 2))
    return ','.join(f'{a}-{b}' for a, b in out[:16])


BEAT_MODE = {'a08_02': 'steer', 'a08_03': 'steer', 'a08_04': 'steer', 'a08_06': 'steer', 'a07_00': 'steer',
             'a07b_00': 'both', 'a07b_03': 'both', 'a07b_07': 'both'}

# Lane N1's beats (AREA03 subs 1 and 2, AREA04 sub 1): the per-row rand() table,
# the load anchors, and on RESTORE_STEERED the source's creatures; the steering
# stays (a card's camera is not the recording's).
N1_BEATS = ('a03b_', 'a03c_', 'a03d_', 'a04c_', 'a04d_')
# Beats that cross a load with only its anchor (EM_START_AT_LOADS): the
# constructed start k01's AREA00 sub 2 -> AREA14 load (k01_02), whose end
# block holds the infection drain's phase (0015D100 counts the player's
# +0x2FC only in play; the host drive's shorter load ran it ~300 frames longer).
LOAD_BEATS = ('k01_',)
RESTORE_STEERED = {'a03b_02', 'a03b_03', 'a03b_04', 'a03b_05', 'a03c_02', 'a03c_03', 'a03d_00', 'a04c_01', 'a04c_02',
                   'a04d_01', 'a04d_02'}


def restore_anchor(beat):
    t = json.loads((beat_dir(beat) / 'trace.json').read_text())
    folder = refs.recorded_path(t['source_state']).resolve().parent
    clock = int.from_bytes((folder / 'scratchpad.bin').read_bytes()[0x3B68:0x3B6C], 'little')
    return f'{folder / "eeMemory.bin"}:1:{clock:x}'


def rand_anchors(name, beats, traces):
    """The recording's rand() state word per script frame over the chain
    (tools/record_beat_rands.py), when every beat has its table: a card's
    draws of a frame need not fall in the original's order across owners, so
    the creatures' choices keep the recording's only with the word put back
    each frame (EM_START_AT_RANDS, comparison only). None without tables."""
    tables = [ROOT / 'build/beat_rands' / f'{b}.txt' for b in beats]
    if not all(t.exists() for t in tables):
        return None
    base = traces[0]['first_counter'] + LEAD.get(beats[0], 0) * -1
    rows = {}
    for table, t in zip(tables, traces):
        off = t['first_counter'] - base
        for line in table.read_text().splitlines():
            f, word = line.split()
            rows[int(f) + off] = word
    out = OUT / 'pads' / f'{name}.rands'
    out.write_text(''.join(f'{f} {w}\n' for f, w in sorted(rows.items())))
    return out


# The guided run's takes record the rand() state word every row (take.rec's 'rand', the
# word *(D_0024295C) + 0x58 that record_beat_rands.py reads on the fork): their per-frame table
# comes from the trace itself: script frame r takes row r's word (rows.tbl samples it at the main
# loop's 001AAF28, before the frame's owners; with this the port's draws and positions line up with
# the rows: g46's skip frame, its walk), comparison only.
TRACE_RANDS = ('g4',)


def trace_rands(name, beats, traces):
    base = traces[0]['first_counter'] - LEAD.get(beats[0], 0)
    out = OUT / 'pads' / f'{name}.rands'
    lines = []
    for t in traces:
        off = t['first_counter'] - base
        lines += [f'{off + r} {row["rand"]}\n' for r, row in enumerate(t['rows'])]
    out.write_text(''.join(lines))
    return out


def load_anchors(name, beats, traces):
    """(area, sub, room, script frame) of each room change in the chain: the
    first row after it with the fade-in running (D_0028A9A0's substate 1). The
    host drive ends a load sooner than the recording's, and a script clock left
    behind gives the world frames the recording does not have
    (EM_START_AT_LOADS, comparison only)."""
    base = traces[0]['first_counter'] - LEAD.get(beats[0], 0)
    out = []
    for t in traces:
        off = t['first_counter'] - base
        rows = t['rows']
        for i in range(1, len(rows)):
            if rows[i]['area4'][:6] != rows[i - 1]['area4'][:6]:
                j = next((k for k in range(i, len(rows)) if int(rows[k]['fade'][:4], 16) == 0x0100), None)
                if j is not None:
                    key = bytes.fromhex(rows[j]['area4'][:6])
                    if not out or out[-1][:3] != tuple(key):
                        out.append((*key, off + j))
    if not out:
        return None
    path = OUT / 'pads' / f'{name}.loads'
    path.write_text(''.join(f'{a:x} {b:x} {c:x} {f}\n' for a, b, c, f in out))
    return path


def row0_fade(beat):
    """The transition level at the recording's row 0 (D_0028A9A0 +4; 0 when
    no fade runs there): a loaded game's fade-in refuses the player's input,
    so the script starts at the same level (EM_START_AT_FADE)."""
    t = json.loads((beat_dir(beat) / 'trace.json').read_text())
    fade = bytes.fromhex(t['rows'][0]['fade'])
    return fade[4] if fade[0] else 0


def end_block(beat):
    ram = (beat_dir(beat) / 'eeMemory.bin').read_bytes()
    return ram[BLOCK:BLOCK + SIZE]


def ranges(offsets):
    out = []
    for o in offsets:
        if out and o == out[-1][1] + 1:
            out[-1][1] = o
        else:
            out.append([o, o])
    return out


def check_end(beat, t, pos, block_hex):
    problems = []
    last = t['rows'][-1]
    d = math.dist(pos, last['pos'])
    if d > END_RADIUS:
        problems.append(f'{beat}: end position {pos} is {d:.2f} from the recording\'s {last["pos"]}')
    got, want = bytes.fromhex(block_hex), end_block(beat)
    diff = [i for i in range(SIZE) if got[i] != want[i] and i not in OWNED]
    if diff:
        problems.append(f'{beat}: end block differs at ' + ', '.join(
            f'D_{BLOCK + a:08X}' + (f'..{BLOCK + b:08X}' if b != a else '') +
            f' (port {got[a:b + 1].hex()} original {want[a:b + 1].hex()})' for a, b in ranges(diff)[:12]))
    return problems


def run(name, card, beats, timeout):
    """One run from the card: the beats' pads in one script; each beat's end
    checked at its mark (the last at the script's end). Returns (results,
    seconds, log): results = [(beat, problems or None when not reached)]."""
    pad, path, marks, traces = prepare(name, beats)
    log_path = OUT / f'{name}.log'
    env = {k: v for k, v in os.environ.items() if not k.startswith('EM_')}
    env.update(HOST)
    # EM_MID_ROUTE_FB: GS fields to capture (EM_FB_CAPTURE_TICKS' "tick:path;..."), with
    # EM_MID_ROUTE_RENDER=1, for a pixel comparison with the beat's original capture.
    if os.environ.get('EM_MID_ROUTE_FB'):
        env['EM_FB_CAPTURE_TICKS'] = os.environ['EM_MID_ROUTE_FB']
        env['EM_AREA_CHANGE_LOG'] = str(OUT / f'{name}.area_change.log')    # captures count its ticks
    env.update(EM_START_AT=card, EM_START_AT_PAD=str(pad), EM_START_AT_PATH=str(path),
               EM_START_AT_RAND=f'{source_rand(beats[0]):08x}',
               EM_START_AT_FADE=str(row0_fade(beats[0])))
    # EM_MID_ROUTE_TRACE=<file>: the run's per-script-frame position, health,
    # infection and rand() word (EM_START_AT_TRACE, em_scene_creature_trace).
    if os.environ.get('EM_MID_ROUTE_TRACE'):
        env['EM_START_AT_TRACE'] = str(Path(os.environ['EM_MID_ROUTE_TRACE']).resolve())
    if marks:
        env['EM_START_AT_MARKS'] = ','.join(map(str, marks))
    if beats[0].startswith(('a13b_', 'a13c_', 'a13d_')) or beats[-1].startswith(('a13b_', 'a13c_', 'a13d_')):
        env['EM_START_AT_FINE'] = '2' if beats[0] in ('a13c_04', 'a13c_05') else '1'
    raw = raw_rows(beats, traces, LEAD.get(beats[0], 0))
    if raw:
        env['EM_START_AT_RAW'] = raw
    # EM_MID_ROUTE_MODE: anchor (the source's bugs, the rand() table, the pad
    # alone), both (the anchors and the steering), steer (the steering alone).
    # Default: BEAT_MODE, each beat's furthest run (docs/AREA08_PORT.md).
    mode = os.environ.get('EM_MID_ROUTE_MODE') or BEAT_MODE.get(beats[0], 'anchor')
    rands = ROOT / 'build/beat_rands' / f'{beats[0]}.txt'
    if beats[0] in RESTORE and mode != 'steer':
        if len(beats) == 1 and rands.exists():
            env['EM_START_AT_RANDS'] = str(rands)
        env['EM_START_AT_RESTORE'] = restore_anchor(beats[0])
        if mode == 'anchor':
            del env['EM_START_AT_PATH']    # with the anchors the recorded pad alone keeps the route
    if beats[0].startswith(N1_BEATS):
        table = rand_anchors(name, beats, traces)
        if table:
            env['EM_START_AT_RANDS'] = str(table)
        loads = load_anchors(name, beats, traces)
        if loads:
            env['EM_START_AT_LOADS'] = str(loads)
        if beats[0] in RESTORE_STEERED:
            env['EM_START_AT_RESTORE'] = restore_anchor(beats[0])
    elif beats[0].startswith(TRACE_RANDS):
        env['EM_START_AT_RANDS'] = str(trace_rands(name, beats, traces))
        if 'clock' in traces[0]['rows'][0]:
            env['EM_START_AT_CLOCK'] = f"0:{traces[0]['rows'][0]['clock']:x}"
    elif beats[0].startswith(LOAD_BEATS):
        loads = load_anchors(name, beats, traces)
        if loads:
            env['EM_START_AT_LOADS'] = str(loads)
    start = moved = time.time()
    ended = False
    clock = 0
    with open(log_path, 'w') as log:
        proc = subprocess.Popen([str(BIN)], cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT)
        try:
            while proc.poll() is None:
                time.sleep(0.5)
                text = log_path.read_text(errors='replace')
                if 'pad end at' in text and 'block at the pad end' in text:
                    ended = True
                    break
                if FAULT.search(text) or time.time() - start > timeout:
                    break
                if STALL:
                    if text.count('pad frame') != clock:
                        clock, moved = text.count('pad frame'), time.time()
                    elif time.time() - moved > STALL:
                        break
        finally:
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(10)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()
    text = log_path.read_text(errors='replace')
    seconds = time.time() - start
    faults = [ln for ln in text.splitlines() if FAULT.search(ln) and 'block ' not in ln]
    reports = re.findall(r'pad (?:mark \d+|end) at \(([-\d.]+),([-\d.]+),([-\d.]+)\)[^\n]*\n'
                         r'[^\n]*block at (?:pad mark \d+|the pad end) ([0-9A-F]+)', text)
    results = []
    for k, (b, t) in enumerate(zip(beats, traces)):
        if k < len(reports):
            x, y, z, blk = reports[k]
            results.append((b, check_end(b, t, [float(x), float(y), float(z)], blk)))
        else:
            clock = re.findall(r'pad frame (\d+) at', text)
            why = ('fault: ' + faults[0][:300]) if faults else \
                f'no end report within {timeout:.0f} s (last pad frame {clock[-1] if clock else "-"})'
            results.append((b, [why]))
            break
    if not ended and len(results) == len(beats) and not results[-1][1]:
        results[-1] = (results[-1][0], ['the script did not end'])
    return results, seconds, log_path


# Runs (a chain, or a beat from its own card) whose card LOAD the original was captured playing with the
# port's effective pad (tools/beat_card_proof.py; FINISH_LINE.md section 84): the port from the card equals that
# capture at every beat's end, and the original's own card run misses the recording's end as the port's does.
# Such a run is checked against the capture (decomp build/fork_refs/beatproof/bp_<run>/), not the recording.
CARD_PROOF = {
    'a06_04': 'the original from this card is held under the cable 0x823B50 and dies at frame 2458 too (game over: '
              'the proof ends there)',
    'a06_05': "the original from this card also misses the recording's second hit (ends at health 72 / infection 90)",
    # FINISH_LINE.md section 84: each the original's own card run misses the recording's end as the port's does
    'a01u_s1': "the original from the card ends 7.1 units off, infection D_0081085E unlike the recording's",
    'a01v': "a01v_01 / 02: the original from the card ends 66 / 555 units from the recording's end (health, "
            'infection, D_00810707)',
    'a02c': "the original from the card stays near (439, 85) in AREA02 (544 / 550 units off the recording's ends)",
    'a03b': 'the original from the card dies at a03b_01 too (game over: a03b_02 .. 06 are not reached)',
    'a03c': 'the original from the card ends a03c_01 / 02 118 / 212 units off and dies (a03c_03 is not reached)',
    'a03d': "health / infection D_0081085A / 5E and D_00810707 end unlike the recording's in the original too",
    'a04b': "health D_0081085E (the card's 0) in every beat; a04b_03 ends 7 units off; the same in the original",
    # FINISH_LINE.md section 86: equal since the drive switch times the status pages' module loads
    'a04c': "a04c_00 .. 02: health D_0081085A ends unlike the recording's in the original too; a04c_01 ends 118 "
            "units off and a04c_02 stays in AREA04 (569 units off; the recording reaches AREA07), as the port's",
    'a04d': 'the original from the card stays at the AREA04 gate (a04d_01 / 02 end 121 / 548 units off)',
    'a04e': "the original from the card ends a04e_00 120 units off and a04e_01 in another area, as the port's",
    'a06': "a06_01 .. 05: health / infection and D_00810927 / 2E end unlike the recording's in the original too",
    'a06b': "a06_01 .. a06b_01: the original from the card ends 148 / 197 units off at a06b, as the port's",
    'a07': 'the original from the card dies at a07_00 too (game over)',
    'a07b': 'the original from the card dies at a07b_00 too (game over: a07b_01 .. 07 are not reached)',
    'a08': 'the original from the card dies at a08_01 too (game over: a08_02 .. 06 are not reached)',
    'a13': "a13_00 .. 05: the original from the card stays near (628, 1242), 73 to 140 units off, as the port's",
    'a13b': "a13b_04 / 05: the original from the card ends 4 units off, then dies (game over) in a13b_05",
    'a13b_lift': 'the original from the card ends a13b_04 4 units off, then dies (game over) in a13b_05',
    'a13b_s0': 'the original from the card ends 9.7 units off, as the port\'s',
    'a13c': "a13c_03 .. 06: health and the end position differ from the recording's in the original too",
    'a19b': "health D_0081085E (the card's 0) at both ends in the original too",
    'a19c': "a19c_01 .. 07: health / infection and D_00810ACD end unlike the recording's in the original too",
    'a19d': 'the original from the card ends a19d_01 70 units off and dies (a19d_02 .. 20 are not reached)',
    'boss': "the original from the card ends a04b_03 14 units off and the fight's later steps far off, as the port's",
    'bossg': 'a04b_g2 / g3 end unlike the recording in the original too; it dies there (a04b_g4 / g5 not reached)',
    'g46': "the original from the card dies too (game over)",
    'g47': "the original from the card dies too (game over)",
    'g48': "the original from the card ends 5 units off, as the port's",
    'g61': "health / infection and D_00810A6C end unlike the recording's in the original too",
    'g62': "the original from the card dies too (game over)",
    'g65': "the original from the card ends 60 units off, as the port's",
    'g66': "the original from the card dies too (game over)",
    'g67': "health / infection end unlike the recording's in the original too",
    'g72': "the original from the card stays in AREA13 (709 units off), as the port's",
    'g73': "the original from the card stays in AREA04 (510 units off; the recording reaches AREA20), as the port's",
    'g74': "the original from the card dies too (game over)",
    'g75': "the original from the card stays in AREA20 (76 units off; the recording reaches AREA21), as the port's",
    'g76': "the original from the card ends 50 units off in another room (D_00810702), as the port's",
    'g77': "the original from the card dies too (game over)",
    'g78': "the original from the card ends 82 units off (D_0081080E, D_00810B0C), as the port's",
    'g79': "the original from the card dies too (game over)",
    # FINISH_LINE.md section 85: equal with the original's own drive timing (decomp
    # build/fork_refs/beatproof_drive/bp_k01, served by tools/beat_card_proof.py's drive_table); on the model alone
    # the AREA14 arrival scene's voice read takes 6 seek fields, not the original's 7, and k01_04 comes a frame early
    'k01': "k01_01 .. 04: health D_0081085A and D_00810706 end unlike the recording's in the original too; k01_04 "
           "ends 248 units off at the game over",
}

# Beats whose run from their own card cannot reach the recording's end, with the evidence
# (docs/FINISH_LINE.md section 83). They still FAIL; the note says why, so that a lane does not
# chase them as a regression. The same beats are row-exact from New Game
# (tools/test_level_smoke_area01r.py --run --until a06_05: every row and the end block equal).
CARD_LIMITS = {
    'a06_04': 'the card restarts the cable 0x823B50 at another phase (its +0x1F8 / +0x1F4 are 2 / 0x43 at script '
              'frame 0; the source state has 1 / 0xE2; RAM, not save data): from script frame 102 the player is '
              'held at (-353.7, -608.7) under it and its sparks take health 80 -> 0; the game over '
              'returns to the title. Same result 2026-11-20 (aaa50ba1), 2026-12-06 (6f123884) and on main. '
              'Proven 2026-12-08 (CARD_PROOF): the original LOADing this card with the same pad dies there on the '
              'same frame, every row equal (bp_a06_04)',
    'a06_05': "the recording's second hit (row 570: health 72 -> 60, infection 90 -> 100, the turn byte "
              'D_00810707) does not come in the card run, whose room objects start at their load state, not '
              "a06_04's end; it ends at 72 / 90. Same result 2026-11-20 (aaa50ba1), 2026-12-06 (6f123884) and "
              'on main. Proven 2026-12-08 (CARD_PROOF): the original LOADing this card with the same pad ends the '
              'same way, every row equal (bp_a06_05)',
}

# A chain: one run from its card through these beats in recorded order
# (the creatures, the RNG from control and the camera evolve as in the
# recording from the group's arrival; the side beats run alone).
CHAINS = {
    'a22': ('area22', ('a22_00', 'a22_01', 'a22_02')),
    'a01u': ('a01u', ('a01u_00', 'a01u_01', 'a01u_02')),
    'a01u_s0': ('a01u_s0', ('a01u_s0',)),
    'a01u_s1': ('a01u', ('a01u_s1',)),
    'a06': ('area06', ('a06_00', 'a06_01', 'a06_02', 'a06_03', 'a06_04', 'a06_05')),
    # a06b_00's source is a06_03's end: the chain from the arrival, as the
    # loaded game's own card restarts the cable 0x823B50 at another phase
    'a06b': ('area06', ('a06_00', 'a06_01', 'a06_02', 'a06_03', 'a06b_00', 'a06b_01')),
    'a01v': ('a01v', ('a01v_00', 'a01v_01', 'a01v_02')),
    'a22b': ('a22b', ('a22b_00', 'a22b_01')),
    'a04b': ('a04b_00', ('a04b_00', 'a04b_01', 'a04b_02', 'a04b_03', 'a04b_04')),
    'boss': ('a04b_03', ('a04b_03', 'a04b_s5', 'a04b_s6', 'a04b_s7')),
    'bossg': ('boss', ('a04b_g2', 'a04b_g3', 'a04b_g4', 'a04b_g5')),
    'bosst': ('a04b_02', ('a04b_g0', 'a04b_g1')),
    'a19': ('area19', ('a19_00', 'a19_01', 'a19_02')),
    'a19b': ('a19b_01', ('a19b_01', 'a19b_02')),
    'a19c': ('a19c_00', ('a19c_00', 'a19c_01', 'a19c_02', 'a19c_03', 'a19c_04', 'a19c_05', 'a19c_06', 'a19c_07')),
    'a19d': ('a19d_00', tuple(f'a19d_{k:02}' for k in range(21))),
    'a13': ('area13', ('a13_00', 'a13_01', 'a13_02', 'a13_03', 'a13_04', 'a13_05')),
    # a13b_05's own card has the lift closed (a loaded game): the chain calls it.
    'a13b': ('a13b_01', ('a13b_01', 'a13b_02', 'a13b_03', 'a13b_04', 'a13b_05')),
    'a13b_lift': ('a13b_04', ('a13b_04', 'a13b_05')),
    'a13b_arrival': ('a19_02', ('a19_02', 'a13b_00')),
    'a13d_hatch': ('a13d_07', ('a13d_07', 'a19b_00')),
    'a13c': ('a13c_00', ('a13c_00', 'a13c_01', 'a13c_02', 'a13c_03', 'a13c_04', 'a13c_05', 'a13c_06')),
    'a13d': ('a13d_00', ('a13d_00', 'a13d_01', 'a13d_02', 'a13d_03', 'a13d_04', 'a13d_05', 'a13d_06',
                         'a13d_07')),
    'a15a': ('area15', ('a15a_00',)),
    'a15': ('a15_00', ('a15_00',)),
    # one run: the event's scripts run on across the forced return
    'a15b': ('a15b_00', ('a15b_00', 'a15b_01', 'a15b_02', 'a15b_03', 'a15b_04')),
    'a15c': ('a15b_03', ('a15b_03', 'a15b_04')),
    'a03': ('a03_00', ('a03_00',)),
    'a03b': ('a03b_00', ('a03b_00', 'a03b_01', 'a03b_02', 'a03b_03', 'a03b_04', 'a03b_05', 'a03b_06',)),
    'a08': ('a08_00', ('a08_00', 'a08_01', 'a08_02', 'a08_03', 'a08_04', 'a08_05', 'a08_06',)),
    'a03c': ('a03c_00', ('a03c_00', 'a03c_01', 'a03c_02', 'a03c_03',)),
    'a04c': ('a04c_00', ('a04c_00', 'a04c_01', 'a04c_02',)),
    'a07': ('a07_00', ('a07_00',)),
    'a03d': ('a03d_00', ('a03d_00', 'a03d_01',)),
    'a04d': ('a04d_00', ('a04d_00', 'a04d_01', 'a04d_02',)),
    'a07b': ('a07b_00', ('a07b_00', 'a07b_01', 'a07b_02', 'a07b_03', 'a07b_04', 'a07b_05', 'a07b_06', 'a07b_07',)),
    'a04e': ('a04e_00', ('a04e_00', 'a04e_01',)),
    'a02c': ('a02c_00', ('a02c_00', 'a02c_01',)),
    'k01': ('k01_01', ('k01_01', 'k01_02', 'k01_03', 'k01_04', 'k01_05',)),
}


def main(argv):
    if argv == ['--list']:
        for b, (card, route, folder) in BEATS.items():
            print(f'{b:8} EM_START_AT={card:8} {route}/{folder}')
        for n, (card, beats) in CHAINS.items():
            print(f'chain {n:8} EM_START_AT={card:8} {" ".join(beats)}')
        return 0
    timeout = float(os.environ.get('EM_MID_ROUTE_TIMEOUT', '900'))
    single = '--single' in argv
    argv = [a for a in argv if a != '--single']
    if argv in ([], ['all']):
        names = list(CHAINS) if not single else list(BEATS)
    else:
        names = argv
    if not BIN.exists():
        print(f'{BIN} is missing (make all)', file=sys.stderr)
        return 2
    runs = []
    for n in names:
        if not single and n in CHAINS:
            runs.append((n, *CHAINS[n]))
        elif n in BEATS:
            runs.append((n, BEATS[n][0], (n,)))
        else:
            print(f'mid_route_beats: unknown chain or beat {n!r}', file=sys.stderr)
            return 2
    import beat_card_proof as bcp
    passed = total = 0
    for name, card, beats in runs:
        if name in CARD_PROOF and os.environ.get('EM_MID_ROUTE_RECORDING') != '1' and \
                not (bcp.capture_dir(name) / 'capture.json').exists():
            print(f'{name}: no capture {bcp.capture_dir(name)} (disc-derived, never committed): checked against '
                  'the recording')
        elif name in CARD_PROOF and os.environ.get('EM_MID_ROUTE_RECORDING') != '1' and \
                (card, tuple(beats)) == ((CHAINS[name][0], tuple(CHAINS[name][1])) if name in CHAINS
                                         else (BEATS[name][0], (name,))):
            start = time.time()
            results = bcp.against_capture(name, timeout, OUT / 'card_proof' / name)
            print(f'{name} (EM_START_AT={card}, {time.time() - start:.0f} s, against the original\'s card run '
                  f'bp_{name}: {CARD_PROOF[name]}):')
            for b, problems in results:
                total += 1
                passed += not problems
                print(f'  {b}: {"PASS" if not problems else "FAIL"}')
                for p in problems[:3]:
                    print(f'    {p[:300]}')
            for b in beats[len(results):]:
                total += 1
                print(f'  {b}: not reached')
            sys.stdout.flush()
            continue
        results, seconds, log_path = run(name, card, beats, timeout)
        print(f'{name} (EM_START_AT={card}, {seconds:.0f} s, {log_path.relative_to(ROOT)}):')
        for b, problems in results:
            total += 1
            passed += not problems
            print(f'  {b}: {"PASS" if not problems else "FAIL"}')
            if problems and beats == (b,) and card == BEATS[b][0] and b in CARD_LIMITS:
                print(f'    known (its card): {CARD_LIMITS[b]}')
            verbose = os.environ.get('EM_VERBOSE') == '1' or os.environ.get('V') == '1'
            for p in (problems if verbose else problems[:3]):
                print(f'    {p if verbose else p[:300]}')
            if problems and not verbose:
                # The full detail beside the run log; EM_VERBOSE=1 prints it all.
                result = log_path.with_suffix(f'.{b}.problems.txt')
                result.write_text('\n'.join(problems) + '\n')
                if len(problems) > 3 or any(len(p) > 300 for p in problems):
                    print(f'    (all {len(problems)} in {result.relative_to(ROOT)})')
        for b in beats[len(results):]:
            total += 1
            print(f'  {b}: not reached')
        sys.stdout.flush()
    print(f'mid_route_beats: {passed} of {total} beats pass')
    return 0 if passed == total else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
