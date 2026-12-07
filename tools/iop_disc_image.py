#!/usr/bin/env python3
"""An IOP RAM image built from the user's disc: IRX modules loaded, relocated
and import-linked the way the IOP's module loader does it, with no capture.

The disc's IOP modules (/IRX/*.IRX) are relocatable ELF files of type 0xFF80
with one loadable segment (.text, .rodata, .data, .bss in that order) and
REL relocation tables of four MIPS types:

  R_MIPS_32 (2)    word += base
  R_MIPS_26 (4)    jump target field += base >> 2
  R_MIPS_HI16 (5)  high half of (AHL + base), AHL = hi << 16 + sext(paired lo),
                   rounded for the sign of the low half; paired with the next
                   R_MIPS_LO16 entry of the same table
  R_MIPS_LO16 (6)  low half += base

A module's import tables (magic 0x41E00000, then the link word, the version
word and the 8-byte library name) list two-word stubs ending in two zero
words: a return word (JR_RA) and a word whose low half is the slot number N
(high half 0x2400). Linking replaces the return word with a jump word to
entry (0x08000000 | entry >> 2), entry being slot N of the exporting
library's table (magic
0x41C00000, same header, then the relocated entry addresses ending in a zero
word). The loader also writes the import header's link word and sets a flag
in its version word; nothing executed here reads those, so they stay as on
the disc.

The bases are run-time numbers (the loader's allocations). CAPTURE_BASES are
the ones the reference save state shows; the SPU2 effect export proves its
records do not depend on them (docs/DISC_ONLY.md "disc-spu2"). Everything
else in the image is zero: BSS, the other modules, the kernel. A consumer
proves the code it runs reads nothing else (Footprint).

The relocation semantics are the MIPS System V ABI supplement's REL
relocations; the table layout is the IRX import/export format the public
PS2SDK declares (https://github.com/ps2dev/ps2sdk, irx.h). The capture checks
in tools/export_spu2_effects.py verify the result word for word against a
loaded original IOP RAM. No emulator or Sony code is used.
"""
from __future__ import annotations

import struct

IOP_RAM = 0x200000
IMPORT_MAGIC, EXPORT_MAGIC = 0x41E00000, 0x41C00000
JR_RA = 0x03E00008
# Module load addresses in the reference save state
# (s87/route/00_panel_no_battery): run-time allocations, numbers only.
CAPTURE_BASES = {'LIBSD': 0x51C30, 'SNDN2DRV': 0x56330}


def u32(b, o):
    return struct.unpack_from('<I', b, o)[0]


def sx16(v):
    v &= 0xFFFF
    return v - 0x10000 if v & 0x8000 else v


class Irx:
    """One relocatable IOP module from the disc, loaded at `base` in `ram`."""

    def __init__(self, raw, name):
        assert raw[:4] == b'\x7fELF' and struct.unpack_from('<H', raw, 16)[0] == 0xFF80, \
            f'{name}: not an IRX module'
        self.name = name
        table = u32(raw, 32)
        stride, count, names = struct.unpack_from('<3H', raw, 46)
        headers = [struct.unpack_from('<10I', raw, table + i * stride) for i in range(count)]
        strings = raw[headers[names][4]:headers[names][4] + headers[names][5]]
        self.sections = {strings[h[0]:].split(b'\0')[0].decode(): h for h in headers}
        loads = [struct.unpack_from('<8I', raw, u32(raw, 28) + 32 * i)
                 for i in range(struct.unpack_from('<H', raw, 44)[0])]
        loads = [p for p in loads if p[0] == 1]
        assert len(loads) == 1 and loads[0][2] == 0, f'{name}: expected one segment at 0'
        _, offset, _, _, filesz, memsz, _, _ = loads[0]
        self.segment = bytes(raw[offset:offset + filesz])
        self.memsz = memsz
        self.text_size = self.sections['.text'][5]
        self.relocations = []
        for h in headers:
            if h[1] != 9:     # SHT_REL
                continue
            target = headers[h[7]]
            assert target[3] == 0 or target[3] < memsz, f'{name}: relocation target outside the segment'
            rel = raw[h[4]:h[4] + h[5]]
            # Offsets are segment offsets: every section's sh_addr is its
            # segment offset, and .text starts at 0.
            self.relocations.append([(u32(rel, i), u32(rel, i + 4) & 0xFF)
                                     for i in range(0, len(rel), 8)])

    def relocated(self, base):
        seg = bytearray(self.segment) + bytes(self.memsz - len(self.segment))
        original = bytes(seg)
        for table in self.relocations:
            for k, (offset, kind) in enumerate(table):
                word = u32(seg, offset)
                if kind == 2:
                    word = (word + base) & 0xFFFFFFFF
                elif kind == 4:
                    word = (word & 0xFC000000) | ((((word & 0x3FFFFFF) << 2) + base) >> 2 & 0x3FFFFFF)
                elif kind == 5:
                    lo = next((o for o, t in table[k + 1:] if t == 6), None)
                    assert lo is not None, f'{self.name}: HI16 without a LO16'
                    value = ((u32(original, offset) & 0xFFFF) << 16) + sx16(u32(original, lo)) + base
                    word = (word & 0xFFFF0000) | ((value - sx16(value)) >> 16 & 0xFFFF)
                elif kind == 6:
                    word = (word & 0xFFFF0000) | ((word + base) & 0xFFFF)
                else:
                    raise ValueError(f'{self.name}: relocation type {kind}')
                struct.pack_into('<I', seg, offset, word)
        return seg

    def tables(self, magic):
        """(offset, library name, version word) of each import or export table."""
        text = self.segment[:self.text_size]
        return [(i, text[i + 12:i + 20].rstrip(b'\0').decode(), u32(text, i + 8))
                for i in range(0, self.text_size - 20, 4) if u32(text, i) == magic]

    def exports(self, base, seg):
        (offset, library, _), = self.tables(EXPORT_MAGIC)
        entries, i = [], offset + 20
        while u32(seg, i):
            entries.append(u32(seg, i))
            i += 4
        assert all(base <= e < base + self.text_size for e in entries), f'{library}: export outside .text'
        return library, entries

    def stubs(self):
        """{library: [(stub offset, slot)]} of every import table."""
        text, out = self.segment, {}
        for offset, library, _ in self.tables(IMPORT_MAGIC):
            i, pairs = offset + 20, []
            while u32(text, i) or u32(text, i + 4):
                assert u32(text, i) == JR_RA and u32(text, i + 4) >> 16 == 0x2400, \
                    f'{self.name}: malformed {library} stub'
                pairs.append((i, u32(text, i + 4) & 0xFFFF))
                i += 8
            out[library] = pairs
        return out


class Image:
    """IOP RAM with modules loaded at chosen bases."""

    def __init__(self):
        self.ram = bytearray(IOP_RAM)
        self.modules = {}       # name -> (Irx, base)
        self.unresolved = []    # (module, library, stub address)
        self.linked = []        # (module, library, stub address)

    def load(self, irx, base):
        assert base % 16 == 0 and base + irx.memsz <= IOP_RAM
        for other, at in self.modules.values():
            assert base + irx.memsz <= at or at + other.memsz <= base, 'modules overlap'
        self.ram[base:base + irx.memsz] = irx.relocated(base)
        self.modules[irx.name] = (irx, base)
        return base

    def link(self):
        """Link every import to a loaded exporting library; record the rest."""
        exports = {}
        for irx, base in self.modules.values():
            if irx.tables(EXPORT_MAGIC):
                library, entries = irx.exports(base, self.ram[base:base + irx.memsz])
                exports[library] = entries
        self.unresolved, self.linked = [], []
        for irx, base in self.modules.values():
            for library, pairs in irx.stubs().items():
                for offset, slot in pairs:
                    if library in exports:
                        entry = exports[library][slot]
                        struct.pack_into('<I', self.ram, base + offset, 0x08000000 | (entry >> 2 & 0x3FFFFFF))
                        self.linked.append((irx.name, library, base + offset))
                    else:
                        self.unresolved.append((irx.name, library, base + offset))
        return self


    def static_differences(self, capture):
        """Per module: words of .text and .rodata (import and export tables
        excepted: the loader writes their link words and stubs) where this
        image differs from a captured IOP RAM, and the relocated words checked."""
        out = {}
        for name, (irx, base) in self.modules.items():
            end = irx.sections['.rodata'][3] + irx.sections['.rodata'][5]
            tables = set()
            for offset, _, _ in irx.tables(IMPORT_MAGIC) + irx.tables(EXPORT_MAGIC):
                i = offset + 20
                while u32(irx.segment, i) or u32(irx.segment, i + 4):
                    i += 4
                tables.update(range(offset, i + 8, 4))
            differ = [o for o in range(0, end, 4) if o not in tables
                      and self.ram[base + o:base + o + 4] != capture[base + o:base + o + 4]]
            relocated = {o for table in irx.relocations for o, _ in table if o < end and o not in tables}
            out[name] = (differ, len(relocated))
        return out


def sound_image(libsd_raw, driver_raw, bases=None):
    """LIBSD and SNDN2DRV loaded, relocated and linked (the SPU2 effect path)."""
    bases = bases or CAPTURE_BASES
    image = Image()
    image.load(Irx(libsd_raw, 'LIBSD'), bases['LIBSD'])
    image.load(Irx(driver_raw, 'SNDN2DRV'), bases['SNDN2DRV'])
    return image.link()


class Footprint:
    """What one interpreter run takes from its RAM image: the instruction
    words it fetches and the bytes it reads before writing them itself
    (live-in data, the stack included). Two images that agree on these bytes
    give the same run, step for step (the interpreter is deterministic and
    MMIO is modelled separately). Call begin() before each independent run
    from a fresh copy of the image."""

    def __init__(self):
        self.fetched, self.live_in, self.written = set(), set(), set()

    def begin(self):
        self.written = set()

    def attach(self, cpu, is_mmio=lambda a: False):
        mask, load, save, read, write, fetch = cpu.mask, cpu.load, cpu.save, cpu.read, cpu.write, cpu.fetch

        def note(a, n):
            if is_mmio(a):
                return
            a &= mask
            self.live_in.update(x for x in range(a, a + n) if x not in self.written)

        def mark(a, n):
            if not is_mmio(a):
                a &= mask
                self.written.update(range(a, a + n))

        def t_load(a, n, track=True):
            note(a, n)
            return load(a, n, track)

        def t_save(a, v, n, track=True):
            mark(a, n)
            return save(a, v, n, track)

        def t_read(a, n):
            note(a, n)
            return read(a, n)

        def t_write(a, data, track=False):
            mark(a, len(data))
            return write(a, data, track)

        def t_fetch(pc):
            pc &= mask
            self.fetched.update(range(pc, pc + 4))
            return fetch(pc)

        cpu.load, cpu.save, cpu.read, cpu.write, cpu.fetch = t_load, t_save, t_read, t_write, t_fetch
        return cpu

    def bytes(self):
        return self.fetched | self.live_in

    def differences(self, a, b):
        """Footprint bytes where images a and b differ."""
        return sorted(x for x in self.bytes() if a[x] != b[x])

    def summary(self, image):
        """Footprint byte counts per loaded module (and outside them)."""
        out = {}
        spans = {name: (base, base + irx.memsz) for name, (irx, base) in image.modules.items()}
        for x in self.bytes():
            name = next((n for n, (lo, hi) in spans.items() if lo <= x < hi), 'other')
            kind = 'code' if x in self.fetched else 'data'
            out.setdefault(name, {'code': 0, 'data': 0})[kind] += 1
        return out
