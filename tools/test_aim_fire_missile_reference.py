#!/usr/bin/env python3
"""Original-instruction oracle for the missile launcher's projectile 0018B3E0
(src/game/em_aim_fire_missile.c, docs/FINISH_LINE.md C13).

The original runs from captured AREA11 RAM (route snapshots and the AIM end
snapshots) over a pool record the case fills (a free record of the captured
pool: its state, kind +0x0D, timer, vectors, track byte, trail, slot word and
draw method chosen per case), with D_00275B48 / D_00275B40 the record and its
+0x110 (the walk's 001CB590), the free slot count D_00275BCC, the detonation
byte D_00810CB6, the mute byte 0x70003B8D, the record a hit names
(*0x700031D4) and the grid node (*0x700031D0) chosen per case; the native
module runs over a second copy through its map / call / store host.
Compared: every store in order (address, size, bytes), every callee entry
(stack pointer, argument registers, float arguments), the whole RAM and
scratchpad at the end.

The model and slot leaves 001C6120, 001CA6E0 (-> 001CA5E0 / 001CA5F0),
001C6150, 001AF780 (the slot stack), anim_bone_array_setup (001CB5B0),
bone_init_default_1 (001C62C0), 001029C0 and the SDK leaves 00103230,
001028D0, 001031E0, 00102948 and build_trs_matrix (001C94B0) execute their
original instructions on both sides (over the captured library D_0028A56C:
the model 0x25). 001EFE00 (the trail node), 001FBD50 (the track), 0011A070,
0019A570 / 0019B6C0 (their results), 001B41F0, 001E8B90, 001EFFD0, the free
001AFC10 and the +0x4C draw are scripted and not claimed verified here.
Coverage: every reachable instruction word executes and every reachable
branch outcome is taken both ways; the words and outcomes no input reaches
are named (UNREACHABLE) and checked to be exactly the unexecuted ones.
The ELF supplies every instruction; none are embedded here.

Default run a few seconds; EM_TEST_FULL=1 runs every case.
"""
import ctypes as C
import os
import random
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import reference_mode as RM  # noqa: E402
import test_player_slide_reference as S  # noqa: E402
from test_player_fall_reference import FallEE  # noqa: E402
from test_camera_aim_reference import (MAP, CALL, STORE, Host, nested, first_diff,  # noqa: E402
                                       ROUTE, AIM)

OUT = ROOT / 'build/aim-fire/missile'
ENTRY, SIZE = 0x18B3E0, 0x5D4
METHOD = 0x1CAA00          # the +0x4C draw 001CA5F0 kind 0 stores (scripted here)
SIG = {0x1C6120: (2, 0), 0x1CA6E0: (2, 0), 0x1C6150: (1, 0), 0x1AF780: (0, 0), 0x1CB5B0: (1, 0),
       0x1C62C0: (1, 0), 0x103230: (2, 1), 0x1028D0: (3, 0), 0x1EFE00: (2, 0), 0x1FBD50: (3, 1),
       0x1029C0: (1, 0), 0x11A070: (1, 0), 0x19A570: (4, 0), 0x1031E0: (2, 0), 0x102948: (2, 0),
       0x1B41F0: (6, 0), 0x19B6C0: (2, 0), 0x1E8B90: (1, 1), 0x1C94B0: (4, 0), 0x1EFFD0: (4, 1),
       0x1AFC10: (1, 0), METHOD: (1, 0)}
REAL = {0x1C6120, 0x1CA6E0, 0x1C6150, 0x1AF780, 0x1CB5B0, 0x1C62C0, 0x103230, 0x1028D0, 0x1029C0,
        0x1031E0, 0x102948, 0x1C94B0}
# Words no input reaches: the dead instruction after each unconditional
# branch of the kind tests and of state 1's draw (0018B63C, 0018B674,
# 0018B908 duplicate the next block's first word, entered at the label
# after them), and the taken edge of the two +0x1F0 tests (a zero-extended
# byte compared with -1).
UNREACHABLE_WORDS = {0x18B63C, 0x18B674, 0x18B908}
UNREACHABLE_EDGES = {(0x18B6C0, True), (0x18B920, True)}
POOL, RECORD = 0x7A5640, 0x2F0
GRID = 0x01F00000          # a grid node the case writes (*0x700031D0)
SLOT = 0x01E00000          # a slot the case names in +0x110 (states 1..)
D_00275B40, D_00275B48, D_00275BCC, D_00810CB6 = 0x275B40, 0x275B48, 0x275BCC, 0x810CB6
ELF = LIB = None
IMAGES = {}


def build(source=None):
    OUT.mkdir(parents=True, exist_ok=True)
    source = source or os.environ.get('EM_AIM_FIRE_MISSILE_SOURCE',
                                      str(ROOT / 'src/game/em_aim_fire_missile.c'))
    lib = OUT / (Path(source).stem + ('.dylib' if sys.platform == 'darwin' else '.so'))
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-Wpedantic', '-ffp-contract=off',
                    '-shared', '-fPIC', '-Isrc', source, '-o', str(lib)], cwd=ROOT, check=True,
                   capture_output=True)
    dll = C.CDLL(str(lib))
    dll.em_aim_fire_missile_0018B3E0.argtypes = [C.POINTER(Host), C.c_uint32]
    return dll


class Oracle(FallEE):
    def __init__(self, ram, spad):
        super().__init__(ELF, ram, spad)
        self.events, self.active, self.in_hook, self.branches, self.words = [], False, False, set(), set()

    def save(self, a, v, size=4):
        super().save(a, v, size)
        if self.active and not self.in_hook and (a & 0xFFFFFFFF) < 0x7F000000:
            self.events.append(('store', a & 0xFFFFFFFF, size, self.read(a, size)))

    def load(self, address, size=4):
        if self.active and size == 4 and ENTRY <= address < ENTRY + SIZE:
            self.words.add(address)
        return super().load(address, size)

    def branch(self, w, pc):
        b = super().branch(w, pc)
        if b is not None and ENTRY <= pc < ENTRY + SIZE:
            self.branches.add((pc, b[0]))
        return b


def policy(e, fn, case):
    e.r[2] = 0
    e.f[0] = 0
    if fn in REAL:
        nested(e, fn)
    elif fn == 0x19A570:
        e.r[2] = case['hit']
    elif fn == 0x19B6C0:
        e.r[2] = case['probe']
    elif fn == 0x1EFE00:
        e.r[2] = case['trail']
    elif fn == 0x1FBD50:
        e.r[2] = case['track']


def free_records(ram, count):
    out = []
    for i in range(0x100):
        a = POOL + i * RECORD
        if ram[a] == 0:
            out.append(a)
            if len(out) == count:
                return out
    raise AssertionError('not enough free pool records in the image')


def prepare(case):
    ram, spad = IMAGES[case['image']]
    e = Oracle(ram, spad)
    node = case['node']
    e.save(node + 4, case['state'], 1)
    e.save(node + 0xD, case['kind'], 1)
    e.save(node + 0x20, case['trail'])
    e.save(node + 0x28, case['timer'] & 0xFFFF, 2)
    e.save(node + 0x34, case['blast'] & 0xFFFF, 2)
    e.save(node + 0x4C, METHOD)
    e.save(node + 0x110, case['slotword'])
    e.save(node + 0x1F0, case['track'] & 0xFF, 1)
    for base, key in ((0x60, 'scale'), (0x70, 'vel'), (0xA0, 'last'), (0xB0, 'pos'), (0xC0, 'rot')):
        for i, v in enumerate(case[key]):
            e.save(node + base + 4 * i, S.bits(v))
    e.save(D_00275B48, node)
    e.save(D_00275B40, node + 0x110)
    if case['slots'] is not None:
        e.save(D_00275BCC, case['slots'] & 0xFFFF, 2)
    e.save(D_00810CB6, case['detonate'], 1)
    e.save(0x70003B8D, case['mute'], 1)
    for i, v in enumerate(case['hitpoint']):
        e.save(0x700031B0 + 4 * i, S.bits(v))
    e.save(0x700031D0, GRID)
    e.save(GRID + 0x1A, case['surface'], 1)
    e.save(GRID + 0x1C, case['grid1C'])
    q = case['struck']
    e.save(0x700031D4, q)
    if q:
        e.save(q, case['skind'], 1)
        e.save(q + 2, case['cls'], 1)
    return e


def run_case(case):
    e = prepare(case)
    n = Oracle(e.mem, e.spad)
    n.stack[:] = e.stack
    node = case['node']

    def hook(fn):
        def inner(x):
            na, nf = SIG[fn]
            x.events.append(('call', fn, x.r[29] & 0xFFFFFFFF, tuple(v & 0xFFFFFFFF for v in x.r[4:4 + na]),
                             tuple(v & 0xFFFFFFFF for v in x.f[12:12 + nf])))
            x.in_hook = True
            was, x.active = x.active, False
            policy(x, fn, case)
            x.active = was
            x.in_hook = False
        return inner
    e.hooks = {fn: hook(fn) for fn in SIG}
    e.active = True
    e.call(ENTRY, [node])
    e.active = False
    native, errors, calls = [], [], [0]
    arrays = [(C.c_uint8 * len(buf)).from_buffer(buf) for buf in (n.mem, n.spad, n.stack)]

    def mapping(_, a, size, write):
        if a < 0x2000000:
            b, i = 0, a
        elif 0x70000000 <= a < 0x70004000:
            b, i = 1, a - 0x70000000
        elif 0x7F000000 <= a < 0x7F100000:
            b, i = 2, a - 0x7F000000
        else:
            return None
        return C.addressof(arrays[b]) + i if i + size <= len(arrays[b]) else None

    def observe(_, a, size):
        native.append(('store', a, size, n.read(a, size)))

    def worker(_, p):
        c = p.contents
        try:
            fn = c.function
            na, nf = SIG[fn]
            assert (c.na, c.nf) == (na, nf), (hex(fn), 'signature')
            native.append(('call', fn, c.sp, tuple(int(v) & 0xFFFFFFFF for v in c.a[:na]),
                           tuple(int(v) for v in c.f[:nf])))
            k = len(native)
            assert native == e.events[:k], (case['name'], 'events before callee', first_diff(native, e.events))
            calls[0] += 1
            if calls[0] == case.get('failat'):
                return -1
            n.r[29] = c.sp
            for i, v in enumerate(c.a[:na]):
                n.r[4 + i] = S.sx32(int(v) & 0xFFFFFFFF)
            for i, v in enumerate(c.f[:nf]):
                n.f[12 + i] = v
            policy(n, fn, case)
            c.v0 = n.r[2] & 0xFFFFFFFFFFFFFFFF
            c.f0 = n.f[0] & 0xFFFFFFFF
            return 0
        except Exception as ex:
            errors.append(ex)
            return -1
    callbacks = (MAP(mapping), CALL(worker), STORE(observe))
    h = Host(None, *callbacks, S.STACK_TOP, 0, 0, 0)
    status = LIB.em_aim_fire_missile_0018B3E0(C.byref(h), node)
    if errors:
        raise errors[0]
    if 'failat' in case:
        assert status == -1 and h.fault == 3 and h.fault_function == ENTRY, (case['name'], 'failure latch')
        assert native == e.events[:len(native)], (case['name'], 'failure prefix')
        return set(), set(), len(native), calls[0]
    assert status == 0 and h.fault == 0, (case['name'], status, h.fault, hex(h.fault_address))
    assert native == e.events, (case['name'], 'events', first_diff(native, e.events))
    assert n.mem == e.mem and n.spad == e.spad, (case['name'], 'whole memory')
    return e.branches, e.words, len(e.events), sum(x[0] == 'call' for x in e.events)


def images():
    out = []
    for folder in (ROUTE, AIM):
        if folder.exists():
            for beat in sorted(p for p in folder.iterdir() if p.is_dir()):
                if folder == ROUTE and not RM.in_scope_beat(beat.name):
                    continue
                if (beat / 'eeMemory.bin').exists() and (beat / 'scratchpad.bin').exists():
                    out.append(str(beat))
    return out


def vec(rng, lo, hi, w=1.0):
    return tuple(rng.uniform(lo, hi) for _ in range(3)) + (w,)


def cases(imgs):
    out = []
    rng = random.Random(0x18B3E0)
    for k in range(RM.pick(1500, 1500)):
        image = imgs[k % len(imgs)]
        node, trail, other = free_records(IMAGES[image][0], 3)
        state = rng.choice((0, 0, 0, 1, 1, 1, 1, 1, 1, 2, 2, 3, 4, 0xFF))
        case = {'image': image, 'node': node, 'trail': trail, 'name': f'random {k}', 'state': state,
                'kind': rng.choice((0, 1, 2, 3, 0xFF)),
                'timer': rng.choice((0, 1, 2, 0x59, 0xB3, 0x8000)),
                'blast': rng.choice((0x118, 0xB4, 0x17C, 0x8001)),
                # None keeps the captured count (enough slots); a low count is the early return
                # (D_00275BCC below the bone count) or 001AF780's refusal (fewer than 31 free).
                'slots': rng.choice((None, None, None, 0, -1, 1, 30)),
                'slotword': SLOT,
                'track': rng.choice((0, 0xFF, 0x7F, rng.getrandbits(32))),
                'scale': (1.0, 1.0, 1.0, 1.0) if rng.random() < 0.6 else vec(rng, 0.5, 2),
                'vel': vec(rng, -4, 4, rng.choice((0.0, 1.0))), 'pos': vec(rng, -400, 400),
                'last': vec(rng, -400, 400), 'rot': vec(rng, -3.2, 3.2, rng.choice((0.0, 1.0))),
                'hitpoint': vec(rng, -400, 400, rng.choice((0.0, 1.0))),
                'detonate': rng.choice((0, 0, 1, 2)), 'mute': rng.choice((0, 0, 0, 0, 1)),
                'hit': rng.choice((0, 0, 1, 2, 3)), 'probe': rng.choice((0, 1)),
                'surface': rng.choice((0x5B, 0x10, 0)), 'grid1C': rng.getrandbits(32),
                'struck': rng.choice((0, 0, other, other, other)), 'skind': rng.choice((0, 1, 1, 2)),
                'cls': rng.choice((2, 0x22, 0xE2, 1, 0x0A, 0x23))}
        out.append(case)
    return out


def main():
    global ELF, LIB
    start = time.monotonic()
    ELF = S.read_elf()
    LIB = build()
    ee = FallEE(ELF)
    targets = {(ee.load(pc) & 0x3FFFFFF) << 2 for pc in range(ENTRY, ENTRY + SIZE, 4) if ee.load(pc) >> 26 == 3}
    assert targets == set(SIG) - {METHOD}, (sorted(map(hex, targets ^ (set(SIG) - {METHOD}))))
    imgs = images()
    if not imgs:
        raise SystemExit('no captured AREA11 images under %s or %s' % (ROUTE, AIM))
    for path in imgs:
        p = Path(path)
        IMAGES[path] = ((p / 'eeMemory.bin').read_bytes(), (p / 'scratchpad.bin').read_bytes())
        assert IMAGES[path][0][ENTRY:ENTRY + SIZE] == bytes(ee.mem[ENTRY:ENTRY + SIZE]), (path, 'code')
    all_cases = cases(imgs)
    selected = RM.select(all_cases, 1500, 0x18B3E0,
                         axes=(lambda c: (c['state'], c['kind'] if c['state'] == 0 else c['hit'] != 0,
                                          c['mute'], c['detonate']),))
    RM.banner(RM.part(len(selected), len(all_cases), 'missile cases'))
    rows = RM.parallel_map(run_case, selected)
    branches = set().union(*(r[0] for r in rows))
    words = set().union(*(r[1] for r in rows))
    sites = set()
    for pc in range(ENTRY, ENTRY + SIZE, 4):
        word = ee.load(pc)
        op, rs, rt = word >> 26, word >> 21 & 31, word >> 16 & 31
        if op in (4, 20) and rs == 0 and rt == 0:
            continue
        if ee.branch(word, pc) is not None:
            sites.add(pc)
    gaps = {(pc, b) for pc in sites for b in (False, True) if (pc, b) not in branches}
    assert gaps == UNREACHABLE_EDGES, ('branch outcomes', sorted((hex(p), b) for p, b in gaps ^ UNREACHABLE_EDGES))
    missed = set(range(ENTRY, ENTRY + SIZE, 4)) - words
    assert missed == UNREACHABLE_WORDS, ('instruction words', sorted(map(hex, missed ^ UNREACHABLE_WORDS)))
    fault_cases = []
    for c, row in zip(selected, rows):
        if row[3] and len(fault_cases) < 80:
            fault_cases.extend(dict(c, failat=k) for k in range(1, row[3] + 1))
    fault_rows = RM.parallel_map(run_case, fault_cases)
    reachable = SIZE // 4 - len(UNREACHABLE_WORDS)
    print('missile 0018B3E0 vs original instructions: PASS %d cases, %d ordered stores / callee entries, '
          '%d callee entries, %d / %d reachable words, %d branch outcomes (%d unreachable named), '
          '%d callee failure cuts (%.1fs)' % (
              len(selected), sum(r[2] for r in rows), sum(r[3] for r in rows), len(words), reachable,
              2 * len(sites) - len(UNREACHABLE_EDGES), len(UNREACHABLE_EDGES), len(fault_rows),
              time.monotonic() - start))


if __name__ == '__main__':
    main()
