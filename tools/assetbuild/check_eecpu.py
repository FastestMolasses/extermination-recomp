#!/usr/bin/env python3
"""check_eecpu.py - prove src/assetbuild/ee/ee_cpu.c against the Python EE it ports.

    python3 tools/assetbuild/check_eecpu.py [--cases N] [--seed S]

Generates N random programs over every instruction form the Python EE models (export_disc_state
DiscEE: the slide core, RvrEE's PEXTLW/PEXTUW/VCLIPW/CLIP and PCPYH): integer, 64-bit, multiply
and divide, loads and stores of every width (lq/sq, lwc1/swc1, lqc2/sqc2) into a data page,
forward branches of every kind with their delay slots (likely and not), COP1 on the measured
model, every VU0 macro form the model defines, MMI. Each program runs from random registers in
the Python EE and in the C interpreter (tools/assetbuild/eecpu_check_main.c); every register,
the float and vector state and the data page must match, and a fault must happen on both or
neither.
"""
from __future__ import annotations

import argparse
import random
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import ee_float_model as M  # noqa: E402

SCRATCH = ROOT / 'build' / 'native_checks'
BASES = (16, 17, 18, 19)              # data-page pointers, never written
DEST = [r for r in range(31) if r not in BASES]
STATE = struct.Struct('<' + 'Q' * 68 + 'I' * 32 + 'II' + 'I' * 128 + 'I' * 4 + 'II')
SPECIAL_FN = [0, 2, 3, 4, 6, 7, 10, 11, 15, 16, 18, 20, 22, 23, 24, 25, 26, 27, 32, 33, 34, 35, 36, 37,
              38, 39, 42, 43, 44, 45, 46, 47, 56, 58, 59, 60, 62, 63]
VU_OP = {'vadd': 40, 'vaddq': 32, 'vsub': 44, 'vmul': 42, 'vmulq': 28, 'vopmsub': 46}
VU_BC = {'vaddbc': 0, 'vsubbc': 4, 'vmaddbc': 8, 'vmulbc': 24}
VU_SPECIAL_BC = {'vmulabc': 0x18, 'vmaddabc': 0x08}


def r(rng, pool=range(32)):
    return rng.choice(list(pool))


def fval(rng):
    from check_eefloat import operand
    return operand(rng)


def special(sp, dest, ft, fs):
    return (18 << 26) | (1 << 25) | (dest << 21) | (ft << 16) | (fs << 11) | ((sp >> 2) << 6) | (60 | (sp & 3))


def plain(rng) -> int:
    k = rng.randrange(14)
    rs, rt = r(rng), r(rng)
    if k == 0:
        fn = rng.choice(SPECIAL_FN)
        return (rs << 21) | (rt << 16) | (r(rng, DEST) << 11) | (rng.randrange(32) << 6) | fn
    if k == 1:
        op = rng.choice([8, 9, 10, 11, 12, 13, 14, 15, 24, 25])
        return (op << 26) | (rs << 21) | (r(rng, DEST) << 16) | rng.getrandbits(16)
    if k in (2, 3):                                     # loads / stores
        op = rng.choice([32, 33, 35, 36, 37, 39, 55, 30, 40, 41, 43, 63, 31, 49, 57, 54, 62])
        size = {32: 1, 36: 1, 40: 1, 33: 2, 37: 2, 41: 2, 35: 4, 39: 4, 43: 4, 49: 4, 57: 4}.get(op, 8)
        off = rng.randrange(0, 0xF00, 16 if op in (30, 31, 54, 62) else size)
        target = r(rng, DEST) if op in (32, 33, 35, 36, 37, 39, 55, 30) else r(rng)
        return (op << 26) | (rng.choice(BASES) << 21) | (target << 16) | off
    if k == 4:                                          # COP1 moves
        sub = rng.choice([0, 4, 2, 6])
        return (17 << 26) | (sub << 21) | (r(rng, DEST) << 16) | (r(rng) << 11)
    if k in (5, 6):                                     # COP1 arithmetic
        if rng.random() < 0.1:
            return (17 << 26) | (20 << 21) | (r(rng) << 11) | (r(rng) << 6) | 32
        fn = rng.choice([0, 1, 2, 3, 24, 25, 26, 28, 29, 6, 7, 36, 48, 50, 52, 54])
        return (17 << 26) | (16 << 21) | (r(rng) << 16) | (r(rng) << 11) | (r(rng) << 6) | fn
    if k in (7, 8, 9):                                  # VU0 macro forms of the model
        fs, ft, fd = r(rng), r(rng), r(rng)
        if rng.random() < 0.15:
            sp = rng.choice([0x30, 0x31, 0x39, 0x38, 0x1F, 0x3B, 0x2F])
            w = special(sp, rng.randrange(16), ft, fs)
            if sp == 0x38:
                fsf, ftf = rng.choice(list(M.VU_DIV_FORMS))
                w = (w & ~(15 << 21)) | (ftf << 23) | (fsf << 21)
            return w
        op, dest, bc = rng.choice(list(M.VU_FORMS))
        if op in VU_OP:
            return (18 << 26) | (1 << 25) | (dest << 21) | (ft << 16) | (fs << 11) | (fd << 6) | VU_OP[op]
        if op in VU_BC:
            return (18 << 26) | (1 << 25) | (dest << 21) | (ft << 16) | (fs << 11) | (fd << 6) | (VU_BC[op] + bc)
        if op in VU_SPECIAL_BC:
            return special(VU_SPECIAL_BC[op] + bc, dest, ft, fs)
        return special(0x2E, dest, ft, fs)               # vopmula
    if k == 10:                                         # COP2 moves
        sub = rng.choice([1, 5, 2, 6])
        rd = 18 if sub in (2, 6) else r(rng)
        return (18 << 26) | (sub << 21) | (r(rng, DEST) << 16) | (rd << 11)
    fn, sub = rng.choice([(0x18, 0), (0x28, 0x18), (0x29, 0x12), (0x29, 0x13), (0x09, 0x12), (0x09, 0x13),
                          (0x09, 0x0E), (0x29, 0x0E), (0x08, 0x12), (0x28, 0x12), (0x29, 0x1B)])
    return (28 << 26) | (rs << 21) | (rt << 16) | (r(rng, DEST) << 11) | (sub << 6) | fn


def branch(rng, distance: int) -> int:
    k = rng.randrange(4)
    rs, rt = r(rng), r(rng)
    if k == 0:
        return (rng.choice([4, 5, 20, 21]) << 26) | (rs << 21) | (rt << 16) | distance
    if k == 1:
        return (rng.choice([6, 7, 22, 23]) << 26) | (rs << 21) | distance
    if k == 2:
        return (1 << 26) | (rs << 21) | (rng.randrange(4) << 16) | distance
    return (17 << 26) | (8 << 21) | (rng.randrange(4) << 16) | distance


def program(rng, n: int) -> list[int]:
    out = []
    while len(out) < n:
        if rng.random() < 0.12:
            out.append(branch(rng, rng.randint(1, 5)))
        out.append(plain(rng))
    return out + [0] * 6 + [(31 << 21) | 8, 0]           # padding, then the return through r31 and its delay slot


def state(rng) -> list:
    regs = [rng.getrandbits(64) if rng.random() < 0.5 else rng.choice([0, 1, 2, 0xFFFFFFFFFFFFFFFF,
            0x80000000, 0x7FFFFFFF, rng.getrandbits(8)]) for _ in range(32)]
    regs[0] = 0
    for i, b in enumerate(BASES):
        regs[b] = 0x200000 + 0 * i
    regs[31] = 0x0BADF00C
    rh = [rng.getrandbits(64) for _ in range(32)]
    rh[0] = 0
    f = [fval(rng) for _ in range(32)]
    vf = [[fval(rng) for _ in range(4)] for _ in range(32)]
    vf[0] = [0, 0, 0, 0x3F800000]
    return [regs, rh, rng.getrandbits(64), rng.getrandbits(64), 0, 0, f, fval(rng), rng.getrandbits(1),
            vf, [fval(rng) for _ in range(4)], fval(rng), rng.getrandbits(24)]


def pack(s) -> bytes:
    regs, rh, hi, lo, hi1, lo1, f, acc, cond, vf, vacc, q, clip = s
    return STATE.pack(*regs, *rh, hi, lo, hi1, lo1, *f, acc, cond, *[x for v in vf for x in v], *vacc, q, clip)


def run_python(ee, code, data, s):
    regs, rh, hi, lo, hi1, lo1, f, acc, cond, vf, vacc, q, clip = s
    ee.mem[0x100000:0x100000 + 4 * len(code)] = struct.pack(f'<{len(code)}I', *code)
    ee.mem[0x200000:0x201000] = data
    ee.r, ee.rh = list(regs), list(rh)
    ee.hi, ee.lo, ee.hi1, ee.lo1 = hi, lo, hi1, lo1
    ee.f, ee.acc, ee.cond = list(f), acc, bool(cond)
    ee.vf, ee.vacc, ee.q, ee.clip = [list(v) for v in vf], list(vacc), q, clip
    ee.spad[:] = bytes(len(ee.spad))
    ee.dmac, ee.kicks = {}, []
    fault = 0
    try:
        ee.run(0x100000)
    except Exception:
        fault = 1
    out = [ee.r, ee.rh, ee.hi, ee.lo, getattr(ee, 'hi1', 0), getattr(ee, 'lo1', 0), ee.f, ee.acc, int(ee.cond),
           ee.vf, ee.vacc, ee.q, ee.clip]
    return fault, pack(out), bytes(ee.mem[0x200000:0x201000])


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--cases', type=int, default=3000)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--length', type=int, default=60)
    a = ap.parse_args(argv)
    sys.path.insert(0, str(ROOT / 'tools' / 'assetbuild'))
    import export_disc_state as D
    SCRATCH.mkdir(parents=True, exist_ok=True)
    exe = SCRATCH / 'eecpu_check'
    if subprocess.run(['cc', '-O2', '-Wall', '-Wextra', '-I', str(ROOT / 'src/assetbuild'),
                       str(ROOT / 'tools/assetbuild/eecpu_check_main.c'), str(ROOT / 'src/assetbuild/ee/ee_cpu.c'),
                       str(ROOT / 'src/assetbuild/ee/ee_float.c'), '-lm', '-o', str(exe)]).returncode:
        return 1
    rng = random.Random(a.seed)
    ee = D.DiscEE(b'', bytearray(32 << 20))
    cases, inputs = [], bytearray()
    for _ in range(a.cases):
        code = program(rng, a.length)
        data = bytes(rng.getrandbits(8) for _ in range(4096))
        s = state(rng)
        cases.append(run_python(ee, code, data, s))
        inputs += struct.pack('<I', len(code)) + struct.pack(f'<{len(code)}I', *code) + data + pack(s)
    fin, fout = SCRATCH / 'eecpu_in.bin', SCRATCH / 'eecpu_out.bin'
    fin.write_bytes(inputs)
    if subprocess.run([str(exe), str(fin), str(fout)]).returncode:
        return 1
    blob = fout.read_bytes()
    rec = 4 + STATE.size + 4096
    bad = faults = 0
    for i, (fault, st, data) in enumerate(cases):
        got = blob[i * rec:(i + 1) * rec]
        cfault = struct.unpack_from('<I', got)[0]
        faults += fault
        if cfault != fault or (not fault and (got[4:4 + STATE.size] != st or got[4 + STATE.size:] != data)):
            if bad < 5:
                a_ = STATE.unpack(got[4:4 + STATE.size]) if not cfault else None
                b_ = STATE.unpack(st)
                where = [k for k in range(len(b_)) if a_ is None or a_[k] != b_[k]][:6]
                print(f'case {i}: fault C {cfault} Python {fault}; differing state fields {where}')
            bad += 1
    print(f'{len(cases)} random programs ({faults} fault in both models): {bad} differ')
    for p in (fin, fout, exe):
        p.unlink()
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
