/* area01_boot_scripts (tools/export_area01_boot_scripts.py, the disc-only path): the shared boot
 * script windows AREA01 needs, each an EMSC (the window's bytes from the pinned ELF), their
 * reachable record chains in manifest.json, and the read-only timeline tables in timeline.emsp /
 * timeline.json. Without recorded captures capture_mutated_words is empty, as the Python's. */
#include "../ab.h"
#include <string.h>

#define ELF_VADDR 0x100000u
#define ELF_OFFSET 0x300u
#define ELF_FILESZ 0x175B00u
#define OVERLAY_ARENA 0x823500u
#define OVERLAY_SIZE 0x9800u
#define OVERLAY_ID 2u
#define OUT "area01_boot_scripts"

/* (name, base, end, entry, chain entries) of WINDOWS */
static const struct {
    const char *name;
    uint32_t lo, hi, entry;
    uint32_t entries[10];
    int n;
} WINDOWS[] = {
    /* 0015A070's switch script D_00246A20 on through the medical station's scripts, up to the
       0015A2C0 tables at D_00248120 */
    {"panels", 0x246A20, 0x248120, 0x246C20,
     {0x246A20, 0x246C20, 0x246F20, 0x2470E0, 0x2471E0, 0x2476A0, 0x247E20, 0x247EE0, 0x247FA0, 0x247FE0}, 10},
    {"doors", 0x24D8F0, 0x24DF80, 0x24D900, {0x24D900, 0x24DA40, 0x24DE40, 0x24DEC0}, 4},
    /* the lift scripts of 001BC960 / 001BD560 */
    {"lift", 0x24E1A0, 0x24E960, 0x24E1A0, {0x24E1A0, 0x24E3A0, 0x24E560, 0x24E6E0, 0x24E7E0}, 5},
    {"pickup", 0x2482C0, 0x248540, 0x2482C0, {0x2482C0, 0x248480}, 2},
    {"take", 0x266620, 0x2668A0, 0x266620, {0x266620, 0x2667E0}, 2},
};

/* the scenes' event tracks, the SDK tangent coefficients and the crawl row selector (00188610's
   D_002754D8): (address, size) */
static const uint32_t TABLES[][2] = {{0x26AAE0, 0x20}, {0x26AB00, 0x18}, {0x26AC80, 0x20}, {0x26ACA0, 0x10},
                                     {0x26ACB0, 0x10}, {0x26C598, 13 * 4}, {0x2754D8, 4}};

/* export_area01_common.static_reader over the ELF load segment (the windows all lie there) */
static ab_view rd(ab_ctx *c, ab_view elf, uint32_t address, uint32_t size)
{
    if (address < ELF_VADDR || (uint64_t)address + size > ELF_VADDR + ELF_FILESZ)
        ab_fail(c, "address %#x outside the ELF and the AREA01 overlay", address);
    return ab_sub(c, elf, address - ELF_VADDR + ELF_OFFSET, size);
}

static ab_json *hexs(ab_ctx *c, uint32_t v) { return ab_j_str(c, ab_fmt(c, "0x%x", v)); }

/* export_area01_tables.walk_chain: the records from entry to its stop record */
static ab_json *walk_chain(ab_ctx *c, ab_view data, uint32_t base, uint32_t entry, int *records)
{
    ab_json *walked = ab_j_arr(c);
    uint32_t pc = entry;
    for (int i = 0; i < 256; i++) {
        if (pc < base || pc - base >= data.n || (pc - base) % 4)
            ab_fail(c, "script %#x: record %#x leaves the window", entry, pc);
        ab_j_push(walked, ab_j_int(c, pc));
        (*records)++;
        uint32_t flags = ab_u32(c, data, pc - base);
        if (flags & 0x80000000u)
            return walked;
        pc = flags & 0x40000000u ? ab_u32(c, data, pc - base + 4) : pc + 64;
    }
    ab_fail(c, "script %#x: no stop record", entry);
    return NULL;
}

void step_area01_boot_scripts(ab_ctx *c)
{
    ab_view elf = ab_elf(c);
    /* export_area01_common.read_overlay: the delivered AREA01 overlay must be the original */
    ab_view ov = ab_extract(c, "OVERLAY/AREA01.BIN");
    if (ov.n != OVERLAY_SIZE || memcmp(ov.p, "MWo3", 4) || ab_u32(c, ov, 4) != OVERLAY_ID ||
        ab_u32(c, ov, 8) != OVERLAY_ARENA)
        ab_fail(c, "OVERLAY/AREA01.BIN: not the original AREA01 overlay (MWo3 id 2 at 0x823500)");
    ab_json *report = ab_j_arr(c);
    for (size_t w = 0; w < sizeof WINDOWS / sizeof WINDOWS[0]; w++) {
        uint32_t lo = WINDOWS[w].lo, hi = WINDOWS[w].hi;
        ab_view data = rd(c, elf, lo, hi - lo);
        ab_json *chains = ab_j_obj(c);
        int records = 0;
        for (int e = 0; e < WINDOWS[w].n; e++)
            ab_j_set(chains, ab_fmt(c, "0x%x", WINDOWS[w].entries[e]),
                     walk_chain(c, data, lo, WINDOWS[w].entries[e], &records));
        ab_buf b;
        ab_buf_init(&b, c);
        ab_put(&b, "EMSC", 4);
        ab_put_u32(&b, 1);
        ab_put_u32(&b, lo);
        ab_put_u32(&b, WINDOWS[w].entry);
        ab_put_u32(&b, (uint32_t)data.n);
        ab_put(&b, data.p, data.n);
        ab_write_buf(c, ab_fmt(c, OUT "/%s.emsc", WINDOWS[w].name), &b);
        ab_json *r = ab_j_obj(c);
        ab_j_set(r, "name", ab_j_str(c, WINDOWS[w].name));
        ab_j_set(r, "base", hexs(c, lo));
        ab_j_set(r, "end", hexs(c, hi));
        ab_j_set(r, "entry", hexs(c, WINDOWS[w].entry));
        ab_j_set(r, "sha256", ab_j_str(c, ab_sha256_hex(c, data.p, data.n)));
        ab_j_set(r, "records", ab_j_int(c, records));
        ab_j_set(r, "chains", chains);
        ab_j_set(r, "capture_mutated_words", ab_j_obj(c));
        ab_j_push(report, r);
    }
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, report, 2, 0);
    ab_puts(&j, "\n");
    ab_write_buf(c, OUT "/manifest.json", &j);

    size_t nt = sizeof TABLES / sizeof TABLES[0];
    ab_buf t;
    ab_buf_init(&t, c);
    ab_put(&t, "EMSP", 4);
    ab_put_u32(&t, 1);
    ab_put_u32(&t, (uint32_t)nt);
    ab_put_u32(&t, 0);
    for (size_t i = 0; i < nt; i++) {
        ab_put_u32(&t, TABLES[i][0]);
        ab_put_u32(&t, TABLES[i][1]);
    }
    ab_json *windows = ab_j_arr(c);
    for (size_t i = 0; i < nt; i++) {
        ab_view d = rd(c, elf, TABLES[i][0], TABLES[i][1]);
        ab_put(&t, d.p, d.n);
        ab_json *w = ab_j_obj(c);
        ab_j_set(w, "address", hexs(c, TABLES[i][0]));
        ab_j_set(w, "size", ab_j_int(c, TABLES[i][1]));
        ab_j_set(w, "sha256", ab_j_str(c, ab_sha256_hex(c, d.p, d.n)));
        ab_j_push(windows, w);
    }
    ab_write_buf(c, OUT "/timeline.emsp", &t);
    ab_json *tj = ab_j_obj(c);
    ab_j_set(tj, "sha256", ab_j_str(c, ab_sha256_hex(c, t.p, t.n)));
    ab_j_set(tj, "windows", windows);
    ab_buf k;
    ab_buf_init(&k, c);
    ab_json_dump(&k, tj, 2, 0);
    ab_puts(&k, "\n");
    ab_write_buf(c, OUT "/timeline.json", &k);
}
