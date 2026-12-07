/* level_shadow_receivers@PROFILE (tools/export_level_shadow_receivers.py --profile P, the disc-only
 * path): per sub, the area's static bank D_0028A5A0 from the disc-built load image (its shadow
 * grid and every object record) and the library's box models 0x14 / 0x15, as the decomp's
 * tools/export_shadow_receivers.py serializes them (EMSR), and the report beside it. */
#include "../ab.h"
#include "../ab_level.h"
#include <stdlib.h>
#include <string.h>

#define STATIC_BANK_PTR 0x28A5A0u
#define BLOCK_QWORDS 0x82u

typedef struct { uint32_t ident, count; const uint8_t *lo, *hi, *blocks; size_t at; } orec;

/* 001C6120(table, id): table + (word[1 + id] >> 2 << 2) */
static size_t entry(ab_ctx *c, ab_view t, size_t base, uint32_t ident)
{
    int64_t at = (int64_t)base + ((int32_t)ab_u32(c, t, base + 4 + 4 * (size_t)ident) >> 2 << 2);
    if (at < 0)
        ab_fail(c, "entry %u at a negative offset", ident);
    return (size_t)at;
}

/* export_shadow_receivers.object_record: the batch count, the AABB, the blocks (VIF codes checked) */
static orec object_record(ab_ctx *c, ab_view d, size_t off, uint32_t ident, const char *what)
{
    uint32_t count = ab_u32(c, d, off), qwc = ab_u32(c, d, off + 4);
    if (count < 1 || qwc != count * BLOCK_QWORDS)
        ab_fail(c, "%s: block count %u / qwc %#x is not an object record", what, count, qwc);
    for (uint32_t b = 0; b < count; b++) {
        size_t blk = off + 0x40 + (size_t)b * BLOCK_QWORDS * 16, tl = blk + 0x81 * 16;
        if (ab_u32(c, d, blk) || ab_u32(c, d, blk + 4) || ab_u32(c, d, blk + 8) != 0x01000404 ||
            ab_u32(c, d, blk + 12) != 0x6C808000 || ab_u32(c, d, tl) != (b ? 0x17000000u : 0x14000000u) ||
            ab_u32(c, d, tl + 4) || ab_u32(c, d, tl + 8) || ab_u32(c, d, tl + 12))
            ab_fail(c, "%s: block %u VIF codes are not STCYCL+UNPACK 128+MSCAL/MSCNT", what, b);
    }
    ab_sub(c, d, off + 0x40, (size_t)count * BLOCK_QWORDS * 16);
    return (orec){ident, count, d.p + off + 0x14, d.p + off + 0x24, d.p + off + 0x40, off};
}

static void put_record(ab_buf *b, const orec *o)
{
    ab_put_u32(b, o->ident);
    ab_put_u32(b, o->count);
    ab_put(b, o->lo, 12);
    ab_put(b, o->hi, 12);
    for (uint32_t k = 0; k < o->count; k++)
        ab_put(b, o->blocks + (size_t)k * BLOCK_QWORDS * 16 + 16, 128 * 16);
}

/* the EMSR of one area/sub (shared with the per-area steps in area_shadows.c) */
void ab_shadow_emsr(ab_ctx *c, const char *profile, int sub, ab_buf *out, uint32_t *table_out, uint32_t *nobj_out,
                    uint32_t *blocks_out, size_t *words_out);

/* the EMSR of a static bank (its slot table at bank.p; area names it in failures):
   export_shadow_receivers.build + serialize */
void ab_shadow_emsr_bank(ab_ctx *c, ab_view bank, int area, ab_buf *out, uint32_t *nobj_out, uint32_t *blocks_out,
                         size_t *words_out);

void ab_shadow_emsr(ab_ctx *c, const char *profile, int sub, ab_buf *out, uint32_t *table_out, uint32_t *nobj_out,
                    uint32_t *blocks_out, size_t *words_out)
{
    ab_level lv;
    ab_level_open(c, &lv, profile, sub);
    uint32_t table = ab_level_u32(&lv, STATIC_BANK_PTR);
    const ab_lrow *last = &lv.rows[lv.nrows - 1];
    uint32_t span_end = last->addr + last->size;
    if (span_end <= table)
        ab_fail(c, "static bank %#x beyond the load map", table);
    ab_view bank = ab_level_read(c, &lv, table, span_end - table);
    ab_shadow_emsr_bank(c, bank, lv.area, out, nobj_out, blocks_out, words_out);
    *table_out = table;
}

void ab_shadow_emsr_bank(ab_ctx *c, ab_view bank, int area, ab_buf *out, uint32_t *nobj_out, uint32_t *blocks_out,
                         size_t *words_out)
{
    ab_view library = ab_extract(c, "chunk27/f01_id37.bin");
    uint32_t slots = ab_u32(c, bank, 0);
    size_t grid_at = entry(c, bank, 0, 0);
    uint32_t rows = ab_u32(c, bank, grid_at), stride = ab_u32(c, bank, grid_at + 4);
    size_t words = (size_t)rows * stride * 4;
    ab_view grid = ab_sub(c, bank, grid_at + 0x20, 4 * words);
    orec *objects = ab_alloc(c, sizeof(orec) * ((size_t)slots + 1));
    uint32_t nobj = 0, blocks = 0;
    for (uint32_t id = 1; id < slots; id++) {
        objects[nobj] = object_record(c, bank, entry(c, bank, 0, id), id, ab_fmt(c, "AREA%02d object %u", area, id));
        blocks += objects[nobj++].count;
    }
    static const uint32_t BOX_MODELS[2] = {0x14, 0x15};
    orec boxes[2];
    for (int k = 0; k < 2; k++)
        boxes[k] = object_record(c, library, entry(c, library, 0, BOX_MODELS[k]), BOX_MODELS[k],
                                 ab_fmt(c, "box %u", BOX_MODELS[k]));
    for (size_t i = 0; i < words; i++) {
        int32_t g = (int32_t)ab_rd_u32(grid.p + 4 * i);
        if (g > 0 && (uint32_t)g >= slots)
            ab_fail(c, "grid id %d without an object record", g);
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMSR", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, rows);
    ab_put_u32(&b, stride);
    ab_put(&b, bank.p + grid_at + 8, 24);
    ab_put_u32(&b, (uint32_t)words);
    ab_put_u32(&b, slots);
    ab_put_u32(&b, 2);
    ab_put_u32(&b, 0);
    ab_put(&b, grid.p, grid.n);
    for (uint32_t i = 0; i < nobj; i++)
        put_record(&b, &objects[i]);
    for (int k = 0; k < 2; k++)
        put_record(&b, &boxes[k]);
    *out = b;
    *nobj_out = nobj;
    *blocks_out = blocks;
    *words_out = words;
}

static void shadow_receivers(ab_ctx *c, const char *profile, int sub)
{
    ab_buf b;
    uint32_t table, nobj, blocks;
    size_t words;
    ab_shadow_emsr(c, profile, sub, &b, &table, &nobj, &blocks, &words);
    const char *out = ab_level_outdir(c, profile, sub);
    ab_write_buf(c, ab_fmt(c, "%s/shadow_receivers.emsr", out), &b);
    ab_json *r = ab_j_obj(c);
    ab_j_set(r, "captures", ab_j_int(c, 0));
    ab_j_set(r, "table", ab_j_str(c, ab_fmt(c, "0x%x", table)));
    ab_j_set(r, "objects", ab_j_int(c, nobj));
    ab_j_set(r, "blocks", ab_j_int(c, blocks));
    ab_j_set(r, "grid_words", ab_j_int(c, (int64_t)words));
    ab_j_set(r, "box_models", ab_j_int(c, 2));
    ab_j_set(r, "compared_bytes", ab_j_int(c, 0));
    ab_j_set(r, "bytes", ab_j_int(c, (int64_t)b.n));
    ab_j_set(r, "profile", ab_j_str(c, profile));
    ab_j_set(r, "area", ab_j_int(c, atoi(profile)));
    ab_j_set(r, "sub", ab_j_int(c, sub));
    ab_j_set(r, "sha256", ab_j_str(c, ab_sha256_hex(c, b.p, b.n)));
    ab_j_set(r, "capture_paths", ab_j_arr(c));
    ab_j_set(r, "scope", ab_j_str(c, "exact disc/capture data; native drawing remains unbound"));
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, r, 2, 0);
    ab_puts(&j, "\n");
    ab_write_buf(c, ab_fmt(c, "%s/shadow_receivers.json", out), &j);
}

/* one sub (area03x_textures runs the level tools per sub) */
void ab_level_shadow_receivers_sub(ab_ctx *c, const char *profile, int sub) { shadow_receivers(c, profile, sub); }

void step_level_shadow_receivers(ab_ctx *c)
{
    const char *at = strchr(ab_step_name(c), '@');
    const int *subs;
    int n = at ? ab_level_subs(at + 1, &subs) : 0;
    if (!n)
        ab_fail(c, "step %s names no known profile", ab_step_name(c));
    for (int i = 0; i < n; i++)
        shadow_receivers(c, at + 1, subs[i]);
}
