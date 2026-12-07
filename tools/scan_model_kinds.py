#!/usr/bin/env python3
"""Which model kinds the original code can give an owner (docs/FINISH_LINE.md section 8.1,
001CAF70).

001CA5F0(owner, kind) stores the kind's draw method at the owner's +0x4C (kinds 0..12; kind 6's
is 001CAF70); 001CA5E0(owner, model, kind) stores the model at +0x44 and tail-calls it, and
001CA6E0(owner, model) tail-calls 001CA5E0 with kind 0. This reads the user's boot ELF and the 19
overlays (the decomp's config/ and extract/OVERLAY/, read only) and reports, for every call of
001CA5E0 (kind in the third argument register) and 001CA5F0 (kind in the second), the kind it
passes: the call's own block is read backward from its delay slot to the last write of that
register (a constant, or "set before a branch" when the block starts first). It also looks for
every other way to the kind setters or to a kind-6 owner: a jump (tail call) to them, a word
holding their addresses or 001CAF70, and an address formed from an upper and lower half.

Native arm64 macOS (or any host with Python 3); starts no emulator; prints counts and addresses
only.
  python3 tools/scan_model_kinds.py
"""
import collections
import struct
import sys
from pathlib import Path

DECOMP = Path(__file__).resolve().parents[1].parent / 'extermination-decomp'
SETTERS = {0x1CA5E0: ('001CA5E0', 6), 0x1CA5F0: ('001CA5F0', 5)}
TARGETS = (0x1CA5E0, 0x1CA5F0, 0x1CA6E0, 0x1CAF70)
BRANCHES = {1, 2, 3, 4, 5, 6, 7, 0x14, 0x15, 0x16, 0x17}
NO_DEST = BRANCHES | {0x28, 0x29, 0x2B, 0x2F, 0x39, 0x3D, 0x3F, 0x1F}


def images():
    elf = DECOMP / 'config/SCUS_971.12'
    out = [('boot ELF', elf.read_bytes(), lambda off: off - 0x300 + 0x100000)]
    for p in sorted((DECOMP / 'extract/OVERLAY').glob('AREA??.BIN')):
        out.append((p.stem, p.read_bytes(), None))
    return out


def dest(w):
    """The general register an instruction writes, or None."""
    op = w >> 26
    if op == 0:
        fn = w & 63
        return None if fn in (8, 9, 0x0C, 0x0D, 0x18, 0x19, 0x1A, 0x1B) else (w >> 11) & 31
    if op in NO_DEST:
        return None
    return (w >> 16) & 31


def constant(w):
    """The value of an immediate load into a register, else None."""
    op, rs, imm = w >> 26, (w >> 21) & 31, w & 0xFFFF
    if op == 9 and rs == 0:
        return imm - 0x10000 if imm & 0x8000 else imm
    if op == 0x0D and rs == 0:
        return imm
    if op == 0 and (w & 63) in (0x21, 0x25, 0x2D) and ((w >> 21) & 31) == 0 and ((w >> 16) & 31) == 0:
        return 0
    return None


def main():
    if not (DECOMP / 'config/SCUS_971.12').exists():
        sys.exit(f'{DECOMP}: the decomp with the user\'s boot ELF and extracted overlays is needed')
    kinds = collections.Counter()
    unresolved, others = [], []
    for name, data, va in images():
        n = len(data) // 4
        w = struct.unpack('<%dI' % n, data[:n * 4])
        where = (lambda i: hex(va(i * 4))) if va else (lambda i: f'+{i * 4:#x}')
        for i, x in enumerate(w):
            op, target = x >> 26, (x & 0x3FFFFFF) << 2
            if op in (2, 3) and target in SETTERS:
                setter, reg = SETTERS[target]
                if op == 2:
                    others.append(f'{name} {where(i)}: a jump (tail call) to {setter}')
                    continue
                value = 'set before a branch'
                for k, y in enumerate([w[i + 1]] + [w[j] for j in range(i - 1, max(i - 64, -1), -1)]):
                    if k and ((y >> 26) in BRANCHES or ((y >> 26) == 0 and (y & 63) in (8, 9))):
                        break
                    if dest(y) == reg:
                        c = constant(y)
                        value = c if c is not None else 'a register'
                        break
                kinds[(setter, value)] += 1
                if not isinstance(value, int):
                    unresolved.append(f'{name} {where(i)}: {setter} kind {value}')
            if x in TARGETS:
                others.append(f'{name} {where(i)}: the word {x:#010x}')
            if op == 0x0F and (x & 0xFFFF) == 0x1D:
                reg = (x >> 16) & 31
                for j in range(i + 1, min(i + 16, n)):
                    y = w[j]
                    if (y >> 26) in (9, 0x0D) and ((y >> 21) & 31) == reg:
                        lo = y & 0xFFFF
                        full = 0x1D0000 + (lo - 0x10000 if (y >> 26) == 9 and lo & 0x8000 else lo)
                        line = f'{name} {where(j)}: the address {full:#08x} formed'
                        if full in TARGETS and line not in others:      # two upper halves may reach one lower
                            others.append(line)
    print('calls by kind:')
    for (setter, value), count in sorted(kinds.items(), key=lambda kv: (kv[0][0], str(kv[0][1]))):
        print(f'  {setter} kind {value}: {count}')
    print('kind 6 passed:', sum(c for (s, v), c in kinds.items() if v == 6))
    print('calls whose kind is not a constant in their block (read their callers):')
    for line in unresolved:
        print('  ' + line)
    print('other references to the setters or to 001CAF70:')
    for line in others:
        print('  ' + line)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
