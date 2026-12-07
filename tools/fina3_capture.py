#!/usr/bin/env python3
"""Lane FIN-A3: ORIGINAL captures of a save at a save terminal, the options' Quit, the title and
LOAD GAME of that save (docs/FINISH_LINE.md C02, C03; capture K2).

Each job first needs the port's run of the same terminal (tools/fina3_save_finder.py <terminal>,
whose build/fina3/finder/<terminal>/out.txt holds the port's "save: pad" lines). The capture boots
the fork state slot01_title (hidden, the run lock build/.pcsx2.lock) with a card image holding
exactly the save the port's EM_START_AT=<card> loads (tools/fina2_capture.py card_for), then:
  1. the boot title's LOAD GAME and the card screen's slot-0 Yes (fina2_capture's Run.boot_load);
  2. from the control row, the port's walk and Use replayed open loop: the pad (buttons and the left
     stick's raw bytes) the port set at its frame f from control (in its trace row f + 1) goes out
     before the original's step f - 2 after the control row (a pad set before step n shows in row
     n + 3); the port's test-aid move of the player (the "save: test aid" line, port frame-end f,
     its row f + 2) is written to the player record +0xA0 / +0xB0 after the original's step f + 1:
     a CONSTRUCTED capture, the write is listed in capture.json (mappings measured on k2b_a21);
  3. from the port's frame where the terminal took the Use, the port's closed-loop prompt policy
     (src/game/em_frontend.c save_tick stage 3) mirrored on the original's memory: the key (game
     task record +8..+0x1F, D_00810040, D_008106B0..BF, 0x70003B8D, the fade's sub-state, the message
     block D_002821B0's mode / phase / +0x5C / +0x60 / +0x74), 30 stable ticks per press, the card
     screen's slot-0 Yes policy, the round LEFT, CROSS, TRIANGLE, CIRCLE, until the card screen has
     ended and control has held 60 ticks;
  4. the options' Quit (fina2_capture's MENU['quit'] frames counted from there), the title, LOAD GAME
     (CROSS at menu tick 15), the card screen's slot-0 Yes (the save just made), control, `play` ticks.
The closed loop decides on the state after the original's step (the port's frame end), so its
presses land two ticks later than the port's: the prompt segment is compared by events, not row
for row. The card image after the run is kept (card_after.ps2) for tools/compare_card_image.py.
Tables and blocks as fina2_capture's. Output decomp build/fork_refs/fina3/<job>/ (kept forever;
disc-derived: never committed).

Usage (port root, native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv):
  ../extermination-decomp/.venv/bin/python tools/fina3_capture.py <job> [<job> ...]
  ../extermination-decomp/.venv/bin/python tools/fina3_capture.py --list
"""
import json, os, re, shutil, struct, sys, tempfile, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import fina2_capture as f2  # noqa: E402
rgr, rop = f2.rgr, f2.rop
PORT, DECOMP, P = f2.PORT, f2.DECOMP, f2.P
OUT = DECOMP / 'build/fork_refs/fina3'
NAMES = {0x0080: 'LEFT', 0x4000: 'CROSS', 0x1000: 'TRIANGLE', 0x2000: 'CIRCLE', 0x0010: 'UP'}
JOBS = {
    # K2: a save at three later terminals (no test aid but the AREA21 move), then LOAD GAME of it
    'k2_a15': dict(terminal='a15s0_15', card='a15_00', play=1800),
    'k2_a16': dict(terminal='a16s1_05', card='g67', play=1800),
    'k2_a21': dict(terminal='a21s0_37', card='g79', play=1800),
    # the same after the C02 fix (the port's control one frame later: its pad lines renumbered)
    'k2b_a15': dict(terminal='a15s0_15', card='a15_00', play=1800),
    'k2b_a16': dict(terminal='a16s1_05', card='g67', play=1800),
    'k2b_a21': dict(terminal='a21s0_37', card='g79', play=1800),
    # the walk's pad one step earlier, the move one step later (rows measured on k2b_a21)
    'k2c_a15': dict(terminal='a15s0_15', card='a15_00', play=1800),
    'k2c_a16': dict(terminal='a16s1_05', card='g67', play=1800),
    'k2c_a21': dict(terminal='a21s0_37', card='g79', play=1800),    # the Use went to the recharger [38]: the
    # port then used the terminal again, which this mirror does not do (ended; AREA02 replaces it)
    'k2c_a02': dict(terminal='a02s1_03', card='g51', play=1800),
}


def port_log(terminal):
    text = (PORT / 'build/fina3/finder' / terminal / 'out.txt').read_text()
    pads = [(int(m[0]), int(m[1], 16), int(m[2], 16), int(m[3], 16))
            for m in re.findall(r'^save: pad (\d+) ([0-9A-F]{4}) ([0-9A-F]{2}) ([0-9A-F]{2})', text, re.M)]
    use = int(re.search(r'^save: the terminal took the Use at engine frame \d+, frame (\d+)', text, re.M)[1])
    moves = [(int(m[-1]), (float(m[3]), float(m[4]), float(m[5])))
             for m in re.findall(r'^save: test aid: the walk is stuck at \(([-\d.]+),([-\d.]+),([-\d.]+)\); the player '
                                 r'is put at \(([-\d.]+),([-\d.]+),([-\d.]+)\) at frame (\d+)', text, re.M)]
    return pads, use, moves


class Run(f2.Run):
    def __init__(self, s, out):
        super().__init__(s, out)
        self.pad = (0, 0x7F, 0x7F)

    def stepp(self, buttons=None, lx=None, ly=None):
        if buttons is not None:
            self.pad = (buttons, lx, ly)
        b, x, y = self.pad
        self.s.step(1, buttons=b, lx=x, ly=y)
        self.n += 1
        return self.look()

    def look(self):
        super().look()
        r = self.s.read
        self.req = r(0x008106B0, 0x10)
        self.msg = r(0x002821B0, 0x78)
        return self

    def key(self):
        m = self.msg
        u32 = lambda o: struct.unpack_from('<I', m, o)[0] & 0xFF  # noqa: E731
        return (bytes(self.task) + bytes(self.mc) + bytes(self.req) + bytes([self.spad[1], self.fade & 0xFF]) +
                bytes([u32(0), u32(4), u32(0x5C), u32(0x60), m[0x74]]))

    def in_play(self):
        return self.spad[1] == 0 and self.head[4] == 1 and self.t(8) == 3 and self.t(0xB) == 1

    def prompts(self):
        """save_tick stage 3, decided on the state after each step (the port: at the frame end)."""
        for _ in range(60):             # the port's stage 3 starts when the Use has left play
            if not self.in_play():
                break
            self.stepp(0, 0x80, 0x80)
        else:
            raise RuntimeError('the terminal did not take the Use')
        self.note('the terminal took the Use')
        st = dict(stable=0, presses=0, seen=0, done=0, ctl=0, held=0, rnd=0, rkey=-1, pkey=0)
        key = self.key()
        while True:
            mc = self.mc
            if mc[0] == 1 and not st['seen']:
                st['seen'] = 1
                self.note(f'the save card screen up (card {mc[0]} {mc[1]} {mc[2]} {mc[3]} mode {mc[0x14]})')
            if st['seen'] and not st['done'] and mc[0] != 1:
                st['done'] = 1
                self.note(f'the save card screen ends (card {mc[0]} {mc[1]} {mc[2]} {mc[3]} result +16 {mc[0x16]})')
            if st['held']:
                st['stable'] += 1
                if st['stable'] >= 2:
                    st['held'] = 0
                    st['stable'] = 0
                    key = self.key()
                    self.stepp(0, 0x80, 0x80)
                else:
                    self.stepp()
                continue
            k = self.key()
            if k != key:
                key = k
                st['stable'] = 0
                st['pkey'] += 1
            if st['done'] and self.in_play():
                st['ctl'] += 1
                if st['ctl'] >= 60:
                    self.note('save done: control held 60 ticks')
                    return
                self.stepp()
                continue
            st['ctl'] = 0
            st['stable'] += 1
            if st['stable'] < 30:
                self.stepp()
                continue
            b = 0
            if mc[0] == 1:
                screen, stp, st3, yes, cur = mc[1], mc[2], mc[3], mc[9], mc[0xA]
                if screen in (2, 4) and stp == 0:
                    b = 0x0010 if cur > 0 else 0x4000
                elif screen == 2 and stp == 1 and st3 == 1:
                    b = 0x0080 if yes == 0 else 0x4000
                elif screen == 4 and stp == 1 and st3 == 1:
                    b = 0x4000
                elif st['stable'] < 400:
                    self.stepp()
                    continue
                else:
                    b = 0x4000
            else:
                m = self.msg
                prompt = struct.unpack_from('<i', m, 0)[0] == 4 and struct.unpack_from('<i', m, 4)[0] == 1
                if self.in_play() and not st['seen']:
                    raise RuntimeError('back in play without the card screen')
                rnd = (0x0080, 0x4000, 0x1000, 0x2000)
                if st['rkey'] != st['pkey']:
                    st['rnd'] = 0
                if not prompt and st['rnd'] == 0:
                    st['rnd'] = 1
                b = rnd[st['rnd'] & 3]
                st['rnd'] = (st['rnd'] + 1) & 3
                if st['rnd'] == 0:
                    st['rnd'] = 0 if prompt else 1
                st['rkey'] = st['pkey']
            st['presses'] += 1
            if st['presses'] > 60:
                raise RuntimeError('the prompts did not end within 60 presses')
            self.note(f'save press {NAMES.get(b, hex(b))} (card {mc[0]} {mc[1]} {mc[2]} {mc[3]} yes {mc[9]} cur {mc[0xA]}, '
                      f'3B8D {self.spad[1]})')
            st['held'] = 1
            st['stable'] = 0
            self.stepp(b, 0x80, 0x80)


def run(job):
    spec = JOBS[job]
    pads, use, moves = port_log(spec['terminal'])
    out = OUT / job
    if out.exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    out.mkdir(parents=True)
    tmp = Path(tempfile.mkdtemp(prefix='fina3_'))
    card = f2.card_for(spec['card'], tmp)
    scratch = out / 'session'
    scratch.mkdir()
    t0 = time.time()
    meta = dict(what='FIN-A3 original capture (the port\'s walk replayed, its prompt policy mirrored)', job=job,
                spec=spec, state=str(rgr.TITLE), port_pads=len(pads), port_use_frame=use, writes=[])
    try:
        with rgr.GuidedSession(rgr.TITLE, scratch, card, 'replay', blocks='canonical') as s:
            c = s._client
            c.call('table_add', name='fa', path='fa.tbl', trigger='tick', spans=f2.FA)
            r = Run(s, out)
            try:
                r.boot_load()
                # 2. the walk and the Use, open loop: the port's pad of frame f (in its row f + 1's
                # D_00810E70) before step f - 2 (a pad set before step n reaches row n + 3)
                for n in range(use - 1):
                    now = [p for p in pads if p[0] - 2 <= n]
                    b, x, y = now[-1][1:] if now else (0, 0x80, 0x80)
                    r.stepp(b, x, y)
                    for f, (mx, my, mz) in moves:
                        if n == f:      # the port's frame-end f write shows in its row f + 2
                            v = struct.pack('<4f', mx, my, mz, 1.0)
                            for a in (P + 0xA0, P + 0xB0):
                                c.call('write_memory', cpu='ee', address=hex(a), data=v[:12].hex())
                                meta['writes'].append(dict(at_step=r.n, addr=hex(a), bytes=v[:12].hex(),
                                                           why='the port aid EM_START_AT_SAVE: the walk stuck, the player put'))
                            r.note(f'test aid: the player put at ({mx}, {my}, {mz}) (the port\'s frame {f})')
                r.note(f'the port\'s Use frame {use}: 3B8D {r.spad[1]}, player at {struct.unpack("<3f", s.read(0x810350, 12))}')
                # 3. the prompts and the card screen
                r.prompts()
                # 4. the options' Quit, the title, LOAD GAME of the save
                t = 0
                for f, word in f2.MENU['quit']:
                    while t < f - f2.LATENCY + 1:
                        r.stepp(0, 0x80, 0x80); t += 1
                    r.note(f'menu press {word:04X} for frame {f}')
                    r.step([f2.SWAP[word]]); r.step([f2.SWAP[word]]); t += 2
                r.pad = (0, 0x7F, 0x7F)
                r.wait(r.title, 'the title after Quit (interactive)')
                r.press_read_at(15, 0x40)
                r.card_screen()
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
            shutil.copyfile(s.card_path(), out / 'card_after.ps2')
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
