/* message_data: the message service's data (tools/export_message_data.py): message/
 * message_data.emmd (record tables, stream rows, colours, line config, the global and AREA11
 * banks) and message/message_presenters.emmp (the mode-3/4 presenters' containers and configs). */
#include "../ab.h"
#include "../ab_audio.h"
#include "message.h"

#define AREA 11

static uint32_t w32(ab_ctx *c, ab_view d, size_t at) { return ab_u32(c, d, at); }

/* header, entries, records and string pool, as 001FE460/480/4B0/4D0 read them */
ab_view ab_message_bank_extent(ab_ctx *c, ab_view d, size_t base)
{
    uint32_t h = w32(c, d, base) + w32(c, d, base + 8);
    uint64_t size = (uint64_t)h + w32(c, d, base + h) + w32(c, d, base + h + 8);
    if (base + size > d.n)
        ab_fail(c, "bank runs past its source file");
    uint32_t nstr = w32(c, d, base + h + 4);
    for (uint32_t i = 0; i < nstr; i++) {
        size_t start = base + h + w32(c, d, base + h) + w32(c, d, base + h + 0x10 + 16 * (size_t)i);
        const uint8_t *z = start < d.n ? memchr(d.p + start, 0, d.n - start) : NULL;
        if (!z)
            ab_fail(c, "bank string %u has no end", i);
        if ((size_t)(z - d.p) >= base + size)
            ab_fail(c, "bank string %u runs past the bank", i);
    }
    uint32_t nlines = w32(c, d, base + 4);
    for (uint32_t i = 0; i < nlines; i++) {
        uint32_t records = w32(c, d, base + 0x10 + 16 * (size_t)i + 0xC) >> 4;
        if (records && (uint64_t)w32(c, d, base) + w32(c, d, base + 0x10 + 16 * (size_t)i) + 16ull * records > size)
            ab_fail(c, "bank line %u records run past the bank", i);
    }
    return ab_sub(c, d, base, (size_t)size);
}

static ab_view container_extent(ab_ctx *c, ab_view d)
{
    uint64_t size = (uint64_t)w32(c, d, 0) + w32(c, d, 8);
    if (size > d.n || 0x10 + 16ull * w32(c, d, 4) > w32(c, d, 0))
        ab_fail(c, "container runs past its source file");
    uint32_t n = w32(c, d, 4);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t offset = w32(c, d, 0x10 + 16 * (size_t)i), sixteenth = w32(c, d, 0x14 + 16 * (size_t)i);
        uint32_t entry_size = w32(c, d, 0x18 + 16 * (size_t)i), padded = w32(c, d, 0x1C + 16 * (size_t)i);
        if (sixteenth != offset >> 4 || entry_size > padded || (uint64_t)w32(c, d, 0) + offset + padded > size)
            ab_fail(c, "container entry %u is not a well-formed entry", i);
        ab_view head = ab_sub(c, d, 0, (size_t)w32(c, d, 0) + offset + entry_size);
        if (ab_message_bank_extent(c, head, (size_t)w32(c, d, 0) + offset).n > entry_size)
            ab_fail(c, "container entry %u runs past its size", i);
    }
    return ab_sub(c, d, 0, (size_t)size);
}

void ab_message_emmd(ab_ctx *c, int area, ab_view abank, int global_only, ab_buf *out, ab_emmd_info *info)
{
    enum { TABLES = 0x264DD0, TABLE_WORDS = 24, STREAM_NAMES = 0x275848, STREAM_LISTS = 0x264E40,
           STREAMS = 0x26EC60, COLORS = 0x26EC10, LINE_CFG = 0x264CD0, TEMPLATE = 0x264BF0,
           STYLE = 0x275C50, CURSOR = 0x264D10 };
    uint32_t pointers[TABLE_WORDS], starts[TABLE_WORDS + 2 + 0x17];
    int ns = 0;
    if (area + 1 >= TABLE_WORDS || area < 0)
        ab_fail(c, "D_00264DD0[%d] is outside the table", area + 1);
    for (int i = 0; i < TABLE_WORDS; i++) {
        pointers[i] = ab_elf_u32(c, TABLES + 4 * (uint32_t)i);
        if (pointers[i])
            starts[ns++] = pointers[i];
    }
    for (int i = 0; i < 2; i++)
        starts[ns++] = ab_elf_u32(c, STREAM_NAMES + 4 * (uint32_t)i);
    for (int i = 0; i < 0x17; i++)
        starts[ns++] = ab_elf_u32(c, STREAM_LISTS + 4 * (uint32_t)i);
    if (global_only && pointers[area + 1])
        ab_fail(c, "D_00264DD0[%#x] = %#x: an area table exists", area + 1, pointers[area + 1]);
    uint32_t counts[2] = {0, 0};
    const uint8_t *recs[2] = {NULL, NULL};
    for (int k = 0; k < (global_only ? 1 : 2); k++) {
        int index = k ? area + 1 : 0;
        uint32_t p = pointers[index];
        if (!p)
            ab_fail(c, "D_00264DD0[%d] is 0", index);
        uint32_t next = 0xFFFFFFFF;
        for (int i = 0; i < ns; i++)
            if (starts[i] > p && starts[i] < next)
                next = starts[i];
        counts[k] = (next - p) / 8;
        recs[k] = ab_elf_va(c, p, 8 * (size_t)counts[k]);
    }
    int nrows = -1;
    for (int i = 0; i < 512; i++)
        if ((int32_t)ab_elf_u32(c, STREAMS + 16 * (uint32_t)i) == -1) {
            nrows = i;
            break;
        }
    if (nrows < 0)
        ab_fail(c, "D_0026EC60 has no -1 row");
    if (ab_elf_u32(c, LINE_CFG + 0x14) != STYLE || ab_elf_u32(c, TEMPLATE + 0x14) != 0)
        ab_fail(c, "unexpected style pointers in D_00264CD0 / D_00264BF0");
    ab_view gbank = ab_message_bank_extent(c, ab_extract(c, "chunk03/f14_id16.bin"), 0);
    if (global_only)
        abank = (ab_view){NULL, 0};
    ab_buf_init(out, c);
    ab_put(out, "EMMD", 4);
    const uint32_t hdr[8] = { 1, (uint32_t)area, counts[0], counts[1], (uint32_t)nrows, CURSOR, (uint32_t)gbank.n,
                              (uint32_t)abank.n };
    for (int i = 0; i < 8; i++)
        ab_put_u32(out, hdr[i]);
    ab_put(out, ab_elf_va(c, COLORS, 64), 64);
    ab_put(out, ab_elf_va(c, LINE_CFG, 20), 20);
    ab_put(out, ab_elf_va(c, TEMPLATE, 20), 20);
    ab_put(out, recs[0], 8 * (size_t)counts[0]);
    if (counts[1])
        ab_put(out, recs[1], 8 * (size_t)counts[1]);
    ab_put(out, ab_elf_va(c, STREAMS, 16 * (size_t)nrows), 16 * (size_t)nrows);
    ab_put(out, gbank.p, gbank.n);
    if (abank.n)
        ab_put(out, abank.p, abank.n);
    if (info)
        *info = (ab_emmd_info){pointers[0], global_only ? 0 : pointers[area + 1], counts[0], counts[1],
                               (uint32_t)nrows, gbank.n, abank.n};
}

void step_message_data(ab_ctx *c)
{
    enum { CFG_CF0 = 0x264CF0, CFG_C90 = 0x264C90, STYLE_830 = 0x275830, STYLE_820 = 0x275820,
           COUNTERS = 0x264DB0 };
    ab_buf b;
    ab_message_emmd(c, AREA, ab_message_bank_extent(c, ab_extract(c, "chunk15/f12_id44.bin"), 0x3E800), 0, &b, NULL);
    ab_write_buf(c, "message/message_data.emmd", &b);

    if (ab_elf_u32(c, CFG_CF0 + 0x14) != STYLE_830 || ab_elf_u32(c, CFG_C90 + 0x14) != STYLE_820)
        ab_fail(c, "unexpected style pointers in D_00264CF0 / D_00264C90");
    ab_view help = container_extent(c, ab_extract(c, "chunk00/f02_id02.bin"));
    ab_view records = container_extent(c, ab_extract(c, "chunk00/f03_id03.bin"));
    ab_view cue = ab_message_bank_extent(c, ab_extract(c, "chunk03/f15_id17.bin"), 0);
    ab_buf p;
    ab_buf_init(&p, c);
    ab_put(&p, "EMMP", 4);
    ab_put_u32(&p, 1);
    ab_put_u32(&p, (uint32_t)help.n);
    ab_put_u32(&p, (uint32_t)records.n);
    ab_put_u32(&p, (uint32_t)cue.n);
    ab_put_u32(&p, CFG_C90);
    ab_put(&p, ab_elf_va(c, CFG_CF0, 20), 20);
    ab_put(&p, ab_elf_va(c, CFG_C90, 20), 20);
    ab_put(&p, ab_elf_va(c, STYLE_830, 8), 8);
    ab_put(&p, ab_elf_va(c, STYLE_820, 8), 8);
    ab_put(&p, ab_elf_va(c, COUNTERS, 24), 24);
    ab_put(&p, help.p, help.n);
    ab_put(&p, records.p, records.n);
    ab_put(&p, cue.p, cue.n);
    ab_write_buf(c, "message/message_presenters.emmp", &p);
}
