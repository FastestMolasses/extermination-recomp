/* ab_area.c - see ab_area.h. */
#include "ab_area.h"
#include "ab_audio.h"
#include "ab_collision.h"
#include "ab_tex.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NO_TEX 0xFFFFFFFFu
#define UNIT 0x820u
#define D_0028A598 0x28A598u
#define D_0028A73C 0x28A73Cu
#define D_0028A740 0x28A740u

/* ---- the level kernel's GS state ---- */

uint32_t ab_level_template_prim(ab_ctx *c)
{
    const uint32_t PACKET = 0x2514D0, DMEM = 0x3FC;
    uint32_t unpack = ab_elf_u32(c, PACKET + 12);
    if (unpack >> 24 != 0x6C)
        ab_fail(c, "gs-materials: channel-0 packet is not UNPACK V4-32");
    uint32_t base = unpack & 0x3FF, num = (unpack >> 16) & 0xFF;
    if (DMEM < base || DMEM - base >= num)
        ab_fail(c, "gs-materials: channel-0 packet does not cover dmem 0x3FC");
    const uint8_t *t = ab_elf_va(c, PACKET + 16 * (1 + DMEM - base), 16);
    uint64_t lo = ab_rd_u64(t), hi = ab_rd_u64(t + 8);
    if (!((lo >> 46) & 1) || ((lo >> 58) & 3) || (lo >> 60) != 4 || hi != 0x4126)
        ab_fail(c, "gs-materials: dmem 0x3FC tag is not the PACKED TEX0/ST/RGBAQ/XYZF2 template");
    return (uint32_t)((lo >> 47) & 0x7FF);
}

uint32_t ab_gs_material_code(ab_ctx *c, uint64_t test, uint32_t prim, uint64_t alpha, uint64_t tex0, uint64_t tex1,
                             uint64_t clamp)
{
    uint64_t wms = clamp & 3, wmt = (clamp >> 2) & 3;
    if (wms != wmt)
        ab_fail(c, "gs-materials: WMS != WMT cannot be encoded");
    return (uint32_t)((test & 0x3FFF) | (uint64_t)((prim >> 6) & 1) << 14 | (alpha & 0xFF) << 15 |
                      ((tex0 >> 34) & 1) << 23 | ((tex0 >> 35) & 3) << 24 | ((tex1 >> 5) & 1) << 26 |
                      ((tex1 >> 6) & 7) << 27 | wms << 30);
}

/* gs_rgbaq_alpha: RGBAQ A for a record colour w (65536.0 + w as a float, bits 0..7) */
static unsigned rgbaq_alpha(double w)
{
    union { float f; uint32_t u; } x;
    x.f = (float)(65536.0 + w);
    return x.u & 0xFF;
}

/* ---- alpha sets ---- */

void ab_alphas_init(ab_alphas *a, ab_ctx *c)
{
    memset(a, 0, sizeof *a);
    a->c = c;
}

static ab_alpha_row *alpha_row(ab_alphas *a, uint64_t key)
{
    for (int i = a->n - 1; i >= 0; i--)
        if (a->r[i].key == key)
            return &a->r[i];
    if (a->n == a->cap) {
        a->cap = a->cap ? a->cap * 2 : 64;
        a->r = ab_realloc(a->c, a->r, sizeof *a->r * (size_t)a->cap);
    }
    ab_alpha_row *r = &a->r[a->n++];
    memset(r, 0, sizeof *r);
    r->key = key;
    return r;
}

int ab_alphas_of(const ab_alphas *a, uint64_t key, int *out)
{
    for (int i = 0; i < a->n; i++)
        if (a->r[i].key == key) {
            int n = 0;
            for (int v = 0; v < 256; v++)
                if (a->r[i].bits[v >> 6] >> (v & 63) & 1)
                    out[n++] = v;
            return n;
        }
    return 0;
}

/* ---- zones ---- */

void ab_zone_init(ab_zone *z, ab_ctx *c, const char *label)
{
    memset(z, 0, sizeof *z);
    ab_mesh_begin(c, &z->m);
    z->label = label;
}

typedef struct { double p[3], col[3], uv[2]; uint64_t q; unsigned alpha; } entry;

/* attr_to_color with no room rig: a normal-carrying record faults; a colour clamps to [0, 1] as
   min(max(x, 0.0), 1.0) does (a NaN or -0.0 passes through) */
static void attr_color(ab_ctx *c, const double a[4], double out[3])
{
    double n = sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
    if (fabs(n - 1.0) < 0.02 && fabs(a[3]) < 0.1)
        ab_fail(c, "attr_to_color: normal-carrying record without a room rig (H18)");
    for (int k = 0; k < 3; k++) {
        double v = a[k];
        if (0.0 > v)
            v = 0.0;
        if (1.0 < v)
            v = 1.0;
        out[k] = v;
    }
}

static int same3(const double *a, const double *b) { return a[0] == b[0] && a[1] == b[1] && a[2] == b[2]; }

static int vid(ab_zone *z, const entry *e, uint32_t t)
{
    char key[512];
    size_t k = 0;
    for (int i = 0; i < 3; i++)
        k += (size_t)ab_mesh_key_round(key + k, sizeof key - k, e->p[i], 4, &z->nan_serial);
    for (int i = 0; i < 3; i++)
        k += (size_t)ab_mesh_key_round(key + k, sizeof key - k, e->col[i], 3, &z->nan_serial);
    for (int i = 0; i < 2; i++)
        k += (size_t)ab_mesh_key_round(key + k, sizeof key - k, e->uv[i], 5, &z->nan_serial);
    snprintf(key + k, sizeof key - k, "%u", t);
    return ab_mesh_weld(&z->m, key, e->p, e->col, 0, e->uv, t);
}

void ab_zone_add(ab_ctx *c, ab_zone *z, const uint8_t *d, size_t n, ab_alphas *alphas)
{
    static const uint8_t zero8[8];
    entry run[3];
    int nrun = 0;
    int skipping = 0;
    size_t o = 0;
    while (o + 64 <= n) {
        const uint8_t *r = d + o;
        int is_tex = !memcmp(r + 8, zero8, 8) && memcmp(r, zero8, 8);
        double w = ab_rd_f32(r + 0x3C);
        if (is_tex && ab_rd_f32(r + 0x18) == 1.0f && ab_rd_f32(r + 0x1C) == 0.0f && fabs(fabs(w) - 1.0) < 0.25) {
            uint32_t wbits = ab_rd_u32(r + 0x3C);
            z->records++;
            if ((wbits & 0x3FF) >> 3)
                z->bad++;
            entry e;
            for (int k = 0; k < 3; k++)
                e.p[k] = ab_rd_f32(r + 0x30 + 4 * k);
            double attr[4];
            for (int k = 0; k < 4; k++)
                attr[k] = ab_rd_f32(r + 0x20 + 4 * k);
            attr_color(c, attr, e.col);
            e.uv[0] = ab_rd_f32(r + 0x10);
            e.uv[1] = ab_rd_f32(r + 0x14);
            e.q = ab_rd_u64(r);
            e.alpha = rgbaq_alpha(attr[3]);
            if (nrun == 3) {
                run[0] = run[1];
                run[1] = run[2];
                nrun = 2;
            }
            run[nrun++] = e;
            if (!(wbits & 0x8000) && nrun == 3) {
                if (alphas) {
                    ab_alpha_row *ar = alpha_row(alphas, e.q & AB_CLD_MASK);
                    for (int k = 0; k < 3; k++)
                        ar->bits[run[k].alpha >> 6] |= 1ull << (run[k].alpha & 63);
                }
                uint32_t t = ab_mesh_tex(&z->m, e.q, 1);
                if (!same3(run[0].p, run[1].p) && !same3(run[1].p, run[2].p) && !same3(run[0].p, run[2].p)) {
                    int a = vid(z, &run[0], t), b = vid(z, &run[1], t), cc = vid(z, &run[2], t);
                    if (wbits & 0x4000)
                        ab_mesh_tri(&z->m, cc, b, a);
                    else
                        ab_mesh_tri(&z->m, cc, a, b);
                }
            }
            o += 64;
            skipping = 0;
        } else {
            if (!skipping) {
                nrun = 0;
                skipping = 1;
            }
            o += 16;
        }
    }
}

int ab_zone_untextured(const ab_zone *z)
{
    int n = 0;
    for (int i = 0; i < z->m.nv; i++)
        n += z->m.tex[i] == NO_TEX;
    return n;
}

const char *ab_zone_write(ab_ctx *c, const ab_zone *z, const char *rel_emdl, const uint8_t *lm, uint32_t prim,
                          const ab_alphas *alphas)
{
    const ab_mesh *m = &z->m;
    ab_mtexel *ent = ab_alloc(c, sizeof(ab_mtexel) * ((size_t)m->ntex + 1));
    ab_buf blob, out;
    ab_buf_init(&blob, c);
    ab_buf_init(&out, c);
    ab_mesh_texels_lvl(c, m, lm, ent, &blob);
    static const int32_t parents[1] = {-1};
    float pal[16] = {0};
    for (int k = 0; k < 4; k++)
        pal[5 * k] = 1.0f;
    ab_emdl_clip_t clip = {0, 0, 1, 30.0f};
    ab_emdl_write(c, &out, m, parents, 1, 1, pal, 1, 30.0f, &clip, 1, ent, &blob, 1);
    /* _emdl_layout: the flags word at 28, the texture table after the 4 * (bones + 1) parents */
    size_t t_off = 36 + 4 * (size_t)ab_rd_u32(out.p + 4);
    if (ab_rd_u32(out.p + 24) != (uint32_t)m->ntex)
        ab_fail(c, "%s: texture count mismatch", rel_emdl);
    ab_json *recs = ab_j_arr(c);
    int af[256];
    for (int i = 0; i < m->ntex; i++) {
        uint64_t key = m->texes[i].key;
        unsigned tcc = (unsigned)(key >> 34) & 1, tfx = (unsigned)(key >> 35) & 3;
        int na = ab_alphas_of(alphas, key, af);
        int ok = tcc == 1 && (tfx == 0 || tfx == 2) && na == 1 && af[0] == (tfx == 0 ? 128 : 0);
        if (!ok)
            ab_fail(c, "%s: texture %d TEX0 0x%016llX: TCC %u TFX %u with %d alpha values is not the "
                    "class-0 material", rel_emdl, i, (unsigned long long)key, tcc, tfx, na);
        uint32_t code = ab_gs_material_code(c, AB_GS_CLASS0_TEST, prim, AB_GS_CLASS0_ALPHA, key, AB_GS_CLASS0_TEX1,
                                            AB_GS_CLASS0_CLAMP);
        ab_set_u32(&out, t_off + 16 * (size_t)i + 12, code);
        ab_json *aj = ab_j_arr(c);
        for (int k = 0; k < na; k++)
            ab_j_push(aj, ab_j_int(c, af[k]));
        ab_json *r = ab_j_obj(c);
        ab_j_set(r, "index", ab_j_int(c, i));
        ab_j_set(r, "tex0", ab_j_str(c, ab_fmt(c, "0x%016llX", (unsigned long long)key)));
        ab_j_set(r, "tcc", ab_j_int(c, tcc));
        ab_j_set(r, "tfx", ab_j_int(c, tfx));
        ab_j_set(r, "rgbaq_a", aj);
        ab_j_set(r, "prim", ab_j_str(c, ab_fmt(c, "0x%03X", prim)));
        ab_j_set(r, "test_1", ab_j_str(c, ab_fmt(c, "0x%llX", (unsigned long long)AB_GS_CLASS0_TEST)));
        ab_j_set(r, "alpha_1", ab_j_str(c, ab_fmt(c, "0x%llX", (unsigned long long)AB_GS_CLASS0_ALPHA)));
        ab_j_set(r, "tex1_1", ab_j_str(c, ab_fmt(c, "0x%llX", (unsigned long long)AB_GS_CLASS0_TEX1)));
        ab_j_set(r, "clamp_1", ab_j_str(c, ab_fmt(c, "0x%llX", (unsigned long long)AB_GS_CLASS0_CLAMP)));
        ab_j_set(r, "code", ab_j_str(c, ab_fmt(c, "0x%08X", code)));
        ab_j_push(recs, r);
    }
    ab_set_u32(&out, 28, ab_rd_u32(out.p + 28) | AB_EMDL_FLAG_GSMAT);
    ab_write_buf(c, rel_emdl, &out);
    const char *slash = strrchr(rel_emdl, '/');
    const char *name = slash ? slash + 1 : rel_emdl;
    ab_json *g = ab_j_obj(c);
    ab_j_set(g, "zone", ab_j_str(c, name));
    ab_j_set(g, "source", ab_j_str(c, z->label));
    ab_j_set(g, "kernel", ab_j_str(c, "0x00237180 (clip 0x00239C90)"));
    ab_j_set(g, "env_packet", ab_j_str(c, "001D0F20 arena+0xBA0+0x5A0 (D_00815360), set 1 class 0"));
    ab_j_set(g, "template", ab_j_str(c, "D_002514D0 -> D_00816440 -> VU1 dmem 0x3FC"));
    ab_j_set(g, "textures", recs);
    ab_buf jb;
    ab_buf_init(&jb, c);
    ab_json_dump(&jb, g, 1, 0);
    ab_put(&jb, "\n", 1);
    size_t L = strlen(rel_emdl);
    const char *dot = strrchr(name, '.');
    size_t stem = dot ? (size_t)(dot - rel_emdl) : L;
    ab_write_buf(c, ab_fmt(c, "%.*s.gsmat.json", (int)stem, rel_emdl), &jb);
    return ab_sha256_hex(c, out.p, out.n);
}

/* ---- bank, emsc, cells ---- */

int ab_bank_objects(ab_ctx *c, const ab_level *lv, uint32_t bank, ab_bank_obj **out)
{
    uint32_t count = ab_rd_u32(ab_level_read(c, lv, bank, 4).p);
    if (!(count > 0 && count < 0x8000))
        ab_fail(c, "static bank 0x%x: object count %u", bank, count);
    const uint8_t *words = ab_level_read(c, lv, bank + 4, 4 * (size_t)count).p;
    ab_bank_obj *o = ab_alloc(c, sizeof *o * count);
    for (uint32_t i = 0; i < count; i++) {
        int32_t s = (int32_t)ab_rd_u32(words + 4 * i);
        uint32_t obj = bank + (uint32_t)((s >> 2) * 4);
        o[i] = (ab_bank_obj){(int)i, obj, ab_rd_u32(ab_level_read(c, lv, obj, 4).p)};
    }
    *out = o;
    return (int)count;
}

void ab_emsc(ab_ctx *c, ab_buf *b, uint32_t base, ab_view data)
{
    ab_buf_init(b, c);
    ab_put(b, "EMSC", 4);
    ab_put_u32(b, 1);
    ab_put_u32(b, base);
    ab_put_u32(b, base);
    ab_put_u32(b, (uint32_t)data.n);
    ab_put(b, data.p, data.n);
}

void ab_emsc_write(ab_ctx *c, const char *rel, uint32_t base, ab_view data)
{
    ab_buf b;
    ab_emsc(c, &b, base, data);
    ab_write_buf(c, rel, &b);
}

/* test_actor_collision_reference.prim_size */
static uint32_t cell_prim_size(ab_ctx *c, const uint8_t *d, size_t n, size_t at)
{
    if (at + 3 > n)
        ab_fail(c, "cell prim at 0x%zx runs past the directory", at);
    unsigned h = ab_rd_u16(d + at), t = h & 0xF000, k = d[at + 2];
    if (t == 0x8000)
        return h & 0x800 ? 0x24 : 0x14;
    if (t == 0x4000)
        return h & 0x800 ? 0x2C : 0x18;
    if (t == 0x2000)
        return 0x1C;
    if (t == 0x1000)
        return h & 0x800 ? 0x24 + 0x30 * k : 0x14 + 0x18 * k;
    ab_fail(c, "unknown prim 0x%x", h);
}

void ab_cell_directory(ab_ctx *c, const uint8_t *d, size_t n, ab_cells *out)
{
    if (n < 4)
        ab_fail(c, "cell directory: no count");
    uint32_t count = ab_rd_u32(d);
    if (4 + 4 * (uint64_t)count > n)
        ab_fail(c, "cell directory: %u words run past the data", count);
    out->count = count;
    out->start = ab_alloc(c, sizeof(uint32_t) * (count + 1));
    out->end = ab_alloc(c, sizeof(uint32_t) * (count + 1));
    out->flags = ab_alloc(c, sizeof(uint32_t) * (count + 1));
    out->present = ab_alloc(c, count + 1);
    memset(out->present, 0, count + 1);
    uint64_t size = 4 + 4 * (uint64_t)count;
    for (uint32_t uid = 0; uid < count; uid++) {
        uint32_t word = ab_rd_u32(d + 4 + 4 * uid);
        if (!word)
            continue;
        uint32_t off = word & 0x1FFFFFFF;
        if ((uint64_t)off + 0x1C > n)
            ab_fail(c, "cell %u runs past the data", uid);
        size_t at = (size_t)off + 0x1C;
        int16_t np = (int16_t)ab_rd_u16(d + off + 0x18);
        for (int i = 0; i < np; i++)
            at += cell_prim_size(c, d, n, at);
        out->present[uid] = 1;
        out->start[uid] = off;
        out->end[uid] = (uint32_t)at;
        out->flags[uid] = word >> 29;
        if (at > size)
            size = at;
    }
    out->size = (uint32_t)size;
}

/* ---- the load map ---- */

ab_json *ab_area_load_map_json(ab_ctx *c, const ab_level *lv)
{
    ab_json *a = ab_j_arr(c);
    for (int i = 0; i < lv->nrows; i++) {
        const ab_lrow *r = &lv->rows[i];
        ab_json *o = ab_j_obj(c);
        ab_j_set(o, "address", ab_j_str(c, ab_fmt(c, "0x%x", r->addr)));
        ab_j_set(o, "file", ab_j_str(c, r->label));
        ab_j_set(o, "file_offset", ab_j_str(c, ab_fmt(c, "0x%x", r->foff)));
        ab_j_set(o, "bytes", ab_j_int(c, r->size));
        ab_j_push(a, o);
    }
    return a;
}

ab_json *ab_area_block_info_json(ab_ctx *c, const ab_level *lv)
{
    ab_view sec = ab_index_descriptor(c, lv->area + 4);
    const uint8_t *nested = sec.p + 0x100 + 0x70 * lv->sub;
    ab_json *o = ab_j_obj(c);
    /* the DiscCapture holds INDEX.IDX sector area + 4 at D_00289BC0 */
    ab_j_set(o, "rambuf", ab_j_str(c, "equal to the disc sector"));
    ab_j_set(o, "chunk", ab_j_str(c, ab_fmt(c, "chunk%02d", lv->area + 4)));
    ab_j_set(o, "nested", ab_j_str(c, ab_fmt(c, "chunk%02d.n%d", lv->area + 4, lv->sub)));
    ab_j_set(o, "resident", ab_j_str(c, ab_fmt(c, "0x%x", ab_rd_u32(nested + 0x14))));
    ab_j_set(o, "top_cursor", ab_j_str(c, ab_fmt(c, "0x%x", ab_level_u32(lv, D_0028A73C))));
    ab_j_set(o, "nested_cursor", ab_j_str(c, ab_fmt(c, "0x%x", ab_level_u32(lv, D_0028A740))));
    ab_json *s = ab_j_arr(c);
    uint32_t nsec = (uint32_t)ab_rd_u16(nested + 0x0C) + ab_rd_u16(nested + 0x0E);
    for (uint32_t k = 0; k < nsec; k++) {
        if (0x28 + 8 * (size_t)k > 0x70)
            ab_fail(c, "nested section %u is outside the block", k);
        ab_json *p = ab_j_arr(c);
        ab_j_push(p, ab_j_int(c, ab_rd_u32(nested + 0x20 + 8 * k)));
        ab_j_push(p, ab_j_int(c, ab_rd_u32(nested + 0x24 + 8 * k)));
        ab_j_push(s, p);
    }
    ab_j_set(o, "sections", s);
    return o;
}

const char *ab_area_capture_name(ab_ctx *c, const ab_level *lv)
{
    return ab_fmt(c, "disc_area%02d_sub%d_0x%x", lv->area, lv->sub, lv->cursor);
}

const char *ab_area_label_of(ab_ctx *c, const ab_level *lv, uint32_t addr)
{
    const ab_lrow *r = ab_level_locate(lv, addr);
    if (!r)
        ab_fail(c, "0x%x is not in the %s load map", addr, lv->profile);
    return r->label;
}

int ab_area_label_order(const ab_level *lv, const char *label)
{
    for (int i = 0; i < lv->nrows; i++)
        if (!strcmp(lv->rows[i].label, label))
            return i;
    return lv->nrows;
}

/* ---- collision, manifest ---- */

const char *ab_area_abs(ab_ctx *c, const char *rel)
{
    char buf[PATH_MAX];
    const char *root = realpath(ab_out_dir(c), buf) ? buf : ab_out_dir(c);
    if (ab_is_mem(rel)) {        /* "mem:X" stands for the port's build/X, beside the output folder */
        const char *slash = strrchr(root, '/');
        return ab_fmt(c, "%.*s/build/%s", slash ? (int)(slash - root) : (int)strlen(root), root,
                      rel + sizeof AB_MEM - 1);
    }
    return ab_fmt(c, "%s/%s", root, rel);
}

void ab_area_manifest(ab_ctx *c, const char *dir, const char *key, const char *value, ab_lines *log)
{
    const char *rel = ab_fmt(c, "%s/scene.txt", dir);
    ab_lines L;
    if (ab_out_exists(c, rel))
        ab_lines_read(&L, c, rel);
    else
        ab_lines_init(&L, c);
    const char *pre = ab_fmt(c, "%s ", key);
    const char *const P[] = {pre};
    ab_lines_drop_prefix(&L, P, 1);
    ab_lines_push(&L, ab_fmt(c, "%s %s", key, value));
    ab_lines_write(&L, rel);
    if (log)
        ab_lines_push(log, ab_fmt(c, "manifest: %s: %s %s", ab_area_abs(c, rel), key, value));
}

/* export_area02_level.grid_extent: the end of the grid section D_0028A598 names */
static int64_t grid_end(ab_ctx *c, const ab_level *lv, uint32_t grid)
{
    const uint8_t *hdr = ab_level_read(c, lv, grid, 0x28).p;
    int64_t offs[9];
    for (int k = 0; k < 9; k++)
        offs[k] = ab_rd_u32(hdr + 4 * k);
    int64_t nodes = (int16_t)ab_rd_u16(hdr + 0x24);
    int64_t cand[5] = {offs[8] + 64 * nodes, offs[6] + 24 * nodes, offs[0] + 12 * offs[1], offs[2] + 12 * offs[3],
                       offs[4] + 2 * offs[5]};
    int64_t mx = cand[0];
    for (int k = 1; k < 5; k++)
        if (cand[k] > mx)
            mx = cand[k];
    return (int64_t)grid + mx;
}

/* the EMCL written, its "wrote" and manifest lines, the report object */
static ab_json *collision_report(ab_ctx *c, const char *rel_emcl, const ab_buf *emcl, ab_lines *log, const char *tail,
                                 ab_json *files, ab_json *grid_header)
{
    ab_write_buf(c, rel_emcl, emcl);
    ab_lines_push(log, ab_fmt(c, "wrote %s %s", ab_area_abs(c, rel_emcl), tail));
    const char *slash = strrchr(rel_emcl, '/');
    const char *dir = slash ? ab_fmt(c, "%.*s", (int)(slash - rel_emcl), rel_emcl) : ".";
    ab_area_manifest(c, dir, "collision", slash ? slash + 1 : rel_emcl, log);
    ab_json *o = ab_j_obj(c), *la = ab_j_arr(c);
    for (size_t i = 0; i < log->n; i++)
        ab_j_push(la, ab_j_str(c, log->l[i]));
    ab_j_set(o, "files", files);
    ab_j_set(o, "grid_header", grid_header);
    ab_j_set(o, "log", la);
    ab_j_set(o, "sha256", ab_j_str(c, ab_sha256_hex(c, emcl->p, emcl->n)));
    return o;
}

static ab_json *collision_section(ab_ctx *c, const ab_level *lv, const char *rel_emcl, int relaxed)
{
    uint32_t grid = ab_level_u32(lv, D_0028A598);
    int64_t end = grid_end(c, lv, grid);
    ab_json *labels = ab_j_arr(c);
    const ab_lrow *prev = NULL;
    for (int i = 0; i < lv->nrows; i++) {
        const ab_lrow *r = &lv->rows[i];
        if (!((int64_t)r->addr < end && (int64_t)r->addr + r->size > grid))
            continue;
        if (!prev && r->addr > grid)
            ab_fail(c, "grid section not inside mapped files");
        if (prev && prev->addr + prev->size != r->addr)
            ab_fail(c, "the files holding the grid are not contiguous in RAM");
        ab_j_push(labels, ab_j_str(c, r->label));
        prev = r;
    }
    if (!prev)
        ab_fail(c, "grid section not inside mapped files");
    ab_view sec = ab_level_read(c, lv, grid, (size_t)(end - grid));
    ab_lines log;
    ab_lines_init(&log, c);
    ab_buf emcl;
    const char *tail = relaxed ? ab_collision_bake_bytes_relaxed(c, sec.p, sec.n, &emcl, &log)
                               : ab_collision_bake_bytes(c, sec.p, sec.n, &emcl, &log);
    return collision_report(c, rel_emcl, &emcl, &log, tail, labels, ab_j_str(c, ab_fmt(c, "0x%x", grid)));
}

ab_json *ab_area_collision_section(ab_ctx *c, const ab_level *lv, const char *rel_emcl)
{
    return collision_section(c, lv, rel_emcl, 0);
}

ab_json *ab_area_collision_section_relaxed(ab_ctx *c, const ab_level *lv, const char *rel_emcl)
{
    return collision_section(c, lv, rel_emcl, 1);
}

ab_json *ab_area_collision(ab_ctx *c, const ab_level *lv, const char *rel_emcl)
{
    uint32_t grid = ab_level_u32(lv, D_0028A598);
    int64_t end = grid_end(c, lv, grid);
    const char **files = ab_alloc(c, sizeof(char *) * ((size_t)lv->nrows + 1));
    int nf = 0;
    uint32_t first = 0;
    for (int i = 0; i < lv->nrows; i++) {
        const ab_lrow *r = &lv->rows[i];
        if ((int64_t)r->addr < end && (int64_t)r->addr + r->size > grid && r->foff == 0) {
            if (!nf)
                first = r->addr;
            files[nf++] = r->file;
        }
    }
    if (!nf || first > grid)
        ab_fail(c, "the collision grid 0x%x is not at the start of a mapped file", grid);
    ab_lines log;
    ab_lines_init(&log, c);
    ab_buf emcl;
    const char *tail = ab_collision_bake(c, files, nf, &emcl, &log);
    ab_json *fa = ab_j_arr(c);
    for (int i = 0; i < nf; i++) {
        const char *s = strrchr(files[i], '/');
        ab_j_push(fa, ab_j_str(c, s ? s + 1 : files[i]));
    }
    return collision_report(c, rel_emcl, &emcl, &log, tail, fa, ab_j_int(c, grid));
}
