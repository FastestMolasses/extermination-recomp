#!/usr/bin/env python3
"""Lane CREATURES: ORIGINAL captures of creature states no recording reached (docs/FINISH_LINE.md C09,
C10, L03; captures K7 / K8), Claude driving the original with a closed-loop pad.

The session is tools/flyer_capture.py's (tools/fina2_capture.py's card_for and boot_load: the title's
LOAD GAME of the save the port's EM_START_AT=<card> loads, the card screen's slot-0 Yes policy, control;
the run lock build/.pcsx2.lock, hidden). From control the job's policy reads the original's memory after
every tick and picks the pad row; the rows it played are the EMA1 script pad.ema (the port's
EM_START_AT_PAD format), so tools/find_compare.py replays the same rows in the port (the job's `dir`
'creatures'). Pad timing as find_capture.py (row f set before step f - LATENCY + 1 - delay; delay 3).
The policies only press buttons: no memory is written (played, not constructed).

Policies:
- 'flee' (C09: the heavy beast's jump aside 00144C20 / behaviour 7, which 001429D0 takes when the
  beast is within 15 units, the player in its 45-degree front cone, the player's heading within 45
  degrees of the beast's and the player's gait byte D_0081050C (= the player record +0x25C, the speed
  step 0017BC40 raises to 3 on a held stick; not a difficulty byte) == 3): stand still until the
  nearest live beast is within `near` units, then hold the stick fully away from it (camera-relative,
  as flyer_capture's snap) so the player runs from it at full gait while it follows.
- 'shoot': flyer_capture's 'kill' aim (snap the body to the target, R1, steer the gun's yaw / pitch,
  CIRCLE two ticks in eight when on target or locked) at the nearest live record of the job's list
  (+4 1, within `range` units); with `square` the fitted LOWER unit's sub-weapon is selected first
  (R1 + SQUARE held 30 ticks each time R1 is drawn: the shotgun, CA6 1 -> sub 3, on the guided cards).

- 'approach' (lane CREATURES2): walk to the nearest record, or to its local point (`side`, `front`) on its
  heading +0xC4, and stand; `mash` presses CROSS / CIRCLE every 3 ticks while the player is held (+5 0xD).
- 'route' (lane CREATURES2): a list of steps (go / face / press / idle / control / gountil / spawn; the
  Route class's docstring; lane LASTSTATES: 'wall').
- 'aside' (lane LASTSTATES, K17): stand until a heavy beast stalks, then walk / run on its line (the Aside class's
  docstring; scouting only: the jump aside was not reached). Parameters are searched with tools/laststates_scout.py.
- Lane LASTSTATES' jobs (dir 'laststates': build/fork_refs/laststates/<job>/) may name a constructed card x_<variant>_<base>
  (tools/finc_arsenal.py cards; fina2_capture.card_for and find_compare.py load it from the port's build/finc/cards).

Tables as find_capture.py ('fa' and 'cr', with the records' span when the job names one). Output decomp
build/fork_refs/creatures/<job>/ (lane CREATURES2's jobs, dir 'creatures2': build/fork_refs/creatures2/<job>/;
kept forever; disc-derived: never committed); CREATURES_SCOUT=<dir>
writes a scouting run there instead (scratch), CREATURES_PLAY=<n> shortens it, CREATURES_RANDLOG=1 logs every
rand() call (a probe on 00122BB8 from control: randlog.bin, the fork's 64-byte call records), CREATURES_PROBES=<hex pc>,...
logs the calls of those PCs the same way (probe_<pc>.bin).

Usage (port root, native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv):
  ../extermination-decomp/.venv/bin/python tools/creatures_capture.py <job> [<job> ...]
  ../extermination-decomp/.venv/bin/python tools/creatures_capture.py --list
  ../extermination-decomp/.venv/bin/python tools/find_compare.py <job>
"""
import json, math, os, shutil, struct, sys, tempfile, time
from pathlib import Path
PORT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PORT / 'tools'))
import fina2_capture as fa2  # noqa: E402
import find_capture as fc  # noqa: E402
import flyer_capture as fl  # noqa: E402
rgr, rop = fa2.rgr, fa2.rop
DECOMP = fa2.DECOMP
OUT = DECOMP / 'build/fork_refs/creatures'
OUT2 = DECOMP / 'build/fork_refs/creatures2'   # lane CREATURES2's jobs (dir 'creatures2')
OUTS = {'creatures': OUT, 'creatures2': OUT2, 'bosses': DECOMP / 'build/fork_refs/bosses',   # lane BOSSES: dir 'bosses'
        'laststates': DECOMP / 'build/fork_refs/laststates',                                   # lane LASTSTATES
        'fincaps': DECOMP / 'build/fork_refs/fincaps',                                         # lane FIN-CAPS
        'beatproof': DECOMP / 'build/fork_refs/beatproof'}   # lane FIN-CAPS round 18 (tools/beat_card_proof.py)
POOL, REC = fc.POOL, fc.REC
P = 0x8102B0
R1, CIRCLE, SQUARE = 0x0800, 0x2000, 0x8000
GAIT = 0x0081050C   # the player record +0x25C
M1F0 = P + 0x1F0     # the player's action byte (0x41: a scene holds him; 8 / 0x10 / 0x11: a ledge climb)

# AREA17's way from the arrival to the disc (decomp tools/guided_run/segments.py: g46_ring, A17_DISC_TO_RAMP; the
# arc's first point (240, 410) replaced: the arc narrows to a strip at (246.4, 421.7) whose edges stop a walk
# (246.1, 420.9 and 245.1, 421.9 in the scouting plays); g46 stuck there too, released the stick (he slid back to
# (244.14, 417.45)) and crossed it on the line to (259.6, 439.7) once a missile had broken the breakable fixture
# 00156620 at (248.2, 258, 429.6) in the way (pool [25]; the arc's fixtures [17], [19], [20], [22], [23], [25] were
# all broken by g46's end); here the handgun breaks [25], [23] and [22] (the 'shoot' step), then the walk)
A17_RING = [(160.0, 330.0), (175.0, 360.0), (195.0, 385.0), (205.0, 392.0)]
A17_ARC = [(259.6, 439.7), (300.0, 440.0), (360.0, 434.0), (380.0, 430.0)]
A17_RAMP = [(372.0, 400.0), (366.5, 376.5)]
A17_RAMP_DISC = [(361.0, 357.0), (370.0, 335.0), (390.0, 300.0)]

JOBS = {
    # C09: AREA14 entry 1 (card g43, FIN-D's d_g43_idle), the heavy beasts [16] / [17]: face away and walk
    # slowly (`creep` of a full stick) from `near` units, run at full stick from `burst`. Scouting only
    # (FINISH_LINE section 25): it reached behaviour 2 within 14 units and gait 3, never both at once
    'c_g43_flee': dict(dir='creatures', card='g43', pad='policy', policy='flee', play=2400,
                       records=(16, 17), kinds='141d20', near=60.0, far=1000.0, burst=16.0, creep=0.55,
                       delay=3, shift=1),
    # C10 / L03: AREA03 (card g55, FIN-D's d_g55_mash3), the leapers 0013D2D0 [6] .. [10]: the shotgun
    # (R1 + SQUARE, the fitted LOWER unit; 20 shells on the card) at the nearest: the stagger / death
    # states 001408D0 (+4 2 +5 1) and 00140A90 (+5 2), which 00141A30 picks by the hit's flags
    'c_g55_shoot': dict(dir='creatures', card='g55', pad='policy', policy='shoot', square=True, play=2400,
                        records=(6, 7, 8, 9, 10), kinds='13d2d0', range=150.0, delay=3, wait=20, shift=1),
    # C10: AREA01 sub 1 (card g50, FIN-D's d_g50_idle), the Gunners 00147390 [12] .. [15]: the shotgun
    # at the nearest: the stagger 0014A9A0 (+4 2 +5 1) of 0014BE20
    'c_g50_shoot': dict(dir='creatures', card='g50', pad='policy', policy='shoot', square=True, play=2400,
                        records=(12, 13, 14, 15), kinds='147390', range=150.0, delay=3, wait=20, shift=1),
    # C10: the flyer's death 0013B790 / 0013B9A0 (capture K14): lane FLYER's card and aim (AREA19 sub 0,
    # the flyers [25] .. [27], 40 HP, the handgun 5 a hit), the aim held on one flyer until it dies
    'c_a19c02_focus': dict(dir='creatures', card='a19c_02', pad='policy', policy='focus', play=9000,
                           records=(25, 26, 27), kinds='1383c0', span=(0x1F0, 0x80), delay=3, wait=100,
                           shift=0),
    # lane CREATURES2, C10 / L03: AREA19 sub 1 (card a19d_01, the hall), the large creatures 0012E3A0 [12] /
    # [13] (+0xD 1: bit 1 clear, so 00133640 may start the grab 00130AB0, state 7, within 24 units in its
    # 45-degree front cone): stand at its local point (side 1.5, front 9), inside the grab's reach quad
    # 0x244F90. Scouting only (FINISH_LINE section 27): every wind-up missed (bug bites, the sight probes)
    'c2_a19d01_front': dict(dir='creatures2', card='a19d_01', pad='policy', policy='approach', play=6000,
                            records=(12, 13), kinds='12e3a0', span=(0x1F0, 0x80), stop=2.0, front=9.0,
                            side=1.5, wait=20, delay=3, shift=1),
    # AREA08 (card a08_00, health 100), the large creatures [13] / [14] (+0xD 0: no spit, the grab open),
    # standing in the reach quad: two grabs (kind 0: 0021FB40, the throw +5 0xF 002202C0), the death
    'c2_a0800_grab': dict(dir='creatures2', card='a08_00', pad='policy', policy='approach', play=4000,
                           records=(13, 14), kinds='12e3a0', span=(0x1F0, 0x80), stop=2.0, front=9.0,
                           side=1.5, wait=20, delay=3, shift=0),
    # the same, mashing CROSS / CIRCLE while held (the shake count 001754E0 frees: 00130AB0's step 3 sees
    # D_008106BD 1, the throw 0021FED0 +5 0xE)
    'c2_a0800_mash': dict(dir='creatures2', card='a08_00', pad='policy', policy='approach', play=4000,
                          records=(13, 14), kinds='12e3a0', span=(0x1F0, 0x80), stop=2.0, front=9.0,
                          side=1.5, mash=True, wait=20, delay=3, shift=0),
    # C10: the first boss (AREA04, card 'boss': the save beside the hall; the shotgun branch's start). The
    # walk of a04b_g2_reader's path up the conveyor to the reader [50], Use (Cross facing +x), its script,
    # the creature 0012E3A0 (+0xD 3) spawns at the lift; then down the conveyor below y 47, where it
    # stands in state 9 (00131510), and back up onto the balcony
    'c2_boss_conveyor': dict(dir='creatures2', card='boss', pad='policy', policy='route', play=6000,
                             kind=0x0012E3A0, records=(163,), span=(0x1F0, 0x80), wait=0, delay=3, shift=0, kinds='12e3a0',
                             route=[('go', 440.0, 150.1, 2.0), ('go', 431.1, 162.9, 2.0), ('go', 421.5, 175.7, 2.0),
                                    ('go', 412.7, 188.7, 2.0), ('go', 402.5, 201.1, 2.0), ('go', 393.9, 214.6, 2.0),
                                    ('go', 391.7, 229.5, 2.0), ('go', 395.3, 245.1, 2.0), ('go', 399.2, 259.6, 2.0),
                                    ('go', 430.2, 260.8, 2.0), ('go', 478.0, 259.5, 2.0), ('go', 509.7, 261.5, 2.0),
                                    ('go', 539.1, 272.6, 2.0), ('go', 548.9, 285.2, 1.5), ('go', 555.5, 283.1, 0.8),
                                    ('face', 91.7), ('idle', 4), ('press', 0x4000, 3), ('spawn', 2400),
                                    ('control',), ('idle', 120), ('go', 539.1, 272.6, 2.0),
                                    ('go', 509.7, 261.5, 2.0), ('go', 478.0, 259.5, 2.0), ('go', 446.2, 260.2, 2.0),
                                    ('idle', 600), ('go', 478.0, 259.5, 2.0), ('go', 509.7, 261.5, 2.0),
                                    ('idle', 600)]),
    # C11: the Section A boss 0014D260 (AREA00 sub 2, card k01_02, [91], 1200 HP, waiting in its state 4
    # until D_00810803 is 2): walk toward it until the arena's script sets the byte, back away beyond 25
    # units (0014D5F0 then rolls state 1 0014D7C0 or 2 0014DC30 when its 180-tick timer +0x50 ends)
    'c2_k0102_sectiona': dict(dir='creatures2', card='k01_02', pad='policy', policy='route', play=3000,
                              kind=0x0014D260, records=(91,), span=(0x1F0, 0x80), wait=0, delay=3, shift=0,
                              kinds='14d260',
                              route=[('go', -13.0, -1606.0, 1.0), ('face', -90.0), ('press', 0x4000, 4),
                                     ('idle', 90), ('gountil', -54.0, -1600.0, 0x00810803, 2), ('control',),
                                     ('idle', 4000)]),
    # lane BOSSES, C11: Roger on the roof 00133E30 / 00134090 (AREA17, card g47, [58], 1000 HP). Far mode (the
    # player more than 94 from the disc centre (340, 270)): when he stands opposite the player across the centre
    # (within 45 degrees) and his timer +0x50 runs out, 00134500 picks the next state from the 16-byte table
    # 0x245190 (state 2, the beam 001348E0, 4 of 16; state 3, 00134DC0, 4 of 16; state 4, 00134FF0, 8 of 16).
    # Stand still from the card (the arrival scene plays out, ~2900 ticks): the rolls run on their own
    'b_g47_idle': dict(dir='bosses', card='g47', pad='policy', policy='route', play=9000, kind=0x00133E30,
                       records=(58,), span=(0x1F0, 0x80), wait=0, delay=3, shift=0, kinds='133e30', drive=True,
                       route=[('idle', 9000)]),
    # Near mode (the player within 94 of the centre): with +0x50 out, state 5 (001352E0, the lunge) when the
    # player is within 50 of him (ctl+0x34) and rand() bit 19 is clear, else state 6. g46's way to the disc: the
    # intro skipped (START once action 0x41 runs), the ring, two ledge climbs, the north arc, the ramp, the disc
    'b_g47_disc': dict(dir='bosses', card='g47', pad='policy', policy='route', play=2600, kind=0x00133E30,
                       watch=(0x00156620,), drive=True,
                       records=(58,), span=(0x1F0, 0x80), wait=0, delay=3, shift=0, kinds='133e30',
                       route=[('skip', 60), ('control',)]
                       + [('walk', x, z, 2.0) for x, z in A17_RING]
                       + [('walk', 205.8, 393.1, 0.6, 1), ('face', 140.0), ('climb', 140.0),   # g46's rows 954 / 1118
                          ('walk', 219.8, 396.8, 0.6, 1), ('face', 48.0), ('climb', 48.0)]
                       + [('walk', 240.0, 412.0, 1.0, 1), ('idle', 10), ('shoot', 25, 600), ('idle', 20),
                          ('unstick', 259.6, 439.7, 2.0), ('shoot', 23, 600), ('shoot', 22, 600), ('idle', 20)]
                       + [('walk', x, z, 2.0) for x, z in A17_ARC[1:] + A17_RAMP + A17_RAMP_DISC]
                       + [('chase', 58, 30.0)]),
    # lane BOSSES, K21: the Section A boss 0014D260 (card k01_02, [91]): c2_k0102_sectiona's route after a walk to
    # the `detour` point, whose footsteps (00179B90 draws rand()) move the draw of 0014D5F0's first pick (bit 7:
    # state 1 or 2) to another value (standing first does not: the boss wakes on the same frame either way);
    # the player stands beyond 25 units, so state 3 is not picked
    'b_k0102_state2': dict(dir='bosses', card='k01_02', pad='policy', policy='route', play=2400,
                           kind=0x0014D260, records=(91,), span=(0x1F0, 0x80), wait=0, delay=3, shift=0,
                           kinds='14d260', detour=(15.0, -1640.0),
                           route=[('go', -13.0, -1606.0, 1.0), ('face', -90.0), ('press', 0x4000, 4),
                                  ('idle', 90), ('gountil', -54.0, -1600.0, 0x00810803, 2), ('control',),
                                  ('idle', 4000)]),
    # lane BOSSES, C11: Origin's second form 00151590 / 00151770 (AREA21, card g78: the player on the deck after
    # phase 1). Its state 1 (00151E50, the turn) starts when 00153180 clamps it at its z bounds (80 / 200; x 85 ..
    # 105) while it walks; at the turn's end it takes state 2 (00152040) when the player is below y 75 (+0x58 0) and
    # 100 or more from it, else state 0. The guided run fought it from the Gatling seat (y >= 75): never state 2.
    # Stand on the deck's south-west corner (about 116 from the north bound)
    'b_g78_deck': dict(dir='bosses', card='g78', pad='policy', policy='route', play=6000, kind=0x00151590,
                       records=(), span=(0x1F0, 0x80), wait=0, delay=3, shift=0, kinds='151590',
                       watch=(0x00151590,), route=[('walk', 43.0, 105.0, 2.0), ('idle', 6000)]),
    # lane LASTSTATES, K17 / C09: the heavy beast's jump aside 00144C20 (behaviour 7), card g43 (AREA14 entry 1,
    # [16] / [17]): the 'aside' policy (its docstring); parameters found by tools/laststates_scout.py
    'ls_g43_aside': dict(dir='laststates', card='g43', pad='policy', policy='aside', play=2400,
                         records=(16, 17), kinds='141d20', span=(0x1F0, 0x80), near=60.0, creep=0.5, burst=8.0,
                         delay=3, shift=1),
    # lane LASTSTATES, K19 / C10: the Gunner's swipe 0014A0D0 (+5 8). 00147B50 takes it (not the grab, +5 7) for a
    # player within 20 in its 89-degree front cone when the infection D_008104D8 is 100 or when one of the three grab
    # probes 0014C130 (lines from the Gunner to 21 ahead at heights 3 / 10 / 20, table 0x245C30) hits the level: the
    # player with his back to a wall. Card g50 (AREA01 sub 1, the Gunners [12] .. [15]): walk to a wall and stand
    # (scouting: east, bearing 90, to the wall at (54.5, 0, -542.5); [15] swipes at about +612)
    'ls_g50_swipe': dict(dir='laststates', card='g50', pad='policy', policy='route', play=1500, kind=0x00147390,
                         records=(12, 13, 14, 15), span=(0x1F0, 0x80), wait=0, delay=3, shift=0, kinds='147390',
                         route=[('control',), ('wall', 90.0, 400), ('idle', 3000)]),
    # lane LASTSTATES, K18 / C10: the leaper's deaths (0013D2D0, AREA03 [6] .. [10], 100 HP: the handgun's 5 a hit
    # never kills one before the player dies). Lane MISSILE's constructed card on g55 (tools/finc_arsenal.py cards
    # --bases g55 --variants missile: the missile launcher fitted, 6 missiles; the card's start.json lists every
    # changed byte): the 'shoot' aim at the nearest leaper, R1 then R1 + SQUARE (sub 5, the missile), CIRCLE fires.
    # 00141A30 on a lethal hit: +4 2 +5 2 (00140A90) when the leaper's block +0x80 bit 1 is set and the hit has
    # neither 0x8000 nor 0x2000, else +4 2 +5 1 (001408D0)
    'ls_g55_missile': dict(dir='laststates', card='x_missile_g55', pad='policy', policy='shoot', square=True,
                           play=900, records=(6, 7, 8, 9, 10), kinds='13d2d0', span=(0x1F0, 0xA0), range=150.0,
                           delay=3, wait=20, shift=0),
    # lane LASTSTATES, C10: the Gunner's other stagger 0014A730 (+4 2 +5 0: 0014BE20 with its +0x81 bit 1 set; 25
    # damage within its 25-tick window): c_g50_shoot's shotgun (R1 + SQUARE, 25 a hit) at the nearest Gunner
    'ls_g50_stagger': dict(dir='laststates', card='g50', pad='policy', policy='shoot', square=True, play=600,
                           records=(12, 13, 14, 15), kinds='147390', span=(0x1F0, 0x90), range=150.0, delay=3,
                           wait=20, shift=0),
    # lane FIN-CAPS, K19 / C10: 0014A9A0's non-lethal branch. 0014BE20 sends a hit that leaves HP to +4 2 with
    # +5 = 1 (0014A9A0) when the mailbox has 0x2000 and the Gunner's +0x87 is clear, whatever +0x81 says; the
    # grenade launcher's round 0018AF50 strikes a class-1 record through 001B41F0 with (0x2000, 0x50): 80 damage
    # of the Gunner's 250. Constructed card x_gl1_g50 (tools/finc_arsenal.py cards --bases g50 --variants gl1:
    # LOWER 2, sub 1; the card's start.json lists every changed byte); the 'shoot' aim, R1 + SQUARE, CIRCLE fires
    'fc_k19_g50_gl1': dict(dir='fincaps', card='x_gl1_g50', pad='policy', policy='shoot', square=True, play=900,
                           records=(12, 13, 14, 15), kinds='147390', span=(0x1F0, 0x90), range=150.0, delay=3,
                           wait=20, shift=0),
    # lane FIN-CAPS, K1 / C01: a death to an enemy (no memory written): ls_g50_swipe's walk to the wall at the
    # Gunners' room (card g50, AREA01 sub 1) and a long stand, the Gunners' swipes and grabs to health 0, the game
    # over and the title (h_g78_deck is the other: Origin's second form kills the player on AREA21's deck)
    'fc_k1_g50_death': dict(dir='fincaps', card='g50', pad='policy', policy='route', play=4000, kind=0x00147390,
                            records=(12, 13, 14, 15), span=(0x1F0, 0x80), wait=0, delay=3, shift=0, kinds='147390',
                            route=[('control',), ('wall', 90.0, 400), ('idle', 4000)]),
    # lane FIN-CAPS, K3 / C04: stand among AREA08's bugs (card a08_00, infection 30 at the load): their bites raise
    # the infection +0x22C to 100 (the latch +0x234, health capped at 60), then drain the health to the death
    'fc_k3_a08_bites': dict(dir='fincaps', card='a08_00', pad='policy', policy='route', play=4000,
                            records=(13, 14), kinds='12a5d0', wait=0, delay=3, shift=0,
                            route=[('control',), ('idle', 4000)]),
    # lane FIN-CAPS, K4 / C05 / C06: the other units on constructed cards at g50's Gunners (tools/finc_arsenal.py
    # cards --bases g50 --variants ...; each card's start.json lists its bytes): the 'shoot' aim, R1 + SQUARE
    # (the fitted unit's sub-weapon), CIRCLE fires, as fc_k19_g50_gl1
    'fc_k4_g50_gl2': dict(dir='fincaps', card='x_gl2_g50', pad='policy', policy='shoot', square=True, play=900,
                           records=(12, 13, 14, 15), kinds='147390', span=(0x1F0, 0x90), range=150.0, delay=3,
                           wait=20, shift=0),
    'fc_k4_g50_flame': dict(dir='fincaps', card='x_flame_g50', pad='policy', policy='shoot', square=True, play=900,
                           records=(12, 13, 14, 15), kinds='147390', span=(0x1F0, 0x90), range=150.0, delay=3,
                           wait=20, shift=0),
    'fc_k4_g50_icpt': dict(dir='fincaps', card='x_icpt_g50', pad='policy', policy='shoot', square=True, play=900,
                           records=(12, 13, 14, 15), kinds='147390', span=(0x1F0, 0x90), range=150.0, delay=3,
                           wait=20, shift=0),
    'fc_k4_g50_delta': dict(dir='fincaps', card='x_delta_g50', pad='policy', policy='shoot', square=True, play=900,
                           records=(12, 13, 14, 15), kinds='147390', span=(0x1F0, 0x90), range=150.0, delay=3,
                           wait=20, shift=0),
    'fc_k4_g50_light': dict(dir='fincaps', card='x_light_g50', pad='policy', policy='shoot', square=True, play=900,
                           records=(12, 13, 14, 15), kinds='147390', span=(0x1F0, 0x90), range=150.0, delay=3,
                           wait=20, shift=0),
    # lane FIN-CAPS, K5 / C07 (fc_k5b_*: 60 idle ticks first; the fc_k5_* captures pressed R1 / SQUARE inside the loaded
    # game's placement hold, so only the handgun fired): the units on AREA11's return visit (card g49, AREA11 entry 3, its own bindings):
    # constructed cards x_<variant>_g49; R1, R1 + SQUARE 30 ticks (the unit's sub-weapon), eight shots
    # (R1 + CIRCLE 2 ticks, R1 14), then a quarter turn and eight more
    'fc_k5b_g49_gl1': dict(dir='fincaps', card='x_gl1_g49', pad='policy', policy='route', play=900, records=(),
                          kinds='0', wait=0, delay=3, shift=0,
                          route=[('control',), ('idle', 60), ('press', 0x0800, 20), ('press', 0x0800 | 0x8000, 30), ('press', 0x0800, 10)]
                          + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('press', 0, 10), ('face', 90.0), ('press', 0x0800, 20)] + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('idle', 900)]),
    'fc_k5b_g49_flame': dict(dir='fincaps', card='x_flame_g49', pad='policy', policy='route', play=900, records=(),
                          kinds='0', wait=0, delay=3, shift=0,
                          route=[('control',), ('idle', 60), ('press', 0x0800, 20), ('press', 0x0800 | 0x8000, 30), ('press', 0x0800, 10)]
                          + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('press', 0, 10), ('face', 90.0), ('press', 0x0800, 20)] + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('idle', 900)]),
    'fc_k5b_g49_icpt': dict(dir='fincaps', card='x_icpt_g49', pad='policy', policy='route', play=900, records=(),
                          kinds='0', wait=0, delay=3, shift=0,
                          route=[('control',), ('idle', 60), ('press', 0x0800, 20), ('press', 0x0800 | 0x8000, 30), ('press', 0x0800, 10)]
                          + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('press', 0, 10), ('face', 90.0), ('press', 0x0800, 20)] + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('idle', 900)]),
    'fc_k5b_g49_missile': dict(dir='fincaps', card='x_missile_g49', pad='policy', policy='route', play=900, records=(),
                          kinds='0', wait=0, delay=3, shift=0,
                          route=[('control',), ('idle', 60), ('press', 0x0800, 20), ('press', 0x0800 | 0x8000, 30), ('press', 0x0800, 10)]
                          + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('press', 0, 10), ('face', 90.0), ('press', 0x0800, 20)] + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('idle', 900)]),
    'fc_k5b_g49_shot': dict(dir='fincaps', card='x_shot_g49', pad='policy', policy='route', play=900, records=(),
                          kinds='0', wait=0, delay=3, shift=0,
                          route=[('control',), ('idle', 60), ('press', 0x0800, 20), ('press', 0x0800 | 0x8000, 30), ('press', 0x0800, 10)]
                          + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('press', 0, 10), ('face', 90.0), ('press', 0x0800, 20)] + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('idle', 900)]),
    'fc_k5_g49_gl1': dict(dir='fincaps', card='x_gl1_g49', pad='policy', policy='route', play=900, records=(),
                          kinds='0', wait=0, delay=3, shift=0,
                          route=[('control',), ('press', 0x0800, 20), ('press', 0x0800 | 0x8000, 30), ('press', 0x0800, 10)]
                          + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('press', 0, 10), ('face', 90.0), ('press', 0x0800, 20)] + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('idle', 900)]),
    'fc_k5_g49_flame': dict(dir='fincaps', card='x_flame_g49', pad='policy', policy='route', play=900, records=(),
                          kinds='0', wait=0, delay=3, shift=0,
                          route=[('control',), ('press', 0x0800, 20), ('press', 0x0800 | 0x8000, 30), ('press', 0x0800, 10)]
                          + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('press', 0, 10), ('face', 90.0), ('press', 0x0800, 20)] + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('idle', 900)]),
    'fc_k5_g49_icpt': dict(dir='fincaps', card='x_icpt_g49', pad='policy', policy='route', play=900, records=(),
                          kinds='0', wait=0, delay=3, shift=0,
                          route=[('control',), ('press', 0x0800, 20), ('press', 0x0800 | 0x8000, 30), ('press', 0x0800, 10)]
                          + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('press', 0, 10), ('face', 90.0), ('press', 0x0800, 20)] + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('idle', 900)]),
    'fc_k5_g49_missile': dict(dir='fincaps', card='x_missile_g49', pad='policy', policy='route', play=900, records=(),
                          kinds='0', wait=0, delay=3, shift=0,
                          route=[('control',), ('press', 0x0800, 20), ('press', 0x0800 | 0x8000, 30), ('press', 0x0800, 10)]
                          + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('press', 0, 10), ('face', 90.0), ('press', 0x0800, 20)] + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('idle', 900)]),
    'fc_k5_g49_shot': dict(dir='fincaps', card='x_shot_g49', pad='policy', policy='route', play=900, records=(),
                          kinds='0', wait=0, delay=3, shift=0,
                          route=[('control',), ('press', 0x0800, 20), ('press', 0x0800 | 0x8000, 30), ('press', 0x0800, 10)]
                          + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('press', 0, 10), ('face', 90.0), ('press', 0x0800, 20)] + [('press', 0x0800 | 0x2000, 2), ('press', 0x0800, 14)] * 8 + [('idle', 900)]),
    # lane FIN-CAPS round 14, K5: the return visit's one hostile is the security gun 0x825940 (pool [4] on g49, in
    # lifecycle 4 since event flag 0x30 is 0xFF; its cable 0x827490 [5]; AREA11 has no creature behaviour). The player is
    # placed where g49 stood on the roof at the gun's z (469.9, 269.6, 290.0, its rows 500..550: one write, what g49's
    # climbs reached), walks west until the parapet stops him (x 456.6, the stall rule), aims ('gunat': R1, the kill
    # aim's steer, R1 let go after each shot) and fires the fitted unit's sub-weapon (SQUARE). The aim point (387, 224,
    # 295.5) is below and north of the gun's centre (387, 231.8, 290.3): a launcher's round leaves above the sight's line
    # and the housing stands out north of the pillar's face (z 290.27). A hit is the gun's +0x36 (the projectile's 0x50,
    # the missile's and the shell's damage) and its alert block (+0x208 480); `track` logs the grenade rounds. The
    # counters CA8 shells, CAA grenades, CAC / CAE fuel, CB0 missiles are logged on change
    **{f'fc_k5c_g49_{v}': dict(dir='fincaps', card=f'x_{v}_g49', pad='policy', policy='route', play=900,
                               records=(4, 5), kinds='825940,827490', span=(0x1F0, 0x40), wait=0, delay=3, shift=0,
                               stall=40, watchb=(0x810CA8, 0x810CAA, 0x810CAC, 0x810CAE, 0x810CB0),
                               place=(70, 469.9, 270.0, 290.0), track=((0x18AF50,), 4, 1),
                               route=[('control',), ('idle', 80), ('walk', 451.0, 290.4, 0.8),
                                      ('gunat', 387.0, 224.0, 295.5, SQUARE, 700, 30), ('idle', 900)])
       for v in ('gl1', 'icpt', 'missile', 'shot')},
    # the flamethrower: its bursts (001E3630) write no damage; the hazard passes do (001A9000: class-4 targets whose +3
    # is 6, 0xA, 0xC, 0x18, 0x1C, 0x1E, 0x1F, 0x2A or 0x50; 001A97B0: class-7 targets). The gun is class 4 with +3 0x1A,
    # so no burst can hit it. Placed on the yard's floor north of the pillar (where the first visit's aim_10 stood), the
    # gun 47 units up: the bursts at the gun, no hit
    'fc_k5c_g49_flame': dict(dir='fincaps', card='x_flame_g49', pad='policy', policy='route', play=900,
                             records=(4, 5), kinds='825940,827490', span=(0x1F0, 0x40), wait=0, delay=3, shift=0,
                             watchb=(0x810CAC, 0x810CAE),
                             place=(70, 387.0, 184.8, 305.0),
                             route=[('control',), ('idle', 80),
                                    ('gunat', 387.0, 231.8, 293.0, SQUARE, 700, 30),
                                    ('idle', 900)]),
    # the gun after a first-visit cut (constructed card x_cut_g49: g49 with taken bit 0x50, as aim_11's cut leaves it):
    # the cable's lifecycle 0 reads the bit and puts the gun in lifecycle 2 (its swing toward -pi/2; +0x21C 0); a stand
    'fc_k5c_x_cut_g49': dict(dir='fincaps', card='x_cut_g49', pad='policy', policy='route', play=600,
                             records=(4, 40), kinds='825940,1c5680', span=(0x1F0, 0x40), wait=0, delay=3, shift=0,
                             route=[('control',), ('idle', 600)]),
    # the cable cut on the return visit: rounds at the strand end on the pillar's face (the first visit's aim_10: six
    # rounds at z 290.27, the cable kept +0x36 0), so the cut is the knife at its foot (386.8, 184.8, 294.95) as aim_11.
    # Placed on the yard's floor north of the pillar; Circle facing -z. With flag 0x30 0xFF the gun goes to lifecycle 2
    # with +0x21C 90: its swing every tick and the lamp's 90-tick colour ramp
    'fc_k5c_g49_cut': dict(dir='fincaps', card='g49', pad='policy', policy='route', play=900,
                           records=(4, 5, 40), kinds='825940,827490,1c5680', span=(0x1F0, 0x40), wait=0, delay=3,
                           shift=0, stall=40, place=(70, 387.0, 184.8, 305.0),
                           route=[('control',), ('idle', 80), ('walk', 386.8, 297.5, 0.6), ('face', 180.0),
                                  ('press', CIRCLE, 2), ('idle', 900)]),
    # lane FIN-CAPS, K16 / L15: the AREA17 creature 00133E30 [58]'s haze (move 0's phase 1: the cry 0x84B and
    # 001E04E0's ring, ~70 frames) comes only when move 0's step 0 rolls clip 6 or one time in 16 clip 0 (rand());
    # the move recurs about every 430 frames, so b_g47_idle's 9000 ticks and pagewalk's 3000 missed it. A long
    # idle from card g47 (the player 213 from (340, 270): the far mode), with the disc-drive switch as b_g47_idle
    # (captured: the creature's attacks kill the standing player at about +5460, the haze never came; K16 stays)
    'fc_k16_g47_idle': dict(dir='fincaps', card='g47', pad='policy', policy='route', play=36000, kind=0x00133E30,
                            records=(58,), span=(0x1F0, 0x80), wait=0, delay=3, shift=0, kinds='133e30', drive=True,
                            route=[('idle', 36000)]),
    # lane FIN-CAPS round 2, K13 / K3 constructed: card a07_00 (latched, 32 health), the health rewritten to 100 every
    # 30 ticks (the room's creatures knock him back, FIN-CAPS round 1); walk to AREA07's door [15] and press Use: the
    # room move into AREA07 sub 0 entry 1 (the room-list release 001F6E80), a few seconds there
    'fc_k13_a07_door15': dict(dir='fincaps', card='a07_00', pad='policy', policy='route', play=1800, records=(),
                              kinds='0', wait=0, delay=3, shift=0, heal=(60, 30, 100.0),
                              place=(70, 332.6, 239.7, 589.1),
                              route=[('control',), ('idle', 72)] + [('press', 0x4000, 6), ('idle', 6)] * 8
                                    + [('idle', 1800)]),
    # lane FIN-CAPS round 4, K13: fc_k13_a07_door15 again with the door record [15] (001BC350, the hinged door, id 6:
    # room move e2 / e1 by its side latch +0x2E) and the area bytes compared: Use there opens it (sub-state 3), its
    # commit 001BC150 posts the room move (D_008106B8 2, B7 the entry: no area-byte change, only D_00810702), then
    # Use again from the far side for the way back (entry 2)
    'fc_k13b_a07_door15': dict(dir='fincaps', card='a07_00', pad='policy', policy='route', play=1500, records=(15,),
                               kinds='1bc350', span=(0, 0x40), wait=0, delay=3, shift=0, heal=(60, 30, 100.0),
                               place=(70, 332.6, 239.7, 589.1),
                               route=[('control',), ('idle', 72)] + [('press', 0x4000, 6), ('idle', 6)] * 8
                                     + [('idle', 500)] + [('press', 0x4000, 6), ('idle', 6)] * 8 + [('idle', 1500)]),
    # lane FIN-CAPS round 4, K13 (played: no memory written): AREA07 sub 0 (card a07_00), door id 6 (the world graph's
    # [15], pool [36] at (420.5, 220, 655.5): round 2's placement was not at it) into the room behind (entry 1 or 2 by
    # the side latch), a few seconds there, back through the same door (pool index after the room move: the scan)
    'fc_k13c_a07_door6': dict(dir='fincaps', card='a07_00', pad='policy', policy='route', play=1500,
                              records=(35, 36), kinds='1bc350', span=(0, 0x40), wait=0, delay=3, shift=0,
                              route=[('control',), ('walk', 380.0, 670.0, 1.5), ('walk', 400.0, 657.0, 1.5),
                                     ('door', 36, 7.0, 240), ('idle', 400), ('door', 36, 7.0, 240),
                                     ('idle', 1500)]),
    # lane FIN-CAPS round 4, K13: AREA18 (card g44, entry 0 at (294.5, 175.9, 199.5)), the slider [18] (001BB860, id 0,
    # room move e2 / e1; pool [28] at (456.3, 100, 189) in the west hold). Constructed: the player is placed 7 units in
    # front of it (scouting: g42_slide's walk down the ramp reached the hold, but a box at (421.7, 195) and the hold's
    # gunner stopped the walk east), then the door, a few seconds behind it (001F6EB0's key 0x1200: entry 1 releases the
    # room's lights), back through it (entry 2)
    'fc_k13d_g44_door18': dict(dir='fincaps', card='g44', pad='policy', policy='route', play=1800,
                               records=(28,), kinds='1bb860', span=(0, 0x40), wait=0, delay=3, shift=0,
                               place=(40, 456.3, 100.0, 196.0),
                               route=[('control',), ('idle', 50),
                                      ('door', 28, 7.0, 240), ('idle', 400), ('door', 28, 7.0, 240), ('idle', 1800)]),
    # (fc_k13d_g44_door18, kept: the same placed at frame 40, inside the arrival's slide (+5 0x1C): the original moves the
    # placed player on by the slide's step, the port's write lands after it, so the two part there; fc_k13e places him
    # at frame 200, standing)
    'fc_k13e_g44_door18': dict(dir='fincaps', card='g44', pad='policy', policy='route', play=1800,
                               records=(28,), kinds='1bb860', span=(0, 0x40), wait=0, delay=3, shift=0,
                               place=(200, 456.3, 100.0, 196.0),
                               route=[('control',), ('idle', 210),
                                      ('door', 28, 7.0, 240), ('idle', 400), ('door', 28, 7.0, 240), ('idle', 1800)]),
    # lane FIN-CAPS round 4, K13 played (no write): fc_k13e's door reached on foot, round the hold's box at (421.7, 195)
    'fc_k13f_g44_door18': dict(dir='fincaps', card='g44', pad='policy', policy='route', play=1800,
                               records=(28,), kinds='1bb860', span=(0, 0x40), wait=0, delay=3, shift=0,
                               route=[('control',), ('walk', 392.0, 203.0, 3.0), ('walk', 410.0, 206.0, 2.0),
                                      ('walk', 440.0, 206.0, 2.0), ('walk', 456.3, 200.0, 2.0),
                                      ('door', 28, 7.0, 240), ('idle', 400), ('door', 28, 7.0, 240), ('idle', 1800)]),
    # lane FIN-CAPS round 4, L15 (the K16 haze's pixels): fc_k16_g47_heal's run (the same card, idle pad and writes) to
    # +6600 under the software renderer (GUIDED_REPLAY_RENDERER=13), the GS memory at loop tops F + 1..3 of the haze frames
    # (001E04E0 from +6463, 69 frames: decomp build/gspics/orig/fc_l15_g47_haze/r<F>/, kept)
    'fc_l15_g47_haze': dict(dir='fincaps', card='g47', pad='policy', policy='route', play=6600, kind=0x00133E30,
                            records=(58,), span=(0x1F0, 0x80), wait=0, delay=3, shift=0, kinds='133e30', drive=True,
                            heal=(60, 30, 100.0), route=[('idle', 30000)], gs=(6440, 6470, 6490, 6510, 6528)),
    # lane FIN-CAPS round 8, L15: fc_l15_g47_haze's run with the player turned toward the disc centre (340, 270) at +6410
    # ([58]'s move 0 phase 1 starts at +6405 there, the haze 001E04E0 at +6463), so the camera behind him looks at the
    # creature and its ring; the GS memory and the GIF stream (s1.gs.zst) at loop tops F + 1..3 of three haze frames
    'fc_l15b_g47_haze_face': dict(dir='fincaps', card='g47', pad='policy', policy='route', play=6600, kind=0x00133E30,
                                  records=(58,), span=(0x1F0, 0x80), wait=0, delay=3, shift=0, kinds='133e30', drive=True,
                                  heal=(60, 30, 100.0), route=[('idle', 6410), ('face', 102.2), ('idle', 30000)],
                                  gs=(6480, 6500, 6520), gsdump=True),
    # lane FIN-CAPS round 8, K3 (constructed: booster B's count written to 1 at frame 40, each write in capture.json):
    # card a07_00 (latched: D_00810707 1, D_008104E4 1 from the load, so the load's music start 001FAE70 took cue 0x18);
    # 60 s of latched play, the status hub opened and closed at +600, then at +3700 HEALING's booster B (kind 4: health
    # 100, infection 0) through the hub's ITEM -> HEALING, the confirm (LEFT, Cross), the page closed; 900 ticks after
    'fc_k3c_a07_boosterb': dict(dir='fincaps', card='a07_00', pad='policy', policy='route', play=4800,
                                pokes=[(40, 'boosterb', 1)], records=(), kinds='0', wait=0, delay=3, shift=0,
                                watchb=(0x00810707, 0x008104E4, 0x00810C86, 0x00810131, 0x00810132, 0x00810141, P + 0x1F0),
                                route=[('control',), ('idle', 600), ('pad', 0x0008, 128, 128, 2), ('idle', 90),
                                       ('pad', 0x1000, 128, 128, 2), ('idle', 60), ('pad', 0x1000, 128, 128, 2),
                                       ('idle', 2950), ('pad', 0x0008, 128, 128, 2), ('idle', 70)]
                                + [('pad', 0, 0x00, 0x7F, 10), ('pad', 0x4000, 0x00, 0x7F, 2), ('idle', 50)] * 2
                                + [('idle', 20), ('pad', 0x4000, 128, 128, 2), ('idle', 120), ('pad', 0x0080, 128, 128, 2),
                                   ('idle', 20), ('pad', 0x4000, 128, 128, 2), ('idle', 300)]
                                + [('pad', 0x1000, 128, 128, 2), ('idle', 40)] * 3 + [('idle', 4800)]),
    # lane FIN-CAPS round 9, K3 (constructed as fc_k3c: booster B's count written to 1 at frame 40): 60 s of latched play
    # (the infected minute: the drain, cue 0x18), then the guided run's HEALING recipe (decomp tools/guided_run/threats.py
    # heal / segments.use_healing) with its waits on the hub bytes: START until D_00810131 / 132 are 1 1, the stick left
    # + CROSS twice (ITEM, then its hover 5 HEALING), DOWN to booster B's entry (kind 4), CROSS, the confirm (D_00810135
    # 4), LEFT, CROSS; then TRIANGLE out and 900 ticks of play after the cure
    'fc_k3d_a07_boosterb': dict(dir='fincaps', card='a07_00', pad='policy', policy='route', play=5200,
                                pokes=[(40, 'boosterb', 1)], records=(), kinds='0', wait=0, delay=3, shift=0,
                                watchb=(0x00810707, 0x008104E4, 0x00810C86, 0x00810131, 0x00810132, 0x00810135,
                                        0x00810141, P + 0x1F0),
                                route=[('control',), ('idle', 3600), ('pad', 0x0008, 128, 128, 2),
                                       ('waitb', 0x00810131, 1, 120), ('waitb', 0x00810132, 1, 120), ('idle', 20)]
                                + [('pad', 0, 0x00, 0x7F, 10), ('pad', 0x4000, 0x00, 0x7F, 2), ('idle', 50)] * 2
                                + [('idle', 20), ('healpick', 4), ('pad', 0x4000, 128, 128, 2),
                                   ('waitb', 0x00810135, 4, 200), ('idle', 30), ('pad', 0x0080, 128, 128, 2), ('idle', 20),
                                   ('pad', 0x4000, 128, 128, 2), ('idle', 360)]
                                + [('padunless', 0x00810131, 0, 0x1000, 2), ('idle', 40)] * 3 + [('idle', 4800)]),
    # fc_k3d's route with the status screen opened at +2400 (fc_k3d's latched drain killed the player at +3388, health
    # 28 at the card, before its +3600 opening)
    'fc_k3e_a07_boosterb': dict(dir='fincaps', card='a07_00', pad='policy', policy='route', play=4000,
                                pokes=[(40, 'boosterb', 1)], records=(), kinds='0', wait=0, delay=3, shift=0,
                                watchb=(0x00810707, 0x008104E4, 0x00810C86, 0x00810131, 0x00810132, 0x00810135,
                                        0x00810141, P + 0x1F0),
                                route=[('control',), ('idle', 2400), ('pad', 0x0008, 128, 128, 2),
                                       ('waitb', 0x00810131, 1, 120), ('waitb', 0x00810132, 1, 120), ('idle', 20)]
                                + [('pad', 0, 0x00, 0x7F, 10), ('pad', 0x4000, 0x00, 0x7F, 2), ('idle', 50)] * 2
                                + [('idle', 20), ('healpick', 4), ('pad', 0x4000, 128, 128, 2),
                                   ('waitb', 0x00810135, 4, 200), ('idle', 30), ('pad', 0x0080, 128, 128, 2), ('idle', 20),
                                   ('pad', 0x4000, 128, 128, 2), ('idle', 360)]
                                + [('padunless', 0x00810131, 0, 0x1000, 2), ('idle', 40)] * 3 + [('idle', 4800)]),
    # lane FIN-CAPS round 9, K24's status variant (constructed): card a19d_00, the player written 16 units above the fire
    # [39]'s floor where fc_k24s2's contacts were (865.5, 370, 918.5) at frame 845 (its contacts at +856 / +953), so he
    # falls into the burning fire (the contact 0x823CA0 with +0x1F0 a fall, not 1 / 0: 0021BB00 answers 1)
    'fc_k24t_a19d00_fall': dict(dir='fincaps', card='a19d_00', pad='policy', policy='route', play=1500,
                                records=(), watch=(0x00823D10,), kinds='0', wait=0, delay=3, shift=0,
                                place=(845, 865.5, 386.0, 918.5), watchb=(P + 0xF, P + 0x1F0, P + 4, P + 5),
                                route=[('control',), ('idle', 3000)]),
    # fc_k24t's write landed inside the fire's volume (the contact a tick later, +0x1F0 still 0): from 50 units up
    'fc_k24u_a19d00_fall': dict(dir='fincaps', card='a19d_00', pad='policy', policy='route', play=1500,
                                records=(), watch=(0x00823D10,), kinds='0', wait=0, delay=3, shift=0,
                                place=(845, 865.5, 420.0, 918.5), watchb=(P + 0xF, P + 0x1F0, P + 4, P + 5),
                                route=[('control',), ('idle', 3000)]),
    # lane FIN-CAPS round 11, K24's status variant (constructed, two writes): the fall itself is +0x1F0 0x0B (0021BB00
    # answers 0), but a landing from 50 units or more that is not a gait-3 landing facing the stick is 0017C580's hard
    # landing (+4 1 +5 8 +6 3, +0x1F0 0x0F: 0021BB00 answers 1). So the player is written 62 units up beside the fire (x
    # 885.5, outside its contact volume) at frame 845, lands hard at about +905, and at +920 x alone is written over the
    # fire (865.5): the contact 0x823CA0 meets him in the hard landing (no burn) until it ends, then burns him
    'fc_k24v_a19d00_fall2': dict(dir='fincaps', card='a19d_00', pad='policy', policy='route', play=1500,
                                 records=(), watch=(0x00823D10,), kinds='0', wait=0, delay=3, shift=0,
                                 place=(845, 885.5, 432.0, 918.5),
                                 pokes=[(920, 'posx', 865.5), (920, 'pos2x', 865.5)],
                                 watchb=(P + 0xF, P + 0x1F0, P + 4, P + 5, P + 6),
                                 route=[('control',), ('idle', 3000)]),
    # lane FIN-CAPS round 11, K17 constructed (section 53's design): AREA14 (card g43), the heavy beasts [16] / [17]; stand
    # until one stalks (001429D0, +5 2 step 2) within 60, then Route's 'lead': the player written 29 units ahead of it on
    # its heading each tick (outside 001429D0's 27-unit charge test while his gait is below 3) with a full stick along its
    # heading, and from gait 3 on 12 units ahead: the jump aside 00144C20 (+5 7) when its two probes are clear. Every write
    # is in capture.json (find_compare's `dynpokes`)
    'fc_k17_g43_lead': dict(dir='fincaps', card='g43', pad='policy', policy='route', play=2400, records=(16, 17),
                            kinds='141d20', span=(0x1F0, 0x80), wait=0, delay=3, shift=0, dynpokes=True,
                            watchb=(GAIT, P + 0x1F0),
                            route=[('control',), ('lead', 60.0, 29.0, 12.0, 1500), ('idle', 2400)]),
    # lane FIN-CAPS round 8, K24's status variant: AREA19 sub 1 (card a19d_00, k24_fire's start), the fire [39] (0x823D10;
    # k24_fire's walking contacts at x 865 / 860, z 916): running jumps west into it from x 880 / 876 / 872 / 884, so the
    # contact 0x823CA0 meets the player in a jump or a fall (+0x1F0 0x0F outside (1, 8, 2 / 4 / 5): 0021BB00 answers 1);
    # the player's +0xF and +0x1F0 logged on change
    'fc_k24s2_a19d00_leap': dict(dir='fincaps', card='a19d_00', pad='policy', policy='route', play=2400,
                                records=(), watch=(0x00823D10,), kinds='0', wait=0, delay=3, shift=0,
                                watchb=(P + 0xF, P + 0x1F0),
                                route=[('control',)] + sum([[('walk', 905.0, 916.0, 1.5), ('face', -90.0),
                                                             ('leap', -90.0, xj, 40), ('idle', 120)]
                                                            for xj in (880.0, 876.0, 872.0, 884.0)], []) + [('idle', 2400)]),
    # lane FIN-CAPS round 4, K13 played: AREA19 sub 1 (card a19d_00, entry 1 at (956.8, 370, 883.4)): door id 8 (the world
    # graph's [52], pool [62] at (969.7, 380, 859.3): room move e0 / e1) and back, then door id 3 ([49], pool [59] at (973,
    # 370, 940): e2 / e3, the seal [48]'s lock bit 3) and back
    'fc_k13g_a19d00_doors': dict(dir='fincaps', card='a19d_00', pad='policy', policy='route', play=3000,
                                 records=(59, 62), kinds='1bc350', span=(0, 0x40), wait=0, delay=3, shift=0,
                                 route=[('control',), ('door', 62, 7.0, 240), ('idle', 300), ('door', 62, 7.0, 240),
                                        ('idle', 200), ('door', 59, 7.0, 240), ('idle', 300), ('door', 59, 7.0, 240),
                                        ('idle', 3000)]),
    # lane FIN-CAPS round 4, K13 (placed): fc_k13g's door id 8 (pool [62] at (969.7, 380, 859.3)) stands on a floor 10
    # units above the card's walk; the player placed 7 units in front of it at frame 40 (standing), then Use both ways
    'fc_k13h_a19d00_door8': dict(dir='fincaps', card='a19d_00', pad='policy', policy='route', play=1500,
                                 records=(62,), kinds='1bc350', span=(0, 0x40), wait=0, delay=3, shift=0,
                                 place=(40, 969.7, 380.0, 866.3),
                                 route=[('control',), ('idle', 50), ('door', 62, 7.0, 240), ('idle', 300),
                                        ('door', 62, 7.0, 240), ('idle', 1500)]),
    # lane FIN-CAPS round 4, K13 played: AREA07 sub 0 (card a07_00), door id 5 (the world graph's [14], pool [35] at (359,
    # 220, 649.5): room move e4 / e3; a07b_beat_switch's way to it) and back
    'fc_k13i_a07_door5': dict(dir='fincaps', card='a07_00', pad='policy', policy='route', play=1500,
                              records=(35,), kinds='1bc350', span=(0, 0x40), wait=0, delay=3, shift=0,
                              route=[('control',), ('walk', 380.0, 670.0, 1.5), ('walk', 370.0, 650.0, 1.5),
                                     ('door', 35, 7.0, 240), ('idle', 400), ('door', 35, 7.0, 240), ('idle', 1500)]),
    # lane FIN-CAPS round 5, K13 played (no write), one per area: a door of the world graph (decomp route_census.py graph)
    # found by position ('doorat'), Use, a few seconds behind it, and back
    'fc_k13j_a03b05_door26': dict(dir='fincaps', card='a03b_05', pad='policy', policy='route', play=1500, records=(),
                                  kinds='0', wait=0, delay=3, shift=0,   # AREA03 sub 1, hinged id 2 (room move e3)
                                  route=[('control',), ('doorat', 561.9, 662.5, 7.0, 240), ('idle', 400),
                                         ('doorat', 561.9, 662.5, 7.0, 240), ('idle', 1500)]),
    'fc_k13k_a15_door13': dict(dir='fincaps', card='a15_00', pad='policy', policy='route', play=1500, records=(),
                               kinds='0', wait=0, delay=3, shift=0,      # AREA15 sub 0, slider id 1 (room move e2)
                               route=[('control',), ('doorat', 923.7, 918.9, 7.0, 240), ('idle', 400),
                                      ('doorat', 923.7, 918.9, 7.0, 240), ('idle', 1500)]),
    'fc_k13l_a1901_door32': dict(dir='fincaps', card='a19_01', pad='policy', policy='route', play=1500, records=(),
                                 kinds='0', wait=0, delay=3, shift=0,    # AREA19 sub 0, hinged id 5 (room move e7)
                                 route=[('control',), ('doorat', 739.5, 1081.8, 7.0, 240), ('idle', 400),
                                        ('doorat', 739.5, 1081.8, 7.0, 240), ('idle', 1500)]),
    'fc_k13m_a08_door1': dict(dir='fincaps', card='a08_00', pad='policy', policy='route', play=1500, records=(),
                              kinds='0', wait=0, delay=3, shift=0,       # AREA08 sub 0, hinged id 5 (room move e1 / e2)
                              route=[('control',), ('walk', 380.0, 670.0, 1.5), ('walk', 400.0, 657.0, 1.5),
                                     ('doorat', 420.5, 655.5, 7.0, 240), ('idle', 400),
                                     ('doorat', 420.5, 655.5, 7.0, 240), ('idle', 1500)]),
    'fc_k13n_a08_door0': dict(dir='fincaps', card='a08_00', pad='policy', policy='route', play=1500, records=(),
                              kinds='0', wait=0, delay=3, shift=0,       # AREA08 sub 0, hinged id 4 (room move e4)
                              route=[('control',), ('walk', 380.0, 670.0, 1.5), ('walk', 370.0, 650.0, 1.5),
                                     ('doorat', 359.0, 649.5, 7.0, 240), ('idle', 400),
                                     ('doorat', 359.0, 649.5, 7.0, 240), ('idle', 1500)]),
    'fc_k13o_area02_door6': dict(dir='fincaps', card='area02', pad='policy', policy='route', play=1500, records=(),
                                 kinds='0', wait=0, delay=3, shift=0,    # AREA02 sub 1, hinged id 2 (room move e2 / e3)
                                 route=[('control',), ('doorat', 109.0, -252.2, 7.0, 240), ('idle', 400),
                                        ('doorat', 109.0, -252.2, 7.0, 240), ('idle', 1500)]),
    'fc_k13p_a0105_door17': dict(dir='fincaps', card='a01_05', pad='policy', policy='route', play=1500, records=(),
                                 kinds='0', wait=0, delay=3, shift=0,    # AREA01 sub 0, slider id 4 (room move e8 / e9)
                                 route=[('control',), ('doorat', 128.6, -610.0, 7.0, 240), ('idle', 400),
                                        ('doorat', 128.6, -610.0, 7.0, 240), ('idle', 1500)]),
    # lane FIN-CAPS round 7, K13 (00191D40's entry-keyed camera clamp): AREA16 sub 1 from g63 (entry 0): west along
    # the entry corridor, the slider id 4 (room move e1 / e2) southward: entry 2; the middle room's scene (counter
    # 0x31 0 -> 1, decomp tools/guided_run/segments.py g66_middle), the east room into the west room, the slider id 5
    # (room move e4 / e3) eastward: entry 3, and back west: entry 4 (the guided g66_slider2's way)
    'fc_k13q_g63_a16s1': dict(dir='fincaps', card='g63', pad='policy', policy='route', play=4000, records=(),
                              kinds='0', wait=0, delay=3, shift=0,
                              route=[('control',), ('walk', 200.0, 326.0, 1.5), ('walk', 130.0, 325.0, 1.5),
                                     ('walk', 121.0, 295.0, 1.5), ('walk', 121.0, 281.0, 1.0),
                                     ('doorat', 120.0, 268.5, 7.0, 240), ('idle', 300),
                                     ('walk', 132.0, 240.0, 1.5), ('walk', 137.0, 228.0, 1.0),
                                     ('gountil', 137.0, 200.0, 0x00810809, 1), ('control',),
                                     ('walk', 162.0, 195.0, 1.0), ('walk', 158.0, 180.0, 1.0),
                                     ('walk', 156.0, 174.0, 1.0), ('walk', 146.0, 171.0, 1.0),
                                     ('walk', 135.0, 168.0, 1.0), ('walk', 128.0, 145.0, 1.0),
                                     ('walk', 128.0, 133.0, 1.0), ('walk', 130.0, 130.0, 0.6, 1),
                                     ('doorat', 136.5, 130.0, 6.5, 240), ('idle', 300),
                                     ('doorat', 136.5, 130.0, 6.5, 240), ('idle', 4000)]),
    # lane FIN-CAPS round 7, K13: AREA01 sub 0's slider id 4 (128.6, 0, -610) faces x (spawn e8 (143, -609.7) east,
    # e9 (115.5, -609.7) west); fc_k13p's card a01_05 (77, -563) is north of the wall along z -575, so this one starts
    # from a01r_01 (32.2, -645.5), south of it
    'fc_k13r_a01r01_door4': dict(dir='fincaps', card='a01r_01', pad='policy', policy='route', play=2500, records=(),
                                 kinds='0', wait=0, delay=3, shift=0,
                                 route=[('control',), ('walk', 80.0, -625.0, 1.5), ('walk', 112.0, -610.0, 1.0),
                                        ('doorat', 128.6, -610.0, 7.0, 240), ('idle', 400),
                                        ('doorat', 128.6, -610.0, 7.0, 240), ('idle', 2500)]),
    # lane FIN-CAPS round 7, K13: AREA13 sub 0 hinged id 4 (1069, 160, 884.8; room move e5 / e10) from a13d_07, which
    # loads at entry 5 (1064, 160, 872) beside it (fc_k13s_a13d07_door4, kept, was the 'doorat' version: no door reached)
    'fc_k13s2_a13d07_door4': dict(dir='fincaps', card='a13d_07', pad='policy', policy='route', play=1500, records=(),
                                 kinds='0', wait=0, delay=3, shift=0,
                                 # (the 'door' step's front point (1069, 877.8) is not reachable: the walk stops at
                                 # (1066.1, 874.1); so straight north from the spawn, face the door, Cross pulses)
                                 route=[('control',), ('walk', 1064.0, 878.0, 0.6, 1), ('face', 0.0)]
                                 + [('press', 0x4000, 6), ('idle', 6)] * 4 + [('idle', 400), ('face', 180.0)]
                                 + [('press', 0x4000, 6), ('idle', 6)] * 4 + [('idle', 1500)]),
    # lane FIN-CAPS round 7, K13: AREA19 sub 0 hinged id 5 (739.5, 200, 1081.8; room move e8 / e7) from a19_02 (entry 8,
    # later than fc_k13l's a19_01, whose walk a creature knocked back)
    'fc_k13t_a1902_door5': dict(dir='fincaps', card='a19_02', pad='policy', policy='route', play=1500, records=(),
                                kinds='0', wait=0, delay=3, shift=0, poolscan=(60.0, 250),
                                route=[('control',), ('doorat', 739.5, 1081.8, 7.0, 240), ('idle', 400),
                                       ('doorat', 739.5, 1081.8, 7.0, 240), ('idle', 1500)]),
    # the same with the room's two creatures (behaviour 0012A5D0, pool [28] at (734.5, 200.4, 1066.8) and [29], a pool scan
    # of a scouting run: they knock the walk back, +4 2) shot first
    'fc_k13t2_a1902_door5': dict(dir='fincaps', card='a19_02', pad='policy', policy='route', play=2500, records=(28, 29),
                                 kinds='0', wait=0, delay=3, shift=0,
                                 route=[('control',), ('shoot', 28, 900), ('shoot', 29, 900),
                                        ('doorat', 739.5, 1081.8, 7.0, 240), ('idle', 400),
                                        ('doorat', 739.5, 1081.8, 7.0, 240), ('idle', 2500)]),
    # lane FIN-CAPS round 7, K13 lock-gated doors from cards whose lock bit is already set (no write):
    # AREA04 sub 1 hinged id 3 (501.5, 14.9, 162; room move e4 / e3; D_00810845 bit 3) from a04e_01 (entry 8)
    'fc_k13u_a04e01_door3': dict(dir='fincaps', card='a04e_01', pad='policy', policy='route', play=1800, records=(),
                                 kinds='0', wait=0, delay=3, shift=0,
                                 route=[('control',), ('walk', 470.0, 150.0, 1.5), ('walk', 490.0, 160.0, 1.5),
                                        ('doorat', 501.5, 162.0, 7.0, 240), ('idle', 400),
                                        ('doorat', 501.5, 162.0, 7.0, 240), ('idle', 1800)]),
    # AREA19 sub 1 hinged id 3 (973, 370, 940; room move e2 / e3; D_00810854 bit 3) from a19d_19 (entry 8, beside it)
    'fc_k13v_a19d19_door3': dict(dir='fincaps', card='a19d_19', pad='policy', policy='route', play=1500, records=(),
                                 kinds='0', wait=0, delay=3, shift=0,
                                 route=[('control',), ('doorat', 973.0, 940.0, 7.0, 240), ('idle', 400),
                                        ('doorat', 973.0, 940.0, 7.0, 240), ('idle', 1500)]),
    # AREA00 sub 0 hinged id 2 (215.3, -60, -1681.2; room move e3 / e4; D_00810841 bit 2) from a00_04 (beside it)
    'fc_k13w_a0004_door2': dict(dir='fincaps', card='a00_04', pad='policy', policy='route', play=1500, records=(),
                                kinds='0', wait=0, delay=3, shift=0,
                                route=[('control',), ('doorat', 215.3, -1681.2, 7.0, 240), ('idle', 400),
                                       ('doorat', 215.3, -1681.2, 7.0, 240), ('idle', 1500)]),
    # lane FIN-CAPS round 11, K13 (played, no write): the cheapest of section 51's 31. AREA00 sub 0 hinged id 1 (-48, -60,
    # -1495.6; room move e1 / e2, no gate) from a00_01 (17 units from it)
    'fc_k13x_a0001_door1': dict(dir='fincaps', card='a00_01', pad='policy', policy='route', play=1500, records=(),
                                kinds='0', wait=0, delay=3, shift=0,
                                route=[('control',), ('doorat', -48.0, -1495.6, 7.0, 240), ('idle', 400),
                                       ('doorat', -48.0, -1495.6, 7.0, 240), ('idle', 1500)]),
    # AREA08 sub 3 hinged id 6 (181, 250, 90.5; room move e2 / e1, no gate) from a08_06 (sub 3 entry 2, 22 units away)
    'fc_k13y_a0806_door6': dict(dir='fincaps', card='a08_06', pad='policy', policy='route', play=1500, records=(),
                                kinds='0', wait=0, delay=3, shift=0,
                                route=[('control',), ('doorat', 181.0, 90.5, 7.0, 240), ('idle', 400),
                                       ('doorat', 181.0, 90.5, 7.0, 240), ('idle', 1500)]),
    # AREA04 sub 0 hinged id 6 (486.3, 14.9, 349.8; room move e11 / e12; D_00810845 bit 6, set by the seal 001581A0 beside
    # it at (493.9, 22.6, 350.5) when hit) from a04_00 (sub 0 entry 0): shoot the seal, then the door both ways
    'fc_k13z_a0400_door6': dict(dir='fincaps', card='a04_00', pad='policy', policy='route', play=1800, records=(),
                                kinds='0', wait=0, delay=3, shift=0, watchb=(0x00810845,),
                                route=[('control',), ('walk', 470.0, 355.0, 2.0), ('shootat', 493.9, 350.5, 0x001581A0, 600),
                                       ('idle', 30), ('doorat', 486.3, 349.8, 7.0, 240), ('idle', 400),
                                       ('doorat', 486.3, 349.8, 7.0, 240), ('idle', 1800)]),
    # AREA03 sub 1 hinged id 3 (612, 25, 772.5; room move e5 / e4; D_00810844 bit 3, the seal at (604.2, 32.7, 772.6)) from
    # a03b_05 (sub 1 entry 2)
    'fc_k13aa_a03b05_door3': dict(dir='fincaps', card='a03b_05', pad='policy', policy='route', play=1800, records=(),
                                  kinds='0', wait=0, delay=3, shift=0, watchb=(0x00810844,),
                                  route=[('control',), ('walk', 590.0, 745.0, 2.0),
                                         ('shootat', 604.2, 772.6, 0x001581A0, 600), ('idle', 30),
                                         ('doorat', 612.0, 772.5, 7.0, 240), ('idle', 400),
                                         ('doorat', 612.0, 772.5, 7.0, 240), ('idle', 1800)]),
    # (fc_k13z / fc_k13aa, kept: the walks stopped at walls, (465.7, 354.7) and (560.4, 710.5); no seal hit)
    # fc_k13aa's door from a03b_02 (sub 1 entry 0 at (584.8, 25, 802.4), on the door's e4 side)
    'fc_k13ab_a03b02_door3': dict(dir='fincaps', card='a03b_02', pad='policy', policy='route', play=1800, records=(),
                                  kinds='0', wait=0, delay=3, shift=0, watchb=(0x00810844,),
                                  route=[('control',), ('walk', 600.0, 792.0, 2.0),
                                         ('shootat', 604.2, 772.6, 0x001581A0, 600), ('idle', 30),
                                         ('doorat', 612.0, 772.5, 7.0, 240), ('idle', 400),
                                         ('doorat', 612.0, 772.5, 7.0, 240), ('idle', 1800)]),
    # fc_k13z's door from a04_00 by the north (the e11 side, spawn (491.3, 364.8))
    'fc_k13ac_a0400_door6': dict(dir='fincaps', card='a04_00', pad='policy', policy='route', play=1800, records=(),
                                 kinds='0', wait=0, delay=3, shift=0, watchb=(0x00810845,),
                                 route=[('control',), ('walk', 442.0, 368.0, 2.0), ('walk', 480.0, 368.0, 2.0),
                                        ('shootat', 493.9, 350.5, 0x001581A0, 600), ('idle', 30),
                                        ('doorat', 486.3, 349.8, 7.0, 240), ('idle', 400),
                                        ('doorat', 486.3, 349.8, 7.0, 240), ('idle', 1800)]),
    # AREA19 sub 0 hinged id 4 (960.5, 265, 788.3; room move e3 / e4, no gate) from g56 (sub 0 entry 0, the same floor y 265)
    'fc_k13ad_g56_door4': dict(dir='fincaps', card='g56', pad='policy', policy='route', play=2400, records=(),
                               kinds='0', wait=0, delay=3, shift=0,
                               route=[('control',), ('unstick', 1022.0, 1000.0, 3.0), ('unstick', 990.0, 860.0, 3.0),
                                      ('unstick', 966.0, 812.0, 2.0),
                                      ('doorat', 960.5, 788.3, 7.0, 240), ('idle', 400),
                                      ('doorat', 960.5, 788.3, 7.0, 240), ('idle', 2400)]),
    # lane FIN-CAPS round 11, K23's cannon (constructed: the way up to it is not known, section 30): AREA21 card g77 (phase
    # 1), the cannon [61] 0x828700 (pool [55] at (100, 63, 69), yaw 0); the player placed at its mount point, 8 along its
    # local +z as the Gatling's (G79_GUN_USE), facing -z; Use pulses until the seat (+0x1F0 0x39), then CIRCLE shots
    # (0x828410's fire test D_00810E70 & (D_70003B74 | D_70003B78)) with the stick swinging the barrel
    'fc_k23c_g77_cannon': dict(dir='fincaps', card='g77', pad='policy', policy='route', play=2400, records=(55,),
                               kinds='828700', span=(0x1F0, 0x40), wait=0, delay=3, shift=0,
                               place=(40, 100.0, 63.0, 77.0), watchb=(P + 0x1F0, P + 0x1F1, P + 0x230),
                               route=[('control',), ('idle', 50), ('face', 180.0)]
                               + [('press', 0x4000, 6), ('idle', 12)] * 6 + [('idle', 60)]
                               + [('press', 0x2000, 3), ('idle', 40)] * 6
                               + [('pad', 0, 0x40, 0x80, 30), ('press', 0x2000, 3), ('idle', 40),
                                  ('pad', 0, 0xC0, 0x80, 60), ('press', 0x2000, 3), ('idle', 40)] * 3
                               + [('pad', 0x0800, 128, 128, 3), ('idle', 40)] * 4 + [('idle', 2400)]),
    # lane FIN-CAPS round 11, K13 placed (constructed): the player written at the door's own spawn point (where a room move
    # places him) at frame 40, and where the door is lock-gated its area's lock byte written with the bit set (the value
    # the card holds | the bit; the door reads the bit at each Use: 001BB860 / 001BC350 sub-state 0), then Use both ways.
    # AREA00 sub 0 slider id 4 (-185.7, -60, -1492.2; room move e12 / e11, D_00810841 bit 4) from a00_01 (lock byte 0)
    'fc_k13ah_a0001_slider4': dict(dir='fincaps', card='a00_01', pad='policy', policy='route', play=1500, records=(),
                                   kinds='0', wait=0, delay=3, shift=0, place=(40, -173.7, -60.0, -1492.2),
                                   pokes=[(40, 'lock810841', 0x10)],
                                   route=[('control',), ('idle', 50), ('doorat', -185.7, -1492.2, 7.0, 240), ('idle', 400),
                                          ('doorat', -185.7, -1492.2, 7.0, 240), ('idle', 1500)]),
    # AREA00 sub 2 the same slider from k01_01 (sub 2 entry 0; its lock byte 0x14 has bit 4): placed only
    'fc_k13ai_k0101_slider4': dict(dir='fincaps', card='k01_01', pad='policy', policy='route', play=1500, records=(),
                                   kinds='0', wait=0, delay=3, shift=0, place=(40, -173.7, -60.0, -1492.2),
                                   route=[('control',), ('idle', 50), ('doorat', -185.7, -1492.2, 7.0, 240), ('idle', 400),
                                          ('doorat', -185.7, -1492.2, 7.0, 240), ('idle', 1500)]),
    # AREA06 sub 1 hinged id 1 (-348.8, 60, -654.5; room move e2 / e1, no gate; west of the pit) from g60, placed at e1
    'fc_k13ae_g60_door1': dict(dir='fincaps', card='g60', pad='policy', policy='route', play=1500, records=(),
                               kinds='0', wait=0, delay=3, shift=0, place=(40, -336.8, 60.0, -649.5),
                               route=[('control',), ('idle', 50), ('doorat', -348.8, -654.5, 7.0, 240), ('idle', 400),
                                      ('doorat', -348.8, -654.5, 7.0, 240), ('idle', 1500)]),
    # AREA19 sub 0 slider id 0 (771.5, 220, 1035.8; room move e6 / e5, D_00810854 bit 0: set on g56) from g56, placed at e6
    'fc_k13af_g56_slider0': dict(dir='fincaps', card='g56', pad='policy', policy='route', play=1500, records=(),
                                 kinds='0', wait=0, delay=3, shift=0, place=(40, 783.5, 220.0, 1035.8),
                                 route=[('control',), ('idle', 50), ('doorat', 771.5, 1035.8, 7.0, 240), ('idle', 400),
                                        ('doorat', 771.5, 1035.8, 7.0, 240), ('idle', 1500)]),
    # AREA04 sub 0 hinged id 6 (486.3, 14.9, 349.8; room move e11 / e12, D_00810845 bit 6) from a04_00 (lock byte 0), placed
    # at e11 (491.3, 14.9, 364.8)
    'fc_k13aj_a0400_door6': dict(dir='fincaps', card='a04_00', pad='policy', policy='route', play=1500, records=(),
                                 kinds='0', wait=0, delay=3, shift=0, place=(40, 491.3, 14.9, 364.8),
                                 pokes=[(40, 'lock810845', 0x40)],
                                 route=[('control',), ('idle', 50), ('doorat', 486.3, 349.8, 7.0, 240), ('idle', 400),
                                        ('doorat', 486.3, 349.8, 7.0, 240), ('idle', 1500)]),
    # AREA04 sub 1 the same door from a04e_01 (lock byte 0xAD), placed at e11
    'fc_k13ak_a04e01_door6': dict(dir='fincaps', card='a04e_01', pad='policy', policy='route', play=1500, records=(),
                                  kinds='0', wait=0, delay=3, shift=0, place=(40, 491.3, 14.9, 364.8),
                                  pokes=[(40, 'lock810845', 0xED)],
                                  route=[('control',), ('idle', 50), ('doorat', 486.3, 349.8, 7.0, 240), ('idle', 400),
                                         ('doorat', 486.3, 349.8, 7.0, 240), ('idle', 1500)]),
    # (fc_k23c, kept: the 'face' step walked the placed player off the cannon's platform; he fell to y -9.5 and drowned.)
    # The seat test is 001AA8D0 (00160220 on a Use press in AREA21, through 001AAC00's subtype 0x4A objects): the player's
    # y within 3 of the object's and his x / z within 3.5 of the object's x + 13 (or x - 13) at its z; so placed at
    # (113, 63, 69), no turn, Use pulses
    'fc_k23d_g77_cannon': dict(dir='fincaps', card='g77', pad='policy', policy='route', play=2400, records=(55,),
                               kinds='828700', span=(0x1F0, 0x40), wait=0, delay=3, shift=0,
                               place=(40, 113.0, 63.0, 69.0), watchb=(P + 0x1F0, P + 0x1F1, P + 0x230),
                               route=[('control',), ('idle', 50)]
                               + [('press', 0x4000, 6), ('idle', 12)] * 6 + [('idle', 60)]
                               + [('press', 0x2000, 3), ('idle', 40)] * 6
                               + [('pad', 0, 0x40, 0x80, 30), ('press', 0x2000, 3), ('idle', 40),
                                  ('pad', 0, 0xC0, 0x80, 60), ('press', 0x2000, 3), ('idle', 40)] * 3
                               + [('pad', 0x0800, 128, 128, 3), ('idle', 40)] * 4 + [('idle', 2400)]),
    # AREA19 sub 0 hinged id 4 (960.5, 265, 788.3; room move e3 / e4, no gate) from g56 (fc_k13ad's walk stopped at (1009.8,
    # 865.4)), placed at e3 (965.5, 265, 803.3)
    'fc_k13al_g56_door4': dict(dir='fincaps', card='g56', pad='policy', policy='route', play=1500, records=(),
                               kinds='0', wait=0, delay=3, shift=0, place=(40, 965.5, 265.0, 803.3),
                               route=[('control',), ('idle', 50), ('doorat', 960.5, 788.3, 7.0, 240), ('idle', 400),
                                      ('doorat', 960.5, 788.3, 7.0, 240), ('idle', 1500)]),
    # AREA19 sub 0 hinged id 5 (739.5, 200, 1081.8; room move e8 / e7) from a19_02 (entry 8), placed at e8 (734.5, 200,
    # 1066.8): fc_k13t / t2's walks were hurt back on the way
    'fc_k13am_a1902_door5': dict(dir='fincaps', card='a19_02', pad='policy', policy='route', play=1500, records=(),
                                 kinds='0', wait=0, delay=3, shift=0, place=(40, 734.5, 200.0, 1066.8),
                                 route=[('control',), ('idle', 50), ('doorat', 739.5, 1081.8, 7.0, 240), ('idle', 400),
                                        ('doorat', 739.5, 1081.8, 7.0, 240), ('idle', 1500)]),
    # lane FIN-CAPS round 12, K13 (FINISH_LINE section 66): the last 15 destinations. The overlay doors and the lifts take the
    # 'doorat' step with their behaviours (its 6th item); the ladder rides the 'ladder' step.
    # AREA19 sub 0 door id 2 0x823580 (1034.2, 170, 837.5; room move e1 / e2; open while D_00810854 bit 2 is set, as on
    # a19c_06) from a19c_06 (entry 2, beside it)
    'fc_k13an_a19c06_door2': dict(dir='fincaps', card='a19c_06', pad='policy', policy='route', play=1500, records=(),
                                  kinds='0', wait=0, delay=3, shift=0,
                                  route=[('control',), ('idle', 50), ('doorat', 1034.2, 837.5, 7.0, 240, (0x823580,)),
                                         ('idle', 400), ('doorat', 1034.2, 837.5, 7.0, 240, (0x823580,)), ('idle', 1500)]),
    # AREA01's shaft door 0x823580 (-35.5, -35, -1276.5; AREA00 entry 0, sub D_00810730[0] = 0x81: sub 1; it opens while
    # D_008107D9 is 0x81) from area01-revisit (beside it): AREA00 sub 1 entry 0
    'fc_k13ao_a01rv_door128': dict(dir='fincaps', card='area01-revisit', pad='policy', policy='route', play=2000, records=(),
                                   kinds='0', wait=0, delay=3, shift=0,
                                   route=[('control',), ('idle', 50), ('doorat', -35.5, -1276.5, 7.0, 240, (0x823580,)),
                                          ('idle', 2000)]),
    # AREA21 door id 1 0x826BB0 (59, 35.2, 198; e3 / e4) and door id 0 0x826E60 (141, 35.2, 214; e1 / e2): the lock byte
    # D_00810856 is 0xFF on g76 (entry 3): through id 1 (entry 4), then id 0 both ways (entries 1 and 2)
    'fc_k13ap_g76_doors': dict(dir='fincaps', card='g76', pad='policy', policy='route', play=2400, records=(),
                               kinds='0', wait=0, delay=3, shift=0,
                               route=[('control',), ('idle', 50), ('doorat', 59.0, 198.0, 7.0, 240, (0x826BB0,)),
                                      ('idle', 300), ('doorat', 141.0, 214.0, 7.0, 240, (0x826E60,)), ('idle', 300),
                                      ('doorat', 141.0, 214.0, 7.0, 240, (0x826E60,)), ('idle', 2400)]),
    # AREA20 door [2] (80, 190, 68.8; AREA04 entry 5, sub D_00810730[4] = 0x81: sub 1) from g74
    'fc_k13aq_g74_door2': dict(dir='fincaps', card='g74', pad='policy', policy='route', play=1500, records=(),
                               kinds='0', wait=0, delay=3, shift=0,
                               route=[('control',), ('idle', 50), ('doorat', 80.0, 68.8, 7.0, 240), ('idle', 1500)]),
    # AREA13 lift [10] 001BD560 (AREA04 entry 7, sub D_00810730[4] = 0 on the a13 cards: sub 0): from a13b_05 (at the outer
    # button [12]'s Use point facing -x, WORLD_GRAPH's measurement), Use; the car's +0x0B 0 -> 2 -> 3; into the car, the
    # inner button [13] facing +x at (639.7, 160, 1276.4), Use
    'fc_k13ar_a13b05_lift': dict(dir='fincaps', card='a13b_05', pad='policy', policy='route', play=2400, records=(),
                                 kinds='0', wait=0, delay=3, shift=0, watchb=(P + 0x1F0,),
                                 route=[('control',), ('idle', 30)] + [('press', 0x4000, 6), ('idle', 12)] * 3
                                 + [('idle', 300), ('walk', 645.0, 1262.0, 1.0), ('walk', 639.7, 1276.4, 0.8),
                                    ('face', 90.0)] + [('press', 0x4000, 6), ('idle', 12)] * 6 + [('idle', 2400)]),
    # the same, the inner point taken from where the walk stops (fc_k13ar stopped 2.8 short, at z 1273.6, and stood there)
    'fc_k13ar2_a13b05_lift': dict(dir='fincaps', card='a13b_05', pad='policy', policy='route', play=2400, records=(),
                                  kinds='0', wait=0, delay=3, shift=0, watchb=(P + 0x1F0,),
                                  route=[('control',), ('idle', 30)] + [('press', 0x4000, 6), ('idle', 12)] * 3
                                  + [('idle', 300), ('walk', 645.0, 1262.0, 1.0), ('walk', 639.7, 1276.4, 3.0),
                                     ('face', 90.0)] + [('press', 0x4000, 6), ('idle', 12)] * 6 + [('idle', 2400)]),
    # AREA19 sub 0's ladder at (855.1, 851.3) (00196970: y 314 inside its circle requests sub 1 entry 6) from a19d_08 (at
    # its foot, facing +z): Use, the stick up
    'fc_k13as_a19d08_ladder855': dict(dir='fincaps', card='a19d_08', pad='policy', policy='route', play=1500, records=(),
                                      kinds='0', wait=0, delay=3, shift=0, watchb=(P + 0x1F0,),
                                      route=[('control',), ('idle', 30), ('ladder', 0.0, 0, 900), ('idle', 1500)]),
    # AREA19 sub 1's ladder at z 859.5 down (00193EB0: x >= 872, z <= 900, y <= 365 requests sub 0 entry 12) from a19c_07
    # (its top, entry 7, before [34]'s scene closes the top with its key-8 cell): toward the hole, Use, the stick down
    'fc_k13at_a19c07_ladder925': dict(dir='fincaps', card='a19c_07', pad='policy', policy='route', play=1500, records=(),
                                      kinds='0', wait=0, delay=3, shift=0, watchb=(P + 0x1F0,),
                                      route=[('control',), ('idle', 30), ('walk', 925.1, 855.0, 0.8, 1),
                                             ('ladder', 0.0, 255, 900), ('idle', 1500)]),
    # AREA00 sub 0 door id 3 0x825170 (123, -60, -1458.3; room move e7 / e6): it opens only with D_0081075B 0xFF (flag 3:
    # set at an entry-5 arrival; a00_01 has 0), so constructed: the flag written and the player placed at e6 (118, -60,
    # -1445), then the door both ways
    'fc_k13au_a0001_door3': dict(dir='fincaps', card='a00_01', pad='policy', policy='route', play=1500, records=(),
                                 kinds='0', wait=0, delay=3, shift=0, place=(40, 118.0, -60.0, -1445.0),
                                 pokes=[(40, 'b81075b', 0xFF)],
                                 route=[('control',), ('idle', 50), ('doorat', 123.0, -1458.3, 7.0, 240, (0x825170,)),
                                        ('idle', 400), ('doorat', 123.0, -1458.3, 7.0, 240, (0x825170,)), ('idle', 1500)]),
    # the same with the door's front point 10 out: fc_k13au's walk stopped on the raised floor at (122.2, -46, -1445.6),
    # 5.7 from the 7-unit front point, outside the step's 'door short' window (4)
    'fc_k13au2_a0001_door3': dict(dir='fincaps', card='a00_01', pad='policy', policy='route', play=1500, records=(),
                                  kinds='0', wait=0, delay=3, shift=0, place=(40, 118.0, -60.0, -1445.0),
                                  pokes=[(40, 'b81075b', 0xFF)],
                                  route=[('control',), ('idle', 50), ('doorat', 123.0, -1458.3, 10.0, 240, (0x825170,)),
                                         ('idle', 400), ('doorat', 123.0, -1458.3, 10.0, 240, (0x825170,)),
                                         ('idle', 1500)]),
    # AREA00 sub 0 slider id 4 back from entry 11 (fc_k13ah: the player stands 66 ticks at e11, then falls): placed at e12
    # with the lock bit as fc_k13ah, through, then at once back from 10 units (2 from e11's spawn): entry 12
    'fc_k13av_a0001_slider4': dict(dir='fincaps', card='a00_01', pad='policy', policy='route', play=1500, records=(),
                                   kinds='0', wait=0, delay=3, shift=0, place=(40, -173.7, -60.0, -1492.2),
                                   pokes=[(40, 'lock810841', 0x10)],
                                   route=[('control',), ('idle', 50), ('doorat', -185.7, -1492.2, 7.0, 240),
                                          ('doorat', -185.7, -1492.2, 10.0, 240), ('idle', 1500)]),
    # the same, the way back started only at the arrival's control (fc_k13av took the side at once, still east of the
    # slider, and walked for the far front point; the player then fell at e11 as fc_k13ah)
    'fc_k13av2_a0001_slider4': dict(dir='fincaps', card='a00_01', pad='policy', policy='route', play=1500, records=(),
                                    kinds='0', wait=0, delay=3, shift=0, place=(40, -173.7, -60.0, -1492.2),
                                    pokes=[(40, 'lock810841', 0x10)],
                                    route=[('control',), ('idle', 50), ('doorat', -185.7, -1492.2, 7.0, 240),
                                           ('idle', 5), ('control',), ('doorat', -185.7, -1492.2, 10.0, 240),
                                           ('idle', 1500)]),
    # AREA19 sub 0 hinged id 5 (739.5, 200, 1081.8; e8 / e7) from a19_02 placed at e8: fc_k13am's walk stopped 1.7 short
    # of the front point (the records [131] / [132] stand there); the 'door' step now faces the door from where it stops
    'fc_k13aw_a1902_door5': dict(dir='fincaps', card='a19_02', pad='policy', policy='route', play=1500, records=(),
                                 kinds='0', wait=0, delay=3, shift=0, place=(40, 734.5, 200.0, 1066.8),
                                 route=[('control',), ('idle', 50), ('doorat', 739.5, 1081.8, 7.0, 240), ('idle', 400),
                                        ('doorat', 739.5, 1081.8, 7.0, 240), ('idle', 1500)]),
    # AREA08 sub 0 door id 2 0x823870 (291.5, 220, 618.5; room move e7 / e6): with counter 0x17 (D_008107EF) 0 its Use plays
    # script 0x825880 (flag 0x17 = 1), then [12] 0x824210's script 0x825AA0 sets the counter to 1 and the door opens like
    # a hinged one; played from a08_02 (entry 3): Use, wait for the counter, through, back
    'fc_k13ax_a0802_door2': dict(dir='fincaps', card='a08_02', pad='policy', policy='route', play=3000, records=(),
                                 kinds='0', wait=0, delay=3, shift=0, watchb=(0x0081076F, 0x008107EF),
                                 route=[('control',), ('idle', 30), ('doorat', 291.5, 618.5, 7.0, 240, (0x823870,)),
                                        ('waitb', 0x008107EF, 1, 2000), ('idle', 30),
                                        ('doorat', 291.5, 618.5, 7.0, 240, (0x823870,)), ('idle', 400),
                                        ('doorat', 291.5, 618.5, 7.0, 240, (0x823870,)), ('idle', 3000)]),
    # the way back (entry 7) constructed: fc_k13ax's arrival at entry 6 starts a long scene, so the player is placed at
    # e6's arrival point (291.5, 220, 606.5) with the door's flag 0x17 and counter 0x17 written as that run left them
    'fc_k13ay_a0802_door2back': dict(dir='fincaps', card='a08_02', pad='policy', policy='route', play=1500, records=(),
                                     kinds='0', wait=0, delay=3, shift=0, place=(40, 291.5, 220.0, 606.5),
                                     pokes=[(40, 'b81076f', 1), (40, 'b8107ef', 1)],
                                     watchb=(0x0081076F, 0x008107EF),
                                     route=[('control',), ('idle', 50), ('doorat', 291.5, 618.5, 7.0, 240, (0x823870,)),
                                            ('idle', 1500)]),
    # lane FIN-CAPS round 12, K7: request 7 (+0x0F = 7) is stored only by 001762E0, when the player's own probes hit the
    # AREA02 car [32] (type 0x54) as it runs east (a02_02: from x -284 at about 1.8 a tick, along z ~9); 0021C440 takes
    # +5 4 for it during the climb (+0x1F0 0x17), +5 0x12 otherwise. (a) a02_02's ladder (129, 44.5), held on while
    # the car passes; (b) standing on the rails at the card's point (121, 0.1, 12) as the car comes
    'fc_k7a_a02_ladder': dict(dir='fincaps', card='a02_02', pad='policy', policy='route', play=1000, records=(),
                              kinds='0', wait=0, delay=3, shift=0, watchb=(P + 0x1F0, P + 0xF),
                              route=[('control',), ('walk', 129.0, 40.0, 0.8, 1), ('ladder', 0.0, 128, 800),
                                     ('idle', 1000)]),
    'fc_k7b_a02_rails': dict(dir='fincaps', card='a02_02', pad='policy', policy='route', play=900, records=(),
                             kinds='0', wait=0, delay=3, shift=0, watchb=(P + 0x1F0, P + 0xF),
                             route=[('control',), ('idle', 900)]),
    # (c) walking west along the rails into the oncoming car (the walk's probes, mask 6, as 00176DC0's on a ladder)
    'fc_k7c_a02_walkin': dict(dir='fincaps', card='a02_02', pad='policy', policy='route', play=900, records=(),
                              kinds='0', wait=0, delay=3, shift=0, watchb=(P + 0x1F0, P + 0xF),
                              route=[('control',), ('walk', -200.0, 12.0, 1.0), ('idle', 900)]),
    # lane FIN-CAPS round 13, K13 (FINISH_LINE section 69). AREA00 sub 0 door id 3 [51] 0x825170: its Use test (00183EF0, the
    # tuning record D_002755F0 = radius 10, height 8) needs the player within 8 units of the door's y -60, so fc_k13au's
    # placement at e6 (on the barricade's boxes, y -46) never reached it. Here the door from its south side, as a00_01's
    # beat walks to it (east along z ~-1460), with flag 3 written (D_0081075B = 0xFF, as the entry-5 arrival leaves it):
    # entry 7 -> 6 (into the north-east room, onto the barricade); then off the boxes east to the corridor (133, -1445.5)
    # and the melee on the barricade as a00_09 played it (Circle on the upper boxes, Square on the floor boxes), the
    # boxes 001551B0 and the room's creatures 0012A5D0 watched
    'fc_k13az_a0001_door3s': dict(dir='fincaps', stall=60, card='a00_01', pad='policy', policy='route', play=2400, records=(),
                                  kinds='0', wait=0, delay=3, shift=0, pokes=[(40, 'b81075b', 0xFF)],
                                  watch=(0x001551B0, 0x0012A5D0),
                                  route=[('control',), ('idle', 20), ('walk', -20.0, -1460.0, 2.0),
                                         ('walk', 87.0, -1463.0, 2.0),
                                         ('doorat', 123.0, -1458.3, 7.0, 240, (0x825170,)), ('idle', 60), ('control',),
                                         ('idle', 30), ('walk', 133.0, -1445.5, 1.0), ('face', -91.0), ('idle', 10)]
                                  + [('press', 0x2000, 2), ('idle', 40)] * 3 + [('press', 0x8000, 2), ('idle', 50)] * 3
                                  + [('idle', 2400)]),
    # AREA00 sub 0 slider id 4 [58] 001BB860 (-185.7, -60, -1492.2; e11 west at -197.7, e12 east at -173.7): its Use test
    # (tuning D_002755E8 = radius 10, height 8) reaches 10 units from the slider's centre; e11's arrival point is 12 away and
    # the player cannot walk off it (fc_k13av2). Placed on e11's side 4.3 from the slider, the lock bit written: the slider
    # from the west (entry 12) if a player can stand there
    'fc_k13ba_a0001_slider4w': dict(dir='fincaps', stall=60, card='a00_01', pad='policy', policy='route', play=1200, records=(),
                                    kinds='0', wait=0, delay=3, shift=0, place=(40, -190.0, -60.0, -1492.2),
                                    pokes=[(40, 'lock810841', 0x10)],
                                    route=[('control',), ('idle', 5), ('doorat', -185.7, -1492.2, 4.0, 240),
                                           ('idle', 1200)]),
    # K7: fc_k7a's climb (the one attribute-0x32 ladder of AREA02 sub 0: the wall at z 49, x 124..134) held at its foot
    # while the car runs, with the car's collision cell (uid 46: a 24.6 x 27.5 x 96 hull) logged each tick it changes
    'fc_k7d_a02_ladder_cell': dict(dir='fincaps', stall=60, card='a02_02', pad='policy', policy='route', play=700, records=(),
                                   kinds='0', wait=0, delay=3, shift=0, watchb=(P + 0x1F0, P + 0xF), cells=(46,),
                                   route=[('control',), ('walk', 129.0, 40.0, 0.8, 1), ('ladder', 0.0, 128, 600),
                                          ('idle', 700)]),
    # (fc_k7d kept: the stall rule fired before the card's first move, so the walk to the ladder never ran; the rule now
    # counts only after the player has moved.) The same, again
    'fc_k7e_a02_ladder_cell': dict(dir='fincaps', card='a02_02', pad='policy', policy='route', play=700, records=(),
                                   kinds='0', wait=0, delay=3, shift=0, watchb=(P + 0x1F0, P + 0xF), cells=(46,),
                                   stall=60, route=[('control',), ('walk', 129.0, 40.0, 0.8, 1),
                                                    ('ladder', 0.0, 128, 600), ('idle', 700)]),
    # (fc_k13bd kept: entry 6 reached (the Use from the south at +308, control at e6 +451), then the walk east to the
    # corridor climbed the boxes, fell, and the 'face' step walked 16 units off, so no melee met a box.) Entry 7: e6's
    # arrival point (118, -1445) is inside the barricade, 13.3 from door [51]'s leaf middle (118, -1458.3) and the box
    # [43] at (118.6, -1453.9) between; the Use's reach is 10 (D_002755F0), so the door step stands 9 north of the leaf
    'fc_k13be_a0001_door3n': dict(dir='fincaps', card='a00_01', pad='policy', policy='route', play=1800, records=(),
                                  kinds='0', wait=0, delay=3, shift=0, stall=60, pokes=[(40, 'b81075b', 0xFF)],
                                  watch=(0x001551B0,),
                                  route=[('control',), ('idle', 20), ('walk', -20.0, -1460.0, 2.0),
                                         ('walk', 87.0, -1463.0, 2.0),
                                         ('doorat', 123.0, -1458.3, 6.0, 240, (0x825170,), True), ('idle', 60),
                                         ('control',), ('idle', 30),
                                         ('doorat', 123.0, -1458.3, 9.0, 240, (0x825170,), True), ('idle', 60),
                                         ('control',), ('idle', 900)]),
    # the same with the barricade broken first where the door step cannot stand ('smash': nearest box first)
    'fc_k13bf_a0001_door3n': dict(dir='fincaps', card='a00_01', pad='policy', policy='route', play=2400, records=(),
                                  kinds='0', wait=0, delay=3, shift=0, stall=60, pokes=[(40, 'b81075b', 0xFF)],
                                  watch=(0x001551B0,),
                                  route=[('control',), ('idle', 20), ('walk', -20.0, -1460.0, 2.0),
                                         ('walk', 87.0, -1463.0, 2.0),
                                         ('doorat', 123.0, -1458.3, 6.0, 240, (0x825170,), True), ('idle', 60),
                                         ('control',), ('idle', 30), ('smash', 0x001551B0, 118.0, -1450.0, 9.0, 900),
                                         ('doorat', 123.0, -1458.3, 7.0, 240, (0x825170,), True), ('idle', 60),
                                         ('control',), ('idle', 900)]),
    # the approach to door [51] of fc_k13bd / fc_k13bf (a part stick turning 90 degrees at +290) with the player's
    # words +0xC0..+0x25F logged on change: the port's player parted there by 0.05 (the camera's idle timer, which
    # counts while +0x230 is 1 or 2, ran in the port only)
    'fc_k13bg_a0001_door3s_pw': dict(dir='fincaps', card='a00_01', pad='policy', policy='route', play=330, records=(),
                                     kinds='0', wait=0, delay=3, shift=0, stall=60, pokes=[(40, 'b81075b', 0xFF)],
                                     watchw=tuple(range(P + 0xC0, P + 0x260, 4)),
                                     route=[('control',), ('idle', 20), ('walk', -20.0, -1460.0, 2.0),
                                            ('walk', 87.0, -1463.0, 2.0),
                                            ('doorat', 123.0, -1458.3, 6.0, 240, (0x825170,), True), ('idle', 300)]),
    # the same with the pad block's stick bytes (D_00810E64..67) and level (D_00810E57) and the player's gait word
    'fc_k13bh_a0001_door3s_pad': dict(dir='fincaps', card='a00_01', pad='policy', policy='route', play=330, records=(),
                                      kinds='0', wait=0, delay=3, shift=0, stall=60, pokes=[(40, 'b81075b', 0xFF)],
                                      watchw=(0x810E54, 0x810E64, P + 0x23C, P + 0x230),
                                      route=[('control',), ('idle', 20), ('walk', -20.0, -1460.0, 2.0),
                                             ('walk', 87.0, -1463.0, 2.0),
                                             ('doorat', 123.0, -1458.3, 6.0, 240, (0x825170,), True), ('idle', 300)]),
    # (fc_k7e kept: the hull's owner was looked up by +0x14, so no position was logged; 001A2370 takes the uid from
    # +0xE's high byte.) Again, 900 ticks, past the car's stop:
    'fc_k7f_a02_ladder_cell': dict(dir='fincaps', card='a02_02', pad='policy', policy='route', play=900, records=(),
                                   kinds='0', wait=0, delay=3, shift=0, watchb=(P + 0x1F0, P + 0xF), cells=(46,),
                                   stall=60, route=[('control',), ('walk', 129.0, 40.0, 0.8, 1),
                                                    ('ladder', 0.0, 128, 800), ('idle', 900)]),
    # (fc_k7f kept: hull 46's bounds never changed in 900 ticks and no record carried uid 46 at the first tick.) The car
    # [32] itself in the table (its +0x00..+0x1F span: +0xF is 001A2370's uid), the hull's bounds again
    'fc_k7g_a02_ladder_car': dict(dir='fincaps', card='a02_02', pad='policy', policy='route', play=900, records=(32,),
                                  kinds='823930', span=(0x0, 0x20), wait=0, delay=3, shift=0,
                                  watchb=(P + 0x1F0, P + 0xF), cells=(46,), stall=60,
                                  route=[('control',), ('walk', 129.0, 40.0, 0.8, 1), ('ladder', 0.0, 128, 800),
                                         ('idle', 900)]),
    # (fc_k7g kept, unfinished: the run stalled in the emulator call after the ladder grab and was stopped after 550 s.)
    # Again with the car's words logged instead of a record table: [32]'s +0xC (uid in +0xF's byte), +0xB0 / +0xB8
    'fc_k7h_a02_ladder_car': dict(dir='fincaps', card='a02_02', pad='policy', policy='route', play=900, records=(),
                                  kinds='0', wait=0, delay=3, shift=0, cells=(46,), stall=60,
                                  watchb=(P + 0x1F0, P + 0xF),
                                  watchw=(POOL + 32 * REC + 0xC, POOL + 32 * REC + 0xB0, POOL + 32 * REC + 0xB8),
                                  route=[('control',), ('walk', 129.0, 40.0, 0.8, 1), ('ladder', 0.0, 128, 800),
                                         ('idle', 900)]),
    # (fc_k7h kept: on this card [32] is not the car (a record at (240, -16)); the pool order differs from the route
    # recording's.) The car found by its behaviour and kind each tick, with its hull's bounds
    'fc_k7i_a02_ladder_car': dict(dir='fincaps', card='a02_02', pad='policy', policy='route', play=900, records=(),
                                  kinds='0', wait=0, delay=3, shift=0, stall=60, track=((0x00823930,), 0xD, 7),
                                  watchb=(P + 0x1F0, P + 0xF),
                                  route=[('control',), ('walk', 129.0, 40.0, 0.8, 1), ('ladder', 0.0, 128, 800),
                                         ('idle', 900)]),
    # (fc_k7i kept: no record ran 0x823930 with +0xD 7; the dispatcher hands kind 4 to 0x824020.) Both behaviours
    'fc_k7j_a02_ladder_car': dict(dir='fincaps', card='a02_02', pad='policy', policy='route', play=900, records=(),
                                  kinds='0', wait=0, delay=3, shift=0, stall=60, track=((0x00823930, 0x00824020), 0xD, 7),
                                  watchb=(P + 0x1F0, P + 0xF),
                                  route=[('control',), ('walk', 129.0, 40.0, 0.8, 1), ('ladder', 0.0, 128, 800),
                                         ('idle', 900)]),
    # (fc_k7j kept: no car either. In the port's trace of the same card (equal on all 899 ticks) the two 0x823930
    # records are [83] (-80.2, 0, 5.2), kind 0xB, and [84] at (210.9, 0, 9.1), kind 0xA, standing: a LOAD GAME with
    # D_00810761 set places the car at its stop, so no a02_02-card capture (round 12's three included) has a running
    # car.) The car's own run: card a02_01 (before the switch), the beat a02_01's path to the switch [31] at (140, 0, -25)
    # walking south (facing -z), Use (Cross), the script 0x826780 to its end (the player at (121, 0.1, 12)), then north to
    # the ladder and held on it at the foot (the climb, +0x1F0 0x17) while the car passes
    'fc_k7k_a02_01_car_ladder': dict(dir='fincaps', card='a02_01', pad='policy', policy='route', play=1500, records=(),
                                     kinds='0', wait=0, delay=3, shift=0, stall=60,
                                     track=((0x00823930, 0x00824020), 0xD, 7), watchb=(P + 0x1F0, P + 0xF, 0x8107E1),
                                     route=[('control',), ('walk', 33.8, -130.0, 2.0), ('walk', 31.5, -80.0, 2.0),
                                            ('walk', 31.2, -66.5, 2.0), ('walk', 40.4, -36.1, 2.0),
                                            ('walk', 59.6, -10.8, 2.0), ('walk', 88.7, 0.1, 2.0),
                                            ('walk', 118.7, 2.9, 2.0), ('walk', 140.5, -8.0, 1.5),
                                            ('walk', 140.5, -19.0, 0.6, 1), ('idle', 10), ('press', 0x4000, 2),
                                            ('idle', 40), ('control',), ('walk', 129.0, 40.0, 0.8, 1),
                                            ('ladder', 0.0, 128, 700), ('idle', 1500)]),
    # (fc_k13az kept: the door step stood 10.1 from the door's Use point, the middle of its leaf (door x - 5 cos yaw,
    # z + 5 sin yaw), so the Use was never taken; the 'doorat' step's 7th item now aims at the leaf.) Again
    'fc_k13bd_a0001_door3s': dict(dir='fincaps', card='a00_01', pad='policy', policy='route', play=2400, records=(),
                                  kinds='0', wait=0, delay=3, shift=0, stall=60, pokes=[(40, 'b81075b', 0xFF)],
                                  watch=(0x001551B0, 0x0012A5D0),
                                  route=[('control',), ('idle', 20), ('walk', -20.0, -1460.0, 2.0),
                                         ('walk', 87.0, -1463.0, 2.0),
                                         ('doorat', 123.0, -1458.3, 6.0, 240, (0x825170,), True), ('idle', 60),
                                         ('control',), ('idle', 30), ('walk', 133.0, -1445.5, 1.0), ('face', -91.0),
                                         ('idle', 10)]
                                  + [('press', 0x2000, 2), ('idle', 40)] * 3 + [('press', 0x8000, 2), ('idle', 50)] * 3
                                  + [('idle', 2400)]),
    # (fc_k13ba kept: the door step took its side before the placement, walked east through the slider's plane from
    # x -190 (a floor there) and went through from the east: entry 11, the fall at +66 as before.) Entry 12 played: from
    # e12 through to e11 (entry 11), then at once a full stick back east off the arrival point and the slider from the
    # west (its reach 10 from the centre, e11 12 away)
    'fc_k13bb_a0001_slider4back': dict(dir='fincaps', card='a00_01', pad='policy', policy='route', play=1500, records=(),
                                       kinds='0', wait=0, delay=3, shift=0, stall=60, place=(40, -173.7, -60.0, -1492.2),
                                       pokes=[(40, 'lock810841', 0x10)],
                                       route=[('control',), ('idle', 50), ('doorat', -185.7, -1492.2, 7.0, 240),
                                              ('idle', 5), ('control',), ('walk', -191.0, -1492.2, 0.5),
                                              ('doorat', -185.7, -1492.2, 4.0, 240), ('idle', 1500)]),
    # the same placed on e11's side 4.3 from the slider (the side taken after the placement)
    'fc_k13bc_a0001_slider4w': dict(dir='fincaps', card='a00_01', pad='policy', policy='route', play=1200, records=(),
                                    kinds='0', wait=0, delay=3, shift=0, stall=60, place=(40, -190.0, -60.0, -1492.2),
                                    pokes=[(40, 'lock810841', 0x10)],
                                    route=[('control',), ('idle', 60), ('doorat', -185.7, -1492.2, 4.0, 240),
                                           ('idle', 1200)]),
    # lane FIN-CAPS round 14, L07 (FINISH_LINE section 72): the rooms of section 46's code-review list that no K13
    # capture, guided take or user take entered. AREA07 sub 0's slider [10] (id 3, (270, 220, 592.5), no gate): placed
    # at entry 9's point (270, 220, 604.5), through to entry 10 and back to entry 9
    'fc_l07a_a0700_slider3': dict(dir='fincaps', card='a07_00', pad='policy', policy='route', play=1500, records=(),
                                  kinds='0', wait=0, delay=3, shift=0, stall=60, place=(40, 270.0, 220.0, 604.5),
                                  route=[('control',), ('idle', 50), ('doorat', 270.0, 592.5, 7.0, 240), ('idle', 300),
                                         ('control',), ('doorat', 270.0, 592.5, 7.0, 240), ('idle', 1500)]),
    # AREA00 sub 2's hinged door [15] (id 0x80, (-35.5, -35, -1282.5), no gate) beside k01_01's arrival: AREA01 entry 0
    # in sub D_00810730[1] = 1 (compare with --resync)
    'fc_l07b_k0101_door15': dict(dir='fincaps', card='k01_01', pad='policy', policy='route', play=1200, records=(),
                                 kinds='0', wait=0, delay=3, shift=0, stall=60,
                                 route=[('control',), ('idle', 30),
                                        ('doorat', -35.5, -1282.5, 7.0, 240, (0x001BC350,), True), ('idle', 1200)]),
    # AREA11's hinged door [0] (id 0, (423, 184.8, 290.3), no gate) on the return visit: placed at entry 2's point
    # (424.2, 184.8, 274.5), through to entry 1
    'fc_l07c_g49_door0': dict(dir='fincaps', card='g49', pad='policy', policy='route', play=1200, records=(),
                              kinds='0', wait=0, delay=3, shift=0, stall=60, place=(40, 424.2, 184.8, 274.5),
                              route=[('control',), ('idle', 50),
                                     ('doorat', 423.0, 290.3, 7.0, 240, (0x001BC350,), True), ('idle', 1200)]),
    # AREA02 sub 1's hinged door [5] (id 0x81, (57, 0, -220.5), no gate) beside the cards' arrival (78.1, -225): AREA01
    # entry 5 in sub D_00810730[1], 1 on g51 and 0 on area02 (compare with --resync)
    'fc_l07d_g51_door5': dict(dir='fincaps', card='g51', pad='policy', policy='route', play=1200, records=(), kinds='0',
                              wait=0, delay=3, shift=0, stall=60,
                              route=[('control',), ('idle', 30), ('doorat', 57.0, -220.5, 7.0, 240, (0x001BC350,), True),
                                     ('idle', 1200)]),
    'fc_l07e_area02_door5': dict(dir='fincaps', card='area02', pad='policy', policy='route', play=1200, records=(),
                                 kinds='0', wait=0, delay=3, shift=0, stall=60,
                                 route=[('control',), ('idle', 30), ('doorat', 57.0, -220.5, 7.0, 240, (0x001BC350,), True),
                                        ('idle', 1200)]),
    # AREA04 sub 0's slider [35] (id 0x88, (440, 14.9, 380.8), no gate) from a04_00's arrival (440.1, 356.4): AREA02
    # entry 4 in sub D_00810730[2] = 0
    'fc_l07f_a0400_slider35': dict(dir='fincaps', card='a04_00', pad='policy', policy='route', play=1200, records=(),
                                   kinds='0', wait=0, delay=3, shift=0, stall=60,
                                   route=[('control',), ('idle', 30), ('doorat', 440.0, 380.8, 7.0, 240),
                                          ('idle', 1200)]),
    # AREA01 sub 1's slider [13] (id 4, (128.6, 0, -610), no gate) on g50: placed at entry 9's point (115.5, 0, -609.7),
    # through to entry 8 and back to entry 9
    'fc_l07g_g50_slider4': dict(dir='fincaps', card='g50', pad='policy', policy='route', play=1500, records=(),
                                kinds='0', wait=0, delay=3, shift=0, stall=60, place=(40, 115.5, 0.0, -609.7),
                                route=[('control',), ('idle', 50), ('doorat', 128.6, -610.0, 7.0, 240), ('idle', 300),
                                       ('control',), ('doorat', 128.6, -610.0, 7.0, 240), ('idle', 1500)]),
    # AREA01 sub 1's hinged door [11] (id 0x81, (-20.5, 0, -192.5), D_00810842 bit 1, set on g50) placed at entry 3's
    # point (-25, 0, -197): AREA02 entry 0 in sub D_00810730[2] = 2 (compare with --resync)
    'fc_l07h_g50_door11': dict(dir='fincaps', card='g50', pad='policy', policy='route', play=1200, records=(), kinds='0',
                               wait=0, delay=3, shift=0, stall=60, place=(40, -25.0, 0.0, -197.0),
                               route=[('control',), ('idle', 50), ('doorat', -20.5, -192.5, 7.0, 240, (0x001BC350,), True),
                                      ('idle', 1200)]),
    # AREA02 sub 0's hinged door [22] (id 0x80, (-30.5, 0, -187.3), D_00810843 bit 0: the seal's) from a02_01, placed at
    # entry 0's point (-35, 0, -178), the lock bits of both sides written (D_00810843 bit 0, D_00810842 bit 1): AREA01
    # entry 3 in sub D_00810730[1] = 0, then back through AREA01 sub 0's door [14] to AREA02 entry 0 in sub 0
    'fc_l07i_a0201_door22': dict(dir='fincaps', card='a02_01', pad='policy', policy='route', play=2400, records=(),
                                 kinds='0', wait=0, delay=3, shift=0, stall=60, place=(40, -35.0, 0.0, -178.0),
                                 pokes=[(40, 'lock810843', 0x01), (40, 'lock810842', 0x02)],
                                 route=[('control',), ('idle', 50), ('doorat', -30.5, -187.3, 7.0, 240, (0x001BC350,), True),
                                        ('idle', 300), ('control',), ('idle', 30),
                                        ('doorat', -20.5, -192.0, 7.0, 240, (0x001BC350,), True), ('idle', 2400)]),
    # AREA01 sub 0's door [14] alone (fc_l07i's second leg, whose replayed pad runs ahead of the port's host-speed load):
    # a01_05 placed at AREA01 entry 3's point (-25, 0, -210.1), the door's lock bit written (D_00810842 bit 1): AREA02
    # entry 0 in sub D_00810730[2] = 0. Kept, but the door stayed shut (sub-state 0 after 241 ticks; also with AREA02's
    # seal bit D_00810843 bit 0 written, a scout): the player stands at (-25.5, -198.5) and Use takes no +5 0x25
    'fc_l07j_a0105_door14': dict(dir='fincaps', card='a01_05', pad='policy', policy='route', play=1200, records=(),
                                 kinds='0', wait=0, delay=3, shift=0, stall=60, place=(40, -25.0, 0.0, -210.1),
                                 pokes=[(40, 'lock810842', 0x02)],
                                 route=[('control',), ('idle', 50), ('doorat', -20.5, -192.0, 7.0, 240, (0x001BC350,), True),
                                        ('idle', 1200)]),
    # lane FIN-CAPS round 12, K20 (constructed): the large creature's fall 0012FA50 (001328D0's +5 4: no floor under the four
    # 15-unit probes, the floor 10 or more below, the vertical speed below -0.5). AREA08 sub 0 (a08_00): the idle creature
    # [13] at (384.1, 220, 630.5) written 40 units up (+0xB4 and its copy +0xA4 = 260, one write); it hangs there while
    # its idle runs (no gravity), and the next move's gravity takes it below -0.5 with the floor 40 down: the fall, the
    # landing (+6 2). Scouted in the port first (the poke build's prf_ field: +5 4 at the write + 131)
    'fc_k20_a0800_fall': dict(dir='fincaps', card='a08_00', pad='policy', policy='route', play=900, records=(13, 14),
                              kinds='12e3a0', span=(0x1F0, 0x80), wait=0, delay=3, shift=0,
                              pokes=[(60, 'rd_b4', 260.0), (60, 'rd_a4', 260.0)], route=[('idle', 900)]),
    # lane FIN-CAPS round 17, K3 (played, no memory written): an area change while latched. Card a03c_03 (AREA03 sub 1,
    # latched: the levels recording's a03c_03_door24 starts with the infection latched) and that take's own pad (684
    # rows: door 24 into AREA04 at its row 267); 001AE040's state 0 runs 001FAE70(1), whose override plays cue 0x18 on
    # music channel 0 while D_008104E4 is 1 (D_00282178: channel 0's cue). `sound`: the EE sound tables for
    # tools/compare_sound_ticks.py against the port's EM_SOUND_DUMP (find_compare.py --snd-dump)
    'fc_k3f_a03c03_door24': dict(dir='fincaps', card='a03c_03', pad='policy', policy='route', play=1000, records=(),
                                 kinds='0', wait=0, delay=3, shift=0, stall=60, sound=True,
                                 watchb=(P + 4, P + 5, 0x00810700, 0x00810701, 0x008104E4, 0x00810707, 0x00282178,
                                         0x00282179, 0x0028217A),
                                 route=[('control',), ('takepad', 'levels-recordings-20261030-1/s87/route_a03c',
                                                       'a03c_03_door24', 684), ('idle', 1000)]),
    # lane FIN-CAPS round 17, K20's hold (constructed): c2_a0800_grab's play (card a08_00, the approach into the large
    # creatures' reach quad; [13]'s grab 00130AB0 +5 7: +6 3 the hold from +874, +6 4 from +985, the throw at +1285)
    # with [13] written 40 units up on the first tick of its +6 4 (`lift`): 0012E840 runs 001328D0 after every state,
    # so with no floor under its probes the fall 0012FA50 (+5 4) can take it while it holds the player
    'fc_k20h_a0800_grabfall': dict(dir='fincaps', card='a08_00', pad='policy', policy='approach', play=1800,
                                   records=(13, 14), kinds='12e3a0', span=(0x1F0, 0x80), stop=2.0, front=9.0,
                                   side=1.5, wait=20, delay=3, shift=0, dynpokes=True, lift=(13, 7, 4, 40.0),
                                   watchb=(P + 4, P + 5, P + 6, P + 0x1F0)),
    # lane FIN-CAPS round 17, K7 00222AD0 (constructed): b_g47_disc's route (card g47, AREA17) to its second ledge climb
    # (+5 2 at +467, the hang +5 9 from +519). Its first try (a pending hit written at +560, the stick held up) met the
    # pull-up (+6 3), whose ticks test no hit; here the stick is released in the hang (+6 1, 001647D0's case 1 calls
    # 0017F240(self, 0)) and after 40 hanging ticks a pending hit (+0x224 = 5) is written: +4 2 +5 6 (00222AD0)
    'fc_k7h_g47_hanghit': dict(dir='fincaps', card='g47', pad='policy', policy='route', play=1000, kind=0x00133E30,
                               watch=(0x00156620,), drive=True, dynpokes=True,
                               records=(58,), span=(0x1F0, 0x80), wait=0, delay=3, shift=0, kinds='133e30',
                               watchb=(P + 4, P + 5, P + 6, P + 0x1F0),
                               route=[('skip', 60), ('control',)]
                               + [('walk', x, z, 2.0) for x, z in A17_RING]
                               + [('walk', 205.8, 393.1, 0.6, 1), ('face', 140.0), ('climb', 140.0),
                                  ('walk', 219.8, 396.8, 0.6, 1), ('face', 48.0), ('hanghit', 48.0, 40, 5.0, 400),
                                  ('idle', 1000)]),
    # lane FIN-CAPS round 17, K7 00222580 (constructed): card g39 (AREA14 sub 0, g38's end, item 0x19 held): the walk to the
    # 0x33 face: the player put at the take g39's Use point (385.04, 432.05, 1274.16, its row 221) at tick 40, turned to
    # -154.6 degrees (the take's yaw there; within 10: pressed against the face he stops turning at -162.4), Use (0015D4C0 case 0x33: +5 0xD then 0xE, 00168050), the stick up 150 ticks,
    # released; after 20 ticks in 0xE a pending hit (+0x224 = 5): 00168050's 00181180(self, 0) enters +4 2 +5 5
    # (00222580). Kept tries: fc_k7f0 walked to the base and pressed into the face at (387.9, 1273.1); a replay of the
    # take's own pad from the card went elsewhere (the card's camera is not the take's, so the stick means another way)
    'fc_k7f_g39_facehit': dict(dir='fincaps', card='g39', pad='policy', policy='route', play=1500, records=(),
                               kinds='0', wait=0, delay=3, shift=0, stall=60, dynpokes=True,
                               watchb=(P + 4, P + 5, P + 6, P + 0x1F0),
                               place=(40, 385.04, 432.05, 1274.16),
                               route=[('control',), ('idle', 60), ('face', -154.6, 10.0), ('press', 0x4000, 4), ('idle', 40),
                                      ('pad', 0, 128, 0x00, 150),
                                      ('pendat', 0x0E, 20, 5.0, 600), ('idle', 1500)]),
    # lane FIN-CAPS round 2, K16 constructed: fc_k16_g47_idle's stand with the health rewritten to 100 every 30 ticks
    # (health D_00810858 and the record's +0x220: the creature's attacks no longer end the run); the haze 001E04E0
    'fc_k16_g47_heal': dict(dir='fincaps', card='g47', pad='policy', policy='route', play=30000, kind=0x00133E30,
                            records=(58,), span=(0x1F0, 0x80), wait=0, delay=3, shift=0, kinds='133e30', drive=True,
                            heal=(60, 30, 100.0), route=[('idle', 30000)]),
    # lane FIN-CAPS, K12 / C10: AREA04 sub 1 (card a04c_00), the fountains 001BECC0 [21] / [22] (+0x34 60 HP):
    # the 'shoot' aim with the handgun at the nearest; struck to 0 it takes state 2 and starts its emitter
    # 001C1500 / 001C1570 (FINISH_LINE section 15), then closes (state 3)
    # (the card's control stands on the platform at y 56 (z 335..380); the platform's edge hides the fountain from
    # there, so the route drops off its south edge to the floor at y 15 first)
    'fc_k12_a04c_fountain': dict(dir='fincaps', card='a04c_00', pad='policy', policy='route', play=2400,
                                 kind=0x001BECC0, records=(21, 22), kinds='1becc0', delay=3, wait=0, shift=0,
                                 route=[('control',), ('walk', 334.0, 338.0, 2.0), ('walk', 334.0, 326.0, 2.0),
                                        ('walk', 350.0, 330.0, 2.0), ('shoot', 21, 900), ('shoot', 22, 900),
                                        ('idle', 3000)]),
    # lane FIN-CAPS round 2 (the card-start class): K12's route with the bugs [11] / [12] read whole (+0..+0x100)
    'fc_k12s_bugs': dict(dir='fincaps', card='a04c_00', pad='policy', policy='route', play=400,
                         kind=0x001BECC0, records=(11, 12, 21), kinds='12a5d0,1becc0', span=(0, 0x100),
                         delay=3, wait=0, shift=0,
                         route=[('control',), ('walk', 334.0, 338.0, 2.0), ('walk', 334.0, 326.0, 2.0),
                                ('walk', 350.0, 330.0, 2.0), ('shoot', 21, 900), ('idle', 3000)]),
}


class _Jobs(dict):
    """Lane FIN-CAPS round 18: bp_<beat> jobs are made on demand from the beat (tools/beat_card_proof.py): the
    original LOADs the beat's own card and plays the pad the port's beat run sent."""
    def __missing__(self, key):
        if key.startswith('bp_'):
            import beat_card_proof
            return beat_card_proof.job_spec(key[3:])
        raise KeyError(key)


JOBS = _Jobs(JOBS)

# lane FIN-CAPS round 4, K4 / K5: the sights. R2 (0x0200) held: the scope / the unit's sight (001999C0's arms: D_00810CA4
# 0 the DELTA auto sight, 1 the interceptor unit, 2 the missile launcher, else D_00810CA7 8 the zoom scope, 9 the night
# vision scope); L1 (0x0400) / L2 (0x0100) under it (the zoom word D_00810248); three shots; then R1 with L1 / L2 and two
# shots. The cards: the AREA16 sight_* start points (constructed over g66's bed, each start.json lists its bytes) and
# tools/finc_arsenal.py's x_<unit>_g50 (AREA01 sub 1) / x_<unit>_g49 (AREA11 entry 3, K5)
R2, L1, L2 = 0x0200, 0x0400, 0x0100
SIGHT_ROUTE = ([('control',), ('idle', 60), ('press', R2, 40), ('press', R2 | L1, 60), ('press', R2, 20),
                ('press', R2 | L2, 90), ('press', R2, 20)] + [('press', R2 | CIRCLE, 2), ('press', R2, 14)] * 3
               + [('idle', 30), ('press', R1, 40), ('press', R1 | L1, 60), ('press', R1 | L2, 60)]
               + [('press', R1 | CIRCLE, 2), ('press', R1, 14)] * 2 + [('idle', 900)])
for _card in ('sight_zoom', 'sight_night', 'sight_delta', 'sight_interceptor', 'sight_missile', 'x_gl1_g50', 'x_gl2_g50',
              'x_delta_g50', 'x_icpt_g50', 'x_gl1_g49', 'x_icpt_g49', 'x_missile_g49'):
    JOBS['fc_k4s_' + _card] = dict(dir='fincaps', card=_card, pad='policy', policy='route', play=900, records=(),
                                   kinds='0', wait=0, delay=3, shift=0, route=SIGHT_ROUTE)
# lane FIN-SWEEP round 11, K4: the sights' pixels. The same route, cut after the first R2 shots, under the software
# renderer with the GS memory and the GIF stream (gsdump) at three frames from control: F 100 (the scope stance steady,
# camera state 2), F 170 (after the L1 zoom), F 297 (the first R2 + CIRCLE shot's frame)
for _card in ('sight_night', 'sight_delta', 'sight_interceptor', 'sight_missile'):
    JOBS['fc_k4g_' + _card] = dict(dir='fincaps', card=_card, pad='policy', policy='route', play=340, records=(),
                                   kinds='0', wait=0, delay=3, shift=0, route=SIGHT_ROUTE, gs=(100, 170, 297),
                                   gsdump=True)
# lane FIN-SWEEP round 12, K4: the three whose LOAD GAME ended one tick before the missile card's (so on the other frame
# index D_00810E80 than the port's): the same jobs with two more idle ticks on the card screen (card_idle 62). The load's
# end is quantized by its disc reads: one more tick (61) is absorbed (control on the same tick), two end it three ticks
# later, on the port's index (scouts of section 68)
for _card in ('sight_night', 'sight_delta', 'sight_interceptor'):
    JOBS['fc_k4h_' + _card] = dict(JOBS['fc_k4g_' + _card], card_idle=62)
# lane FIN-CAPS round 13, K4: night vision in a dark room. The constructed card x_night_a08 (tools/build_start_saves.py:
# the lift's arrival into AREA08 sub 0, whose fog record starts at 0 and is black at 300, with item 0x09 and CA7 = 9);
# the same route and GS stops. `card_idle` is the scouted value that ends the load on the port's frame index
JOBS['fc_k4n_x_night_a08'] = dict(JOBS['fc_k4g_sight_night'], card='x_night_a08_00')   # (captured as x_night_a08:
# the same card bytes; the port names a constructed card x_<tag>_<base point>)
# (fc_k4n: the arrival's scripted walk-in (+4 4) holds the player to +190, so rows 100 / 170 are the arrival scene, and
# the load ended on the other frame index than the port's; equal for 300 ticks, ~1,000 pixels at r297.) Again with
# card_idle 62 (section 68's move onto the port's index) and the route 160 ticks later (the stance from control)
JOBS['fc_k4p_x_night_a08_00'] = dict(JOBS['fc_k4g_sight_night'], card='x_night_a08_00', card_idle=62, play=500,
                                     route=[('control',), ('idle', 220)] + SIGHT_ROUTE[2:], gs=(260, 330, 457))


# lane FIN-CAPS round 14, K16 (the haze's pixel proof with the camera on [58]): fc_l15b_g47_haze_face's run (card g47,
# the heal writes, the face toward the disc centre at +6410) with card_idle 62, so the LOAD GAME ends on the port's frame
# index (section 68), under the software renderer (the `gs` stops), the GIF stream at the three haze frames
JOBS['fc_k16b_g47_haze_face'] = dict(JOBS['fc_l15b_g47_haze_face'], card_idle=62)


# lane FIN-CAPS round 2: constructed captures. A job's `pokes` [(frame from control, field, value)] and `heal`
# (first, every, value: health and the record's +0x220 rewritten) write the original's memory before that frame's
# step; tools/find_compare.py gives the port the same writes (tools/finb_poke.patch's FINB_POKES, a private build)
# at the matching frame end. The poke only places the player; the code under test runs unmodified.
class _PokeFields(dict):
    """Lane FIN-CAPS round 12 (K20): besides the named fields, r<index>_<offset> (hex) is a pool record's float (the
    original's record at D_007A5640 + index * 0x2F0 + offset; the poke build's prf_<index>_<offset>, written through the
    port's actor view)."""
    def __missing__(self, key):
        if key.startswith('r') and '_' in key:
            ix, off = (int(v, 16) for v in key[1:].split('_'))
            return (POOL + ix * REC + off, '<f', f'prf_{ix:x}_{off:x}')
        raise KeyError(key)


POKE_FIELDS = _PokeFields({'health': (0x00810858, '<f', 'health'), 'vit': (P + 0x220, '<f', 'recf_220'),
               'infection': (0x0081085C, '<f', 'infection'),
               # the position: the record's +0xA0 / +0xB0 copies on the original (FIN-B's height pokes), g.pos in the port
               'posx': (P + 0xA0, '<f', 'posx'), 'posy': (P + 0xA4, '<f', 'posy'), 'posz': (P + 0xA8, '<f', 'posz'),
               'pos2x': (P + 0xB0, '<f', None), 'pos2y': (P + 0xB4, '<f', None), 'pos2z': (P + 0xB8, '<f', None),
               # lane FIN-CAPS round 8 (K3): booster B's count D_00810C86 (= D_00810C64[0x22]; the poke build's item_22)
               'boosterb': (0x00810C86, '<B', 'item_22'),
               # lane FIN-CAPS round 17 (K7): the player's pending health / infection damage +0x224 / +0x22C (a hit
               # the next damage stage takes; the poke build's pend_hp / pend_inf = g.pd_pend_hp / g.pd_pend_inf)
               'pendhp': (P + 0x224, '<f', 'pend_hp'), 'pendinf': (P + 0x22C, '<f', 'pend_inf'),
               # lane FIN-CAPS round 11 (K13): the area lock bytes D_00810841 + area (the poke build's prog_<address>)
               **{f'lock{a:x}': (a, '<B', f'prog_{a:x}') for a in range(0x00810841, 0x00810858)},
               # lane FIN-CAPS round 12 (K13): a story flag / counter byte D_00810758..D_00810840 (flags at D_00810758 + n,
               # counters at D_008107D8 + n), the poke build's prog_<address>
               **{f'b{a:x}': (a, '<B', f'prog_{a:x}') for a in range(0x00810758, 0x00810841)}})


def job_pokes(spec):
    out = list(spec.get('pokes', ()))
    if spec.get('place'):     # (frame, x, y, z): the player put there (both copies)
        f, x, y, z = spec['place']
        out += [(f, 'posx', x), (f, 'posy', y), (f, 'posz', z), (f, 'pos2x', x), (f, 'pos2y', y), (f, 'pos2z', z)]
    if spec.get('heal'):
        first, every, value = spec['heal']
        for f in range(first, spec['play'], every):
            out += [(f, 'health', value), (f, 'vit', value)]
    return out


def f3(s, a):
    return struct.unpack('<3f', s.read(a, 12))


def stick_toward(s, bearing):
    """The stick row for a planar bearing (degrees, atan2(dx, dz)): camera-relative (flyer_capture)."""
    ex, _, ez = f3(s, 0x008105D0)
    tx, _, tz = f3(s, 0x008105E0)
    cam = math.degrees(math.atan2(tx - ex, tz - ez))
    b = math.radians(bearing - cam)
    return (max(0, min(255, round(128 - 127 * math.sin(b)))), max(0, min(255, round(128 - 127 * math.cos(b)))))


class Flee:
    def __init__(self, spec):
        self.spec, self.events, self.last, self.fleeing = spec, [], {}, False

    def row(self, s, k):
        px, _, pz = f3(s, 0x00810350)
        gait = s.read(GAIT, 4)[0]
        best = None
        for i in self.spec['records']:
            a = POOL + i * REC
            h = s.read(a, 8)
            x, _, z = f3(s, a + 0xB0)
            d = math.hypot(x - px, z - pz)
            key = (h[0], h[4], h[5])
            if self.last.get(i) != key:
                self.last[i] = key
                self.events.append((k, i, h[4], h[5], round(d, 1), gait))
                print(f'  frame {k}: [{i}] +0 {h[0]} +4 {h[4]} +5 {h[5]} dist {d:.1f} gait {gait}', flush=True)
            if h[0] and h[4] == 1 and (best is None or d < best[0]):
                best = (d, i, x, z)
        if self.last.get('gait') != gait:
            self.last['gait'] = gait
            print(f'  frame {k}: gait {gait}', flush=True)
        if best is None:
            return (0, 128, 128)
        # hysteresis: run from `near` until `far` (then stand: the beast comes back in behaviour 2)
        if self.fleeing and best[0] > self.spec.get('far', 1e9):
            self.fleeing = False
        if not self.fleeing and best[0] > self.spec['near']:
            return (0, 128, 128)
        self.fleeing = True
        lx, ly = stick_toward(s, math.degrees(math.atan2(px - best[2], pz - best[3])))
        if best[0] > self.spec.get('burst', 1e9):    # 'creep': walk away slowly until the beast is close
            m = self.spec.get('creep', 1.0)
            lx, ly = round(128 + (lx - 128) * m), round(128 + (ly - 128) * m)
        return (0, lx, ly)


class Aside:
    """Lane LASTSTATES (K17: the heavy beast's jump aside 00144C20, behaviour 7). 001429D0 (behaviour 2, the
    stalk, step 2) takes it when the beast is within 15 units (planar, its +0x1F0 +0x5C), the player inside its
    45-degree front cone, the gait byte 3 and the player's heading within 45 degrees of the beast's. Within 20
    units the stalking beast no longer turns, so the player must be ahead of it on its heading when it closes in,
    and must already be moving (gait 0 within 15 .. 27 makes it charge, step 4). The policy: stand until a beast
    stalks (+5 2) within `near`; then walk away from it with a part stick `creep` (it turns toward the player
    while 20 or more away, so he stays in its cone) and, within 20, along its heading +0xC4 (the geometry kept
    while it closes in); within `burst`, a full stick along its heading (gait 3 about 15 ticks later). With `tap`:
    the part stick only `tap` ticks (the player turns his back to it), then stand until it is within `go`."""

    def __init__(self, spec):
        self.spec, self.events, self.last, self.target, self.mode = spec, [], {}, None, 'stand'

    def row(self, s, k):
        px, _, pz = f3(s, 0x00810350)
        ph = s.read(P, 8)
        gait = s.read(GAIT, 4)[0]
        if self.last.get('p') != (ph[4], ph[5], gait):
            self.last['p'] = (ph[4], ph[5], gait)
            self.events.append((k, 'p', ph[4], ph[5], gait))
            print(f'  frame {k}: player +4 {ph[4]} +5 {ph[5]} gait {gait} ({px:.1f}, {pz:.1f})', flush=True)
        recs = {}
        for i in self.spec['records']:
            a = POOL + i * REC
            h = s.read(a, 8)
            x, _, z = f3(s, a + 0xB0)
            d = math.hypot(x - px, z - pz)
            yw = struct.unpack('<f', s.read(a + 0xC4, 4))[0]
            recs[i] = (h, d, yw)
            key = (h[0], h[4], h[5], h[6])
            if self.last.get(i) != key:
                self.last[i] = key
                self.events.append((k, i, h[0], h[4], h[5], h[6], round(d, 1)))
                print(f'  frame {k}: [{i}] +0 {h[0]} +4 {h[4]} +5 {h[5]} +6 {h[6]} dist {d:.1f}', flush=True)
        if ph[4] != 1:
            return (0, 128, 128)
        if self.target is None:
            for i, (h, d, yw) in recs.items():
                if h[0] and h[4] == 1 and h[5] == 2 and d <= self.spec['near']:
                    self.target, self.mode = i, 'creep'
                    self.events.append((k, 'target', i, round(d, 1)))
                    print(f'  frame {k}: stalked by [{i}] at {d:.1f}', flush=True)
                    break
            if self.target is None:
                return (0, 128, 128)
        h, d, yw = recs[self.target]
        if not h[0] or h[4] != 1 or h[5] != 2:
            if self.mode != 'done':
                self.events.append((k, 'leaves', self.target, h[5]))
                print(f'  frame {k}: [{self.target}] leaves the stalk (+5 {h[5]})', flush=True)
            self.mode = 'done'
            return (0, 128, 128)
        if self.mode == 'creep' and self.spec.get('tap'):      # face away first (a short part stick), then stand
            self.n = getattr(self, 'n', 0) + 1                  # until the beast is within `go` (the player facing
            if self.n > self.spec['tap'] and d > self.spec['go']:   # away: 001429D0's 35 .. 40 test keeps the stalk)
                return (0, 128, 128)
        if self.mode == 'creep' and not self.spec.get('overtake') and d <= self.spec['burst']:
            self.mode = 'run'
            self.events.append((k, 'run', round(d, 1)))
            print(f'  frame {k}: run at {d:.1f}', flush=True)
        a = POOL + self.target * REC
        x, _, z = f3(s, a + 0xB0)
        if self.spec.get('orbit') and self.mode in ('creep', 'run'):
            # 'orbit': run (full stick) round the stalking beast at about `orbit` units (outside its cone it tests
            # nothing) until behind it (bearing more than 150 degrees off its heading), then to its tail (`back` along
            # its heading, `lane` across) and on along its heading in that lane: the player (gait 3, faster than the
            # stalk) overtakes it and enters its 45-degree cone within 15 units, his heading its heading
            fx, fz = math.sin(yw), math.cos(yw)
            al, sd = (px - x) * fx + (pz - z) * fz, (px - x) * fz - (pz - z) * fx
            phi = math.degrees(math.atan2(sd, al))
            ph_ = getattr(self, 'ph', 'orbit')
            if not hasattr(self, 'sgn'):
                self.sgn = 1.0 if sd >= 0 else -1.0
            if ph_ == 'orbit' and abs(phi) > 150.0:
                ph_ = 'tail'
            if ph_ == 'tail' and al > self.spec['back'] - 1.0 and abs(sd - self.sgn * self.spec['lane']) < 3.0:
                ph_ = 'pass'
            if ph_ != getattr(self, 'ph', 'orbit'):
                self.events.append((k, ph_, round(al, 1), round(sd, 1)))
                print(f'  frame {k}: {ph_} (along {al:.1f}, side {sd:.1f}, d {d:.1f})', flush=True)
            self.ph = ph_
            if ph_ == 'orbit':
                tang = math.atan2(px - x, pz - z) + self.sgn * math.pi / 2     # bearing from it, turned toward its back
                rad = self.spec['orbit'] if abs(phi) > self.spec.get('wide_phi', 60.0) else self.spec.get('wide', 46.0)
                cap = self.spec.get('cap', 0.6) if rad != self.spec['orbit'] else 0.6
                corr = max(-cap, min(0.6, (d - rad) * 0.08))       # (outside 40 while inside its cone: its 35 .. 40 test)
                brg = math.degrees(tang + self.sgn * corr)                     # tilted in when farther than `orbit`
            else:
                ta = self.spec['back'] if ph_ == 'tail' else al + 25.0
                ts = self.sgn * self.spec['lane']
                brg = math.degrees(math.atan2(x + ta * fx + ts * fz - px, z + ta * fz - ts * fx - pz))
            return (0,) + stick_toward(s, brg)
        if self.spec.get('zig') and self.mode in ('creep', 'run') and (d <= self.spec['go'] or hasattr(self, 'zh')):
            # 'zig': from `go` a part stick (a walk, the stalk's own pace) zig-zagging `zig` degrees either side of the
            # beast's heading (frozen at `go`; within 20 it does not turn), switching sides at `amp` across its line,
            # so it closes in at about pace * (1 - cos zig); within `burst` a full stick along its heading
            if not hasattr(self, 'zh'):
                self.zh, self.zx, self.zz, self.zs = yw, x, z, 1.0
                self.events.append((k, 'zig', round(d, 1)))
                print(f'  frame {k}: zig-zag from {d:.1f}', flush=True)
            fx, fz = math.sin(self.zh), math.cos(self.zh)
            sd = (px - self.zx) * fz - (pz - self.zz) * fx
            if self.mode == 'creep' and d <= self.spec['burst']:
                self.mode = 'run'
                self.events.append((k, 'run', round(d, 1), round(sd, 1)))
                print(f'  frame {k}: run at {d:.1f} (side {sd:.1f})', flush=True)
            if self.mode == 'run':
                return (0,) + stick_toward(s, math.degrees(self.zh))
            if sd * self.zs >= self.spec['amp']:
                self.zs = -self.zs
            lx, ly = stick_toward(s, math.degrees(self.zh) + self.zs * self.spec['zig'])
            m = self.spec['creep']
            return (0, round(128 + (lx - 128) * m), round(128 + (ly - 128) * m))
        if self.spec.get('circle') and self.mode in ('creep', 'run') and (d <= self.spec['go'] or self.mode == 'run'):
            # 'circle': from `go` a full stick turning `circle` degrees a tick from the beast's heading then (a loop of
            # radius about 2.9 * 360 / (2 pi circle) in front of it, the gait byte at 3 from about 15 ticks on): the
            # player's heading passes within 45 degrees of the beast's each loop while it closes in from ahead
            if self.mode == 'creep':
                self.mode, self.h0, self.t0 = 'run', math.degrees(yw), k
                self.events.append((k, 'circle', round(d, 1)))
                print(f'  frame {k}: circling from {d:.1f}', flush=True)
            return (0,) + stick_toward(s, self.h0 + self.spec['circle'] * (k - self.t0))
        if self.spec.get('overtake') and d <= self.spec.get('go', 1e9):
            self.going = True
        if self.spec.get('overtake') and getattr(self, 'going', False) and self.mode in ('creep', 'run'):
            # 'overtake': from `go` a full stick around the beast to a point behind it (`back` along its heading, `side`
            # across), then along its heading in a lane `lane` across: the player (gait 3, faster than the stalk) passes
            # it and runs on ahead of it, in its cone, his heading its heading (it does not turn within 20)
            fx, fz = math.sin(yw), math.cos(yw)
            al, sd = (px - x) * fx + (pz - z) * fz, (px - x) * fz - (pz - z) * fx
            if not hasattr(self, 'sgn'):
                self.sgn = 1.0 if sd >= 0 else -1.0
            if self.mode == 'creep' and al < self.spec['back'] + 2.0 and abs(sd) < abs(self.spec['side']) + 3.0:
                self.mode = 'run'
                self.events.append((k, 'behind', round(al, 1), round(sd, 1)))
                print(f'  frame {k}: behind it (along {al:.1f}, side {sd:.1f})', flush=True)
            if self.mode == 'creep':
                ta, ts = self.spec['back'], self.sgn * self.spec['side']
            else:
                ta, ts = al + 30.0, self.sgn * self.spec['lane']
            tx, tz = x + ta * fx + ts * fz, z + ta * fz - ts * fx
            return (0,) + stick_toward(s, math.degrees(math.atan2(tx - px, tz - pz)))
        brg = math.degrees(yw) if d < 20.0 or self.mode == 'run' else math.degrees(math.atan2(px - x, pz - z))
        lx, ly = stick_toward(s, brg)
        if self.mode == 'creep':
            m = self.spec['creep']
            lx, ly = round(128 + (lx - 128) * m), round(128 + (ly - 128) * m)
        return (0, lx, ly)


class Shoot(fl.Dodge):
    """flyer_capture's 'kill' aim at the job's records, with the SQUARE prelude for a LOWER unit."""

    def __init__(self, spec):
        spec = dict(spec, policy='kill')
        super().__init__(spec)
        self.sq = 0

    def row(self, s, k):
        was = self.r1
        ammo = tuple(s.read(0x00810CA4, 8))
        if ammo != getattr(self, 'ammo', None):
            self.ammo = ammo
            print(f'  frame {k}: CA4..CAB {bytes(ammo).hex()}', flush=True)
        b, lx, ly = super().row(s, k)
        if not self.spec.get('square'):
            return (b, lx, ly)
        if (b & R1) and not was:
            self.sq = 50                 # R1 alone 20 ticks (the draw), then R1 + SQUARE 30 ticks
        if self.sq and (b & R1):
            self.sq -= 1
            return (R1 | SQUARE, 128, 128) if self.sq < 30 else (R1, 128, 128)
        return (b, lx, ly)


class Focus(fl.Dodge):
    """flyer_capture's 'kill' aim held on ONE record until it dies: the 'kill' policy re-targets whenever
    its flyer flinches (+4 2) or leaves the 150-unit range, which spread fl_a19c02_kill's six hits over
    three flyers (40 HP at 5 a hit: eight are needed on one)."""

    def __init__(self, spec):
        spec = dict(spec, policy='kill')
        super().__init__(spec)
        self.all, self.focus = tuple(spec['records']), None

    def row(self, s, k):
        if self.focus is not None:
            h = s.read(POOL + self.focus * REC, 8)
            if not h[0] or h[4] not in (1, 2):
                print(f'  frame {k}: focus [{self.focus}] ends: +0 {h[0]} +4 {h[4]} +5 {h[5]}', flush=True)
                self.events.append((k, self.focus, 'end', h[0], h[4], h[5]))
                self.focus = None
        self.spec['records'] = (self.focus,) if self.focus is not None else self.all
        try:
            r = super().row(s, k)
        finally:
            self.spec['records'] = self.all
        if self.focus is None and self.target is not None:
            self.focus = self.target
            print(f'  frame {k}: focus on [{self.focus}]', flush=True)
        return r


class Approach:
    """Lane CREATURES2: walk (full stick, camera-relative) to the nearest live record of the job until it is
    within `stop` units, then stand; the pad is neutral while the player is not in control (+4 != 1:
    grabbed, hit, down). Logs each record's +0 / +4 / +5 / +6 and the player's +4 / +5 changes."""

    def __init__(self, spec):
        self.spec, self.events, self.last = spec, [], {}

    def row(self, s, k):
        px, _, pz = f3(s, 0x00810350)
        ph = s.read(P, 8)
        if self.last.get('p') != (ph[4], ph[5]):
            self.last['p'] = (ph[4], ph[5])
            self.events.append((k, 'p', ph[4], ph[5]))
            print(f'  frame {k}: player +4 {ph[4]} +5 {ph[5]}', flush=True)
        best = None
        for i in self.spec['records']:
            a = POOL + i * REC
            h = s.read(a, 8)
            x, _, z = f3(s, a + 0xB0)
            d = math.hypot(x - px, z - pz)
            key = (h[0], h[4], h[5], h[6])
            if self.last.get(i) != key:
                self.last[i] = key
                self.events.append((k, i, h[0], h[4], h[5], h[6], round(d, 1)))
                print(f'  frame {k}: [{i}] +0 {h[0]} +4 {h[4]} +5 {h[5]} +6 {h[6]} dist {d:.1f}', flush=True)
            if h[0] and h[4] == 1 and (best is None or d < best[0]):
                best = (d, i, x, z, struct.unpack('<f', s.read(a + 0xC4, 4))[0], h[5])
            if os.environ.get('CREATURES_DEBUG') and h[5] == 7 and h[6] == 2:
                yw = struct.unpack('<f', s.read(a + 0xC4, 4))[0]
                lx_ = (px - x) * math.cos(yw) - (pz - z) * math.sin(yw)
                lz_ = (px - x) * math.sin(yw) + (pz - z) * math.cos(yw)
                print(f'  frame {k}: grab check [{i}] local ({lx_:.2f}, {lz_:.2f}) +0x20E '
                      f'{s.read(P + 0x20C, 4)[2:].hex()} +0x236 {s.read(P + 0x234, 4)[2]:02x} '
                      f'e+0x58 {s.read(a + 0x1F0 + 0x58, 4)[:2].hex()} '
                      f'360 {[round(v, 1) for v in f3(s, 0x00810360)]}', flush=True)
        if self.spec.get('mash') and ph[4] == 2 and ph[5] == 0xD:   # held: CROSS / CIRCLE every 3 ticks
            return (0x4000 if (k // 3) % 2 == 0 else 0x2000, 128, 128)
        if k < self.spec.get('wait', 0) or best is None or ph[4] != 1:
            return (0, 128, 128)
        tx, tz = best[2], best[3]
        if self.spec.get('front'):
            # its local point (side, front): forward (sin, cos) of its heading +0xC4 (atan2(dx, dz) as the
            # player's), side (cos, -sin); the grab's reach quad 0x244F90 is local x -2.75 .. 5.75, z -2 .. 18
            f, sd, yw = self.spec['front'], self.spec.get('side', 0.0), best[4]
            tx += f * math.sin(yw) + sd * math.cos(yw)
            tz += f * math.cos(yw) - sd * math.sin(yw)
            if math.hypot(tx - px, tz - pz) <= self.spec['stop']:
                return (0, 128, 128)
        elif best[0] <= self.spec['stop']:
            return (0, 128, 128)
        lx, ly = stick_toward(s, math.degrees(math.atan2(tx - px, tz - pz)))
        return (0, lx, ly)


class Route:
    """Lane CREATURES2: a closed-loop walk through the job's `route` steps, then stand:
    ('go', x, z, tol) full stick toward the point until within tol; ('face', bearing) the stick toward a
    planar bearing (degrees, atan2(dx, dz)) until the player's +0xC4 is within 6 degrees, then neutral;
    ('press', buttons, n) n ticks; ('idle', n); ('control',) neutral until the player's +4 is 1 and
    0x70003B8D is 0 again; ('spawn', n) neutral until a record whose behaviour word +0x10 is the job's
    `kind` exists (a pool scan every 30 ticks; at most n ticks). Lane BOSSES: ('walk', x, z, tol[, part]) as
    'go' with a knockback or a scene waited out; ('skip', n) n ticks after the player's action byte is 0x41
    (a scene), START (the intro skip); ('climb', bearing) Cross until a ledge climb starts, the stick toward
    the bearing while hanging, until control; ('chase', record, dist) walk toward the record while it is
    farther than dist (the last step); ('shoot', record, n) the 'kill' aim at one record until it breaks; ('unstick', x, z, tol) as 'walk', the stick released 40 ticks when stuck. Logs the player's +4 / +5, the job's
    records' +0 / +4 / +5 / +6 and the spawned record's index."""

    def __init__(self, spec):
        self.spec, self.events, self.last, self.i, self.n, self.found = spec, [], {}, 0, 0, None

    def scan(self, s, k):
        raw = s.read(POOL, 0x100 * REC)
        for j in range(0x100):
            if raw[j * REC] and struct.unpack_from('<I', raw, j * REC + 0x10)[0] == self.spec['kind']:
                self.found = j
                self.events.append((k, 'spawn', j))
                print(f'  frame {k}: record [{j}] has behaviour {self.spec["kind"]:08x}', flush=True)
                return

    def row(self, s, k):
        px, py, pz = f3(s, 0x00810350)
        ph = s.read(P, 8)
        if self.last.get('p') != (ph[4], ph[5]):
            self.last['p'] = (ph[4], ph[5])
            self.events.append((k, 'p', ph[4], ph[5], round(px, 1), round(py, 1), round(pz, 1)))
            print(f'  frame {k}: player +4 {ph[4]} +5 {ph[5]} at ({px:.1f}, {py:.1f}, {pz:.1f})', flush=True)
        if self.spec.get('poolscan') and k % self.spec['poolscan'][1] == 0:   # lane FIN-CAPS round 7 (scouting): every
            raw = s.read(POOL, 0x100 * REC)      # live record within poolscan[0] units of the player, with its behaviour
            for j in range(0x100):
                if raw[j * REC]:
                    q = struct.unpack_from('<3f', raw, j * REC + 0xB0)
                    if math.hypot(q[0] - px, q[2] - pz) <= self.spec['poolscan'][0]:
                        print(f'  frame {k}: pool [{j}] behaviour {struct.unpack_from("<I", raw, j * REC + 0x10)[0]:08x} '
                              f'+4 {raw[j * REC + 4]} +5 {raw[j * REC + 5]} at ({q[0]:.1f}, {q[1]:.1f}, {q[2]:.1f})',
                              flush=True)
        if self.spec.get('watch') and k % 300 == 0:     # lane BOSSES: log records of these behaviours too
            raw = s.read(POOL, 0x100 * REC)
            self.watched = [j for j in range(0x100) if raw[j * REC] and
                            struct.unpack_from('<I', raw, j * REC + 0x10)[0] in self.spec['watch']]
        for i in tuple(self.spec.get('records', ())) + ((self.found,) if self.found is not None else ()) + \
                tuple(getattr(self, 'watched', ())):
            h = s.read(POOL + i * REC, 8)
            key = (h[0], h[4], h[5], h[6])
            if self.last.get(i) != key:
                self.last[i] = key
                self.events.append((k, i, h[0], h[4], h[5], h[6]))
                print(f'  frame {k}: [{i}] +0 {h[0]} +4 {h[4]} +5 {h[5]} +6 {h[6]}', flush=True)
        for a in self.spec.get('watchb', ()):   # lane FIN-CAPS round 8: bytes logged on change (address)
            v = s.read(a & ~3, 4)[a & 3]   # the session reads aligned words
            if self.last.get(('b', a)) != v:
                self.last[('b', a)] = v
                self.events.append((k, 'b', hex(a), v))
                print(f'  frame {k}: byte {a:08x} = {v:#x}', flush=True)
        for a in self.spec.get('watchw', ()) or [int(x, 16) for x in os.environ.get('CREATURES_WATCHW', '').split(',') if x]:
            v = s.read(a & ~3, 4).hex()   # lane FIN-CAPS round 9: aligned words logged on change (CREATURES_WATCHW=<hex>,..)
            if self.last.get(('w', a)) != v:
                self.last[('w', a)] = v
                self.events.append((k, 'w', hex(a & ~3), v))
        # lane FIN-CAPS round 13 (K7): placed-object collision cells by uid, logged on change: the cell list's pointer
        # 0x70003250, the uid's word at +4 + 4 * uid (low 30 bits: the cell's offset), its world AABB (6 floats), and
        # the position +0xB0 (to 10 units) of the pool record whose +0xE high byte is that uid
        for uid in self.spec.get('cells', ()):
            base = struct.unpack('<I', s.read(0x70003250, 4))[0]
            w = struct.unpack('<I', s.read(base + 4 + 4 * uid, 4))[0]
            bb = struct.unpack('<6f', s.read(base + (w & 0x3FFFFFFF), 24)) if w & 0x3FFFFFFF else ()
            if ('cellrec', uid) not in self.last:
                raw = s.read(POOL, 0x100 * REC)
                self.last[('cellrec', uid)] = next((j for j in range(0x100) if raw[j * REC] and   # 001A2370's uid:
                                                    raw[j * REC + 0xF] == uid), None)              # +0xE's high byte
            j = self.last[('cellrec', uid)]
            q = f3(s, POOL + j * REC + 0xB0) if j is not None else ()
            key = (hex(w), tuple(round(v, 2) for v in bb), tuple(round(v / 10) for v in q))
            if self.last.get(('cell', uid)) != key:
                self.last[('cell', uid)] = key
                self.events.append((k, 'cell', uid, hex(w), [round(v, 3) for v in bb], j, [round(v, 3) for v in q]))
        if self.spec.get('track'):   # lane FIN-CAPS round 13 (K7): (behaviours, byte offset, value): the live records
            beh, off, val = self.spec['track']   # of those behaviours with that byte (AREA02's car: 0x824020, +0xD 7),
            raw = s.read(POOL, 0x100 * REC)      # their position, yaw +0xC4 and 001A2370's uid (+0xE's high byte), and
            base = struct.unpack('<I', s.read(0x70003250, 4))[0]   # that uid's hull bounds, logged on change
            for j in range(0x100):
                if raw[j * REC] and struct.unpack_from('<I', raw, j * REC + 0x10)[0] in beh and raw[j * REC + off] == val:
                    uid = raw[j * REC + 0xF]
                    q = struct.unpack_from('<3f', raw, j * REC + 0xB0)
                    yaw = struct.unpack_from('<f', raw, j * REC + 0xC4)[0]
                    bb = ()
                    if uid != 0xFF:
                        w = struct.unpack('<I', s.read(base + 4 + 4 * uid, 4))[0]
                        bb = struct.unpack('<6f', s.read(base + w, 24)) if w else ()
                    key = (j, uid, tuple(round(v, 1) for v in q), round(yaw, 3), tuple(round(v, 1) for v in bb))
                    if self.last.get(('track', j)) != key:
                        self.last[('track', j)] = key
                        self.events.append((k, 'track', j, uid, [round(v, 3) for v in q], round(yaw, 4),
                                            [round(v, 3) for v in bb]))
        steps = self.spec['route']
        while self.i < len(steps):
            st = steps[self.i]
            if st[0] == 'doorat':        # lane FIN-CAPS round 5 (K13): ('doorat', x, z, dist, n): the 'door' step on the
                key = (self.i, st[1], st[2])  # live door record (behaviour +0x10 001BC350 / 001BB860) nearest (x, z): the
                if getattr(self, 'doorat', {}).get(key) is None:   # world graph's position, no pool index needed
                    raw = s.read(POOL, 0x100 * REC)            # (round 12: an optional 6th item lists other behaviours,
                    behs = st[5] if len(st) > 5 else (0x001BC350, 0x001BB860)   # the overlay doors and the lifts)
                    best = min((math.hypot(struct.unpack_from('<f', raw, j * REC + 0xB0)[0] - st[1],
                                           struct.unpack_from('<f', raw, j * REC + 0xB8)[0] - st[2]), j)
                               for j in range(0x100) if raw[j * REC] and
                               struct.unpack_from('<I', raw, j * REC + 0x10)[0] in behs)
                    self.doorat = getattr(self, 'doorat', {})
                    self.doorat[key] = best[1]
                    print(f'  frame {k}: door at ({st[1]}, {st[2]}) is pool [{best[1]}] ({best[0]:.1f} away)', flush=True)
                st = ('door', self.doorat[key], st[3], st[4], len(st) > 6 and st[6])
            if st[0] == 'shootat':       # lane FIN-CAPS round 11 (K13's seals): ('shootat', x, z, behaviour, n): the 'shoot'
                key = (self.i, st[1], st[2])  # step on the live record of that behaviour (+0x10) nearest (x, z) (the world
                if getattr(self, 'shootat', {}).get(key) is None:   # graph's lock writer position; a seal 001581A0 takes
                    raw = s.read(POOL, 0x100 * REC)                 # +4 2 when hit, which ends the step)
                    best = min((math.hypot(struct.unpack_from('<f', raw, j * REC + 0xB0)[0] - st[1],
                                           struct.unpack_from('<f', raw, j * REC + 0xB8)[0] - st[2]), j)
                               for j in range(0x100) if raw[j * REC] and
                               struct.unpack_from('<I', raw, j * REC + 0x10)[0] == st[3])
                    self.shootat = getattr(self, 'shootat', {})
                    self.shootat[key] = best[1]
                    print(f'  frame {k}: behaviour {st[3]:08x} at ({st[1]}, {st[2]}) is pool [{best[1]}] '
                          f'({best[0]:.1f} away)', flush=True)
                st = ('shoot', self.shootat[key], st[4])
            if st[0] == 'gunat':         # lane FIN-CAPS round 14 (K5): ('gunat', x, y, z, button, n[, every]): aim at a
                self.n += 1              # fixed point (the security gun on AREA11's return visit: no +4 1, so not
                if self.n > st[5]:       # 'shoot'): the body turned toward it (the stick, camera-relative), R1 20 ticks,
                    self.events.append((k, 'gunat end', self.n))   # then the 'kill' aim's yaw / pitch steer under R1
                    print(f'  frame {k}: gunat ends after {self.n}', flush=True)   # with `button` 2 ticks of every
                    self.i, self.n, self.gph = self.i + 1, 0, None                  # `every` (16) on target, or after
                    return (0, 128, 128)                                            # 150 aiming ticks whatever the
                if ph[4] != 1 or s.read(0x70003B8C, 4)[1] != 0:                     # error: CIRCLE the main gun,
                    return (0, 128, 128)                                            # SQUARE the fitted unit's
                tx, ty, tz = st[1], st[2], st[3]                                    # sub-weapon (fc_k5b: R1 + SQUARE
                bearing = math.degrees(math.atan2(tx - px, tz - pz))                # fires it)
                yaw = math.degrees(struct.unpack('<f', s.read(P + 0xC4, 4))[0])
                if getattr(self, 'gph', None) is None:
                    if abs(fl.wrap(bearing - yaw)) > 6.0:
                        return (0,) + stick_toward(s, bearing)
                    self.gph, self.gt = 'r1', 0
                self.gt += 1
                if self.gph == 'rest':           # after each shot: R1 let go 40 ticks, then turn, R1 and aim again
                    if self.gt <= 40:            # (the kill aim's pitch stops following the stick after a shot)
                        return (0, 128, 128)
                    self.gph = None
                    return (0, 128, 128)
                if self.gph == 'r1':
                    if self.gt <= 20:
                        return (R1, 128, 128)
                    self.gph, self.gt = 'aim', 0
                gun = struct.unpack('<I', s.read(P + 0x20, 4))[0]
                mx, my, mz = f3(s, gun + 0xA0)
                dx, dy, dz = f3(s, gun + 0xC0)
                dyaw = fl.wrap(math.degrees(math.atan2(tx - mx, tz - mz) - math.atan2(dx, dz)))
                dpitch = math.degrees(math.atan2(ty - my, math.hypot(tx - mx, tz - mz))
                                      - math.atan2(dy, math.hypot(dx, dz)))
                every = st[6] if len(st) > 6 else 16
                if k % 20 == 0:
                    print(f'  frame {k}: gunat yaw {dyaw:.1f} pitch {dpitch:.1f}', flush=True)
                g_ = lambda e: max(-127, min(127, round(e * 127 / 10.0)))  # noqa: E731
                on = (abs(dyaw) < 4.0 and abs(dpitch) < 4.0) or self.gt > 150
                fire = st[4] if on and k % every < 2 else 0
                if getattr(self, 'gfk', None) is not None and k - self.gfk >= 2:
                    self.gph, self.gt, self.gfk = 'rest', 0, None
                    return (0, 128, 128)
                if fire:
                    self.gfk = getattr(self, 'gfk', None) or k
                    print(f'  frame {k}: gunat fires (yaw {dyaw:.1f} pitch {dpitch:.1f})', flush=True)
                return (R1 | fire, 128 - g_(dyaw), 128 + g_(dpitch))
            if st[0] == 'go':
                if math.hypot(st[1] - px, st[2] - pz) <= st[3]:
                    self.i += 1
                    continue
                if ph[4] != 1:
                    return (0, 128, 128)
                lx, ly = stick_toward(s, math.degrees(math.atan2(st[1] - px, st[2] - pz)))
                d = math.hypot(st[1] - px, st[2] - pz)
                if d < 4.0:                      # near the point: a part stick (a walk), at least 0.35
                    m = max(0.35, d / 4.0)
                    lx, ly = round(128 + (lx - 128) * m), round(128 + (ly - 128) * m)
                return (0, lx, ly)
            if st[0] == 'walk':          # lane BOSSES: as 'go', a knockback or a scene waited out (a17_walk)
                if math.hypot(st[1] - px, st[2] - pz) <= st[3]:
                    self.i, self.wtrail, self.wmoved = self.i + 1, [], False
                    continue
                if ph[4] != 1 or s.read(0x70003B8C, 4)[1] != 0 or s.read(M1F0, 4)[0] in (0x3E, 0x41):
                    return (0, 128, 128)
                if self.spec.get('stall'):       # lane FIN-CAPS round 13: the job's stall rule (ticks): a walk that has
                    self.wtrail = (getattr(self, 'wtrail', []) + [(px, pz)])[-(self.spec['stall'] + 1):]   # moved and
                    self.wmoved = getattr(self, 'wmoved', False) or \
                        math.hypot(px - self.wtrail[0][0], pz - self.wtrail[0][1]) >= 0.05   # then not 0.05 in that
                    if self.wmoved and len(self.wtrail) > self.spec['stall'] and \
                            math.hypot(px - self.wtrail[0][0], pz - self.wtrail[0][1]) < 0.05:   # many ticks ends
                        self.events.append((k, 'walk stall', round(px, 2), round(py, 2), round(pz, 2)))
                        print(f'  frame {k}: walk stalled at ({px:.2f}, {py:.2f}, {pz:.2f})', flush=True)
                        self.i, self.wtrail, self.wmoved = self.i + 1, [], False
                        continue
                lx, ly = stick_toward(s, math.degrees(math.atan2(st[1] - px, st[2] - pz)))
                d = math.hypot(st[1] - px, st[2] - pz)
                if d < 4.0 and len(st) > 4:      # an optional part stick near the point (a narrow floor)
                    m = max(0.35, d / 4.0)
                    lx, ly = round(128 + (lx - 128) * m), round(128 + (ly - 128) * m)
                return (0, lx, ly)
            if st[0] == 'unstick':       # lane BOSSES: ('unstick', x, z, tol): 'walk', but when the player has not
                if math.hypot(st[1] - px, st[2] - pz) <= st[3]:   # moved 0.05 in 15 ticks, the stick is released
                    self.i, self.hold = self.i + 1, 0             # 40 ticks (g46 rows 1513 .. 1548: an edge of the
                    continue                                      # arc stops a walk; released, he slides back)
                if getattr(self, 'hold', 0):
                    self.hold -= 1
                    return (0, 128, 128)
                if ph[4] != 1 or s.read(0x70003B8C, 4)[1] != 0 or s.read(M1F0, 4)[0] in (0x3E, 0x41):
                    self.trail = []
                    return (0, 128, 128)
                self.trail = (getattr(self, 'trail', []) + [(px, pz)])[-16:]
                if len(self.trail) == 16 and math.hypot(px - self.trail[0][0], pz - self.trail[0][1]) < 0.05:
                    self.hold, self.trail = 40, []
                    self.events.append((k, 'unstick', round(px, 2), round(pz, 2)))
                    print(f'  frame {k}: stuck at ({px:.2f}, {pz:.2f}): the stick released', flush=True)
                    return (0, 128, 128)
                return (0,) + stick_toward(s, math.degrees(math.atan2(st[1] - px, st[2] - pz)))
            if st[0] == 'shoot':         # lane BOSSES: ('shoot', record, n): flyer_capture's 'kill' aim at one
                a = POOL + st[1] * REC   # record until it is broken or freed (+0 0 or +4 != 1), at most n ticks
                h = s.read(a, 8)
                self.n += 1
                if not h[0] or h[4] != 1 or self.n > st[2]:
                    self.events.append((k, 'shot', st[1], h[0], h[4], self.n))
                    print(f'  frame {k}: shoot [{st[1]}] ends: +0 {h[0]} +4 {h[4]} after {self.n}', flush=True)
                    self.i, self.n, self.aim = self.i + 1, 0, None
                    return (0, 128, 128)
                if getattr(self, 'aim', None) is None:
                    self.aim = fl.Dodge(dict(policy='kill', records=(st[1],), wait=0))
                return self.aim.row(s, k)
            if st[0] == 'skip':          # lane BOSSES: ('skip', wait): when the player's action is 0x41 (a scene),
                a = s.read(M1F0, 4)[0]  # `wait` ticks, then START twice (g46_skip's intro skip)
                if self.n == 0 and a != 0x41:
                    return (0, 128, 128)
                self.n += 1
                if self.n > st[1] + 2:
                    self.i, self.n = self.i + 1, 0
                    self.events.append((k, 'skip'))
                    continue
                return (0x0008 if self.n > st[1] else 0, 128, 128)
            if st[0] == 'climb':         # lane BOSSES: ('climb', yaw): Cross until the ledge climb (+1F0 8 / 0x10)
                a = s.read(M1F0, 4)[0]  # starts, the stick forward while hanging (0x10), until control (l19_climb)
                self.n += 1
                if a in (8, 0x10, 0x11):
                    self.started = True
                if getattr(self, 'started', False):
                    if a not in (8, 0x10, 0x11) and ph[4] == 1:
                        self.i, self.n, self.started = self.i + 1, 0, False
                        self.events.append((k, 'climbed', round(py, 1)))
                        print(f'  frame {k}: climbed to y {py:.1f}', flush=True)
                        continue
                    if a == 0x10:
                        return (0,) + stick_toward(s, st[1])
                    return (0, 128, 128)
                if self.n > 200:
                    raise RuntimeError(f'no ledge climb at ({px:.1f}, {py:.1f}, {pz:.1f})')
                return (0x4000 if self.n % 40 in (4, 5) else 0, 128, 128)
            if st[0] == 'hanghit':       # lane FIN-CAPS round 17 (K7): ('hanghit', yaw, wait, damage, after): Cross until
                a = s.read(M1F0, 4)[0]   # the ledge hang (+1F0 0x10), then the stick released (001647D0 holds the hang,
                if not getattr(self, 'hanging', False):   # +6 1); after `wait` hanging ticks a pending hit +0x224 =
                    self.n += 1                             # damage is written (dynpokes), then `after` ticks neutral
                    if a == 0x10:
                        self.hanging, self.hn = True, 0
                        self.events.append((k, 'hang', round(py, 1)))
                        print(f'  frame {k}: hanging at y {py:.1f}', flush=True)
                    elif self.n > 200:
                        raise RuntimeError(f'no ledge hang at ({px:.1f}, {py:.1f}, {pz:.1f})')
                    else:
                        return (0x4000 if self.n % 40 in (4, 5) else 0, 128, 128)
                self.hn += 1
                if self.hn == st[2]:
                    self.pokes = [(k, 'pendhp', st[3])]
                    self.events.append((k, 'pendhit', st[3]))
                    print(f'  frame {k}: pending hit {st[3]} written while hanging (+1F0 {a:#x})', flush=True)
                if self.hn >= st[2] + st[4]:
                    self.i, self.n, self.hanging = self.i + 1, 0, False
                    continue
                return (0, 128, 128)
            if st[0] == 'ema':           # lane FIN-CAPS round 18: ('ema', file[, arrivals]): an EMA1 pad, row f at the
                if not hasattr(self, 'ema_rows'):   # policy's frame f from the step's start (tools/beat_card_proof.py's
                    lines = Path(st[1]).read_text().split('\n')   # pads); arrivals: the port's frames of its control
                    self.ema_last = int(lines[0].split()[2])      # after each area load, where the pad's rows re-anchor
                    self.ema_rows = [(int(a), int(b, 16), int(c), int(d))
                                     for a, b, c, d in (ln.split() for ln in lines[1:] if ln.strip())]
                    self.ema_cur, self.ema_i = (0, 128, 128), 0
                    self.ema_arr, self.ema_j, self.ema_off = list(st[2]) if len(st) > 2 else [], 0, 0
                    self.ema_area, self.ema_left = None, False
                # an area load: from the area bytes' change the rows stop at the port's arrival; at the original's own
                # arrival (control again: +4 1, 0x70003B8D 0, in the new area) they go on from there (the port's
                # host-speed disc arrives sooner; meta 'ema_offsets')
                area = bytes(s.read(0x00810700, 4)[:3])
                ctl = ph[4] == 1 and s.read(0x70003B8C, 4)[1] == 0
                if self.ema_area is None:
                    self.ema_area = area
                if area != self.ema_area and not ctl:
                    self.ema_left = True
                if self.ema_left and ctl and area != self.ema_area:
                    if self.ema_j < len(self.ema_arr):
                        self.ema_off = self.n - self.ema_arr[self.ema_j]
                        self.ema_j += 1
                        self.events.append((k, 'ema_arrival', self.n, self.ema_off))
                        print(f'  frame {k}: arrival in area {area.hex()}: the pad re-anchored, offset {self.ema_off}',
                              flush=True)
                    self.ema_area, self.ema_left = area, False
                r = self.n - self.ema_off
                if area != self.ema_area and self.ema_j < len(self.ema_arr):
                    r = min(r, self.ema_arr[self.ema_j] - 1)
                while self.ema_i < len(self.ema_rows) and self.ema_rows[self.ema_i][0] <= r:
                    self.ema_cur = self.ema_rows[self.ema_i][1:]
                    self.ema_i += 1
                if r > self.ema_last:
                    self.i, self.n = self.i + 1, 0
                    continue
                self.n += 1
                return self.ema_cur
            if st[0] == 'takepad':       # lane FIN-CAPS round 17 (K7): ('takepad', route set, take, n): the kept take's own
                if not hasattr(self, 'tp_rows'):   # pad (its route-set trace's inputs, the row each change reached the
                    t = json.loads((DECOMP / 'build/fork_refs' / st[1] / st[2] / 'trace.json').read_text())   # game at)
                    self.tp_rows = sorted((i['f'], i.get('k', 0), i['buttons'], i['lx'], i['ly']) for i in t['inputs'])
                if self.n >= st[3]:
                    self.i, self.n = self.i + 1, 0
                    continue
                cur = (0, 128, 128)
                for f_, _, b_, lx_, ly_ in self.tp_rows:
                    if f_ > self.n:
                        break
                    cur = (b_, lx_, ly_)
                self.n += 1
                return cur
            if st[0] == 'pendat':        # lane FIN-CAPS round 17 (K7): ('pendat', p5, wait, damage, after): neutral; once
                self.n += 1              # the player has been in +4 1 +5 p5 for `wait` ticks a pending hit +0x224 =
                if not getattr(self, 'pend_done', False):   # damage is written (dynpokes); then `after` ticks
                    self.pend_n = getattr(self, 'pend_n', 0) + 1 if ph[4] == 1 and ph[5] == st[1] else 0
                    if self.pend_n >= st[2]:
                        self.pokes, self.pend_done, self.n = [(k, 'pendhp', st[3])], True, 0
                        self.events.append((k, 'pendhit', st[3]))
                        print(f'  frame {k}: pending hit {st[3]} written in +5 {st[1]:#x}', flush=True)
                    elif self.n > 600:
                        raise RuntimeError(f'the player never held +5 {st[1]:#x} (+4 {ph[4]} +5 {ph[5]})')
                    return (0, 128, 128)
                if self.n >= st[4]:
                    self.i, self.n = self.i + 1, 0
                    continue
                return (0, 128, 128)
            if st[0] == 'chase':         # lane BOSSES: ('chase', record, dist): walk toward the record while it
                a = POOL + st[1] * REC   # is farther than dist, else stand; the last step (never ends)
                x, _, z = f3(s, a + 0xB0)
                if ph[4] != 1 or s.read(0x70003B8C, 4)[1] != 0 or math.hypot(x - px, z - pz) <= st[2]:
                    return (0, 128, 128)
                return (0,) + stick_toward(s, math.degrees(math.atan2(x - px, z - pz)))
            if st[0] == 'wall':          # lane LASTSTATES: ('wall', bearing, n): a full stick toward the bearing until the
                self.n += 1              # player has not moved 0.05 in 10 ticks (a wall at his back), at most n ticks
                self.trail = (getattr(self, 'trail', []) + [(px, pz)])[-11:]
                self.moved = getattr(self, 'moved', False) or s.read(GAIT, 4)[0] > 0
                if self.n > st[2] or (self.moved and len(self.trail) == 11 and
                                      math.hypot(px - self.trail[0][0], pz - self.trail[0][1]) < 0.05):
                    self.events.append((k, 'wall', round(px, 2), round(pz, 2)))
                    print(f'  frame {k}: at a wall at ({px:.2f}, {py:.2f}, {pz:.2f}) after {self.n}', flush=True)
                    self.i, self.n, self.trail, self.moved = self.i + 1, 0, [], False
                    return (0, 128, 128)
                if ph[4] != 1:
                    return (0, 128, 128)
                return (0,) + stick_toward(s, st[1])
            if st[0] == 'door':          # lane FIN-CAPS round 4 (K13): ('door', record, dist, n): a door record's (001BC350 /
                a = POOL + st[1] * REC   # 001BB860) front on the player's side (dist along its heading +0xC4), walk there,
                dx_, _, dz_ = f3(s, a + 0xB0)   # face the door, then Cross 6 of every 12 ticks until its sub-state +5
                yw = struct.unpack('<f', s.read(a + 0xC4, 4))[0]   # leaves 0 (the kickoff 001BBE40), at most n ticks
                if getattr(self, 'dside', None) is None:
                    self.dside = 1.0 if (px - dx_) * math.sin(yw) + (pz - dz_) * math.cos(yw) >= 0 else -1.0
                    self.dph = 'go'
                    print(f'  frame {k}: door [{st[1]}] at ({dx_:.1f}, {dz_:.1f}) yaw {math.degrees(yw):.1f}, '
                          f'side {self.dside:+.0f}', flush=True)
                if len(st) > 4 and st[4]:   # lane FIN-CAPS round 13: a hinged door whose Use point is its leaf's middle
                    dx_, dz_ = dx_ - 5.0 * math.cos(yw), dz_ + 5.0 * math.sin(yw)   # (00183EF0: subtypes 3 / 0x15)
                tx, tz = dx_ + self.dside * st[2] * math.sin(yw), dz_ + self.dside * st[2] * math.cos(yw)
                h = s.read(a, 8)
                if self.dph == 'press' and (h[5] != 0 or self.n > st[3]):
                    self.events.append((k, 'door', st[1], h[5], self.n))
                    print(f'  frame {k}: door [{st[1]}] sub-state {h[5]} after {self.n}', flush=True)
                    self.i, self.n, self.dside, self.dph, self.dtrail = self.i + 1, 0, None, None, []
                    return (0, 128, 128)
                if ph[4] != 1 or s.read(0x70003B8C, 4)[1] != 0:
                    return (0, 128, 128)
                if self.dph == 'go':
                    d = math.hypot(tx - px, tz - pz)
                    # lane FIN-CAPS round 12: a walk that stops short of the front point (something stands on it: AREA19's
                    # door id 5) faces the door from there once the player has not moved 0.05 in 20 ticks within 4 units
                    self.dtrail = (getattr(self, 'dtrail', []) + [(px, pz)])[-21:]
                    if d > 0.8 and d < 4.0 and len(self.dtrail) == 21 and \
                            math.hypot(px - self.dtrail[0][0], pz - self.dtrail[0][1]) < 0.05:
                        self.events.append((k, 'door short', st[1], round(px, 2), round(pz, 2)))
                        print(f'  frame {k}: door [{st[1]}]: the walk stopped {d:.2f} short; facing from here', flush=True)
                        d, self.dtrail = 0.0, []
                    if d > 0.8:
                        lx, ly = stick_toward(s, math.degrees(math.atan2(tx - px, tz - pz)))
                        if d < 4.0:
                            m = max(0.35, d / 4.0)
                            lx, ly = round(128 + (lx - 128) * m), round(128 + (ly - 128) * m)
                        return (0, lx, ly)
                    self.dph = 'face'
                if self.dph == 'face':
                    want = math.degrees(math.atan2(dx_ - px, dz_ - pz))
                    yaw = math.degrees(struct.unpack('<f', s.read(P + 0xC4, 4))[0])
                    if abs((want - yaw + 180.0) % 360.0 - 180.0) > 6.0:
                        lx, ly = stick_toward(s, want)
                        return (0, round(128 + (lx - 128) * 0.55), round(128 + (ly - 128) * 0.55))
                    self.dph, self.n = 'press', 0
                self.n += 1
                return (0x4000 if self.n % 12 < 6 else 0, 128, 128)
            if st[0] == 'smash':         # lane FIN-CAPS round 13 (K13, door [51]'s barricade): ('smash', behaviour, x, z,
                self.n += 1              # radius, n): the live records of that behaviour (+0 set) within radius of
                raw = s.read(POOL, 0x100 * REC)   # (x, z), nearest first: walk to 4 units from the box on its line to
                skip = getattr(self, 'smskip', set())   # the player (so the walk ends facing it), then Circle, Circle,
                boxes = []                              # Square, Square (2 ticks each, 40 / 50 apart, as a00_09's
                for j in range(0x100):                  # melee); a box still standing after them is skipped
                    if raw[j * REC] and j not in skip and \
                            struct.unpack_from('<I', raw, j * REC + 0x10)[0] == st[1]:
                        q = struct.unpack_from('<3f', raw, j * REC + 0xB0)
                        if math.hypot(q[0] - st[2], q[2] - st[3]) <= st[4]:
                            boxes.append((math.hypot(q[0] - px, q[2] - pz), j, q))
                cur = getattr(self, 'smbox', None)
                if cur is not None and cur not in [b[1] for b in boxes]:
                    self.events.append((k, 'smashed', cur))
                    print(f'  frame {k}: box [{cur}] is down', flush=True)
                    self.smbox = cur = None
                if not boxes or self.n > st[5]:
                    self.events.append((k, 'smash end', len(boxes), self.n))
                    print(f'  frame {k}: smash ends: {len(boxes)} standing, after {self.n}', flush=True)
                    self.i, self.n, self.smbox, self.smskip = self.i + 1, 0, None, set()
                    continue
                if cur is None:
                    _, cur, q = min(boxes)
                    self.smbox, self.smph, self.smt = cur, 'go', 0
                    ux, uz = px - q[0], pz - q[2]
                    m = math.hypot(ux, uz) or 1.0
                    self.smpt = (q[0] + 4.0 * ux / m, q[2] + 4.0 * uz / m)
                    self.events.append((k, 'smash', cur, [round(v, 1) for v in q]))
                    print(f'  frame {k}: smash [{cur}] at ({q[0]:.1f}, {q[1]:.1f}, {q[2]:.1f})', flush=True)
                if ph[4] != 1 or s.read(0x70003B8C, 4)[1] != 0:
                    return (0, 128, 128)
                if self.smph == 'go':
                    d = math.hypot(self.smpt[0] - px, self.smpt[1] - pz)
                    self.smtrail = (getattr(self, 'smtrail', []) + [(px, pz)])[-41:]
                    stuck = len(self.smtrail) == 41 and \
                        math.hypot(px - self.smtrail[0][0], pz - self.smtrail[0][1]) < 0.05
                    if d > 1.0 and not stuck:
                        lx, ly = stick_toward(s, math.degrees(math.atan2(self.smpt[0] - px, self.smpt[1] - pz)))
                        if d < 4.0:
                            m = max(0.35, d / 4.0)
                            lx, ly = round(128 + (lx - 128) * m), round(128 + (ly - 128) * m)
                        return (0, lx, ly)
                    self.smph, self.smt, self.smtrail = 'hit', 0, []
                self.smt += 1
                seq = ((0x2000, 40), (0x2000, 40), (0x8000, 50), (0x8000, 50))
                t = self.smt
                for b_, gap in seq:
                    if t <= 2:
                        return (b_, 128, 128)
                    t -= 2 + gap
                    if t <= 0:
                        return (0, 128, 128)
                self.smskip = skip | {cur}
                self.events.append((k, 'smash skip', cur))
                print(f'  frame {k}: box [{cur}] still stands: skipped', flush=True)
                self.smbox = None
                return (0, 128, 128)
            if st[0] == 'gountil':       # ('gountil', x, z, byte address, value): walk until the byte is value
                if s.read(st[3] & ~3, 4)[st[3] & 3] == st[4]:
                    self.events.append((k, 'byte', hex(st[3]), st[4]))
                    print(f'  frame {k}: byte {st[3]:08x} is {st[4]}', flush=True)
                    self.i += 1
                    continue
                if ph[4] != 1 or math.hypot(st[1] - px, st[2] - pz) <= 1.0:
                    return (0, 128, 128)
                lx, ly = stick_toward(s, math.degrees(math.atan2(st[1] - px, st[2] - pz)))
                return (0, lx, ly)
            if st[0] == 'waitb':         # lane FIN-CAPS round 9 (K3): ('waitb', address, value, n): idle until the byte
                v = s.read(st[1] & ~3, 4)[st[1] & 3]   # (an aligned word read) equals value, at most n ticks
                if v == st[2] or self.n >= st[3]:
                    if v != st[2]:
                        print(f'  frame {k}: waitb {st[1]:08x} == {st[2]:#x} not met in {st[3]} ticks', flush=True)
                    self.i, self.n = self.i + 1, 0
                    continue
                self.n += 1
                return (0, 128, 128)
            if st[0] == 'padunless':     # lane FIN-CAPS round 9 (K3): ('padunless', address, value, buttons, n): the row
                v = s.read(st[1] & ~3, 4)[st[1] & 3]   # n ticks unless the byte already equals value (TRIANGLE out of
                if v == st[2] or self.n >= st[4]:      # the status pages without reopening the hub)
                    self.i, self.n = self.i + 1, 0
                    continue
                self.n += 1
                return (st[3], 128, 128)
            if st[0] == 'healpick':      # lane FIN-CAPS round 9 (K3): ('healpick', kind): the HEALING page lists the kinds
                if getattr(self, 'heal_moves', None) is None:   # 0..4 whose counts D_00810C82..86 are not 0 (002160B0),
                    c = s.read(0x00810C80, 8)[2:7]              # cursor on the first: DOWN once per entry before the kind's
                    self.heal_moves = [kk for kk in range(5) if c[kk]].index(st[1]) if c[st[1]] else 0
                    print(f'  frame {k}: HEALING counts {list(c)}: {self.heal_moves} DOWN press(es)', flush=True)
                if self.n >= self.heal_moves * 22:
                    self.i, self.n, self.heal_moves = self.i + 1, 0, None
                    continue
                self.n += 1
                return (0x0040, 128, 128) if (self.n - 1) % 22 < 2 else (0, 128, 128)
            if st[0] == 'pad':           # lane FIN-CAPS round 8 (K3): ('pad', buttons, lx, ly, n): that row n ticks
                if self.n >= st[4]:
                    self.i, self.n = self.i + 1, 0
                    continue
                self.n += 1
                return (st[1], st[2], st[3])
            if st[0] == 'leap':          # lane FIN-CAPS round 8 (K24): ('leap', bearing, x, n): a full stick toward the
                n = self.n              # bearing; once the player's x has passed x (moving toward it) CROSS is held 3
                px = f3(s, 0x00810350)[0]   # ticks with the stick (a running jump, 0015EC50); the stick held n ticks more
                if n == 0 and not getattr(self, 'leapt', False):
                    if getattr(self, 'leap_from', None) is None:
                        self.leap_from = px
                    if (px - st[2]) * (self.leap_from - st[2]) > 0:
                        lx, ly = stick_toward(s, st[1])
                        return (0, lx, ly)
                    self.leapt = True
                if self.n >= st[3] + 3:
                    self.i, self.n, self.leapt, self.leap_from = self.i + 1, 0, False, None
                    continue
                self.n += 1
                lx, ly = stick_toward(s, st[1])
                return (0x4000 if self.n <= 3 else 0, lx, ly)
            if st[0] == 'lead':          # lane FIN-CAPS round 11 (K17, constructed): ('lead', near, far, close, n): idle
                recs = self.spec['records']   # until one of the job's records stalks (+0 set, +4 1, +5 2, +6 2) within
                if getattr(self, 'lead', None) is None:   # `near`; then a full stick along its heading +0xC4 while the
                    self.n += 1                             # player's x / z are written each tick `far` units ahead
                    for j in recs:                          # of it on that heading until the gait byte is 3, then
                        a = POOL + j * REC                  # `close` units ahead (inside 001429D0's 15-unit test, in
                        h = s.read(a, 8)                    # its cone, his heading its heading): the jump aside
                        x, _, z = f3(s, a + 0xB0)           # 00144C20 (+5 7) needs only its probes clear then.
                        if h[0] and h[4] == 1 and h[5] == 2 and h[6] == 2 and math.hypot(x - px, z - pz) <= st[1]:
                            self.lead, self.lph = j, 'far'
                            self.events.append((k, 'lead', j, round(math.hypot(x - px, z - pz), 1)))
                            print(f'  frame {k}: lead [{j}] from {math.hypot(x - px, z - pz):.1f}', flush=True)
                            break
                    if getattr(self, 'lead', None) is None:
                        if self.n > st[4]:
                            self.i, self.n = self.i + 1, 0
                            print(f'  frame {k}: lead: no stalk in {st[4]} ticks', flush=True)
                            continue
                        return (0, 128, 128)
                a = POOL + self.lead * REC
                h = s.read(a, 8)
                if not h[0] or h[4] != 1 or h[5] != 2 or self.n > st[4]:
                    self.events.append((k, 'lead end', self.lead, h[0], h[4], h[5], h[6]))
                    print(f'  frame {k}: lead [{self.lead}] ends: +0 {h[0]} +4 {h[4]} +5 {h[5]} +6 {h[6]}', flush=True)
                    self.i, self.n, self.lead = self.i + 1, 0, None
                    return (0, 128, 128)
                self.n += 1
                x, _, z = f3(s, a + 0xB0)
                yw = struct.unpack('<f', s.read(a + 0xC4, 4))[0]
                gait = s.read(GAIT, 4)[0]
                if self.lph == 'far' and gait == 3:
                    self.lph = 'close'
                    self.events.append((k, 'close', self.lead))
                    print(f'  frame {k}: gait 3: {st[3]} ahead of [{self.lead}]', flush=True)
                dd = st[2] if self.lph == 'far' else st[3]
                wx, wz = struct.unpack('<2f', struct.pack('<2f', x + dd * math.sin(yw), z + dd * math.cos(yw)))
                self.pokes = [(k, 'posx', wx), (k, 'pos2x', wx), (k, 'posz', wz), (k, 'pos2z', wz)]
                return (0,) + stick_toward(s, math.degrees(yw))
            if st[0] == 'ladder':        # lane FIN-CAPS round 12 (K13's AREA19 ladders): ('ladder', bearing, ly, n): face
                ab = bytes(s.read(0x00810700, 4)[:3])   # the bearing (a part stick), then CROSS 6 of every 12 ticks until
                if getattr(self, 'ldph', None) not in ('lface', 'luse', 'lclimb'):   # the player takes the ladder entry
                    self.ldph, self.larea, self.n = 'lface', ab, 0              # (+5 0xB) or the climb (+5 0xC), then
                    print(f'  frame {k}: ladder: facing {st[1]}', flush=True)  # the stick (128, ly) held until the area
                self.n += 1                                                    # bytes change or n ticks
                if ab != self.larea or self.n > st[3]:
                    self.events.append((k, 'ladder end', ab.hex(), self.n, round(py, 1)))
                    print(f'  frame {k}: ladder ends: area {ab.hex()} after {self.n} at y {py:.1f}', flush=True)
                    self.i, self.n, self.ldph = self.i + 1, 0, None
                    return (0, 128, 128)
                if self.ldph == 'lface':
                    yaw = math.degrees(struct.unpack('<f', s.read(P + 0xC4, 4))[0])
                    if abs((st[1] - yaw + 180.0) % 360.0 - 180.0) > 6.0 and ph[4] == 1 and ph[5] in (0, 1):
                        lx, ly = stick_toward(s, st[1])
                        return (0, round(128 + (lx - 128) * 0.55), round(128 + (ly - 128) * 0.55))
                    self.ldph, self.lu = 'luse', 0
                if self.ldph == 'luse':
                    if ph[5] in (0xB, 0xC):
                        self.ldph = 'lclimb'
                        self.events.append((k, 'ladder on', ph[5], round(px, 1), round(py, 1), round(pz, 1)))
                        print(f'  frame {k}: on the ladder (+5 {ph[5]:#x}) at ({px:.1f}, {py:.1f}, {pz:.1f})', flush=True)
                    else:
                        self.lu += 1
                        return (0x4000 if self.lu % 12 < 6 else 0, 128, 128)
                return (0, 128, st[2])
            if st[0] == 'face':
                yaw = math.degrees(struct.unpack('<f', s.read(P + 0xC4, 4))[0])
                if abs((st[1] - yaw + 180.0) % 360.0 - 180.0) <= (st[2] if len(st) > 2 else 6.0):   # (an optional tolerance)
                    self.i += 1
                    continue
                lx, ly = stick_toward(s, st[1])
                return (0, lx, ly)
            if st[0] in ('press', 'idle'):
                if self.n >= st[-1]:
                    self.i, self.n = self.i + 1, 0
                    continue
                self.n += 1
                return (st[1] if st[0] == 'press' else 0, 128, 128)
            if st[0] == 'control':
                if ph[4] == 1 and s.read(0x70003B8C, 4)[1] == 0:
                    self.i += 1
                    continue
                return (0, 128, 128)
            if st[0] == 'spawn':
                if self.found is not None or self.n >= st[1]:
                    self.i, self.n = self.i + 1, 0
                    continue
                self.n += 1
                if self.n % 30 == 0:
                    self.scan(s, k)
                return (0, 128, 128)
            raise ValueError(st)
        return (0, 128, 128)


POLICIES = dict(flee=Flee, shoot=Shoot, focus=Focus, approach=Approach)
POLICIES['route'] = Route
POLICIES['aside'] = Aside   # lane LASTSTATES


def memwatch_add(c):
    """Lane FIN-CAPS round 15 (scouting): CREATURES_MEMWATCH=<hex addr>:<hex len>,... logs every write that changes
    those bytes (the fork's memwatch; memwatch.json: its records), from control or from CREATURES_MEMWATCH_AT=<frame>
    (round 18). CREATURES_MEMWATCH_FILE=1 also writes the fork's 96-byte records to memwatch_<addr>.bin (the fork
    writes them to the first watch's file, at most 4 MiB)."""
    for w in filter(None, os.environ.get('CREATURES_MEMWATCH', '').split(',')):
        a, n = (int(v, 16) for v in w.split(':'))
        extra = dict(path=f'memwatch_{a:08x}.bin') if os.environ.get('CREATURES_MEMWATCH_FILE') else {}
        c.call('memwatch_add', start=a, len=n, access='w', onchange=True, description=w, **extra)


def run(job):
    spec = dict(JOBS[job])
    if os.environ.get('CREATURES_PLAY'):
        spec['play'] = int(os.environ['CREATURES_PLAY'])
    if spec.get('detour') is not None:   # lane BOSSES: CREATURES_DETOUR=x,z (scouting) / the job's `detour`:
        if os.environ.get('CREATURES_DETOUR'):   # walk there first (its footsteps draw rand(): 00179B90)
            spec['detour'] = tuple(float(v) for v in os.environ['CREATURES_DETOUR'].split(','))
        if spec['detour']:
            spec['route'] = [('go', spec['detour'][0], spec['detour'][1], 1.5)] + list(spec['route'])
    for key in ('near', 'far', 'range', 'burst', 'creep', 'front', 'side', 'stop'):             # scouting overrides
        if os.environ.get('CREATURES_' + key.upper()):
            spec[key] = float(os.environ['CREATURES_' + key.upper()])
    if os.environ.get('CREATURES_RECORDS'):   # lane FIN-CAPS (scouting): read more records (a passive table)
        spec['records'] = tuple(int(v) for v in os.environ['CREATURES_RECORDS'].split(','))
    scout = os.environ.get('CREATURES_SCOUT')
    out = Path(scout) / job if scout else OUTS[spec.get('dir', 'creatures')] / job
    if out.exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    out.mkdir(parents=True)
    tmp = Path(tempfile.mkdtemp(prefix='creatures_'))
    card = fa2.card_for(spec['card'], tmp)
    scratch = out / 'session'
    scratch.mkdir()
    if spec.get('gs'):   # lane FIN-CAPS round 9 (GS-MODEL-3's finding): GS stops read the software renderer's memory
        os.environ['GUIDED_REPLAY_RENDERER'] = '13'   # (fc_l15b ran under 17: its stops are not a pixel reference)
    t0 = time.time()
    meta = dict(what='lane CREATURES original capture (title, LOAD GAME of the port\'s start card, a '
                     'closed-loop pad: tools/creatures_capture.py)', job=job, spec=spec, state=str(rgr.TITLE),
                writes=[], latency=fa2.LATENCY)
    policy = POLICIES[spec['policy']](spec)
    rows = []
    try:
        with rgr.GuidedSession(rgr.TITLE, scratch, card, 'replay', blocks='canonical') as s:
            c = s._client
            # lane FIN-CAPS round 2: the world clock 0x70003B68 and the saved frame counter D_00810750 (the card-start class)
            c.call('table_add', name='fa', path='fa.tbl', trigger='tick',
                   spans=fa2.FA + [dict(name='clock', src='ee', addr='0x70003B68', len=4),
                                   dict(name='wfc', src='ee', addr='0x00810750', len=4),
                                   # lane FIN-CAPS round 4 (the sights): the camera block D_008101E0..4F (the action /
                                   # state bytes E0..E7, the zoom word D_00810248) and the eye / target D_008105D0..EF
                                   dict(name='cam', src='ee', addr='0x008101E0', len=0x70),
                                   dict(name='eye', src='ee', addr='0x008105D0', len=0x20)]
                   # lane FIN-CAPS round 6 (scouting): CREATURES_XSPANS=name:hexaddr:hexlen,... adds words to every row
                   # from the title on (the load's own writes, e.g. a scratchpad block a load-time call leaves behind)
                   + [dict(name=n, src='ee', addr='0x' + a, len=int(ln, 16)) for n, a, ln in
                      (x.split(':') for x in filter(None, os.environ.get('CREATURES_XSPANS', '').split(',')))])
            c.call('table_add', name='cr', path='cr.tbl', trigger='tick',
                   spans=fc.cr_spans(spec['records'], spec.get('span')))
            tables = ['fa', 'cr']
            if spec.get('sound'):   # lane FIN-CAPS round 17 (K3): tools/capture_sound_original.py's two tables (the EE
                import capture_sound_original as cso   # sound state at every loop top, every RPC 0x64 exchange), from
                c.call('table_add', name='snd', path='snd.tbl', trigger='tick', spans=cso.spans(cso.SND_SPANS))   # the
                c.call('table_add', name='xchg', path='xchg.tbl', trigger={'pc': cso.EXCHANGE_PC, 'cpu': 'ee'},   # title
                       spans=cso.spans(cso.XCHG_SPANS))   # on; out/sound/ is a folder tools/compare_sound_ticks.py reads
                tables += ['snd', 'xchg']
            r = fa2.Run(s, out)
            r.card_idle = int(os.environ.get('CREATURES_CARD_IDLE') or spec.get('card_idle', 60))   # lane FIN-SWEEP
            # round 12: the card screen's idle ticks (CREATURES_CARD_IDLE: a scouting override)
            try:
                r.boot_load()
                if os.environ.get('CREATURES_RANDLOG'):   # scouting: every rand() call (00122BB8) from control
                    c.call('probe_add', pc=0x00122BB8, action='log', path='randlog.bin')
                    r.note(f"rand log from tick {c.call('state').get('tick')}")
                for pc in filter(None, os.environ.get('CREATURES_PROBES', '').split(',')):   # scouting: a call log per PC
                    c.call('probe_add', pc=int(pc, 16), action='log', path=f'probe_{int(pc, 16):08x}.bin')
                if not os.environ.get('CREATURES_MEMWATCH_AT'):
                    memwatch_add(c)
                r.note('closed-loop pad from control')
                control_n = r.n
                gs_frames = spec.get('gs', ())
                gs_dir = DECOMP / 'build/gspics/orig' / job        # lane FIN-CAPS round 4: the job's GS stops (kept)
                if scout:   # lane FIN-SWEEP round 12: a scouting run never writes over the kept capture's GS stops
                    gs_dir = Path(scout) / 'gspics' / job
                shift = fa2.LATENCY - 1 - spec.get('delay', 0)
                lifted = False
                for k in range(spec['play'] + shift):
                    f = k + shift
                    for pf, field, value in job_pokes(spec):   # lane FIN-CAPS round 2: constructed (each write in run.json)
                        if pf == f:
                            addr, fmt = POKE_FIELDS[field][:2]
                            data = struct.pack(fmt, value).hex()
                            c.call('write_memory', cpu='ee', address=hex(addr), data=data)
                            meta['writes'].append(dict(at_frame=f, at_step=r.n, field=field, addr=hex(addr), bytes=data))
                    lift = spec.get('lift')
                    if lift and not lifted and f >= 0:
                        # lane FIN-CAPS round 17 (K20): (record, +5, +6, dy): the first tick the record shows that state,
                        # its origin height +0xB4 and its copy +0xA4 are written dy higher (one write each, before the
                        # step, listed in capture.json: find_compare's `dynpokes` replays them)
                        li, l5, l6, dy = lift
                        la = POOL + li * REC
                        lh = s.read(la, 8)
                        if lh[0] and lh[5] == l5 and lh[6] == l6:
                            y = struct.unpack('<f', s.read(la + 0xB4, 4))[0] + dy
                            for off in (0xB4, 0xA4):
                                field = f'r{li:x}_{off:x}'
                                data = struct.pack('<f', y).hex()
                                c.call('write_memory', cpu='ee', address=hex(la + off), data=data)
                                meta['writes'].append(dict(at_frame=f, at_step=r.n, field=field, addr=hex(la + off),
                                                           bytes=data))
                            r.note(f'frame {f}: [{li}] +5 {l5} +6 {l6}: +0xB4 / +0xA4 written {y:.3f}')
                            lifted = True
                    fp = f - getattr(policy, 'ema_off', 0)   # the port's frame ('ema': after a load, its arrival's)
                    if spec.get('endblock') is not None and any(-6 <= fp - e <= 12 for e in (
                            spec['endblock'] if isinstance(spec['endblock'], (list, tuple)) else (spec['endblock'],))):
                        # lane FIN-CAPS round 18: the progress block D_00810700..+0x640 and the position around each
                        # of the frames the port reports its block at (a chained beat's mark, the script's end;
                        # tools/beat_card_proof.py), 6 before to 12 after, keyed on the port's frame
                        meta.setdefault('endblocks', {})[str(fp)] = s.read(0x00810700, 0x640).hex()
                        meta.setdefault('endpos', {})[str(fp)] = list(struct.unpack('<3f', s.read(0x00810350, 12)))
                        meta.setdefault('endframe', {})[str(fp)] = f
                    if os.environ.get('CREATURES_MEMWATCH_AT') and f == int(os.environ['CREATURES_MEMWATCH_AT']):
                        memwatch_add(c)   # lane FIN-CAPS round 18 (scouting): from this frame on, not from control
                    if 0 <= f < spec['play']:
                        rows.append(policy.row(s, f))
                        b, lx, ly = rows[-1]
                        # lane FIN-CAPS round 11: a policy's closed-loop writes for this frame (Route's 'lead'), written
                        # before the step as `pokes` are; capture.json's writes list them (find_compare replays them)
                        for pf, field, value in getattr(policy, 'pokes', None) or ():
                            addr, fmt = POKE_FIELDS[field][:2]
                            data = struct.pack(fmt, value).hex()
                            c.call('write_memory', cpu='ee', address=hex(addr), data=data)
                            meta['writes'].append(dict(at_frame=pf, at_step=r.n, field=field, addr=hex(addr), bytes=data))
                        policy.pokes = None
                    else:
                        b, lx, ly = 0, 128, 128
                    s.step(1, buttons=b, lx=0x7F if lx == 128 else lx, ly=0x7F if ly == 128 else ly)
                    r.n += 1
                    r.look()
                    for F in gs_frames:   # the GS memory at loop tops (fa row) control + F + 1..3 (gsstrip_capture's layout)
                        kk = r.n - (control_n + F)
                        if kk in (1, 2, 3):
                            d = gs_dir / f'r{F}'
                            d.mkdir(parents=True, exist_ok=True)
                            rel = f'gsp_{F}_{kk}.vram'
                            c.call('gs_vram', path=rel, timeout=180)
                            field = c.call('gs_field', path=f'gsp_{F}_{kk}.png', timeout=180)
                            os.replace(s.root / rel, d / f's{kk}.vram')
                            os.replace(s.root / f'gsp_{F}_{kk}.png', d / f's{kk}.png')
                            info = dict(row=F + kk, stop=kk, step=r.n, counter=s.u32(0x70003B64),
                                        e80=s.u32(0x00810E80), e88=s.u32(0x00810E88), rand=s.read(0x002426C8, 4).hex(),
                                        pos=struct.unpack('<3f', s.read(0x810350, 12)), area=list(s.read(0x810700, 4)[:3]),
                                        regs=field.get('regs'), renderer=field.get('renderer'), psm=field.get('psm'))
                            (d / f's{kk}.json').write_text(json.dumps(info, indent=1) + '\n')
                            if spec.get('gsdump') and kk == 1:   # lane FIN-CAPS round 8 (L15): the GIF stream from loop top
                                c.call('gs_dump', path=f'gsp_{F}', frames=3, timeout=180)   # F + 1 (capture_gs_original --gs-dump)
                            if spec.get('gsdump') and kk == 3 and (s.root / f'gsp_{F}.gs.zst').exists():
                                os.replace(s.root / f'gsp_{F}.gs.zst', d / 's1.gs.zst')
                r.note('end')
            except BaseException as e:
                meta['error'] = f'{type(e).__name__}: {e}'
                print('  ERROR', meta['error'], flush=True)
            meta['steps'], meta['log'], meta['events'] = r.n, r.log, policy.events
            if os.environ.get('CREATURES_RANDLOG') or os.environ.get('CREATURES_PROBES'):
                c.call('probe_remove', all=True)
            if os.environ.get('CREATURES_MEMWATCH'):
                (out / 'memwatch.json').write_text(json.dumps(c.call('memwatch_log', max=20000, symbols=False)))
            for t in tables:
                c.call('table_remove', name=t)
            rop.disarm(c, s.root, out)
            for t in tables:
                for ext in ('.tbl', '.tbl.json'):
                    if t in ('snd', 'xchg'):
                        (out / 'sound').mkdir(exist_ok=True)
                    shutil.copyfile(s.root / f'{t}{ext}', out / ('sound' if t in ('snd', 'xchg') else '.') / f'{t}{ext}')
            if (s.root / 'randlog.bin').exists():
                shutil.copyfile(s.root / 'randlog.bin', out / 'randlog.bin')
            for f in [*s.root.glob('probe_*.bin'), *s.root.glob('memwatch_*.bin')]:
                shutil.copyfile(f, out / f.name)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
        shutil.rmtree(scratch, ignore_errors=True)
    rows += [(0, 128, 128)] * (spec['play'] - len(rows))
    fl.write_ema1(rows, out / 'pad.ema')
    meta['seconds'] = round(time.time() - t0, 1)
    meta['renderer'] = int(os.environ.get('GUIDED_REPLAY_RENDERER', '17'))   # the session's (record_guided_run's default)
    (out / 'capture.json').write_text(json.dumps(meta, indent=1) + '\n')
    print(job, 'done in', meta['seconds'], 's ->', out, flush=True)


def _term(*_):
    raise KeyboardInterrupt('SIGTERM')   # the session's exit then shuts its emulator down and frees the lock


if __name__ == '__main__':
    import signal
    signal.signal(signal.SIGTERM, _term)
    if sys.argv[1:] == ['--list']:
        for k, v in JOBS.items():
            print(k, v)
        sys.exit(0)
    for j in sys.argv[1:]:
        run(j)
