#!/usr/bin/env python3
"""Lane FIN-D: an original capture (decomp build/fork_refs/find/<job>/, tools/find_capture.py) against the
port playing the same job: EM_START_AT=<card> with the job's pad script (EM_START_AT_PAD), headless,
EM_RELOAD_TRACE (one row per engine frame, the capture's 'fa' fields) and EM_START_AT_TRACE (the creature
records per script frame, joined on the engine counter).

Both sides are aligned on their own control row after the load (0x70003B8D clear, game task +8 == 3,
+0xB == 1, the player's +4 == 1) and compared tick by tick: health, the player's +0 / +4 / +5, the
position (0.01), rand(), the pad word, and for each creature record of the job its +4 / +5 / +6, HP
halfword and position (0.01). Prints the first difference of each field and the counts.

Usage (port root, native arm64 macOS):
  ../extermination-decomp/.venv/bin/python tools/find_compare.py <job> [--ticks N] [--no-run] [--shift N] [--rshift N] [--drive]
      [--gs] [--field 0|1] [--capture-rands D] [--env EM_X=V ...]
      [--frames] [--loader-replay <scout root>] [--counter0-add N] [--status-bg-watch <scout root>]
  (lane FLYER: the jobs of tools/flyer_capture.py and lane CREATURES' tools/creatures_capture.py too, their captures in fork_refs/flyer/ and their
   pad the capture's pad.ema; --cap <dir> reads a scouting run's <dir>/<job>; --shift defaults to the job's
   `shift`, else 1)
  (runs build/extermination on the job, then compares; the decomp venv for the table reader)
"""
import json, os, struct, subprocess, sys, time
from pathlib import Path
PORT = Path(__file__).resolve().parents[1]
ROOT = PORT.parent
sys.path.insert(0, str(ROOT / 'extermination-decomp/tools')); __import__('pcsx2_session').fork_python()   # the fork's table reader (decomp settings)
from pcsx2dbg.tables import Table  # noqa: E402
sys.path.insert(0, str(PORT / 'tools'))
import find_capture as fc  # noqa: E402

args = [a for a in sys.argv[1:] if not a.startswith('--')]
job = args[0]
ticks = int(sys.argv[sys.argv.index('--ticks') + 1]) if '--ticks' in sys.argv else None
# the port's control row is one engine frame after the original's (FIN-A2: its control sample comes a
# rand() frame later): port row cp + SHIFT + k pairs with original row co + k
SHIFT = int(sys.argv[sys.argv.index('--shift') + 1]) if '--shift' in sys.argv else None   # None: the job's, else 1
# the creature rows (EM_START_AT_TRACE, written at the script step) joined on the engine counter + RSHIFT
RSHIFT = int(sys.argv[sys.argv.index('--rshift') + 1]) if '--rshift' in sys.argv else 1
if job in fc.JOBS:
    spec = fc.JOBS[job]
else:   # lane FLYER's closed-loop jobs (tools/flyer_capture.py): the pad the capture played is its pad.ema
    import flyer_capture  # noqa: E402
    import creatures_capture  # noqa: E402  (lane CREATURES' closed-loop jobs, the same layout)
    spec = flyer_capture.JOBS.get(job) or creatures_capture.JOBS[job]
cap = ROOT / 'extermination-decomp/build/fork_refs' / spec.get('dir', 'find') / job
if SHIFT is None:   # lane FLYER's a19c_02 card: the port's control row pairs with the original's (no + 1)
    SHIFT = spec.get('shift', 1)
if '--cap' in sys.argv:   # a scouting run's folder (FLYER_SCOUT) in place of the kept capture
    cap = Path(sys.argv[sys.argv.index('--cap') + 1]) / job
work = PORT / 'build/find_compare' / job
# lane FIN-CAPS round 4: --bin <path> runs another build (the private FINB_POKES build of a second worktree,
# tools/finb_poke.patch) from this checkout's folder (its assets)
BIN = sys.argv[sys.argv.index('--bin') + 1] if '--bin' in sys.argv else str(PORT / 'build/extermination')


def as_sent(pad):
    """Lane FIN-CAPS round 13: the capture tools send a stick byte 128 to the emulator as 0x7F (`s.step(...,
    lx=0x7F if lx == 128 else lx, ...)`), so a row (128, 80) reached the original as (127, 80): 001B5CC0's distance
    sqrt(2305) is past its 48 ring (level 1), where (128, 80) is on it (level 0). Rows with one axis at 128 and the
    other deflected are played as sent; the centred stick (128, 128) stays 0x80 (its level is 0 either way)."""
    lines = pad.read_text().splitlines()
    out = lines[:1]
    for line in lines[1:]:
        f = line.split()
        if len(f) == 4 and (f[2] == '128') != (f[3] == '128'):
            f = [f[0], f[1], '127' if f[2] == '128' else f[2], '127' if f[3] == '128' else f[3]]
        out.append(' '.join(f))
    pad.write_text('\n'.join(out) + '\n')


PAD_ANCHORS = []   # [(the original's arrival frame from control, port arrival - original arrival)]: --pad-anchor


def anchored(pad):
    """Lane FIN-CAPS round 15: --pad-anchor. The pad script is indexed by frames from control, but the port loads an
    area at the host's disc speed (CLAUDE.md), so after a door into another area the original's next presses reach
    the port that much later after its arrival (fc_l07i: 208 rows, 303 frames of the script's clock, which stands
    still through the port's load). Each anchor moves the rows from the original's
    arrival on by the two arrivals' difference, so the presses keep their distance from the arrival; a row carrying
    the original's pad state at its arrival is added there, and rows of the previous segment that would land at or
    after the moved arrival are dropped (the original's load frames). Comparison only."""
    if not PAD_ANCHORS:
        return
    lines = pad.read_text().splitlines()
    rows = [line.split() for line in lines[1:] if line.strip()]
    for at, _ in PAD_ANCHORS:   # the state the original held at each arrival
        if not any(int(r[0]) == at for r in rows):
            last = max((r for r in rows if int(r[0]) < at), key=lambda r: int(r[0]), default=None)
            if last is not None:
                rows.append([str(at)] + last[1:])
    rows.sort(key=lambda r: int(r[0]))
    out = []
    for r in rows:
        f = int(r[0])
        seg = max((k for k, (at, _) in enumerate(PAD_ANCHORS) if at <= f), default=-1)
        nf = f + (PAD_ANCHORS[seg][1] if seg >= 0 else 0)
        if seg + 1 < len(PAD_ANCHORS) and nf >= PAD_ANCHORS[seg + 1][0] + PAD_ANCHORS[seg + 1][1]:
            continue
        out.append([nf, r])
    out.sort(key=lambda x: x[0])
    pad.write_text('\n'.join([lines[0]] + [' '.join([str(nf)] + r[1:]) for nf, r in out]) + '\n')


def snd_keyed(orig):
    """Lane FIN-CAPS round 17 (K3): the port's sound dump keyed for compare_sound_ticks. Its rows carry the recording
    counter EM_START_AT_COUNTER0 + the pad script's frame, and the script's clock does not count a load's frames
    (no hook steps there), so after an area load its rows run on from the load's start while the original's counters
    went on through the (longer, disc-timed) load. A segment starts where the port's own counter n parts from c by a
    new amount (a load); segment k >= 1 is re-keyed so its first row (the port's first world frame after the load,
    its (0, 0) row before the arrival's control) takes the counter of the original's row before arrival k's control.
    Segment 0 is labelled one counter on: a dump row is the script frame's head hook, the original's row the next loop
    top (fc_k3f: channel 0's lane steps 1 -> 2 on 2018 in the dump, on 2019 in the original)."""
    rows = [json.loads(line) for line in open(work / 'sound.jsonl')]
    co = control(orig)
    ao = arrivals(orig, co)
    seg, last, shift = -1, None, 1
    with open(work / 'sound_cmp.jsonl', 'w') as f:
        for j in rows:
            if j['n'] - j['c'] != last:
                last, seg = j['n'] - j['c'], seg + 1
                if seg:
                    if seg - 1 >= len(ao):
                        break
                    shift = orig[ao[seg - 1] - 1]['c'] - j['c']
                    print(f'  sound dump: segment {seg} (after load {seg}) re-keyed by {shift:+d} counters')
            j['c'] += shift
            f.write(json.dumps(j) + '\n')
    print(f'  sound dump: {len(rows)} rows -> {work / "sound_cmp.jsonl"} (tools/compare_sound_ticks.py with the '
          f'capture\'s sound/ folder)')


def arrivals(rows, c):
    """Each arrival's control row after an area / sub / entry change from control row c on."""
    out = []
    while c is not None:
        k = next((k for k in range(c + 1, len(rows)) if rows[k]['area'] != rows[c]['area']), None)
        c = None if k is None else next((j for j in range(k, len(rows)) if control([rows[j]]) == 0), None)
        if c is not None:
            out.append(c)
    return out


def run_port(pokes=None):
    work.mkdir(parents=True, exist_ok=True)
    pad = work / 'pad.ema'
    if spec['pad'] == 'policy':
        pad.write_bytes((cap / 'pad.ema').read_bytes())
    else:
        fc.write_ema1(spec['pad'], spec['play'], pad)
    as_sent(pad)
    anchored(pad)
    env = {k: v for k, v in os.environ.items() if not k.startswith('EM_')}
    env.update(EM_HEADLESS='1', EM_UNCAPPED='1', EM_MUTE='1', EM_NO_RENDER='1', EM_START_AT=spec['card'],
               EM_START_AT_PAD=str(pad), EM_RELOAD_TRACE=str(work / 'reload.jsonl'),
               EM_START_AT_TRACE=str(work / 'trace.jsonl'), EM_START_AT_TRACE_KINDS=spec.get('kinds', '0'))
    if '--capture-rands' in sys.argv:
        # the capture's own rand() state per row from control (a test aid: a card's LOAD GAME counts other
        # frames than the original's, so the two streams part at the load; comparison only). Lane FIN-SWEEP round 9:
        # check the run without it first: where the port's own stream already equals the original's from control
        # (the a04c_00 jobs, `shift` 0), these rows set each frame two frames back and the creatures part (section 58)
        d = int(sys.argv[sys.argv.index('--capture-rands') + 1])
        o = orig_rows()
        co = control(o)
        (work / 'capture.rands').write_text(''.join(f'{k + d} {o[co + k]["rand"]:08x}\n'
                                                    for k in range(len(o) - co) if k + d >= 0))
        env['EM_START_AT_RANDS'] = str(work / 'capture.rands')
    if pokes:   # lane FIN-CAPS round 2: the capture's writes at the matching frame end (tools/finb_poke.patch's
        env['FINB_POKES'] = pokes     # FINB_POKES: a private build; the patch is never committed into src/)
    if '--rand-trace' in sys.argv:   # every rand() call's caller (src/game/em_random.c; tools/rand_order.py resolves them)
        env['EM_RAND_TRACE'] = str(work / 'rand.trace')
    if spec['card'].startswith('x_'):   # lane LASTSTATES: a constructed card (tools/finc_arsenal.py cards)
        env['EM_START_AT_DIR'] = str(PORT / 'build/finc/cards')
    if '--gs-stream' in sys.argv and pokes is not None:   # lane FIN-CAPS round 9: the port's GS frames (EM_GS_STREAM_DIR,
        first, count = sys.argv[sys.argv.index('--gs-stream') + 1].split(':')   # k<seq>.gsstream from the kick seq first)
        sd = PORT / 'build/gspics' / f'finh_{job}' / 'stream'
        sd.mkdir(parents=True, exist_ok=True)
        env.update(EM_GS_STREAM_DIR=str(sd), EM_GS_STREAM_FIRST=first, EM_GS_STREAM_EVERY='1', EM_GS_STREAM_MAX=count,
                   EM_GS_STREAM_ALL='1')
    if '--status-bg' in sys.argv:   # lane FIN-CAPS round 9: D_002655A0 at control from a RAM image (EM_START_AT_STATUS_BG)
        env['EM_START_AT_STATUS_BG'] = sys.argv[sys.argv.index('--status-bg') + 1]
    if spec.get('frames') or '--frames' in sys.argv:   # lane FIN-CAPS round 9: the script's clock counts the frames
        env['EM_START_AT_FRAMES'] = '1'                    # no hook steps (a status page's open and close), as guided_chain
    if spec.get('drive') or '--drive' in sys.argv:
        # lane BOSSES: the optional disc-drive timing switch (EM_PS2_DISC_DRIVE_TIMING, off by default) for a
        # card whose LOAD GAME replays a cinematic: at host disc speed the port's scene runs ~21 frames ahead and
        # its rand() draws part from the original's (PAGEWALK's pw_g47_long); with the drive's timing the
        # streams stay together without --capture-rands (card g47: b_g47_disc / b_g47_idle)
        env['EM_PS2_DISC_DRIVE_TIMING'] = '1'
    if '--loader-replay' in sys.argv:
        # lane FIN-SWEEP round 11 (K3): the original's screen-module loader reads of this job, as the fork timed them,
        # served by the drive switch's comparison-only replay (EM_PS2_DRIVE_REPLAY 'L' lines; the Original profile's
        # disc stays at host speed). The recording: a scout of the job with CREATURES_PROBES=00112440,00200740 (the
        # two log probes of record_drive_replay_guided.py --loader); its reads keyed on the original's counters
        # through EM_START_AT_COUNTER0 (the original's control row's counter + 1 - SHIFT, + --counter0-add)
        env.update(loader_replay(Path(sys.argv[sys.argv.index('--loader-replay') + 1]) / job))
    if '--snd-dump' in sys.argv:
        # lane FIN-CAPS round 17 (K3): the port's EE sound state (EM_SOUND_DUMP, one JSON line per script frame whose
        # recording counter lies in the range) over ticks A-B from control, keyed on the original's counters through
        # EM_START_AT_COUNTER0 (the original's control row's counter - SHIFT + --counter0-add; the run's counter is
        # mapped onto it, so it is part of the run: the IOP timer's phase follows it); snd_keyed() then writes
        # <work>/sound_cmp.jsonl for tools/compare_sound_ticks.py <work>/sound_cmp.jsonl <capture>/sound
        a_, b_ = (int(v) for v in sys.argv[sys.argv.index('--snd-dump') + 1].split('-'))
        o = orig_rows()
        add = int(sys.argv[sys.argv.index('--counter0-add') + 1]) if '--counter0-add' in sys.argv else 0
        counter0 = o[control(o)]['c'] - SHIFT + add
        env.update(EM_SOUND_DUMP=str(work / 'sound.jsonl'), EM_SOUND_DUMP_AT=f'{counter0 + a_}-{counter0 + b_}',
                   EM_START_AT_COUNTER0=str(counter0))
    if '--status-bg-watch' in sys.argv:
        # lane FIN-SWEEP round 11 (K3): D_002655A0 at control from a scout's CREATURES_WATCHW log of its 24 words
        # (section 55's image, rebuilt here): a sparse RAM image for EM_START_AT_STATUS_BG
        env['EM_START_AT_STATUS_BG'] = status_bg_image(Path(sys.argv[sys.argv.index('--status-bg-watch') + 1]) / job)
    if '--field' in sys.argv:
        # lane FIN-SWEEP round 7: the capture's field parity (D_00810E80 XOR D_00810E88 at its loop tops; a card's
        # LOAD GAME can leave the port on the other one, every line then half a line off: DRAW_LIST_AUDIT.md
        # section 4 "The half line"); EM_START_AT_FIELD flips the port's field bit once at control (comparison only)
        env['EM_START_AT_FIELD'] = sys.argv[sys.argv.index('--field') + 1]
    for i, a in enumerate(sys.argv):
        # lane FIN-SWEEP round 7: --env EM_X=V passes one more comparison-only variable to the port (e.g. the
        # EM_GS_STREAM_* dump of docs/STARTUP.md for a prim-by-prim split); run_port drops the caller's EM_ variables
        if a == '--env' and i + 1 < len(sys.argv) and '=' in sys.argv[i + 1]:
            k, _, v = sys.argv[i + 1].partition('=')
            env[k] = v
    if spec.get('span'):     # the records' bytes [+off, +off + len) (the capture's r<i>x span)
        env['EM_START_AT_TRACE_SPAN'] = f"{spec['span'][0]:x}:{spec['span'][1]:x}"
    if spec.get('gs') and '--gs' in sys.argv and pokes is not None and BASE:
        # lane FIN-CAPS round 4 (creatures_capture's `gs` frames F: the original's GS memory at its fa rows control + F +
        # 1..3): the port's field at the frame end whose engine counter is its control's + SHIFT + F (the row find_compare
        # pairs with the original's control + F); compare_gs_frame.py finh_<job> --all
        gsd = PORT / 'build/gspics' / f'finh_{job}' / 'port'
        gsd.mkdir(parents=True, exist_ok=True)
        add = int(sys.argv[sys.argv.index('--gs-add') + 1]) if '--gs-add' in sys.argv else 0   # FIN-CAPS 9: + n frames
        env.update(EM_GS_DUMP_AT=','.join(f'c{BASE[0] + SHIFT + F + add}' for F in spec['gs']), EM_GS_DUMP_DIR=str(gsd))
        (gsd / 'points.json').write_text(json.dumps({f'{job}:{F}': f'c{BASE[0] + SHIFT + F + add}' for F in spec['gs']}) + '\n')
    elif spec.get('gs') and '--gs' in sys.argv and not (spec.get('heal') or spec.get('place') or spec.get('pokes')):  # the job's rows (compare_gs_frame.py, run finh_<job>)
        gsd = PORT / 'build/gspics' / f'finh_{job}' / 'port'
        gsd.mkdir(parents=True, exist_ok=True)
        env.update(EM_GS_DUMP_AT=','.join(str(R) for R in spec['gs']), EM_GS_DUMP_DIR=str(gsd))
        take = fc.gs_take(job) if job in fc.JOBS else job
        (gsd / 'points.json').write_text(json.dumps({f'{take}:{R}': R for R in spec['gs']}) + '\n')
    log = work / 'run.log'
    t0 = time.time()
    with open(log, 'w') as lf:
        p = subprocess.Popen([BIN], cwd=PORT, env=env, stdout=lf, stderr=subprocess.STDOUT)
        try:
            while p.poll() is None:
                time.sleep(0.5)
                text = log.read_text(errors='replace')
                if ('pad end at' in text and 'block at the pad end' in text) or '001AC070 again' in text \
                        or 'fault' in text.lower() or time.time() - t0 > 600:
                    time.sleep(1.0)
                    break
        finally:
            if p.poll() is None:
                p.terminate()
                p.wait(10)
    faults = [ln for ln in log.read_text(errors='replace').splitlines() if 'fault' in ln.lower()]
    print(f'port run {time.time() - t0:.0f}s, fault lines {len(faults)}', *faults[:3], sep='\n  ')


def loader_replay(rec):
    """The drive replay's environment from a recording rec (probe_00112440.bin: both probes' 64-byte call records,
    rows.tbl: tick -> counter): work/loader.replay ("L counter file sector sectors busy", as
    record_drive_replay_guided.py writes a take's .loader)."""
    import record_drive_replay_guided as rdg
    blob = (rec / 'probe_00112440.bin').read_bytes()
    calls = sorted((rdg.CALL.unpack_from(blob, k) for k in range(0, len(blob) - rdg.CALL.size + 1, rdg.CALL.size)),
                   key=lambda r: r[0])
    rows = rdg.table_rows(rec / 'rows.tbl')
    tick_counter = {int(r['tick']): rdg.u32(r['counter']) for r in rows}
    reads, omitted = rdg.loader_extract(calls, tick_counter, max(tick_counter.values()), rdg.loader_files())
    if omitted:
        sys.exit(f'loader replay: {len(omitted)} reads left out of {rec}: {omitted[:2]}')
    path = work / 'loader.replay'
    path.write_text(f'# {job}: L counter file sector sectors busy ({rec}; comparison only)\n' +
                    ''.join('L %d %d %d %d %d\n' % x for x in reads))
    o = orig_rows()
    # the script's frame 0 keys one counter after the original's control row (measured on fc_k3e: with + 1 all four
    # timed reads are served at the recording's own counter, with 0 or + 2 each one counter off, with - 2 none)
    add = int(sys.argv[sys.argv.index('--counter0-add') + 1]) if '--counter0-add' in sys.argv else 0
    counter0 = o[control(o)]['c'] - SHIFT + 1 + add
    print(f'loader replay: {len(reads)} reads (busy {sorted({x[4] for x in reads})}), counter0 {counter0}')
    return dict(EM_PS2_DISC_DRIVE_TIMING='1', EM_PS2_DRIVE_REPLAY=str(path), EM_START_AT_COUNTER0=str(counter0))


def status_bg_image(rec):
    """A sparse RAM image holding D_002655A0's 24 words as the scout's first watch row logged them (row 0 =
    control: the words step only on status frames)."""
    ev = [e for e in json.loads((rec / 'capture.json').read_text())['events'] if len(e) == 4 and e[1] == 'w']
    first = min(e[0] for e in ev)
    words = {int(e[2], 16): bytes.fromhex(e[3]) for e in ev if e[0] == first}
    if sorted(words) != [0x2655A0 + 4 * i for i in range(24)]:
        sys.exit(f'status background: {rec} does not log D_002655A0\'s 24 words at its first row')
    img = bytearray(0x2655A0 + 96)
    for a, w in words.items():
        img[a:a + 4] = w
    path = work / 'status_bg.ram'
    path.write_bytes(bytes(img))
    return str(path)


def orig_rows():
    fa = Table(cap / 'fa.tbl').numpy()
    cr = Table(cap / 'cr.tbl').numpy()
    out = []
    for r, q in zip(fa, cr):
        b = lambda k: r[k].tobytes()  # noqa: E731
        task, head = b('task'), b('head')
        recs = {}
        for i in spec['records']:
            h = q[f'r{i}h'].tobytes()
            hp = q[f'r{i}hp'].tobytes()
            recs[i] = dict(st=(h[4], h[5], h[6]), hp=struct.unpack_from('<h', hp, 0)[0],
                           hit=struct.unpack_from('<H', hp, 2)[0],   # +0x36, the hit mailbox (lane FIN-CAPS round 14)
                           pos=struct.unpack('<3f', q[f'r{i}p'].tobytes()), alloc=h[0],
                           x=q[f'r{i}x'].tobytes().hex() if spec.get('span') else None)
        out.append(dict(c=struct.unpack('<I', b('counter'))[0], t8=task[0], tb=task[3], pl=(head[0], head[4], head[5]),
                        area=tuple(b('area')[:3]),
                        cam=b('cam') if 'cam' in r.dtype.names else None, eye=b('eye') if 'eye' in r.dtype.names else None,
                        pos=struct.unpack('<3f', b('pos')), hp=struct.unpack_from('<f', b('hp'), 0)[0],
                        rand=struct.unpack('<I', b('rand'))[0], s8d=b('spad')[1],
                        pad=struct.unpack_from('<H', b('pad'), 0)[0], p0d=q['p0d'].tobytes()[0], recs=recs))
    return out


def port_rows():
    recs = {}
    if (work / 'trace.jsonl').exists():
        for line in open(work / 'trace.jsonl'):
            try:
                j = json.loads(line)
            except ValueError:
                continue
            recs[j['c']] = {n[0]: dict(st=(n[2], n[3], n[4]), hp=n[8], hit=n[9], pos=tuple(n[5:8]),
                                       x=n[10] if len(n) > 10 else None) for n in j['n']}
    out = []
    for line in open(work / 'reload.jsonl'):
        j = json.loads(line)
        if 'block' in j:
            continue
        task = bytes.fromhex(j['task'])
        out.append(dict(c=j['e'], t8=task[0], tb=task[3], pl=tuple(j.get('pl', (0, 0, 0))), pos=tuple(j['pos']),
                        area=tuple(j.get('area', (0, 0, 0))),
                        cam=bytes.fromhex(j['cam']) if 'cam' in j else None, eye=bytes.fromhex(j['eye']) if 'eye' in j else None,
                        hp=j['hp'], rand=j['rand'], s8d=j['s8d'], pad=j['pad'], recs=recs.get(j['e'] + RSHIFT)))
    return out


def control(rows):
    for k, r in enumerate(rows):
        if r['s8d'] == 0 and r['t8'] == 3 and r['tb'] == 1 and r['pl'][1] == 1:
            return k
    return None


POKE_SHIFT = int(sys.argv[sys.argv.index('--poke-shift') + 1]) if '--poke-shift' in sys.argv else 0
BASE = []   # the port's control counter (port_pokes' first run)


def port_pokes():
    """FINB_POKES for the job's writes (creatures_capture.job_pokes): a first run without them finds the port's
    control frame (the writes come after it), then each write goes to the frame end at control + its frame +
    POKE_SHIFT (engine counter)."""
    import creatures_capture as cc
    pokes = cc.job_pokes(spec) if job in cc.JOBS else []
    if spec.get('dynpokes'):   # lane FIN-CAPS round 11: closed-loop writes (Route's 'lead'): the capture's own list
        meta = json.loads((cap / 'capture.json').read_text())
        pokes = [(w['at_frame'], w['field'], struct.unpack(cc.POKE_FIELDS[w['field']][1], bytes.fromhex(w['bytes']))[0])
                 for w in meta['writes']]
    if not pokes:
        return None
    run_port()
    rows = port_rows()
    base = rows[control(rows)]['c']
    BASE.append(base)
    return ','.join(f'c{base + f + POKE_SHIFT}:{cc.POKE_FIELDS[field][2]}:{value}' for f, field, value in pokes
                    if cc.POKE_FIELDS[field][2])


def main():
    if '--no-run' not in sys.argv:
        pokes = port_pokes()
        run_port(pokes)
        if '--pad-anchor' in sys.argv:
            # lane FIN-CAPS round 15: anchor the pad on each area load's end (anchored()), one run per arrival
            o = orig_rows()
            co = control(o)
            ao = arrivals(o, co)
            for n in range(int(sys.argv[sys.argv.index('--pad-anchor') + 1])):
                p = port_rows()
                cp = control(p) + SHIFT
                ap = arrivals(p, cp)
                if n >= len(ao) or n >= len(ap):
                    break
                # the script's clock is the port's trace clock `t`, which does not count the load's frames (the
                # original's pad frames are its rows from control); the port's arrival in that clock
                clock = {}
                for line in open(work / 'trace.jsonl'):
                    try:
                        j = json.loads(line)
                    except ValueError:
                        continue
                    clock[j['c']] = j['t']
                t = next((clock[r['c']] for r in p[ap[n]:] if r['c'] in clock), None)
                if t is None:
                    break
                PAD_ANCHORS.append((ao[n] - co, t - (ao[n] - co)))
                run_port(pokes)
                # then the first pad change after the arrival on both sides puts the anchor on the row (the two
                # clocks can still differ by a frame or two at a load's end: fc_l07i's first door, 2)
                p = port_rows()
                cp = control(p) + SHIFT
                ap = arrivals(p, cp)
                fo = next((k for k in range(ao[n], len(o)) if o[k]['pad'] != o[ao[n]]['pad']), None)
                fp = None if n >= len(ap) else next((k for k in range(ap[n], len(p)) if p[k]['pad'] != p[ap[n]]['pad']),
                                                    None)
                fix = 0 if fo is None or fp is None else (fo - ao[n]) - (fp - ap[n])
                print(f'  pad anchor {n + 1}: the original arrives at +{ao[n] - co}, the port at +{ap[n] - cp if n < len(ap) else None} '
                      f'(script clock {t}); the first press after it {fix:+d} rows')
                if fix:
                    PAD_ANCHORS[-1] = (ao[n] - co, t - (ao[n] - co) + fix)
                    run_port(pokes)
    orig, port = orig_rows(), port_rows()
    co, cp = control(orig), control(port)
    print(f'{job}: original {len(orig)} rows (control at {co}), port {len(port)} rows (control at {cp}, compared from +{SHIFT})')
    cp += SHIFT
    compare(orig, port, co, cp)
    if '--snd-dump' in sys.argv and (work / 'sound.jsonl').exists():
        snd_keyed(orig)
    if '--pad-anchor' in sys.argv:   # lane FIN-CAPS round 15: compare again from each arrival (both sides' own)
        for n, (a, b) in enumerate(zip(arrivals(orig, co), arrivals(port, cp))):
            print(f'  arrival {n + 1}: original +{a - co}, port +{b - cp}')
            compare(orig, port, a, b)
    elif '--resync' in sys.argv:
        # lane FIN-CAPS round 12: a door into another area loads it at the host's disc speed (CLAUDE.md), so the
        # arrival comes earlier in the port; compare again from each side's own control row after the first area
        # change (the arrival's +4 1), rand() included (it parts where the load's frames differ)
        def control2(rows, c):
            k = next((k for k in range(c + 1, len(rows)) if rows[k]['area'] != rows[c]['area']), None)
            return None if k is None else next((j for j in range(k, len(rows)) if control([rows[j]]) == 0), None)
        co2, cp2 = control2(orig, co), control2(port, cp)
        print(f'  resync: the arrival control original +{co2 - co if co2 else None}, port +{cp2 - cp if cp2 else None}')
        if co2 is not None and cp2 is not None:
            compare(orig, port, co2, cp2)


def compare(orig, port, co, cp):
    span = min(len(orig) - co, len(port) - cp)
    if ticks:
        span = min(span, ticks)
    fields = ['hp', 'pl', 'pos', 'rand', 'pad', 'area'] + [f'r{i}' for i in spec['records']]
    if orig[co]['cam'] is not None and port[cp]['cam'] is not None:
        # lane FIN-CAPS round 4 (the sights): the camera block's action / state bytes D_008101E0..E7 and the zoom word
        # D_00810248 exactly, the whole block D_008101E0..4F bytewise, the eye / target D_008105D0..EF within 0.01
        fields += ['cam8', 'zoom', 'camblk', 'eye']
    isrec = lambda f: f[0] == 'r' and f[1:].isdigit()  # noqa: E731
    counts, firsts, missing = {f: 0 for f in fields}, {}, 0
    for k in range(span):
        o, p = orig[co + k], port[cp + k]
        for f in fields:
            if f == 'hp':
                d = abs(o['hp'] - p['hp']) > 1e-3
            elif f == 'pos':
                d = any(abs(a - b) > 0.01 for a, b in zip(o['pos'], p['pos']))
            elif f in ('cam8', 'zoom', 'camblk', 'eye'):
                oc, pc_ = o['cam' if f != 'eye' else 'eye'], p['cam' if f != 'eye' else 'eye']
                if oc is None or pc_ is None:
                    d = oc is not pc_
                elif f == 'cam8':
                    d = oc[:8] != pc_[:8]
                elif f == 'zoom':
                    d = oc[0x68:0x6C] != pc_[0x68:0x6C]
                elif f == 'camblk':
                    d = oc != pc_
                else:
                    d = any(abs(a - b) > 0.01 for a, b in zip(struct.unpack('<8f', oc), struct.unpack('<8f', pc_)))
            elif isrec(f):
                i = int(f[1:])
                orec = o['recs'][i]
                prec = (p['recs'] or {}).get(i)
                if prec is None:
                    if orec['alloc']:
                        missing += 1
                    d = False
                else:
                    d = orec['st'] != prec['st'] or orec['hp'] != prec['hp'] or orec['hit'] != prec['hit'] or \
                        any(abs(a - b) > 0.01 for a, b in zip(orec['pos'], prec['pos'])) or \
                        (orec['x'] is not None and orec['x'] != prec['x'])
            else:
                d = o[f] != p[f]
            if d:
                counts[f] += 1
                if f not in firsts:
                    def view(r, f):
                        if isrec(f):
                            return (r['recs'] or {}).get(int(f[1:]))
                        v = {x: r[x] for x in ('hp', 'pl', 'pos', 'rand', 'pad', 'area')}
                        if f in ('cam8', 'zoom', 'camblk'):
                            v['cam'] = r['cam'].hex() if r['cam'] is not None else None
                        if f == 'eye':
                            v['eye'] = [round(x, 4) for x in struct.unpack('<8f', r['eye'])] if r['eye'] is not None else None
                        return v
                    firsts[f] = (k, view(o, f), view(p, f))
    print(f'  {span} ticks from control: ' + (', '.join(f'{f} {c}' for f, c in counts.items() if c) or 'all equal'))
    if missing:
        print(f'  {missing} creature samples without a port row (the record not listed at that frame)')
    for f, (k, o, p) in sorted(firsts.items(), key=lambda x: x[1][0]):
        print(f'  first {f} at +{k}:\n    original {o}\n    port     {p}')
    # the events: the player's state changes and the grab kind on each side
    def events(rows, start):
        ev, last = [], None
        for k in range(start, start + span):
            s = rows[k]['pl'][1:]
            if s != last:
                ev.append((k - start, s))
                last = s
        return ev
    eo, ep = events(orig, co), events(port, cp)
    print('  player +4/+5 changes (tick, state): original', eo[:16] if '--all-events' not in sys.argv else eo)
    print('                                      port    ', ep[:16] if '--all-events' not in sys.argv else ep)
    print('  grab kind +0xD (original) at the end:', orig[co + span - 1]['p0d'])
    def areas(rows, start):   # lane FIN-CAPS round 4: the area / sub / entry changes (K13's room moves)
        ev, last = [], None
        for k in range(start, start + span):
            if rows[k]['area'] != last:
                ev.append((k - start, rows[k]['area']))
                last = rows[k]['area']
        return ev
    print('  area / sub / entry changes: original', areas(orig, co)[:12])
    print('                              port    ', areas(port, cp)[:12])


if __name__ == '__main__':
    main()
