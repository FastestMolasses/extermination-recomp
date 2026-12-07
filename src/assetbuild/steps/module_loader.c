/* module_loader, module_loader_final (tools/export_module_loader.py) and level_module_pack_final
 * (tools/export_level_module_pack.py, the same exporter over every area the routes load): the EMML
 * v2 pack of the disc sectors the screen-module loader and the area streamer read, as 00200780
 * rounds each read to sectors (port docs/MODULE_LOADER.md), and its receipt modules.json.
 *
 * The inputs are the disc's ISO-9660 extents of DATA/INDEX.IDX and DATA/DATA.DAT, the pinned
 * ELF's D_00264E40 area file names (looked up in the disc's directory: D_0028A3C0), D_00275304[0]
 * and D_00264890[0..4], and the loader cursors at the first level's entry rebuilt from the disc
 * (ab_restab, the exporter's disc_seeds), which must equal AREA11_SEEDS. No capture is read. */
#include "../ab.h"
#include "../ab_audio.h"
#include "../ab_internal.h"
#include "../ab_restab.h"
#include <stdlib.h>
#include <string.h>

#define SECTOR 0x800u
#define AREA_FILES 0x17

static const uint32_t CURSORS[7] = {0x275C70, 0x275C74, 0x28A5A0, 0x28A738, 0x28A73C, 0x28A744, 0x28A748};
static const uint32_t AREA11_SEEDS[7] = {0x289BC0, 0x10E99C0, 0x1516F40, 0x10E99C0, 0x1335F40, 0x19A3F40, 0x19A3F40};
/* DEFAULT_MODULES: 3, PAGE_MODULES, SCREEN_MODULES, SUBAREA_MODULES, ATTACHMENT_MODULES, DEMO_MODULES */
static const uint32_t MODULES[] = {3,    0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x2C, 0x2D,
                                   0x2E, 0x2F, 0x30, 0x31, 0x27, 0x2A, 0x2B, 0x37, 0x1D, 0x32, 0x33, 0x34,
                                   0x35, 0x36};
/* export_module_loader.DEFAULT_AREAS (area, room) */
static const uint8_t DEFAULT_AREAS[][2] = {
    {0x0B, 0}, {0x01, 0}, {0x00, 0}, {0x00, 1}, {0x02, 1}, {0x02, 0}, {0x04, 0}, {0x16, 0}, {0x06, 0},
    {0x0D, 0}, {0x0F, 0}, {0x0F, 1}, {0x03, 0}, {0x13, 0}, {0x13, 1}, {0x08, 0}, {0x08, 2}, {0x08, 3},
    {0x07, 0}, {0x07, 2}, {0x07, 3}, {0x03, 1}, {0x03, 2}, {0x04, 1}, {0x0E, 0}, {0x10, 0}, {0x10, 1},
    {0x11, 0}, {0x12, 0}, {0x14, 0}, {0x15, 0}, {0x00, 2}, {0x06, 1}, {0x01, 1}, {0x02, 2}};
/* export_level_module_pack.AREAS */
static const uint8_t LEVEL_AREAS[][2] = {
    {0, 0},  {0, 1},  {1, 0},  {1, 1},  {2, 0},  {2, 1},  {2, 2},  {3, 0},  {4, 0},  {6, 0},  {6, 1},
    {11, 0}, {13, 0}, {15, 0}, {15, 1}, {19, 0}, {19, 1}, {22, 0}, {8, 0},  {8, 2},  {8, 3},  {7, 0},
    {7, 2},  {7, 3},  {14, 0}, {16, 0}, {16, 1}, {17, 0}, {18, 0}, {20, 0}, {21, 0}, {0, 2}};

typedef struct { uint32_t lsn, sectors; } span;
typedef struct { const char *what; uint32_t lsn, sectors; int area, room, module; } read_t;

typedef struct {
    ab_ctx *c;
    span *ranges;
    int nranges, cap;
    read_t *reads;
    int nreads, rcap;
} pack;

static const uint8_t *sectors(ab_ctx *c, uint32_t lsn, uint32_t n)
{
    const ab_disc *d = &c->disc;
    if ((uint64_t)lsn * SECTOR + (uint64_t)n * SECTOR > d->n)
        ab_fail(c, "short read at sector %#x", lsn);
    return d->p + (size_t)lsn * SECTOR;
}

static int32_t s32(uint64_t v) { return (int32_t)(uint32_t)v; }

/* read_span: the (lsn, sectors) 00200780 asks 00112440 for */
static span read_span(ab_ctx *c, const uint32_t desc[2], uint64_t offset, int32_t size)
{
    if (size < 0)
        ab_fail(c, "a negative read size (the whole-file form) is not exported");
    int32_t n = s32((uint64_t)(uint32_t)size + 0x7FF) >> 11;
    span s = {(uint32_t)(desc[0] + (uint32_t)(s32(offset) >> 11)), (uint32_t)n};
    return s;
}

static void add(pack *p, const char *what, span s, int area, int room, int module)
{
    ab_ctx *c = p->c;
    if (s.sectors) {
        int seen = 0;
        for (int i = 0; i < p->nranges && !seen; i++)
            seen = p->ranges[i].lsn == s.lsn && p->ranges[i].sectors == s.sectors;
        if (!seen) {
            if (p->nranges == p->cap) {
                p->cap = p->cap ? p->cap * 2 : 256;
                p->ranges = ab_realloc(c, p->ranges, sizeof *p->ranges * (size_t)p->cap);
            }
            p->ranges[p->nranges++] = s;
        }
    }
    if (p->nreads == p->rcap) {
        p->rcap = p->rcap ? p->rcap * 2 : 512;
        p->reads = ab_realloc(c, p->reads, sizeof *p->reads * (size_t)p->rcap);
    }
    p->reads[p->nreads++] = (read_t){what, s.lsn, s.sectors, area, room, module};
}

static uint32_t hdr_u32(ab_ctx *c, const uint8_t *h, size_t n, size_t at)
{
    if (at + 4 > n)
        ab_fail(c, "a descriptor field at +%#zx leaves its block", at);
    return ab_rd_u32(h + at);
}

/* module_reads: a whole 001FF080(0, module) load */
static void module_reads(pack *p, const uint32_t index[2], const uint32_t data[2], uint32_t module)
{
    ab_ctx *c = p->c;
    span hs = read_span(c, index, (uint64_t)module << 11, 0x800);
    add(p, "header", hs, -1, -1, (int)module);
    const uint8_t *h = sectors(c, hs.lsn, hs.sectors);
    uint32_t base = ab_rd_u32(h + 4), total = ab_rd_u32(h + 8), resident = ab_rd_u32(h + 0x14);
    uint32_t count = ab_rd_u16(h + 0xE);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t off = hdr_u32(c, h, 0x800, 0x20 + 8 * i), size = hdr_u32(c, h, 0x800, 0x24 + 8 * i);
        add(p, ab_fmt(c, "chunk%u", i), read_span(c, data, (uint64_t)base + off, s32(size)), -1, -1, (int)module);
    }
    add(p, "payload", read_span(c, data, (uint64_t)base + resident, s32((uint64_t)total - resident)), -1, -1,
        (int)module);
}

/* block_reads: 001FFCD0's open phase and resident read for one descriptor block */
static void block_reads(pack *p, const uint32_t data[2], const uint8_t *b, size_t bn, const char *tag, int area,
                        int room)
{
    ab_ctx *c = p->c;
    uint32_t base = hdr_u32(c, b, bn, 4), total = hdr_u32(c, b, bn, 8), resident = hdr_u32(c, b, bn, 0x14);
    uint32_t first = ab_rd_u16(b + 0xC), count = ab_rd_u16(b + 0xE);
    if (first)
        add(p, ab_fmt(c, "%sbank", tag),
            read_span(c, data, (uint64_t)base + hdr_u32(c, b, bn, 0x20), s32(hdr_u32(c, b, bn, 0x24))), area, room, -1);
    for (uint32_t i = first; i < first + count; i++) {
        uint32_t off = hdr_u32(c, b, bn, 0x20 + 8 * i), n = hdr_u32(c, b, bn, 0x24 + 8 * i);
        add(p, ab_fmt(c, "%sa%u", tag, i), read_span(c, data, (uint64_t)base + off, s32(n)), area, room, -1);
    }
    add(p, ab_fmt(c, "%sresident", tag), read_span(c, data, (uint64_t)base + resident, s32((uint64_t)total - resident)),
        area, room, -1);
}

/* area_reads: a whole 001FF080(1, 0) load of `area` with D_00810701 = room */
static void area_reads(pack *p, const uint32_t index[2], const uint32_t data[2], const uint32_t files[][2], int area,
                       int room)
{
    ab_ctx *c = p->c;
    span ov = {files[area][0], (uint32_t)(((uint64_t)files[area][1] + 0x7FF) >> 11)};
    add(p, "overlay", ov, area, room, -1);
    span hs = read_span(c, index, (uint64_t)(area + 4) << 11, 0x800);
    add(p, "header", hs, area, room, -1);
    const uint8_t *h = sectors(c, hs.lsn, hs.sectors);
    block_reads(p, data, h, 0x800, "", area, room);
    uint32_t nested = ab_rd_u32(h + 0x18);
    if (nested) {
        if (room < 0 || (uint32_t)room >= nested)
            ab_fail(c, "area %#x: room %d outside its %u nested blocks", area, room, nested);
        size_t at = 0x100 + (size_t)room * 0x70;
        if (at + 0x70 > 0x800)
            ab_fail(c, "area %#x: room %d's nested block leaves the header", area, room);
        block_reads(p, data, h + at, 0x70, ab_fmt(c, "room%d.", room), area, room);
    } else if (room)
        ab_fail(c, "area %#x has no nested block: room %d is not loadable", area, room);
}

static int cmp_span(const void *x, const void *y)
{
    const span *a = x, *b = y;
    if (a->lsn != b->lsn)
        return a->lsn < b->lsn ? -1 : 1;
    return a->sectors < b->sectors ? -1 : a->sectors > b->sectors;
}

static ab_json *hex(ab_ctx *c, uint32_t v) { return ab_j_str(c, ab_fmt(c, "0x%x", v)); }

static void dir_extent(ab_ctx *c, const char *path, uint32_t out[2])
{
    char id[256];
    if (!ab_disc_entry(c, path, &out[0], &out[1], id, sizeof id))
        ab_fail(c, "%s not found", path);
}

void step_module_loader(ab_ctx *c)
{
    int level = !strcmp(ab_step_name(c), "level_module_pack_final");
    const uint8_t(*areas)[2] = level ? LEVEL_AREAS : DEFAULT_AREAS;
    size_t nareas = level ? sizeof LEVEL_AREAS / sizeof *LEVEL_AREAS : sizeof DEFAULT_AREAS / sizeof *DEFAULT_AREAS;
    const char *out = level ? "levels/modules" : "module_loader/modules";
    uint32_t index[2], data[2];
    dir_extent(c, "DATA/INDEX.IDX", index);
    dir_extent(c, "DATA/DATA.DAT", data);
    /* boot_tables: the ELF's area file names, looked up in the disc's directory */
    uint32_t files[AREA_FILES][2];
    const char *names[AREA_FILES];
    for (int i = 0; i < AREA_FILES; i++) {
        uint32_t at = ab_elf_u32(c, 0x264E40u + 4 * (uint32_t)i);
        const char *s = (const char *)ab_elf_va(c, at, 1);
        size_t len = 0;
        while (ab_elf_va(c, at + (uint32_t)len, 1)[0])
            len++;
        names[i] = ab_fmt(c, "%.*s", (int)len, s);
        /* Disc.lookup: strip the leading '\\', each component up to its ';', joined by '/' */
        char path[256];
        size_t k = 0;
        const char *q = names[i];
        while (*q == '\\')
            q++;
        while (*q && k + 1 < sizeof path) {
            if (*q == ';') {
                while (*q && *q != '\\')
                    q++;
                continue;
            }
            path[k++] = *q == '\\' ? '/' : *q;
            q++;
        }
        path[k] = 0;
        dir_extent(c, path, files[i]);
    }
    uint32_t arena = ab_elf_u32(c, 0x275304), bases[5];
    for (int i = 0; i < 5; i++)
        bases[i] = ab_elf_u32(c, 0x264890u + 4 * (uint32_t)i);
    /* disc_seeds */
    ab_restab t;
    ab_restab_build(c, &t, 11, 0, -1);
    int m3 = -1;
    for (int k = 0; k < t.nloads && m3 < 0; k++)
        if (t.loads[k].sector == 3)
            m3 = k;
    if (m3 < 0)
        ab_fail(c, "the resource model has no module 3 load");
    uint32_t cursors[7] = {0x289BC0, t.loads[m3].base, t.words[0x44], t.c738, t.c73c, t.c744, t.c748};
    if (memcmp(cursors, AREA11_SEEDS, sizeof cursors))
        ab_fail(c, "the cursors rebuilt from the disc differ from AREA11_SEEDS");
    pack p = {c, NULL, 0, 0, NULL, 0, 0};
    size_t nmod = sizeof MODULES / sizeof *MODULES;
    for (size_t i = 0; i < nmod; i++)
        module_reads(&p, index, data, MODULES[i]);
    for (size_t i = 0; i < nareas; i++) {
        if (areas[i][0] >= AREA_FILES)
            ab_fail(c, "area %#x: outside D_0028A3C0", areas[i][0]);
        area_reads(&p, index, data, (const uint32_t(*)[2])files, areas[i][0], areas[i][1]);
    }
    qsort(p.ranges, (size_t)p.nranges, sizeof *p.ranges, cmp_span);
    /* the pack: header, range table, then each range's sectors straight from the image */
    ab_buf h;
    ab_buf_init(&h, c);
    ab_put(&h, "EMML", 4);
    ab_put_u32(&h, 2);
    ab_put_u32(&h, (uint32_t)p.nranges);
    ab_put_u32(&h, 0);
    ab_put_u32(&h, index[0]);
    ab_put_u32(&h, index[1]);
    ab_put_u32(&h, data[0]);
    ab_put_u32(&h, data[1]);
    for (int i = 0; i < 7; i++)
        ab_put_u32(&h, cursors[i]);
    ab_put_u32(&h, 0);
    ab_put_u32(&h, arena);
    ab_put_u32(&h, 0);
    for (int i = 0; i < 5; i++)
        ab_put_u32(&h, bases[i]);
    ab_put_u32(&h, 0);
    for (int i = 0; i < AREA_FILES; i++) {
        ab_put_u32(&h, files[i][0]);
        ab_put_u32(&h, files[i][1]);
    }
    ab_put_zero(&h, 0x120 - h.n);
    uint64_t offset = 0x120 + 0x10 * (uint64_t)p.nranges, total = offset;
    ab_view *parts = ab_alloc(c, sizeof(ab_view) * ((size_t)p.nranges + 1));
    for (int i = 0; i < p.nranges; i++) {
        ab_put_u32(&h, p.ranges[i].lsn);
        ab_put_u32(&h, p.ranges[i].sectors);
        ab_put_u32(&h, (uint32_t)total);
        ab_put_u32(&h, 0);
        parts[i + 1] = (ab_view){sectors(c, p.ranges[i].lsn, p.ranges[i].sectors), (size_t)p.ranges[i].sectors * SECTOR};
        total += parts[i + 1].n;
    }
    parts[0] = (ab_view){h.p, h.n};
    /* the SHA-256 of the whole pack, for the receipt */
    uint8_t *whole = malloc((size_t)total);
    if (!whole)
        ab_fail(c, "out of memory");
    size_t at = 0;
    for (int i = 0; i <= p.nranges; i++) {
        memcpy(whole + at, parts[i].p, parts[i].n);
        at += parts[i].n;
    }
    char *sha = ab_sha256_hex(c, whole, (size_t)total);
    free(whole);
    ab_writev(c, ab_fmt(c, "%s.emml", out), parts, p.nranges + 1);
    /* the receipt, as the exporter's json.dumps(report, indent=2) */
    ab_json *r = ab_j_obj(c);
    ab_json *mods = ab_j_arr(c), *ars = ab_j_arr(c);
    for (size_t i = 0; i < nmod; i++)
        ab_j_push(mods, hex(c, MODULES[i]));
    for (size_t i = 0; i < nareas; i++)
        ab_j_push(ars, ab_j_str(c, ab_fmt(c, "0x%x:%u", areas[i][0], areas[i][1])));
    ab_j_set(r, "modules", mods);
    ab_j_set(r, "areas", ars);
    ab_j_set(r, "ranges", ab_j_int(c, p.nranges));
    ab_j_set(r, "bytes", ab_j_int(c, (int64_t)total));
    ab_json *af = ab_j_obj(c);
    for (int i = 0; i < AREA_FILES; i++) {
        ab_json *v = ab_j_push(ab_j_push(ab_j_arr(c), hex(c, files[i][0])), hex(c, files[i][1]));
        ab_j_set(af, names[i], v);      /* a repeated name keeps its place, the last value (a dict) */
    }
    ab_j_set(r, "area_files", af);
    ab_j_set(r, "d275304", hex(c, arena));
    ab_json *bs = ab_j_arr(c);
    for (int i = 0; i < 5; i++)
        ab_j_push(bs, hex(c, bases[i]));
    ab_j_set(r, "d264890", bs);
    ab_j_set(r, "sha256", ab_j_str(c, sha));
    ab_json *reads = ab_j_arr(c);
    for (int i = 0; i < p.nreads; i++) {
        const read_t *x = &p.reads[i];
        ab_json *o = ab_j_obj(c);
        if (x->module >= 0)
            ab_j_set(o, "module", ab_j_int(c, x->module));
        else {
            ab_j_set(o, "area", ab_j_int(c, x->area));
            ab_j_set(o, "room", ab_j_int(c, x->room));
        }
        ab_j_set(o, "read", ab_j_str(c, x->what));
        ab_j_set(o, "lsn", ab_j_int(c, x->lsn));
        ab_j_set(o, "sectors", ab_j_int(c, x->sectors));
        ab_j_push(reads, o);
    }
    ab_j_set(r, "reads", reads);
    ab_json *desc = ab_j_obj(c);
    ab_j_set(desc, "d28A480", ab_j_push(ab_j_push(ab_j_arr(c), hex(c, index[0])), hex(c, index[1])));
    ab_j_set(desc, "d28A488", ab_j_push(ab_j_push(ab_j_arr(c), hex(c, data[0])), hex(c, data[1])));
    ab_j_set(r, "descriptors", desc);
    ab_json *cur = ab_j_obj(c);
    for (int i = 0; i < 7; i++)
        ab_j_set(cur, ab_fmt(c, "0x%06x", CURSORS[i]), hex(c, cursors[i]));
    ab_j_set(r, "cursors", cur);
    ab_j_set(r, "cursor_source", ab_j_str(c, "the disc (ResourceTable), equal to AREA11_SEEDS"));
    ab_j_set(r, "capture", ab_j_null(c));
    ab_j_set(r, "checks", ab_j_obj(c));
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, r, 2, 0);
    ab_put_u8(&j, '\n');
    ab_write_buf(c, ab_fmt(c, "%s.json", out), &j);
}
