/* The per-area table steps (tools/export_area*_tables.py; ab_tables.h):
 *   area01_tables                 export_area01_tables.py (the machinery the others reuse)
 *   area00_tables, area02_tables, area04_tables, area06_tables, area22_tables
 *                                 their own exporters over that machinery
 *   area13_tables, area19_tables  export_area13_tables.export_target (AREA13 and AREA19 sub 0)
 *   area03x_tables, area13x_tables, area15_tables, area19x_tables, area19s1_tables
 *                                 export_target with the pins their export_area*_common.install()
 *                                 sets; scratch trees only (ab_tables_tree)
 *
 * The disc path only: the Python compares every table with the recorded captures where they exist;
 * a player's machine has none, so the RAM checks are skipped and the reports list no captures, as
 * the disc-only Python writes them (EM_DISC_ONLY=1). The load image is the DiscCapture of the
 * target's profile (ab_level.h). The chains each overlay's committed C starts (the Python re-reads
 * the C's func_001BA1A0 arguments and stops when they differ) are pinned here as the Python pins
 * them: the decomp's sources are not on a player's machine. */
#include "../ab.h"
#include "../ab_area.h"
#include "../ab_audio.h"
#include "../ab_level.h"
#include "../ab_restab.h"
#include "../ab_tables.h"
#include "../ab_texsrc.h"
#include "message.h"
#include "spawn.h"
#include <stdlib.h>
#include <string.h>

#define ARENA 0x823500u
#define ELF_VADDR 0x100000u
#define ELF_FILESZ 0x175B00u
#define D_0024E140 0x24E140u
#define D_0024D7C0 0x24D7C0u
#define D_0024D820 0x24D820u
#define D_00264DD0 0x264DD0u
#define D_0028A594 0x28A594u
#define D_0028A59C 0x28A59Cu
#define PLACEMENT_SIZE 0x28u
#define DEFERRED_SIZE 0x2Cu
#define BLOCK_QWORDS 0x82u

/* ---- inputs --------------------------------------------------------------------------------- */

typedef struct { const char *file; uint32_t size, id; const char *sha; } tb_pin;

/* export_area01_common.read_overlay (+ each area's pinned SHA-256) */
static ab_view tb_overlay(ab_ctx *c, const tb_pin *pin)
{
    ab_view ov = ab_extract(c, pin->file);
    if (ov.n != pin->size || memcmp(ov.p, "MWo3", 4) || ab_rd_u32(ov.p + 4) != pin->id ||
        ab_rd_u32(ov.p + 8) != ARENA)
        ab_fail(c, "%s: not the original overlay (MWo3 id %u at 0x823500)", pin->file, pin->id);
    if (pin->sha && strcmp(ab_sha256_hex(c, ov.p, ov.n), pin->sha))
        ab_fail(c, "%s: not the pinned overlay", pin->file);
    return ov;
}

/* export_area01_common.static_reader: the ELF's load segment file part and the overlay */
static const uint8_t *rd(ab_ctx *c, ab_view ov, uint32_t a, uint32_t n)
{
    if (a >= ELF_VADDR && (uint64_t)a + n <= ELF_VADDR + ELF_FILESZ)
        return ab_elf_va(c, a, n);
    if (a >= ARENA && (uint64_t)a + n <= ARENA + ov.n)
        return ov.p + (a - ARENA);
    ab_fail(c, "address %#x outside the ELF and the area overlay", a);
}

static uint32_t rd32(ab_ctx *c, ab_view ov, uint32_t a) { return ab_rd_u32(rd(c, ov, a, 4)); }

/* export_area02_tables.overlay_data_window: the module's last data-size bytes at its load address */
static void data_window(ab_view ov, uint32_t *lo, uint32_t *hi)
{
    uint32_t load = ab_rd_u32(ov.p + 8), size = ab_rd_u32(ov.p + 0x10);
    *lo = load + (uint32_t)ov.n - size;
    *hi = load + (uint32_t)ov.n;
}

/* ---- output --------------------------------------------------------------------------------- */

typedef struct {
    ab_ctx *c;
    int keep;                   /* 0: write under the output folder; 1: collect (scratch tree) */
    ab_tfile *f;
    int n, cap;
} tsink;

static void emit(tsink *s, const char *rel, const void *p, size_t n)
{
    if (!s->keep) {
        ab_write(s->c, rel, p, n);
        return;
    }
    if (s->n == s->cap) {
        s->cap = s->cap ? 2 * s->cap : 32;
        s->f = ab_realloc(s->c, s->f, sizeof(ab_tfile) * (size_t)s->cap);
    }
    uint8_t *q = ab_alloc(s->c, n + 1);
    memcpy(q, p, n);
    s->f[s->n++] = (ab_tfile){ab_strdup(s->c, rel), (ab_view){q, n}};
}

static void emit_buf(tsink *s, const char *rel, const ab_buf *b) { emit(s, rel, b->p, b->n); }

static void emit_json(tsink *s, const char *rel, const ab_json *j)
{
    ab_buf b;
    ab_buf_init(&b, s->c);
    ab_json_dump(&b, j, 1, 0);
    ab_puts(&b, "\n");
    emit_buf(s, rel, &b);
}

/* export_area01_common.emsc */
static void emsc(ab_buf *b, ab_ctx *c, uint32_t base, const uint8_t *p, size_t n)
{
    ab_buf_init(b, c);
    ab_put(b, "EMSC", 4);
    ab_put_u32(b, 1);
    ab_put_u32(b, base);
    ab_put_u32(b, base);
    ab_put_u32(b, (uint32_t)n);
    ab_put(b, p, n);
}

static ab_json *hx(ab_ctx *c, uint32_t v) { return ab_j_str(c, ab_fmt(c, "0x%x", v)); }
static char *sha(ab_ctx *c, const void *p, size_t n) { return ab_sha256_hex(c, p, n); }
static const char *subkey(ab_ctx *c, int sub) { return ab_fmt(c, "%d", sub); }

/* ---- roster (export_area11_roster.walk_roster / encode_roster) --------------------------------- */

typedef struct {
    int ng;
    uint32_t gaddr[64], gcount[64];
    uint32_t paddr, np;
    ab_buf emro;
} troster;

static void roster_walk(ab_ctx *c, ab_view ov, int area, int sub, troster *r)
{
    memset(r, 0, sizeof *r);
    uint32_t registry = rd32(c, ov, D_0024D820 + 4 * (uint32_t)area);
    if (registry) {
        uint32_t q = rd32(c, ov, registry + 4 * (uint32_t)sub);
        if (!q)
            ab_fail(c, "D_0024D820 list pointer is 0 (the original would read address 0)");
        for (;;) {
            uint32_t item = rd32(c, ov, q);
            if (!item)
                ab_fail(c, "empty first item (the original would walk address 0)");
            uint32_t n = 0;
            while ((int16_t)ab_rd_u16(rd(c, ov, item + DEFERRED_SIZE * n, 2)) != -1) {
                rd(c, ov, item + DEFERRED_SIZE * n, DEFERRED_SIZE);
                if (++n > 0x10000)
                    ab_fail(c, "unterminated deferred group");
            }
            r->gaddr[r->ng] = item;
            r->gcount[r->ng++] = n;
            q += 4;
            if (!rd32(c, ov, q))
                break;
            if (r->ng >= 64)
                ab_fail(c, "too many deferred groups");
        }
    }
    uint32_t table = rd32(c, ov, D_0024D7C0 + 4 * (uint32_t)area);
    if (table) {
        r->paddr = rd32(c, ov, table + 4 * (uint32_t)sub);
        if (!r->paddr)
            ab_fail(c, "placement pointer is 0 (the original would read address 0)");
        while ((int16_t)ab_rd_u16(rd(c, ov, r->paddr + PLACEMENT_SIZE * r->np, 2)) != 0xFF) {
            rd(c, ov, r->paddr + PLACEMENT_SIZE * r->np, PLACEMENT_SIZE);
            if (++r->np > 0x10000)
                ab_fail(c, "unterminated placement table");
        }
    }
    ab_buf *b = &r->emro;
    ab_buf_init(b, c);
    ab_put(b, "EMRO", 4);
    ab_put_u32(b, 1);
    ab_put_u8(b, (unsigned)area);
    ab_put_u8(b, (unsigned)sub);
    ab_put_u16(b, (unsigned)r->ng);
    ab_put_u32(b, r->np);
    ab_put_u32(b, r->paddr);
    ab_put_u32(b, 0);
    for (int i = 0; i < r->ng; i++) {
        ab_put_u32(b, r->gaddr[i]);
        ab_put_u32(b, r->gcount[i]);
    }
    for (int i = 0; i < r->ng; i++)
        ab_put(b, rd(c, ov, r->gaddr[i], DEFERRED_SIZE * r->gcount[i]), DEFERRED_SIZE * r->gcount[i]);
    ab_put(b, rd(c, ov, r->paddr, PLACEMENT_SIZE * r->np), PLACEMENT_SIZE * r->np);
}

static const uint8_t *placement(ab_ctx *c, ab_view ov, const troster *r, uint32_t i)
{
    return rd(c, ov, r->paddr + PLACEMENT_SIZE * i, PLACEMENT_SIZE);
}

static void roster_pins(ab_ctx *c, const troster *r, const char *what, uint32_t paddr, const uint32_t (*groups)[2],
                        int ng)
{
    if (r->paddr != paddr)
        ab_fail(c, "%s: placement table %#x, not %#x", what, r->paddr, paddr);
    if (groups) {
        int ok = r->ng == ng;
        for (int i = 0; ok && i < ng; i++)
            ok = r->gaddr[i] == groups[i][0] && r->gcount[i] == groups[i][1];
        if (!ok)
            ab_fail(c, "%s: the deferred groups are not the pinned ones", what);
    }
}

/* the roster report (with_sub < 0: no "sub" key) */
static ab_json *roster_json(ab_ctx *c, const troster *r, int with_sub)
{
    ab_json *j = ab_j_obj(c);
    if (with_sub >= 0)
        ab_j_set(j, "sub", ab_j_int(c, with_sub));
    ab_j_set(j, "placement_table", hx(c, r->paddr));
    ab_j_set(j, "placements", ab_j_int(c, r->np));
    ab_json *g = ab_j_arr(c);
    for (int i = 0; i < r->ng; i++) {
        ab_json *e = ab_j_obj(c);
        ab_j_set(e, "address", hx(c, r->gaddr[i]));
        ab_j_set(e, "records", ab_j_int(c, r->gcount[i]));
        ab_j_push(g, e);
    }
    ab_j_set(j, "groups", g);
    ab_j_set(j, "captures", ab_j_arr(c));
    ab_j_set(j, "ambiguous_sources", ab_j_arr(c));
    ab_j_set(j, "sha256", ab_j_str(c, sha(c, r->emro.p, r->emro.n)));
    return j;
}

/* ---- spawn table (export_spawn_table.build_spawn_table + the area's rows) --------------------- */

static void spawn_blob(ab_ctx *c, ab_buf *b)
{
    spawn_t s;
    spawn_walk(c, &s);
    ab_buf_init(b, c);
    ab_put(b, "EMSP", 4);
    ab_put_u32(b, 1);
    ab_put_u32(b, (uint32_t)s.nmerged);
    ab_put_u32(b, 0);
    for (int i = 0; i < s.nmerged; i++) {
        ab_put_u32(b, s.merged[i].addr);
        ab_put_u32(b, s.merged[i].size);
    }
    for (int i = 0; i < s.nmerged; i++)
        ab_put(b, ab_elf_va(c, s.merged[i].addr, s.merged[i].size), s.merged[i].size);
}

/* the export's windows must carry the rows [entries, entries + n) */
static void spawn_carries(ab_ctx *c, const ab_buf *data, const uint8_t *blob, uint32_t entries, uint32_t n,
                          const char *what)
{
    uint32_t nw = ab_rd_u32(data->p + 8);
    size_t body = 16 + 8 * (size_t)nw;
    int found = 0;
    for (uint32_t k = 0; k < nw; k++) {
        uint32_t address = ab_rd_u32(data->p + 16 + 8 * k), size = ab_rd_u32(data->p + 20 + 8 * k);
        if (address <= entries && (uint64_t)entries + n <= (uint64_t)address + size) {
            size_t at = body + entries - address;
            found = at + n <= data->n && !memcmp(data->p + at, blob, n);
        }
        body += size;
    }
    if (!found)
        ab_fail(c, "spawn_table.emsp does not carry the %s records", what);
}

static int equals_assets_spawn(ab_ctx *c, const ab_buf *data)
{
    if (!ab_out_exists(c, "spawn/spawn_table.emsp"))
        return 0;
    ab_view v = ab_read_out(c, "spawn/spawn_table.emsp");
    return v.n == data->n && !memcmp(v.p, data->p, v.n);
}

/* export_area13_tables.spawn_rows: the records run to the next address any table, room array or
   record list starts at (or D_0024D650), 0x30 bytes each */
static uint32_t spawn_rows(ab_ctx *c, ab_view ov, int area, int sub, uint32_t *table, uint32_t *entries)
{
    *table = rd32(c, ov, D_0024D650 + 4 * (uint32_t)area);
    *entries = rd32(c, ov, *table + 4 * (uint32_t)sub);
    uint32_t end = 0xFFFFFFFFu;
    if (D_0024D650 > *entries)
        end = D_0024D650;
    for (uint32_t a = 0; a < AREAS; a++) {
        uint32_t tb = rd32(c, ov, D_0024D650 + 4 * a);
        if (!tb)
            continue;
        if (tb > *entries && tb < end)
            end = tb;
        for (uint32_t k = 0; k < 4; k++) {
            uint32_t w = rd32(c, ov, tb + 4 * k);
            if (!w)
                break;
            if (w > *entries && w < end)
                end = w;
        }
    }
    if (end == 0xFFFFFFFFu)
        ab_fail(c, "no address above the spawn rows %#x", *entries);
    return (end - *entries) / 0x30;
}

static ab_json *record_words(ab_ctx *c, const uint8_t *blob, uint32_t n)
{
    ab_json *a = ab_j_arr(c);
    for (uint32_t k = 0; k < n; k++)
        ab_j_push(a, hx(c, ab_rd_u32(blob + 0x30 * k + 0x1C)));
    return a;
}

/* ---- doors (export_area01_tables.export_doors) ------------------------------------------------ */

typedef struct {
    uint32_t row, rowlen, nwin;
    const uint8_t *data;        /* the row's bytes */
    uint32_t waddr[4], wlen[4];
    const uint8_t *wdata[4];
    ab_json *used01;            /* AREA01's `used` list */
} tdoors;

static int in_list(uint32_t v, const uint32_t *list, int n)
{
    for (int i = 0; i < n; i++)
        if (list[i] == v)
            return 1;
    return 0;
}

static const uint32_t DOORS01[] = {0x1BC350, 0x1BB860, 0x823580};

static void doors_core(ab_ctx *c, ab_view ov, int area, const troster *r, tdoors *d)
{
    memset(d, 0, sizeof *d);
    uint32_t rows[0x17];
    for (uint32_t k = 0; k < 0x17; k++)
        rows[k] = rd32(c, ov, D_0024E140 + 4 * k);
    uint32_t row = rows[area], end = 0xFFFFFFFFu;
    for (int k = 0; k < 0x17; k++)
        if (rows[k] > row && rows[k] < end)
            end = rows[k];
    if (D_0024E140 > row && D_0024E140 < end)
        end = D_0024E140;
    if (end == 0xFFFFFFFFu) {
        int best = -1;
        for (uint32_t i = 0; i < r->np; i++) {
            const uint8_t *rec = placement(c, ov, r, i);
            if (in_list(ab_rd_u32(rec + 0x24), DOORS01, 3) && (rec[3] & 0x7F) > best)
                best = rec[3] & 0x7F;
        }
        if (best < 0)
            ab_fail(c, "door row %#x: no address above it and no door placement", row);
        end = row + 4 * (uint32_t)(best + 1);
    }
    d->row = row;
    d->rowlen = end - row;
    d->data = rd(c, ov, row, d->rowlen);
    d->used01 = ab_j_arr(c);
    for (uint32_t i = 0; i < r->np; i++) {
        const uint8_t *rec = placement(c, ov, r, i);
        if (!in_list(ab_rd_u32(rec + 0x24), DOORS01, 3))
            continue;
        uint32_t door = rec[3] & 0x7F;
        if (4 * door + 4 > d->rowlen)
            ab_fail(c, "placement[%u] door id %u outside the exported row", i, door);
        ab_json *e = ab_j_obj(c), *rcd = ab_j_arr(c);
        for (int k = 0; k < 4; k++)
            ab_j_push(rcd, ab_j_int(c, d->data[4 * door + (uint32_t)k]));
        ab_j_set(e, "placement", ab_j_int(c, i));
        ab_j_set(e, "door_id", ab_j_int(c, door));
        ab_j_set(e, "area_change", ab_j_bool(c, rec[3] & 0x80));
        ab_j_set(e, "record", rcd);
        ab_j_push(d->used01, e);
    }
    d->nwin = 2;
    d->waddr[0] = row;
    d->wlen[0] = d->rowlen;
    d->wdata[0] = d->data;
    d->waddr[1] = D_0024E140;
    d->wlen[1] = 4 * 0x17;
    d->wdata[1] = rd(c, ov, D_0024E140, 4 * 0x17);
}

static void doors_add_window(tdoors *d, uint32_t a, uint32_t n, const uint8_t *p)
{
    d->waddr[d->nwin] = a;
    d->wlen[d->nwin] = n;
    d->wdata[d->nwin++] = p;
}

/* the EMSP of the windows, sorted by address */
static void doors_blob(ab_ctx *c, tdoors *d, ab_buf *b)
{
    for (uint32_t i = 0; i < d->nwin; i++)
        for (uint32_t j = i + 1; j < d->nwin; j++)
            if (d->waddr[j] < d->waddr[i]) {
                uint32_t a = d->waddr[i], n = d->wlen[i];
                const uint8_t *p = d->wdata[i];
                d->waddr[i] = d->waddr[j], d->wlen[i] = d->wlen[j], d->wdata[i] = d->wdata[j];
                d->waddr[j] = a, d->wlen[j] = n, d->wdata[j] = p;
            }
    ab_buf_init(b, c);
    ab_put(b, "EMSP", 4);
    ab_put_u32(b, 1);
    ab_put_u32(b, d->nwin);
    ab_put_u32(b, 0);
    for (uint32_t i = 0; i < d->nwin; i++) {
        ab_put_u32(b, d->waddr[i]);
        ab_put_u32(b, d->wlen[i]);
    }
    for (uint32_t i = 0; i < d->nwin; i++)
        ab_put(b, d->wdata[i], d->wlen[i]);
}

/* the doors whose behaviour is in `beh`, with their behaviour and record */
static ab_json *doors_used(ab_ctx *c, ab_view ov, const troster *r, const tdoors *d, const uint32_t *beh, int nbeh)
{
    ab_json *a = ab_j_arr(c);
    for (uint32_t i = 0; i < r->np; i++) {
        const uint8_t *rec = placement(c, ov, r, i);
        uint32_t b = ab_rd_u32(rec + 0x24);
        if (!in_list(b, beh, nbeh))
            continue;
        uint32_t door = rec[3] & 0x7F;
        if (4 * door + 4 > d->rowlen)
            ab_fail(c, "placement[%u]: door id %u outside the row", i, door);
        ab_json *e = ab_j_obj(c), *rcd = ab_j_arr(c);
        for (int k = 0; k < 4; k++)
            ab_j_push(rcd, ab_j_int(c, d->data[4 * door + (uint32_t)k]));
        ab_j_set(e, "placement", ab_j_int(c, i));
        ab_j_set(e, "behaviour", hx(c, b));
        ab_j_set(e, "door_id", ab_j_int(c, door));
        ab_j_set(e, "area_change", ab_j_bool(c, rec[3] & 0x80));
        ab_j_set(e, "record", rcd);
        ab_j_push(a, e);
    }
    return a;
}

/* row, bytes, records, used, windows, sha256 */
static ab_json *doors_json(ab_ctx *c, const tdoors *d, ab_json *used)
{
    ab_json *j = ab_j_obj(c), *w = ab_j_arr(c);
    ab_j_set(j, "row", hx(c, d->row));
    ab_j_set(j, "bytes", ab_j_int(c, d->rowlen));
    ab_j_set(j, "records", ab_j_int(c, d->rowlen / 4));
    ab_j_set(j, "used", used);
    for (uint32_t i = 0; i < d->nwin; i++)
        ab_j_push(w, ab_j_push(ab_j_push(ab_j_arr(c), hx(c, d->waddr[i])), ab_j_int(c, d->wlen[i])));
    ab_j_set(j, "windows", w);
    ab_j_set(j, "sha256", ab_j_str(c, sha(c, d->data, d->rowlen)));
    return j;
}

/* ---- script chains (export_area01_tables.walk_chain) ------------------------------------------ */

typedef struct { uint32_t *a; int n, cap; } tset;

static void set_add(ab_ctx *c, tset *s, uint32_t v)
{
    for (int i = 0; i < s->n; i++)
        if (s->a[i] == v)
            return;
    if (s->n == s->cap) {
        s->cap = s->cap ? 2 * s->cap : 256;
        s->a = ab_realloc(c, s->a, sizeof(uint32_t) * (size_t)s->cap);
    }
    s->a[s->n++] = v;
}

/* the records a chain walks (0x40 bytes each); added to `seen` when given */
static int walk_chain(ab_ctx *c, const uint8_t *data, uint32_t base, uint32_t len, uint32_t entry, tset *seen)
{
    uint32_t pc = entry;
    for (int n = 0; n < 256; n++) {
        if (pc < base || pc >= base + len || (pc - base) % 4)
            ab_fail(c, "script %#x: record %#x leaves the window", entry, pc);
        if (seen)
            set_add(c, seen, pc);
        uint32_t flags = ab_rd_u32(data + (pc - base));
        if (flags & 0x80000000u)
            return n + 1;
        if (flags & 0x40000000u) {
            if (pc - base + 8 > len)
                ab_fail(c, "script %#x: record %#x leaves the window", entry, pc);
            pc = ab_rd_u32(data + (pc - base) + 4);
        } else {
            pc += 64;
        }
    }
    ab_fail(c, "script %#x: no stop record", entry);
}

/* the chains' records over the module's data window; *hi = the end of the last record reached */
static int chain_records(ab_ctx *c, ab_view ov, const uint32_t *entries, int n, uint32_t *lo, uint32_t *hi)
{
    uint32_t olo, ohi;
    data_window(ov, &olo, &ohi);
    tset s = {0};
    for (int i = 0; i < n; i++)
        walk_chain(c, ov.p + (olo - ARENA), olo, ohi - olo, entries[i], &s);
    uint32_t mn = 0xFFFFFFFFu, mx = 0;
    for (int i = 0; i < n; i++)
        if (entries[i] < mn)
            mn = entries[i];
    for (int i = 0; i < s.n; i++)
        if (s.a[i] > mx)
            mx = s.a[i];
    *lo = mn;
    *hi = mx + 0x40;
    return s.n;
}

/* window, chains, records[, distinct_records], run_time_words, sha256; writes the EMSC */
static ab_json *scripts_export(ab_ctx *c, ab_view ov, uint32_t lo, uint32_t hi, const uint32_t *entries, int n,
                               int distinct, tsink *s, const char *rel)
{
    if (lo < ARENA || hi > ARENA + ov.n || hi <= lo)
        ab_fail(c, "scripts window %#x..%#x outside the overlay", lo, hi);
    const uint8_t *data = ov.p + (lo - ARENA);
    ab_json *j = ab_j_obj(c), *ch = ab_j_obj(c);
    ab_j_set(j, "window", ab_j_push(ab_j_push(ab_j_arr(c), hx(c, lo)), hx(c, hi)));
    int total = 0;
    for (int i = 0; i < n; i++) {
        int k = walk_chain(c, data, lo, hi - lo, entries[i], NULL);
        total += k;
        ab_j_set(ch, ab_fmt(c, "%08X", entries[i]), ab_j_int(c, k));
    }
    ab_j_set(j, "chains", ch);
    ab_j_set(j, "records", ab_j_int(c, total));
    if (distinct >= 0)
        ab_j_set(j, "distinct_records", ab_j_int(c, distinct));
    ab_j_set(j, "run_time_words", ab_j_obj(c));
    ab_j_set(j, "sha256", ab_j_str(c, sha(c, data, hi - lo)));
    ab_buf b;
    emsc(&b, c, lo, data, hi - lo);
    emit_buf(s, rel, &b);
    return j;
}

/* the overlay data window as EMSC; the report's window, run_time_words (and sha256 here) */
static ab_json *overlay_data_export(ab_ctx *c, ab_view ov, uint32_t lo, uint32_t hi, tsink *s, const char *rel,
                                    const char **sha_out)
{
    const uint8_t *data = ov.p + (lo - ARENA);
    ab_json *j = ab_j_obj(c);
    ab_j_set(j, "window", ab_j_push(ab_j_push(ab_j_arr(c), hx(c, lo)), hx(c, hi)));
    ab_j_set(j, "run_time_words", ab_j_obj(c));
    *sha_out = sha(c, data, hi - lo);
    ab_buf b;
    emsc(&b, c, lo, data, hi - lo);
    emit_buf(s, rel, &b);
    return j;
}

/* ---- messages (export_area01_tables.export_messages) ----------------------------------------- */

/* area_table, area_records, global_records, area_bank{source, bytes}, global_bank_bytes,
   stream_rows, captures_equal, sha256 */
static ab_json *messages_export(ab_ctx *c, int area, ab_view abank, const char *source, tsink *s, const char *rel,
                                ab_json **bank_obj)
{
    ab_buf b;
    ab_emmd_info in;
    ab_message_emmd(c, area, abank, 0, &b, &in);
    emit_buf(s, rel, &b);
    ab_json *j = ab_j_obj(c), *ab = ab_j_obj(c);
    ab_j_set(j, "area_table", hx(c, in.area_table));
    ab_j_set(j, "area_records", ab_j_int(c, in.area_count));
    ab_j_set(j, "global_records", ab_j_int(c, in.global_count));
    ab_j_set(ab, "source", ab_j_str(c, source));
    ab_j_set(ab, "bytes", ab_j_int(c, (int64_t)in.area_bank));
    ab_j_set(j, "area_bank", ab);
    ab_j_set(j, "global_bank_bytes", ab_j_int(c, (int64_t)in.global_bank));
    ab_j_set(j, "stream_rows", ab_j_int(c, in.stream_rows));
    ab_j_set(j, "captures_equal", ab_j_arr(c));
    ab_j_set(j, "sha256", ab_j_str(c, sha(c, b.p, b.n)));
    if (bank_obj)
        *bank_obj = ab;
    return j;
}

/* export_area02_tables.area_bank + bank_source: *D_0028A594 in the load map, and the resident
   bytes from it to the end of the run of contiguous rows that holds it (their labels) */
static ab_view resident_bank(ab_ctx *c, const ab_level *lv, uint32_t bank, ab_json **labels)
{
    int k = -1;
    for (int i = 0; i < lv->nrows; i++)
        if (lv->rows[i].addr <= bank && bank - lv->rows[i].addr < lv->rows[i].size) {
            k = i;
            break;
        }
    if (k < 0)
        ab_fail(c, "%s: area message bank %#x outside the load map", ab_area_capture_name(c, lv), bank);
    uint32_t end = lv->rows[k].addr + lv->rows[k].size;
    *labels = ab_j_push(ab_j_arr(c), ab_j_str(c, lv->rows[k].label));
    for (int i = k + 1; i < lv->nrows && lv->rows[i].addr == end; i++) {
        end += lv->rows[i].size;
        ab_j_push(*labels, ab_j_str(c, lv->rows[i].label));
    }
    return ab_level_read(c, lv, bank, end - bank);
}

/* messages from the resident bank at *D_0028A594, with the report's resident fields */
static ab_json *resident_messages(ab_ctx *c, const ab_level *lv, int area, tsink *s, const char *rel,
                                  uint32_t *bank_out)
{
    uint32_t bank = ab_level_u32(lv, D_0028A594);
    ab_json *labels, *bo;
    ab_view src = resident_bank(c, lv, bank, &labels);
    ab_json *j = messages_export(c, area, ab_message_bank_extent(c, src, 0),
                                 "the resident image from the bank address", s, rel, &bo);
    ab_j_set(bo, "address", hx(c, bank));
    ab_j_set(bo, "resident_files", labels);
    if (bank_out)
        *bank_out = bank;
    return j;
}

/* ---- relocation ids (export_area13_common.relocation_problems / export_area06_common's) ------- */

typedef struct { uint32_t id, off; } tent;

static int desc_files(ab_ctx *c, const uint8_t *d, size_t room, tent **out)
{
    uint32_t first = ab_rd_u16(d + 0x0C), count = ab_rd_u16(d + 0x0E), n = ab_rd_u32(d + 0x1C);
    size_t at = 0x20 + 8 * (size_t)(first + count);
    if (at + 4 * (size_t)n > room)
        ab_fail(c, "descriptor file list runs past its block");
    tent *e = ab_alloc(c, sizeof(tent) * ((size_t)n + 1));
    for (uint32_t i = 0; i < n; i++) {
        uint32_t w = ab_rd_u32(d + at + 4 * i);
        e[i] = (tent){w >> 24, w & 0xFFFFFF};
    }
    *out = e;
    return (int)n;
}

/* D_0028A490[id] the load relocates: top ids D_0028A73C + offset, nested ids D_0028A740 + offset
   (the nested list later, as the Python's dict keeps the last); 0 if the lists name no such id */
static uint32_t relocated(ab_ctx *c, const ab_level *lv, uint32_t id)
{
    ab_view sec = ab_index_descriptor(c, lv->area + 4);
    const uint8_t *top = sec.p;
    uint32_t got = 0;
    tent *e;
    int n = desc_files(c, top, 0x100, &e);
    for (int i = 0; i < n; i++)
        if (e[i].id == id)
            got = ab_level_u32(lv, 0x28A73Cu) + e[i].off;
    if (ab_rd_u32(top + 0x18)) {
        n = desc_files(c, top + 0x100 + 0x70 * (size_t)lv->sub, 0x70, &e);
        for (int i = 0; i < n; i++)
            if (e[i].id == id)
                got = ab_level_u32(lv, 0x28A740u) + e[i].off;
    }
    return got;
}

/* ---- world model bank (export_area01_tables.export_world_models) ------------------------------ */

typedef struct { uint32_t table, count, span; const char *source; } twm;

/* run_only: export_area13_tables.RunImage (the bank read to the end of the contiguous run that holds
   it); else LoadedImage (to the end of the map, every byte mapped) */
static ab_json *world_models(ab_ctx *c, const ab_level *lv, int run_only, int explicit_models, tsink *s,
                             const char *rel_dir, twm *w)
{
    uint32_t table = ab_level_u32(lv, D_0028A59C);
    const ab_lrow *hit = ab_level_locate(lv, table);
    if (!hit)
        ab_fail(c, "world model table outside the load map");
    uint32_t end;
    if (run_only) {
        int k = (int)(hit - lv->rows);
        end = lv->rows[k].addr + lv->rows[k].size;
        for (int i = k + 1; i < lv->nrows && lv->rows[i].addr == end; i++)
            end += lv->rows[i].size;
    } else {
        end = lv->rows[lv->nrows - 1].addr + lv->rows[lv->nrows - 1].size;
    }
    ab_view avail = ab_level_read(c, lv, table, end - table);
    uint32_t count = ab_u32(c, avail, 0);
    if (count == 0 || count >= 256)
        ab_fail(c, "model table word 0 = %u", count);
    uint32_t *off = ab_alloc(c, 4 * (size_t)count), *blocks = ab_alloc(c, 4 * (size_t)count);
    size_t *bytes = ab_alloc(c, sizeof(size_t) * count);
    size_t span = 0;
    for (uint32_t id = 0; id < count; id++) {
        int32_t o = (int32_t)ab_u32(c, avail, 4 + 4 * (size_t)id);
        o = (o >> 2) * 4;
        if (o < (int32_t)(4 + 4 * count))
            ab_fail(c, "model %#x: offset inside the table", id);
        off[id] = (uint32_t)o;
        blocks[id] = ab_model_record(c, avail, off[id], (int)id, &bytes[id]);
        if (off[id] + bytes[id] > span)
            span = off[id] + bytes[id];
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMWM", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, table);
    ab_put_u32(&b, (uint32_t)span);
    ab_put_u32(&b, count);
    ab_put_zero(&b, 12);
    ab_put(&b, avail.p, span);
    emit_buf(s, ab_fmt(c, "%sworld_models.emwm", rel_dir), &b);

    ab_json *j = ab_j_obj(c), *models = ab_j_arr(c);
    ab_j_set(j, "table_address", hx(c, table));
    ab_j_set(j, "count", ab_j_int(c, count));
    ab_j_set(j, "span_bytes", ab_j_int(c, (int64_t)span));
    ab_j_set(j, "span_sha256", ab_j_str(c, sha(c, avail.p, span)));
    for (uint32_t id = 0; id < count; id++) {
        ab_json *e = ab_j_obj(c);
        ab_j_set(e, "id", hx(c, id));
        ab_j_set(e, "offset", hx(c, off[id]));
        ab_j_set(e, "address", hx(c, table + off[id]));
        ab_j_set(e, "blocks", ab_j_int(c, blocks[id]));
        ab_j_set(e, "bones", ab_j_int(c, ab_u32(c, avail, off[id] + 8)));
        ab_j_set(e, "bytes", ab_j_int(c, (int64_t)bytes[id]));
        ab_j_set(e, "radius_bits", hx(c, ab_u32(c, avail, off[id] + 0x20)));
        ab_j_set(e, "captured_behaviours", ab_j_arr(c));
        ab_j_set(e, "record_params_of_those_behaviours", ab_j_arr(c));
        ab_j_push(models, e);
    }
    ab_j_set(j, "models", models);
    ab_j_set(j, "verified", ab_j_arr(c));
    ab_j_set(j, "source", ab_j_str(c, hit->label));
    if (explicit_models)
        ab_j_set(j, "explicit_models", ab_j_obj(c));
    emit_json(s, ab_fmt(c, "%sworld_models.json", rel_dir), j);
    *w = (twm){table, count, (uint32_t)span, hit->label};
    return j;
}

/* table, count, span[, source], verified */
static ab_json *wm_report(ab_ctx *c, const twm *w, int with_source)
{
    ab_json *j = ab_j_obj(c);
    ab_j_set(j, "table", hx(c, w->table));
    ab_j_set(j, "count", ab_j_int(c, w->count));
    ab_j_set(j, "span", ab_j_int(c, w->span));
    if (with_source)
        ab_j_set(j, "source", ab_j_str(c, w->source));
    ab_j_set(j, "verified", ab_j_arr(c));
    return j;
}

static ab_json *ram_source(ab_ctx *c, const ab_level *lv)
{
    return ab_j_str(c, ab_fmt(c, "disc (%s): the RAM checks were skipped", ab_area_capture_name(c, lv)));
}

/* ---- the overlay pins ------------------------------------------------------------------------- */

static const tb_pin AREA00 = {"OVERLAY/AREA00.BIN", 0x9F80, 1,
                              "86fb5d594ca8963d13404933cfd7bd2fbe2268b2468a83aa399fd2c1558b8784"};  /* sha256 */
static const tb_pin AREA01 = {"OVERLAY/AREA01.BIN", 0x9800, 2, NULL};
static const tb_pin AREA02 = {"OVERLAY/AREA02.BIN", 0x5D80, 3,
                              "10740d88df2a328c7e966a94525e9ddc1dbbb35f4d6b08aa46e629dbf6587f93"};  /* sha256 */
static const tb_pin AREA03 = {"OVERLAY/AREA03.BIN", 0x5C00, 4,
                              "ea5cba26e5ea53bd0809177fb04d0ea549fa02c2bb01d86108a1ab1ce02ca361"};  /* sha256 */
static const tb_pin AREA04 = {"OVERLAY/AREA04.BIN", 0x9400, 5,
                              "49cd7be912804c00bf11241ee3cf020690677fac2451d990fb30687b5d15f771"};  /* sha256 */
static const tb_pin AREA06 = {"OVERLAY/AREA06.BIN", 0x5A00, 6,
                              "eb5bd82c38ad27084dd67bd8ed5b9f42830b6f13d57c1d1fe04f73097dadc997"};  /* sha256 */
static const tb_pin AREA13 = {"OVERLAY/AREA13.BIN", 0xAD80, 10,
                              "c2b7e7ecdf8764db8cb2aec01a2846791e1466c99acf5be6bc0095ec9db197e9"};  /* sha256 */
static const tb_pin AREA15 = {"OVERLAY/AREA15.BIN", 0x6A00, 0x0C,
                              "99426fad965d75fd542d3d2266759f6479cba87eedc3f96e6c433453bd00e83b"};  /* sha256 */
static const tb_pin AREA19 = {"OVERLAY/AREA19.BIN", 0xC380, 0x10,
                              "75a2a056049a853a2ba675f9922b36d80f0bbb6de03a6d7c47b1958c20c175e9"};  /* sha256 */
static const tb_pin AREA22 = {"OVERLAY/AREA22.BIN", 0x900, 0x13,
                              "d78f9681364dac52408795feb67db6f13ee160ad5a31def04b938fbacf273038"};  /* sha256 */

#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* ---- area01_tables ---------------------------------------------------------------------------- */

static const uint32_t A01_SCRIPTS[] = {0x829860, 0x8298E0, 0x829E60, 0x829FA0, 0x82A660, 0x82A7B0, 0x82AA90,
                                       0x82AC10, 0x82AD10, 0x82AD90, 0x82B0D0, 0x82B4D0, 0x82B590, 0x82BAD0};

void step_area01_tables(ab_ctx *c)
{
    tsink s = {c, 0, NULL, 0, 0};
    const int AREA = 1, SUB = 0;
    ab_view ov = tb_overlay(c, &AREA01);
    ab_level lv;
    ab_level_open(c, &lv, "01", SUB);
    ab_json *rep = ab_j_obj(c);

    troster r;
    roster_walk(c, ov, AREA, SUB, &r);
    if (r.paddr != 0x82BD50)
        ab_fail(c, "placement table %#x, not 0x82bd50", r.paddr);
    emit_buf(&s, "area01/roster.emro", &r.emro);
    ab_j_set(rep, "roster", roster_json(c, &r, -1));

    ab_buf sp;
    spawn_blob(c, &sp);
    uint32_t table = rd32(c, ov, D_0024D650 + 4 * (uint32_t)AREA);
    uint32_t entries = rd32(c, ov, table + 4 * (uint32_t)SUB);
    if (entries != 0x24B1A0)
        ab_fail(c, "area 1 sub 0 spawn entries at %#x, not 0x24b1a0", entries);
    uint32_t nxt = rd32(c, ov, table + 4 * (uint32_t)(SUB + 1));
    uint32_t count = nxt > entries ? (nxt - entries) / 0x30 : 10;
    spawn_carries(c, &sp, rd(c, ov, entries, 0x30 * count), entries, 0x30 * count, "area 1 sub 0");
    emit_buf(&s, "area01/spawn_table.emsp", &sp);
    ab_json *spj = ab_j_obj(c);
    ab_j_set(spj, "table", hx(c, table));
    ab_j_set(spj, "entries", hx(c, entries));
    ab_j_set(spj, "records", ab_j_int(c, count));
    ab_j_set(spj, "captures", ab_j_arr(c));
    ab_j_set(spj, "equals_assets_spawn", ab_j_bool(c, equals_assets_spawn(c, &sp)));
    ab_j_set(spj, "sha256", ab_j_str(c, sha(c, sp.p, sp.n)));
    ab_j_set(rep, "spawn", spj);

    tdoors d;
    doors_core(c, ov, AREA, &r, &d);
    ab_buf db;
    doors_blob(c, &d, &db);
    emit_buf(&s, "area01/door_destinations.emsp", &db);
    ab_j_set(rep, "doors", doors_json(c, &d, d.used01));

    ab_j_set(rep, "scripts", scripts_export(c, ov, 0x829860, 0x82BD50, A01_SCRIPTS, N(A01_SCRIPTS), -1, &s,
                                            "area01/area01_scripts/scripts.emsc"));
    const char *osha;
    ab_json *od = overlay_data_export(c, ov, 0x828A00, 0x82CD00, &s, "area01/overlay_data.emsc", &osha);
    ab_j_set(od, "sha256", ab_j_str(c, osha));
    ab_j_set(rep, "overlay_data", od);

    ab_view abank = ab_message_bank_extent(c, ab_extract(c, "chunk05/f00_id41.bin"), 0);
    ab_j_set(rep, "messages", messages_export(c, AREA, abank, "extract/chunk05/f00_id41.bin", &s,
                                              "area01/message_data.emmd", NULL));
    twm w;
    world_models(c, &lv, 0, 0, &s, "area01/", &w);
    ab_j_set(rep, "world_models", wm_report(c, &w, 0));
    ab_j_set(rep, "captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ram_source(c, &lv));
    emit_json(&s, "area01/tables.json", rep);
}

/* ---- area00_tables ---------------------------------------------------------------------------- */

static const uint32_t A00_SCRIPTS[] = {0x8284E0, 0x8286E0, 0x828D60, 0x8294E0, 0x8299A0, 0x8299E0, 0x829BE0,
                                       0x82A0E0, 0x82A540, 0x82A720, 0x82ABC0, 0x82B080, 0x82B790, 0x82B990};
static const uint32_t A00_DOORS[] = {0x1BC350, 0x1BB860, 0x823580, 0x825170};

void step_area00_tables(ab_ctx *c)
{
    tsink s = {c, 0, NULL, 0, 0};
    const int AREA = 0;
    const uint32_t PLACEMENTS = 0x82BB50;
    ab_view ov = tb_overlay(c, &AREA00);
    ab_json *rep = ab_j_obj(c), *ro = ab_j_obj(c);
    troster r[2];
    for (int sub = 0; sub < 2; sub++) {
        roster_walk(c, ov, AREA, sub, &r[sub]);
        roster_pins(c, &r[sub], ab_fmt(c, "sub %d", sub), PLACEMENTS, NULL, 0);
        emit_buf(&s, ab_fmt(c, "area00/sub%d/roster.emro", sub), &r[sub].emro);
        ab_j_set(ro, subkey(c, sub), roster_json(c, &r[sub], sub));
    }
    ab_j_set(rep, "roster", ro);

    ab_buf sp;
    spawn_blob(c, &sp);
    uint32_t table = rd32(c, ov, D_0024D650 + 4 * (uint32_t)AREA);
    ab_json *subs = ab_j_obj(c);
    for (int sub = 0; sub < 2; sub++) {
        uint32_t entries = rd32(c, ov, table + 4 * (uint32_t)sub), nxt = rd32(c, ov, table + 4 * (uint32_t)(sub + 1));
        if (nxt < entries)
            ab_fail(c, "area 0 sub %d spawn rows run backwards", sub);
        uint32_t count = (nxt - entries) / 0x30;
        spawn_carries(c, &sp, rd(c, ov, entries, 0x30 * count), entries, 0x30 * count, ab_fmt(c, "area 0 sub %d", sub));
        ab_j_set(subs, subkey(c, sub), ab_j_set(ab_j_set(ab_j_obj(c), "entries", hx(c, entries)), "records",
                                                ab_j_int(c, count)));
    }
    emit_buf(&s, "area00/spawn_table.emsp", &sp);
    ab_json *spj = ab_j_obj(c);
    ab_j_set(spj, "table", hx(c, table));
    ab_j_set(spj, "subs", subs);
    ab_j_set(spj, "captures", ab_j_arr(c));
    ab_j_set(spj, "equals_assets_spawn", ab_j_bool(c, equals_assets_spawn(c, &sp)));
    ab_j_set(spj, "sha256", ab_j_str(c, sha(c, sp.p, sp.n)));
    ab_j_set(rep, "spawn", spj);

    /* export_area00_tables.export_doors: the windows plus 0019C6F0's boot root word D_0024D7C0[0] */
    tdoors d;
    doors_core(c, ov, AREA, &r[0], &d);
    uint32_t olo, ohi;
    data_window(ov, &olo, &ohi);
    const uint8_t *pointer = rd(c, ov, D_0024D7C0, 4);
    uint32_t lookup = ab_rd_u32(pointer), table_size = 4 * 2;
    if (!(olo <= lookup && lookup <= ohi - table_size))
        ab_fail(c, "AREA00 placement lookup %#x is outside loader data", lookup);
    for (uint32_t sub = 0; sub < 2; sub++)
        if (rd32(c, ov, lookup + 4 * sub) != PLACEMENTS)
            ab_fail(c, "sub %u: placement lookup does not name %#x", sub, PLACEMENTS);
    doors_add_window(&d, D_0024D7C0, 4, pointer);
    ab_buf db;
    doors_blob(c, &d, &db);
    emit_buf(&s, "area00/door_destinations.emsp", &db);
    ab_json *dj = doors_json(c, &d, doors_used(c, ov, &r[0], &d, A00_DOORS, N(A00_DOORS)));
    ab_json *pl = ab_j_obj(c);
    ab_j_set(pl, "root", hx(c, D_0024D7C0));
    ab_j_set(pl, "root_bytes", ab_j_int(c, 4));
    ab_j_set(pl, "table", hx(c, lookup));
    ab_j_set(pl, "checked_loader_bytes", ab_j_int(c, table_size));
    ab_j_set(pl, "subs", ab_j_push(ab_j_push(ab_j_arr(c), ab_j_int(c, 0)), ab_j_int(c, 1)));
    ab_j_set(pl, "source", ab_j_str(c, "boot root; pointed table remains in loader overlay data"));
    ab_j_set(dj, "placement_lookup", pl);
    ab_j_set(rep, "doors", dj);

    /* the scripts window: the lowest chain entry up to the placement table D_0024D7C0[0][0] */
    uint32_t slo = 0xFFFFFFFFu;
    for (int i = 0; i < N(A00_SCRIPTS); i++)
        if (A00_SCRIPTS[i] < slo)
            slo = A00_SCRIPTS[i];
    uint32_t shi = rd32(c, ov, rd32(c, ov, D_0024D7C0 + 4 * (uint32_t)AREA));
    ab_j_set(rep, "scripts", scripts_export(c, ov, slo, shi, A00_SCRIPTS, N(A00_SCRIPTS), -1, &s,
                                            "area00/area00_scripts/scripts.emsc"));
    const char *osha;
    ab_json *od = overlay_data_export(c, ov, olo, ohi, &s, "area00/overlay_data.emsc", &osha);
    ab_j_set(od, "sha256", ab_j_str(c, osha));
    ab_j_set(rep, "overlay_data", od);

    ab_view abank = ab_message_bank_extent(c, ab_extract(c, "chunk04/f00_id41.bin"), 0);
    ab_j_set(rep, "messages", messages_export(c, AREA, abank, "extract/chunk04/f00_id41.bin", &s,
                                              "area00/message_data.emmd", NULL));
    ab_level lv;
    ab_level_open(c, &lv, "00", 0);
    twm w;
    world_models(c, &lv, 0, 0, &s, "area00/", &w);
    ab_j_set(rep, "world_models", wm_report(c, &w, 0));
    ab_j_set(rep, "captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ram_source(c, &lv));
    emit_json(&s, "area00/tables.json", rep);
}

/* ---- area02_tables ---------------------------------------------------------------------------- */

static const uint32_t A02_SCRIPTS[] = {0x826780, 0x826980, 0x8269C0, 0x826A00, 0x826A40, 0x826A80, 0x826AC0,
                                       0x826B40, 0x826F40, 0x827670, 0x828C50, 0x828E10};
static const uint32_t A02_DOORS[] = {0x1BC350, 0x1BB860};

void step_area02_tables(ab_ctx *c)
{
    tsink s = {c, 0, NULL, 0, 0};
    const int AREA = 2;
    static const uint32_t PLACEMENTS[2] = {0x827830, 0x828170};
    ab_view ov = tb_overlay(c, &AREA02);
    uint32_t olo, ohi;
    data_window(ov, &olo, &ohi);
    ab_json *rep = ab_j_obj(c), *ro = ab_j_obj(c), *msg = ab_j_obj(c), *wmj = ab_j_obj(c);
    ab_j_set(rep, "roster", ro);
    ab_j_set(rep, "messages", msg);
    ab_j_set(rep, "world_models", wmj);
    troster r[2];
    ab_level lv;
    for (int sub = 0; sub < 2; sub++) {
        roster_walk(c, ov, AREA, sub, &r[sub]);
        roster_pins(c, &r[sub], ab_fmt(c, "sub %d", sub), PLACEMENTS[sub], NULL, 0);
        emit_buf(&s, ab_fmt(c, "area02/sub%d/roster.emro", sub), &r[sub].emro);
        ab_j_set(ro, subkey(c, sub), roster_json(c, &r[sub], sub));
        ab_level_open(c, &lv, "02", sub);
        if (ab_level_u32(&lv, D_0028A594) == 0) {
            /* the disc load sets no area message bank for this sub: no message file */
            ab_j_set(msg, subkey(c, sub), ab_j_set(ab_j_obj(c), "area_bank", ab_j_set(ab_j_obj(c), "refused",
                     ab_j_str(c, "the disc load leaves D_0028A594 = 0: no area message bank in this sub"))));
        } else {
            ab_j_set(msg, subkey(c, sub), resident_messages(c, &lv, AREA, &s, ab_fmt(c, "area02/sub%d/message_data.emmd",
                                                                                     sub), NULL));
        }
        twm w;
        world_models(c, &lv, 0, 0, &s, ab_fmt(c, "area02/sub%d/", sub), &w);
        ab_j_set(wmj, subkey(c, sub), wm_report(c, &w, 1));
    }

    ab_buf sp;
    spawn_blob(c, &sp);
    uint32_t table = rd32(c, ov, D_0024D650 + 4 * (uint32_t)AREA);
    ab_json *subs = ab_j_obj(c);
    for (int sub = 0; sub < 2; sub++) {
        uint32_t entries = rd32(c, ov, table + 4 * (uint32_t)sub), nxt = rd32(c, ov, table + 4 * (uint32_t)(sub + 1));
        if (nxt < entries)
            ab_fail(c, "area 2 sub %d spawn rows run backwards", sub);
        uint32_t count = (nxt - entries) / 0x30;
        spawn_carries(c, &sp, rd(c, ov, entries, 0x30 * count), entries, 0x30 * count, ab_fmt(c, "area 2 sub %d", sub));
        ab_j_set(subs, subkey(c, sub), ab_j_set(ab_j_set(ab_j_obj(c), "entries", hx(c, entries)), "records",
                                                ab_j_int(c, count)));
    }
    emit_buf(&s, "area02/spawn_table.emsp", &sp);
    ab_json *spj = ab_j_obj(c);
    ab_j_set(spj, "table", hx(c, table));
    ab_j_set(spj, "subs", subs);
    ab_j_set(spj, "captures", ab_j_arr(c));
    ab_j_set(spj, "equals_assets_spawn", ab_j_bool(c, equals_assets_spawn(c, &sp)));
    ab_j_set(spj, "sha256", ab_j_str(c, sha(c, sp.p, sp.n)));
    ab_j_set(rep, "spawn", spj);

    tdoors d;
    doors_core(c, ov, AREA, &r[0], &d);
    ab_json *used = ab_j_obj(c);
    for (int sub = 0; sub < 2; sub++)
        ab_j_set(used, subkey(c, sub), doors_used(c, ov, &r[sub], &d, A02_DOORS, N(A02_DOORS)));
    ab_buf db;
    doors_blob(c, &d, &db);
    emit_buf(&s, "area02/door_destinations.emsp", &db);
    ab_j_set(rep, "doors", doors_json(c, &d, used));

    uint32_t slo, shi;
    chain_records(c, ov, A02_SCRIPTS, N(A02_SCRIPTS), &slo, &shi);
    ab_j_set(rep, "scripts", scripts_export(c, ov, slo, shi, A02_SCRIPTS, N(A02_SCRIPTS), -1, &s,
                                            "area02/area02_scripts/scripts.emsc"));
    const char *osha;
    ab_json *od = overlay_data_export(c, ov, olo, ohi, &s, "area02/overlay_data.emsc", &osha);
    ab_j_set(od, "sha256", ab_j_str(c, osha));
    ab_j_set(od, "car_x", ab_j_obj(c));
    ab_j_set(rep, "overlay_data", od);
    ab_j_set(rep, "captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ram_source(c, &lv));   /* the last sub's image, as the Python's loop leaves it */
    emit_json(&s, "area02/tables.json", rep);
}

/* ---- area04_tables and area06_tables ---------------------------------------------------------- */

typedef struct {
    int area;
    const char *profile, *dir;
    const tb_pin *pin;
    uint32_t placements;
    const uint32_t (*groups)[2];
    int ngroups;
    const uint32_t *scripts;
    int nscripts;
    uint32_t spawn_entries, spawn_count, door_row;
    const uint32_t *doors;
    int ndoors;
    int relocation_checks, record_words_1c;
} tsingle;

/* export_area04_tables / export_area06_tables: one sub (0), per-sub files under sub0/ */
static void single_sub(ab_ctx *c, const tsingle *t)
{
    tsink s = {c, 0, NULL, 0, 0};
    const int sub = 0;
    ab_view ov = tb_overlay(c, t->pin);
    uint32_t olo, ohi;
    data_window(ov, &olo, &ohi);
    ab_json *rep = ab_j_obj(c), *ro = ab_j_obj(c), *msg = ab_j_obj(c), *wmj = ab_j_obj(c);
    ab_j_set(rep, "roster", ro);
    ab_j_set(rep, "messages", msg);
    ab_j_set(rep, "world_models", wmj);
    troster r;
    roster_walk(c, ov, t->area, sub, &r);
    roster_pins(c, &r, "sub 0", t->placements, t->groups, t->ngroups);
    emit_buf(&s, ab_fmt(c, "%s/sub0/roster.emro", t->dir), &r.emro);
    ab_j_set(ro, "0", roster_json(c, &r, sub));
    ab_level lv;
    ab_level_open(c, &lv, t->profile, sub);
    uint32_t bank;
    ab_json *m = resident_messages(c, &lv, t->area, &s, ab_fmt(c, "%s/sub0/message_data.emmd", t->dir), &bank);
    if (t->relocation_checks && relocated(c, &lv, 0x41) != bank)
        ab_fail(c, "*D_0028A594 = %#x is not the relocated id 0x41", bank);
    ab_j_set(msg, "0", m);
    twm w;
    world_models(c, &lv, 0, 0, &s, ab_fmt(c, "%s/sub0/", t->dir), &w);
    if (t->relocation_checks && relocated(c, &lv, 0x43) != w.table)
        ab_fail(c, "*D_0028A59C = %#x is not the relocated id 0x43", w.table);
    ab_j_set(wmj, "0", wm_report(c, &w, 1));

    ab_buf sp;
    spawn_blob(c, &sp);
    uint32_t table = rd32(c, ov, D_0024D650 + 4 * (uint32_t)t->area);
    uint32_t entries = rd32(c, ov, table), nxt = rd32(c, ov, table + 4);
    uint32_t count = nxt > entries ? (nxt - entries) / 0x30 : 0;
    if (entries != t->spawn_entries || count != t->spawn_count)
        ab_fail(c, "area %d sub-0 spawn rows %#x x%u, not the pinned ones", t->area, entries, count);
    const uint8_t *blob = rd(c, ov, entries, 0x30 * count);
    spawn_carries(c, &sp, blob, entries, 0x30 * count, ab_fmt(c, "area %d sub 0", t->area));
    emit_buf(&s, ab_fmt(c, "%s/spawn_table.emsp", t->dir), &sp);
    ab_json *spj = ab_j_obj(c);
    ab_j_set(spj, "table", hx(c, table));
    ab_j_set(spj, "sub0", ab_j_set(ab_j_set(ab_j_obj(c), "entries", hx(c, entries)), "records", ab_j_int(c, count)));
    ab_j_set(spj, "sub1_entries", hx(c, nxt));
    if (t->record_words_1c)
        ab_j_set(spj, "record_words_1c", record_words(c, blob, count));
    ab_j_set(spj, "captures", ab_j_arr(c));
    ab_j_set(spj, "equals_assets_spawn", ab_j_bool(c, equals_assets_spawn(c, &sp)));
    ab_j_set(spj, "sha256", ab_j_str(c, sha(c, sp.p, sp.n)));
    ab_j_set(rep, "spawn", spj);

    tdoors d;
    doors_core(c, ov, t->area, &r, &d);
    if (d.row != t->door_row)
        ab_fail(c, "door row %#x, not %#x", d.row, t->door_row);
    ab_buf db;
    doors_blob(c, &d, &db);
    emit_buf(&s, ab_fmt(c, "%s/door_destinations.emsp", t->dir), &db);
    ab_j_set(rep, "doors", doors_json(c, &d, ab_j_set(ab_j_obj(c), "0", doors_used(c, ov, &r, &d, t->doors,
                                                                                    t->ndoors))));

    uint32_t slo, shi;
    int distinct = chain_records(c, ov, t->scripts, t->nscripts, &slo, &shi);
    ab_j_set(rep, "scripts", scripts_export(c, ov, slo, shi, t->scripts, t->nscripts, distinct, &s,
                                            ab_fmt(c, "%s/%s_scripts/scripts.emsc", t->dir, t->dir)));
    const char *osha;
    ab_json *od = overlay_data_export(c, ov, olo, ohi, &s, ab_fmt(c, "%s/overlay_data.emsc", t->dir), &osha);
    ab_j_set(od, "sha256", ab_j_str(c, osha));
    ab_j_set(rep, "overlay_data", od);
    ab_j_set(rep, "captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ram_source(c, &lv));
    emit_json(&s, ab_fmt(c, "%s/tables.json", t->dir), rep);
}

static const uint32_t A04_GROUPS[][2] = {{0x826930, 26}, {0x8268D0, 1}, {0x826600, 8}};
static const uint32_t A04_SCRIPTS[] = {0x8272A0, 0x8275A0, 0x8278D0, 0x827D10, 0x827D90, 0x8280D0, 0x828450,
                                       0x8286D0, 0x828BE0, 0x829020, 0x8293A0, 0x829570, 0x829930, 0x829CF0,
                                       0x82BD60, 0x82C060, 0x82C120, 0x82C1F0, 0x82C3B0, 0x82C650};
static const uint32_t A04_DOORS[] = {0x1BC350, 0x1BB860, 0x823700};

void step_area04_tables(ab_ctx *c)
{
    const tsingle t = {4, "04", "area04", &AREA04, 0x82A130, A04_GROUPS, N(A04_GROUPS), A04_SCRIPTS, N(A04_SCRIPTS),
                       0x24BBF0, 13, 0x24E000, A04_DOORS, N(A04_DOORS), 0, 0};
    single_sub(c, &t);
}

static const uint32_t A06_GROUPS[][2] = {{0x826000, 33}};
static const uint32_t A06_SCRIPTS[] = {0x826D40, 0x827040, 0x827180, 0x8276C0};
static const uint32_t A06_DOORS[] = {0x1BC350, 0x1BB860};

void step_area06_tables(ab_ctx *c)
{
    const tsingle t = {6, "06", "area06", &AREA06, 0x827AC0, A06_GROUPS, N(A06_GROUPS), A06_SCRIPTS, N(A06_SCRIPTS),
                       0x24C0D0, 4, 0x24E028, A06_DOORS, N(A06_DOORS), 1, 1};
    single_sub(c, &t);
}

/* ---- area22_tables ---------------------------------------------------------------------------- */

void step_area22_tables(ab_ctx *c)
{
    tsink s = {c, 0, NULL, 0, 0};
    const int AREA = 0x16;
    static const uint32_t GROUPS[][2] = {{0x8236B0, 19}};
    ab_view ov = tb_overlay(c, &AREA22);
    uint32_t olo, ohi;
    data_window(ov, &olo, &ohi);
    ab_json *rep = ab_j_obj(c);
    troster r;
    roster_walk(c, ov, AREA, 0, &r);
    roster_pins(c, &r, "AREA22", 0x823A20, GROUPS, N(GROUPS));
    emit_buf(&s, "area22/sub0/roster.emro", &r.emro);
    ab_json *ro = roster_json(c, &r, -1);
    /* the nest group D_0024D820[0x16][nest base] (s16 D_0024A850[0x16], 0 read as 1), not in the EMRO */
    int base = (int16_t)ab_rd_u16(rd(c, ov, 0x24A850 + 2 * (uint32_t)AREA, 2));
    if (!base)
        base = 1;
    uint32_t g = rd32(c, ov, rd32(c, ov, D_0024D820 + 4 * (uint32_t)AREA) + 4 * (uint32_t)base), n = 0;
    while ((int16_t)ab_rd_u16(rd(c, ov, g + DEFERRED_SIZE * n, 2)) != -1)
        if (++n > 0x10000)
            ab_fail(c, "unterminated nest group");
    if (g != 0x823600 || n != 3)
        ab_fail(c, "nest group %#x x%u, not (0x823600, 3)", g, n);
    ab_json *ng = ab_j_obj(c);
    ab_j_set(ng, "address", hx(c, g));
    ab_j_set(ng, "records", ab_j_int(c, n));
    ab_j_set(ng, "nest_base", ab_j_int(c, base));
    ab_j_set(ng, "in_emro", ab_j_bool(c, 0));
    ab_j_set(ng, "note", ab_j_str(c, "not on 001B6910's list; its bytes are in overlay_data.emsc"));
    ab_j_set(ro, "nest_group", ng);
    ab_j_set(rep, "roster", ro);

    ab_level lv;
    ab_level_open(c, &lv, "22", 0);
    /* export_area22_tables.message_blob: no area table (D_00264DD0[0x17] = 0) */
    ab_buf mb;
    ab_emmd_info in;
    ab_message_emmd(c, AREA, (ab_view){NULL, 0}, 1, &mb, &in);
    emit_buf(&s, "area22/sub0/message_data.emmd", &mb);
    ab_json *m = ab_j_obj(c);
    ab_j_set(m, "global_table", hx(c, in.global_table));
    ab_j_set(m, "global_records", ab_j_int(c, in.global_count));
    ab_j_set(m, "area_table_index", hx(c, (uint32_t)AREA + 1));
    ab_j_set(m, "area_table", ab_j_int(c, 0));
    ab_j_set(m, "area_records", ab_j_int(c, 0));
    ab_j_set(m, "stream_rows", ab_j_int(c, in.stream_rows));
    ab_j_set(m, "global_bank", ab_j_set(ab_j_set(ab_j_obj(c), "source", ab_j_str(c, "extract/chunk03/f14_id16.bin")),
                                        "bytes", ab_j_int(c, (int64_t)in.global_bank)));
    ab_j_set(m, "area_bank_bytes", ab_j_int(c, 0));
    ab_j_set(m, "sha256", ab_j_str(c, sha(c, mb.p, mb.n)));
    ab_j_set(m, "d_0028a594", ab_j_arr(c));
    ab_j_set(m, "captures_equal", ab_j_arr(c));
    ab_j_set(rep, "messages", m);
    twm w;
    world_models(c, &lv, 0, 0, &s, "area22/sub0/", &w);
    ab_j_set(rep, "world_models", wm_report(c, &w, 1));

    ab_buf sp;
    spawn_blob(c, &sp);
    uint32_t table, entries;
    uint32_t count = spawn_rows(c, ov, AREA, 0, &table, &entries);
    if (rd32(c, ov, table + 4))
        ab_fail(c, "area 0x16 names a second room pointer");
    if (entries != 0x24D4E0 || count != 6)
        ab_fail(c, "area 0x16 spawn rows %#x x%u, not (0x24d4e0, 6)", entries, count);
    const uint8_t *blob = rd(c, ov, entries, 0x30 * count);
    spawn_carries(c, &sp, blob, entries, 0x30 * count, "area 0x16");
    emit_buf(&s, "area22/spawn_table.emsp", &sp);
    ab_json *spj = ab_j_obj(c);
    ab_j_set(spj, "table", hx(c, table));
    ab_j_set(spj, "entries", hx(c, entries));
    ab_j_set(spj, "records", ab_j_int(c, count));
    ab_j_set(spj, "captures", ab_j_arr(c));
    ab_j_set(spj, "record_1c_words", record_words(c, blob, count));
    ab_j_set(spj, "equals_assets_spawn", ab_j_bool(c, equals_assets_spawn(c, &sp)));
    ab_j_set(spj, "sha256", ab_j_str(c, sha(c, sp.p, sp.n)));
    ab_j_set(rep, "spawn", spj);

    tdoors d;
    doors_core(c, ov, AREA, &r, &d);
    if (d.row != 0x24E130)
        ab_fail(c, "door row %#x, not 0x24e130", d.row);
    ab_buf db;
    doors_blob(c, &d, &db);
    emit_buf(&s, "area22/door_destinations.emsp", &db);
    ab_j_set(rep, "doors", doors_json(c, &d, doors_used(c, ov, &r, &d, A02_DOORS, N(A02_DOORS))));
    ab_j_set(rep, "scripts", ab_j_set(ab_j_set(ab_j_obj(c), "chains", ab_j_obj(c)), "note", ab_j_str(c,
             "the committed AREA22 overlay C calls func_001BA1A0 nowhere; no scripts window")));
    const char *osha;
    ab_json *od = overlay_data_export(c, ov, olo, ohi, &s, "area22/overlay_data.emsc", &osha);
    ab_j_set(od, "sha256", ab_j_str(c, osha));
    ab_j_set(rep, "overlay_data", od);
    ab_j_set(rep, "captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ram_source(c, &lv));
    /* the capture folders that end in another area: a player's machine has none */
    ab_j_set(rep, "excluded_captures", ab_j_arr(c));
    emit_json(&s, "area22/tables.json", rep);
}

/* ---- export_area13_tables.export_target ------------------------------------------------------- */

typedef struct {
    const char *name;           /* the report's target */
    int area, sub;
    const char *profile;        /* the DiscCapture's pinned cursor */
    const tb_pin *pin;
    uint32_t placements;
    const uint32_t (*groups)[2];
    int ngroups;
    const uint32_t *scripts;
    int nscripts;
    uint32_t spawn_entries, spawn_count, door_row;
    const uint32_t (*writers)[3];
    int nwriters;
    const uint32_t *doors;
    int ndoors;
} ttarget;

static const uint32_t DOORS13[] = {0x1BC350, 0x1BB860, 0x1BD9F0, 0x1BD560, 0x823580};
static const uint32_t DOORS15[] = {0x1BC350, 0x1BB860, 0x1BD9F0, 0x1BD560};

/* side: the folder of the side files ("area13/", "" or "part0/"); subdir: the sub's files */
static ab_json *export_target(ab_ctx *c, const ttarget *t, tsink *s, const char *side, const char *subdir,
                              ab_level *lv)
{
    ab_view ov = tb_overlay(c, t->pin);
    uint32_t olo, ohi;
    data_window(ov, &olo, &ohi);
    ab_json *rep = ab_j_obj(c);
    ab_j_set(rep, "target", ab_j_str(c, t->name));
    troster r;
    roster_walk(c, ov, t->area, t->sub, &r);
    roster_pins(c, &r, t->name, t->placements, t->groups, t->ngroups);
    emit_buf(s, ab_fmt(c, "%sroster.emro", subdir), &r.emro);
    ab_j_set(rep, "roster", roster_json(c, &r, t->sub));

    ab_level_open(c, lv, t->profile, t->sub);
    uint32_t bank;
    ab_json *m = resident_messages(c, lv, t->area, s, ab_fmt(c, "%smessage_data.emmd", subdir), &bank);
    if (relocated(c, lv, 0x41) != bank)
        ab_fail(c, "*D_0028A594 = %#x is not the relocated id 0x41", bank);
    ab_j_set(rep, "messages", m);
    twm w;
    world_models(c, lv, 1, 1, s, subdir, &w);
    if (relocated(c, lv, 0x43) != w.table)
        ab_fail(c, "*D_0028A59C = %#x is not the relocated id 0x43", w.table);
    ab_j_set(rep, "world_models", wm_report(c, &w, 1));

    ab_buf sp;
    spawn_blob(c, &sp);
    uint32_t table, entries;
    uint32_t count = spawn_rows(c, ov, t->area, t->sub, &table, &entries);
    if (entries != t->spawn_entries || count != t->spawn_count)
        ab_fail(c, "%s sub-%d spawn rows %#x x%u, not the pinned ones", t->name, t->sub, entries, count);
    const uint8_t *blob = rd(c, ov, entries, 0x30 * count);
    spawn_carries(c, &sp, blob, entries, 0x30 * count, ab_fmt(c, "%s sub-0", t->name));
    emit_buf(s, ab_fmt(c, "%sspawn_table.emsp", side), &sp);
    ab_json *spj = ab_j_obj(c);
    ab_j_set(spj, "table", hx(c, table));
    ab_j_set(spj, "entries", hx(c, entries));
    ab_j_set(spj, "records", ab_j_int(c, count));
    ab_j_set(spj, "record_words_1c", record_words(c, blob, count));
    ab_j_set(spj, "captures", ab_j_arr(c));
    ab_j_set(spj, "equals_assets_spawn", ab_j_bool(c, equals_assets_spawn(c, &sp)));
    ab_j_set(spj, "sha256", ab_j_str(c, sha(c, sp.p, sp.n)));
    ab_j_set(rep, "spawn", spj);

    tdoors d;
    doors_core(c, ov, t->area, &r, &d);
    if (d.row != t->door_row)
        ab_fail(c, "door row %#x, not %#x", d.row, t->door_row);
    ab_buf db;
    doors_blob(c, &d, &db);
    emit_buf(s, ab_fmt(c, "%sdoor_destinations.emsp", side), &db);
    ab_j_set(rep, "doors", doors_json(c, &d, doors_used(c, ov, &r, &d, t->doors, t->ndoors)));

    uint32_t slo, shi;
    int distinct = chain_records(c, ov, t->scripts, t->nscripts, &slo, &shi);
    ab_j_set(rep, "scripts", scripts_export(c, ov, slo, shi, t->scripts, t->nscripts, distinct, s,
                                            ab_fmt(c, "%sscripts.emsc", side)));
    const char *osha;
    ab_json *od = overlay_data_export(c, ov, olo, ohi, s, ab_fmt(c, "%soverlay_data.emsc", side), &osha);
    ab_json *wr = ab_j_arr(c);
    for (int i = 0; i < t->nwriters; i++)
        ab_j_push(wr, ab_j_push(ab_j_push(ab_j_push(ab_j_arr(c), hx(c, t->writers[i][0])), hx(c, t->writers[i][1])),
                                hx(c, t->writers[i][2])));
    ab_j_set(od, "writers", wr);
    ab_j_set(od, "sha256", ab_j_str(c, osha));
    ab_j_set(rep, "overlay_data", od);
    ab_j_set(rep, "captures", ab_j_arr(c));
    /* the capture folders that end in another area: a player's machine has none */
    ab_j_set(rep, "excluded_captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ram_source(c, lv));
    emit_json(s, ab_fmt(c, "%stables.json", side), rep);
    return rep;
}

/* export_area13_tables' pins */
static const uint32_t A13_GROUPS[][2] = {{0x829D00, 29}, {0x82A230, 2}};
static const uint32_t A13_SCRIPTS[] = {0x82A360, 0x82A620, 0x82A770, 0x82AB70, 0x82ADF0, 0x82B090, 0x82B2D0,
                                       0x82B3D0, 0x82B810, 0x82BC90, 0x82BD10, 0x82BDD0, 0x82BE90, 0x82C110,
                                       0x82C510, 0x82CA50, 0x82CE10, 0x82CFD0};
static const uint32_t A13_WRITERS[][3] = {{0x82CA00, 0x82CA18, 0x826850}, {0x82CAB0, 0x82CB0C, 0x826850}};
static const uint32_t A19_GROUPS[][2] = {{0x829E00, 43}, {0x82A590, 1}};
static const uint32_t A19_SCRIPTS[] = {0x82AD50, 0x82B6E0, 0x82BA00, 0x82BD90, 0x82C410, 0x82C4D0, 0x82C690,
                                       0x82C6E0, 0x82CA20, 0x82CC70, 0x82CFF0, 0x82D290, 0x82D590, 0x82D990,
                                       0x82DA10, 0x82DD10, 0x82E090, 0x82F690};
static const uint32_t A19_WRITERS[][3] = {{0x82B234, 0x82B238, 0x824690}};

static ttarget target13(const char *profile)
{
    return (ttarget){"area13", 0x0D, 0, profile, &AREA13, 0x82D570, A13_GROUPS, N(A13_GROUPS), A13_SCRIPTS,
                     N(A13_SCRIPTS), 0x24C910, 11, 0x24E0A0, A13_WRITERS, N(A13_WRITERS), DOORS13, N(DOORS13)};
}

static ttarget target19(const char *profile)
{
    return (ttarget){"area19", 0x13, 0, profile, &AREA19, 0x82E3D0, A19_GROUPS, N(A19_GROUPS), A19_SCRIPTS,
                     N(A19_SCRIPTS), 0x24CF10, 14, 0x24E0F0, A19_WRITERS, N(A19_WRITERS), DOORS13, N(DOORS13)};
}

void step_area13_tables(ab_ctx *c)
{
    tsink s = {c, 0, NULL, 0, 0};
    ab_level lv;
    ttarget a = target13("13"), b = target19("19");
    export_target(c, &a, &s, "area13/", "area13/sub0/", &lv);
    export_target(c, &b, &s, "area13/area19/", "area13/area19/sub0/", &lv);
}

void step_area19_tables(ab_ctx *c)
{
    tsink s = {c, 0, NULL, 0, 0};
    ab_level lv;
    ttarget t = target19("19");
    export_target(c, &t, &s, "area19/", "area19/sub0/", &lv);
}

/* ---- the scratch-tree steps ------------------------------------------------------------------- */

/* export_area03x_common.KEYS */
static const uint32_t A03_SCRIPTS[] = {0x827170, 0x827630, 0x8282D0, 0x828BD0, 0x828CD0};
static const uint32_t K031_GROUPS[][2] = {{0x826BC0, 23}};
static const uint32_t K032_GROUPS[][2] = {{0x8270F0, 1}};
static const uint32_t K041_GROUPS[][2] = {{0x826DE0, 24}};

static void tree_03x(ab_ctx *c, tsink *s)
{
    const ttarget k[3] = {
        {"area03", 3, 1, "03x", &AREA03, 0x827B60, K031_GROUPS, 1, A03_SCRIPTS, N(A03_SCRIPTS), 0x24BA10, 8,
         0x24DFD0, NULL, 0, DOORS15, N(DOORS15)},
        {"area03", 3, 2, "03x", &AREA03, 0x828090, K032_GROUPS, 1, A03_SCRIPTS, N(A03_SCRIPTS), 0x24BB90, 2,
         0x24DFD0, NULL, 0, DOORS15, N(DOORS15)},
        {"area04", 4, 1, "04x", &AREA04, 0x82AF70, K041_GROUPS, 1, A04_SCRIPTS, N(A04_SCRIPTS), 0x24BE60, 13,
         0x24E000, NULL, 0, DOORS15, N(DOORS15)},
    };
    static const char *const key[3] = {"03_1", "03_2", "04_1"};
    for (int i = 0; i < 3; i++) {
        ab_level lv;
        export_target(c, &k[i], s, ab_fmt(c, "%s/", key[i]), ab_fmt(c, "%s/sub%d/", key[i], k[i].sub), &lv);
    }
}

static void tree_13x(ab_ctx *c, tsink *s)
{
    ab_level lv;
    ttarget t = target13("13x");
    export_target(c, &t, s, "", "sub0/", &lv);
}

/* export_area15_common.SUBS */
static const uint32_t A15_SCRIPTS[] = {0x826E70, 0x827130, 0x827400, 0x8277C0, 0x827D70, 0x8281F0, 0x828670,
                                       0x8287B0, 0x828900, 0x828A40, 0x828CA0, 0x828FA0, 0x8290E0, 0x829330,
                                       0x8296F0};
static const uint32_t A15S0_GROUPS[][2] = {{0x826980, 6}};
static const uint32_t A15S1_GROUPS[][2] = {{0x826AC0, 11}};

static void tree_15(ab_ctx *c, tsink *s)
{
    const ttarget k[2] = {
        {"area15", 0x0F, 0, "15", &AREA15, 0x829800, A15S0_GROUPS, 1, A15_SCRIPTS, N(A15_SCRIPTS), 0x24CB80, 3,
         0x24E0B8, NULL, 0, DOORS15, N(DOORS15)},
        {"area15", 0x0F, 1, "15", &AREA15, 0x829C90, A15S1_GROUPS, 1, A15_SCRIPTS, N(A15_SCRIPTS), 0x24CC10, 1,
         0x24E0B8, NULL, 0, DOORS15, N(DOORS15)},
    };
    for (int i = 0; i < 2; i++) {
        ab_level lv;
        export_target(c, &k[i], s, ab_fmt(c, "part%d/", i), ab_fmt(c, "part%d/sub%d/", i, i), &lv);
    }
}

/* export_area19x_tables.export_creature: the resident bytes of ids 0x70 / 0x71 (001B10B0's model and
   second word for 0012E3A0), from the load map's top list */
static void creature(ab_ctx *c, tsink *s, const ab_level *lv)
{
    ab_view sec = ab_index_descriptor(c, lv->area + 4);
    const uint8_t *top = sec.p;
    tent *e;
    int n = desc_files(c, top, 0x100, &e);
    uint32_t length = ab_rd_u32(top + 8) - ab_rd_u32(top + 0x14), base = ab_level_u32(lv, 0x28A73Cu);
    ab_json *rep = ab_j_obj(c), *ids = ab_j_obj(c);
    ab_j_set(rep, "behaviour", hx(c, 0x12E3A0));
    ab_j_set(rep, "binding", ab_j_str(c, "001B10B0(self, 0x70, 0x71) from 0012E560 (+0x0D bits 0x81)"));
    ab_j_set(rep, "ids", ids);
    ab_j_set(rep, "captures", ab_j_arr(c));
    ab_j_set(rep, "nodes", ab_j_obj(c));
    for (uint32_t ident = 0x70; ident <= 0x71; ident++) {
        int k = -1;
        for (int i = 0; i < n; i++)
            if (e[i].id == ident)
                k = i;
        if (k < 0)
            ab_fail(c, "the top list names no id %#x", ident);
        uint32_t address = base + e[k].off, size = (k + 1 < n ? e[k + 1].off : length) - e[k].off;
        ab_view data = ab_level_read(c, lv, address, size);
        ab_json *row = ab_j_obj(c);
        ab_j_set(row, "address", hx(c, address));
        ab_j_set(row, "bytes", ab_j_int(c, size));
        ab_j_set(row, "sha256", ab_j_str(c, sha(c, data.p, data.n)));
        ab_j_set(row, "source", ab_j_str(c, ab_area_label_of(c, lv, address)));
        if (ident == 0x70) {
            size_t nbytes;
            uint32_t blocks = ab_model_record(c, data, 0, (int)ident, &nbytes);
            if (nbytes > size)
                ab_fail(c, "id %#x: the model (%zu bytes) overruns the id (%u)", ident, nbytes, size);
            ab_json *md = ab_j_obj(c);
            ab_j_set(md, "blocks", ab_j_int(c, blocks));
            ab_j_set(md, "qwc", ab_j_int(c, ab_u32(c, data, 4)));
            ab_j_set(md, "bones", ab_j_int(c, ab_u32(c, data, 8)));
            ab_j_set(md, "skeleton", hx(c, ab_u32(c, data, 12)));
            ab_j_set(md, "bytes", ab_j_int(c, (int64_t)nbytes));
            ab_j_set(md, "radius_bits", hx(c, ab_u32(c, data, 0x20)));
            ab_j_set(row, "model", md);
        }
        ab_buf b;
        emsc(&b, c, address, data.p, data.n);
        emit_buf(s, ab_fmt(c, "sub0/creature/id%02x.emsc", ident), &b);
        ab_j_set(ids, ab_fmt(c, "0x%02x", ident), row);
    }
    emit_json(s, "sub0/creature/creature.json", rep);
}

static void tree_19x(ab_ctx *c, tsink *s)
{
    ab_level lv;
    ttarget t = target19("19x");
    export_target(c, &t, s, "", "sub0/", &lv);
    creature(c, s, &lv);
}

/* export_area19s1_common: AREA19 sub 1 and the fire [39]'s writer window */
static const uint32_t A19S1_GROUPS[][2] = {{0x82A5F0, 21}};
static const uint32_t A19S1_WRITERS[][3] = {{0x82B000, 0x82B0F0, 0x823D10}};

static void tree_19s1(ab_ctx *c, tsink *s)
{
    ab_level lv;
    ttarget t = target19("19s1");
    t.sub = 1;
    t.placements = 0x82ED60;
    t.groups = A19S1_GROUPS;
    t.ngroups = N(A19S1_GROUPS);
    t.spawn_entries = 0x24D1B0;
    t.spawn_count = 9;
    t.writers = A19S1_WRITERS;
    t.nwriters = N(A19S1_WRITERS);
    export_target(c, &t, s, "", "sub1/", &lv);
}

static const struct { const char *step; void (*fn)(ab_ctx *, tsink *); } TREES[] = {
    {"area03x_tables", tree_03x}, {"area13x_tables", tree_13x}, {"area15_tables", tree_15},
    {"area19x_tables", tree_19x}, {"area19s1_tables", tree_19s1},
};

int ab_tables_tree(ab_ctx *c, const char *step, ab_tfile **files)
{
    for (int i = 0; i < N(TREES); i++)
        if (!strcmp(TREES[i].step, step)) {
            tsink s = {c, 1, NULL, 0, 0};
            TREES[i].fn(c, &s);
            *files = s.f;
            return s.n;
        }
    ab_fail(c, "no table tree for step %s", step);
}

/* The scratch-tree steps compute their tree (every check the Python makes on the disc path) and keep
   nothing: the files live under the port's build/, outside the output folder (ab_tables.h). */
void step_tables_tree(ab_ctx *c)
{
    ab_tfile *f;
    ab_tables_tree(c, ab_step_name(c), &f);
}

/* check:tables - checks/tables.json: {"<step>/<tree path>": SHA-256} of every scratch tree, compared
   by tools/assetbuild/check_foundations.py with the Python exporters' trees */
void check_tables(ab_ctx *c)
{
    ab_json *j = ab_j_obj(c);
    for (int i = 0; i < N(TREES); i++) {
        ab_tfile *f;
        int n = ab_tables_tree(c, TREES[i].step, &f);
        for (int k = 0; k < n; k++)
            ab_j_set(j, ab_fmt(c, "%s/%s", TREES[i].step, f[k].rel), ab_j_str(c, sha(c, f[k].data.p, f[k].data.n)));
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, j, 1, 1);
    ab_puts(&b, "\n");
    ab_write_buf(c, "checks/tables.json", &b);
}
