#!/usr/bin/env python3
"""check_eefloat.py - prove src/assetbuild/ee/ee_float.c against tools/ee_float_model.py.

    python3 tools/assetbuild/check_eefloat.py [--random N]

Feeds the C model (through tools/assetbuild/eefloat_check_main.c) the operands of every recorded
original vector (decomp build/startup-reference/ee_float/vectors, when present) and N random
cases per operation and per VU0 form (random words, signed zeros, denormals, Inf, NaN, the
saturation value, near-equal and far-apart exponents), each with the Python model's result.
"""
from __future__ import annotations

import argparse
import random
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import ee_float_model as M  # noqa: E402

SCRATCH = ROOT / 'build' / 'native_checks'
SPECIAL = [0, 0x80000000, 1, 0x80000001, 0x7FFFFF, 0x807FFFFF, 0x800000, 0x80800000, 0x3F800000,
           0xBF800000, 0x7F7FFFFF, 0xFF7FFFFF, 0x7F800000, 0xFF800000, 0x7FC00000, 0xFFC00000,
           0x7F800001, 0xFF800001, 0x4B000000, 0xCF000000, 0x4F000000, 0x00000000]


def operand(rng: random.Random, near: int | None = None) -> int:
    k = rng.random()
    if k < 0.15:
        return rng.choice(SPECIAL)
    if near is not None and k < 0.55:      # an exponent within +-30 of the other operand's
        e = max(0, min(255, ((near >> 23) & 0xFF) + rng.randint(-30, 30)))
        return (rng.getrandbits(1) << 31) | (e << 23) | rng.getrandbits(23)
    if k < 0.75:                           # an ordinary magnitude
        e = rng.randint(90, 170)
        return (rng.getrandbits(1) << 31) | (e << 23) | rng.getrandbits(23)
    return rng.getrandbits(32)


def cases(n: int, seed: int = 1):
    rng = random.Random(seed)
    for kind, fn, arity in (('add', M.ee_add, 2), ('sub', M.ee_sub, 2), ('mul', M.ee_mul, 2),
                            ('div', M.ee_div, 2), ('madd', M.ee_madd, 3), ('msub', M.ee_msub, 3),
                            ('neg', M.ee_neg, 1), ('cvtws', M.ee_cvt_w_s, 1), ('cvtsw', M.ee_cvt_s_w, 1),
                            ('ceq', M.ee_c_eq, 2), ('clt', M.ee_c_lt, 2), ('cle', M.ee_c_le, 2),
                            ('vsqrt', M.vu_sqrt, 1)):
        for _ in range(n):
            a = operand(rng)
            ops = [a] + [operand(rng, a) for _ in range(arity - 1)]
            yield kind, ops + [0] * (5 - arity), fn(*ops)
    for fsf, ftf in M.VU_DIV_FORMS:
        for _ in range(n):
            a = operand(rng)
            b = operand(rng, a)
            yield 'vdiv', [a, b, fsf, ftf, 0], M.vu_div(a, b, fsf, ftf)
    names = ['vadd', 'vaddbc', 'vaddq', 'vsub', 'vsubbc', 'vmul', 'vmulbc', 'vmulq', 'vmulabc', 'vmaddbc',
             'vmaddabc', 'vopmula', 'vopmsub']
    for (op, dest, bc) in M.VU_FORMS:
        for _ in range(n // 4):
            s = operand(rng)
            t = operand(rng, s)
            acc = operand(rng, s)
            yield 'vu', [s, t, names.index(op) << 8 | dest, (bc if bc is not None else -1) & 0xFF, acc], \
                M.vu_lane(op, dest, bc, s, t, acc)


def recorded():
    try:
        recs = M.load_vectors()
    except SystemExit:
        return
    two = {'add.s': ('add', M.ee_add), 'sub.s': ('sub', M.ee_sub), 'mul.s': ('mul', M.ee_mul),
           'div.s': ('div', M.ee_div), 'c.eq.s': ('ceq', M.ee_c_eq), 'c.lt.s': ('clt', M.ee_c_lt),
           'c.le.s': ('cle', M.ee_c_le), 'adda.s': ('add', M.ee_add), 'suba.s': ('sub', M.ee_sub),
           'mula.s': ('mul', M.ee_mul)}
    one = {'cvt.w.s': ('cvtws', M.ee_cvt_w_s), 'cvt.s.w': ('cvtsw', M.ee_cvt_s_w), 'neg.s': ('neg', M.ee_neg)}
    for r in recs:
        op = r['op']
        if op in two:
            k, fn = two[op]
            yield k, [r['fs'], r['ft'], 0, 0, 0], fn(r['fs'], r['ft'])
        elif op in one:
            k, fn = one[op]
            yield k, [r['fs'], 0, 0, 0, 0], fn(r['fs'])
        elif op in ('madd.s', 'msub.s'):
            acc = M.ee_mula(r['acc'], 0x3F800000)
            fn = M.ee_madd if op == 'madd.s' else M.ee_msub
            yield op[:4], [acc, r['fs'], r['ft'], 0, 0], fn(acc, r['fs'], r['ft'])
        elif op == 'vsqrt':
            for v in r['vt']:
                yield 'vsqrt', [v, 0, 0, 0, 0], M.vu_sqrt(v)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--random', type=int, default=20000, help='random cases per operation')
    a = ap.parse_args(argv)
    SCRATCH.mkdir(parents=True, exist_ok=True)
    exe = SCRATCH / 'eefloat_check'
    if subprocess.run(['cc', '-O2', '-Wall', '-Wextra', '-I', str(ROOT / 'src/assetbuild'),
                       str(ROOT / 'tools/assetbuild/eefloat_check_main.c'),
                       str(ROOT / 'src/assetbuild/ee/ee_float.c'), '-o', str(exe)]).returncode:
        return 1
    data = SCRATCH / 'eefloat_cases.txt'
    n_rec = 0
    with data.open('w') as fh:
        for kind, ops, want in recorded():
            fh.write(f'{kind} ' + ' '.join(f'{x & 0xFFFFFFFF:x}' for x in ops) + f' {want:x}\n')
            n_rec += 1
        for kind, ops, want in cases(a.random):
            fh.write(f'{kind} ' + ' '.join(f'{x & 0xFFFFFFFF:x}' for x in ops) + f' {want:x}\n')
    r = subprocess.run([str(exe), str(data)], capture_output=True, text=True)
    print(f'{n_rec} recorded-vector cases + random cases:', r.stdout.strip())
    data.unlink()
    exe.unlink()
    return r.returncode


if __name__ == '__main__':
    sys.exit(main())
