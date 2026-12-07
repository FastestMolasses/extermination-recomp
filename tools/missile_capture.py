#!/usr/bin/env python3
"""Lane MISSILE: ORIGINAL captures of the missile launcher's projectile 0018B3E0 (docs/FINISH_LINE.md
C13, K16), Claude driving the original with a scripted pad from a CONSTRUCTED start card.

Each job boots the fork state slot01_title (hidden, the run lock build/.pcsx2.lock) with a card image
holding exactly the save the port's EM_START_AT=x_missile_<base> loads (tools/finc_arsenal.py cards:
the base start point's save with the arsenal bytes listed in its start.json `constructed`; the original
reads them through its own LOAD GAME, nothing is written into memory), then plays the missile pad script
(finc_arsenal.py pad_rows_missile: R1, Square to sub 5, a missile detonated by Square, a second left to
fly) for `play` ticks, timed as tools/find_capture.py times its pressing jobs (delay 3).

Tables: 'fa' (tools/fina2_capture.py's tick table) and 'ms' per tick: the head +0x00..+0x13 of every
pool record (actor pool 0x007A5640 + i * 0x2F0, 256 records: which record is the missile, its trail,
its blast), the whole record (0x2F0 bytes) of each record the job names (the port's choice for the
missiles, their trails and blasts, the struck creature), the player's +0x270..+0x27F and D_00810CA4..
D_00810CB7 (the fitting, the counters, D_00810CB6). Output decomp build/fork_refs/missile/<job>/ (kept
forever; disc-derived: never committed). Compare with tools/missile_compare.py.

Usage (port root, native arm64 macOS; the fork x86_64 under Rosetta; the decomp's venv; the cards
built first with `python3 tools/finc_arsenal.py cards --variants missile`):
  ../extermination-decomp/.venv/bin/python tools/missile_capture.py <job> [<job> ...]
  ../extermination-decomp/.venv/bin/python tools/missile_capture.py --list
"""
import json, shutil, subprocess, sys, tempfile, time
from pathlib import Path
PORT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PORT / 'tools'))
import fina2_capture as fa2  # noqa: E402
import finc_arsenal as fa  # noqa: E402
rgr, rop = fa2.rgr, fa2.rop
DECOMP = fa2.DECOMP
OUT = DECOMP / 'build/fork_refs/missile'
POOL, REC = 0x007A5640, 0x2F0
P = 0x8102B0

JOBS = {
    # AREA01 sub 1 (card g50, the Gunners and flyers of FIN-D's d_g50_idle): in the port the first
    # missile (record 76, its trail 77) strikes the creature [15] 50 ticks after launch (001B41F0, its
    # blast 0x8000006A), the second (79) flies until its own hit; [78], [80], [81] are the blasts' likely
    # records. Full bytes of those; every record's head finds them if the original chose others.
    'm_g50': dict(base='g50', play=1100, records=(15, 76, 77, 78, 79, 80, 81), creatures=(15,),
                  kinds='1383c0,147390'),
    # AREA20 (card g74): in the port the first missile (record 137, its trail 138) is detonated by
    # Square 72 ticks after launch (D_00810CB6 1 -> 2, state 2 from the flight), the second (139) flies
    # until its timer ends (+0x28 0xB3 -> -1)
    'm_g74': dict(base='g74', play=1100, records=(136, 137, 138, 139, 140, 141), creatures=()),
}


def pad_frames(play):
    """The missile script, one (buttons, lx, ly) per frame from control."""
    rows, _last = fa.pad_rows_missile()
    out, k = [], 0
    for f in range(play):
        while k + 1 < len(rows) and rows[k + 1][0] <= f:
            k += 1
        out.append(rows[k][1:])
    return out


def card_for(base, folder):
    """The constructed card's save (build/finc/cards/x_missile_<base>/slot1) as a card image."""
    saves = list((PORT / 'build/finc/cards' / f'x_missile_{base}' / 'slot1').iterdir())
    assert len(saves) == 1, saves
    dst = folder / 'card.ps2'
    subprocess.run([sys.executable, str(DECOMP / 'tools/ps2_card.py'), str(dst), str(saves[0])], check=True)
    return dst


def ms_spans(records):
    spans = [dict(name='pl', src='ee', addr=hex(P + 0x270), len=0x10),
             dict(name='ca4', src='ee', addr='0x810ca4', len=0x14)]
    spans += [dict(name=f'h{i}', src='ee', addr=hex(POOL + i * REC), len=0x14) for i in range(256)]
    spans += [dict(name=f'r{i}', src='ee', addr=hex(POOL + i * REC), len=REC) for i in records]
    return spans


def run(job):
    spec = JOBS[job]
    out = OUT / job
    if out.exists():
        sys.exit(f'{out} exists (a capture is never overwritten)')
    start = json.loads((PORT / 'build/finc/cards' / f"x_missile_{spec['base']}" / 'start.json').read_text())
    out.mkdir(parents=True)
    tmp = Path(tempfile.mkdtemp(prefix='missile_'))
    card = card_for(spec['base'], tmp)
    fa.PAD = 'missile'
    fa.write_pad(out / 'pad.ema')
    rows = pad_frames(spec['play'])
    scratch = out / 'session'
    scratch.mkdir()
    t0 = time.time()
    meta = dict(what='lane MISSILE original capture (title, LOAD GAME of a constructed start card, the '
                     'missile pad script)', job=job, spec=spec, state=str(rgr.TITLE),
                card=f"x_missile_{spec['base']}", constructed=start.get('constructed'),
                card_files=start.get('files'), writes=[], latency=fa2.LATENCY, delay=3)
    try:
        with rgr.GuidedSession(rgr.TITLE, scratch, card, 'replay', blocks='canonical') as s:
            c = s._client
            c.call('table_add', name='fa', path='fa.tbl', trigger='tick', spans=fa2.FA)
            c.call('table_add', name='ms', path='ms.tbl', trigger='tick', spans=ms_spans(spec['records']))
            r = fa2.Run(s, out)
            try:
                r.boot_load()
                r.note('pad script from control')
                shift = fa2.LATENCY - 1 - 3
                for k in range(spec['play'] + shift):
                    f = k + shift
                    b, lx, ly = rows[f] if 0 <= f < len(rows) else (0, 128, 128)
                    s.step(1, buttons=b, lx=0x7F if lx == 128 else lx, ly=0x7F if ly == 128 else ly)
                    r.n += 1
                    r.look()
                r.note('end')
            except BaseException as e:
                meta['error'] = f'{type(e).__name__}: {e}'
                print('  ERROR', meta['error'], flush=True)
            meta['steps'], meta['log'] = r.n, r.log
            for t in ('fa', 'ms'):
                c.call('table_remove', name=t)
            rop.disarm(c, s.root, out)
            for t in ('fa', 'ms'):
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
    for j in sys.argv[1:]:
        run(j)
