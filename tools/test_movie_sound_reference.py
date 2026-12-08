#!/usr/bin/env python3
"""The movie player's sound prologue and epilogue against the native em_stream_lanes_original.

00203350 (the blocking movie, main-loop step M) calls 001F9B20 before the movie
and 001F9BF0 after its two closing vblank waits (docs/SOUND_SECOND_HALF.md 5
item 10). The ORIGINAL instructions of both, of the SDK leaves they reach
(00119890, 0011A470, 0011A5C8, 00119978, 00119810, 0011A4D0) and of everything
they run inside the stream lanes (001FABB0 and its callees, 001F9820 and its
packers) execute in tools/test_stream_lanes_reference.py's bounded EE
interpreter over captured original RAM (the user's ../extermination-decomp/
build/startup-reference/ and s87/route images, never copied here), with the
same scripted workers: 001157F0 (each command in order), 0011A2B0 (the voice
allocator 001F9820 calls). Each call compares, beside that test's lane block,
ring, D_00275B2C and globals, the voice records' +0x00 / +0x1A of all 48
D_0027CCC0 records (the bytes 00119890 reads and 0011A470 writes; the native
side reaches them through its record workers).

Cases: the captured records and lane masks, then records poked to every
(state, kind) class 00119890 tells apart and lane masks with the sign bit set
(the C reads the mask as a signed word and shifts it arithmetically, so a set
bit 31 repeats into voices 32..47), set bits past voice 47, and empty masks.

Capture evidence (the fork, a kept recording): decomp build/sndpics/orig/
g75_area20_area21/spu_ev_r1878_1884, the AREA21 movie (E64S5) between rows 1880
and 1881. Its watch tables at 001F9B20's and 001F9BF0's entry hold the EE sound
state of each call; the native functions over those records and lanes must send
exactly the commands the original's next exchange carries (after 001FBC50's
two 0x16 for the prologue; the whole exchange for the epilogue) and leave the
lanes, D_00275B2C and the stream records as the next loop top holds them.
Skipped with a line when the capture is absent.

The movie player's own sound commands (SOUND_SECOND_HALF.md 5 item 11): the ORIGINAL instructions of
00206210 (002034C0's set-up), 00206520 (the gate's key-on), 00206320 (the end's stop), 002036E0's
two 00119978 calls after its feed loop and the SDK packers they reach (0011A758, 0011A770,
0011A788, 0011A7F0, 0011A830, 0011A848, 0011A888, 0011A8C8, 0011A918) run over the same RAM images
with 001157F0 and 00204080 scripted, against em_stream_lanes_00206210 / _00206520 / _00206320 /
_002036E0_tail_mute and the packers: every command, every return value and the sound object
D_002DF800's 0x58 bytes, for captured and poked objects, both output modes (D_0081011C), negative
and positive IOP buffers (D_00275B4C) and packer arguments on both sides of each bound. Against the
movie-end captures (decomp build/sndpics/orig, every movie end of the guided run): the native set-up
equals the original's exchange 3 after the movie's loop top command for command, the key-on the
first exchange with 0x4B, the tail mute the exchange with 0x28 before the stop, and the stop the
exchange with 0x47.

No original instruction bytes, disassembly or data are written by this file.
"""
import ctypes as C
import hashlib
import os
import random
import shutil
import struct
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_stream_lanes_reference as SL  # noqa: E402
from reference_mode import banner, pick, select  # noqa: E402

ROOT, DECOMP = SL.ROOT, SL.DECOMP
VOICES = 0x27CCC0
RECORD_BYTES = {VOICES + 0x6A * v + off + i for v in range(48) for off in (0x00, 0x1A) for i in range(2)}
EXECUTED = ((0x1F9BF0, 0xFC), (0x1F9B20, 0xC4), (0x119890, 0xE4), (0x11A470, 0x48), (0x11A5C8, 0x3C),
            (0x119978, 0x18), (0x119810, 0x14), (0x11A4D0, 0x14))
# 00119890's a0 = 1 arm (the tracks) is not reached from either function and not translated: its
# coverage is reported, not required.
PARTIAL = {0x119890}
# 0011A470's return of -1 (a voice at or past 0x30, or a kind other than 3): both callers call it
# only for a voice 00119890 reported as 4 (kind 3), so it is never taken from them.
UNREACHABLE = {0x11A4A0, 0x11A4A4}
CAPTURE = DECOMP / 'build/sndpics/orig/g75_area20_area21/spu_ev_r1878_1884'

EXTRA = r'''
static uint16_t rec_state[48], rec_kind[48];
static int w_vget(void *x, int32_t v, uint16_t *s, uint16_t *k)
{ (void)x; if (v < 0 || v >= 48) return -1; *s = rec_state[v]; *k = rec_kind[v]; return 0; }
static int w_vset(void *x, int32_t v, uint16_t s, uint16_t k)
{ (void)x; if (v < 0 || v >= 48) return -1; rec_state[v] = s; rec_kind[v] = k; return 0; }
void records_load(const uint16_t *s, const uint16_t *k)
{ memcpy(rec_state, s, sizeof rec_state); memcpy(rec_kind, k, sizeof rec_kind);
  L.workers.w_voice_get = w_vget; L.workers.w_voice_set = w_vset; }
void records_save(uint16_t *s, uint16_t *k) { memcpy(s, rec_state, sizeof rec_state); memcpy(k, rec_kind, sizeof rec_kind); }
static EmMovieSoundObject mobj;
static int w_204080(void *x, uint32_t m) { (void)x; return push(10, (int)m, 0, 0, 0); }
void wrapper_load(const int32_t *words)
{ memcpy(mobj.w, words, sizeof mobj.w); L.workers.w_00204080 = w_204080;
  L.fault.code = 0; L.fault.address = 0; nev = 0; }
void wrapper_save(int32_t *words) { memcpy(words, mobj.w, sizeof mobj.w); }
int call_wrapper(int fn, int64_t a0, int32_t a1, int32_t a2, int32_t a3, int32_t *result)
{
    int32_t p[4];
    *result = 0;
    switch (fn) {
    case 0x206210: return em_stream_lanes_00206210(&L, &mobj, a1, a2, a3, (int32_t)a0, result);
    case 0x206520: return em_stream_lanes_00206520(&L, &mobj, (uint8_t)a0);
    case 0x206320: return em_stream_lanes_00206320(&L, &mobj);
    case 0x2036E0: return em_stream_lanes_002036E0_tail_mute(&L);
    case 0x11A758: return em_stream_lanes_0011A758(&L);
    case 0x11A770: return em_stream_lanes_0011A770(&L);
    case 0x11A788: p[0] = (int32_t)a0; p[1] = a1; p[2] = a2; p[3] = a3;
                   return em_stream_lanes_0011A788(&L, p, result);
    case 0x11A7F0: return em_stream_lanes_0011A7F0(&L, (int32_t)a0, result);
    case 0x11A830: return em_stream_lanes_0011A830(&L, (int32_t)a0);
    case 0x11A848: return em_stream_lanes_0011A848(&L, (uint64_t)a0);
    case 0x11A888: return em_stream_lanes_0011A888(&L, (uint64_t)a0);
    case 0x11A8C8: return em_stream_lanes_0011A8C8(&L, (int32_t)a0, (uint32_t)a1, result);
    case 0x11A918: return em_stream_lanes_0011A918(&L, a0, a1, a2);
    }
    return -99;
}
static int32_t feed_status[0x40], dma_id, dma_pending, dma_left;
static int w_flush(void *x, int32_t a0) { (void)x; return push(11, a0, 0, 0, 0); }
static int w_setdma(void *x, const uint32_t *d, int32_t n, int32_t *id)
{ (void)x; push(12, (int)d[0], (int)d[1], (int)d[2], (int)d[3]); *id = dma_id; dma_left = dma_pending;
  return push(13, n, 0, 0, 0); }
static int w_dmastat(void *x, int32_t id, int32_t *stat)
{ (void)x; *stat = dma_left > 0 ? (dma_left--, 0) : -1; return push(14, id, 0, 0, 0); }
void feed_load(const int32_t *words, const int32_t *status, int32_t id, int32_t pending)
{ memcpy(mobj.w, words, sizeof mobj.w); memcpy(feed_status, status, sizeof feed_status);
  G.d281880 = feed_status; dma_id = id; dma_pending = pending;
  L.workers.w_0010BAA0 = w_flush; L.workers.w_0010BBE0 = w_setdma; L.workers.w_0010BBC0 = w_dmastat;
  L.fault.code = 0; L.fault.address = 0; nev = 0; }
int call_feed(int fn, const int32_t *a, int32_t *out)
{
    switch (fn) {
    case 0x2063B0: em_stream_lanes_002063B0(&mobj, 0x2DF800u, out); return 0;
    case 0x206470: return em_stream_lanes_00206470(&L, &mobj, (uint32_t)a[0]);
    case 0x206500: out[0] = em_stream_lanes_00206500(&mobj); return 0;
    case 0x11A938: return em_stream_lanes_0011A938(&L, a[0], out);
    case 0x206770: return em_stream_lanes_00206770(&L, &mobj, a[0], out);
    case 0x206810: return em_stream_lanes_00206810(&L, a, out);
    case 0x206970: return em_stream_lanes_00206970(&L, a[0], a[1], a[2], out);
    case 0x2065D0: return em_stream_lanes_002065D0(&L, &mobj, out);
    }
    return -99;
}
int fault_address_feed(void) { return (int)L.fault.address; }
int call_movie(int fn)
{
    if (fn == 0x1F9BF0) return em_stream_lanes_001F9BF0(&L);
    if (fn == 0x1F9B20) return em_stream_lanes_001F9B20(&L);
    return -99;
}
'''


class Trap(Exception):
    """The original divides by zero (the compiler adds no trap test; the EE's result for it is not
    modelled, so the native side must fault), or executes a trap."""


class EE(SL.EE):
    """The lanes test's interpreter plus the multiply the record index takes (00119890 / 0011A470:
    index * 0x6A): the EE's three-operand MULT (LO / HI, and LO into rd) and MFLO / MFHI."""

    lo = hi = 0

    def step(self, w):
        op, rs, rt, rd, fn = w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w & 63
        if op == 0 and fn in (26, 27):     # DIV / DIVU: LO the quotient (truncated), HI the remainder
            r = self.r
            a, b = (SL.sx(r[rs]), SL.sx(r[rt])) if fn == 26 else (r[rs] & 0xFFFFFFFF, r[rt] & 0xFFFFFFFF)
            if b == 0:                     # no trap test follows: the EE's result is not modelled
                raise Trap('division by zero')
            q = abs(a) // abs(b) * (1 if (a < 0) == (b < 0) else -1)
            self.lo, self.hi = SL.s32(q), SL.s32(a - q * b)
            return
        if op == 0 and fn in (13, 52):     # BREAK, TEQ: the division's traps
            if fn == 13 or self.r[rs] == self.r[rt]:
                raise Trap(hex(w))
            return
        if op == 0 and fn in (16, 18, 24, 25):
            r = self.r
            if fn == 24 or fn == 25:
                a, b = (SL.sx(r[rs]), SL.sx(r[rt])) if fn == 24 else (r[rs] & 0xFFFFFFFF, r[rt] & 0xFFFFFFFF)
                prod = a * b
                self.lo, self.hi = SL.s32(prod), SL.s32(prod >> 32)
                if rd:
                    r[rd] = self.lo
            elif fn == 16:
                r[rd] = self.hi
            else:
                r[rd] = self.lo
            r[0] = 0
            return
        super().step(w)


class Native(SL.Native):
    def __init__(self, out, music, voice):
        saved = SL.BRIDGE
        SL.BRIDGE = saved + EXTRA
        try:
            super().__init__(out, music, voice)
        finally:
            SL.BRIDGE = saved


class MovieCase(SL.Case):
    """A Case whose native twin also holds the 48 records' +0x00 / +0x1A."""

    def records(self):
        o = self.o
        return ([o.load(VOICES + 0x6A * v, 2, False) for v in range(48)],
                [o.load(VOICES + 0x6A * v + 0x1A, 2, False) for v in range(48)])

    def push(self):
        super().push()
        s, k = self.records()
        self.n.lib.records_load((C.c_uint16 * 48)(*s), (C.c_uint16 * 48)(*k))

    def call(self, fn, args=(), label=None):
        o, n = self.o, self.n
        label = label or hex(fn)
        self.input_region = o.read(SL.REGION, SL.REGION_SIZE)
        self.input_gp = o.read(SL.GP0, 12)
        o.reads.clear(); o.writes.clear(); self.events = []
        o.run(fn, args)
        result = n.lib.call_movie(fn)
        count = n.lib.take(n.events)
        native = [tuple(n.events[5 * i:5 * i + 5]) for i in range(count)]
        expected = [tuple(list(e) + [0] * (5 - len(e))) for e in self.events]
        assert n.lib.fault_code() == 0 and result == 0, (label, result, n.lib.fault_code(), hex(n.lib.fault_address()))
        assert native == expected, dict(case=label, native=native, original=expected)
        bad_reads = o.reads - SL.READABLE
        assert not bad_reads, (label, 'unmodelled reads', sorted(hex(a) for a in bad_reads)[:12])
        assert o.writes <= SL.WRITABLE, (label, 'unmodelled writes', sorted(hex(a) for a in o.writes - SL.WRITABLE)[:12])
        self.compare(label)
        s, k = (C.c_uint16 * 48)(), (C.c_uint16 * 48)()
        n.lib.records_save(s, k)
        assert (list(s), list(k)) == self.records(), (label, 'voice records', list(zip(s, k)), self.records())
        return expected


def record_pokes(rng):
    """Every record a (state, kind) pair from the classes 00119890 separates: state 1 with kind 1, 2,
    3 or another value, state 0 with kind 3 (00119890 says 0, so 0011A470 is not called) and others."""
    classes = [(1, 3), (1, 1), (1, 2), (1, 0), (1, 4), (0, 3), (0, 0), (2, 3), (0xFFFF, 3), (1, 0xFFFF)]
    out = []
    for v in range(48):
        s, k = rng.choice(classes)
        out += [(VOICES + 0x6A * v, s, 2), (VOICES + 0x6A * v + 0x1A, k, 2)]
    return out


def mask_pokes(rng, masks):
    return [(SL.REGION + 0x60 * lane + 8, m & SL.M64, 8) for lane, m in enumerate(masks)]


MASKS = [(0x3, 0x4, 0x8),                       # the boot's lanes: voices 0+1, 2, 3
         (0, 0, 0),
         (0x80000000, 0, 0x40000000),           # bit 31: the arithmetic shift repeats it into 32..47
         (0xFFFFFFFF, 0x7FFFFFFF, 0x1),
         (0xFFFF0000_00000001, 0x1_00000000, 0), # high words: not read (the C reads +0x08 as a word)
         (0xC0000003, 0x00010004, 0x00800008)]


def cases(elf, captures, native, rng):
    names = sorted(captures)
    chosen = select(names, 4, 0x1F9BF0, keep=lambda i, n: n in ('ref/roger-encounter/eeMemory.bin',
                                                               'ref/opening_ee.bin'))
    count = 0
    for name in chosen:
        base = captures[name]
        for fn in (0x1F9B20, 0x1F9BF0):
            MovieCase(elf, base, native).call(fn, label=f'{name} {fn:#x} as captured')
            count += 1
            grid = [(m, seed) for m in MASKS for seed in range(pick(6, 2))]
            for masks, seed in grid:
                r = random.Random(seed * 7919 + fn)
                pokes = mask_pokes(r, masks) + record_pokes(r)
                if seed % 2:
                    pokes += [(0x282154 + k, r.choice((0, 1, 2)), 1) for k in range(3)] + [
                        (0x8106F4, 1, 1), (0x8106F5, 1, 1), (0x282157, 2, 1), (SL.GP0, 0x39, 4)]
                MovieCase(elf, base, native, pokes, voices=r.choice(((0, 1, 2, 3), (4, 5, 6, 7), (-1, 0, 1, 2))))\
                    .call(fn, label=f'{name} {fn:#x} masks {masks} seed {seed}')
                count += 1
    return count, len(chosen), len(names)


# ------------------------------------------------------------ the movie player's own commands

OBJ, OBJ_SIZE = 0x2DF800, 0x58          # D_002DF800, the words 00206210 / 00206520 / 00206320 write
D275B4C, D81011C = 0x275B4C, 0x81011C
PARAMS = 0x2DF900                       # 0011A788's four-word block in the cases (untracked scratch)
WRAPPER_EXECUTED = ((0x206210, 0x104), (0x206520, 0xA4), (0x206320, 0x80), (0x11A758, 0x14),
                    (0x11A770, 0x14), (0x11A788, 0x68), (0x11A7F0, 0x3C), (0x11A830, 0x14),
                    (0x11A848, 0x3C), (0x11A888, 0x3C), (0x11A8C8, 0x50), (0x11A918, 0x1C))
# 002036E0's tail mute is its two calls of 00119978 (covered above) with (core, 0, 0).
REPORT = 10                             # the bridge's event kind for 00204080
# 00206520: the word after the D_0081011C == 0 path's closing branch and its delay slot; the
# other path enters at the word after it and no branch targets it (compiler padding; the decomp
# unit is byte-identical), so neither output mode runs it.
WRAPPER_UNREACHABLE = {0x206580}


def wrapper_case(elf, base, native, fn, args, obj, pokes=(), label=''):
    """One call on both sides; returns the original's commands."""
    o = EE(elf, base)
    events = []
    def iop(e):
        events.append((SL.IOP, *[SL.sx(e.r[4 + i]) for i in range(4)])); e.r[2] = 0
    def report(e):
        events.append((REPORT, SL.sx(e.r[4]), 0, 0, 0)); e.r[2] = 0
    o.calls.update({0x1157F0: iop, 0x204080: report})
    for i, w in enumerate(obj):
        o.save(OBJ + 4 * i, w & 0xFFFFFFFF, 4, track=False)
    for address, value, size in pokes:
        o.save(address, value & ((1 << (8 * size)) - 1), size, track=False)
    native.lib.wrapper_load((C.c_int32 * (OBJ_SIZE // 4))(*[SL.sx(w) for w in obj]))
    if fn == 0x2036E0:      # the tail mute: 002036E0's two calls, as it makes them
        o.run(0x119978, (0, 0, 0)); o.run(0x119978, (1, 0, 0))
        ret_o = None
    else:
        call_args = list(args)
        if fn == 0x206210:
            call_args = [OBJ] + call_args[1:4]
        elif fn in (0x206520, 0x206320):
            call_args = [OBJ]
        elif fn == 0x11A788:
            for i, w in enumerate(args[:4]):
                o.save(PARAMS + 4 * i, w & 0xFFFFFFFF, 4, track=False)
            call_args = [PARAMS]
        o.run(fn, call_args, wide=fn in (0x11A848, 0x11A888, 0x11A918))
        ret_o = SL.sx(o.r[2])
    result = C.c_int32()
    if fn == 0x206210:
        native_args = (C.c_int64(SL.sx(o.load(D275B4C, 4, False))), args[1], args[2], args[3])
    elif fn == 0x206520:
        native_args = (C.c_int64(o.load(D81011C, 1, False)), 0, 0, 0)
    elif fn in (0x206320, 0x2036E0, 0x11A758, 0x11A770):
        native_args = (C.c_int64(0), 0, 0, 0)
    elif fn == 0x11A788:
        native_args = (C.c_int64(SL.sx(args[0])), SL.sx(args[1]), SL.sx(args[2]), SL.sx(args[3]))
    elif fn in (0x11A848, 0x11A888, 0x11A918):
        native_args = (C.c_int64(SL.sx(args[0], 64)), *[SL.sx(a) for a in args[1:3]], 0) if fn == 0x11A918 \
            else (C.c_int64(SL.sx(args[0], 64)), 0, 0, 0)
    else:
        native_args = (C.c_int64(SL.sx(args[0])), *[SL.sx(a) for a in (list(args[1:]) + [0, 0, 0])[:3]])
    rc = native.lib.call_wrapper(fn, *native_args, C.byref(result))
    assert rc == 0 and native.lib.fault_code() == 0, (label, rc, native.lib.fault_code(), hex(native.lib.fault_address()))
    count = native.lib.take(native.events)
    got = [tuple(native.events[5 * i:5 * i + 5]) for i in range(count)]
    want = [tuple(list(e) + [0] * (5 - len(e))) for e in events]
    assert got == want, dict(case=label, native=got, original=want)
    # the C's return value (void functions: not compared)
    if fn in (0x206210, 0x11A788, 0x11A7F0, 0x11A8C8):
        assert result.value == ret_o, (label, 'return', result.value, ret_o)
    words = (C.c_int32 * (OBJ_SIZE // 4))()
    native.lib.wrapper_save(words)
    orig_words = [SL.sx(o.load(OBJ + 4 * i, 4, False)) for i in range(OBJ_SIZE // 4)]
    assert list(words) == orig_words, (label, 'D_002DF800', list(words), orig_words)
    stray = {a for a in o.writes if not OBJ <= a < OBJ + OBJ_SIZE}
    assert not stray, (label, 'writes outside the sound object', sorted(hex(a) for a in stray)[:8])
    allowed = set(range(OBJ, OBJ + OBJ_SIZE)) | set(range(D275B4C, D275B4C + 4)) | {D81011C} | \
        set(range(PARAMS, PARAMS + 16))
    stray = o.reads - allowed
    assert not stray, (label, 'reads outside the modelled bytes', sorted(hex(a) for a in stray)[:8])
    return [e[1:] for e in events if e[0] == SL.IOP]


def wrapper_cases(elf, captures, native):
    names = sorted(captures)
    chosen = select(names, 3, 0x206210, keep=lambda i, n: n == 'ref/opening_ee.bin')
    rng = random.Random(0x206210)
    count = 0
    edge32 = (0, 1, 0xF, 0x10, 0x11, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0x1FFFFF, 0x200000)
    for name in chosen:
        base = captures[name]
        captured = [int.from_bytes(base[OBJ + 4 * i:OBJ + 4 * i + 4], 'little') for i in range(OBJ_SIZE // 4)]
        objs = [captured] + [[rng.getrandbits(32) for _ in range(OBJ_SIZE // 4)] for _ in range(pick(3, 1))]
        for k, obj in enumerate(objs):
            for buf in (0xADC00, 0x1FFE00, 0, -1, -0x200, 0x7FFFFE00):
                for a3 in (0x6000, 0x1FFFFF, 0x200000):
                    wrapper_case(elf, base, native, 0x206210, (OBJ, 0x6FE540, 0x20000, a3), obj,
                                 [(D275B4C, buf & 0xFFFFFFFF, 4)], f'{name} 00206210 obj {k} buf {buf:#x} a3 {a3:#x}')
                    count += 1
            for mode in (0, 1, 0x80, 0xFF):
                wrapper_case(elf, base, native, 0x206520, (OBJ,), obj, [(D81011C, mode, 1)],
                             f'{name} 00206520 obj {k} mode {mode:#x}')
                count += 1
            wrapper_case(elf, base, native, 0x206320, (OBJ,), obj, (), f'{name} 00206320 obj {k}')
            wrapper_case(elf, base, native, 0x2036E0, (), obj, (), f'{name} 002036E0 tail mute obj {k}')
            count += 2
        obj = captured
        for fn in (0x11A758, 0x11A770):
            wrapper_case(elf, base, native, fn, (), obj, (), f'{name} {fn:#x}'); count += 1
        for a0 in edge32 + (0xFFFFFFFF_FFFFFFFF, 0x1_00000003, 0xFFFF, 0x10000):
            for fn in (0x11A848, 0x11A888):
                wrapper_case(elf, base, native, fn, (a0,), obj, (), f'{name} {fn:#x} {a0:#x}'); count += 1
            wrapper_case(elf, base, native, 0x11A918, (a0, rng.getrandbits(32), rng.getrandbits(32)), obj, (),
                         f'{name} 0011A918 {a0:#x}'); count += 1
        for a0 in edge32:
            wrapper_case(elf, base, native, 0x11A7F0, (a0,), obj, (), f'{name} 0011A7F0 {a0:#x}')
            wrapper_case(elf, base, native, 0x11A830, (a0,), obj, (), f'{name} 0011A830 {a0:#x}')
            count += 2
            for a1 in edge32[::pick(1, 3)]:
                wrapper_case(elf, base, native, 0x11A8C8, (a0, a1), obj, (), f'{name} 0011A8C8 {a0:#x} {a1:#x}')
                count += 1
        for p0 in (0, 1, 0xF, 0x10, 0xFFFFFFFF, 0x80000000):
            for p2 in edge32[::pick(1, 2)]:
                for p3 in (0x6000, 0x1FFFFF, 0x200000, 0xFFFFFFFF):
                    wrapper_case(elf, base, native, 0x11A788, (p0, 0x10400 + p0, p2, p3), obj, (),
                                 f'{name} 0011A788 {p0:#x} {p2:#x} {p3:#x}')
                    count += 1
    return count, len(chosen)


MOVIE_ENDS = ('g01_title_newgame/r262_270', 'g02_area11/r17032_17040', 'g04_area00/r8546_8554',
              'g04_area00/r11096_11104', 'g05_area02/r2444_2452', 'g05_area02/r14982_14990',
              'g11_area19/r3174_3182', 'g13_area15/r5117_5125')


def wrapper_capture_evidence(native):
    """The native set-up, key-on, tail mute and stop against each movie end's exchanges."""
    found = [DECOMP / 'build/sndpics/orig' / rel for rel in MOVIE_ENDS]
    found = [d for d in found if (d / 'xchg.tbl').exists() and (d / 'w_001F9BF0.tbl').exists()]
    if not found:
        print('wrapper capture evidence: skipped (no movie-end capture in decomp build/sndpics/orig)')
        return 0, 0
    sys.path.insert(0, str(DECOMP / 'tools')); __import__('pcsx2_session').fork_python()
    from pcsx2dbg.tables import Table
    def native_cmds(fn, a0=0):
        native.lib.wrapper_load((C.c_int32 * (OBJ_SIZE // 4))())
        result = C.c_int32()
        args = (C.c_int64(a0), 0x6FE540, 0x20000, 0x6000) if fn == 0x206210 else (C.c_int64(a0), 0, 0, 0)
        assert native.lib.call_wrapper(fn, *args, C.byref(result)) == 0 and native.lib.fault_code() == 0, hex(fn)
        count = native.lib.take(native.events)
        return [tuple(native.events[5 * i + 1:5 * i + 5]) for i in range(count) if native.events[5 * i] == SL.IOP]
    checks = 0
    for d in found:
        w = Table(d / 'w_001F9BF0.tbl').rows()[0]
        buf = struct.unpack_from('<i', w['iopbuf'], D275B4C - 0x275B18)[0]
        tops = [r['ee_cycle'] for r in Table(d / 'snd.tbl').rows()]
        top = max(t for t in tops if t < w['ee_cycle'])
        xs = []
        for r in Table(d / 'xchg.tbl').rows():
            if not top < r['ee_cycle'] < w['ee_cycle']:
                continue
            bank, n = struct.unpack_from('<ii', r['lib'], 0x3C)
            q = r['queue'][bank * 0x1000:]
            xs.append((r['ee_cycle'], [tuple(SL.sx(v) for v in struct.unpack_from('<4I', q, 16 * i))
                                       for i in range(max(0, min(n, 255)))]))
        xs = [c for _, c in sorted(xs)]
        assert native_cmds(0x206210, buf) == xs[2], (d.name, 'set-up', xs[2])
        keyon = next(c for c in xs if any(x[0] == 0x4B for x in c))
        assert native_cmds(0x206520, 0) == keyon, (d.name, 'key-on', keyon)
        stop_at = next(i for i, c in enumerate(xs) if any(x[0] == 0x47 for x in c))
        mute_at = max(i for i, c in enumerate(xs[:stop_at + 1]) if any(x[0] == 0x28 for x in c))
        mute = [x for x in xs[mute_at] if x[0] == 0x28]
        stop = [x for x in xs[stop_at] if x[0] != 0x28]
        assert native_cmds(0x2036E0) == mute, (d.name, 'tail mute', mute)
        assert native_cmds(0x206320) == stop, (d.name, 'stop', stop)
        checks += len(xs[2]) + len(keyon) + len(mute) + len(stop)
    return checks, len(found)


# ------------------------------------------------------------ the movie sound's feed

STATUS_C = 0x2817C0 + 0x180             # D_002817C0's third table: 0011A938's words
FEED_EXECUTED = ((0x2065D0, 412), (0x206770, 152), (0x206810, 348), (0x206970, 132), (0x2063B0, 188),
                 (0x206470, 132), (0x206500, 20), (0x11A938, 40))
# Words the compiler placed after an unconditional branch's delay slot that no branch targets:
# 002065D0's two register copies (the switch's arms) and 00206810's three duplicated statements
# (the inlined subexpressions of its arms). No input runs them.
FEED_UNREACHABLE = {0x20661C, 0x206668, 0x206884, 0x2068D0, 0x20691C}
FLUSH, SETDMA, SETDMA_N, DMASTAT = 11, 12, 13, 14   # the bridge's event kinds for the SDK calls
OUTS = 0x2DF900                         # the out-pointers' words in the cases (untracked scratch)


def feed_case(elf, base, native, fn, args, obj, status, pending=0, label='', unset=False):
    """One call of a feed function on both sides: the SDK calls in order, the result, the out
    words and the object; returns the original's result (None when it divided by zero, which the
    native side must answer with a fault)."""
    o = EE(elf, base)
    events = []
    dma = {'left': 0}
    def flush(e):
        events.append((FLUSH, SL.sx(e.r[4]), 0, 0, 0)); e.r[2] = 0
    def setdma(e):
        desc = [SL.sx(o.load((e.r[4] + 4 * i) & 0xFFFFFFFF, 4, False))
                for i in range(4)]
        events.append((SETDMA, *desc)); events.append((SETDMA_N, SL.sx(e.r[5]), 0, 0, 0))
        dma['left'] = pending
        e.r[2] = 0x5D
    def dmastat(e):
        events.append((DMASTAT, SL.sx(e.r[4]), 0, 0, 0))
        e.r[2] = 0 if dma['left'] > 0 else SL.s32(-1)
        dma['left'] -= 1
    o.calls.update({0x10BAA0: flush, 0x10BBE0: setdma, 0x10BBC0: dmastat})
    for i, w in enumerate(obj):
        o.save(OBJ + 4 * i, w & 0xFFFFFFFF, 4, track=False)
    for i, w in enumerate(status[0x30:0x40]):
        o.save(STATUS_C + 4 * i, w & 0xFFFFFFFF, 4, track=False)
    for i in range(8):
        o.save(OUTS + 4 * i, 0, 4, track=False)
    if fn == 0x2063B0:
        call = [OBJ, OUTS, OUTS + 4, OUTS + 8, OUTS + 12]
    elif fn == 0x206770:
        call = [OUTS, OUTS + 4, OUTS + 8, OUTS + 12, OBJ, args[0]]
    elif fn in (0x206470, 0x206500, 0x2065D0):
        call = [OBJ] + list(args)
    else:
        call = list(args)
    trapped = False
    try:
        o.run(fn, call)
    except Trap:
        trapped = True
    except AssertionError:      # unset: the original runs on with registers no case set
        if not unset:
            raise
    trapped = trapped or unset
    out = (C.c_int32 * 8)()
    a = (C.c_int32 * 8)(*[SL.sx(x) for x in (list(args) + [0] * 8)[:8]])
    native.lib.feed_load((C.c_int32 * (OBJ_SIZE // 4))(*[SL.sx(w) for w in obj]),
                         (C.c_int32 * 0x40)(*[SL.sx(w) for w in status]), 0x5D, pending)
    rc = native.lib.call_feed(fn, a, out)
    count = native.lib.take(native.events)
    got = [tuple(native.events[5 * i:5 * i + 5]) for i in range(count)]
    if trapped:
        assert rc == -1 and native.lib.fault_code() == SL_FAULT_BAD_INDEX, (label, 'divides by 0 or reads unset spans', rc,
                                                                            native.lib.fault_code())
        return None
    assert rc == 0 and native.lib.fault_code() == 0, (label, rc, native.lib.fault_code(),
                                                      hex(native.lib.fault_address_feed()))
    want = [tuple(list(e) + [0] * (5 - len(e))) for e in events]
    assert got == want, dict(case=label, native=got[:8], original=want[:8])
    ret = SL.sx(o.r[2])
    if fn in (0x2063B0, 0x206770):
        orig_out = [SL.sx(o.load(OUTS + 4 * i, 4, False)) for i in range(4)]
        assert list(out)[:4] == orig_out, (label, 'spans', list(out)[:4], orig_out)
    elif fn in (0x206500, 0x11A938, 0x206810, 0x206970, 0x2065D0):
        assert out[0] == ret, (label, 'return', out[0], ret)
    words = (C.c_int32 * (OBJ_SIZE // 4))()
    native.lib.wrapper_save(words)
    orig_words = [SL.sx(o.load(OBJ + 4 * i, 4, False)) for i in range(OBJ_SIZE // 4)]
    assert list(words) == orig_words, (label, 'D_002DF800', list(words), orig_words)
    stray = {x for x in o.writes if not (OBJ <= x < OBJ + OBJ_SIZE or OUTS <= x < OUTS + 32)}
    assert not stray, (label, 'writes outside the object', sorted(hex(x) for x in stray)[:8])
    allowed = set(range(OBJ, OBJ + OBJ_SIZE)) | set(range(STATUS_C, STATUS_C + 0x40)) | set(range(OUTS, OUTS + 32))
    stray = o.reads - allowed
    assert not stray, (label, 'reads outside the modelled bytes', sorted(hex(x) for x in stray)[:8])
    return ret


SL_FAULT_BAD_INDEX = 4


def feed_object(rng, mode, live=True):
    """A sound object in `mode`: the set-up's words (D_006FE540, 0x20000, the IOP buffer, 0x6000)
    with the counters anywhere they can be (live), or every word random."""
    w = [rng.getrandbits(32) for _ in range(OBJ_SIZE // 4)]
    if live:
        size, isize = rng.choice(((0x20000, 0x6000), (0x20000, 0x6000), (0x800, 0x400), (0x3000, 0x1400)))
        held = rng.choice((0, 0x3FF, 0x400, 0x6000, size, rng.randrange(0, size + 1)))
        w[0x2C // 4] = rng.choice((0, 0x10, 0x27, 0x28))
        w[0x30 // 4] = 0x6FE540
        w[0x34 // 4] = rng.choice((0, size - 0x400, rng.randrange(0, size)))
        w[0x38 // 4] = held
        w[0x3C // 4] = size
        w[0x40 // 4] = rng.getrandbits(20)
        w[0x44 // 4] = rng.choice((0xADC00, 0x1F0000))
        w[0x48 // 4] = isize
        w[0x4C // 4] = rng.choice((0, isize - 0x400, rng.randrange(0, isize // 0x400) * 0x400))
        w[0x54 // 4] = rng.choice((0, 0x400, isize, isize - 0x400, rng.randrange(0, isize + 1) & ~0x3FF))
    w[0] = mode
    return w


def feed_cases(elf, captures, native):
    names = sorted(captures)
    chosen = select(names, 2, 0x2065D0, keep=lambda i, n: n == 'ref/opening_ee.bin')
    rng = random.Random(0x2065D0)
    count = traps = 0
    for name in chosen:
        base = captures[name]
        def run(fn, args, obj, status, pending=0, label='', unset=False):
            nonlocal count, traps
            r = feed_case(elf, base, native, fn, args, obj, status, pending, f'{name} {label}', unset)
            count += 1
            traps += r is None
            return r
        status = lambda: [rng.getrandbits(32) for _ in range(0x30)] + \
            [rng.choice((0, 0x400, 0x5C00, 0x6000, rng.randrange(0, 0x18) * 0x400, rng.getrandbits(32)))
             for _ in range(0x10)]
        for trial in range(pick(60, 20)):
            mode = rng.choice((0, 1, 1, 2, 2, 2, 3))
            obj = feed_object(rng, mode, trial % 5 != 4)
            st = status()
            run(0x2065D0, (), obj, st, rng.choice((0, 0, 1, 3)), f'002065D0 {trial} mode {mode}')
            run(0x2063B0, (), feed_object(rng, rng.choice((0, 1, 2)), trial % 5 != 4), st, 0, f'002063B0 {trial}')
            run(0x206470, (rng.choice((0, 0x10, 0x28, 0x400, 0x7E8, 0x2000, rng.getrandbits(32))),),
                feed_object(rng, rng.choice((0, 0, 1, 2)), trial % 5 != 4), st, 0, f'00206470 {trial}')
            run(0x206500, (), feed_object(rng, 2, trial % 5 != 4), st, 0, f'00206500 {trial}')
            run(0x206770, (rng.choice((0, 0x400, 0x5C00, rng.getrandbits(32))),), feed_object(rng, 2, trial % 5 != 4),
                st, 0, f'00206770 {trial}')
        # the bounds: modes outside 0..3 fault natively (no case), sizes 0 divide by zero, 0011A938's a0
        for a0 in (0, 1, 15, 16, 17, 0x7FFFFFFF):
            run(0x11A938, (a0,), feed_object(rng, 0), status(), 0, f'0011A938 {a0:#x}')
        for mode in (4, -1, 0x7FFFFFFF):   # no case: the C reads spans none set (the native side faults)
            run(0x2065D0, (), feed_object(rng, mode), status(), 0, f'002065D0 mode {mode:#x}', unset=True)
        zero = feed_object(rng, 1); zero[0x48 // 4] = 0
        run(0x2065D0, (), zero, status(), 0, '002065D0 size 0')
        zero = feed_object(rng, 1); zero[0x3C // 4] = 0
        run(0x206470, (0x400,), zero, status(), 0, '00206470 size 0')
        for n in (0, -1, 0x400, 0x5C00):
            for pending in (0, 2):
                run(0x206970, (0xADC00, 0x6FE540, n), feed_object(rng, 0), status(), pending,
                    f'00206970 {n:#x} pending {pending}')
        spans = (0, 0x400, 0x800, 0x1C00, 0x5C00, 0x6000, 0x200, -0x400)
        for k in range(pick(120, 40)):
            a = [0xADC00 + rng.randrange(0, 24) * 0x400, rng.choice(spans), 0xADC00, rng.choice(spans),
                 0x6FE540 + rng.randrange(0, 128) * 0x400, rng.choice(spans), 0x6FE540, rng.choice(spans)]
            run(0x206810, tuple(a), feed_object(rng, 0), status(), 0, f'00206810 {k} {[hex(x) for x in a]}')
    return count, traps, len(chosen)


# ------------------------------------------------------------ capture evidence

def capture_evidence(native):
    """The native prologue / epilogue over the fork's watch-table state at each entry."""
    if not CAPTURE.exists():
        print(f'capture evidence: skipped ({CAPTURE} absent)')
        return 0
    sys.path.insert(0, str(DECOMP / 'tools')); __import__('pcsx2_session').fork_python()
    from pcsx2dbg.tables import Table
    snd = Table(CAPTURE / 'snd.tbl').rows()
    xchg = Table(CAPTURE / 'xchg.tbl').rows()
    checks = 0
    for fn, skip in ((0x1F9B20, 2), (0x1F9BF0, 0)):
        rows = Table(CAPTURE / f'w_{fn:08X}.tbl').rows()
        assert len(rows) == 1, (hex(fn), 'one call in the window', len(rows))
        w = rows[0]
        reply, voices, lib, iopbuf = w['reply'], w['voices'], w['lib'], w['iopbuf']
        at = lambda blob, base, addr, n: blob[addr - base:addr - base + n]
        region = at(reply, 0x2817C0, SL.REGION, SL.REGION_SIZE)
        ring = at(reply, 0x2817C0, SL.RING, 0x40)
        gp = at(iopbuf, 0x275B18, SL.GP0, 12)
        status = struct.unpack_from('<48i', reply, SL.STATUS - 0x2817C0)
        glob = [struct.unpack('<i', w['vblank'])[0], 0, 0, 0, 0, 0, 0]
        native.lib.load((C.c_uint8 * SL.REGION_SIZE)(*region), (C.c_uint8 * 0x40)(*ring), (C.c_uint8 * 12)(*gp),
                        (C.c_int32 * 7)(*glob), (C.c_int32 * 48)(*status))
        native.lib.set_sdk((C.c_int32 * 4)(0, 1, 2, 3), struct.unpack_from('<Q', lib, 0)[0],
                           *[struct.unpack_from('<I', iopbuf, 0x275B20 - 0x275B18 + 4 * k)[0] for k in range(3)])
        s = [struct.unpack_from('<H', voices, 0x6A * v)[0] for v in range(48)]
        k = [struct.unpack_from('<H', voices, 0x6A * v + 0x1A)[0] for v in range(48)]
        native.lib.records_load((C.c_uint16 * 48)(*s), (C.c_uint16 * 48)(*k))
        assert native.lib.call_movie(fn) == 0, (hex(fn), native.lib.fault_code(), hex(native.lib.fault_address()))
        count = native.lib.take(native.events)
        sent = [tuple(native.events[5 * i + 1:5 * i + 5]) for i in range(count) if native.events[5 * i] == SL.IOP]
        allocs = sum(1 for i in range(count) if native.events[5 * i] == SL.VALLOC)
        # the original's next exchange after the call (its commands leave with it)
        nxt = next(x for x in xchg if x['ee_cycle'] > w['ee_cycle'])
        bank, n = struct.unpack_from('<ii', nxt['lib'], 0x3C)
        q = nxt['queue'][bank * 0x1000:]
        orig = [tuple(SL.sx(v) for v in struct.unpack_from('<4I', q, 16 * i)) for i in range(n)]
        assert sent == orig[skip:], (hex(fn), 'commands', sent, orig)
        checks += len(sent)
        if fn == 0x1F9BF0:
            assert allocs == 4, ('001F9820 takes four voices', allocs)
            top = next(r for r in snd if r['ee_cycle'] > w['ee_cycle'])
            out_region, out_ring, out_gp = (C.c_uint8 * SL.REGION_SIZE)(*region), (C.c_uint8 * 0x40)(), (C.c_uint8 * 12)(*gp)
            native.lib.save(out_region, out_ring, out_gp, (C.c_int32 * 7)())
            treg = at(top['reply'], 0x2817C0, SL.REGION, SL.REGION_SIZE)
            for lane in range(3):
                for off, size in SL.LANE_FIELDS.items():
                    a = lane * 0x60 + off
                    assert bytes(out_region)[a:a + size] == treg[a:a + size], ('lane', lane, hex(off))
                    checks += 1
            assert bytes(out_region)[0x124:0x128] == treg[0x124:0x128], 'D_002820F4'
            assert bytes(out_region)[0x184:0x187] == treg[0x184:0x187], 'D_00282154..56'
            assert bytes(out_gp)[:4] == at(top['iopbuf'], 0x275B18, SL.GP0, 4), 'D_00275B2C'
            s2, k2 = (C.c_uint16 * 48)(), (C.c_uint16 * 48)()
            native.lib.records_save(s2, k2)
            ts = [struct.unpack_from('<HH', top['voices'], 0x6A * v)[0] for v in range(48)]
            tk = [struct.unpack_from('<H', top['voices'], 0x6A * v + 0x1A)[0] for v in range(48)]
            # 0011A2B0 is scripted here: it claims the four voices (state 1, kind 3) the capture shows
            for v in range(4):
                s2[v], k2[v] = 1, 3
            assert (list(s2), list(k2)) == (ts, tk), 'voice records after 001F9BF0'
            checks += 6
    print(f'capture evidence: g75 rows 1880..1881 (the AREA21 movie): 001F9B20 and 001F9BF0 send the '
          f"original's commands and leave its lanes, D_00275B2C and records ({checks} checks)")
    return checks


def main():
    start = time.time()
    elf = (DECOMP / 'config/SCUS_971.12').read_bytes()
    assert hashlib.sha256(elf).hexdigest() == SL.ELF_SHA, 'not the pinned boot ELF'
    captures = SL.load_captures()
    assert captures, 'no captured RAM images'
    for name, memory in captures.items():
        for lo, size in EXECUTED + SL.EXECUTED + FEED_EXECUTED:
            assert memory[lo:lo + size] == elf[lo - 0x100000 + 0x300:lo - 0x100000 + 0x300 + size], (name, hex(lo))
    SL.EE = EE           # the cases' interpreter (this process only)
    SL.READABLE.update(RECORD_BYTES)
    SL.WRITABLE.update(RECORD_BYTES)
    music, voice = SL.rows(elf, SL.MUSIC, SL.MUSIC_ROWS), SL.rows(elf, SL.VOICE, SL.VOICE_ROWS)
    out = ROOT / 'build/movie_sound_reference'; out.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix=f'bridge-{os.getpid()}-', dir=out))
    try:
        native = Native(work, music, voice)
        rng = random.Random(0x203350)
        count, used, total = cases(elf, captures, native, rng)
        coverage = []
        for lo, size in EXECUTED:
            words = range(lo, lo + size, 4)
            missed = [a for a in words if a not in SL.COVERED and a not in UNREACHABLE and EE(elf, b'').code(a) != 0]
            if lo in PARTIAL:
                coverage.append(f'{lo:08X} {len(words) - len(missed)}/{len(words)} (a0 = 0 arm only)')
                continue
            assert not missed, ('original instructions not exercised', hex(lo), [hex(a) for a in missed])
        evidence = capture_evidence(native)
        SL.COVERED.clear()
        wcount, wused = wrapper_cases(elf, captures, native)
        for lo, size in WRAPPER_EXECUTED:
            missed = [a for a in range(lo, lo + size, 4)
                      if a not in SL.COVERED and a not in WRAPPER_UNREACHABLE and EE(elf, b'').code(a) != 0]
            assert not missed, ('original instructions not exercised', hex(lo), [hex(a) for a in missed])
        wchecks, wends = wrapper_capture_evidence(native)
        SL.COVERED.clear()
        fcount, ftraps, fused = feed_cases(elf, captures, native)
        for lo, size in FEED_EXECUTED:
            missed = [a for a in range(lo, lo + size, 4)
                      if a not in SL.COVERED and a not in FEED_UNREACHABLE and EE(elf, b'').code(a) != 0]
            assert not missed, ('original instructions not exercised', hex(lo), [hex(a) for a in missed])
    finally:
        shutil.rmtree(work, ignore_errors=True)
    banner(f'{count} single-call cases', f'{used} of {total} RAM images')
    print(f'Original 001F9B20 / 001F9BF0: PASS {count} cases over {used} RAM images, '
          f'{evidence} capture checks; {"; ".join(coverage)}')
    print(f'Original 00206210 / 00206520 / 00206320 / 002036E0 tail mute and their packers: PASS {wcount} cases '
          f'over {wused} RAM images, every instruction; {wchecks} commands equal at {wends} movie ends '
          f'({time.time() - start:.1f} s)')
    print(f'Original 002065D0 / 00206770 / 00206810 / 00206970 / 002063B0 / 00206470 / 00206500 / 0011A938 '
          f'(the movie sound\'s feed): PASS {fcount} cases over {fused} RAM images ({ftraps} divisions by zero '
          f'or modes outside 0..3 answered by a fault), every instruction')


if __name__ == '__main__':
    main()
