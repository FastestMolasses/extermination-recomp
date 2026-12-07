#!/usr/bin/env python3
"""ORIGINAL captures of a memory card taken out (docs/SAVE_GAME.md section 5, "A card taken
out"; docs/FINISH_LINE.md section 8.1): what the card server answers the game's libmc calls when
slot 1 holds no card, and what the game then shows, at the boot title's LOAD GAME, at the in-game
options' Load row and at a save terminal.

The card is pulled with the fork's card re-seat (`card_reseat`: the slot answers as empty for
`frames` vsyncs, then the card comes back "not ready"; the input log marks it), the same as a
player taking the card out. Each job boots the fork state slot01_title (hidden, the run lock
build/.pcsx2.lock) with a card image holding the port's start save (tools/fina2_capture.py
card_for), as lanes FIN-A2 / FIN-A3 did:

  nc_title    (nc_title_b, nc_title_c) the card out from the first vsync; the boot title's LOAD GAME; the card screen
              observed, CROSS every 120 ticks, until the title or 1500 ticks
  nc_options  LOAD GAME of g74 with the card in; at control the card out; the options' Load row
              (FIN-A2's frames); the card screen observed as above
  nc_save     LOAD GAME of g51 with the card in; the port's walk to the terminal a02s1_03 (FIN-A3's
              k2c_a02, the port finder's out.txt from build/fina3/finder, here or in the main
              checkout); the card out at the Use; FIN-A3's prompt policy, bounded
  nc_save_mid as nc_save, with the card in until the save card screen's final Yes, then out (the
              card removed while the save writes)

Tables: FIN-A2's 'fa' per tick, plus 'mc' per tick: the libmc words D_00241D68 (the pending
command), D_0027C680 (Sync's result), the card helpers' globals D_00275C58..6F,
D_00264E30..3B, D_00275840..47 (em_memcard_globals), and the card screen's record
D_00810040..BF (the card check 002280F0 has GetInfo store the type at +0x58 and the format at
+0x60), and GetInfo's reply buffer D_0027B5C0 with the pointers D_0027B0E8..F0 its end callback
00114930 stores words 0, 1 and 0x24 through (type, free, format). nc_title was captured before the
record span was added, nc_title_b before the reply span; nc_title_c repeats it with both. Output decomp
build/fork_refs/card_missing/<job>/ (kept forever; disc-derived: never committed).

Usage (port root, native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv):
  ../extermination-decomp/.venv/bin/python tools/card_missing_capture.py <job> [<job> ...]
"""
import json, shutil, struct, sys, tempfile, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import fina2_capture as f2  # noqa: E402
import fina3_capture as f3  # noqa: E402
rgr, rop = f2.rgr, f2.rop
PORT, DECOMP = f2.PORT, f2.DECOMP
OUT = DECOMP / 'build/fork_refs/card_missing'
MC = [dict(name='pending', src='ee', addr='0x00241D68', len=4),
      dict(name='result', src='ee', addr='0x0027C680', len=4),
      dict(name='c58', src='ee', addr='0x00275C58', len=0x18),
      dict(name='e30', src='ee', addr='0x00264E30', len=0xC),
      dict(name='s840', src='ee', addr='0x00275840', len=8),
      dict(name='rec', src='ee', addr='0x00810040', len=0x80),
      dict(name='reply', src='ee', addr='0x0027B5C0', len=0x94),
      dict(name='ptrs', src='ee', addr='0x0027B0E8', len=0xC)]
OUT_FRAMES = 3600
JOBS = {'nc_title': dict(card='g74'), 'nc_title_b': dict(card='g74'), 'nc_title_c': dict(card='g74'), 'nc_options': dict(card='g74'),
        'nc_save': dict(card='g51', terminal='a02s1_03'), 'nc_save_mid': dict(card='g51', terminal='a02s1_03')}


def port_log(terminal):
    """FIN-A3's port finder output, from this checkout or the main one."""
    for root in (PORT, f2.MAIN_PORT):
        if (root / 'build/fina3/finder' / terminal / 'out.txt').exists():
            f3.PORT = root
            return f3.port_log(terminal)
    raise FileNotFoundError(f'no build/fina3/finder/{terminal}/out.txt (run tools/fina3_save_finder.py {terminal})')


class Run(f3.Run):
    def look(self):
        super().look()
        r = self.s.read
        self.words = (struct.unpack('<i', r(0x00241D68, 4))[0], struct.unpack('<i', r(0x0027C680, 4))[0])
        return self

    def pull(self, meta):
        self.s._client.call('card_reseat', port=0, slot=0, frames=OUT_FRAMES, after_vsyncs=1)
        meta['card_out'] = dict(at_step=self.n, frames=OUT_FRAMES)
        self.note(f'the card taken out for {OUT_FRAMES} vsyncs')

    def watch(self, limit=1500, every=120, until=None):
        """The screens with no card: libmc changes noted, CROSS every `every` ticks."""
        last = None
        for i in range(limit):
            key = (self.words, bytes(self.mc[:4]), self.mc[9], self.mc[0xA], self.mc[0x16])
            if key != last:
                self.note(f'libmc pending {self.words[0]} result {self.words[1]}; card {self.mc.hex()}')
                last = key
            if until and until():
                self.note('the watch ends: ' + until.__name__)
                return
            if i and i % every == 0:
                self.step(['CROSS']); self.step(['CROSS'])
            else:
                self.step()
        self.note(f'the watch ends after {limit} ticks')


def run(job):
    spec = JOBS[job]
    out = OUT / job
    if out.exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    pads = use = moves = None
    if 'terminal' in spec:
        pads, use, moves = port_log(spec['terminal'])
    out.mkdir(parents=True)
    tmp = Path(tempfile.mkdtemp(prefix='cardmiss_'))
    card = f2.card_for(spec['card'], tmp)
    scratch = out / 'session'
    scratch.mkdir()
    t0 = time.time()
    meta = dict(what='original capture: the memory card taken out (card_reseat)', job=job, spec=spec,
                state=str(rgr.TITLE), writes=[])
    try:
        with rgr.GuidedSession(rgr.TITLE, scratch, card, 'replay', blocks='canonical') as s:
            c = s._client
            c.call('table_add', name='fa', path='fa.tbl', trigger='tick', spans=f2.FA)
            c.call('table_add', name='mc', path='mc.tbl', trigger='tick', spans=MC)
            r = Run(s, out)
            try:
                if job in ('nc_title', 'nc_title_b', 'nc_title_c'):
                    r.pull(meta)
                    r.look()
                    r.wait(r.title, 'the boot title (interactive)')
                    r.press_read_at(9, 0x4000)
                    for _ in range(3):
                        r.step()
                    r.step(['CROSS'])
                    r.watch(until=lambda: r.title() and r.n > 400)
                elif job == 'nc_options':
                    r.boot_load()
                    r.pull(meta)
                    t = 0
                    for f, word in f2.MENU['load']:
                        while t < f - f2.LATENCY + 1:
                            r.step(); t += 1
                        r.note(f'menu press {word:04X} for frame {f} from control')
                        r.step([f2.SWAP[word]]); r.step([f2.SWAP[word]]); t += 2
                    r.watch()
                else:
                    r.boot_load()
                    for n in range(use - 1):
                        now = [p for p in pads if p[0] - 2 <= n]
                        b, x, y = now[-1][1:] if now else (0, 0x80, 0x80)
                        r.stepp(b, x, y)
                        for f, (mx, my, mz) in moves:
                            if n == f:
                                v = struct.pack('<4f', mx, my, mz, 1.0)
                                for a in (f2.P + 0xA0, f2.P + 0xB0):
                                    c.call('write_memory', cpu='ee', address=hex(a), data=v[:12].hex())
                                    meta['writes'].append(dict(at_step=r.n, addr=hex(a), bytes=v[:12].hex(),
                                                               why='the port aid EM_START_AT_SAVE (FIN-A3)'))
                    if job == 'nc_save':
                        r.pull(meta)
                        try:
                            r.prompts()
                        except RuntimeError as e:
                            r.note(f'the prompt policy stopped: {e}')
                        r.watch(limit=900)
                    else:
                        # the card in until the card screen's final Yes (screen 2, step 1, sub 1, cursor
                        # on Yes): pulled on the step that presses it
                        pulled = [False]
                        stepp = r.stepp

                        def stepp_pull(buttons=None, lx=None, ly=None):
                            mc = r.mc
                            if (not pulled[0] and buttons == 0x4000 and mc[0] == 1 and mc[1] == 2 and mc[2] == 1
                                    and mc[3] == 1 and mc[9] != 0):
                                r.pull(meta)
                                pulled[0] = True
                            return stepp(buttons, lx, ly)
                        r.stepp = stepp_pull
                        try:
                            r.prompts()
                        except RuntimeError as e:
                            r.note(f'the prompt policy stopped: {e}')
                        r.stepp = stepp
                        r.watch(limit=900)
                r.note('end')
            except BaseException as e:  # noqa: BLE001  a failed job is a record
                meta['error'] = f'{type(e).__name__}: {e}'
                print('  ERROR', meta['error'], flush=True)
            meta['steps'], meta['log'] = r.n, r.log
            for name in ('fa', 'mc'):
                c.call('table_remove', name=name)
            rop.disarm(c, s.root, out)
            for name in ('fa', 'mc'):
                for ext in ('.tbl', '.tbl.json'):
                    shutil.copyfile(s.root / f'{name}{ext}', out / f'{name}{ext}')
            shutil.copyfile(s.card_path(), out / 'card_after.ps2')
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
        shutil.rmtree(scratch, ignore_errors=True)
    meta['seconds'] = round(time.time() - t0, 1)
    (out / 'capture.json').write_text(json.dumps(meta, indent=1) + '\n')
    print(job, 'done in', meta['seconds'], 's ->', out, flush=True)


if __name__ == '__main__':
    for j in sys.argv[1:]:
        run(j)
