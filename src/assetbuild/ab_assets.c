/* ab_assets.c - the static tables of the AREA13 lane's target exporters (ab_assets.h). */
#include "ab_assets.h"
#include "ab_audio.h"
#include "ab_restab.h"
#include "steps/spawn.h"

#define ELF_VADDR 0x100000u
#define ELF_FILESZ 0x175B00u
#define D_0024D7C0 0x24D7C0u
#define D_0024D820 0x24D820u
#define D_0024E140 0x24E140u
#define DEF_SIZE 0x2Cu
#define PL_SIZE 0x28u

ab_json *ab_a13_hex(ab_ctx *c, uint64_t v) { return ab_j_str(c, ab_fmt(c, "0x%llx", (unsigned long long)v)); }

ab_view ab_a13_overlay(ab_ctx *c, const ab_a13_target *t)
{
    const char *rel = ab_fmt(c, "OVERLAY/AREA%02d.BIN", t->area);
    ab_view ov = ab_extract(c, rel);
    if (ov.n != t->ov_size || ov.n < 0x40 || memcmp(ov.p, "MWo3", 4) || ab_rd_u32(ov.p + 4) != t->ov_id ||
        ab_rd_u32(ov.p + 8) != AB_A13_ARENA)
        ab_fail(c, "%s: not the original %s overlay (MWo3 id %u at 0x823500)", rel, t->name, t->ov_id);
    if (strcmp(ab_sha256_hex(c, ov.p, ov.n), t->ov_sha256))     /* the pinned overlay sha256 */
        ab_fail(c, "%s: not the pinned overlay (sha256)", rel);
    return ov;
}

const uint8_t *ab_a13_read(ab_ctx *c, ab_view ov, uint32_t a, uint32_t n)
{
    if (a >= ELF_VADDR && (uint64_t)a + n <= ELF_VADDR + ELF_FILESZ)
        return ab_elf_va(c, a, n);
    if (a >= AB_A13_ARENA && (uint64_t)a + n <= AB_A13_ARENA + ov.n)
        return ov.p + (a - AB_A13_ARENA);
    ab_fail(c, "address 0x%x outside the ELF and the overlay", a);
}

uint32_t ab_a13_u32(ab_ctx *c, ab_view ov, uint32_t a) { return ab_rd_u32(ab_a13_read(c, ov, a, 4)); }

void ab_a13_walk_roster(ab_ctx *c, ab_view ov, int area, int sub, ab_a13_roster *r)
{
    memset(r, 0, sizeof *r);
    uint32_t registry = ab_a13_u32(c, ov, D_0024D820 + 4u * (uint32_t)area);
    if (registry) {                                   /* 001B6910 */
        uint32_t q = ab_a13_u32(c, ov, registry + 4u * (uint32_t)sub);
        if (!q)
            ab_fail(c, "D_0024D820 list pointer is 0");
        for (;;) {
            uint32_t item = ab_a13_u32(c, ov, q);
            if (!item)
                ab_fail(c, "empty first item");
            uint32_t n = 0;
            while ((int16_t)ab_rd_u16(ab_a13_read(c, ov, item + DEF_SIZE * n, 2)) != -1) {
                ab_a13_read(c, ov, item + DEF_SIZE * n, DEF_SIZE);
                if (++n > 0x10000)
                    ab_fail(c, "unterminated deferred group");
            }
            r->gaddr[r->ng] = item;
            r->gcount[r->ng++] = n;
            q += 4;
            if (!ab_a13_u32(c, ov, q))
                break;
            if (r->ng >= 64)
                ab_fail(c, "too many deferred groups");
        }
    }
    uint32_t table = ab_a13_u32(c, ov, D_0024D7C0 + 4u * (uint32_t)area);
    if (table) {                                      /* 001B6990 */
        r->paddr = ab_a13_u32(c, ov, table + 4u * (uint32_t)sub);
        if (!r->paddr)
            ab_fail(c, "placement pointer is 0");
        while ((int16_t)ab_rd_u16(ab_a13_read(c, ov, r->paddr + PL_SIZE * r->np, 2)) != 0xFF) {
            ab_a13_read(c, ov, r->paddr + PL_SIZE * r->np, PL_SIZE);
            if (++r->np > 0x10000)
                ab_fail(c, "unterminated placement table");
        }
        r->placements = r->np ? ab_a13_read(c, ov, r->paddr, PL_SIZE * r->np) : NULL;
    }
}

void ab_a13_encode_roster(ab_ctx *c, ab_view ov, int area, int sub, const ab_a13_roster *r, ab_buf *b)
{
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
        ab_put(b, ab_a13_read(c, ov, r->gaddr[i], DEF_SIZE * r->gcount[i]), DEF_SIZE * r->gcount[i]);
    if (r->np)
        ab_put(b, r->placements, PL_SIZE * r->np);
}

ab_json *ab_a13_roster_json(ab_ctx *c, int sub, const ab_a13_roster *r, const ab_buf *emro)
{
    ab_json *o = ab_j_obj(c), *g = ab_j_arr(c);
    ab_j_set(o, "sub", ab_j_int(c, sub));
    ab_j_set(o, "placement_table", ab_a13_hex(c, r->paddr));
    ab_j_set(o, "placements", ab_j_int(c, r->np));
    for (int i = 0; i < r->ng; i++) {
        ab_json *x = ab_j_obj(c);
        ab_j_set(x, "address", ab_a13_hex(c, r->gaddr[i]));
        ab_j_set(x, "records", ab_j_int(c, r->gcount[i]));
        ab_j_push(g, x);
    }
    ab_j_set(o, "groups", g);
    ab_j_set(o, "captures", ab_j_arr(c));
    ab_j_set(o, "ambiguous_sources", ab_j_arr(c));
    ab_j_set(o, "sha256", ab_j_str(c, ab_sha256_hex(c, emro->p, emro->n)));
    return o;
}

void ab_a13_spawn_rows(ab_ctx *c, ab_view ov, int area, int sub, uint32_t *table, uint32_t *entries, uint32_t *count)
{
    *table = ab_a13_u32(c, ov, D_0024D650 + 4u * (uint32_t)area);
    *entries = ab_a13_u32(c, ov, *table + 4u * (uint32_t)sub);
    uint32_t starts[1 + 0x17 * 5];
    int ns = 0;
    starts[ns++] = D_0024D650;
    for (uint32_t a = 0; a < 0x17; a++) {
        uint32_t tb = ab_a13_u32(c, ov, D_0024D650 + 4 * a);
        if (!tb)
            continue;
        starts[ns++] = tb;
        for (uint32_t k = 0; k < 4 && ab_a13_u32(c, ov, tb + 4 * k); k++)
            starts[ns++] = ab_a13_u32(c, ov, tb + 4 * k);
    }
    uint32_t end = 0xFFFFFFFFu;
    int any = 0;
    for (int i = 0; i < ns; i++)
        if (starts[i] > *entries && starts[i] < end) {
            end = starts[i];
            any = 1;
        }
    if (!any)
        ab_fail(c, "spawn rows 0x%x: no start above them", *entries);
    *count = (end - *entries) / 0x30;
}

ab_json *ab_a13_spawn(ab_ctx *c, ab_view ov, int area, int sub, ab_buf *b)
{
    /* export_spawn_table.build_spawn_table */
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
    uint32_t table, entries, count;
    ab_a13_spawn_rows(c, ov, area, sub, &table, &entries, &count);
    const uint8_t *blob = ab_a13_read(c, ov, entries, 0x30 * count);
    size_t body = 16 + 8 * (size_t)s.nmerged;
    int found = 0;
    for (int i = 0; i < s.nmerged; i++) {
        uint32_t a = s.merged[i].addr, n = s.merged[i].size;
        if (a <= entries && entries + 0x30 * count <= a + n)
            found = !memcmp(b->p + body + (entries - a), blob, 0x30 * count);
        body += n;
    }
    if (!found)
        ab_fail(c, "the spawn rows 0x%x are not in the global spawn export", entries);
    ab_json *o = ab_j_obj(c), *w = ab_j_arr(c);
    ab_j_set(o, "table", ab_a13_hex(c, table));
    ab_j_set(o, "entries", ab_a13_hex(c, entries));
    ab_j_set(o, "records", ab_j_int(c, count));
    for (uint32_t k = 0; k < count; k++)
        ab_j_push(w, ab_a13_hex(c, ab_rd_u32(blob + 0x30 * k + 0x1C)));
    ab_j_set(o, "record_words_1c", w);
    ab_j_set(o, "captures", ab_j_arr(c));
    int eq = 0;
    if (ab_out_exists(c, "spawn/spawn_table.emsp")) {
        ab_view g = ab_read_out(c, "spawn/spawn_table.emsp");
        eq = g.n == b->n && !memcmp(g.p, b->p, b->n);
    }
    ab_j_set(o, "equals_assets_spawn", ab_j_bool(c, eq));
    ab_j_set(o, "sha256", ab_j_str(c, ab_sha256_hex(c, b->p, b->n)));
    return o;
}

static int in_list(uint32_t v, const uint32_t *l, int n)
{
    for (int i = 0; i < n; i++)
        if (l[i] == v)
            return 1;
    return 0;
}

static const uint32_t BOOT_DOORS3[3] = {0x1BC350, 0x1BB860, 0x823580};

ab_json *ab_a13_doors(ab_ctx *c, ab_view ov, int area, const ab_a13_roster *r, ab_buf *b, uint32_t *row_out,
                      uint32_t *bytes_out)
{
    uint32_t rows[0x17];
    for (uint32_t k = 0; k < 0x17; k++)
        rows[k] = ab_a13_u32(c, ov, D_0024E140 + 4 * k);
    uint32_t row = rows[area], end = 0xFFFFFFFFu;
    int above = 0;
    for (int k = 0; k <= 0x17; k++) {
        uint32_t p = k < 0x17 ? rows[k] : D_0024E140;
        if (p > row && p < end) {
            end = p;
            above = 1;
        }
    }
    if (!above) {
        int any = 0, hi = 0;
        for (uint32_t i = 0; i < r->np; i++) {
            const uint8_t *rec = r->placements + PL_SIZE * i;
            if (in_list(ab_rd_u32(rec + 0x24), BOOT_DOORS3, 3)) {
                int id = rec[3] & 0x7F;
                if (!any || id > hi)
                    hi = id;
                any = 1;
            }
        }
        if (!any)
            ab_fail(c, "door row 0x%x: no address above it and no door placement", row);
        end = row + 4u * (uint32_t)(hi + 1);
    }
    const uint8_t *data = ab_a13_read(c, ov, row, end - row);
    ab_json *used = ab_j_arr(c);
    for (uint32_t i = 0; i < r->np; i++) {
        const uint8_t *rec = r->placements + PL_SIZE * i;
        if (!in_list(ab_rd_u32(rec + 0x24), BOOT_DOORS3, 3))
            continue;
        uint32_t door = rec[3] & 0x7F;
        if (4 * door + 4 > end - row)
            ab_fail(c, "placement[%u] door id %u outside the exported row", i, door);
        ab_json *u = ab_j_obj(c), *rr = ab_j_arr(c);
        ab_j_set(u, "placement", ab_j_int(c, i));
        ab_j_set(u, "door_id", ab_j_int(c, door));
        ab_j_set(u, "area_change", ab_j_bool(c, rec[3] & 0x80));
        for (int k = 0; k < 4; k++)
            ab_j_push(rr, ab_j_int(c, data[4 * door + k]));
        ab_j_set(u, "record", rr);
        ab_j_push(used, u);
    }
    const uint8_t *ptrs = ab_a13_read(c, ov, D_0024E140, 4 * 0x17);
    uint32_t a0 = row, n0 = end - row, a1 = D_0024E140, n1 = 4 * 0x17;
    const uint8_t *d0 = data, *d1 = ptrs;
    if (a1 < a0 || (a1 == a0 && memcmp(d1, d0, n1 < n0 ? n1 : n0) < 0)) {
        uint32_t ta = a0, tn = n0;
        const uint8_t *td = d0;
        a0 = a1; n0 = n1; d0 = d1;
        a1 = ta; n1 = tn; d1 = td;
    }
    ab_buf_init(b, c);
    ab_put(b, "EMSP", 4);
    ab_put_u32(b, 1);
    ab_put_u32(b, 2);
    ab_put_u32(b, 0);
    ab_put_u32(b, a0);
    ab_put_u32(b, n0);
    ab_put_u32(b, a1);
    ab_put_u32(b, n1);
    ab_put(b, d0, n0);
    ab_put(b, d1, n1);
    ab_json *o = ab_j_obj(c), *w = ab_j_arr(c), *w0 = ab_j_arr(c), *w1 = ab_j_arr(c);
    ab_j_set(o, "row", ab_a13_hex(c, row));
    ab_j_set(o, "bytes", ab_j_int(c, end - row));
    ab_j_set(o, "records", ab_j_int(c, (end - row) / 4));
    ab_j_set(o, "used", used);
    ab_j_push(w0, ab_a13_hex(c, a0));
    ab_j_push(w0, ab_j_int(c, n0));
    ab_j_push(w1, ab_a13_hex(c, a1));
    ab_j_push(w1, ab_j_int(c, n1));
    ab_j_push(w, w0);
    ab_j_push(w, w1);
    ab_j_set(o, "windows", w);
    ab_j_set(o, "sha256", ab_j_str(c, ab_sha256_hex(c, data, end - row)));
    *row_out = row;
    *bytes_out = end - row;
    return o;
}

ab_json *ab_a13_doors_used(ab_ctx *c, ab_view ov, const ab_a13_roster *r, uint32_t row, uint32_t bytes,
                           const uint32_t *beh, int nbeh)
{
    const uint8_t *data = ab_a13_read(c, ov, row, bytes);
    ab_json *out = ab_j_arr(c);
    for (uint32_t i = 0; i < r->np; i++) {
        const uint8_t *rec = r->placements + PL_SIZE * i;
        uint32_t b = ab_rd_u32(rec + 0x24);
        if (!in_list(b, beh, nbeh))
            continue;
        uint32_t door = rec[3] & 0x7F;
        if (4 * door + 4 > bytes)
            ab_fail(c, "placement[%u] door id %u outside the row", i, door);
        ab_json *u = ab_j_obj(c), *rr = ab_j_arr(c);
        ab_j_set(u, "placement", ab_j_int(c, i));
        ab_j_set(u, "behaviour", ab_a13_hex(c, b));
        ab_j_set(u, "door_id", ab_j_int(c, door));
        ab_j_set(u, "area_change", ab_j_bool(c, rec[3] & 0x80));
        for (int k = 0; k < 4; k++)
            ab_j_push(rr, ab_j_int(c, data[4 * door + k]));
        ab_j_set(u, "record", rr);
        ab_j_push(out, u);
    }
    return out;
}

void ab_a13_data_window(ab_view ov, uint32_t *lo, uint32_t *hi)
{
    uint32_t load = ab_rd_u32(ov.p + 8), size = ab_rd_u32(ov.p + 0x10);
    *lo = load + (uint32_t)ov.n - size;
    *hi = load + (uint32_t)ov.n;
}

int ab_a13_walk_chain(ab_ctx *c, ab_view data, uint32_t base, uint32_t entry, uint32_t *out)
{
    uint32_t pc = entry;
    for (int i = 0; i < 256; i++) {
        if (pc < base || pc >= base + data.n || (pc - base) % 4)
            ab_fail(c, "script 0x%x: record 0x%x leaves the window", entry, pc);
        if (out)
            out[i] = pc;
        uint32_t flags = ab_u32(c, data, pc - base);
        if (flags & 0x80000000u)
            return i + 1;
        pc = flags & 0x40000000u ? ab_u32(c, data, pc - base + 4) : pc + 64;
    }
    ab_fail(c, "script 0x%x: no stop record", entry);
}

static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

int ab_a13_chain_records(ab_ctx *c, ab_view data, uint32_t base, const uint32_t *entries, int n, uint32_t **out)
{
    uint32_t *all = ab_alloc(c, sizeof(uint32_t) * 256 * (size_t)(n + 1));
    int m = 0;
    for (int i = 0; i < n; i++)
        m += ab_a13_walk_chain(c, data, base, entries[i], all + m);
    qsort(all, (size_t)m, sizeof *all, cmp_u32);
    int u = 0;
    for (int i = 0; i < m; i++)
        if (!u || all[u - 1] != all[i])
            all[u++] = all[i];
    *out = all;
    return u;
}

ab_view ab_a13_window(ab_ctx *c, ab_view ov, uint32_t lo, uint32_t hi)
{
    return (ab_view){ab_a13_read(c, ov, lo, hi - lo), hi - lo};
}

void ab_a13_emsc(ab_buf *b, uint32_t base, ab_view data)
{
    ab_put(b, "EMSC", 4);
    ab_put_u32(b, 1);
    ab_put_u32(b, base);
    ab_put_u32(b, base);
    ab_put_u32(b, (uint32_t)data.n);
    ab_put(b, data.p, data.n);
}

ab_view ab_a13_descriptor(ab_ctx *c, int area, int *nested_count)
{
    ab_view d = ab_index_descriptor(c, area + 4);
    if (ab_rd_u32(d.p) != (uint32_t)area + 4)
        ab_fail(c, "INDEX.IDX sector %d: word 0 is not %d", area + 4, area + 4);
    *nested_count = (int)ab_rd_u32(d.p + 0x18);
    return d;
}

ab_view ab_a13_block(ab_ctx *c, ab_view d, int nested, int sub)
{
    if (!nested)
        return ab_sub(c, d, 0, 0x100);
    return ab_sub(c, d, 0x100 + 0x70 * (size_t)sub, 0x70);
}

int ab_a13_block_has_id(ab_ctx *c, ab_view b, int ident)
{
    unsigned first = ab_u16(c, b, 0x0C), count = ab_u16(c, b, 0x0E);
    uint32_t n = ab_u32(c, b, 0x1C);
    size_t at = 0x20 + 8 * (size_t)(first + count);
    for (uint32_t i = 0; i < n; i++)
        if ((int)(ab_u32(c, b, at + 4 * i) >> 24) == ident)
            return 1;
    return 0;
}
