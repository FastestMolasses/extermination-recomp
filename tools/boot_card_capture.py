#!/usr/bin/env python3
"""ORIGINAL capture of the boot's card check screen (docs/FINISH_LINE.md section 8.1,
001AB9D0 state 3): what the player sees from power-on through the card check to the
first logo, field by field.

A cold boot of the disc on the fork (fixed RTC, hidden, the software renderer, the run
lock build/.pcsx2.lock), with formatted memory cards: in `one` slot 1 holds the port's
start save g74 (tools/fina2_capture.py card_for) and slot 2 is empty (disabled), the
usual console; in `two` both slots hold that card, as the port's host card answers both
ports; `snap` is `two` stopped at the first frame of 001AB9D0 state 3 (before 0022A460's first
call), saved with the fork's exact snapshot (state.p2s, eeMemory.bin, scratchpad.bin, the field)
in card_check_start/, the RAM an oracle of the boot check starts from; `title` is `one` past the
logos (no fields): every tick from power-on through the title flow's 001AC3B0 (its sound stop, the
E900 movie request D_00821058 / D_00275C78, the movie) to `TITLE_AFTER` ticks after the movie
request ends, with the three task slots and the stream read phase D_00282157. `nocard` boots with
both slots empty (disabled): 0022A460 reaches its no-card screen 00229C90; `full` with slot 1 holding
a formatted card filled to under 88 KiB free by one other directory and slot 2 empty: its
cards-full screen 0022A020. In both the screen is left alone for `SCREEN_TICKS` ticks (GS local
memory saved at the tenth, gs_vram.bin, the software renderer's: exact), then Cross is pressed for
two ticks on the cursor's first choice and the capture runs on as the others do. Every tick until the boot task (slot 0 at D_0028A750) reaches step 2 state 4 plus
`AFTER` ticks: the task record, the fade block D_0028A9A0..AF, the loader flag
D_00275BD8, the card screen's record D_00810040..5F and the libmc words D_00241D68 /
D_0027C680, plus the displayed field (gs_field: its PNG, hash and display registers). Output decomp build/fork_refs/boot_card/<job>/ (kept forever;
disc-derived: never committed): ticks.json, fields/<tick>.png, capture.json.

Usage (port root, native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv):
  ../extermination-decomp/.venv/bin/python tools/boot_card_capture.py one two
"""
import json
import os
import shutil
import struct
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fina2_capture as f2  # noqa: E402
session = f2.rgr.session
DECOMP = f2.DECOMP
OUT = DECOMP / 'build/fork_refs/boot_card'
TASK, FADE, BUSY, REC = 0x28A750, 0x28A9A0, 0x275BD8, 0x810040
AFTER = 40
LIMIT = 3000
JOBS = {'one': dict(slot2=False), 'two': dict(slot2=True), 'snap': dict(slot2=True, snap=True),
        'title': dict(slot2=False, title=True), 'titlegs': dict(slot2=False, title=True, gs=True),
        'titlemenu': dict(slot2=False, title=True, gs=True, menu=True), 'nocard': dict(slot1=False, slot2=False, screen=1),
        'full': dict(slot2=False, full=True, screen=1)}
SCREEN_TICKS, VRAM_AT = 40, 10
FULL_FREE = 40          # free clusters (KiB) left on the `full` card: under 18 + 70
MOVIE, SELECTOR, READ_PHASE = 0x821058, 0x275C78, 0x282157
TITLE_AFTER = 300
# `titlegs` (lane FIN-CAPS round 16, FINISH_LINE.md 8.1): `title` plus the GS local memory (the software
# renderer's) at loop tops R + 1..R + 3 of the rows R = D + TITLE_GS, D the first tick whose loop top shows the
# title menu 001AC480 in sub 2 (its first draw runs in the tick from D), into decomp
# build/gspics/orig/boot_title/r<R>/s<k>.vram / .json, the layout of tools/capture_gs_original.py, so that
# tools/compare_gs_frame.py pairs them with the port's boot dumps (EM_GS_DUMP_AT=c<counter>); the run ends
# after the last stop.
TITLE_GS = (0, 1, 2, 3, 16, 62, 116)
GS_OUT = DECOMP / 'build/gspics/orig/boot_title'
# `titlemenu` (lane TITLE-GS, FINISH_LINE.md 78): `titlegs`'s D, then the menu's cursor states and its idle
# fade-out. Each MENU_PADS entry holds its buttons for two ticks from D + offset (001AC480 sub 2 reads the
# press edge: Down moves the cursor 0 -> 1 -> 2, the third Down is clamped, Up goes back to 1); its GS stops
# are the rows P + 0..2 and P + 20 (loop tops P + 1..P + 5 and P + 21..23). The last press restarts the
# 1200-tick idle timer; F, the first loop top in sub 4 (the idle fade-out), adds the rows F + MENU_FADE.
# Into decomp build/gspics/orig/boot_title_menu/r<R>/, never overwritten.
MENU_PADS = ((150, ['DOWN']), (200, ['DOWN']), (250, ['DOWN']), (300, ['UP']))
MENU_FADE = (0, 1, 2, 4, 8, 16, 24, 32)
MENU_GS_OUT = DECOMP / 'build/gspics/orig/boot_title_menu'


def full_card(folder):
    """A formatted card with one directory (not the game's) whose one file leaves FULL_FREE
    clusters free (the decomp's tools/ps2_card.py lays it out)."""
    sys.path.insert(0, str(DECOMP / 'tools'))
    import ps2_card as pc
    size = (pc.ALLOC_END - 2 - 1 - 1 - FULL_FREE) * pc.CLUSTER   # the root's two clusters, the directory's
    dst = folder / 'full.ps2'
    dst.write_bytes(pc.image_with_dir('FILLER', {'FILL': bytes(size)}))
    return dst


def in_screen(rec):
    """The record's step on the no-card screen (m[1] 2) or the cards-full one (m[1] 1, m[3] 2,
    m[5] 2), with the check running (m[0] 1)."""
    return rec[0] == 1 and (rec[1] == 2 or (rec[1] == 1 and rec[3] == 2 and rec[5] == 2))


def REC_EMPTY(s):
    """The card screen's record before 0022A460's first call (its state byte 0)."""
    return s.read(REC, 4)[0] == 0


def run(job):
    spec = JOBS[job]
    out = OUT / job
    if out.exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    gs_out = MENU_GS_OUT if spec.get('menu') else GS_OUT
    if spec.get('gs') and gs_out.exists():
        sys.exit(f'{gs_out} exists (a capture is never overwritten)')
    out.mkdir(parents=True)
    (out / 'fields').mkdir()
    tmp = Path(tempfile.mkdtemp(prefix='bootcard_'))
    cards = tmp / 'cards'
    cards.mkdir()
    card = full_card(tmp) if spec.get('full') else f2.card_for('g74', tmp)
    shutil.copyfile(card, cards / 'Mcd001.ps2')
    over = {'Folders': {'MemoryCards': str(cards)}}
    if spec.get('slot1') is False:
        over['MemoryCards'] = {'Slot1_Enable': 'false', 'Slot2_Enable': 'false'}
    elif spec['slot2']:
        shutil.copyfile(card, cards / 'Mcd002.ps2')
        over['MemoryCards'] = {'Slot1_Enable': 'true', 'Slot2_Enable': 'true',
                               'Slot1_Filename': 'Mcd001.ps2', 'Slot2_Filename': 'Mcd002.ps2'}
    else:
        over['MemoryCards'] = {'Slot1_Enable': 'true', 'Slot2_Enable': 'false', 'Slot1_Filename': 'Mcd001.ps2'}
    t0 = time.time()
    meta = dict(what='original capture: the cold boot through the card check screen', job=job, spec=spec,
                card='g74 (tools/fina2_capture.py card_for)', ini=over)
    ticks = []
    try:
        with session.ForkSession(None, log_dir=out / 'session', boundary_timeout=900.0, ini_overrides=over,
                                 label='boot_card_capture') as s:
            meta['identity'] = s.identity
            c = s._client
            end = None
            screen = None
            if spec.get('title'):
                movie_seen = False
                drawn = None        # `titlegs`: D, the first loop top with the menu in sub 2
                teardown = False
                stops = {}
                pads = {}
                fade_from = None
                for n in range(6000):
                    slots = s.read(TASK, 0x60)
                    mv = s.read(MOVIE, 4)[0]
                    ticks.append(dict(tick=n, counter=s.u32(session.FRAME_COUNTER), slots=slots.hex(), movie=mv,
                                      selector=s.read(SELECTOR, 4)[0], read_phase=s.read(READ_PHASE - 3, 4)[3],
                                      fade=s.read(FADE, 0x10).hex()))
                    movie_seen = movie_seen or mv == 1
                    if end is None and movie_seen and mv == 0 and not spec.get('gs'):
                        end = n + TITLE_AFTER
                    # the title task's movie phase (001AC070 state 1, 001AC3B0 past its state 0; the boot
                    # task's step 1 shows state 0 only), then its menu's sub 2
                    teardown = teardown or (slots[8] == 1 and slots[9] >= 1)
                    if spec.get('gs') and drawn is None and teardown and slots[8] == 2 and slots[9] == 2:
                        drawn = n
                        meta['title_drawn_tick'] = n
                        rows = TITLE_GS
                        if spec.get('menu'):
                            rows = sorted({P + d for P, _ in MENU_PADS for d in (0, 1, 2, 20)})
                            pads = {}
                            for P, b in MENU_PADS:
                                pads[drawn + P] = pads[drawn + P + 1] = b
                                pads.setdefault(drawn + P + 2, 0)
                            meta['menu_pads'] = {str(k): v for k, v in sorted(pads.items())}
                        for r in rows:     # a tick can be a stop of several rows (R + k = R' + k')
                            for k in (1, 2, 3):
                                stops.setdefault(drawn + r + k, []).append((drawn + r, k))
                        end = max(stops)
                        if spec.get('menu'):
                            end = drawn + MENU_PADS[-1][0] + 1200 + 200      # F's stops replace it
                    if spec.get('menu') and drawn is not None:
                        if n in pads:
                            s.pad(pads[n])
                        if fade_from is None and slots[8] == 2 and slots[9] == 4:
                            fade_from = n
                            meta['fade_out_tick'] = n
                            for r in MENU_FADE:
                                for k in (1, 2, 3):
                                    stops.setdefault(n + r + k, []).append((n + r, k))
                            end = max(stops)
                    for R, k in stops.get(n, ()):
                        d = gs_out / f'r{R}'
                        d.mkdir(parents=True, exist_ok=True)
                        rel = f'bootcard/gs_{R}_{k}.vram'
                        c.call('gs_vram', path=rel)
                        field = c.call('gs_field', path=f'bootcard/gs_{R}_{k}.png')
                        shutil.move(str(s.root / rel), d / f's{k}.vram')
                        shutil.move(str(s.root / f'bootcard/gs_{R}_{k}.png'), d / f's{k}.png')
                        (d / f's{k}.json').write_text(json.dumps(dict(
                            row=R + k, stop=k, tick=n, counter=s.u32(session.FRAME_COUNTER),
                            on_take=True, e80=s.u32(session.FRAME_INDEX), e88=s.u32(session.FIELD),
                            slots=slots.hex(), fade=s.read(FADE, 0x10).hex(), regs=field.get('regs'),
                            renderer=field.get('renderer'), psm=field.get('psm')), indent=1) + '\n')
                    if end is not None and n >= end:
                        break
                    s.step(1)
                meta['ticks'] = len(ticks)
                raise StopIteration
            for n in range(LIMIT):
                task = s.read(TASK, 0x20)
                row = dict(tick=n, counter=s.u32(session.FRAME_COUNTER), step=task[8], state=task[9], sub=task[10],
                           task=task.hex(), fade=s.read(FADE, 0x10).hex(), busy=s.read(BUSY, 4)[0],
                           rec=s.read(REC, 0x20).hex(), pending=struct.unpack('<i', s.read(0x241D68, 4))[0],
                           result=struct.unpack('<i', s.read(0x27C680, 4))[0])
                rel = f'bootcard/{n:05d}.png'
                try:
                    field = c.call('gs_field', path=rel)
                except Exception as e:  # noqa: BLE001  no display circuit yet (the BIOS hand-off)
                    row['field'] = dict(none=str(e))
                else:
                    row['field'] = {k: field.get(k) for k in ('width', 'height', 'psm', 'rgba_xxh3', 'regs')}
                    shutil.move(str(s.root / rel), out / 'fields' / f'{n:05d}.png')
                ticks.append(row)
                if spec.get('screen') and screen is None and in_screen(s.read(REC, 0x20)):
                    screen = n
                    meta['screen_tick'] = n
                if screen is not None and n == screen + VRAM_AT:
                    vram = c.call('gs_vram', path='bootcard/gs_vram.bin')
                    meta['gs_vram'] = {k: vram.get(k) for k in ('xxh3', 'renderer', 'renderer_warning')}
                    shutil.move(str(s.root / 'bootcard/gs_vram.bin'), out / 'gs_vram.bin')
                if screen is not None and n in (screen + SCREEN_TICKS, screen + SCREEN_TICKS + 1):
                    s.pad(['CROSS'])
                    row['pad'] = 'cross'
                elif screen is not None and n == screen + SCREEN_TICKS + 2:
                    s.pad(0)
                if spec.get('snap') and task[8] == 2 and task[9] == 3 and task[10] == 0 and REC_EMPTY(s):
                    meta['snapshot'] = s.snapshot(out / 'card_check_start')
                    break
                if end is None and task[8] == 2 and task[9] == 4:
                    end = n + AFTER
                if end is not None and n >= end:
                    break
                s.step(1)
            meta['ticks'] = len(ticks)
    except StopIteration:
        pass
    except BaseException as e:  # noqa: BLE001  a failed job is a record
        meta['error'] = f'{type(e).__name__}: {e}'
        print('  ERROR', meta['error'], flush=True)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    meta['seconds'] = round(time.time() - t0, 1)
    (out / 'ticks.json').write_text(json.dumps(ticks, indent=0) + '\n')
    (out / 'capture.json').write_text(json.dumps(meta, indent=1, default=str) + '\n')
    print(job, 'done in', meta['seconds'], 's ->', out, flush=True)


if __name__ == '__main__':
    for j in sys.argv[1:]:
        run(j)
