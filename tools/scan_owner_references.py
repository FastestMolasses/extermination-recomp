#!/usr/bin/env python3
"""R07: every static reference to an overlay owner or group address.

Searches the pinned boot ELF and all 19 overlay images (decomp extract/) for
a target address as (a) an aligned 32-bit word anywhere (data, tables,
scripts) and (b) a constant built in code by a LUI / immediate pair (ADDIU,
ORI, or a load / store / branch-free use of the low half) inside 14
instructions.  Prints locations only, never bytes.

usage: scan_owner_references.py AREA ADDR [ADDR...]   (ADDR hex, runtime)
"""
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DECOMP = ROOT.parent / 'extermination-decomp'
BOOT_LO, BOOT_OFF, BOOT_SIZE = 0x100000, 0x300, 0x175B00
OVERLAY_TEXT = 0x823540          # file offset 0x40 (runtime = link vram + 0x40)
AREAS = (0, 1, 2, 3, 4, 6, 7, 8, 11, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22)


def s16(v):
    return v - 0x10000 if v & 0x8000 else v


def images():
    elf = (DECOMP / 'config/SCUS_971.12').read_bytes()
    yield 'boot', elf[BOOT_OFF:BOOT_OFF + BOOT_SIZE], BOOT_LO
    for a in AREAS:
        ov = (DECOMP / f'extract/OVERLAY/AREA{a:02d}.BIN').read_bytes()
        yield f'AREA{a:02d}', ov[0x40:], OVERLAY_TEXT


def scan(name, data, base, targets):
    n = len(data) // 4
    words = struct.unpack_from(f'<{n}I', data, 0)
    out = []
    for i, w in enumerate(words):
        if w in targets:
            out.append((name, 'word', base + 4 * i, w))
    # LUI + low-half pairs
    for i, w in enumerate(words):
        if w >> 26 != 0xF:
            continue
        rt, hi = (w >> 16) & 31, w & 0xFFFF
        for j in range(i + 1, min(i + 14, n)):
            v = words[j]
            op = v >> 26
            if ((v >> 21) & 31) == rt and op in (9, 0xD, 0x20, 0x21, 0x23, 0x24, 0x25, 0x28, 0x29, 0x2B, 0x31, 0x39, 0xF):
                lo = v & 0xFFFF
                addr = ((hi << 16) + (lo if op == 0xD else s16(lo))) & 0xFFFFFFFF
                if addr in targets:
                    out.append((name, 'code', base + 4 * j, addr))
            if ((v >> 16) & 31) == rt and op in (0xF, 9, 0xD, 0x23, 0x20, 0x21, 0x24, 0x25) and j > i:
                break
    return out


def main():
    area, targets = int(sys.argv[1]), {int(x, 16) for x in sys.argv[2:]}
    for name, data, base in images():
        for hit in scan(name, data, base, targets):
            print(f'{hit[0]}: {hit[1]} {hit[2]:#x} = {hit[3]:#x}')


main()
