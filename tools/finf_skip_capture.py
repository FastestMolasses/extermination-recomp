#!/usr/bin/env python3
"""Lane FIN-F: ORIGINAL captures of story-scene skips (START while 0x70003B91 == 1) from Claude's
guided takes (docs/FINISH_LINE.md C08, capture K6), Claude driving the original, played not
constructed: no memory is written.

  scan <take>      replays the kept guided take (its start state, card and pad, exactly as
                   `record_guided_run.py verify` does) with a per-tick table of 0x70003B8C..93, the
                   transition substate D_0028A9A0 and the area bytes, and lists every rise of 3B91
                   to 1 with its first accepting tick (3B91 == 1 and D_0028A9A0 == 0, 001AE6B0's
                   rule). Output decomp build/fork_refs/finf/scan_<take>/.
  reload <job>     the boot title's LOAD GAME of the port's start card (fina2_capture's policy), START
                   `delay` rows after the first accepting row of the scene the load starts, a neutral
                   pad; the same table as `skip`.
  skip <job>       replays the take's pad up to the job's press, then START for 2 ticks and a
                   neutral pad for `after` ticks past the press: per tick the skip fields of
                   tools/test_cutscene_skip.py (3B8C..93, the substate, the player's +4 / +5 / +1F0 /
                   +20C / +2F3 / +34 / +204, position, yaw, D_008101E4), the story bytes D_00810750..76F
                   and D_008107D8..7E7, the area bytes, rand() and the pad word. Output decomp
                   build/fork_refs/finf/<job>/ (kept forever; disc-derived: never committed).

The press: the job's accepting tick (from the scan) + `delay`, set on the replay timeline's vsync
index; `lead` moves it (the pad reaches the game `lead` ticks after its timeline entry: measured
once, docs/FINISH_LINE.md section 13). Compare with tools/finf_skip_compare.py.

Usage (port root, native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv):
  ../extermination-decomp/.venv/bin/python tools/finf_skip_capture.py scan <take> [<take> ...]
  ../extermination-decomp/.venv/bin/python tools/finf_skip_capture.py skip <job> [<job> ...]
  ../extermination-decomp/.venv/bin/python tools/finf_skip_capture.py --list
"""
import json, shutil, struct, sys, time
from pathlib import Path
PORT = Path(__file__).resolve().parents[1]
DECOMP = PORT.parent / 'extermination-decomp'
sys.path.insert(0, str(DECOMP / 'tools'))
sys.path.insert(0, str(PORT.parent / 'extermination-decomp/tools')); __import__('pcsx2_session').fork_python()   # the fork's table reader (decomp settings)
import record_guided_run as rgr  # noqa: E402
from pcsx2dbg.tables import Table  # noqa: E402
rop = rgr.rop
OUT = DECOMP / 'build/fork_refs/finf'
P = 0x8102B0
START = 0x0008
SCAN = [dict(name='counter', src='ee', addr='0x70003B64', len=4),
        dict(name='spad', src='ee', addr='0x70003B8C', len=8),
        dict(name='fade', src='ee', addr='0x0028A9A0', len=2),
        dict(name='area', src='ee', addr='0x00810700', len=4)]
SKIP = SCAN + [dict(name='head', src='ee', addr=hex(P), len=8),
               dict(name='w34', src='ee', addr=hex(P + 0x34), len=4),
               dict(name='pos', src='ee', addr='0x00810350', len=12),
               dict(name='yaw', src='ee', addr='0x00810374', len=4),
               dict(name='m1f0', src='ee', addr=hex(P + 0x1F0), len=1),
               dict(name='w204', src='ee', addr=hex(P + 0x204), len=4),
               dict(name='clip', src='ee', addr=hex(P + 0x20C), len=2),
               dict(name='b2f3', src='ee', addr=hex(P + 0x2F3), len=1),
               dict(name='cam', src='ee', addr='0x008101E4', len=1),
               dict(name='evflags', src='ee', addr='0x00810750', len=0x20),
               dict(name='story', src='ee', addr='0x008107D8', len=0x10),
               dict(name='hp', src='ee', addr=hex(P + 0x220), len=4),
               dict(name='rand', src='ee', addr='0x002426C8', len=4),
               dict(name='pad', src='ee', addr='0x00810E70', len=4)]

# job: take, the n-th rise of 3B91 in the take (1-based), delay from its accepting tick, ticks after the press
JOBS = {
    # AREA17's arrival scene 0x826A20 (op07 sub 12): the take g46 skipped it itself; here START at the
    # first accepting tick + 10 (the port fixture's EM_SKIP_DELAY=10)
    'k6_g46_intro_10': dict(take='g46_area17_ramp', n=1, delay=10),
    # a scene replayed after a reload: LOAD GAME of the card g46 (AREA17's arrival, script 0x826A20
    # again), START 10 rows after its first accepting row, a neutral pad
    'k6_reload_g46_10': dict(card='g46', delay=10),     # stopped at the accept wait (a 1-byte read): kept
    'k6_reload_g46_10b': dict(card='g46', delay=10),
    # lead 3: the timeline entry reaches the game 3 ticks later (k6_g46_intro_10: promotion at the
    # accepting row + 14 for a press at + 10); with it the game reads START `delay` rows after accepting
    # AREA15: Cindy takes the program disk (a mid-area story scene, 71 s, its lines advance alone)
    'k6_g56_cindy_10': dict(take='g56_area15_cindy', n=1, delay=10, lead=3),
    'k6_g56_cindy_1500': dict(take='g56_area15_cindy', n=1, delay=1500, lead=3),
    # AREA20's arrival scene after a real area change (g73: AREA04 sub 1 -> AREA20)
    'k6_g73_a20_arrival_10': dict(take='g73_area04_area20', n=2, delay=10, lead=3),
}


def take_of(name):
    return rgr.take_dir(name)


def replay(take, timeline, vsyncs, spans, out):
    start = json.loads((take / 'start.json').read_text())
    card = take / 'card_start.ps2'
    scratch = out / 'session'
    scratch.mkdir(parents=True, exist_ok=True)
    try:
        with rgr.GuidedSession(Path(start['state_abs']), scratch, card if card.exists() else None, 'replay',
                               blocks=rgr.blocks_of(start)) as s:
            c = s._client
            got0 = s.start_machine
            if got0['hashes'] != start['hashes']:
                raise SystemExit('the start machine differs from the take\'s')
            c.call('input_timeline', entries=timeline, index='vsync', mode='replace')
            rop.schedule_card_events(c, take, s.server_version)
            c.call('table_add', name='x', path='x.tbl', trigger='tick', spans=spans)
            c.call('run', timeout=86400 + 60, until={'vsyncs': vsyncs}, timeout_s=86400)
            c.call('table_remove', name='x')
            for name in ('x.tbl', 'x.tbl.json'):
                shutil.copyfile(s.root / name, out / name)
    finally:
        shutil.rmtree(scratch, ignore_errors=True)


def rows(out):
    t = Table(out / 'x.tbl').numpy()
    res = []
    for r in t:
        b = lambda k: r[k].tobytes()  # noqa: E731
        sp = b('spad')
        row = dict(vsync=int(r['vsync']), tick=int(r['tick']), counter=struct.unpack('<I', b('counter'))[0],
                   b3B8D=sp[1], b3B91=sp[5], fade=struct.unpack('<h', b('fade'))[0], area=b('area').hex())
        if 'head' in r.dtype.names:
            h = b('head')
            row.update(p4=h[4], p5=h[5], m1F0=b('m1f0')[0], clip=struct.unpack('<h', b('clip'))[0], b2F3=b('b2f3')[0],
                       w34=b('w34').hex(), w204=b('w204').hex(), pos=b('pos').hex(), yaw=b('yaw').hex(),
                       cam=b('cam')[0], flags=b('evflags').hex(), story=b('story').hex(),
                       hp=struct.unpack('<f', b('hp'))[0], rand=struct.unpack('<I', b('rand'))[0],
                       pad=struct.unpack('<H', b('pad')[:2])[0])
        res.append(row)
    return res


def rises(rs):
    """Every rise of 3B91 to 1: (index of the rise row, index of its first accepting row)."""
    out, prev = [], 0
    for k, r in enumerate(rs):
        if r['b3B91'] == 1 and prev != 1:
            acc = next((j for j in range(k, len(rs)) if rs[j]['b3B91'] == 1 and rs[j]['fade'] == 0), None)
            out.append((k, acc))
        prev = r['b3B91']
    return out


def scan(name):
    take = take_of(name)
    out = OUT / f'scan_{name}'
    if (out / 'scan.json').exists():
        print(name, 'scanned already:', out)
        return
    out.mkdir(parents=True, exist_ok=True)
    start = json.loads((take / 'start.json').read_text())
    end = json.loads((take / 'end.json').read_text())
    recs = rop.records(take)
    t0 = time.time()
    replay(take, rgr.timeline(recs, start['vsync'], rgr.SHIFT), end['vsync'] - start['vsync'], SCAN, out)
    rs = rows(out)
    found = [dict(rise_row=k, rise_vsync=rs[k]['vsync'], accept_row=a, accept_vsync=rs[a]['vsync'] if a is not None else None,
                  area=rs[k]['area'], until_row=next((j for j in range(k, len(rs)) if rs[j]['b3B91'] != 1), None))
             for k, a in rises(rs)]
    meta = dict(what='FIN-F scan of a kept guided take (replayed exactly): every rise of 0x70003B91 to 1',
                take=name, rows=len(rs), first_vsync=rs[0]['vsync'] if rs else None, rises=found,
                seconds=round(time.time() - t0, 1))
    (out / 'scan.json').write_text(json.dumps(meta, indent=1) + '\n')
    print(name, f'{len(rs)} rows, {len(found)} rise(s):', [(f['rise_row'], f['accept_row'], f['area']) for f in found])


def skip(job):
    spec = JOBS[job]
    take = take_of(spec['take'])
    sc = json.loads((OUT / f'scan_{spec["take"]}' / 'scan.json').read_text())
    rise = sc['rises'][spec['n'] - 1]
    out = OUT / job
    if (out / 'capture.json').exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    redo = (out / 'x.tbl').exists()      # the table is kept: only its reading is done again
    out.mkdir(parents=True, exist_ok=True)
    start = json.loads((take / 'start.json').read_text())
    recs = rop.records(take)
    # the timeline's vsync index of the accepting row: the scan's table vsync less the session's first
    # row's (the table and the timeline both count from the session's start, the first row is vsync 1)
    acc = rise['accept_vsync'] - sc['first_vsync'] + 1
    press = acc + spec['delay'] - spec.get('lead', 0)
    full = rgr.timeline(recs, start['vsync'], rgr.SHIFT)
    tl = [e for e in full if e[0] < press]
    last = list(tl[-1][1:]) if tl else [0, 127, 127, 127, 127]
    # START ORed into the take's own pad for 2 ticks (the port's fixture ORs its test buttons into the
    # pad script the same way); the take's pad goes on after it on both sides
    held = [e for e in full if press <= e[0] < press + 2]
    tl.append([press, last[0] | START, *last[1:]])
    for e in held:
        last = list(e[1:])
        tl.append([e[0], last[0] | START, *last[1:]] if e[0] > press else [press, last[0] | START, *last[1:]])
    tl.append([press + 2, *last])
    tl += [e for e in full if e[0] >= press + 2]
    tl = sorted({e[0]: e for e in tl}.values(), key=lambda e: e[0])
    end = json.loads((take / 'end.json').read_text())
    t0 = time.time()
    if not redo:
        replay(take, tl, min(end['vsync'] - start['vsync'], press + spec.get('after', 1200)), SKIP, out)
    rs = rows(out)
    meta = dict(what='FIN-F original capture: a guided take replayed to a scene, START pressed (played, no memory written)',
                job=job, spec=spec, rise=rise, press_index=press, pad_before_press=last, seconds=round(time.time() - t0, 1))
    k = next((i for i, r in enumerate(rs) if r['vsync'] - sc['first_vsync'] + 1 >= acc), None)
    promo = next((i for i in range(k or 0, len(rs)) if rs[i]['b3B91'] == 2), None)
    ctrl = next((i for i in range(promo or 0, len(rs)) if promo is not None and rs[i]['b3B91'] == 0 and
                 rs[i]['b3B8D'] == 0 and rs[i]['p4'] == 1), None)
    spad_pad = next((i for i in range(k or 0, len(rs)) if rs[i]['pad'] & START), None)
    meta.update(accept_row=k, pad_start_row=spad_pad, promotion_row=promo, control_row=ctrl)
    (out / 'rows.json').write_text(json.dumps(rs) + '\n')
    (out / 'capture.json').write_text(json.dumps(meta, indent=1) + '\n')
    print(job, f'accept {k} pad-START {spad_pad} promotion {promo} control {ctrl}', f'{meta["seconds"]} s', flush=True)


def reload(job):
    """A scene replayed after a reload: the boot title's LOAD GAME of the port's start card <card>
    (tools/fina2_capture.py's card image and card-screen policy), the scene the load starts (its
    first accepting tick seen step by step), START `delay` ticks later (set `delay - LATENCY` steps
    after the accepting row, read by the game `delay` rows after it), held 2 ticks, a neutral pad."""
    import tempfile
    import fina2_capture as fa2
    spec = JOBS[job]
    out = OUT / job
    if (out / 'capture.json').exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    out.mkdir(parents=True, exist_ok=True)
    tmp = Path(tempfile.mkdtemp(prefix='finf_'))
    card = fa2.card_for(spec['card'], tmp)
    scratch = out / 'session'
    scratch.mkdir(exist_ok=True)
    t0 = time.time()
    meta = dict(what='FIN-F original capture: LOAD GAME of a start card, START during the scene the load starts '
                     '(played, no memory written)', job=job, spec=spec, writes=[])
    try:
        with rgr.GuidedSession(rgr.TITLE, scratch, card, 'replay', blocks='canonical') as s:
            c = s._client
            c.call('table_add', name='x', path='x.tbl', trigger='tick', spans=SKIP)
            r = fa2.Run(s, out)
            try:
                r.look()
                r.wait(r.title, 'the boot title (interactive)')
                r.press_read_at(9, 0x4000)
                for _ in range(3):
                    r.step()
                r.step(['CROSS'])
                r.card_screen()
                r.wait(lambda: s.read(0x70003B90, 4)[1] == 1 and r.fade == 0,
                       'the scene accepts a skip')
                for _ in range(spec['delay'] - fa2.LATENCY - spec.get('lead', 0)):
                    r.step()
                r.note('START')
                r.step(['START']); r.step(['START'])
                for _ in range(spec.get('after', 600)):
                    r.step()
                r.note('end')
            except BaseException as e:
                meta['error'] = f'{type(e).__name__}: {e}'
                print('  ERROR', meta['error'], flush=True)
            meta['steps'], meta['log'] = r.n, r.log
            c.call('table_remove', name='x')
            rop.disarm(c, s.root, out)
            for name in ('x.tbl', 'x.tbl.json'):
                shutil.copyfile(s.root / name, out / name)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
        shutil.rmtree(scratch, ignore_errors=True)
    rs = rows(out)
    k = next((i for i, x in enumerate(rs) if x['b3B91'] == 1 and x['fade'] == 0), None)
    promo = next((i for i in range(k or 0, len(rs)) if rs[i]['b3B91'] == 2), None)
    ctrl = next((i for i in range(promo or 0, len(rs)) if promo is not None and rs[i]['b3B91'] == 0 and
                 rs[i]['b3B8D'] == 0 and rs[i]['p4'] == 1), None)
    meta.update(accept_row=k, promotion_row=promo, control_row=ctrl, seconds=round(time.time() - t0, 1))
    (out / 'rows.json').write_text(json.dumps(rs) + '\n')
    (out / 'capture.json').write_text(json.dumps(meta, indent=1) + '\n')
    print(job, f'accept {k} promotion {promo} control {ctrl}', f'{meta["seconds"]} s', flush=True)


if __name__ == '__main__':
    a = sys.argv[1:]
    if a == ['--list']:
        for k, v in JOBS.items():
            print(k, v)
        sys.exit(0)
    if not a or a[0] not in ('scan', 'skip', 'reload'):
        sys.exit(__doc__)
    for x in a[1:]:
        dict(scan=scan, skip=skip, reload=reload)[a[0]](x)
