#!/usr/bin/env python3
"""Lane FIN-A2: ORIGINAL captures of a death, the game over, the title and LOAD GAME, of the
in-game options' Load and Quit, and of LOAD GAME on the clear save (docs/FINISH_LINE.md C01,
C02, L04, R01; captures K1, K9, K11).

Each job boots the fork state slot01_title (hidden, the run lock build/.pcsx2.lock) with a card
image in slot 1 that holds exactly the save the port's EM_START_AT=<name> loads (tools/ps2_card.py
over build/start_saves/<name>/slot1/<save>), or a COPY of a kept original card (K11), and plays the
same closed-loop policy as the port's fixture (src/game/em_frontend.c load_test_after_frame,
reload_world_tick, menu_tick):
  1. the boot title: DOWN, then CROSS on LOAD GAME (near the port's ticks 13 / 15: the comparison
     starts at the load's rand() reseed, so the boot's own timing is not compared);
  2. the card screen: up (title task +8 == 5, D_00810040 +0 == 1, the fade clear), 60 idle ticks,
     then the slot-0 Yes policy (screen +1, step +2, +3, yes +9, cursor +0xA: UP while the cursor
     is past slot 0, LEFT to Yes, CROSS), each press held 2 ticks then a wait for the record to
     change (30 ticks at most);
  3. control in the loaded area (0x70003B8D clear, task +0xB == 1, player +4 == 1);
  4. per job: K1 writes the pending damage +0x224 = 1000.0 at the n-th free frame (the port's
     EM_START_AT_RELOAD aid: a CONSTRUCTED capture, the write is listed in capture.json), then the
     death, the game over and the title, whose CROSS (cursor on LOAD GAME) at menu tick 15, step 2
     again, control, and `play` ticks with a neutral pad; K9 presses SELECT and the options' rows at
     the port's frames from control (k_menu_quit / k_menu_load, shifted by the pad latency and one
     row: the k9b jobs); the k1b jobs kill one free frame later than the port's count for the same
     reason (the port's control sample is one rand() frame after the original's control row); K11
     plays on from control.
Tables: rop's rows / movie and input.log, plus 'fa' per tick (task record 0x0028A750 +8..+0x1F,
D_00810040, the fade D_0028A9A0, the player head 0x008102B0, +0x220.., the position, the area
block head, 0x70003B8C, rand 0x002426C8, the pad D_00810E70, the frame index D_00810E80); the
whole block D_00810700 at each control (block_<n>.bin). Output decomp build/fork_refs/fina2/<job>/
(kept forever; disc-derived: never committed).

Usage (port root, native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv):
  ../extermination-decomp/.venv/bin/python tools/fina2_capture.py <job> [<job> ...]
  ../extermination-decomp/.venv/bin/python tools/fina2_capture.py --list
"""
import json, shutil, struct, subprocess, sys, tempfile, time
from pathlib import Path
PORT = Path(__file__).resolve().parents[1]
DECOMP = PORT.parent / 'extermination-decomp'
sys.path.insert(0, str(DECOMP / 'tools'))
import record_guided_run as rgr  # noqa: E402
rop = rgr.rop
MAIN_PORT = PORT.parent / 'extermination-recomp'
import os
OUT = Path(os.environ['FINA2_OUT']) if os.environ.get('FINA2_OUT') else DECOMP / 'build/fork_refs/fina2'   # FINA2_OUT: a diagnostic run's scratch
P = 0x8102B0
FA = [dict(name='counter', src='ee', addr='0x70003B64', len=4),
      dict(name='task', src='ee', addr='0x0028A758', len=24),
      dict(name='mc', src='ee', addr='0x00810040', len=0x18),
      dict(name='fade', src='ee', addr='0x0028A9A0', len=8),
      dict(name='head', src='ee', addr=hex(P), len=16),
      dict(name='vit', src='ee', addr=hex(P + 0x220), len=0x18),
      dict(name='pos', src='ee', addr='0x00810350', len=12),
      dict(name='area', src='ee', addr='0x00810700', len=8),
      dict(name='hp', src='ee', addr='0x00810858', len=8),
      dict(name='spad', src='ee', addr='0x70003B8C', len=4),
      dict(name='rand', src='ee', addr='0x002426C8', len=4),
      dict(name='pad', src='ee', addr='0x00810E70', len=16),
      dict(name='e80', src='ee', addr='0x00810E80', len=4)]
SWAP = {0x40: 'CROSS', 0x1000: 'UP', 0x8000: 'LEFT', 0x2000: 'RIGHT', 0x0100: 'SELECT', 0x4000: 'DOWN'}
LATENCY = 2   # a pad set before step N shows in D_00810E70 after step N + 2 (capture_title_options)
# port k_menu_quit / k_menu_load: (frame from control, game word)
MENU = {'quit': [(100, 0x100), (160, 0x1000), (200, 0x40), (250, 0x2000), (290, 0x40)],
        'load': [(100, 0x100), (160, 0x1000), (190, 0x1000), (220, 0x1000), (260, 0x40)]}


class Run:
    def __init__(self, s, out):
        self.s, self.out, self.c = s, out, s._client
        self.n, self.log, self.blocks = 0, [], 0
        self.hold, self.hold_count = None, None   # a pad held between steps (the port's EM_RELOAD_HOLD)

    def note(self, what):
        line = f'step {self.n}: {what}'
        self.log.append(line)
        print('  ' + line, flush=True)

    def look(self):
        r = self.s.read
        self.task = r(0x0028A758, 24)
        self.mc = r(0x00810040, 0x18)
        self.fade = struct.unpack('<h', r(0x0028A9A0, 4)[:2])[0]
        self.head = r(P, 8)
        self.spad = r(0x70003B8C, 4)
        return self

    def step(self, buttons=()):
        self.s.step(1, buttons=list(buttons) or ([self.hold] if self.hold else []))
        self.n += 1
        if self.hold_count is not None:
            self.hold_count -= 1
            if self.hold_count <= 0:
                self.hold, self.hold_count = None, None
        return self.look()

    def t(self, off):
        return self.task[off - 8]

    def title(self):
        return self.t(8) == 2 and self.t(9) == 2 and self.fade == 0

    def control(self):
        return self.spad[1] == 0 and self.t(0xB) == 1 and self.head[4] == 1 and self.t(8) == 3

    def free(self):
        return self.spad[1] == 0 and self.head[4] == 1

    def wait(self, cond, what, limit=30000):
        for _ in range(limit):
            if cond():
                self.note(what)
                return
            self.step()
        raise RuntimeError(f'no "{what}" within {limit} ticks')

    def press_read_at(self, k, word):
        """Idle so that `word` is read k ticks from now (k >= LATENCY), held 2 ticks."""
        for _ in range(k - LATENCY):
            self.step()
        self.step([SWAP[word]]); self.step([SWAP[word]])

    def block(self):
        self.blocks += 1
        (self.out / f'block_{self.blocks}.bin').write_bytes(self.s.read(0x00810700, 0x640))

    def card_screen(self):
        self.wait(lambda: self.t(8) == 5 and self.mc[0] == 1 and self.fade == 0, 'the card screen up')
        # lane FIN-SWEEP round 12: `card_idle` (default 60) starts the LOAD GAME later. Its end is quantized by the
        # load's disc reads (61 is absorbed: control on the same tick; 62..64 move control 3 ticks, 65 5, 67 7, 70 10),
        # and the frame index D_00810E80 flips every tick, so 62 ends the load on the other index (FINISH_LINE
        # section 68)
        for _ in range(getattr(self, 'card_idle', 60)):
            self.step()
        tries = 0
        while self.t(8) == 5:
            mc = self.mc
            screen, stp, st3, yes, cur = mc[1], mc[2], mc[3], mc[9], mc[0xA]
            word = 0
            if tries == 0 and screen == 2 and stp == 1 and st3 == 0:
                word = 0x40   # the card choice, slot 2 disabled (the guided run's sessions): D_00810042 = 1
            elif screen in (2, 4) and stp == 0:
                word = 0x1000 if cur > 0 else 0x40
            elif screen == 2 and stp == 1 and st3 == 1:
                word = 0x8000 if yes == 0 else 0x40
            elif screen == 4 and stp == 1 and st3 == 1:
                word = 0x40
            if not word:
                idle = getattr(self, 'idle_n', 0) + 1
                self.idle_n = idle
                if idle % 200 == 1:
                    self.note(f'card idle: task {self.task.hex()} card {mc.hex()} fade {self.fade}')
                if idle == 400 and os.environ.get('FINA2_POKE'):
                    self.note('diagnostic: CROSS on the stuck screen'); self.step(['CROSS']); self.step(['CROSS'])
                if idle > int(os.environ.get('FINA2_IDLE', '3000')):
                    raise RuntimeError('the card screen did not end')
                self.step()
                continue
            self.idle_n = 0
            tries += 1
            if tries > 40:
                raise RuntimeError('the card presses had no effect')
            self.note(f'card press {word:04X} (card {mc[0]} {screen} {stp} {st3} {yes} {cur})')
            before = bytes(mc)
            self.step([SWAP[word]]); self.step([SWAP[word]]); self.step()
            for _ in range(30):
                if bytes(self.mc) != before:
                    break
                self.step()
        self.note('the card screen ends')

    def options_card(self):
        """The options' Load row's card screen: the port's menu_card policy (a press every 20 frames
        at the most, while the fade is clear, held 2 frames; the screen ends when D_00810040 +0 leaves 1)."""
        self.wait(lambda: self.mc[0] == 1, 'the options card screen up')
        last, presses = -100, 0
        while self.mc[0] == 1:
            mc = self.mc
            word = 0
            if self.n - last >= 20 and self.fade == 0:
                if presses == 0 and mc[1] == 2 and mc[2] == 1 and mc[3] == 0:
                    word = 0x40   # the card choice with slot 2 disabled (see card_screen)
                elif mc[1] == 2 and mc[2] == 0:
                    word = 0x1000 if mc[0xA] > 0 else 0x40
                elif mc[1] == 2 and mc[2] == 1 and mc[3] == 1:
                    word = 0x8000 if mc[9] == 0 else 0x40
            if word:
                presses += 1
                last = self.n
                self.note(f'options card press {word:04X} (card {mc[0]} {mc[1]} {mc[2]} {mc[3]} {mc[9]} {mc[0xA]})')
                self.step([SWAP[word]]); self.step([SWAP[word]])
            else:
                self.step()
            if presses > 40 or self.n - last > 3000:
                raise RuntimeError('the options card screen did not end')
        self.note('the options card screen ends')

    def boot_load(self):
        self.look()
        self.wait(self.title, 'the boot title (interactive)')
        self.press_read_at(9, 0x4000)    # DOWN to LOAD GAME (the port: tick 13; the events align the two)
        for _ in range(3):
            self.step()
        self.step(['CROSS'])             # its CROSS, one tick (the port's fixture: one tick)
        self.card_screen()
        self.hold = getattr(self, 'hold_from_load', None)
        self.wait(self.control, 'control in the loaded area')
        if self.hold:
            self.hold_count = 300
        self.block()


def card_for(name, folder):
    """A card image with exactly the port's start save <name> (ps2_card.py), or a kept card's copy."""
    if name.endswith('.ps2'):
        src = DECOMP / name
        dst = folder / 'card.ps2'
        shutil.copyfile(src, dst)           # never the original file
        return dst
    if name.startswith('x_'):           # lane LASTSTATES: a constructed card (tools/finc_arsenal.py cards: the
        saves = list((PORT / 'build/finc/cards' / name / 'slot1').iterdir())   # port's EM_START_AT_DIR save)
    else:
        saves = list((MAIN_PORT / 'build/start_saves' / name / 'slot1').iterdir())
    assert len(saves) == 1, saves
    dst = folder / 'card.ps2'
    subprocess.run([sys.executable, str(DECOMP / 'tools/ps2_card.py'), str(dst), str(saves[0])], check=True)
    return dst


class Session(rgr.GuidedSession):
    """FINA2_SLOT2=1 (not used by the kept captures): a formatted, empty card in slot 2 as well, as
    the port's host card answers both ports. The guided run's sessions disable slot 2, and with it the
    original enters the card choice with D_00810042 = 1 where the port has 0; with slot 2 on, the
    original's check of the choice's port 0 ended on error screen 0 (the format word) in the
    2026-11-20 diagnostic run, so the kept captures use the guided run's one-card session."""
    def config(self):
        cfg = super().config()
        cards = Path(os.path.realpath(self._fs.dir / 'cards'))
        subprocess.run([sys.executable, str(DECOMP / 'tools/ps2_card.py'), str(cards / 'Mcd002.ps2')], check=True)
        cfg.ini_overrides.setdefault('MemoryCards', {})['Slot2_Enable'] = 'true'
        return cfg


JOBS = {
    # K1: the forced death (constructed: +0x224 = 1000.0 at the n-th free frame), the reload, 1800 ticks
    'k1_g74': dict(card='g74', kind='reload', kill=60, play=1800),       # AREA20 arrival
    'k1_g63': dict(card='g63', kind='reload', kill=60, play=1800),       # AREA16 sub 1
    'k1_g42': dict(card='g42', kind='reload', kill=30, play=1800),       # AREA18 arrival, on the slide
    # C02: the first moving frame after a LOAD GAME (UP held from the card screen's end)
    'c02_hold_g74': dict(card='g74', kind='reload', kill=400, play=300, hold='UP'),
    # K1 with the kill one frame later: the port aid counts its free frames from its own control
    # detection, whose sample is one rand() frame after the original's control row (C02's +0 / +4)
    'k1b_g74': dict(card='g74', kind='reload', kill=61, play=1800),
    'k1b_g63': dict(card='g63', kind='reload', kill=61, play=1800),
    'k1b_g42': dict(card='g42', kind='reload', kill=31, play=1800),
    # K9: the in-game options
    'k9_load_g74': dict(card='g74', kind='load', play=600),
    'k9_quit_g74': dict(card='g74', kind='quit', play=600),
    # the same with the presses one row later (the port's menu frames count from its own control)
    'k9b_load_g74': dict(card='g74', kind='load', play=600),
    'k9b_quit_g74': dict(card='g74', kind='quit', play=600),
    # K11: LOAD GAME on the clear save (a copy of the guided run's NG+ card)
    'k11_ngplus': dict(card='build/guided_play/g80_area21_ending/card_end.ps2', kind='play', play=7200),
}


def run(job):
    spec = JOBS[job]
    out = OUT / job
    if out.exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    out.mkdir(parents=True)
    tmp = Path(tempfile.mkdtemp(prefix='fina2_'))
    card = card_for(spec['card'], tmp)
    state = rgr.TITLE
    scratch = out / 'session'
    scratch.mkdir()
    t0 = time.time()
    meta = dict(what='FIN-A2 original capture (a closed-loop policy mirroring the port fixture)', job=job,
                spec=spec, state=str(state), writes=[])
    try:
        with (Session if os.environ.get('FINA2_SLOT2') else rgr.GuidedSession)(state, scratch, card, 'replay', blocks='canonical') as s:
            c = s._client
            c.call('table_add', name='fa', path='fa.tbl', trigger='tick', spans=FA)
            r = Run(s, out)
            r.hold_from_load = spec.get('hold')
            try:
                r.boot_load()
                kind = spec['kind']
                if kind == 'reload':
                    k = 0
                    while True:
                        if r.free():
                            k += 1
                            if k == spec['kill']:
                                break
                        r.step()
                    addr = P + 0x224
                    c.call('write_memory', cpu='ee', address=hex(addr), data=struct.pack('<f', 1000.0).hex())
                    meta['writes'].append(dict(at_step=r.n, addr=hex(addr), bytes=struct.pack('<f', 1000.0).hex(),
                                               why='the port aid EM_START_AT_RELOAD: pending health damage 1000'))
                    r.note(f'pending damage 1000 written at free frame {k}')
                    r.step()
                    r.wait(r.title, 'the title after the game over (interactive)')
                    r.note(f'title cursor word +0x1C {struct.unpack_from("<H", r.task, 0x14)[0]}')
                    r.press_read_at(15, 0x40)
                    r.card_screen()
                    r.wait(r.control, 'control again')
                    r.block()
                elif kind in ('load', 'quit'):
                    t = 0
                    for f, word in MENU[kind]:
                        while t < f - LATENCY + 1:   # + 1: the port's frame 0 is one row after this control row
                            r.step(); t += 1
                        r.note(f'menu press {word:04X} for frame {f} from control')
                        r.step([SWAP[word]]); r.step([SWAP[word]]); t += 2
                    if kind == 'quit':
                        r.wait(r.title, 'the title after Quit (interactive)')
                        r.press_read_at(15, 0x40)
                        r.card_screen()
                    else:
                        r.options_card()
                    r.wait(r.control, 'control again')
                    r.block()
                for _ in range(spec['play']):
                    r.step()
                r.note('end')
            except BaseException as e:
                meta['error'] = f'{type(e).__name__}: {e}'
                print('  ERROR', meta['error'], flush=True)
            meta['steps'], meta['log'] = r.n, r.log
            c.call('table_remove', name='fa')
            rop.disarm(c, s.root, out)
            for ext in ('.tbl', '.tbl.json'):
                shutil.copyfile(s.root / f'fa{ext}', out / f'fa{ext}')
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
        shutil.rmtree(scratch, ignore_errors=True)
    meta['seconds'] = round(time.time() - t0, 1)
    (out / 'capture.json').write_text(json.dumps(meta, indent=1) + '\n')
    print(job, 'done in', meta['seconds'], 's ->', out, flush=True)


if __name__ == '__main__':
    if sys.argv[1:] == ['--list']:
        for k, v in JOBS.items():
            print(k, v)
        sys.exit(0)
    for j in sys.argv[1:]:
        run(j)
