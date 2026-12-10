#!/usr/bin/env python3
"""Does a LOAD GAME from a mid-route beat's start card behave like the original's? (lane FIN-CAPS round 18)

tools/mid_route_beats.py runs a beat from its start card with the recording's pad, steered along the
recorded path, and checks the end against the recording. A card is not the recording's machine (room objects,
timers, the camera come from the load), so a beat can fail for the card alone. This tool asks the original:

  1. `pad BEAT`: the port's beat run from the beat's own card with its pad and path steering, but none of the
     comparison-only state anchors (EM_START_AT_RAND / RANDS / RESTORE / CLOCK / LOADS / FADE); the pad the
     game read (EM_START_AT_PAD_OUT) becomes build/beat_proof/BEAT/pad.ema, row f = frame f from control
     (find_compare's convention: a logged change at engine frame control + f + 5, measured on a06_04's raw pad).
  2. the original: `creatures_capture.py bp_BEAT` LOADs the same card on the fork and plays that pad
     (job_spec below; decomp build/fork_refs/beatproof/bp_BEAT/, kept like every capture).
  3. the port against it: `find_compare.py bp_BEAT` (the same card and pad, row by row from control).
  4. `check BEAT`: the original's own card run against the recording with the beat's end check
     (mid_route_beats.check_end): a failure there is the card's, not the port's.

Usage (port root):
  python3 tools/beat_card_proof.py pad a06_04
  ../extermination-decomp/.venv/bin/python tools/creatures_capture.py bp_a06_04
  python3 tools/find_compare.py bp_a06_04
  python3 tools/beat_card_proof.py check a06_04
"""
import json
import math
import os
import re
import struct
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mid_route_beats as m  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/beat_proof'
DECOMP = ROOT.parent / 'extermination-decomp'
LOG_LEAD = 5      # a logged change at engine frame control + f + 5 is the script's row f
BLOCK_LEAD = 2    # the port's trace row at engine frame control + f + 2 is the capture's frame f
# The port runs here take the optional disc-drive timing switch (EM_PS2_DISC_DRIVE_TIMING, comparison only; the
# Original profile's disc runs at host speed): a load's length and a voice stream's start follow the drive as on the
# original. At host speed they come sooner, and what keys on them parts (a19c: a talking face's first rand() draws at
# frame 10693; a13, a15c the same way; FINISH_LINE.md section 84).
DRIVE = dict(EM_PS2_DISC_DRIVE_TIMING='1')


def unit(name):
    """(card, beats) as mid_route_beats.main resolves a name: a chain's card and beats, else the beat alone
    from its own card."""
    if name in m.CHAINS:
        return m.CHAINS[name]
    return m.BEATS[name][0], (name,)


def pad_path(name):
    return OUT / name / 'pad.ema'


def capture_dir(name):
    return DECOMP / 'build/fork_refs/beatproof' / f'bp_{name}'


def marks_path(name):
    """The pad run's marks.json; `check` keeps a copy beside the capture (the proof then needs no port build/)."""
    kept = capture_dir(name) / 'marks.json'
    return kept if kept.exists() else OUT / name / 'marks.json'


def marks_of(name):
    """[(beat, f)]: the capture frame (from control) each beat's end report falls on in the port's run."""
    return [tuple(x) for x in json.loads(marks_path(name).read_text())['ends']]


def job_spec(name):
    """creatures_capture's bp_<name> job: the card, the port's effective pad (step 1), the progress block around
    every beat's end."""
    path = pad_path(name)
    last = int(path.read_text().split('\n')[0].split()[2])
    arrivals = json.loads(marks_path(name).read_text()).get('arrivals', [])
    # each area load may take the original longer than the port (a04b's AREA13 load: 226 frames with the drive switch)
    return dict(dir='beatproof', card=unit(name)[0], pad='policy', policy='route', play=last + 20 + 600 * len(arrivals),
                records=(),
                kinds='0', wait=0, delay=3, shift=0, frames=True, drive=True, endblock=[f for _b, f in marks_of(name)],
                route=[('ema', str(path), arrivals)])


def trace_rows(reload_path):
    """The reload trace in order: [(engine frame, row)] per frame and {frame index: block} for its block rows. The
    index (the row's place) runs on through a game over's restart, which resets the engine counter
    0x70003B64; a block row belongs to the frame row before it."""
    frames, blocks = [], {}
    for line in open(reload_path):
        r = json.loads(line)
        if 'block_at' in r:
            blocks[len(frames) - 1] = r['block']
        else:
            frames.append((r['e'], r))
    return frames, blocks


def control_index(frames):
    for i, (_e, r) in enumerate(frames):
        t = bytes.fromhex(r['task'])
        if r['s8d'] == 0 and t[0] == 3 and t[3] == 1 and tuple(r.get('pl', (0, 0, 0)))[1] == 1:
            return i
    return None


def indexer(frames, start=0):
    """index(e): the next frame row (in order, from `start`) whose engine frame is e, for a sequence of logged
    engine frames."""
    at = [start]

    def index(e):
        while at[0] < len(frames) and frames[at[0]][0] != e:
            at[0] += 1
        return at[0] if at[0] < len(frames) else None
    return index


REPORT = re.compile(r'pad (?:mark \d+|end) at \(([-\d.]+),([-\d.]+),([-\d.]+)\)[^\n]* engine (\d+)\n'
                    r'[^\n]*block at (?:pad mark \d+|the pad end) ([0-9A-F]+)')


def port_run(work, card, env_extra, timeout, stall=120):
    """The port from the card (headless, the reload trace on); stops at the pad end, a fault, the timeout or
    `stall` seconds with no new pad frame. Returns (log text, trace frames, trace blocks, control index,
    [(x, y, z, engine, block)])."""
    work.mkdir(parents=True, exist_ok=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith('EM_')}
    env.update(m.HOST, EM_START_AT=card, EM_RELOAD_TRACE=str(work / 'reload.jsonl'), **env_extra)
    log = work / 'run.log'
    t0 = moved = time.time()
    clock = 0
    with open(log, 'w') as f:
        p = subprocess.Popen([str(m.BIN)], cwd=ROOT, env=env, stdout=f, stderr=subprocess.STDOUT)
        try:
            while p.poll() is None and time.time() - t0 < timeout:
                time.sleep(0.5)
                text = log.read_text(errors='replace')
                if 'block at the pad end' in text or m.FAULT.search(text):
                    break
                if text.count('pad frame') != clock:
                    clock, moved = text.count('pad frame'), time.time()
                elif time.time() - moved > stall:
                    break
        finally:
            if p.poll() is None:
                p.terminate()
                try:
                    p.wait(10)
                except subprocess.TimeoutExpired:
                    p.kill()
                    p.wait()
    text = log.read_text(errors='replace')
    reports = [(float(x), float(y), float(z), int(e), b) for x, y, z, e, b in REPORT.findall(text)]
    frames, blocks = trace_rows(work / 'reload.jsonl') if (work / 'reload.jsonl').exists() else ([], {})
    return text, frames, blocks, control_index(frames), reports


def make_pad(name, timeout=900):
    card, beats = unit(name)
    pad, path, marks, traces = m.prepare(name, beats)
    work = OUT / name
    env = dict(EM_START_AT_PAD=str(pad), EM_START_AT_PATH=str(path), EM_START_AT_PAD_OUT=str(work / 'padout.txt'))
    if marks:
        env['EM_START_AT_MARKS'] = ','.join(map(str, marks))
    env.update(DRIVE)

    if beats[0].startswith(('a13b_', 'a13c_', 'a13d_')) or beats[-1].startswith(('a13b_', 'a13c_', 'a13d_')):
        env['EM_START_AT_FINE'] = '2' if beats[0] in ('a13c_04', 'a13c_05') else '1'
    raw = m.raw_rows(beats, traces, m.LEAD.get(beats[0], 0))
    if raw:
        env['EM_START_AT_RAW'] = raw
    t0 = time.time()
    text, frames, _blocks, i0, reports = port_run(work, card, env, timeout)
    faults = [ln for ln in text.splitlines() if m.FAULT.search(ln) and 'block ' not in ln]
    if i0 is None:
        print(f'{name}: no control row in the port run ({(faults or ["-"])[0][:200]})')
        return 1
    index = indexer(frames, i0)     # the reports come after control
    ends = []
    for b, (_x, _y, _z, e, _blk) in zip(beats, reports):
        i = index(e)
        if i is None:
            break
        ends.append((b, i - i0 - LOG_LEAD))
    # A game over (task +8 3, +9 2) ends the proof there: the beat in progress is compared at the game over's
    # first frame and the rest are not reached. What follows (its screen module's load, the title) runs on the
    # disc's timing, which the port's host-speed disc shortens, and the script's clock stops with the play.
    # A run that stops short of its last beat (the steering waits for good, the stall rule ends it) is compared at
    # the last frame it reached, again for the beat in progress.
    over = next((i for i in range(i0, len(frames)) if bytes.fromhex(frames[i][1]['task'])[:2] == b'\x03\x02'), None)
    stop = None
    if over is not None and (len(ends) < len(beats) or over - i0 - BLOCK_LEAD < ends[-1][1]):
        stop = over - i0 - BLOCK_LEAD
    elif len(ends) < len(beats) and len(frames) - i0 > 2 * LOG_LEAD:
        stop = len(frames) - 1 - i0 - LOG_LEAD
    if stop is not None:
        ends = [(b, f) for b, f in ends if f < stop]
        ends.append((beats[len(ends)], stop))
    if not ends:
        print(f'{name}: no end report in the port run ({(faults or ["-"])[0][:200]})')
        return 1
    last = ends[-1][1]
    rows = []
    index = indexer(frames)
    for line in (work / 'padout.txt').read_text().splitlines():
        e, b, lx, ly = line.split()
        i = index(int(e))
        if i is None:
            break
        f = i - i0 - LOG_LEAD
        if f < 0:
            rows = [(0, int(b, 16), int(lx), int(ly))]
            continue
        if f > last:
            break
        if rows and rows[-1][0] == f:
            rows[-1] = (f, int(b, 16), int(lx), int(ly))
        else:
            rows.append((f, int(b, 16), int(lx), int(ly)))
    # the port's arrivals after each area load (control again in other area bytes), in the capture's frames: the
    # capture re-anchors the pad's rows on the original's own arrival (creatures_capture's 'ema' step)
    arrivals, area, left = [], tuple(frames[i0][1]['area']), False
    for i in range(i0, min(len(frames), i0 + last + BLOCK_LEAD + 1)):
        r = frames[i][1]
        ctl = tuple(r.get('pl', (0, 0, 0)))[1] == 1 and r['s8d'] == 0
        if tuple(r['area']) != area and not ctl:
            left = True
        if left and ctl and tuple(r['area']) != area:
            arrivals.append(i - i0 - BLOCK_LEAD)
            area, left = tuple(r['area']), False
    c0 = frames[i0][0]
    pad_path(name).write_text('\n'.join([f'EMA1 1 {last} 1'] + [f'{f} {b:x} {lx} {ly}' for f, b, lx, ly in rows])
                              + '\n')
    (work / 'marks.json').write_text(json.dumps(dict(control=c0, ends=ends, arrivals=arrivals, game_over=over is not None and
                                                        ends[-1][1] == over - i0 - BLOCK_LEAD, stopped=stop is not None)) + '\n')
    print(f'{name}: port run {time.time() - t0:.0f} s from card {card}, control at engine frame {c0}, '
          f'{len(rows)} pad rows over {last} frames, {len(ends)} of {len(beats)} beat ends {ends} -> {pad_path(name)}'
          + (' (cut at the game over)' if over is not None and last == over - i0 - BLOCK_LEAD else
             ' (the run stopped: compared where it stopped)' if stop is not None else '')
          + (f'; fault: {faults[0][:200]}' if faults else ''))
    return 0


def capture(name):
    return json.loads((capture_dir(name) / 'capture.json').read_text())


# Lane FIN-K01 (FINISH_LINE.md section 85): the original's own drive timing for a card run. The drive switch's model
# serves each stream read one seek length per distance class; the original's one-field spread is not in it (k01: the
# AREA14 arrival scene's voice read, +43,662 sectors from the abandoned music read, takes 7 seek fields on the
# original, 6 in the model, and every later event of the run comes one frame early). A second capture of the same
# job with the stream read sequencer sampled at every loop top (001FA0D0's phase D_00282157, lane D_00282158 and the
# lane records D_00281FD0, as tools/record_drive_replay.py samples them) gives the original's reads; the port then
# takes them through the comparison-only drive replay (EM_PS2_DRIVE_REPLAY, IOP_STREAM.md "Drive replay"):
#   CREATURES_SCOUT=../extermination-decomp/build/fork_refs/beatproof_drive \
#   CREATURES_XSPANS=seq:00282150:40,lanes:00281FD0:120 \
#   ../extermination-decomp/.venv/bin/python tools/creatures_capture.py bp_k01
# Without that capture the check runs on the model, as before. Disc-derived timing: decomp build/, never committed.
DRIVE_SPANS = ('seq', 'lanes')


def drive_capture_dir(name):
    return DECOMP / 'build/fork_refs/beatproof_drive' / f'bp_{name}'


def drive_table(name):
    """(path, counter0) of the drive replay made from the run's drive capture, or None without one. Each read is
    keyed on the port's frame: the capture's frame from control less the original's extra load frames before it (the
    'ema_arrival' offsets), plus the original's counter at control; EM_START_AT_COUNTER0 maps the port's script frame
    t (BLOCK_LEAD before its trace row) onto counter0 + t. A read the original issues during its extra load frames has
    no port frame and is left out."""
    d = drive_capture_dir(name)
    if not (d / 'fa.tbl').exists():
        return None
    import record_drive_replay as rdr
    meta = json.loads((d / 'fa.tbl.json').read_text())
    spans = {s['name']: s for s in meta['spans']}
    if any(n not in spans for n in DRIVE_SPANS):
        sys.exit(f'{d}: no {"/".join(DRIVE_SPANS)} columns (CREATURES_XSPANS, see DRIVE_SPANS)')
    raw = (d / 'fa.tbl').read_bytes()
    size = meta['row_size']

    def col(r, n):
        s = spans[n]
        return r[s['offset']:s['offset'] + s['len']]
    rows = [raw[i:i + size] for i in range(meta['header_size'], len(raw) - size + 1, size)]
    counters = [struct.unpack('<I', col(r, 'counter'))[0] for r in rows]
    cap = json.loads((d / 'capture.json').read_text())
    ctl = next(int(ln.split()[1].rstrip(':')) for ln in cap['log'] if 'control in the loaded area' in ln)
    # (the original's frame of its arrival, the original's extra load frames up to it), in order
    arrivals = sorted((e[2], e[3]) for e in cap['events'] if len(e) == 4 and e[1] == 'ema_arrival')
    # record_drive_replay's extraction over the rows, each sample keyed on its row index
    reads, _omitted = rdr.extract([(i, col(r, 'seq'), col(r, 'lanes')) for i, r in enumerate(rows)], ctl + 1)
    starts = [0] + [total for _a, total in arrivals[:-1]]
    keyed = []
    for i, sector, count, fields in reads:
        k = i - ctl                              # the read's sample row, in frames from control
        # the original's extra load frames before arrival a: from the port's arrival (a - total + the earlier
        # loads' frames) to a
        if any(a - total + before <= k < a for (a, total), before in zip(arrivals, starts)):
            continue
        off = max([total for a, total in arrivals if a <= k], default=0)
        keyed.append((counters[ctl] + k - off, sector, count, fields))
    path = d / 'drive.reads'
    path.write_text(f'# bp_{name}: the original\'s card run\'s stream reads keyed on the port\'s frames '
                    '(counter sector count fields; tools/beat_card_proof.py drive_table; comparison only)\n'
                    + ''.join('%d %d %d %d\n' % r for r in keyed))
    return path, counters[ctl] + BLOCK_LEAD


def against_capture(name, timeout=900, work=None):
    """The port from the card with the capture's own pad (no steering, no state anchors): its progress block and
    position at each beat's end frame against the original's on the same frame from control (the port's trace row
    control + f + BLOCK_LEAD is the capture's frame f: the frame counter D_00810750 agrees).
    Returns [(beat, problems)] (problems empty: the port's card run is the original's there)."""
    card, beats = unit(name)
    cap = capture(name)
    ends = marks_of(name)
    marks = json.loads(marks_path(name).read_text())
    # the port's own effective pad (kept beside the capture as port_pad.ema): the original's pad.ema holds its rows
    # re-anchored on its own arrivals after a load, which the port's host-speed disc reaches sooner
    pad = capture_dir(name) / 'port_pad.ema'
    if not pad.exists():
        pad = pad_path(name)
    work = work or OUT / name / 'replay'
    # EM_START_AT_FRAMES=2: the script's clock counts every engine frame, a load's too (the pad is the effective pad
    # per engine frame; a frame with no hook step would hold it, and a load's frames would put every later row late)
    env = dict(EM_START_AT_PAD=str(pad), EM_START_AT_FRAMES='2',
               EM_RELOAD_TRACE_BLOCKS=','.join(str(f + BLOCK_LEAD) for _b, f in ends))
    env.update(DRIVE)
    table = drive_table(name)    # the original's own drive timing, when its drive capture exists (section 85)
    if table:
        env.update(EM_PS2_DRIVE_REPLAY=str(table[0]), EM_START_AT_COUNTER0=str(table[1]))
    text, frames, blocks, i0, _reports = port_run(work, card, env, timeout)
    faults = [ln for ln in text.splitlines() if m.FAULT.search(ln) and 'block ' not in ln]
    if i0 is None:
        return [(beats[0], [f'{name}: the card run reaches no control' + (f' ({faults[0][:200]})' if faults else '')])]
    results = []
    for b, f in ends:
        e = i0 + f + BLOCK_LEAD
        want, where = (cap.get('endblocks') or {}).get(str(f)), cap.get('endpos', {}).get(str(f))
        if e not in blocks or e >= len(frames) or want is None:
            results.append((b, [f'{b}: no block at frame {f} (port {e in blocks}, original {want is not None})'
                                + (f'; fault: {faults[0][:200]}' if faults else '')]))
            continue
        got, want = bytes.fromhex(blocks[e]), bytes.fromhex(want)
        problems = []
        if got[0x50:0x54] != want[0x50:0x54]:
            problems.append(f'{b}: frame counter D_00810750 {got[0x50:0x54].hex()} against the original\'s '
                            f'{want[0x50:0x54].hex()} at frame {f} (not aligned)')
        d = math.dist(frames[e][1]['pos'], where)
        if d > 0.01:
            problems.append(f'{b}: position {frames[e][1]["pos"]} is {d:.3f} from the original card run\'s {where} (frame {f})')
        diff = [i for i in range(m.SIZE) if got[i] != want[i] and i not in m.OWNED]
        if diff:
            problems.append(f'{b}: progress block differs from the original card run\'s (frame {f}) at ' + ', '.join(
                f'D_{m.BLOCK + a:08X}' + (f'..{m.BLOCK + c:08X}' if c != a else '') +
                f' (port {got[a:c + 1].hex()} original {want[a:c + 1].hex()})' for a, c in m.ranges(diff)[:12]))
        results.append((b, problems))
    return results


def check(name):
    """Two answers per beat: the original's card run (bp_<name>) against the recording's end, and the port's card
    run with the same pad against the original's."""
    card, beats = unit(name)
    cap = capture(name)
    for kept, made in ((capture_dir(name) / 'marks.json', OUT / name / 'marks.json'),
                       (capture_dir(name) / 'port_pad.ema', pad_path(name))):
        if made.exists() and (not kept.exists() or kept.read_text() != made.read_text()):
            kept.write_text(made.read_text())
    blocks = cap.get('endblocks') or {}
    for b, f in marks_of(name):
        t = m.trace(b)
        if str(f) not in blocks:
            print(f'{name} {b}: the capture has no end block at frame {f}')
            continue
        problems = m.check_end(b, t, cap['endpos'][str(f)], blocks[str(f)])
        print(f'{name} {b}: the original from card {card} against the recording: ' + ('PASS' if not problems else 'FAIL'))
        for p in problems:
            print(f'    {p[:400]}')
    for b, problems in against_capture(name):
        print(f'{name} {b}: the port from card {card} against the original\'s card run: '
              + ('EQUAL' if not problems else 'DIFFERS'))
        for p in problems:
            print(f'    {p[:400]}')
    return 0


def main(argv):
    if len(argv) >= 2 and argv[0] == 'pad':
        return max(make_pad(b) for b in argv[1:])
    if len(argv) >= 2 and argv[0] == 'check':
        return max(check(b) for b in argv[1:])
    print(__doc__)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
