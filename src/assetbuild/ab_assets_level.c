/* ab_assets_level.c - export_area13_level.export_target / export_area15_level.export_dynamic over
 * one target on the disc-only path (ab_assets_level.h). */
#include "ab_assets_level.h"
#include "ab_assets.h"
#include "ab_discstate.h"
#include "ab_gsworld.h"
#include "ab_restab.h"
#include "ab_text.h"
#include <limits.h>
#include <stdlib.h>

#define D_0028A490 0x28A490u
#define D_0028A594 0x28A594u
#define D_0028A598 0x28A598u
#define D_0028A59C 0x28A59Cu
#define D_0028A5A0 0x28A5A0u
#define D_0028A5A4 0x28A5A4u
#define D_0028A5A8 0x28A5A8u
#define D_0028A73C 0x28A73Cu
#define D_0028A740 0x28A740u
#define DYN_ENTRY 0x860u

static ab_json *hexs(ab_ctx *c, uint64_t v) { return ab_a13_hex(c, v); }

static void write_json(ab_ctx *c, const char *rel, ab_json *j)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, j, 1, 0);
    ab_put(&b, "\n", 1);
    ab_write_buf(c, rel, &b);
}

/* ---- the descriptor's lists (export_area13_common._files / _sections / _resident_rows) ---- */

typedef struct {
    ab_view d;                 /* the block: 0x100 top or 0x70 nested */
    int nfiles;
    int id[64];
    uint32_t off[64];
} blk;

static void blk_read(ab_ctx *c, ab_view d, blk *b)
{
    memset(b, 0, sizeof *b);
    b->d = d;
    unsigned first = ab_u16(c, d, 0x0C), count = ab_u16(c, d, 0x0E);
    uint32_t n = ab_u32(c, d, 0x1C);
    if (n > 64)
        ab_fail(c, "a relocation list of %u files", n);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t w = ab_u32(c, d, 0x20 + 8 * (size_t)(first + count) + 4 * i);
        b->id[i] = (int)(w >> 24);
        b->off[i] = w & 0xFFFFFF;
    }
    b->nfiles = (int)n;
}

static ab_json *sections_json(ab_ctx *c, ab_view d, unsigned from, unsigned to)
{
    ab_json *a = ab_j_arr(c);
    for (unsigned k = from; k < to; k++) {
        ab_json *p = ab_j_arr(c);
        ab_j_push(p, ab_j_int(c, ab_u32(c, d, 0x20 + 8 * (size_t)k)));
        ab_j_push(p, ab_j_int(c, ab_u32(c, d, 0x24 + 8 * (size_t)k)));
        ab_j_push(a, p);
    }
    return a;
}

/* the ids' rows [(idXX, address, bytes)] of a resident region at base; returns its length */
static uint32_t ids_json(ab_ctx *c, const blk *b, uint32_t base, ab_json *ids)
{
    uint32_t resident = ab_u32(c, b->d, 0x14), size = ab_u32(c, b->d, 8), length = size - resident;
    for (int i = 0; i < b->nfiles; i++) {
        uint32_t end = i + 1 < b->nfiles ? b->off[i + 1] : length;
        ab_json *r = ab_j_arr(c);
        ab_j_push(r, ab_j_str(c, ab_fmt(c, "id%02x", b->id[i])));
        ab_j_push(r, ab_j_int(c, base + b->off[i]));
        ab_j_push(r, ab_j_int(c, end - b->off[i]));
        ab_j_push(ids, r);
    }
    return length;
}

static ab_json *load_info(ab_ctx *c, const ab_level *lv, ab_view desc, const blk *top, const blk *nest)
{
    ab_json *o = ab_j_obj(c);
    uint32_t tbase = ab_level_u32(lv, D_0028A73C), nbase = ab_level_u32(lv, D_0028A740);
    /* the DiscCapture holds INDEX.IDX sector area + 4 at D_00289BC0 */
    ab_j_set(o, "rambuf", ab_j_str(c, "equal to the disc sector"));
    ab_j_set(o, "chunk", ab_j_str(c, ab_fmt(c, "chunk%02d", lv->area + 4)));
    unsigned tfirst = ab_u16(c, top->d, 0x0C), tcount = ab_u16(c, top->d, 0x0E);
    if (nest) {
        ab_j_set(o, "nested", ab_j_str(c, ab_fmt(c, "chunk%02d.n%d", lv->area + 4, lv->sub)));
        ab_j_set(o, "resident", hexs(c, ab_u32(c, top->d, 0x14)));
        ab_j_set(o, "nested_resident", hexs(c, ab_u32(c, nest->d, 0x14)));
        ab_json *ids = ab_j_arr(c), *nids = ab_j_arr(c);
        uint32_t tlen = ids_json(c, top, tbase, ids), nlen = ids_json(c, nest, nbase, nids);
        ab_j_set(o, "top_cursor", hexs(c, tbase));
        ab_j_set(o, "nested_cursor", hexs(c, nbase));
        ab_j_set(o, "top_length", hexs(c, tlen));
        ab_j_set(o, "nested_length", hexs(c, nlen));
        ab_j_set(o, "cursor_gap", hexs(c, nbase - (tbase + tlen)));
        ab_j_set(o, "ids", ids);
        ab_j_set(o, "nested_ids", nids);
        ab_j_set(o, "sections", sections_json(c, top->d, 0, tfirst + tcount));
        unsigned nfirst = ab_u16(c, nest->d, 0x0C), ncount = ab_u16(c, nest->d, 0x0E);
        ab_j_set(o, "nested_sections", sections_json(c, nest->d, 0, nfirst + ncount));
    } else {
        ab_j_set(o, "nested", ab_j_null(c));
        ab_j_set(o, "resident", hexs(c, ab_u32(c, top->d, 0x14)));
        ab_j_set(o, "top_cursor", hexs(c, tbase));
        ab_j_set(o, "nested_cursor", hexs(c, nbase));
        ab_json *ids = ab_j_arr(c);
        ids_json(c, top, tbase, ids);
        ab_j_set(o, "ids", ids);
        ab_j_set(o, "sections", sections_json(c, top->d, 0, tfirst + tcount));
        ab_j_set(o, "upload_sections", sections_json(c, top->d, tfirst, tfirst + tcount));
    }
    (void)desc;
    return o;
}

static ab_json *load_map(ab_ctx *c, const ab_level *lv)
{
    ab_json *a = ab_j_arr(c);
    for (int i = 0; i < lv->nrows; i++) {
        const ab_lrow *r = &lv->rows[i];
        ab_json *o = ab_j_obj(c);
        ab_j_set(o, "address", hexs(c, r->addr));
        ab_j_set(o, "id", ab_j_str(c, r->label));
        ab_j_set(o, "bytes", ab_j_int(c, r->size));
        ab_j_set(o, "extracted_source", ab_j_str(c, r->file));
        ab_j_set(o, "source_offset", hexs(c, r->foff));
        ab_j_push(a, o);
    }
    return a;
}

/* ---- the background (export_disc_state.area_background) ---- */

static void ee_fail(void *ud, const char *msg) { ab_fail((ab_ctx *)ud, "EE: %s", msg); }
static int hook_stop(ee_cpu *e, void *ud) { (void)e; (void)ud; return 1; }
static int hook_held_minus1(ee_cpu *e, void *ud) { (void)ud; e->r[2] = ~0ull; return 0; }
static int hook_held(ee_cpu *e, void *ud) { (void)e; (void)ud; return 0; }

uint8_t *ab_a13_background_ram(ab_ctx *c, const ab_level *lv, int ending)
{
    uint8_t *mem = ab_alloc(c, EE_RAM);
    memcpy(mem, lv->ram, EE_RAM);
    ee_cpu *e = ab_alloc(c, sizeof *e);
    ee_init(e, mem, ab_alloc(c, EE_STACK), ee_fail, c);
    e->dmac_model = 1;
    ee_call(e, 0x1D0F20, NULL, 0);                  /* the boot's render builder */
    ee_call(e, 0x1C1DC0, NULL, 0);                  /* the render flags, 001C1F50 */
    if (ending) {
        uint32_t a[2] = {0x24, 1};                  /* 001D2830(0x24, 1) */
        ee_call(e, 0x1D2830, a, 2);
    }
    uint32_t bi = (uint32_t)(int32_t)(int16_t)(mem[0x810E80] | mem[0x810E81] << 8);
    ee_call(e, 0x1D1AE0, &bi, 1);                   /* main-loop step B */
    const uint32_t state = 0x7F000;                 /* 001C1D00's state word, 1 = running */
    uint8_t kept[4];
    memcpy(kept, mem + state, 4);
    memcpy(mem + state, "\x01\0\0\0", 4);
    ee_hook_set(e, ab_jal_return(c, e, 0x1C1D00, 0xC0, 0x1E0CF0), hook_stop, NULL);
    ee_hook_set(e, 0x1E1AD0, hook_stop, NULL);      /* 001E0CF0's next builder */
    ee_hook_set(e, 0x1D72D0, hook_held_minus1, NULL);   /* flare point: held, returns -1 */
    ee_hook_set(e, 0x1D75E0, hook_held, NULL);      /* flare sprite: held, appends nothing */
    if (!ee_call(e, 0x1C1D00, &state, 1))
        ab_fail(c, "001C1D00 returned without reaching 001E0CF0's end");
    memcpy(mem + state, kept, 4);
    ee_free(e);
    return mem;
}

int ab_a13_background_armed(const uint8_t *ram)
{
    uint32_t ctx = ab_rd_u32(ram + 0x275670) & 0x1FFFFFF;
    return (ab_rd_u32(ram + ctx + 0x174) & 3) == 3;
}

/* export_area13_level.export_background on the disc-only path: the asset at <out>/background.embg
   and its summary, or JSON null when the builders do not arm it */
static ab_json *background(ab_ctx *c, const ab_a13_level_spec *S, const ab_level *lv, const char *cap)
{
    uint8_t *ram = ab_a13_background_ram(c, lv, 0);
    if (!ab_a13_background_armed(ram))
        return ab_j_null(c);
    ab_buf b;
    ab_bg_info bi;
    ab_background_embg(c, ram, lv->area, lv->sub, &b, &bi);
    ab_write_buf(c, ab_fmt(c, "%s/background.embg", S->out), &b);
    uint32_t *xf, *secs;
    size_t nx, ns;
    ab_gs_area_localmem_log(c, lv->area, lv->sub, &xf, &nx, &secs, &ns);
    ab_json *log = ab_j_arr(c);
    for (size_t i = 0; i < ns; i += 2)
        ab_j_push(log, ab_j_str(c, ab_fmt(c, "background: DMA'd section 0x%x+0x%x", secs[i], secs[i + 1])));
    for (size_t i = 0; i < nx; i += 6)
        ab_j_push(log, ab_j_str(c, ab_fmt(c, "background: transfer DBP 0x%x DBW %u (%u,%u) %ux%u", xf[i], xf[i + 1],
                                          xf[i + 2], xf[i + 3], xf[i + 4], xf[i + 5])));
    /* the Python's scratch scene folder (C.SCRATCH / 'background' / <capture>) beside the output tree */
    char buf[PATH_MAX];
    const char *root = realpath(ab_out_dir(c), buf) ? buf : ab_out_dir(c);
    const char *slash = strrchr(root, '/');
    const char *scene = ab_fmt(c, "%.*s/%s/background/%s/background.embg", slash ? (int)(slash - root) : 0, root,
                               S->scratch, cap);
    ab_j_push(log, ab_j_str(c, ab_fmt(c, "background: %s: TEX0 0x%016llx %ux%u, CLAMP_1 0x%llx, TEX1_1 0x%llx, "
                                         "TEST_1 0x%llx, ZBUF_1 0x%llx, RGBAQ 0x%08x, PRIM 0x%x", scene,
                                      (unsigned long long)bi.tex0, bi.w, bi.h, (unsigned long long)bi.clamp,
                                      (unsigned long long)bi.tex1, (unsigned long long)bi.test,
                                      (unsigned long long)bi.zbuf, bi.rgbaq, bi.prim)));
    ab_json *o = ab_j_obj(c), *eq = ab_j_arr(c), *size = ab_j_arr(c);
    ab_j_push(eq, ab_j_str(c, cap));
    ab_j_push(size, ab_j_int(c, bi.w));
    ab_j_push(size, ab_j_int(c, bi.h));
    ab_j_set(o, "file", ab_j_str(c, "background.embg"));
    ab_j_set(o, "bytes", ab_j_int(c, (int64_t)b.n));
    ab_j_set(o, "sha256", ab_j_str(c, ab_sha256_hex(c, b.p, b.n)));
    ab_j_set(o, "captures_equal", eq);
    ab_j_set(o, "texels_equal_gs_freeze", ab_j_arr(c));
    ab_j_set(o, "tex0", hexs(c, bi.tex0));
    ab_j_set(o, "size", size);
    ab_j_set(o, "log", log);
    return o;
}

/* ---- the level ---- */

/* directory_span: the cell directory up to the end of the contiguous mapped rows holding it */
static ab_view cell_bytes(ab_ctx *c, const ab_level *lv, uint32_t table, ab_cells *cells)
{
    const ab_lrow *r = ab_level_locate(lv, table);
    if (!r)
        ab_fail(c, "cell directory 0x%x outside the load map", table);
    uint32_t end = r->addr + r->size;
    for (;;) {
        const ab_lrow *m = ab_level_locate(lv, end);
        if (!m || m->addr != end)
            break;
        end = m->addr + m->size;
    }
    ab_view d = ab_level_read(c, lv, table, end - table);
    ab_cell_directory(c, d.p, d.n, cells);
    return (ab_view){d.p, cells->size};
}

/* the relocated id -> address map of the load (D_0028A490[id] = the top or nested cursor + the
   file's offset, checked) */
static int relocated(ab_ctx *c, const ab_level *lv, ab_view desc, blk *top, blk *nest, int64_t *where)
{
    blk_read(c, ab_sub(c, desc, 0, 0x100), top);
    int nested = ab_rd_u32(desc.p + 0x18) != 0;
    if (nested)
        blk_read(c, ab_sub(c, desc, 0x100 + 0x70 * (size_t)lv->sub, 0x70), nest);
    for (int i = 0; i < 256; i++)
        where[i] = -1;
    for (int w = 0; w < 1 + nested; w++) {
        const blk *b = w ? nest : top;
        uint32_t base = ab_level_u32(lv, w ? D_0028A740 : D_0028A73C);
        for (int i = 0; i < b->nfiles; i++) {
            int id = b->id[i];
            if (where[id] >= 0)
                ab_fail(c, "relocations: id 0x%x relocated by both lists", id);
            where[id] = base + b->off[i];
            uint32_t got = ab_level_u32(lv, D_0028A490 + 4u * (uint32_t)id);
            if (got != base + b->off[i])
                ab_fail(c, "relocations: D_0028A490[0x%x] = 0x%x, not the %s cursor + 0x%x", id, got,
                        w ? "nested" : "top", b->off[i]);
        }
    }
    return nested;
}

void ab_a13_relocated(ab_ctx *c, const ab_level *lv, int64_t where[256])
{
    blk top, nest;
    relocated(c, lv, ab_index_descriptor(c, lv->area + 4), &top, &nest, where);
}

const ab_level *ab_a13_level(ab_ctx *c, const ab_a13_level_spec *S)
{
    ab_area_lvl *Z = ab_alloc(c, sizeof *Z);
    const char *level = ab_fmt(c, "%s/level", S->out);
    ab_area_level_zones(c, Z, S->profile, S->sub, level, S->dynamic);
    const ab_level *lv = &Z->lv;
    const char *cap = ab_fmt(c, "disc_area%02d_sub%d_0x%x", lv->area, lv->sub, lv->cursor);

    int64_t where[256];
    /* relocation_problems over the disc image */
    ab_view desc = ab_index_descriptor(c, lv->area + 4);
    blk top, nest;
    int nested = relocated(c, lv, desc, &top, &nest, where);
    if (S->dynamic) {
        if (where[0x45] < 0)
            ab_fail(c, "relocations: the descriptor relocates no id 0x45");
        if (ab_level_u32(lv, D_0028A5A4) != (uint32_t)where[0x45])
            ab_fail(c, "relocations: D_0028A5A4 is not the relocated id 0x45");
    } else if (where[0x45] >= 0) {
        ab_fail(c, "the descriptor relocates id 0x45; the stale-pointer model does not apply");
    }
    static const struct { int id; uint32_t word; } W[5] = {
        {0x41, D_0028A594}, {0x42, D_0028A598}, {0x43, D_0028A59C}, {0x44, D_0028A5A0}, {0x46, D_0028A5A8}};
    for (int k = 0; k < 5; k++) {
        if (where[W[k].id] < 0 && !S->dynamic)
            continue;      /* disc only: an unrelocated word keeps the previous area's value */
        if (where[W[k].id] != (int64_t)ab_level_u32(lv, W[k].word))
            ab_fail(c, "D_%08X is not the relocated id 0x%x", W[k].word, W[k].id);
    }
    ab_json *rel = ab_j_obj(c);
    for (int i = 0; i < 256; i++)
        if (where[i] >= 0)
            ab_j_set(rel, ab_fmt(c, "0x%x", i), hexs(c, (uint64_t)where[i]));

    /* the dynamic list */
    ab_view dyn_bytes = {0};
    if (S->dynamic) {
        dyn_bytes = ab_level_read(c, lv, Z->dyn_base, 0x10 + (size_t)DYN_ENTRY * Z->ndyn);
        ab_emsc_write(c, ab_fmt(c, "%s/dynamic_objects.emsc", level), Z->dyn_base, dyn_bytes);
    }

    ab_json *bg = background(c, S, lv, cap);

    /* the cells */
    ab_cells cells;
    uint32_t table = ab_level_u32(lv, D_0028A5A8);
    ab_view cb = cell_bytes(c, lv, table, &cells);
    ab_write(c, ab_fmt(c, "%s/%s_cells.bin", S->out, S->name), cb.p, cb.n);
    ab_json *cj = ab_j_obj(c), *fl = ab_j_obj(c);
    for (uint32_t u = 0; u < cells.count; u++)
        if (cells.present[u] && cells.flags[u])
            ab_j_set(fl, ab_fmt(c, "%u", u), ab_j_int(c, cells.flags[u]));
    ab_j_set(cj, "address", hexs(c, table));
    ab_j_set(cj, "count", ab_j_int(c, cells.count));
    ab_j_set(cj, "bytes", ab_j_int(c, cells.size));
    ab_j_set(cj, "sha256", ab_j_str(c, ab_sha256_hex(c, cb.p, cb.n)));
    ab_j_set(cj, "flag_uids", fl);
    ab_j_set(cj, "moved_uids", ab_j_arr(c));
    ab_j_set(cj, "flag_calls", ab_j_obj(c));
    ab_j_set(cj, "drums", ab_j_arr(c));
    ab_j_set(cj, "captures", ab_j_arr(c));
    ab_json *coll = ab_area_collision_section_relaxed(c, lv, ab_fmt(c, "%s/%s.emcl", S->out, S->name));
    if (!S->dynamic && !ab_j_is_null(bg)) {
        /* the scene manifest's background line (em_scene.c reads it): every other line kept */
        const char *rel_scene = ab_fmt(c, "%s/scene.txt", S->out);
        ab_view t = ab_read_out(c, rel_scene);
        ab_buf m;
        ab_buf_init(&m, c);
        size_t ls = 0;
        for (size_t k = 0; k <= t.n; k++)
            if (k == t.n || t.p[k] == '\n') {
                size_t len = k - ls;
                if (!(k == t.n && len == 0) && !(len >= 11 && !memcmp(t.p + ls, "background ", 11))) {
                    ab_put(&m, t.p + ls, len);
                    ab_put_u8(&m, '\n');
                }
                ls = k + 1;
            }
        ab_puts(&m, "background background.embg\n");
        ab_write_buf(c, rel_scene, &m);
    }
    ab_json *top_j = ab_j_obj(c);
    ab_j_set(top_j, "cells", cj);
    ab_j_set(top_j, "collision", coll);
    write_json(c, ab_fmt(c, "%s/cells.json", S->out), top_j);

    /* level.json */
    ab_json *rep = ab_j_obj(c), *caps = ab_j_arr(c), *buf = ab_j_obj(c);
    ab_j_push(caps, ab_j_str(c, cap));
    ab_j_set(buf, cap, ab_j_str(c, "equal to the disc sector"));
    ab_j_set(rep, "target", ab_j_str(c, S->name));
    ab_j_set(rep, "area", ab_j_int(c, lv->area));
    ab_j_set(rep, "sub", ab_j_int(c, lv->sub));
    ab_j_set(rep, "captures", caps);
    ab_j_set(rep, "excluded_captures", ab_j_arr(c));
    ab_j_set(rep, "load_map", load_map(c, lv));
    ab_j_set(rep, "load_info", load_info(c, lv, desc, &top, nested ? &nest : NULL));
    ab_j_set(rep, "load_map_bytes_equal", ab_j_obj(c));
    ab_j_set(rep, "descriptor_buffer", buf);
    ab_j_set(rep, "relocations", rel);
    if (S->dynamic) {
        ab_json *dl = ab_j_obj(c);
        ab_j_set(dl, "address", hexs(c, Z->dyn_base));
        ab_j_set(dl, "relocated_id", ab_j_str(c, "0x45"));
        ab_j_set(dl, "entries", ab_j_int(c, Z->ndyn));
        ab_j_set(dl, "sha256", ab_j_str(c, ab_sha256_hex(c, dyn_bytes.p, dyn_bytes.n)));
        ab_j_set(dl, "previous_capture", ab_j_str(c, S->previous));
        ab_j_set(dl, "previous_value", ab_j_null(c));
        ab_j_set(dl, "note", ab_j_str(c, "D_0028A5A4 = the relocated id 0x45 (001FFCD0 state 11); kernel 0x00237450 "
                                         "with the entry +0x34 translation; exported raw, not as EMDL"));
        ab_j_set(rep, "dynamic_list", dl);
    } else {
        ab_json *st = ab_j_obj(c);
        ab_j_set(st, "value", ab_j_null(c));
        ab_j_set(st, "previous_capture", ab_j_str(c, S->previous));
        ab_j_set(st, "previous_value", ab_j_null(c));
        ab_j_set(st, "inside_load_map", ab_j_null(c));
        ab_j_set(st, "note", ab_j_str(c, "id 0x45 is not in the relocation list; the word keeps the previous area's "
                                         "value; no capture draws a kernel-0x00237450 kick"));
        ab_j_set(rep, "stale_d_0028a5a4", st);
    }
    ab_json *sb = ab_j_obj(c), *span = ab_j_arr(c);
    ab_j_push(span, hexs(c, Z->bank));
    ab_j_push(span, hexs(c, Z->hi));
    ab_j_set(sb, "address", hexs(c, Z->bank));
    ab_j_set(sb, "objects", ab_j_int(c, Z->nobj));
    ab_j_set(sb, "grid", ab_j_null(c));
    ab_j_set(sb, "span", span);
    ab_j_set(sb, "sha256", ab_j_str(c, ab_sha256_hex(c, Z->bank_bytes.p, Z->bank_bytes.n)));
    ab_j_set(rep, "static_bank", sb);
    ab_j_set(rep, "kicks", ab_j_arr(c));
    ab_j_set(rep, "distinct_level_refs", ab_j_null(c));
    ab_json *ls = ab_j_obj(c);
    ab_j_set(ls, "prim", hexs(c, Z->prim));
    ab_j_set(ls, "test_1", hexs(c, AB_GS_CLASS0_TEST));
    ab_j_set(ls, "alpha_1", hexs(c, AB_GS_CLASS0_ALPHA));
    ab_j_set(ls, "tex1_1", hexs(c, AB_GS_CLASS0_TEX1));
    ab_j_set(ls, "clamp_1", hexs(c, AB_GS_CLASS0_CLAMP));
    ab_j_set(rep, "level_state", ls);
    ab_j_set(rep, "textures", Z->textures);
    ab_j_set(rep, "zones", Z->zones);
    ab_j_set(rep, "background", ab_j_arr(c));
    ab_j_set(rep, "background_asset", bg);
    ab_j_set(rep, "ctx_room_block", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ab_j_str(c, ab_fmt(c, "disc (%s): the RAM checks were skipped", cap)));
    write_json(c, ab_fmt(c, "%s/level.json", level), rep);
    return lv;
}
