/* ab_level.c - see ab_level.h. */
#include "ab_level.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_SIZE 0x2000000u
#define CURSOR_TOP 0x28A73Cu
#define CURSOR_NESTED 0x28A740u

static const int S0[] = {0}, S1[] = {1}, S2[] = {2}, S01[] = {0, 1}, S12[] = {1, 2}, S023[] = {0, 2, 3};
static const struct { const char *name; const int *subs; int n; } PROFILES[] = {
    {"00", S01, 2}, {"01", S0, 1}, {"02", S01, 2}, {"03", S0, 1}, {"07", S023, 3}, {"08", S023, 3},
    {"04", S0, 1}, {"06", S0, 1}, {"13", S0, 1}, {"13x", S0, 1}, {"15", S01, 2}, {"19", S0, 1},
    {"19x", S0, 1}, {"19s1", S1, 1}, {"22", S0, 1}, {"03x", S12, 2}, {"04x", S1, 1}, {"00s2", S2, 1},
    {"06s1", S1, 1}, {"01s1", S1, 1}, {"02s2", S2, 1}, {"14", S0, 1}, {"17", S0, 1}, {"16", S01, 2},
    {"20", S0, 1}, {"21", S0, 1}, {"18", S0, 1},
};

int ab_level_subs(const char *profile, const int **subs)
{
    for (size_t i = 0; i < sizeof PROFILES / sizeof PROFILES[0]; i++)
        if (!strcmp(PROFILES[i].name, profile)) {
            *subs = PROFILES[i].subs;
            return PROFILES[i].n;
        }
    return 0;
}

const char *ab_level_outdir(ab_ctx *c, const char *profile, int sub)
{
    if (!strcmp(profile, "03x") || !strcmp(profile, "04x"))   /* export_area03x_split.py places them */
        return ab_fmt(c, "../build/area03x/assets/tree/%.2s_%d/sub%d", profile, sub, sub);
    if (!strcmp(profile, "00s2") || !strcmp(profile, "06s1") || !strcmp(profile, "01s1") || !strcmp(profile, "02s2"))
        return ab_fmt(c, "levels/%.2s/sub%d", profile, sub);
    return ab_fmt(c, "levels/%s/sub%d", profile, sub);
}

/* ---- descriptors ---- */

typedef struct { uint32_t id, off; } fentry;
typedef struct { const char *file; uint32_t off, size; } fsrc;

static uint32_t du32(const uint8_t *d, uint32_t at) { return ab_rd_u32(d + at); }
static uint16_t du16(const uint8_t *d, uint32_t at) { return ab_rd_u16(d + at); }

/* export_area01_common._files over the entries after the section table */
static int files_of(ab_ctx *c, const uint8_t *d, uint32_t room, fentry **out)
{
    uint32_t first = du16(d, 0x0C), count = du16(d, 0x0E), n = du32(d, 0x1C), at = 0x20 + 8 * (first + count);
    if (at + 4 * (size_t)n > room)
        ab_fail(c, "descriptor file list runs past its block");
    fentry *e = ab_alloc(c, sizeof(fentry) * ((size_t)n + 1));
    for (uint32_t i = 0; i < n; i++) {
        uint32_t w = du32(d, at + 4 * i);
        e[i] = (fentry){w >> 24, w & 0xFFFFFF};
    }
    *out = e;
    return (int)n;
}

/* export_area01_common._extract_files: fII_idXX.bin per entry, spanning to the next entry */
static fsrc *extract_files(ab_ctx *c, const char *chunk, const fentry *e, int n, uint32_t block_size)
{
    fsrc *s = ab_alloc(c, sizeof(fsrc) * ((size_t)n + 1));
    for (int i = 0; i < n; i++) {
        uint32_t end = i + 1 < n ? e[i + 1].off : block_size;
        const char *name = ab_fmt(c, "%s/f%02d_id%02x.bin", chunk, i, e[i].id);
        if (!ab_extract_has(c, name))
            ab_fail(c, "extract/%s: missing (the descriptor names file %d id %#x)", name, i, e[i].id);
        if (ab_extract(c, name).n < (size_t)(end - e[i].off))
            ab_fail(c, "extract/%s: shorter than its descriptor span %#x", name, end - e[i].off);
        s[i] = (fsrc){name, e[i].off, end - e[i].off};
    }
    return s;
}

typedef struct { ab_ctx *c; ab_lrow *r; int n, cap; } rowbuf;

static void row(rowbuf *b, uint32_t addr, const char *file, uint32_t foff, uint32_t size, const char *label)
{
    if (b->n == b->cap) {
        b->cap = b->cap ? b->cap * 2 : 64;
        b->r = ab_realloc(b->c, b->r, sizeof(ab_lrow) * (size_t)b->cap);
    }
    b->r[b->n++] = (ab_lrow){addr, size, foff, file, label};
}

static const char *base_name(const char *p)
{
    const char *s = strrchr(p, '/');
    return s ? s + 1 : p;
}

/* export_area01_common.build_load_map */
static void build_block(ab_ctx *c, ab_level *lv, const uint8_t *top, const uint8_t *nested, rowbuf *b)
{
    const char *chunk = ab_fmt(c, "chunk%02d", lv->area + 4);
    if (du32(top, 0x18) <= (uint32_t)lv->sub)
        ab_fail(c, "sub %d outside the nested count", lv->sub);
    if (du32(top, 0x14) != 0 || du16(top, 0x0E) != 0)
        ab_fail(c, "top descriptor carries upload sections; not modelled");
    fentry *e;
    int n = files_of(c, top, 0x100, &e);
    fsrc *s = extract_files(c, chunk, e, n, du32(top, 8));
    uint32_t base = ab_level_u32(lv, CURSOR_TOP);
    for (int i = 0; i < n; i++)
        row(b, base + s[i].off, s[i].file, 0, s[i].size, ab_fmt(c, "%s/%s", chunk, base_name(s[i].file)));
    const char *nchunk = ab_fmt(c, "%s.n%d", chunk, lv->sub);
    uint32_t resident = du32(nested, 0x14), nsize = du32(nested, 8);
    n = files_of(c, nested, 0x70, &e);
    s = extract_files(c, nchunk, e, n, nsize);
    base = ab_level_u32(lv, CURSOR_NESTED);
    for (int i = 0; i < n; i++) {
        uint32_t lo = s[i].off > resident ? s[i].off : resident, hi = s[i].off + s[i].size;
        if (lo >= hi)
            continue;
        row(b, base + lo - resident, s[i].file, lo - s[i].off, hi - lo,
            ab_fmt(c, "%s/%s", nchunk, base_name(s[i].file)));
    }
}

/* the relocation list must tile the resident region */
static void check_tiles(ab_ctx *c, const fentry *e, int n, uint32_t length, const char *what)
{
    if (!n || e[0].off != 0 || e[n - 1].off >= length)
        ab_fail(c, "the %s relocation list does not tile the resident region", what);
    for (int i = 1; i < n; i++)
        if (e[i].off <= e[i - 1].off)
            ab_fail(c, "the %s relocation list does not tile the resident region", what);
}

/* export_area06_common.build_load_map_ids: the block rows, nested rows split by relocation id */
static void build_ids(ab_ctx *c, ab_level *lv, const uint8_t *top, const uint8_t *nested, rowbuf *b)
{
    rowbuf blk = {c, NULL, 0, 0};
    build_block(c, lv, top, nested, &blk);
    if (du32(top, 0x14) != 0)
        ab_fail(c, "the top block has a resident offset; not modelled");
    fentry *e;
    int n = files_of(c, nested, 0x70, &e);
    uint32_t resident = du32(nested, 0x14), size = du32(nested, 8), length = size - resident;
    uint32_t base = ab_level_u32(lv, CURSOR_NESTED);
    check_tiles(c, e, n, length, "nested");
    const char *nchunk = ab_fmt(c, "chunk%02d.n%d/", lv->area + 4, lv->sub);
    size_t pl = strlen(nchunk);
    uint64_t covered = 0, before = 0;
    for (int r = 0; r < blk.n; r++) {
        ab_lrow *x = &blk.r[r];
        if (strncmp(x->label, nchunk, pl)) {
            row(b, x->addr, x->file, x->foff, x->size, x->label);
            continue;
        }
        before += x->size;
        for (int k = 0; k < n; k++) {
            uint32_t lo = base + e[k].off, hi = base + (k + 1 < n ? e[k + 1].off : length);
            uint32_t a = x->addr > lo ? x->addr : lo, z = x->addr + x->size < hi ? x->addr + x->size : hi;
            if (a < z) {
                row(b, a, x->file, x->foff + a - x->addr, z - a, ab_fmt(c, "%sid%02x", nchunk, e[k].id));
                covered += z - a;
            }
        }
    }
    if (covered != length || before != length)
        ab_fail(c, "the nested rows cover %#llx bytes, not the resident length %#x", (unsigned long long)covered,
                length);
}

/* export_area13_common._resident_rows: one block's resident region at base, by relocation id */
static uint32_t resident_rows(ab_ctx *c, const uint8_t *d, uint32_t room, const char *chunk, uint32_t base,
                              rowbuf *b)
{
    uint32_t resident = du32(d, 0x14), size = du32(d, 8);
    if (du32(d, 0x10) != 0)
        ab_fail(c, "group-B sections in %s; not modelled", chunk);
    fentry *e;
    int n = files_of(c, d, room, &e);
    uint32_t length = size - resident;
    check_tiles(c, e, n, length, chunk);
    fsrc *s = extract_files(c, chunk, e, n, size);
    for (int i = 0; i < n; i++) {
        uint32_t end = i + 1 < n ? e[i + 1].off : length, lo = resident + e[i].off, hi = resident + end;
        for (int k = 0; k < n; k++) {
            uint32_t a = lo > s[k].off ? lo : s[k].off, z = hi < s[k].off + s[k].size ? hi : s[k].off + s[k].size;
            if (a < z)
                row(b, base + a - resident, s[k].file, a - s[k].off, z - a, ab_fmt(c, "%s/id%02x", chunk, e[i].id));
        }
    }
    return length;
}

static int cmp_row(const void *a, const void *b)
{
    const ab_lrow *x = a, *y = b;
    if (x->addr != y->addr)
        return x->addr < y->addr ? -1 : 1;
    return strcmp(x->file, y->file);
}

void ab_level_open(ab_ctx *c, ab_level *lv, const char *profile, int sub)
{
    memset(lv, 0, sizeof *lv);
    const int *subs;
    int ns = ab_level_subs(profile, &subs), ok = 0;
    for (int i = 0; i < ns; i++)
        ok |= subs[i] == sub;
    if (!ok)
        ab_fail(c, "unrecorded profile/subarea %s/%d", profile, sub);
    lv->profile = profile;
    lv->area = atoi(profile);
    lv->sub = sub;
    /* disc_capture.pinned_cursor(area, sub, profile) */
    ab_json *rows = ab_j_get(ab_j_get(ab_data_json(c, "tools/disc_cursors.json"), "areas"),
                             ab_fmt(c, "%02d.%d", lv->area, sub));
    ab_json *pr = rows ? ab_j_get(rows, profile) : NULL;
    if (!pr)
        ab_fail(c, "tools/disc_cursors.json: area %d sub %d has no profile %s", lv->area, sub, profile);
    lv->cursor = (uint32_t)strtoul(ab_j_as_str(ab_j_get(pr, "cursor73c")), NULL, 16);
    ab_restab_build(c, &lv->t, lv->area, sub, lv->cursor);
    lv->ram = ab_disc_capture_memory(c, &lv->t, 0);
    /* the descriptor of INDEX.IDX sector area + 4 */
    ab_view sec = ab_index_descriptor(c, lv->area + 4);
    const uint8_t *top = sec.p;
    if (du32(top, 0) != (uint32_t)lv->area + 4)
        ab_fail(c, "descriptor sector word %u, not %d", du32(top, 0), lv->area + 4);
    if (0x100 + 0x70 * (size_t)(sub + 1) > sec.n)
        ab_fail(c, "nested block %d outside the descriptor", sub);
    const uint8_t *nested = top + 0x100 + 0x70 * sub;
    rowbuf b = {c, NULL, 0, 0};
    const char *chunk = ab_fmt(c, "chunk%02d", lv->area + 4);
    if (!strcmp(profile, "00") || !strcmp(profile, "01") || !strcmp(profile, "02") || !strcmp(profile, "04")) {
        lv->builder = "block";
        build_block(c, lv, top, nested, &b);
    } else if (!strcmp(profile, "06")) {
        lv->builder = "ids";
        build_ids(c, lv, top, nested, &b);
    } else if (du32(top, 0x18)) {
        /* build_load_map_both: the top resident region at D_0028A73C, the nested at D_0028A740 */
        lv->builder = "both";
        if (du32(top, 0x18) <= (uint32_t)sub)
            ab_fail(c, "sub %d outside the nested count %u", sub, du32(top, 0x18));
        uint32_t tbase = ab_level_u32(lv, CURSOR_TOP), nbase = ab_level_u32(lv, CURSOR_NESTED);
        uint32_t tlen = resident_rows(c, top, 0x100, chunk, tbase, &b);
        if (nbase < tbase + tlen)
            ab_fail(c, "D_0028A740 %#x below the top resident end %#x", nbase, tbase + tlen);
        resident_rows(c, nested, 0x70, ab_fmt(c, "%s.n%d", chunk, sub), nbase, &b);
    } else {
        /* build_load_map_flat */
        lv->builder = "flat";
        if (sub != 0)
            ab_fail(c, "D_00810701 = %d with no nested block", sub);
        uint32_t base = ab_level_u32(lv, CURSOR_TOP);
        if (ab_level_u32(lv, CURSOR_NESTED) != base + du32(top, 8) - du32(top, 0x14))
            ab_fail(c, "D_0028A740 %#x != D_0028A73C + %#x", ab_level_u32(lv, CURSOR_NESTED),
                    du32(top, 8) - du32(top, 0x14));
        resident_rows(c, top, 0x100, chunk, base, &b);
    }
    qsort(b.r, (size_t)b.n, sizeof b.r[0], cmp_row);
    lv->rows = b.r;
    lv->nrows = b.n;
}

const ab_lrow *ab_level_locate(const ab_level *lv, uint32_t addr)
{
    for (int i = 0; i < lv->nrows; i++)
        if (lv->rows[i].addr <= addr && addr - lv->rows[i].addr < lv->rows[i].size)
            return &lv->rows[i];
    return NULL;
}

ab_view ab_level_read(ab_ctx *c, const ab_level *lv, uint32_t addr, size_t n)
{
    uint32_t a = addr;
    size_t left = n;
    while (left) {
        const ab_lrow *r = ab_level_locate(lv, a);
        if (!r)
            ab_fail(c, "%#x is not in the %s load map", a, lv->profile);
        size_t take = r->addr + r->size - a;
        if (take > left)
            take = left;
        a += (uint32_t)take;
        left -= take;
    }
    if ((uint64_t)addr + n > RAM_SIZE)
        ab_fail(c, "%#x + %#zx is beyond the EE RAM", addr, n);
    return (ab_view){lv->ram + addr, n};
}

uint32_t ab_level_u32(const ab_level *lv, uint32_t addr) { return ab_rd_u32(lv->ram + addr); }
