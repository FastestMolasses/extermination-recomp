#!/usr/bin/env python3
"""FIN-B original captures (constructed starts, labelled): from a kept guided take's start state
(hidden fork replay, as tools/guided_take_probe.py), optionally the take's own pad or a neutral
pad, with memory writes at given ticks (the constructed part: each written byte is listed in
capture.json), and per-tick tables of the player's vitals plus PC-triggered tables for the
functions FINISH_LINE rows C04 / L02 name. Output: decomp build/fork_refs/finb/<name>/ (kept).
Run from the decomp root with its venv (native arm64 macOS; takes the run lock build/.pcsx2.lock):
  cd ../extermination-decomp && .venv/bin/python ../extermination-recomp/tools/finb_constructed_capture.py [job ...]
The writes go through the fork's write_memory (GuidedSession.write refuses them: a guided take writes
no memory; these are not guided takes). The port side of each job is a run of a private build with
tools/finb_poke.patch applied (FINB_POKES="n:field:value,..." at the n-th frame end; never committed
into src/), EM_START_AT=g66 with a neutral pad (or tools/guided_chain.py g16 --until g66 for the cure),
EM_START_AT_TRACE; tools/finb_compare_capture.py compares the two (docs/FINISH_LINE.md section 10).
Two traps (lane FIN-B2): a port poke from a LOAD GAME card must come after the loaded game's placement
hold (frame end >= ~70; the original's start state is mid-play), and a constructed run under the take's
pad draws its own rand() stream, so the guided chain needs EM_START_AT_RANDS built from the capture's
'rand' column (row i = the take's row i), not the unconstructed take's words.
Outputs are disc-derived (RAM tables): never committed."""
import json, shutil, struct, sys, time
from pathlib import Path
DECOMP = Path(__file__).resolve().parents[2] / 'extermination-decomp'
sys.path.insert(0, str(DECOMP / 'tools'))
import record_guided_run as rgr  # noqa
rop = rgr.rop

P = 0x8102B0
TICK = [dict(name='head', src='ee', addr=hex(P), len=16),          # +0..+0xF state bytes
        dict(name='vit', src='ee', addr=hex(P + 0x220), len=0x18), # +220 hp, +224, +228 inf, +22C, +230, +234 latch/+235
        dict(name='clip', src='ee', addr=hex(P + 0x20C), len=4),
        dict(name='c2fc', src='ee', addr=hex(P + 0x2FC), len=8),
        dict(name='pos', src='ee', addr='0x00810350', len=12),
        dict(name='counter', src='ee', addr='0x70003B64', len=4),
        dict(name='area', src='ee', addr='0x00810700', len=8),
        dict(name='blk', src='ee', addr='0x00810850', len=0x10),
        dict(name='d6c8', src='ee', addr='0x008106C8', len=0x40),
        dict(name='task0', src='ee', addr='0x0028A750', len=16),
        dict(name='rand', src='ee', addr='0x002426C8', len=4)]
PCS = {'p15C9D0': 0x15C9D0, 'p1E7570': 0x1E7570, 'p1F0060': 0x1F0060, 'p21C270': 0x21C270,
       'p15C750': 0x15C750, 'p21E490': 0x21E490, 'p21D2E0': 0x21D2E0, 'p1643B0': 0x1643B0,
       'p21E830': 0x21E830, 'p15D460': 0x15D460, 'p21EAD0': 0x21EAD0, 'p21EF30': 0x21EF30,
       'p1FAE70': 0x1FAE70, 'p1CD520': 0x1CD520, 'p159620': 0x159620}
PC_SPAN = [dict(name='counter', src='ee', addr='0x70003B64', len=4),
           dict(name='head', src='ee', addr=hex(P), len=16)]

def run(name, take_name, vsyncs, pad, writes):
    take = rgr.take_dir(take_name)
    out = DECOMP / 'build/fork_refs/finb' / name
    out.mkdir(parents=True, exist_ok=True)
    start = json.loads((take / 'start.json').read_text())
    rows = rop.records(take)
    card = take / 'card_start.ps2'
    scratch = out / 'session'; scratch.mkdir(exist_ok=True)
    with rgr.GuidedSession(Path(start['state_abs']), scratch, card if card.exists() else None, 'replay',
                           blocks=rgr.blocks_of(start)) as s:
        c = s._client
        assert s.start_machine['hashes'] == start['hashes'], 'start machine differs'
        tl = rgr.timeline(rows, start['vsync'], rgr.SHIFT) if pad == 'take' else [[0, 0, 128, 128, 128, 128]]
        c.call('input_timeline', entries=tl, index='vsync', mode='replace')
        if pad == 'take':
            rop.schedule_card_events(c, take, s.server_version)
        c.call('table_add', name='t', path='t.tbl', trigger='tick', spans=TICK)
        for k, pc in PCS.items():
            c.call('table_add', name=k, path=f'{k}.tbl', trigger={'pc': pc}, spans=PC_SPAN)
        done = 0
        for at, addr, data in sorted(writes):
            if at > done:
                c.call('run', timeout=3600, until={'vsyncs': at - done}, timeout_s=3600)
            done = at
            c.call('write_memory', cpu='ee', address=hex(addr), data=data)  # a constructed start (capture.json lists it); not a guided take
        t0 = time.time()
        c.call('run', timeout=7200, until={'vsyncs': vsyncs - done}, timeout_s=7200)
        el = time.time() - t0
        c.call('table_remove', name='t')
        for k in PCS:
            c.call('table_remove', name=k)
        for f in ['t'] + list(PCS):
            for ext in ('.tbl', '.tbl.json'):
                src = s.root / f'{f}{ext}'
                if src.exists():
                    shutil.copyfile(src, out / f'{f}{ext}')
    (out / 'capture.json').write_text(json.dumps(dict(
        what='FIN-B constructed original capture (a test aid start: the writes below are not play)',
        take=take_name, start_vsync=start['vsync'], pad=pad, vsyncs=vsyncs,
        writes=[dict(at_vsync_from_start=a, addr=hex(b), bytes=d) for a, b, d in writes]), indent=1))
    shutil.rmtree(scratch, ignore_errors=True)
    print(name, 'ran', round(el, 1), 's ->', out, flush=True)

f = lambda v: struct.pack('<f', v).hex()
JOBS = {
  # the latch then the drain to death (health 11 as the port's inf4)
  'c04_drain_death': ('g66_area16_bed', 2700, 'neutral',
                      [(30, P + 0x220, f(11.0)), (30, 0x810858, f(11.0)), (30, P + 0x22C, f(60.0))]),
  # the latch at health 39: the drain crosses 35 (0015C9D0)
  'c04_drain_low': ('g66_area16_bed', 1200, 'neutral',
                    [(30, P + 0x220, f(39.0)), (30, 0x810858, f(39.0)), (30, P + 0x22C, f(60.0))]),
  # the take's own bed cure (MTS) from the latched state
  'c04_cure_latched': ('g66_area16_bed', 3400, 'take', [(3, P + 0x22C, f(60.0))]),
  # L02 / R02 / L01 (constructed, labelled): the player raised 150 / dropped to -250; blast hit requests
  'l02_fall150': ('g66_area16_bed', 900, 'neutral', [(30, P + 0xA4, f(250.0)), (30, P + 0xB4, f(250.0))]),
  'r02_kill': ('g66_area16_bed', 600, 'neutral', [(30, P + 0xA4, f(-250.0)), (30, P + 0xB4, f(-250.0))]),
  'l01_blast7': ('g66_area16_bed', 600, 'neutral', [(30, P, '03'), (30, P + 0xF, '07'), (30, P + 0x224, f(20.0)),
                                                   (30, P + 0x78, f(1.0)), (30, P + 0x7C, f(1.0))]),
  'l01_blastB': ('g66_area16_bed', 600, 'neutral', [(30, P, '03'), (30, P + 0xF, '0b'), (30, P + 0x224, f(20.0)),
                                                   (30, P + 0x78, f(1.0)), (30, P + 0x7C, f(1.0))]),
  'l01_blastA': ('g66_area16_bed', 600, 'neutral', [(30, P, '03'), (30, P + 0xF, '0a'), (30, P + 0x224, f(25.0)),
                                                   (30, P + 0x78, f(1.0)), (30, P + 0x7C, f(1.0))]),
}
for n in (sys.argv[1:] or JOBS):
    run(n, *JOBS[n])
