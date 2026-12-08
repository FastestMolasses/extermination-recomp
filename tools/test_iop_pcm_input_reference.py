#!/usr/bin/env python3
"""The movie sound's path in the port against the ORIGINAL's core 1 input on the fork
(docs/IOP_STREAM.md "The PCM input path"; FINISH_LINE.md row L09, section 73).

Capture: tools/capture_spu2_voice.py boot_movie (decomp build/fork_refs/spu2_voice/boot_movie, a
kept recording; docs/SPU2_OUTPUT.md "The startup and movie routing"): a cold boot with the audio
tap's stage columns (core 1's input as the SPU2 takes it), the event log (every SPU2 register
write with its sample and IOP cycle), the EE's RPC 0x64 exchanges (xchg.tbl: each queue) and the
sound driver's ticks (iop_tick.tbl: each wake-up's EE cycle and driver state), through the
attract E900 movie (160.5 s).

tests/iop_pcm_input.c runs the port's IOP backend (em_iop_stream: commands 0x46..0x4F, the
channel-1 callback 0x580 and the record mixer, the Auto DMA's double buffer) and the EE side's
translated movie functions (em_stream_lanes_original: 00206210, 00206520, 00206320 and the feed
002065D0 with its SIF DMA, 002063B0, 00206470), fed the decoder's PCM by the frontend's stand-in
demultiplexer, over a script built here from the capture:
  - each driver tick at its tap sample (the tick's EE cycle / 8 is its IOP cycle; the event
    log's IOP cycles map to tap samples at 768 per sample, anchored on core 1's ADMA write);
  - each exchange at its tap sample, preceded in its period by the commands it carries: the
    movie functions' own (00206210's set-up, 00206520's key-on, 00206320's stop: called
    natively) and the others as the capture has them (the tail mute's 0x28);
  - one feed-loop pass after each exchange from the set-up's period to the tail mute's (the
    feed loop ends there).
Its core 1 input must equal the capture's on every sample from the boot to the title's first
key-on, and its BVOL / MMIX writes land at the event log's samples (the ADMA's end: the input
stops at the 0x47 tick).

What that proves: the input's volume (the records' 0x7FFF in stereo; mono's 0x3000 to both sides
is the same mixer with other words, covered by make test-iop-stream's oracle), its placement (the
first boundary after the start, the 256-sample grid, the 768-sample latency, the original never
playing the PCM's first 6,144 frames because 002065D0's first pass after the key-on reads a stale
driver offset of 0 and overwrites them), and the ADMA / BVOL / MMIX writes at the start and end.

Mutations that must fail: the records' volume ignored (EM_IOP_MUTATE_PCM_UNITY) and the Auto
DMA's latency one half shorter (EM_IOP_MUTATE_ADMA_EARLY).

Needs the capture, assets/startup/intro.mov and the route test's cached columns (they are made
here if missing); native arm64 macOS, about 20 s.
  python3 tools/test_iop_pcm_input_reference.py
"""
import math
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_spu2_movie_route_reference as R  # noqa: E402

ROOT, CAPTURE = R.ROOT, R.CAPTURE
BIN = ROOT / 'build/iop_pcm_input'
SOURCES = ['tests/iop_pcm_input.c', 'src/game/em_iop_stream.c', 'src/game/em_stream_lanes_original.c',
           'src/game/em_sfx_bank.c']
TICK, XCHG, CMD, SETUP, KEYON, STOP, FEED, END, FIELD, STATUS = range(10)
ENDS = ROOT.parent / 'extermination-decomp/build/sndpics/orig'
MOVIE = range(0x46, 0x50)


def rows(name, fields):
    """(EE cycle, span bytes...) per row of one of the capture's tables (pxtbl/1)."""
    import json
    meta = json.loads((CAPTURE / f'{name}.tbl.json').read_text())
    spans = {s['name']: s for s in meta['spans']}
    raw = np.memmap(CAPTURE / f'{name}.tbl', dtype='u1', mode='r')
    n = (len(raw) - meta['header_size']) // meta['row_size']
    out = []
    for i in range(n):
        base = meta['header_size'] + i * meta['row_size']
        cyc = struct.unpack_from('<Q', bytes(raw[base + 16:base + 24]))[0]
        out.append((cyc, *[bytes(raw[base + spans[f]['offset']:base + spans[f]['offset'] + spans[f]['len']])
                           for f in fields]))
    return out


def period(script, at, queue, feeding, put):
    """The EE period before an exchange: the commands it carries in order (the movie functions'
    own made by the native calls), then a feed-loop pass while the loop runs."""
    k, group = 1, None
    for c in queue:
        if c[0] in MOVIE:
            kind = {0x46: SETUP, 0x4D: KEYON}.get(c[0], STOP if c[0] == 0x4A and c[2] == c[3] == 0 else None)
            if group is None and kind is None:
                sys.exit(f'FAIL: a movie command no movie function starts with: {c}')
            if kind is not None and kind != group:
                group = kind
                put(at, k, kind, (0,) if kind == KEYON else ())
                k += 1
        else:
            put(at, k, CMD, c)
            k += 1
    if feeding:
        put(at, k, FEED)


def movie_ends(exe, pcm_path):
    """Each kept movie-end capture's exchanges through the live field clock (em_iop_stream_field):
    the movie must play to its stop without a fault, the stop must end the ADMA and write BVOL 0,
    and the records' offsets at the stop must be the original's. The capture holds them at the
    loop tops (snd.tbl's status words 96 / 97): the first loop top after the movie reads the
    reply of the stop's own exchange (the offsets before the stop's commands ran; the reply the
    EE reads at a loop top is one exchange old there, which the backend, whose reply is the
    exchange's own, does not model), the next ones 0. The port's reply of the stop's exchange is
    compared with the first, its next exchange's (0x49 has cleared the records) with the next.
    The offset is the callbacks' count since the key-on modulo 24, so the movie's sound ran the
    original's length to within one 256-sample half (modulo 6,144 samples)."""
    sys.path.insert(0, str(ROOT.parent / 'extermination-decomp/tools')); __import__('pcsx2_session').fork_python()
    from pcsx2dbg.tables import Table
    import test_movie_sound_reference as M
    found = [ENDS / rel for rel in M.MOVIE_ENDS if (ENDS / rel / 'xchg.tbl').exists()]
    checked, report, halves = 0, [], [0, 0, 0]
    for d in found:
        xchg = []
        for r in Table(d / 'xchg.tbl').rows():
            bank, n = struct.unpack_from('<ii', r['lib'], 0x3C)
            q = r['queue'][bank * 0x1000:]
            xchg.append((r['ee_cycle'], [struct.unpack_from('<4I', q, 16 * i) for i in range(max(0, min(n, 255)))]))
        xchg.sort()
        tops = sorted((r['ee_cycle'], struct.unpack_from('<2i', r['reply'], 96 * 4)) for r in Table(d / 'snd.tbl').rows())
        idx = lambda op: next(i for i, (_, q) in enumerate(xchg) if any(c[0] == op for c in q))
        setup, stop = idx(0x46), idx(0x47)
        mute = max(i for i in range(setup, stop + 1) if any(c[0] == 0x28 and c[2] == 0 for c in xchg[i][1]))
        script = []
        put = lambda at, order, kind, words=(): script.append((at, order, kind, tuple(words) + (0,) * (5 - len(words))))
        want = {}
        first, last = setup - 2, min(stop + 3, len(xchg) - 1)
        after = [(cyc, words) for cyc, words in tops if cyc > xchg[stop + 1][0]]
        if len(after) < 2:
            report.append(f'{d.name}: fewer than two loop tops after the stop in the capture')
            continue
        # the offsets at the stop are in the capture only when its next loop top comes before the
        # exchange after the stop's next (a movie whose epilogue takes longer shows 0 there)
        at_stop = stop + 2 >= len(xchg) or after[0][0] < xchg[stop + 2][0]
        want = {0: after[0][1], 1: after[1][1]} if at_stop else {1: after[1][1]}
        for i in range(first, last + 1):
            put(i, 0, FIELD)
            if i in (stop, stop + 1):
                put(i, 1, STATUS, (i - stop,))
            if i < last:
                period(script, i, xchg[i + 1][1], setup <= i + 1 <= mute, lambda at, o, k, w=(): put(at, o + 1, k, w))
        put(last + 1, 0, END)
        script.sort(key=lambda e: (e[0], e[1]))
        with open(BIN / 'end_script.bin', 'wb') as f:
            for _, _, kind, w in script:
                f.write(struct.pack('<QI5I', 0, kind, *[x & 0xFFFFFFFF for x in w]))
        log = BIN / 'end_changes.txt'
        res = subprocess.run([str(exe), str(BIN / 'end_script.bin'), str(pcm_path), str(BIN / 'end_input.raw'), str(log)],
                             cwd=ROOT, capture_output=True, text=True)
        name = d.parent.name + '/' + d.name
        if res.returncode:
            report.append(f'{name}: the harness failed: {res.stderr.strip()[-200:]}')
            continue
        text = log.read_text().splitlines()
        got = {int(x.split()[1]): (int(x.split()[2]), int(x.split()[3])) for x in text if x.startswith('status ')}
        bvol = [x for x in text if x.startswith('change ') and x.split()[2] == '2']
        adma_on = next(x for x in text if x.startswith('adma ')).split()[2]
        wrong = {t: (got.get(t), w) for t, w in want.items() if got.get(t) != tuple(w)}
        # one half more or fewer at the stop: the driver tick's phase against the field, which no
        # capture records (IOP_STREAM.md "Guided takes"; the backend starts it at 0), moves a
        # half boundary across the stop's exchange
        near = {t for t, (g, w) in wrong.items() if t == 0 and g and all(
            (a - b) % 0x6000 in (0x400, 0x5C00) for a, b in zip(g, w))}
        halves[0] += 0 in want and 0 not in wrong
        halves[1] += len(near)
        halves[2] += not at_stop
        wrong = {t: v for t, v in wrong.items() if t not in near}
        if wrong:
            report.append(f'{name}: the offsets differ (0 at the stop, 1 after: port, original) {wrong}')
        if adma_on != '0' or not bvol or bvol[-1].split()[-2:] != ['0', '0']:
            report.append(f'{name}: the stop did not end the ADMA with BVOL 0 ({adma_on}, {bvol[-1:]})')
        checked += len(want)
        print(f'movie end {name}: exchanges {first}..{last} (set-up {setup}, stop {stop}): the offsets at the stop '
              f'{got.get(0)} (original {tuple(want[0]) if 0 in want else "not in the capture"}), after it '
              f'{got.get(1)} ({tuple(want[1])}){" DIFFER" if wrong else ""}; ADMA off and BVOL 0 at the stop')
    return checked, len(found), report, halves


def main():
    for need in (CAPTURE / 'xchg.tbl', CAPTURE / 'iop_tick.tbl', CAPTURE / 'tap.wav.events', R.MOVIE):
        if not need.exists():
            sys.exit(f'FAIL: {need} missing (see the docstring)')
    BIN.mkdir(parents=True, exist_ok=True)
    R.BIN.mkdir(parents=True, exist_ok=True)
    ev = R.events()
    end = int(ev['s'][ev['k'] == R.KEY_ON][0])
    raw = R.columns(end)[:, 0:2].astype(np.int16)
    pcm_path = R.BIN / 'intro_pcm.raw'
    if not pcm_path.exists():
        R.pcm_frames()
    writes = [(int(e['s']), int(e['reg']), int(e['val']), int(e['cyc'])) for e in ev if e['k'] == R.WRITE]
    adma = [w for w in writes if w[1] == 0x5B0]
    assert [w[2] for w in adma[:2]] == [2, 0], ('core 1 ADMA: one start and one stop', adma[:4])
    on_s, _, _, on_cyc = adma[0]

    def sample(ee_cycle):
        """The tap sample an EE cycle falls in (IOP cycle = EE / 8, 768 per sample, anchored on the
        ADMA write's IOP cycle, which the event log keeps modulo 2^32)."""
        return on_s + (ee_cycle / 8 - anchor) / 768

    # the capture's exchanges and ticks
    xchg = []
    for cyc, lib, queue in rows('xchg', ('lib', 'queue')):
        bank, n = struct.unpack_from('<ii', lib, 0x3C)
        q = queue[bank * 0x1000:]
        xchg.append((cyc, [struct.unpack_from('<4I', q, 16 * i) for i in range(max(0, min(n, 255)))]))
    ticks = [cyc for cyc, in rows('iop_tick', ())]
    setup = next(i for i, (_, q) in enumerate(xchg) if any(c[0] == 0x46 for c in q))
    near = xchg[setup][0] / 8          # the set-up's exchange: the same 2^32 epoch as the ADMA write
    anchor = on_cyc + round((near - on_cyc) / 2 ** 32) * 2 ** 32
    keyon = next(i for i, (_, q) in enumerate(xchg) if any(c[0] == 0x4B for c in q))
    stop = next(i for i, (_, q) in enumerate(xchg) if any(c[0] == 0x47 for c in q))
    mute = max(i for i in range(setup, stop + 1) if any(c[0] == 0x28 and c[2] == 0 for c in xchg[i][1]))
    first, last = setup - 2, stop + 4
    script = []

    def put(at, order, kind, words=()):
        script.append((at, order, kind, tuple(words) + (0,) * (5 - len(words))))

    for i in range(first, last + 1):
        cyc, queue = xchg[i]
        at = math.ceil(sample(cyc))     # the samples before the event's moment are rendered
        put(at, 0, XCHG)
        if i == last:
            break
        # the period after exchange i: what exchange i + 1 carries, the feed loop's pass while it
        # runs (the set-up's period to the tail mute's)
        period(script, at, xchg[i + 1][1], setup <= i + 1 <= mute, put)
    lo, hi = sample(xchg[first][0]), sample(xchg[last][0])
    for cyc in ticks:
        s = sample(cyc)
        if lo < s < hi:
            put(math.ceil(s), -1, TICK)
    put(end, 99, END)
    script.sort(key=lambda e: (e[0], e[1]))
    with open(BIN / 'script.bin', 'wb') as f:
        for at, _, kind, w in script:
            f.write(struct.pack('<QI5I', at, kind, *[x & 0xFFFFFFFF for x in w]))
    counts = {k: sum(1 for e in script if e[2] == k) for k in (TICK, XCHG, CMD, FEED)}

    failures = []
    results = {}
    for name, flags in (('model', []), ('pcm-unity', ['-DEM_IOP_MUTATE_PCM_UNITY']),
                        ('adma-early', ['-DEM_IOP_MUTATE_ADMA_EARLY'])):
        exe = BIN / f'iop_pcm_input_{name}'
        subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off', *flags, '-Isrc',
                        *SOURCES, '-o', str(exe)], cwd=ROOT, check=True)
        out, log = BIN / f'input_{name}.raw', BIN / f'changes_{name}.txt'
        res = subprocess.run([str(exe), str(BIN / 'script.bin'), str(pcm_path), str(out), str(log)], cwd=ROOT,
                             capture_output=True, text=True)
        if res.returncode:
            failures.append(f'{name}: the harness failed: {res.stderr.strip()[-300:]}')
            continue
        got = np.fromfile(out, dtype='<i2').reshape(-1, 2)[:end]
        if len(got) < end:
            failures.append(f'{name}: {len(got)} samples rendered of {end}')
            continue
        bad = np.nonzero(np.any(got != raw, axis=1))[0]
        results[name] = (len(bad), int(bad[0]) if len(bad) else -1, log.read_text(), bad)
        print(f'{name}: {len(bad)} of {end} samples of core 1\'s input differ' +
              (f' (first {int(bad[0])}: port {got[bad[0]].tolist()}, original {raw[bad[0]].tolist()})'
               if len(bad) else ''))
    if 'model' in results:
        _, _, log, bad = results['model']
        # The one place the port cannot be exact: it runs a tick's libsd calls at the tick's first
        # sample, the original's 0x47 stopped the ADMA 1308 IOP cycles into its tick (1.7 samples),
        # so the port's input ends up to 2 samples before the original's (the masters are 0 there:
        # the tail's mute). Every other sample must be equal.
        stop_tick = math.ceil(sample(ticks[min(range(len(ticks)), key=lambda j: abs(sample(ticks[j]) - adma[1][0]))]))
        allowed = set(range(stop_tick, adma[1][0]))
        outside = [int(b) for b in bad if int(b) not in allowed]
        print(f'model: the differing samples {[int(b) for b in bad][:8]} lie between the 0x47 tick ({stop_tick}) and '
              f'the original\'s ADMA stop ({adma[1][0]}); {len(outside)} outside')
        if outside or len(bad) > 2:
            failures.append('the input differs from the original\'s')
        # BVOL (core 1's 0x794 / 0x796) and MMIX (0x198 / 0x598) against the event log
        changes = [tuple(int(x, 16) if j > 1 else int(x) for j, x in enumerate(line.split()[1:]))
                   for line in log.splitlines() if line.startswith('change ')]
        bvol = [(f, l, r) for f, kind, core, l, r in changes if kind == 2 and core == 1]
        mmix = [(f, core, l) for f, kind, core, l, r in changes if kind == 3]
        ev_bvol = {}
        for s, r, v, _ in writes:
            if r in (0x794, 0x796) and s < end:
                ev_bvol.setdefault(s, {})[r] = v
        ev_mmix = [(s, 0 if r == 0x198 else 1, v) for s, r, v, _ in writes if r in (0x198, 0x598) and s < end]
        port_bvol = [f for f, _, _ in bvol[::2]]
        orig_bvol = sorted(ev_bvol)
        if [(l, r) for _, l, r in bvol[1::2]] != [(ev_bvol[s][0x794], ev_bvol[s][0x796]) for s in orig_bvol]:
            failures.append(f'BVOL values: port {bvol}, original {ev_bvol}')
        off = [abs(a - b) for a, b in zip(port_bvol, orig_bvol)]
        if len(port_bvol) != len(orig_bvol) or max(off, default=0) > 8:
            failures.append(f'BVOL samples: port {port_bvol}, original {orig_bvol}')
        moff = [abs(a[0] - b[0]) for a, b in zip(mmix, ev_mmix)]
        if [(c, v) for _, c, v in mmix] != [(c, v) for _, c, v in ev_mmix] or max(moff, default=0) > 8:
            failures.append(f'MMIX: port {mmix}, original {ev_mmix}')
        stats = next(line for line in log.splitlines() if line.startswith('adma '))
        print(f'BVOL writes at port samples {port_bvol}, the event log\'s {orig_bvol}; MMIX {[m[0] for m in mmix]} '
              f'and {[m[0] for m in ev_mmix]}; {stats}')
    checked, ends, report, halves = movie_ends(BIN / 'iop_pcm_input_model', pcm_path)
    failures += report
    print(f'movie ends: {ends} captures; the offsets at the stop equal at {halves[0]}, one half apart at '
          f'{halves[1]}, not in the capture at {halves[2]}; 0 after the stop at all')
    for name in ('pcm-unity', 'adma-early'):
        if name in results and results[name][0] <= 2:
            failures.append(f'the {name} mutation was not caught')
    print(f'script: exchanges {first}..{last} (set-up {setup}, key-on {keyon}, tail mute {mute}, stop {stop}), '
          f'{counts[TICK]} ticks, {counts[CMD]} injected commands, {counts[FEED]} feed passes')
    if failures:
        print('FAIL: ' + '; '.join(failures))
        return 1
    print('PASS: the port\'s movie sound path gives core 1 the original\'s input on every sample of the E900 boot '
          'but the 2 inside the stop\'s tick, its BVOL and MMIX writes within 8 samples of the original\'s')
    return 0


if __name__ == '__main__':
    sys.exit(main())
