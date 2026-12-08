#!/usr/bin/env python3
"""The RPC 0x64 exchanges around a movie: the live em_frame.c against the original (about 1 s).

docs/SOUND_SECOND_HALF.md 5 item 11. The original's main loop 001AAE40 (gs_readback_queue_run.c,
byte-matched) clears its vblank flag D_00810E98 at the loop top, runs the iteration, and at step P
waits until the vblank handler sets it again. The blocking movie 00203350 (byte-matched) runs at
step M: it queues its sound prologue (001FBC50, 001F9B20), waits twice on 001009C8 (sceGsSyncV:
0010BC90 clears INTC_STAT's VBLANK_S bit and waits for the next vblank), plays, waits twice more and
queues its epilogue 001F9BF0. Every vblank wakes the sound thread, whose RPC 0x64 exchange (001152D8,
the call at 0x001157B4) sends what was queued before it; the main thread's work after a wait comes
after that vblank's exchange. So, counting the exchanges after the movie iteration's loop top T(N):
  - the first carries the prologue (the first wait's vblank);
  - what the movie queues in the period after its j-th vblank (j = 0: the first wait's) leaves with
    exchange j + 2 (the setup 00206210 that 002034C0 runs after the second wait: exchange 3);
  - between T(N) and the next loop top T(N+1) there is one exchange per vblank the movie took: the
    flag set during the movie lets step P through at once, so T(N+1) runs in the field of the
    movie's last vblank, and 001F9BF0's commands leave with the first exchange after T(N+1);
  - from then on one exchange between consecutive loop tops.

Original side: the movie-end captures of the guided run (decomp build/sndpics/orig/*/r*, made by
capture_sound_original.py with --watch-pc 0x001F9BF0, kept): watch tables at every loop top
(0x001AAF28), at 001F9BF0's entry and at every exchange, ordered by EE cycle. Each must show the
pattern above (the prologue's 0x3D, the setup's 0x46 at exchange 3, the epilogue's 0x3C first after
T(N+1), as many exchanges between the tops as vsyncs, 001F9BF0 in T(N+1)'s field). Skipped with a
line when no capture is present.

Port side: src/game/em_frame.c linked with the recording stubs of
tests/main_loop_and_gap_frame_audit_test.c (mlg_movie_exchanges: the stub task dispatch arms the
movie and queues the prologue, pump call j queues a mark, the last call the epilogue), for movies of
several lengths; every queued mark must leave with the exchange the rule gives, the tops must hold
one exchange per pump call (each call is one vblank of the movie's field clock, em_movie_field.h)
and one per ordinary iteration. em_frame.c before lane SOUND-9 (the exchange at every step's top)
fails it: the epilogue leaves before T(N+1) and the setup with exchange 2.

Nothing original is printed beyond the compared counts and command numbers.
"""
import ctypes as C
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DECOMP = ROOT.parent / 'extermination-decomp'
ORIG = DECOMP / 'build/sndpics/orig'
OUT = ROOT / 'build/movie_exchange_order'
MOVIE_ENDS = ('g01_title_newgame/r262_270', 'g02_area11/r17032_17040', 'g04_area00/r8546_8554',
              'g04_area00/r11096_11104', 'g05_area02/r2444_2452', 'g05_area02/r14982_14990',
              'g11_area19/r3174_3182', 'g13_area15/r5117_5125')


def original():
    """Each capture's movie: (name, vsyncs from T(N) to T(N+1), the exchanges' commands from T(N)
    to the second exchange after T(N+1), the index of T(N+1) in that list, W's vsync == T(N+1)'s)."""
    sys.path.insert(0, str(DECOMP / 'tools'))
    try:
        __import__('pcsx2_session').fork_python()
        from pcsx2dbg.tables import Table
    except Exception as e:      # noqa: BLE001 - no fork client: the original side is skipped
        print(f'movie exchange order: original side skipped ({e})')
        return []
    found = []
    for rel in MOVIE_ENDS:
        d = ORIG / rel
        if not (d / 'snd.tbl').exists() or not (d / 'w_001F9BF0.tbl').exists() or not (d / 'xchg.tbl').exists():
            continue
        ctr = lambda r: struct.unpack('<I', r['counter'])[0]   # noqa: E731
        tops = [(r['ee_cycle'], r['vsync'], ctr(r)) for r in Table(d / 'snd.tbl').rows()]
        w = [(r['ee_cycle'], r['vsync'], ctr(r)) for r in Table(d / 'w_001F9BF0.tbl').rows()]
        assert len(w) == 1, (rel, '001F9BF0 calls', len(w))
        xs = []
        for r in Table(d / 'xchg.tbl').rows():
            bank, count = struct.unpack_from('<ii', r['lib'], 0x3C)
            q = r['queue'][bank * 0x1000:]
            cmds = [struct.unpack_from('<I', q, 16 * i)[0] for i in range(max(0, min(count, 255)))]
            xs.append((r['ee_cycle'], r['vsync'], cmds))
        movie_top = max(t for t in tops if t[0] < w[0][0])
        next_top = min(t for t in tops if t[0] > w[0][0])
        assert movie_top[2] == w[0][2] and next_top[2] == w[0][2] + 1, (rel, 'tops', movie_top, next_top, w)
        after = sorted(x for x in xs if x[0] > movie_top[0])
        inside = [x for x in after if x[0] < next_top[0]]
        tail = [x for x in after if x[0] > next_top[0]][:2]
        found.append((rel, next_top[1] - movie_top[1], [x[2] for x in inside + tail], len(inside),
                      w[0][1] == next_top[1] and not any(w[0][0] < x[0] < next_top[0] for x in xs)))
    return found


def check_original(found):
    for rel, vsyncs, cmds, n_in, w_field in found:
        assert n_in == vsyncs, (rel, 'exchanges between the tops', n_in, 'vsyncs', vsyncs)
        assert 0x3D in cmds[0] and 0x3F in cmds[0], (rel, 'the prologue is not the first exchange', cmds[0])
        assert 0x46 in cmds[2] and not any(0x46 in c for c in cmds[:2]), (rel, 'the setup is not exchange 3')
        assert 0x3C in cmds[n_in] and not any(0x3C in c for c in cmds[:n_in]), \
            (rel, 'the epilogue is not the first exchange after T(N+1)')
        assert cmds[n_in - 1] == [], (rel, 'the last vblank of the movie carries', cmds[n_in - 1])
        assert w_field, (rel, '001F9BF0 and T(N+1) are not in the movie\'s last field')
        print(f'movie exchange order: original {rel}: {vsyncs} vsyncs and exchanges between the movie\'s tops, '
              f'prologue 1, setup 3, epilogue {n_in + 1} (the first after the next top)')
    return len(found)


def build(src):
    OUT.mkdir(parents=True, exist_ok=True)
    lib = OUT / ('frame_movie.dylib' if sys.platform == 'darwin' else 'frame_movie.so')
    r = subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-Wpedantic', '-shared', '-fPIC',
                        '-Isrc', str(src), 'src/game/em_startup_load_gaps.c',
                        'tests/main_loop_and_gap_frame_audit_test.c', '-o', str(lib)],
                       cwd=ROOT, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit('movie exchange order: the stubs do not build against em_frame.c:\n' + r.stderr[-2000:])
    m = C.CDLL(str(lib))
    m.mlg_movie_exchanges.restype = C.c_int
    m.mlg_movie_exchanges.argtypes = [C.c_int, C.c_int, C.c_int, C.POINTER(C.c_int), C.c_int]
    return m


def port_run(m, before, calls, after):
    buf = (C.c_int * 512)()
    n = m.mlg_movie_exchanges(before, calls, after, buf, 512)
    assert n > 0, ('mlg_movie_exchanges', n)
    return list(buf[:n])


def check_port(m, calls, before=3, after=3):
    ev = port_run(m, before, calls, after)
    tops = [i for i, e in enumerate(ev) if e == -1]
    assert len(tops) == before + 1 + after, ('tops', len(tops))
    for k in range(1, len(tops)):
        n = tops[k] - tops[k - 1] - 1
        want = calls if k == before + 1 else 1
        assert n == want, (f'movie of {calls} vblanks', f'{n} exchanges between tops {k - 1} and {k}', 'want', want)
    t_n = tops[before]
    xs = [e for e in ev[t_n + 1:] if e != -1]       # the exchanges from T(N) on, in order
    def at(bit):
        hits = [i + 1 for i, e in enumerate(xs) if e & bit]
        assert len(hits) == 1, (f'movie of {calls} vblanks', hex(bit), 'sent', hits)
        return hits[0]
    assert at(1) == 1, (f'movie of {calls} vblanks', 'the prologue leaves with exchange', at(1))
    for j in range(calls):
        assert at(4 << j) == j + 2, (f'movie of {calls} vblanks', f'pump call {j} queued, sent with exchange',
                                     at(4 << j), 'want', j + 2)
    assert at(2) == calls + 1, (f'movie of {calls} vblanks', 'the epilogue leaves with exchange', at(2))
    return True


def main():
    found = original()
    n = check_original(found)
    if not n:
        print('movie exchange order: no movie-end capture (decomp build/sndpics/orig); original side skipped')
    m = build(ROOT / 'src/game/em_frame.c')
    lengths = (2, 3, 4, 7, 27)
    for calls in lengths:
        check_port(m, calls)
    print(f'movie exchange order: em_frame.c: movies of {", ".join(map(str, lengths))} vblanks: the prologue '
          'with exchange 1, pump call j\'s commands with exchange j + 2, the epilogue with the first after the next '
          'top, one exchange per vblank between the tops')
    print(f'PASS movie exchange order ({n} original movie ends, {len(lengths)} port movies)')


if __name__ == '__main__':
    main()
