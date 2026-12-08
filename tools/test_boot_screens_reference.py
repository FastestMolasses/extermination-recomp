#!/usr/bin/env python3
"""The boot's screens and task table.

Part 1: the ORIGINAL boot task 001AB7E0 from its step 1 (the
card check screen and the three logos, 001AB9D0, 001ABC60 and 001ABE10; the
bank loads 001FF1E0(0x1B / 0x1C), the audio levels, the hand-off 001AB790)
against em_startup.c's boot flow (docs/FINISH_LINE.md section 8.1).

The original's instructions run frame by frame over a zeroed task record
(slot 0 at D_0028A750, its address in scratchpad 0x70003B6C, step +8 = 1),
every callee hooked and logged: the fades 001AEDB0 / 001AEE10 / 001AEDE0, the
screen-module load 001FF080, the card check 0022A460 and its draws 001D1C50 /
001D1EA0 / 001D1EF0, the logo draw 001ABF90 (its four GS words name the logo),
the bank load 001FF1E0, the audio level 00119978, the hand-off 001AB790 and the
per-frame 001D2830. Both sides get the same scripted inputs each frame: the
fade state D_0028A9A0 (a fade-out reaches 2 after F frames; a fade-in clears),
the loader's busy flag D_00275BD8 (cleared L frames after the module load) and
the card check's answer (nonzero on its C-th call). em_startup is ticked from
em_startup_init; its first two ticks are the boot step 0 (the bank request,
completed at once) and the frame the original's step 0 ends, so its third
tick is the original's first frame of step 1.

Compared every frame: the calls (each fade with its speed, the module and bank
ids, the card check's start, the audio levels, the hand-off), the screen drawn
(001ABF90's logo or the card screen's draw) against em_startup_view's screen,
and the countdown +0x16 against the native timer while a logo counts down.

Part 2: the task table's reset 001AB650 (the main loop's start-up) against
em_task_init: the original over a table of random bytes, every byte of the
three 0x20-byte records at D_0028A750 against the native records (the state
+0, the function word +4, the task bytes +8..+0x1F) after em_task_init over
tasks registered with random task bytes; nothing else in RAM written.

Part 4: the title flow's movie phase (docs/FINISH_LINE.md section 8.1, the
row 001AC3B0): the ORIGINAL title task 001AC070 from its state 0 (the boot's
title: D_00275BDC 0) with its step-1 routine 001AC3B0 executed as original
code, against em_startup's title flow from em_startup_reinstall_001AC070.
Each tick the read phase D_00282157 is scripted (busy for G ticks after the
teardown's first tick); after the task the main loop's movie step runs: when
the movie byte D_00821058 is 1 the movie plays inside that tick (00203350, a
blocking call) and the byte is cleared, so the native side completes its
movie request in the tick it is made. Compared every tick: the calls (the
fade 001AEDB0, the teardown 001FBC50 + 001FABB0 against the AUDIO_STOP event
the frontend services with those two, the movie with its selector D_00275C78
against the request's id, and the first call of the menu 001AC480 against
menu_tick's first tick); the original stores nothing but the task record's
+8 / +9 / +0xA / +0xE, D_00275BD4, D_00821058, D_00275C78 and the
scratchpad's 0x70003B90.

Native arm64 macOS (cc); quick: one script, EM_TEST_FULL=1: a sweep of L, F and C.
  python3 tools/test_boot_screens_reference.py
"""
import ctypes as C
import itertools
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DECOMP = ROOT.parent / "extermination-decomp"
sys.path.insert(0, str(ROOT / 'tools'))
import reference_mode as RM  # noqa: E402
from test_player_slide_reference import EE, read_elf, RETURN  # noqa: E402

TASK = 0x28A750
FADE, BUSY = 0x28A9A0, 0x275BD8
LOGO = {0x2005C40621322A00: 'logo_a', 0x2006040621422E00: 'logo_b', 0x2006000621322A00: 'logo_c'}
SCREEN = ['none', 'card', 'logo_a', 'logo_b', 'logo_c', 'movie', 'title', 'external']
# EmStartupEventKind (em_startup.h)
K_BOOT, K_MODULE, K_BANK, K_CARD = 0, 1, 2, 3
K_FULL, K_IN, K_OUT, K_LEVEL = 7, 8, 9, 11
K_MOVIE, K_STOP, K_EFFECT = 5, 10, 12
SHIM = r'''
#include "game/em_startup.h"
#include "game/em_task.h"
#include "game/em_scene_state.h"
#include <string.h>
static EmSceneState SS;
void shim_settings(unsigned char out[16])
{
    memset(SS.d810118, 0xAA, sizeof SS.d810118);
    em_scene_settings_001AB430(&SS);
    memcpy(out, SS.d810118, 16);
}
static EmStartup S;
static int kind[64], id[64], val[64], nev;
static unsigned serial[64];
static unsigned sync_mask;
static void notify(void *u, const EmStartupEvent *e)
{
    (void)u;
    if (nev < 64) { kind[nev] = e->kind; id[nev] = e->id; val[nev] = e->value; serial[nev] = e->serial; nev++; }
    if (e->serial && (sync_mask >> e->kind & 1u)) em_startup_complete(&S, e->serial, 1);
}
void shim_init(unsigned mask) { nev = 0; sync_mask = mask; em_startup_init(&S, notify, 0); }
void shim_mask(unsigned mask) { sync_mask = mask; }
int shim_tick(int fade)
{
    EmStartupInput in = {0};
    in.fade_state = fade;
    nev = 0;
    em_startup_tick(&S, &in);
    return nev;
}
void shim_event(int i, int out[4]) { out[0] = kind[i]; out[1] = id[i]; out[2] = val[i]; out[3] = (int)serial[i]; }
int shim_complete(unsigned s) { return em_startup_complete(&S, s, 1); }
static void nop(void) {}
void shim_task_fill(unsigned seed)
{
    for (int i = 0; i < EM_TASK_SLOTS; ++i) {
        EmTask *t = em_task_register(i, nop);
        t->state = (uint8_t)(seed >> (i * 3));
        for (int k = 0; k < EM_TASK_USER_BYTES; ++k) {
            seed = seed * 1103515245u + 12345u;
            t->user[k] = (uint8_t)(seed >> 16) | 1u;
        }
    }
}
void shim_task_init(void) { em_task_init(); }
int shim_task_read(int slot, unsigned char out[32])
{
    const EmTask *t = em_task_slot(slot);
    if (!t) return -1;
    for (int k = 0; k < 32; ++k) out[k] = 0xEE;
    out[0] = t->state;
    unsigned w = t->fn ? 1u : 0u;
    for (int k = 0; k < 4; ++k) out[4 + k] = (unsigned char)(w >> (8 * k));
    for (int k = 0; k < EM_TASK_USER_BYTES; ++k) out[8 + k] = t->user[k];
    return em_task_current() != 0;
}
void shim_title(void) { nev = 0; em_startup_init(&S, notify, 0); em_startup_reinstall_001AC070(&S); }
int shim_tick_title(int fade, int gate)
{
    EmStartupInput in = {0};
    in.fade_state = fade;
    in.d282157 = (unsigned char)gate;
    nev = 0;
    em_startup_tick(&S, &in);
    return nev;
}
void shim_state(int fade, int out[6])
{
    EmStartupInput in = {0};
    in.fade_state = fade;
    EmStartupView v = em_startup_view(&S, &in);
    out[0] = (int)S.flow; out[1] = (int)S.major; out[2] = (int)S.sub; out[3] = (int)S.aux;
    out[4] = (int)S.timer; out[5] = (int)v.screen;
}
'''


def build():
    out = ROOT / 'build/boot_screens'
    out.mkdir(parents=True, exist_ok=True)
    (out / 'shim.c').write_text(SHIM)
    lib = out / 'libboot_screens.dylib'
    subprocess.run(['cc', '-O1', '-shared', '-fPIC', '-Wall', '-Werror', '-I', str(ROOT / 'src'),
                    str(ROOT / 'src/game/em_startup.c'), str(ROOT / 'src/game/em_task.c'), str(out / 'shim.c'), '-o', str(lib)], check=True)
    n = C.CDLL(str(lib))
    n.shim_tick.restype = C.c_int
    n.shim_complete.argtypes = [C.c_uint]
    return n


class Script:
    """The inputs both sides get: the fade state and the loader flag follow the
    original's own calls; the card check answers on its C-th call."""

    def __init__(self, loader, fade, card):
        self.loader, self.fade, self.card = loader, fade, card
        self.fade_state, self.fade_at, self.fade_kind = 0, 0, None
        self.busy_until = None
        self.card_calls = 0

    def inputs(self, frame):
        if self.fade_kind == 'out':
            self.fade_state = 2 if frame - self.fade_at >= self.fade else 3
        elif self.fade_kind == 'in':
            self.fade_state = 0 if frame - self.fade_at >= self.fade else 1
        elif self.fade_kind == 'full':
            self.fade_state = 2
        busy = int(self.busy_until is not None and frame < self.busy_until)
        return self.fade_state, busy

    def saw(self, frame, event):
        if event[0] in ('fade_out', 'fade_in', 'fade_full'):
            self.fade_kind, self.fade_at = event[0][5:], frame
        elif event[0] == 'module':
            self.busy_until = frame + self.loader


def original(elf, script, frames=3000):
    """[(events, drawn, countdown)] per frame until the hand-off."""
    ee = EE(elf)
    ee.save(0x70003B6C, TASK)
    ee.save(TASK + 8, 1, 1)
    log, drawn, state = [], [], {'card_sub': False}

    def hook(name):
        def h(e):
            a = [e.r[4 + i] & 0xFFFFFFFFFFFFFFFF for i in range(4)]
            r = 0
            if name == 'fade_full':
                log.append(('fade_full', 0))
            elif name in ('fade_in', 'fade_out'):
                log.append((name, a[0] & 0xFFFFFFFF))
            elif name == 'module':
                assert e.load(BUSY, 1) == 1, 'the module load before the busy flag'
                log.append(('module', a[1] & 0xFFFFFFFF))
            elif name == 'bank':
                log.append(('bank', a[0] & 0xFFFFFFFF))
            elif name == 'level':
                assert a[1] & 0xFFFFFFFF == a[2] & 0xFFFFFFFF, a
                log.append(('level', a[0] & 0xFFFFFFFF, a[1] & 0xFFFFFFFF))
            elif name == 'handoff':
                log.append(('handoff',))
            elif name == 'card':
                if not state['card_sub']:
                    log.append(('card',))
                    state['card_sub'] = True
                script.card_calls += 1
                r = 1 if script.card_calls >= script.card else 0
            elif name == 'logo':
                drawn.append(LOGO[a[0]])
            elif name == 'card_draw':
                drawn.append('card')
            e.r[2] = r
        return h
    names = {0x1AEDB0: 'fade_full', 0x1AEE10: 'fade_in', 0x1AEDE0: 'fade_out', 0x1FF080: 'module',
             0x22A460: 'card', 0x1D1C50: 'card_draw', 0x1D1EF0: 'card_draw', 0x1D1EA0: 'quiet',
             0x1ABF90: 'logo', 0x1FF1E0: 'bank', 0x119978: 'level', 0x1AB790: 'handoff', 0x1D2830: 'quiet'}
    ee.hooks = {a: hook(n) for a, n in names.items()}
    out = []
    for frame in range(frames):
        fade, busy = script.inputs(frame)
        ee.save(FADE, fade, 2)
        ee.save(BUSY, busy, 1)
        del log[:], drawn[:]
        ee.r[31] = RETURN
        ee.run(0x1AB7E0)
        for ev in log:
            script.saw(frame, ev)
        out.append((fade, list(log), list(drawn), ee.load(TASK + 0x16, 2), ee.load(TASK + 8, 1), ee.load(TASK + 9, 1)))
        if ('handoff',) in log:
            return out
    raise AssertionError('the original boot task did not hand off')


def native(n, frames, loader, card):
    """The same frames through em_startup; returns per frame (events, screen, timer, major)."""
    n.shim_init(1 << K_BOOT | 1 << K_BANK | (1 << K_CARD if card == 1 else 0))
    for _ in range(2):                          # step 0: the bank request, then its end
        n.shim_tick(0)
    pending = {}                                # serial -> the tick to complete it before
    out = []
    buf = (C.c_int * 6)()
    ev = (C.c_int * 4)()
    for frame, (fade, *_rest) in enumerate(frames):
        for s, at in list(pending.items()):
            if frame >= at:
                assert n.shim_complete(s) == 1, (frame, s)
                del pending[s]
        n.shim_state(fade, buf)
        flow0 = buf[0]
        got = []
        for i in range(n.shim_tick(fade)):
            n.shim_event(i, ev)
            k, i_d, v, s = list(ev)
            if k == K_FULL:
                got.append(('fade_full', v))
            elif k == K_IN:
                got.append(('fade_in', v))
            elif k == K_OUT:
                got.append(('fade_out', v))
            elif k == K_MODULE:
                got.append(('module', i_d))
                pending[s] = frame + loader
            elif k == K_BANK:
                got.append(('bank', i_d))
            elif k == K_CARD:
                got.append(('card',))
                if card > 1:
                    pending[s] = frame + card - 1
            elif k == K_LEVEL:
                got.append(('level', i_d, v))
            else:
                raise AssertionError((frame, 'an event the boot does not make', k))
        n.shim_state(fade, buf)
        if buf[0] != flow0:
            got.append(('handoff',))
        out.append((got, SCREEN[buf[5]], buf[4], buf[1], buf[2]))
    return out


def compare(n, elf, loader, fade, card):
    script = Script(loader, fade, card)
    o = original(elf, script)
    v = native(n, o, loader, card)
    checks = 0
    for frame, ((fd, events, drawn, count, step, sub), (got, screen, timer, major, nsub)) in enumerate(zip(o, v)):
        where = (loader, fade, card, frame, 'step', step, sub, 'native', major, nsub)
        assert got == events, (where, 'calls', got, events)
        shown = drawn[0] if drawn else 'none'
        assert len(set(drawn)) <= 1, (where, drawn)
        assert screen == shown, (where, 'screen', screen, shown)
        if shown.startswith('logo') and ('fade_out', 4) not in events:
            assert timer == count, (where, 'countdown', timer, count)
        checks += 3
    return len(o), checks


class TaskEE(EE):
    """The bounded EE with PCPYH, which the SDK memset 00121A28 runs (its
    fill word spread over the quadword)."""

    def mmi(self, word, pc):
        if (word & 63) == 0x29 and (word >> 6 & 31) == 0x1B:                    # pcpyh
            rt, rd = word >> 16 & 31, word >> 11 & 31
            lo, hi = self.r[rt] & 0xFFFF, self.rh[rt] & 0xFFFF
            if rd:
                self.r[rd] = lo * 0x0001000100010001
                self.rh[rd] = hi * 0x0001000100010001
            return
        return EE.mmi(self, word, pc)


def task_reset(n, elf, seed):
    """001AB650 over random records against em_task_init; returns the checks."""
    import random
    rng = random.Random(seed)
    ee = TaskEE(elf)
    table = bytes(rng.randrange(256) for _ in range(0x60))
    ee.write(TASK, table)
    ee.save(0x70003B6C, TASK + 0x20)
    before = bytes(ee.mem)
    ee.call(0x1AB650)
    after = bytes(ee.mem)
    assert after[TASK:TASK + 0x60] == bytes(0x60), ('001AB650 left bytes', after[TASK:TASK + 0x60].hex())
    changed = [a for a in range(len(before)) if before[a] != after[a] and not TASK <= a < TASK + 0x60] \
        if before[:TASK] != after[:TASK] or before[TASK + 0x60:] != after[TASK + 0x60:] else []
    assert not changed, ('001AB650 wrote outside the table', [hex(a) for a in changed[:8]])
    n.shim_task_fill(rng.randrange(1 << 32))
    n.shim_task_init()
    rec = (C.c_ubyte * 32)()
    checks = 0
    for slot in range(3):
        assert n.shim_task_read(slot, rec) == 0, (slot, 'a current task after em_task_init')
        o = after[TASK + 0x20 * slot:TASK + 0x20 * slot + 0x20]
        for k in [0] + list(range(4, 0x20)):
            assert rec[k] == o[k], (seed, slot, hex(k), rec[k], o[k])
            checks += 1
    return checks


RESET_ZERO = ((0x810E80, 2), (0x821058, 1), (0x275C78, 1))   # D_00810E80, D_00821058, D_00275C78
TABLE, TABLE_WORDS = 0x28A490, 0xAF                               # the resource table D_0028A490
FADE_BLOCKS = ((0x28A7B0, 0x120), (0x28A8E0, 0xC0), (0x28A9A0, 6))  # 001AEA50 / 001AE900 (test-fade-packets-reference)
SNAP = DECOMP / 'build/fork_refs/boot_card/snap/card_check_start/eeMemory.bin'


def boot_reset(n, elf):
    """001AB430, the boot's reset, over the ELF image with every byte it may
    store poisoned first; 0010C648 and 001FC9B0 hooked (each called once).
    Every byte it changes must be one of: the settings D_00810118..23, equal
    to em_scene_settings_001AB430's; the resource table's 0xAF words zero but
    D_0028A734 = 0xB00000; D_00810E80, D_00821058, D_00275C78 and the
    scratchpad's 0x70003B90 / 0x70003B64 zero; the fade and letterbox blocks
    and the fade state (001AEA50, test-fade-packets-reference's); its stack.
    Then the fork's RAM at the boot's card check (decomp
    build/fork_refs/boot_card/snap, tools/boot_card_capture.py), after
    001AB430 and before anything else stores the settings: D_00810118..23
    equal to the port's. Returns the bytes checked."""
    ee = TaskEE(elf)
    calls = []
    for a in (0x10C648, 0x1FC9B0):
        ee.hooks[a] = lambda e, a=a: (calls.append(a), e.ret_int(0))
    poison = [(0x810118, 0x10)] + [(a, s) for a, s in RESET_ZERO] + [(TABLE, 4 * TABLE_WORDS)]
    for a, size in poison:
        ee.write(a, bytes([0xAA]) * size)
    ee.spad[0x3B90] = 0xAA
    ee.spad[0x3B64:0x3B68] = b'\xAA' * 4
    before = bytes(ee.mem)
    sp = ee.r[29] & 0xFFFFFFFF
    ee.call(0x1AB430)
    after = bytes(ee.mem)
    assert calls == [0x10C648, 0x1FC9B0], ('001AB430 callees', [hex(c) for c in calls])
    native = (C.c_ubyte * 16)()
    n.shim_settings(native)
    assert after[0x810118:0x810124] == bytes(native)[:0xC], ('settings', after[0x810118:0x810128].hex(),
                                                              bytes(native).hex())
    assert after[0x810124:0x810128] == b'\xAA' * 4, 'D_00810124.. stored'
    table = bytearray(4 * TABLE_WORDS)
    table[0xA9 * 4:0xA9 * 4 + 4] = struct.pack('<I', 0xB00000)
    assert after[TABLE:TABLE + 4 * TABLE_WORDS] == bytes(table), 'the resource table'
    for a, size in RESET_ZERO:
        assert after[a:a + size] == bytes(size), ('not zeroed', hex(a))
    assert ee.spad[0x3B90] == 0 and bytes(ee.spad[0x3B64:0x3B68]) == bytes(4), 'the scratchpad words'
    allowed = [(0x810118, 0xC), (TABLE, 4 * TABLE_WORDS)] + list(RESET_ZERO) + list(FADE_BLOCKS)
    for i in range(len(before)):
        if before[i] != after[i] and not any(a <= i < a + s for a, s in allowed) and not sp - 0x400 <= i < sp:
            raise AssertionError(('001AB430 stored outside its stores', hex(i)))
    checks = 0xC + 4 * TABLE_WORDS + sum(s for _, s in RESET_ZERO) + 5
    snap = SNAP.read_bytes()
    assert snap[0x810118:0x810124] == bytes(native)[:0xC], ('the fork\'s settings at the boot',
                                                             snap[0x810118:0x810124].hex(), bytes(native).hex())
    return checks + 0xC


MOVIE_BYTE, SELECTOR, GATE, BD4, BDC = 0x821058, 0x275C78, 0x282157, 0x275BD4, 0x275BDC


def title_original(elf, gate):
    """001AC070 from state 0 with 001AC3B0 as original code; per tick (calls, +8, +9) until the menu's first
    call. `gate` ticks of a busy read phase follow the teardown's tick."""
    ee = EE(elf)
    ee.save(0x70003B6C, TASK)
    ee.save(BDC, 0, 1)
    ee.save(SELECTOR, 0x5A, 1)                   # poisoned: 001AC3B0 state 1 must clear it
    log = []

    def hook(name):
        def h(e):
            if name != 'quiet':
                log.append((name,))
            e.r[2] = 0
        return h
    names = {0x1AEDB0: 'fade_full', 0x1D1EF0: 'quiet', 0x1FBC50: 'sfx_stop', 0x1FABB0: 'lanes_stop',
             0x1AC480: 'menu', 0x1D2830: 'quiet'}
    ee.hooks = {a: hook(n) for a, n in names.items()}
    allowed = [(TASK + 8, 3), (TASK + 0xE, 1), (BD4, 4), (MOVIE_BYTE, 1), (SELECTOR, 1)]
    out, stop_at = [], None
    for tick in range(64):
        ee.save(GATE, 1 if stop_at is not None and stop_at < tick <= stop_at + gate else 0, 1)
        before = bytes(ee.mem)
        sp = ee.r[29] & 0xFFFFFFFF
        del log[:]
        ee.r[31] = RETURN
        ee.run(0x1AC070)
        after = bytes(ee.mem)
        if before != after:
            for i in range(len(before)):
                if before[i] != after[i] and not any(a <= i < a + n for a, n in allowed) \
                        and not sp - 0x400 <= i < sp:
                    raise AssertionError(('001AC070 / 001AC3B0 stored outside their stores', tick, hex(i)))
        if ('sfx_stop',) in log:
            stop_at = tick
        calls = list(log)
        if ee.load(MOVIE_BYTE, 1) == 1:          # the main loop's movie step: the movie inside this tick
            calls.append(('movie', ee.load(SELECTOR, 1)))
            ee.save(MOVIE_BYTE, 0, 1)
        out.append((calls, ee.load(TASK + 8, 1), ee.load(TASK + 9, 1)))
        if ('menu',) in calls:
            return out
    raise AssertionError('the original title task did not reach its menu')


def title_native(n, ticks, gate):
    """em_startup's title flow over the same ticks; the movie request completed in its own tick."""
    n.shim_title()
    n.shim_mask(1 << K_MOVIE)
    ev = (C.c_int * 4)()
    out, stop_at = [], None
    for tick in range(ticks):
        busy = 1 if stop_at is not None and stop_at < tick <= stop_at + gate else 0
        got = []
        for i in range(n.shim_tick_title(2, busy)):
            n.shim_event(i, ev)
            k, i_d, _v, _s = list(ev)
            if k == K_FULL:
                got.append(('fade_full',))
            elif k == K_STOP:                    # em_frontend's AUDIO_STOP in the movie phase: 001FBC50, 001FABB0
                got += [('sfx_stop',), ('lanes_stop',)]
                stop_at = tick
            elif k == K_MOVIE:
                got.append(('movie', i_d))
            elif k in (K_EFFECT, K_MODULE):      # menu_tick sub 0: 001AC480's first call
                if ('menu',) not in got:
                    got.append(('menu',))
            else:
                raise AssertionError((tick, 'an event the title flow does not make here', k))
        out.append(got)
    return out


def title_movie(n, elf, gate):
    o = title_original(elf, gate)
    v = title_native(n, len(o), gate)
    for tick, ((calls, step, sub), got) in enumerate(zip(o, v)):
        assert got == calls, (gate, tick, 'step', step, sub, 'native', got, 'original', calls)
    movie = [t for t, (c, _s, _u) in enumerate(o) if any(x[0] == 'movie' for x in c)]
    stop = [t for t, (c, _s, _u) in enumerate(o) if ('sfx_stop',) in c]
    assert movie == [stop[0] + 1 + gate] and len(o) == movie[0] + 4, (gate, stop, movie, len(o))
    return len(o)


def main():
    elf = read_elf()
    n = build()
    cases = list(itertools.product((1, 2, 7), (1, 16), (1, 2, 9)))
    chosen = RM.select(cases, 1, 7, keep=lambda i, c: c == (2, 16, 9))
    frames = checks = 0
    for loader, fade, card in chosen:
        f, c = compare(n, elf, loader, fade, card)
        frames += f
        checks += c
    seeds = range(RM.pick(16, 2))
    table = sum(task_reset(n, elf, seed) for seed in seeds)
    reset = boot_reset(n, elf)
    gates = RM.select((0, 1, 3, 17), 2, 2, keep=lambda i, c: c in (0, 3))
    title = sum(title_movie(n, elf, g) for g in gates)
    RM.banner(RM.part(len(chosen), len(cases), 'scripts (loader, fade, card check)') +
              f': {frames} frames of the original boot task 001AB7E0 (001AB9D0, 001ABC60, 001ABE10) '
              f'against em_startup, {checks} checks',
              f'{len(seeds)} task table resets 001AB650 against em_task_init ({table} bytes)',
              f'the boot reset 001AB430: {reset} bytes of its stores and the fork\'s boot RAM',
              RM.part(len(gates), 4, 'read-phase waits') + f': {title} ticks of the title task 001AC070 with '
              f'001AC3B0 and the main loop\'s movie step against em_startup\'s title flow')
    print('boot screens: PASS')


if __name__ == '__main__':
    main()
