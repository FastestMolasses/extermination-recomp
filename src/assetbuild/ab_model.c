/* ab_model.c - see ab_model.h. */
#include "ab_model.h"
#include "ab_gs.h"
#include "ab_gsworld.h"
#include "ab_tex.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define NO_TEX 0xFFFFFFFFu
#define REC 64

/* ---- the block walk (export_native._walk_blob_blocks over d[off:]) ---- */

typedef struct { const uint8_t *p; size_t n; } payload;

static int walk_blocks(ab_ctx *c, ab_view d, size_t off, payload **out, uint32_t *nodes)
{
    ab_view h = ab_sub(c, d, off, 16);
    uint32_t nblocks = ab_rd_u32(h.p), size = ab_rd_u32(h.p + 12);
    if (nodes)
        *nodes = ab_rd_u32(h.p + 8);
    payload *v = ab_alloc(c, sizeof(payload) * ((size_t)nblocks + 1));
    int n = 0;
    size_t o = 0x48;
    while (o + 8 <= size && (uint32_t)n < nblocks) {
        ab_view w = ab_sub(c, d, off + o, 8);
        uint32_t w0 = ab_rd_u32(w.p), w1 = ab_rd_u32(w.p + 4);
        if (w0 == 0x01000404 && (w1 >> 24) == 0x6C) {
            uint32_t num = (w1 >> 16) & 0xFF, qw = num ? num : 256;
            size_t at = off + o + 8, len = (size_t)qw * 16;
            if (at > d.n)
                at = d.n;
            if (at + len > d.n)
                len = d.n - at;
            v[n].p = d.p + at;
            v[n++].n = len;
            o += 8 + (size_t)qw * 16;
        } else {
            o += 4;
        }
    }
    *out = v;
    return n;
}

/* ---- welded vertices ---- */

static void mesh_init(ab_ctx *c, ab_mesh *m)
{
    memset(m, 0, sizeof *m);
    m->c = c;
    m->nw = 4096;
    m->wkeys = ab_alloc(c, sizeof(char *) * (size_t)m->nw);
    m->wvals = ab_alloc(c, sizeof(int) * (size_t)m->nw);
}

/* Python's round(x, nd) as a weld-key component: the correctly rounded decimal (printf rounds the
   exact binary value, as CPython's dtoa does); -0 equals 0; a NaN never equals anything */
static int key_round(char *b, size_t cap, double x, int nd, int *nan_serial)
{
    if (isnan(x))
        return snprintf(b, cap, "nan%d|", (*nan_serial)++);
    int n = snprintf(b, cap, "%.*f|", nd, x);
    if (b[0] == '-') {
        int zero = 1;
        for (int i = 1; b[i] != '|'; i++)
            if (b[i] != '0' && b[i] != '.')
                zero = 0;
        if (zero) {
            memmove(b, b + 1, (size_t)n);
            n--;
        }
    }
    return n;
}

/* an exact float component (tuple(c) in the key) */
static int key_exact(char *b, size_t cap, double x, int *nan_serial)
{
    if (isnan(x))
        return snprintf(b, cap, "nan%d|", (*nan_serial)++);
    if (x == 0)
        x = 0;
    return snprintf(b, cap, "%a|", x);
}

static uint32_t fnv(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; s++)
        h = (h ^ (uint8_t)*s) * 16777619u;
    return h;
}

static int weld(ab_mesh *m, const char *key, const double *p, const double *nrm, uint32_t bone, const double *uv,
                uint32_t t)
{
    if ((m->nv + 1) * 2 > m->nw) {
        int ns = m->nw * 2;
        char **k = ab_alloc(m->c, sizeof(char *) * (size_t)ns);
        int *v = ab_alloc(m->c, sizeof(int) * (size_t)ns);
        for (int i = 0; i < m->nw; i++)
            if (m->wkeys[i]) {
                uint32_t h = fnv(m->wkeys[i]) & (uint32_t)(ns - 1);
                while (k[h])
                    h = (h + 1) & (uint32_t)(ns - 1);
                k[h] = m->wkeys[i];
                v[h] = m->wvals[i];
            }
        m->wkeys = k;
        m->wvals = v;
        m->nw = ns;
    }
    uint32_t h = fnv(key) & (uint32_t)(m->nw - 1);
    while (m->wkeys[h]) {
        if (!strcmp(m->wkeys[h], key))
            return m->wvals[h];
        h = (h + 1) & (uint32_t)(m->nw - 1);
    }
    if (m->nv == m->capv) {
        m->capv = m->capv ? m->capv * 2 : 1024;
        m->pos = ab_realloc(m->c, m->pos, sizeof(double) * 3 * (size_t)m->capv);
        m->nrm = ab_realloc(m->c, m->nrm, sizeof(double) * 3 * (size_t)m->capv);
        m->uv = ab_realloc(m->c, m->uv, sizeof(double) * 2 * (size_t)m->capv);
        m->bone = ab_realloc(m->c, m->bone, sizeof(uint32_t) * (size_t)m->capv);
        m->tex = ab_realloc(m->c, m->tex, sizeof(uint32_t) * (size_t)m->capv);
    }
    int i = m->nv++;
    memcpy(m->pos + 3 * i, p, sizeof(double) * 3);
    memcpy(m->nrm + 3 * i, nrm, sizeof(double) * 3);
    memcpy(m->uv + 2 * i, uv, sizeof(double) * 2);
    m->bone[i] = bone;
    m->tex[i] = t;
    m->wkeys[h] = ab_strdup(m->c, key);
    m->wvals[h] = i;
    return i;
}

static void tri(ab_mesh *m, int a, int b, int c3)
{
    if (m->ntri + 3 > m->captri) {
        m->captri = m->captri ? m->captri * 2 : 3072;
        m->tri = ab_realloc(m->c, m->tri, sizeof(uint32_t) * (size_t)m->captri);
    }
    m->tri[m->ntri++] = (uint32_t)a;
    m->tri[m->ntri++] = (uint32_t)b;
    m->tri[m->ntri++] = (uint32_t)c3;
}

/* tex_of: the first-use texture table (CLD cleared); psm0: export_props' make_tex_of also takes
   PSM 0 */
static uint32_t tex_of(ab_mesh *m, uint64_t q, int psm0)
{
    uint64_t key = q & AB_CLD_MASK;
    for (int i = 0; i < m->ntk; i++)
        if (m->tkeys[i] == key)
            return m->tvals[i];
    ab_tex0f f = ab_tex0_fields(key);
    uint32_t ti;
    if (!(f.psm == 0x13 || f.psm == 0x14 || (psm0 && f.psm == 0)) || f.tw < 4 || f.tw > 10 || f.th < 4 ||
        f.th > 10) {
        ti = NO_TEX;
    } else {
        if (m->ntex == m->captex) {
            m->captex = m->captex ? m->captex * 2 : 16;
            m->texes = ab_realloc(m->c, m->texes, sizeof(ab_mtex) * (size_t)m->captex);
        }
        ti = (uint32_t)m->ntex;
        m->texes[m->ntex++] = (ab_mtex){key, f.tbp, f.tbw, f.psm, f.tw, f.th, f.cbp};
    }
    if (m->ntk == m->captk) {
        m->captk = m->captk ? m->captk * 2 : 32;
        m->tkeys = ab_realloc(m->c, m->tkeys, sizeof(uint64_t) * (size_t)m->captk);
        m->tvals = ab_realloc(m->c, m->tvals, sizeof(uint32_t) * (size_t)m->captk);
    }
    m->tkeys[m->ntk] = key;
    m->tvals[m->ntk++] = ti;
    return ti;
}

static double f32(const uint8_t *p) { return (double)ab_rd_f32(p); }

static int record_ends(const uint8_t *r)
{
    double w = f32(r + 0x3C);
    return fabs(fabs(w) - 1.0) > 0.25;
}

/* ---- load_mesh_sections ---- */

void ab_mesh_skinned(ab_ctx *c, ab_mesh *m, ab_view d)
{
    ab_mesh_skinned_order(c, m, d, 0);
}

void ab_mesh_skinned_order(ab_ctx *c, ab_mesh *m, ab_view d, int strip_order)
{
    static const uint8_t first[8] = {0x04, 0x04, 0x00, 0x01, 0x00, 0x80, 0x80, 0x6C};
    mesh_init(c, m);
    if (d.n < 0x50 || ab_rd_u32(d.p) >= 0x1000 || memcmp(d.p + 0x48, first, 8))
        ab_fail(c, "skinned mesh: not the raw block form (the packed form is not ported)");
    payload *pl;
    uint32_t nodes;
    int np = walk_blocks(c, d, 0, &pl, &nodes);
    if (!np)
        ab_fail(c, "no skinned-mesh blocks found");
    int nan_serial = 0;
    for (int k = 0; k < np; k++) {
        int *run = ab_alloc(c, sizeof(int) * (pl[k].n / REC + 1));
        int nrun = 0;
        for (size_t r = 0; r + REC <= pl[k].n; r += REC) {
            const uint8_t *q = pl[k].p + r;
            if (record_ends(q))
                break;
            uint32_t wbits = ab_rd_u32(q + 0x3C), slot = (wbits & 0x3FF) >> 3;
            if (slot < 2 && nodes != 1)
                continue;
            if ((int)slot > m->max_slot)
                m->max_slot = (int)slot;
            double pos[3] = {f32(q + 0x30), f32(q + 0x34), f32(q + 0x38)};
            double nrm[3] = {f32(q + 0x20), f32(q + 0x24), f32(q + 0x28)};
            double uv[2] = {f32(q + 0x10), f32(q + 0x14)};
            uint32_t t = tex_of(m, ab_rd_u64(q), 0);
            char key[512];
            int n = 0;
            for (int i = 0; i < 3; i++)
                n += key_round(key + n, sizeof key - (size_t)n, pos[i], 4, &nan_serial);
            for (int i = 0; i < 3; i++)
                n += key_round(key + n, sizeof key - (size_t)n, nrm[i], 3, &nan_serial);
            n += snprintf(key + n, sizeof key - (size_t)n, "%u|", slot);
            for (int i = 0; i < 2; i++)
                n += key_round(key + n, sizeof key - (size_t)n, uv[i], 5, &nan_serial);
            snprintf(key + n, sizeof key - (size_t)n, "%u", t);
            int vi = weld(m, key, pos, nrm, slot, uv, t);
            int restart = (wbits & 0x8000) != 0;
            run[nrun++] = vi;
            if (nrun >= 3 && !restart) {
                int a = run[nrun - 3], b = run[nrun - 2], cc = run[nrun - 1];
                if (a != b && b != cc && a != cc) {
                    if (strip_order || (nrun & 1) == 0)
                        tri(m, a, b, cc);
                    else
                        tri(m, b, a, cc);
                }
            }
        }
    }
}

/* ---- export_props: model_tris / model_tris_slots, the placed and node-local builders ---- */

typedef struct { double pos[3], attr[3], uv[2]; uint32_t slot; } corner;

static int same_pos(const corner *a, const corner *b)
{
    return a->pos[0] == b->pos[0] && a->pos[1] == b->pos[1] && a->pos[2] == b->pos[2];
}

/* mode: LM_NODES (node-local, bone = the record's slot, exact attr key), LM_PLACED (identity
   placement, bone 0), LM_ATTACH (export_props.build_attached_player: bone = `node`, the attr
   rounded to 3 places in the key as load_mesh_sections' normals are), LM_EXACT (as LM_NODES with
   the position and uv exact in the key too) */
enum { LM_NODES, LM_PLACED, LM_ATTACH, LM_EXACT };

static void library_mesh(ab_ctx *c, ab_mesh *m, ab_view lib, size_t off, int mode, uint32_t node)
{
    int placed = mode == LM_PLACED;
    payload *pl;
    int np = walk_blocks(c, lib, off, &pl, NULL);
    int nan_serial = 0;
    for (int k = 0; k < np; k++) {
        corner run[3];
        int nrun = 0;
        for (size_t r = 0; r + REC <= pl[k].n; r += REC) {
            const uint8_t *q = pl[k].p + r;
            if (record_ends(q))
                break;
            uint32_t wbits = ab_rd_u32(q + 0x3C);
            corner cn = {{f32(q + 0x30), f32(q + 0x34), f32(q + 0x38)},
                         {f32(q + 0x20), f32(q + 0x24), f32(q + 0x28)},
                         {f32(q + 0x10), f32(q + 0x14)},
                         (wbits & 0x3FF) >> 3};
            if (nrun == 3) {
                run[0] = run[1];
                run[1] = run[2];
                nrun = 2;
            }
            run[nrun++] = cn;
            if ((wbits & 0x8000) || nrun != 3)
                continue;
            if (same_pos(&run[0], &run[1]) || same_pos(&run[1], &run[2]) || same_pos(&run[0], &run[2]))
                continue;
            uint32_t t = tex_of(m, ab_rd_u64(q), 1);
            int ids[3];
            for (int j = 0; j < 3; j++) {
                double p[3];
                if (placed) {
                    /* lvl.mat_apply(IDENT34, p), the same double expression */
                    const double *v = run[j].pos;
                    p[0] = 1.0 * v[0] + 0.0 * v[1] + 0.0 * v[2] + 0.0;
                    p[1] = 0.0 * v[0] + 1.0 * v[1] + 0.0 * v[2] + 0.0;
                    p[2] = 0.0 * v[0] + 0.0 * v[1] + 1.0 * v[2] + 0.0;
                } else {
                    memcpy(p, run[j].pos, sizeof p);
                }
                char key[512];
                int n = 0;
                for (int i = 0; i < 3; i++)
                    n += mode == LM_EXACT ? key_exact(key + n, sizeof key - (size_t)n, p[i], &nan_serial)
                                          : key_round(key + n, sizeof key - (size_t)n, p[i], 4, &nan_serial);
                for (int i = 0; i < 3; i++)
                    n += mode == LM_ATTACH ? key_round(key + n, sizeof key - (size_t)n, run[j].attr[i], 3, &nan_serial)
                                           : key_exact(key + n, sizeof key - (size_t)n, run[j].attr[i], &nan_serial);
                uint32_t bone = mode == LM_ATTACH ? node : placed ? 0 : run[j].slot;
                if (!placed)
                    n += snprintf(key + n, sizeof key - (size_t)n, "%u|", bone);
                for (int i = 0; i < 2; i++)
                    n += mode == LM_EXACT ? key_exact(key + n, sizeof key - (size_t)n, run[j].uv[i], &nan_serial)
                                          : key_round(key + n, sizeof key - (size_t)n, run[j].uv[i], 5, &nan_serial);
                snprintf(key + n, sizeof key - (size_t)n, "%u", t);
                ids[j] = weld(m, key, p, run[j].attr, bone, run[j].uv, t);
            }
            if ((wbits >> 14) & 1)
                tri(m, ids[2], ids[1], ids[0]);
            else
                tri(m, ids[2], ids[0], ids[1]);
        }
    }
}

void ab_mesh_placed(ab_ctx *c, ab_mesh *m, ab_view lib, uint32_t id)
{
    mesh_init(c, m);
    uint32_t n = ab_u32(c, lib, 0);
    if (id >= n)
        return;     /* the Python prints "out of range" and skips the model */
    library_mesh(c, m, lib, ab_u32(c, lib, 4 + 4 * (size_t)id), LM_PLACED, 0);
}

void ab_mesh_nodes(ab_ctx *c, ab_mesh *m, ab_view lib, size_t offset)
{
    mesh_init(c, m);
    library_mesh(c, m, lib, offset, LM_NODES, 0);
}

void ab_mesh_nodes_exact(ab_ctx *c, ab_mesh *m, ab_view lib, size_t offset)
{
    mesh_init(c, m);
    library_mesh(c, m, lib, offset, LM_EXACT, 0);
}

void ab_mesh_attach_begin(ab_mesh *m)
{
    memset(m->wkeys, 0, sizeof(char *) * (size_t)m->nw);
    memset(m->wvals, 0, sizeof(int) * (size_t)m->nw);
    if (m->captk < m->ntex + 1) {
        m->captk = m->ntex + 1;
        m->tkeys = ab_realloc(m->c, m->tkeys, sizeof(uint64_t) * (size_t)m->captk);
        m->tvals = ab_realloc(m->c, m->tvals, sizeof(uint32_t) * (size_t)m->captk);
    }
    for (int i = 0; i < m->ntex; i++) {
        m->tkeys[i] = m->texes[i].key;
        m->tvals[i] = (uint32_t)i;
    }
    m->ntk = m->ntex;
}

void ab_mesh_attach(ab_ctx *c, ab_mesh *m, ab_view lib, uint32_t model, uint32_t node)
{
    uint32_t n = ab_u32(c, lib, 0);
    if (model >= n)
        ab_fail(c, "attachment model %u: the library has %u", model, n);
    library_mesh(c, m, lib, ab_u32(c, lib, 4 + 4 * (size_t)model), LM_ATTACH, node);
}

/* ---- textures and the EMD3 file ---- */

void ab_mesh_texels(ab_ctx *c, const ab_mesh *m, const uint8_t *lm, ab_mtexel *ent, ab_buf *blob)
{
    for (int i = 0; i < m->ntex; i++) {
        size_t n;
        uint8_t *px = ab_tex_decode_as(c, lm, m->texes[i].key, AB_TEXF_ALPHA2 | AB_TEXF_T8_ELSE, &n);
        ent[i] = (ab_mtexel){1u << m->texes[i].tw, 1u << m->texes[i].th, (uint32_t)blob->n};
        ab_put(blob, px, n);
    }
}

void ab_mesh_texels_lvl(ab_ctx *c, const ab_mesh *m, const uint8_t *lm, ab_mtexel *ent, ab_buf *blob)
{
    for (int i = 0; i < m->ntex; i++) {
        const ab_mtex *t = &m->texes[i];
        uint32_t w = 1u << t->tw, h = 1u << t->th;
        ent[i] = (ab_mtexel){w, h, (uint32_t)blob->n};
        if (t->psm != 0) {
            size_t n;
            uint8_t *px = ab_tex_decode_as(c, lm, t->key, AB_TEXF_ALPHA2 | AB_TEXF_T8_ELSE, &n);
            ab_put(blob, px, n);
            continue;
        }
        /* export_level.read_psmct32_rgba: its third psmct32_word argument is the width in pixels
           (max(tbw, 1) * 64), passed where a page count belongs; kept */
        int ppr = (t->tbw > 1 ? t->tbw : 1) * 64;
        for (uint32_t y = 0; y < h; y++)
            for (uint32_t x = 0; x < w; x++) {
                size_t a = (size_t)t->tbp * 256 + (size_t)ab_gs_psmct32_word((int)x, (int)y, ppr) * 4;
                if (a + 4 <= AB_GS_LOCALMEM) {
                    uint8_t px[4] = {lm[a], lm[a + 1], lm[a + 2], (uint8_t)(lm[a + 3] >= 0x80 ? 255 : lm[a + 3] * 2)};
                    ab_put(blob, px, 4);
                } else {
                    static const uint8_t black[4] = {0, 0, 0, 0xFF};
                    ab_put(blob, black, 4);
                }
            }
    }
}

static void put_identity(ab_buf *b)
{
    for (int col = 0; col < 4; col++)
        for (int r = 0; r < 4; r++)
            ab_put_f32(b, col == r ? 1.0f : 0.0f);
}

void ab_emdl_write(ab_ctx *c, ab_buf *out, const ab_mesh *m, const int32_t *parents, int nparents, int bones,
                   const float *pal, int nframes, float fps, const ab_emdl_clip_t *clips, int nclips,
                   const ab_mtexel *ent, const ab_buf *blob, uint32_t flags)
{
    (void)c;
    ab_put(out, "EMD3", 4);
    ab_put_u32(out, (uint32_t)bones + 1);
    ab_put_u32(out, (uint32_t)m->nv);
    ab_put_u32(out, (uint32_t)m->ntri);
    ab_put_u32(out, (uint32_t)nframes);
    ab_put_f32(out, fps);
    ab_put_u32(out, (uint32_t)m->ntex);
    ab_put_u32(out, flags);
    ab_put_u32(out, (uint32_t)nclips);
    for (int b = 0; b < bones; b++) {
        int32_t p = b < nparents ? parents[b] : -1;
        ab_put_i32(out, p >= 0 && p < bones ? p : -1);
    }
    ab_put_i32(out, -1);
    for (int i = 0; i < m->ntex; i++) {
        ab_put_u32(out, ent[i].w);
        ab_put_u32(out, ent[i].h);
        ab_put_u32(out, ent[i].off);
        ab_put_u32(out, 0);
    }
    for (int i = 0; i < nclips; i++) {
        ab_put_u32(out, clips[i].id);
        ab_put_u32(out, clips[i].first);
        ab_put_u32(out, clips[i].count);
        ab_put_f32(out, clips[i].fps);
    }
    for (int v = 0; v < m->nv; v++) {
        for (int i = 0; i < 3; i++)
            ab_put_f32(out, (float)m->pos[3 * v + i]);
        for (int i = 0; i < 3; i++)
            ab_put_f32(out, (float)m->nrm[3 * v + i]);
        for (int i = 0; i < 2; i++)
            ab_put_f32(out, (float)m->uv[2 * v + i]);
        uint32_t b = m->bone[v], vflags = b & 0xFF000000u, s = b & 0x00FFFFFFu;
        ab_put_u32(out, (s < (uint32_t)bones ? s : (uint32_t)bones) | vflags);
        ab_put_u32(out, m->tex[v] < (uint32_t)m->ntex ? m->tex[v] : NO_TEX);
    }
    for (int i = 0; i < m->ntri; i++)
        ab_put_u32(out, m->tri[i]);
    for (int f = 0; f < nframes; f++) {
        for (int b = 0; b < bones; b++)
            for (int k = 0; k < 16; k++)
                ab_put_f32(out, pal[((size_t)f * bones + b) * 16 + k]);
        put_identity(out);
    }
    ab_put(out, blob->p, blob->n);
}

void ab_emdl_static(ab_ctx *c, ab_buf *out, const ab_mesh *m, const int32_t *parents, int bones,
                    const uint8_t *lm, uint32_t flags)
{
    ab_mtexel *ent = ab_alloc(c, sizeof(ab_mtexel) * ((size_t)m->ntex + 1));
    ab_buf blob;
    ab_buf_init(&blob, c);
    ab_mesh_texels(c, m, lm, ent, &blob);
    float *pal = ab_alloc(c, sizeof(float) * 16 * ((size_t)bones + 1));
    for (int b = 0; b < bones; b++)
        for (int k = 0; k < 4; k++)
            pal[(size_t)b * 16 + 5 * k] = 1.0f;
    ab_emdl_clip_t clip = {0, 0, 1, 30.0f};
    ab_emdl_write(c, out, m, parents, bones, bones, pal, 1, 30.0f, &clip, 1, ent, &blob, flags);
}

int ab_skeleton(ab_ctx *c, ab_view model, int32_t *parents, const uint8_t **bind, int cap)
{
    int count = ab_sub(c, model, 8, 1).p[0];
    uint32_t base = ab_u32(c, model, 0xC);
    if (count > cap)
        ab_fail(c, "skeleton: %d nodes", count);
    for (int i = 0; i < count; i++) {
        size_t rec = base + 0x50 * (size_t)i;
        parents[i] = (int16_t)ab_u16(c, model, rec + 4);
        bind[i] = ab_sub(c, model, rec + 0x10, 64).p;
    }
    return count;
}

static uint32_t bits_at(const uint8_t *buf, int bit, int width)
{
    uint32_t v = 0;
    int out = 0;
    while (out < width) {
        int in = bit & 7, take = 8 - in < width - out ? 8 - in : width - out;
        v |= (uint32_t)((buf[bit >> 3] >> in) & ((1 << take) - 1)) << out;
        bit += take;
        out += take;
    }
    return v;
}

int ab_channel_keys(ab_ctx *c, ab_view d, size_t table, int bone, int rot, ab_ckey **out)
{
    size_t off = table + ab_u32(c, d, table + 4 * (size_t)bone);
    int n = 0, cap = 16;
    ab_ckey *k = ab_alloc(c, sizeof(ab_ckey) * (size_t)cap);
    for (;;) {
        if (off + 12 > d.n)
            ab_fail(c, "truncated animation key stream");
        const uint8_t *raw = d.p + off;
        uint16_t flags = ab_rd_u16(raw + 8), time = ab_rd_u16(raw + 10);
        if (n == cap) {
            cap *= 2;
            k = ab_realloc(c, k, sizeof(ab_ckey) * (size_t)cap);
        }
        if (time == 0xFFFF) {
            if (!n)
                ab_fail(c, "animation key stream starts with its terminal key");
            k[n] = k[n - 1];
            k[n].time = time;
            k[n++].hold = 0;
            *out = k;
            return n;
        }
        memset(&k[n], 0, sizeof k[n]);
        int width = rot ? 20 : 26, count = rot ? 4 : 3;
        for (int i = 0; i < count; i++) {
            union { uint32_t u; float f; } x = {bits_at(raw, i * width, width) << (32 - width)};
            k[n].v[i] = x.f;
        }
        k[n].time = time;
        k[n++].hold = (flags & 0x8000) != 0;
        off += 12;
    }
}

/* ---- export_opening_actors.exact_mesh_sections: byte-exact attribute keys ---- */

void ab_mesh_exact(ab_ctx *c, ab_mesh *m, ab_view d)
{
    mesh_init(c, m);
    payload *pl;
    uint32_t nodes;
    int np = walk_blocks(c, d, 0, &pl, &nodes);
    for (int k = 0; k < np; k++) {
        int *run = ab_alloc(c, sizeof(int) * (pl[k].n / REC + 1));
        int nrun = 0;
        for (size_t r = 0; r + REC <= pl[k].n; r += REC) {
            const uint8_t *q = pl[k].p + r;
            if (record_ends(q))
                break;
            uint32_t word = ab_rd_u32(q + 0x3C), bone = (word & 0x3FF) >> 3;
            if (bone < 2 && nodes != 1)
                continue;
            if (bone >= nodes)
                ab_fail(c, "mesh vertex addresses a missing bone");
            uint64_t key = ab_rd_u64(q) & AB_CLD_MASK;
            uint32_t tid = NO_TEX;
            for (int i = 0; i < m->ntk; i++)
                if (m->tkeys[i] == key)
                    tid = m->tvals[i];
            if (tid == NO_TEX) {
                ab_tex0f f = ab_tex0_fields(key);
                if (f.psm != 0x14)
                    ab_fail(c, "opening texture is not the verified PSMT4 format");
                if (m->ntex == m->captex) {
                    m->captex = m->captex ? m->captex * 2 : 16;
                    m->texes = ab_realloc(c, m->texes, sizeof(ab_mtex) * (size_t)m->captex);
                }
                tid = (uint32_t)m->ntex;
                m->texes[m->ntex++] = (ab_mtex){key, f.tbp, f.tbw, f.psm, f.tw, f.th, f.cbp};
                if (m->ntk == m->captk) {
                    m->captk = m->captk ? m->captk * 2 : 32;
                    m->tkeys = ab_realloc(c, m->tkeys, sizeof(uint64_t) * (size_t)m->captk);
                    m->tvals = ab_realloc(c, m->tvals, sizeof(uint32_t) * (size_t)m->captk);
                }
                m->tkeys[m->ntk] = key;
                m->tvals[m->ntk++] = tid;
            }
            if ((int)bone > m->max_slot)
                m->max_slot = (int)bone;
            /* the key: position, normal and uv bytes, the bone, the texture id */
            char kb[128];
            int n = 0;
            static const int spans[3][2] = {{48, 12}, {32, 12}, {16, 8}};
            for (int s = 0; s < 3; s++)
                for (int b = 0; b < spans[s][1]; b++)
                    n += snprintf(kb + n, sizeof kb - (size_t)n, "%02x", q[spans[s][0] + b]);
            snprintf(kb + n, sizeof kb - (size_t)n, "|%u|%u", bone, tid);
            double pos[3] = {f32(q + 0x30), f32(q + 0x34), f32(q + 0x38)};
            double nrm[3] = {f32(q + 0x20), f32(q + 0x24), f32(q + 0x28)};
            double uv[2] = {f32(q + 0x10), f32(q + 0x14)};
            int vi = weld(m, kb, pos, nrm, bone, uv, tid);
            run[nrun++] = vi;
            if (nrun >= 3 && !(word & 0x8000)) {
                int a = run[nrun - 3], b = run[nrun - 2], cc = run[nrun - 1];
                if (a != b && b != cc && a != cc) {
                    if ((nrun & 1) == 0)
                        tri(m, a, b, cc);
                    else
                        tri(m, b, a, cc);
                }
            }
        }
    }
}

/* ---- the welded-mesh pieces for other builders (export_level.MeshBuilder in ab_area.c) ---- */

void ab_mesh_begin(ab_ctx *c, ab_mesh *m) { mesh_init(c, m); }

int ab_mesh_weld(ab_mesh *m, const char *key, const double *p, const double *nrm, uint32_t bone, const double *uv,
                 uint32_t t)
{
    return weld(m, key, p, nrm, bone, uv, t);
}

void ab_mesh_tri(ab_mesh *m, int a, int b, int c3) { tri(m, a, b, c3); }

uint32_t ab_mesh_tex(ab_mesh *m, uint64_t q, int psm0) { return tex_of(m, q, psm0); }

int ab_mesh_key_round(char *b, size_t cap, double x, int nd, int *nan_serial)
{
    return key_round(b, cap, x, nd, nan_serial);
}
