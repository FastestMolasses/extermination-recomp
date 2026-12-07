/* Steps that copy original tables out of the pinned boot ELF (each names its Python exporter):
 * box_tables, pad_tables, aim_fire_tables, door_program, script_walk_clips, collision_contact,
 * credits, spawn_table, camera_tables. */
#include "../ab.h"
#include "../ab_audio.h"
#include "../ab_restab.h"

/* an EMRG file: "EMRG", version 1, base, size, then the bytes [base, end) */
static void emrg(ab_ctx *c, const char *out, uint32_t base, uint32_t end)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMRG", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, base);
    ab_put_u32(&b, end - base);
    ab_put(&b, ab_elf_va(c, base, end - base), end - base);
    ab_write_buf(c, out, &b);
}

/* tools/export_box_tables.py: D_002468B0 (7 x 0x30) .. D_00246A10 + 0x10 */
void step_box_tables(ab_ctx *c) { emrg(c, "scene_snow/box_tables.emrg", 0x2468B0, 0x246A20); }

/* tools/export_pad_tables.py: D_0024D6F0, 16 records x 4 bytes */
void step_pad_tables(ab_ctx *c) { emrg(c, "pad_rumble.emrg", 0x24D6F0, 0x24D730); }

/* tools/export_collision_contact.py: D_00275490 (two floats) and D_0024A740 / D_0024A780 */
void step_collision_contact(ab_ctx *c)
{
    emrg(c, "collision_contact.emrg", 0x275490, 0x275498);
    emrg(c, "collision_knockback.emrg", 0x24A740, 0x24AB80);
}

/* tools/export_aim_fire_tables.py */
void step_aim_fire_tables(ab_ctx *c)
{
    static const uint32_t spans[5][2] = { { 0x248680, 0x680 }, { 0x2533D0, 0xC0 }, { 0x253720, 0x20 },
                                          { 0x266930, 0x1B0 }, { 0x2754E8, 0xC } };
    const uint32_t BASE = 0x248680, SIZE = 0x680;
    static const uint32_t banks[2] = { 0x248B70, 0x248C50 };
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 6; i++) {
            uint32_t row = ab_elf_u32(c, banks[k] + 4 * (uint32_t)i);
            if (!(BASE <= row && row <= BASE + SIZE - 18))
                ab_fail(c, "Clip row leaves export span");
        }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMAF", 4);
    ab_put_u32(&b, 4);
    for (int i = 0; i < 5; i++) {
        ab_put_u32(&b, spans[i][0]);
        ab_put_u32(&b, spans[i][1]);
    }
    for (int i = 0; i < 5; i++)
        ab_put(&b, ab_elf_va(c, spans[i][0], spans[i][1]), spans[i][1]);
    ab_write_buf(c, "aim_fire_tables.emaf", &b);
}

/* tools/export_door_program.py: the 15 door script records, unmodified */
void step_door_program(ab_ctx *c)
{
    const uint32_t base = 0x24dbc0, size = 0x3c0, entry = 0x24de40;
    static const uint32_t expect[15] = { 0x80000007, 10, 11, 0x80000002, 10, 11, 2, 23, 9, 0x8000000b,
                                         7, 0x4000000d, 7, 9, 0x40000002 };
    const uint8_t *records = ab_elf_va(c, base, size);
    for (int i = 0; i < 15; i++)
        if (ab_rd_u32(records + 64 * i) != expect[i])
            ab_fail(c, "door record %d is not the expected command", i);
    if (ab_rd_u32(records + (0x24de84 - base)) != 0x24dc00)
        ab_fail(c, "door program entry pointer mismatch");
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMSC", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, base);
    ab_put_u32(&b, entry);
    ab_put_u32(&b, size);
    ab_put(&b, records, size);
    ab_write_buf(c, "scene_snow/door_original/program.emsc", &b);
}

/* tools/export_script_walk_clips.py: D_0024D8F0[0..8] */
void step_script_walk_clips(ab_ctx *c)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMWC", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, 0x24D8F0);
    ab_put_u32(&b, 9);
    ab_put(&b, ab_elf_va(c, 0x24D8F0, 18), 18);
    ab_write_buf(c, "script_walk_clips.emwc", &b);
}

/* tools/export_credits.py: the credit rows to the kind-4 row and the window of their texts */
void step_credits(ab_ctx *c)
{
    const uint32_t TABLE = 0x268B40;
    uint32_t rows = 0, texts[1024], nt = 0;
    for (;;) {
        int32_t kind = (int32_t)ab_elf_u32(c, TABLE + 8 * rows);
        uint32_t text = ab_elf_u32(c, TABLE + 8 * rows + 4);
        rows++;
        if (kind == 4)
            break;
        if (kind >= 1 && kind <= 3) {
            if (nt == 1024)
                ab_fail(c, "too many credit texts");
            texts[nt++] = text;
        }
    }
    if (!nt)
        ab_fail(c, "no credit texts");
    uint32_t lo = texts[0], end = texts[0];
    for (uint32_t i = 0; i < nt; i++) {
        if (texts[i] < lo) lo = texts[i];
        if (texts[i] > end) end = texts[i];
    }
    const uint8_t *w = ab_elf_va(c, end, 0x400);
    const uint8_t *z = memchr(w, 0, 0x400);
    if (!z)
        ab_fail(c, "the last credit text has no end");
    uint32_t hi = end + (uint32_t)(z - w) + 1;
    for (uint32_t i = 0; i < nt; i++)
        if (!memchr(ab_elf_va(c, texts[i], hi - texts[i]), 0, hi - texts[i]))
            ab_fail(c, "text 0x%x has no NUL inside the window", texts[i]);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMCR", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, 2);
    ab_put_u32(&b, TABLE);
    ab_put_u32(&b, 8 * rows);
    ab_put(&b, ab_elf_va(c, TABLE, 8 * rows), 8 * rows);
    ab_put_u32(&b, lo);
    ab_put_u32(&b, hi - lo);
    ab_put(&b, ab_elf_va(c, lo, hi - lo), hi - lo);
    ab_write_buf(c, "credits/credits.emcr", &b);
}

/* ---- tools/export_spawn_table.py -------------------------------------------------------------- */

#include "spawn.h"

static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

static int cmp_range(const void *a, const void *b)
{
    const range_t *x = a, *y = b;
    if (x->addr != y->addr)
        return x->addr < y->addr ? -1 : 1;
    return x->size < y->size ? -1 : x->size > y->size;
}

void spawn_walk(ab_ctx *c, spawn_t *s)
{
    memset(s, 0, sizeof *s);
    /* the Python reads only inside the load segment's file part */
    if (ab_elf_u32(c, D_0024D650 + 4 * AREAS) != 0)
        ab_fail(c, "D_0024D650[0x17] is not the zero word the export stops at");
    range_t ranges[256];
    int nr = 0;
    uint32_t tables[AREAS];
    int ntables = 0;
    uint32_t all[AREAS * ROOM_WORDS];
    int nall = 0;
    ranges[nr].addr = D_0024D650;
    ranges[nr++].size = 4 * AREAS;
    for (int area = 0; area < AREAS; area++) {
        uint32_t table = ab_elf_u32(c, D_0024D650 + 4 * (uint32_t)area);
        if (!table)
            continue;
        int n = 0;
        while (n < ROOM_WORDS) {
            uint32_t entries = ab_elf_u32(c, table + 4 * (uint32_t)n);
            if (!entries)
                break;
            s->rooms[area][n++] = entries;
        }
        s->nrooms[area] = n;
        s->have[area] = 1;
        s->table[area] = table;
        tables[ntables++] = table;
        ranges[nr].addr = table;
        ranges[nr++].size = 4 * (uint32_t)(n + 1 < ROOM_WORDS ? n + 1 : ROOM_WORDS);
        for (int k = 0; k < n; k++) {
            int dup = 0;
            for (int j = 0; j < nall; j++)
                dup |= all[j] == s->rooms[area][k];
            if (!dup)
                all[nall++] = s->rooms[area][k];
        }
    }
    qsort(tables, (size_t)ntables, sizeof *tables, cmp_u32);
    for (int i = 0; i + 1 < ntables; i++)
        if (tables[i + 1] - tables[i] < 4 * ROOM_WORDS && tables[i + 1] >> 16 == tables[i] >> 16)
            ab_fail(c, "room pointer arrays 0x%x and 0x%x are closer than 0x10", tables[i], tables[i + 1]);
    uint32_t floor = tables[0];
    qsort(all, (size_t)nall, sizeof *all, cmp_u32);
    for (int i = 0; i < nall; i++) {
        uint32_t start = all[i];
        uint32_t end = i + 1 < nall ? all[i + 1] : (floor < D_0024D650 ? floor : D_0024D650);
        if (end <= start || (end - start) % 0x30)
            ab_fail(c, "entry array 0x%x..0x%x is not whole 0x30-byte records", start, end);
        ranges[nr].addr = start;
        ranges[nr++].size = end - start;
    }
    qsort(ranges, (size_t)nr, sizeof *ranges, cmp_range);
    for (int i = 0; i < nr; i++) {
        range_t *m = s->nmerged ? &s->merged[s->nmerged - 1] : NULL;
        if (m && ranges[i].addr < m->addr + m->size)
            ab_fail(c, "overlapping ranges at 0x%x", ranges[i].addr);
        if (m && ranges[i].addr == m->addr + m->size)
            m->size += ranges[i].size;
        else
            s->merged[s->nmerged++] = ranges[i];
    }
    memcpy(s->starts, all, sizeof(uint32_t) * (size_t)nall);
    s->nstarts = nall;
    s->floor = floor;
}

void step_spawn_table(ab_ctx *c)
{
    spawn_t s;
    spawn_walk(c, &s);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMSP", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, (uint32_t)s.nmerged);
    ab_put_u32(&b, 0);
    for (int i = 0; i < s.nmerged; i++) {
        ab_put_u32(&b, s.merged[i].addr);
        ab_put_u32(&b, s.merged[i].size);
    }
    for (int i = 0; i < s.nmerged; i++)
        ab_put(&b, ab_elf_va(c, s.merged[i].addr, s.merged[i].size), s.merged[i].size);
    ab_write_buf(c, "spawn/spawn_table.emsp", &b);
}

/* tools/export_camera_tables.py: D_0024A4B0..D_0024A6F0, and the eye rows D_0024A8D0 up to the
   first spawn entry array, every mode-1 spawn record's row checked inside them */
void step_camera_tables(ab_ctx *c)
{
    const uint32_t EYE_BASE = 0x24A8D0, EYE_ROW = 12;
    emrg(c, "camera_tables.emrg", 0x24A4B0, 0x24A6F0);
    spawn_t s;
    spawn_walk(c, &s);
    uint32_t floor = 0xFFFFFFFF;
    for (int a = 0; a < AREAS; a++)
        if (s.have[a] && s.table[a] < floor)
            floor = s.table[a];
    uint32_t end = s.starts[0];
    if (end <= EYE_BASE || (end - EYE_BASE) % EYE_ROW)
        ab_fail(c, "eye rows 0x%x..0x%x are not whole 12-byte rows", EYE_BASE, end);
    for (int i = 0; i < s.nstarts; i++) {
        uint32_t stop = i + 1 < s.nstarts ? s.starts[i + 1] : floor;
        for (uint32_t at = s.starts[i]; at < stop; at += 0x30) {
            int32_t flags = (int32_t)ab_elf_u32(c, at + 0x10);
            if (flags & 0x80) {
                int32_t row = flags >> 8;   /* 001B05C4: arithmetic shift */
                if (!(row >= 0 && (uint32_t)row < (end - EYE_BASE) / EYE_ROW))
                    ab_fail(c, "record 0x%x indexes eye row %d outside the span", at, row);
            }
        }
    }
    emrg(c, "camera_eye_rows.emrg", EYE_BASE, end);
}

/* tools/export_boot_constants.py, disc-only mode: the committed run list
   tools/boot_constants_runs.json (bytes of [0x23D000, 0x275B00) that every recorded snapshot
   left equal to the ELF) and those runs' ELF bytes */
void step_boot_constants(ab_ctx *c)
{
    const uint32_t LO = 0x23D000, HI = 0x275B00;
    ab_json *t = ab_data_json(c, "tools/boot_constants_runs.json");
    if (ab_j_as_int(ab_j_get(t, "lo")) != LO || ab_j_as_int(ab_j_get(t, "hi")) != HI ||
        ab_j_as_int(ab_j_get(t, "min_run")) != 16)
        ab_fail(c, "boot_constants_runs.json does not match the span");
    ab_json *runs = ab_j_get(t, "runs");
    size_t n = ab_j_len(runs);
    const uint8_t *base = ab_elf_va(c, LO, HI - LO);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMBC", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, (uint32_t)n);
    ab_put_u32(&b, 0);
    for (size_t i = 0; i < n; i++) {
        ab_put_u32(&b, LO + (uint32_t)ab_j_as_int(ab_j_at(ab_j_at(runs, i), 0)));
        ab_put_u32(&b, (uint32_t)ab_j_as_int(ab_j_at(ab_j_at(runs, i), 1)));
    }
    for (size_t i = 0; i < n; i++) {
        uint32_t a = (uint32_t)ab_j_as_int(ab_j_at(ab_j_at(runs, i), 0));
        uint32_t len = (uint32_t)ab_j_as_int(ab_j_at(ab_j_at(runs, i), 1));
        if ((uint64_t)a + len > HI - LO)
            ab_fail(c, "boot constant run outside the span");
        ab_put(&b, base + a, len);
    }
    ab_write_buf(c, "boot_constants.embc", &b);
}

/* the EMST / EMRC / EMAT block files: magic, version 1, count, 0, then per block {address, size,
   file offset, 0} and each block padded to 16 bytes */
typedef struct { uint32_t addr, size; } block_t;
static void block_file(ab_ctx *c, const char *magic, const block_t *bl, int n, const char *out)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, magic, 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, (uint32_t)n);
    ab_put_u32(&b, 0);
    uint32_t at = 0x10 + 0x10 * (uint32_t)n;
    for (int i = 0; i < n; i++) {
        ab_put_u32(&b, bl[i].addr);
        ab_put_u32(&b, bl[i].size);
        ab_put_u32(&b, at);
        ab_put_u32(&b, 0);
        at += (bl[i].size + 15) & ~15u;
    }
    for (int i = 0; i < n; i++) {
        ab_put(&b, ab_elf_va(c, bl[i].addr, bl[i].size), bl[i].size);
        ab_put_zero(&b, (16 - bl[i].size % 16) % 16);
    }
    ab_write_buf(c, out, &b);
}

/* tools/export_sight_tables.py (its capture check runs only where captures exist) */
void step_sight_tables(ab_ctx *c)
{
    static const block_t bl[3] = { { 0x00253240, 0x190 }, { 0x0026E6F0, 0x120 }, { 0x0026A990, 0x150 } };
    block_file(c, "EMST", bl, 3, "sight_tables.emst");
}

/* tools/export_render_context.py (capture checks only where captures exist) */
void step_render_context(ab_ctx *c)
{
    static const block_t main_[6] = { { 0x00241010, 0x8 }, { 0x00250F30, 0x2250 }, { 0x0026E510, 0x10 },
                                      { 0x0026E850, 0x10 }, { 0x0026E880, 0x10 }, { 0x00275670, 0x30 } };
    static const block_t effects[2] = { { 0x00253490, 0xA0 }, { 0x0026E810, 0x40 } };
    static const block_t fade[1] = { { 0x0024A8C0, 0x10 } };
    block_file(c, "EMRC", main_, 6, "render_context.emrc");
    block_file(c, "EMRC", effects, 2, "render_context_effects.emrc");
    block_file(c, "EMRC", fade, 1, "render_context_fade.emrc");
}

/* tools/export_area_title.py: the per-area title counts, the title and band tables, the strings
   they point at, and the style block */
void step_area_title(ab_ctx *c)
{
    const uint32_t COUNTS = 0x0024A850, TITLES = 0x002671C0, BANDS = 0x0026726C, STYLE = 0x00265520;
    const int N_AREAS = 23, BAND_COUNT = 6;
    uint32_t titles = 0;
    for (int i = 0; i < N_AREAS; i++) {
        int16_t n = (int16_t)ab_elf_u16(c, COUNTS + 2 * (uint32_t)i);
        titles += n ? (uint32_t)n : 1;
    }
    if (BANDS < TITLES + 4 * titles)
        ab_fail(c, "the band table overlaps the title table");
    uint32_t lo = 0xFFFFFFFF, hi = 0;
    for (uint32_t i = 0; i < titles + (uint32_t)BAND_COUNT; i++) {
        uint32_t p = i < titles ? ab_elf_u32(c, TITLES + 4 * i) : ab_elf_u32(c, BANDS + 4 * (i - titles));
        if (!p)
            continue;
        if (p < lo) lo = p;
        /* string_end: the first NUL at or after p, within the ELF file */
        ab_view e = ab_elf(c);
        size_t o = p - 0x100000 + 0x300;
        const uint8_t *z = o < e.n ? memchr(e.p + o, 0, e.n - o) : NULL;
        if (!z)
            ab_fail(c, "title string 0x%x has no end", p);
        uint32_t end = p + (uint32_t)(z - (e.p + o)) + 1;
        if (end > hi) hi = end;
    }
    block_t bl[4] = { { COUNTS, 2 * (uint32_t)N_AREAS }, { TITLES, BANDS + 4 * (uint32_t)BAND_COUNT - TITLES },
                      { lo, hi - lo }, { STYLE, 8 } };
    block_file(c, "EMAT", bl, 4, "area_title.emat");
}

/* player_tables (tools/export_player_tables.py): the player clip table 0x248C90 (459 rows of 12
 * bytes, a zero row after it): its +8 rate column from row -1 (the skip landing reads the row
 * before the table) as EMCR v2, its +0 column as EMCH, and the locomotion span
 * 0x248740..0x248ACC as EMRG. The build/ report is not an asset. */
void step_player_tables(ab_ctx *c)
{
    const uint32_t table = 0x248C90, stride = 12, rows = 459;
    const int first = -1;
    ab_view bank = ab_extract(c, "chunk28/f01_id3c.bin");
    if (ab_u32(c, bank, 0) != rows)
        ab_fail(c, "the player clip bank holds %u clips, not %u", ab_u32(c, bank, 0), rows);
    const uint8_t *term = ab_elf_va(c, table + stride * rows, stride);
    for (uint32_t i = 0; i < stride; i++)
        if (term[i])
            ab_fail(c, "the row after the table is not the zero row");
    ab_buf r;
    ab_buf_init(&r, c);
    ab_put(&r, "EMCR", 4);
    ab_put_u32(&r, 2);
    ab_put_i32(&r, first);
    ab_put_u32(&r, (uint32_t)((int)rows - first));
    for (int row = first; row < (int)rows; row++)
        ab_put(&r, ab_elf_va(c, (uint32_t)((int)table + (int)stride * row + 8), 4), 4);
    ab_write_buf(c, "player_clip_rates.emcr", &r);
    ab_buf h;
    ab_buf_init(&h, c);
    ab_put(&h, "EMCH", 4);
    ab_put_u32(&h, 1);
    ab_put_u32(&h, rows);
    for (uint32_t row = 0; row < rows; row++)
        ab_put(&h, ab_elf_va(c, table + stride * row, 2), 2);
    ab_write_buf(c, "player_clip_row0.emch", &h);
    const uint32_t base = 0x248740, end = 0x248ACC, ptrs = 0x248AB0;
    for (uint32_t i = 0; i < 7; i++) {
        uint32_t p = ab_elf_u32(c, ptrs + 4 * i);
        if (!(base <= p && p < ptrs))
            ab_fail(c, "D_00248AB0 row pointer 0x%x lies outside the span", p);
    }
    emrg(c, "player_loco_tables.emrg", base, end);
}

/* player_hull (tools/export_player_hull.py): the player hull chain chunk27/f03_id3a.bin (0x800
 * bytes) at the address the disc resource table gives slot 0x3A (asserted 0xD1B9C0). The AREA00
 * RAM checks run only where those captures exist. */
void step_player_hull(ab_ctx *c)
{
    const uint32_t address = 0x00D1B9C0, size = 0x800;
    ab_view d = ab_extract(c, "chunk27/f03_id3a.bin");
    if (d.n != size)
        ab_fail(c, "chunk27/f03_id3a.bin: %zu bytes, expected %u", d.n, size);
    uint32_t count = ab_rd_u32(d.p);
    if (!(count > 0 && count < 64))
        ab_fail(c, "implausible chain count %u", count);
    ab_restab t;
    ab_restab_build(c, &t, 11, 0, -1);
    if (t.words[0x3A] != address)
        ab_fail(c, "the disc resource table says 0x%x, not 0x%x", t.words[0x3A], address);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMOM", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, address);
    ab_put_u32(&b, size);
    ab_put_zero(&b, 16);
    ab_put(&b, d.p, d.n);
    ab_write_buf(c, "player_hull.emom", &b);
}
