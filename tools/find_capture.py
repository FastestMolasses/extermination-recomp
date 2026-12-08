#!/usr/bin/env python3
"""Lane FIN-D: ORIGINAL captures of enemy states and the creature grabs no recording reached
(docs/FINISH_LINE.md C09, C10, L03; capture K7 / K8), Claude driving the original with a scripted pad.

Each job boots the fork state slot01_title (hidden, the run lock build/.pcsx2.lock) with a card image
in slot 1 that holds exactly the save the port's EM_START_AT=<card> loads (tools/fina2_capture.py's
card_for and boot_load: the title's LOAD GAME, the card screen's slot-0 Yes policy, control), then plays
an EMA1 pad script (the port's EM_START_AT_PAD format: "<frame> <EM_PAD_* hex> <lx> <ly>" rows, frame 0
= control) for `play` ticks: pad row f is set before step f - LATENCY + 1 (the latency FIN-A2 measured;
the + 1 because the port's frame 0 is one row after the original's control row), plus the job's `delay`
(3 for the pressing jobs: the port's EM_START_AT_PAD row 0 is read 6 ticks after its control row), so the game
reads it in the same frame from control as the port. No memory is written: these are played, not constructed.

Tables: 'fa' (tools/fina2_capture.py's tick table: the game task, the card record, the fade, the
player's head, vitals, position, area bytes, health, 0x70003B8C, rand(), the pad word, the frame index)
and 'cr' per tick: the creature records the job names (actor pool 0x007A5640 + i * 0x2F0: the head
+0..+0xF, the HP halfword +0x34 and the mailbox +0x36, the position +0xB0..+0xBB), and the player's
+0x0D / +0x1F0 / +0x25F (the grab's kind and latch). Output decomp build/fork_refs/find/<job>/ (kept
forever; disc-derived: never committed; a job's `dir` puts it in fork_refs/<dir>/ and its GS memory in
gspics/orig/<dir>/<job>/). Compare with tools/find_compare.py.

Usage (port root, native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv):
  ../extermination-decomp/.venv/bin/python tools/find_capture.py <job> [<job> ...]
  ../extermination-decomp/.venv/bin/python tools/find_capture.py --list
"""
import json, os, shutil, sys, tempfile, time
from pathlib import Path
PORT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PORT / 'tools'))
import fina2_capture as fa2  # noqa: E402  (its card_for, Run, FA, the decomp's record_guided_run)
rgr, rop = fa2.rgr, fa2.rop
DECOMP = fa2.DECOMP
OUT = DECOMP / 'build/fork_refs/find'
GS_ORIG = DECOMP / 'build/gspics/orig'
POOL, REC = 0x007A5640, 0x2F0
P = 0x8102B0


def pad_rows(name, play):
    """The pad script <name> (idle | mash), one (buttons, lx, ly) per frame."""
    kind = name
    rows = []
    for f in range(play):
        if kind == 'idle':
            rows.append((0, 128, 128))
        elif kind == 'mash':        # CROSS / CIRCLE alternating every 3 frames, stick neutral
            rows.append((0x4000 if (f // 3) % 2 == 0 else 0x2000, 128, 128))
        else:
            raise SystemExit(f'unknown pad kind {kind}')
    return rows


def write_ema1(name, play, path):
    """The same script for the port's EM_START_AT_PAD."""
    rows = pad_rows(name, play)
    lines, last = [f'EMA1 1 {play} 1'], None
    for f, r in enumerate(rows):
        if r != last:
            lines.append(f'{f} {r[0]:x} {r[1]} {r[2]}')
            last = r
    Path(path).write_text('\n'.join(lines) + '\n')


JOBS = {
    # C09 / L03 kind 3: AREA14 entry 1 (card g43), a heavy beast 00141D20 47 units away; stand still:
    # it closes in, grabs (hit +3 6 -> +0xD 3: 00221630 hold, 002217C0 throw) and the player dies
    'd_g43_idle': dict(card='g43', pad='idle', play=2400, records=(16, 17), kinds='141d20'),
    # L03 kind 4 and the break-free: AREA03 (card g55), a leaper 0013D2D0 15 units away; CROSS / CIRCLE
    # mashed: its grab (+3 5 -> 00221C70) and the shake count 001754E0(8) that frees the player
    'd_g55_mash': dict(card='g55', pad='mash', play=2400, records=(6, 7, 8, 9, 10), kinds='13d2d0'),
    # the same with the pad later (d_g55_mash's pad reached the game 3 ticks before the port's; the idle
    # jobs press nothing, so only the pressing jobs need it)
    'd_g55_mash2': dict(card='g55', pad='mash', play=2400, records=(6, 7, 8, 9, 10), kinds='13d2d0', delay=4),
    # delay 3: the port's pad row 0 reaches D_00810E70 at its control row + 6, the rows compared with the
    # original's control row + 5 (find_compare's one-row shift): d_g55_mash2's 4 was one tick late
    'd_g55_mash3': dict(card='g55', pad='mash', play=2400, records=(6, 7, 8, 9, 10), kinds='13d2d0', delay=3),
    # L03 kind 2 / C10: AREA01 sub 1 (card g50), the flyers 001383C0 and the Gunners 00147390; stand
    # still: a Gunner's grab (+3 7 -> 00220D30 hold, 00221060 throw) and the death
    'd_g50_idle': dict(card='g50', pad='idle', play=2400, records=(10, 11, 12, 13, 14, 15), kinds='1383c0,147390'),
    # FIN-H: AREA04 sub 1 entry 2 (card a04c_00), stand still: about 2160 frames on the two fountains
    # 001BECC0 [21] / [22] are struck, start the emitter 001C1500 (kind 0) and run its step 001C1570 for
    # ~210 frames (state 2) before they close (state 3). `span` adds each record's emitter block
    # +0x1F0..+0x22F (p = +0x1F0: +0x20 the radius phase, +0x24 the life, +0x34 the seed, +0x38 the tick,
    # +0x3C the kind) to 'cr'; `gs` keeps the GS memory at the loop tops R + 1 .. R + 3 of rows R
    # (decomp build/gspics/orig/<job>/r<R>/, tools/compare_gs_frame.py), under the software renderer.
    # lane FIN-SWEEP round 9: `shift` 0 for every a04c_00 job: after this card's LOAD GAME the port's control row is the
    # original's (no FIN-A2 one-row offset), and with that pairing find_compare finds every tick equal (rand, health,
    # position, the records' work blocks) with the port's own rand() stream; do not pass --capture-rands here (it sets each
    # frame's rand() state to the one of two frames earlier and sends the Gunner [15] elsewhere; FINISH_LINE.md section 58)
    'h_a04c_idle': dict(card='a04c_00', pad='idle', shift=0, play=2420, records=(21, 22), kinds='1becc0',
                        span=(0x1F0, 0x40), gs=(2180, 2250, 2330)),
    # lane FIN-SWEEP round 7 (FINISH_LINE.md L10, the held face): h_a04c_idle again with the fork's GS dump at
    # two of its rows, for the replay split (the original's GS stream through the port's CPU GS model)
    'h_a04c_gs': dict(card='a04c_00', pad='idle', shift=0, play=2260, records=(21, 22), kinds='1becc0',
                      span=(0x1F0, 0x40), gs=(2180, 2250), gs_dump=True),
    # lane FIN-SWEEP round 8 (the held face): h_a04c_gs again with every rand() call (0x00122BB8) from its
    # first tick: the state before the call, the caller's return address and the loop counter (`rand_calls`:
    # table 'rn', a PC-triggered table, an inline probe with no observer effect: the fork's EXACTNESS OBS-02);
    # the port's EM_RAND_TRACE compares call for call
    'h_a04c_rand': dict(card='a04c_00', pad='idle', shift=0, play=2260, records=(21, 22), kinds='1becc0',
                        span=(0x1F0, 0x40), rand_calls=True),
    # and with the effect manager's 0x80 particle records D_007709C0 (0x90 each, 001F40C0's sweep) and
    # D_00275C40 / D_00275C44 per tick (`fx_records`: table 'fx'), for the port's EM_GS_DUMP_AT .particles
    'h_a04c_fx': dict(card='a04c_00', pad='idle', shift=0, play=2260, records=(21, 22), kinds='1becc0',
                      span=(0x1F0, 0x40), fx_records=True),
    # lane FIN-SWEEP round 9 (the held face): the port's grey sprites and strips at row 2250 are the AREA04 sub 1
    # Gunner [15]'s beam (00148B40's 001B3C30 timers: the bolt 001E2BA0, the hit 0x80000003 with its ring decal
    # 001F0460(0), the flash node); this job keeps [15] (head, HP, position, its work block +0x1F0..+0x27F) beside
    # the fountains and the ring lanes D_0028F700 + 0x4DBEC0 (7 x 32 slots of 0x60, 001F0720's) with their write
    # indices D_0081F950 per tick (`lanes`: table 'ln')
    'h_a04c_g15': dict(card='a04c_00', pad='idle', shift=0, play=2260, records=(15, 21, 22), kinds='1becc0,147390',
                       span=(0x1F0, 0x90), lanes=True),
    # lane FIN-SWEEP round 10 (the held face, row 2180): h_a04c_gs's dump of row 2180 began 13 primitives into its
    # field; the dump from loop top 2180 (row 2179) holds the field port frame 2181 draws (section 50's pairing)
    'h_a04c_gs2179': dict(card='a04c_00', pad='idle', shift=0, play=2190, records=(21, 22), kinds='1becc0',
                          span=(0x1F0, 0x40), gs=(2179,), gs_dump=True),
    # FIN-H: AREA13 sub 9 (card a13c_03, the route beat "blast"), stand still: the player drifts into the
    # blast effect 0x828F40 [31] whose +0x34 contact word is the empty 0x828F30 (001A8660 calls it)
    'h_a13c_idle': dict(card='a13c_03', pad='idle', play=900, records=(31,), kinds='828f40'),
    # lane PAGEWALK (FINISH_LINE L15): AREA17 (card g47, the Roger scene), stand still: the creature
    # 00133E30 [58] about 108 units away opens its haze 001E04E0 (a list with its own draw environment,
    # the texture 0x258000, drawn as a pass) ~1045 frames from control in the port; the fields drawn
    # with it. Kept in decomp build/fork_refs/pagewalk/ and build/gspics/orig/pagewalk/.
    'pw_g47_idle': dict(card='g47', pad='idle', play=1200, records=(58,), kinds='133e30', dir='pagewalk',
                        gs=(1000, 1050, 1080, 1110)),
    # the same, longer (the original's course with its own rand() opens no haze in pw_g47_idle's 1200
    # ticks): its rand() words feed the port (find_compare --capture-rands) to find the haze rows
    'pw_g47_long': dict(card='g47', pad='idle', play=3000, records=(58,), kinds='133e30', dir='pagewalk'),
}


def gs_take(job):
    """The job's folder under decomp build/gspics/orig (its `dir` first, as its capture's)."""
    d = JOBS[job].get('dir')
    return f'{d}/{job}' if d else job


def cr_spans(records, span=None):
    spans = [dict(name='p0d', src='ee', addr=hex(P + 0x0D), len=1),
             dict(name='p1f0', src='ee', addr=hex(P + 0x1F0), len=2),
             dict(name='p25f', src='ee', addr=hex(P + 0x25F), len=1)]
    for i in records:
        a = POOL + i * REC
        spans += [dict(name=f'r{i}h', src='ee', addr=hex(a), len=0x10),
                  dict(name=f'r{i}hp', src='ee', addr=hex(a + 0x34), len=4),
                  dict(name=f'r{i}p', src='ee', addr=hex(a + 0xB0), len=12)]
        if span:
            spans.append(dict(name=f'r{i}x', src='ee', addr=hex(a + span[0]), len=span[1]))
    return spans


def run(job):
    spec = JOBS[job]
    out = DECOMP / 'build/fork_refs' / spec.get('dir', 'find') / job
    if out.exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    out.mkdir(parents=True)
    tmp = Path(tempfile.mkdtemp(prefix='find_'))
    card = fa2.card_for(spec['card'], tmp)
    rows = pad_rows(spec['pad'], spec['play'])
    write_ema1(spec['pad'], spec['play'], out / 'pad.ema')
    scratch = out / 'session'
    scratch.mkdir()
    t0 = time.time()
    meta = dict(what='FIN-D original capture (title, LOAD GAME of the port\'s start card, a scripted pad)',
                job=job, spec=spec, state=str(rgr.TITLE), writes=[], latency=fa2.LATENCY)
    gs = sorted(spec.get('gs', ()))
    if gs:   # the software renderer keeps the drawn pixels in GS memory (capture_gs_original.py)
        os.environ['GUIDED_REPLAY_RENDERER'] = '13'
    try:
        with rgr.GuidedSession(rgr.TITLE, scratch, card, 'replay', blocks='canonical') as s:
            c = s._client
            c.call('table_add', name='fa', path='fa.tbl', trigger='tick', spans=fa2.FA)
            c.call('table_add', name='cr', path='cr.tbl', trigger='tick',
                   spans=cr_spans(spec['records'], spec.get('span')))
            if spec.get('rand_calls'):   # every rand() call: the state word before it, the caller, the counter
                c.call('table_add', name='rn', path='rn.tbl', trigger=dict(pc=0x00122BB8, cpu='ee'),
                       spans=[dict(name='state', src='ee', addr='0x002426C8', len=4),
                              dict(name='ra', src='regs_ee', addr=hex(31 * 16), len=4),
                              dict(name='counter', src='ee', addr='0x70003B64', len=4)],
                       max_rows=1 << 20)
            if spec.get('fx_records'):   # the particle records and the two globals, per tick
                c.call('table_add', name='fx', path='fx.tbl', trigger='tick',
                       spans=[dict(name='rec', src='ee', addr='0x007709C0', len=0x80 * 0x90),
                              dict(name='g', src='ee', addr='0x00275C40', len=8)])
            if spec.get('lanes'):   # the ring lanes 0..6 and their write indices, per tick
                c.call('table_add', name='ln', path='ln.tbl', trigger='tick',
                       spans=[dict(name='ring', src='ee', addr='0x0076B5C0', len=7 * 0xC00),
                              dict(name='idx', src='ee', addr='0x0081F950', len=0x1C)])
            r = fa2.Run(s, out)
            try:
                r.boot_load()
                r.note('pad script from control')
                n0 = r.n
                # row f is read at frame f from control + the delay (see the docstring)
                shift = fa2.LATENCY - 1 - spec.get('delay', 0)
                for k in range(spec['play'] + shift):
                    f = k + shift
                    b, lx, ly = rows[f] if 0 <= f < len(rows) else (0, 128, 128)
                    # the libpad mask is the port's EM_PAD_* order; a neutral stick is the session's 0x7F
                    s.step(1, buttons=b, lx=0x7F if lx == 128 else lx, ly=0x7F if ly == 128 else ly)
                    r.n += 1
                    r.look()
                    for R in gs:
                        k = r.n - n0 - R
                        if 1 <= k <= 3:
                            d = GS_ORIG / gs_take(job) / f'r{R}'
                            d.mkdir(parents=True, exist_ok=True)
                            rel = f'gsp_{R}_{k}.vram'
                            c.call('gs_vram', path=rel, timeout=120)
                            field = c.call('gs_field', path=f'gsp_{R}_{k}.png', timeout=120)
                            os.replace(s.root / rel, d / f's{k}.vram')
                            os.replace(s.root / f'gsp_{R}_{k}.png', d / f's{k}.png')
                            # lane FIN-SWEEP round 7: `gs_dump` also keeps the fork's GS dump of three fields from
                            # loop top R + 1 (s1.gs.zst, capture_gs_original.py --gs-dump's rule: the replay split)
                            if spec.get('gs_dump') and k == 1:
                                c.call('gs_dump', path=f'gsp_{R}', frames=3, timeout=120)
                            if spec.get('gs_dump') and k == 3 and (s.root / f'gsp_{R}.gs.zst').exists():
                                os.replace(s.root / f'gsp_{R}.gs.zst', d / 's1.gs.zst')
                            (d / f's{k}.json').write_text(json.dumps(dict(
                                row=R + k, stop=k, tick=r.n - n0, on_take=True, regs=field.get('regs'),
                                renderer=field.get('renderer'), psm=field.get('psm')), indent=1) + '\n')
                r.note('end')
            except BaseException as e:
                meta['error'] = f'{type(e).__name__}: {e}'
                print('  ERROR', meta['error'], flush=True)
            meta['steps'], meta['log'] = r.n, r.log
            tables = ('fa', 'cr') + (('rn',) if spec.get('rand_calls') else ()) + \
                (('fx',) if spec.get('fx_records') else ()) + (('ln',) if spec.get('lanes') else ())
            for t in tables:
                c.call('table_remove', name=t)
            rop.disarm(c, s.root, out)
            for t in tables:
                for ext in ('.tbl', '.tbl.json'):
                    shutil.copyfile(s.root / f'{t}{ext}', out / f'{t}{ext}')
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
    if sys.argv[1:2] == ['--ema1']:            # --ema1 <job> <file>: the job's pad for the port
        spec = JOBS[sys.argv[2]]
        write_ema1(spec['pad'], spec['play'], sys.argv[3])
        sys.exit(0)
    for j in sys.argv[1:]:
        run(j)
