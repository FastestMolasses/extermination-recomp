/* collision (the decomp's tools/export_collision.py with --node-class, over the six AREA11 level
 * files chunk15/f07..f12): scene_snow/snow.emcl, the id-0x44 collision world baked into EMCL, and
 * its scene.txt line. The grid section (found as find_grid_header finds it) is validated as the
 * exporter does (unit plane normals, at least three ring vertices on the plane) and, when valid,
 * goes first with its node classes, rank words and axis rows; then the cell lists' n-gons
 * (collision_probe.find_cell_lists). Vertices are pooled by float equality, as the exporter's dict
 * does (-0.0 and 0.0 are one key). The floor probe only prints and is not run. */
#include "../ab.h"
#include "../ab_text.h"
#include "../ab_collision.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

static const char *const FILES[] = {"chunk15/f07_id52.bin", "chunk15/f08_id4d.bin", "chunk15/f09_id53.bin",
                                    "chunk15/f10_id5b.bin", "chunk15/f11_id4a.bin", "chunk15/f12_id44.bin"};

typedef struct { float v[3]; } vec3;
typedef struct {
    float plane[4];
    uint32_t *idx;      /* pool indices */
    const uint8_t *ens; /* cnt x 3 floats */
    uint32_t cnt;
    uint8_t set, attr, cls;
} cpoly;

typedef struct {
    ab_ctx *c;
    vec3 *v;
    size_t n, cap;
    uint32_t *slot;     /* open addressing over pool indices + 1 */
    size_t mask;
} pool_t;

static uint64_t key_hash(const float v[3])
{
    uint64_t h = 1469598103934665603ull;
    for (int k = 0; k < 3; k++) {
        float x = v[k] == 0.0f ? 0.0f : v[k];   /* -0.0 hashes as 0.0 */
        uint32_t u;
        memcpy(&u, &x, 4);
        h = (h ^ u) * 1099511628211ull;
    }
    return h;
}

static void pool_grow(pool_t *p)
{
    size_t cap = p->mask ? (p->mask + 1) * 2 : 4096;
    uint32_t *s = ab_alloc(p->c, cap * sizeof *s);
    for (size_t i = 0; i < p->n; i++) {
        size_t h = key_hash(p->v[i].v) & (cap - 1);
        while (s[h])
            h = (h + 1) & (cap - 1);
        s[h] = (uint32_t)i + 1;
    }
    p->slot = s;
    p->mask = cap - 1;
}

/* the exporter's intern(): the first pooled vertex equal (==) to v, else a new one */
static uint32_t intern(pool_t *p, const float v[3])
{
    if (!p->mask || (p->n + 1) * 2 > p->mask + 1)
        pool_grow(p);
    size_t h = key_hash(v) & p->mask;
    while (p->slot[h]) {
        const float *q = p->v[p->slot[h] - 1].v;
        if (q[0] == v[0] && q[1] == v[1] && q[2] == v[2])
            return p->slot[h] - 1;
        h = (h + 1) & p->mask;
    }
    if (p->n == p->cap) {
        p->cap = p->cap ? p->cap * 2 : 4096;
        p->v = ab_realloc(p->c, p->v, p->cap * sizeof *p->v);
    }
    memcpy(p->v[p->n].v, v, 12);
    p->slot[h] = (uint32_t)p->n + 1;
    return (uint32_t)p->n++;
}

static long find_grid_header(const uint8_t *d, size_t L)
{
    for (size_t o = 0; o + 0x28 < L; o += 4) {
        uint32_t v[9];
        for (int k = 0; k < 9; k++)
            v[k] = ab_rd_u32(d + o + 4 * k);
        if (v[7] != 0xC)
            continue;
        int16_t n = (int16_t)ab_rd_u16(d + o + 0x24);
        uint32_t offs[5] = {v[0], v[2], v[4], v[6], v[8]};
        if (!(n > 0))
            continue;
        int bad = 0;
        for (int k = 0; k < 5; k++)
            if (!offs[k] || offs[k] & 3 || o + offs[k] >= L)
                bad = 1;
        for (int k = 0; k + 1 < 5; k++)
            if (offs[k] > offs[k + 1])
                bad = 1;
        if (bad)
            continue;
        if (v[1] != (v[2] - v[0]) / 12 || v[5] != (v[6] - v[4]) / 2)
            continue;
        if (o + v[8] + 64 * (uint64_t)n > L)
            continue;
        return (long)o;
    }
    return -1;
}

/* export_area13_level's collision runner: when find_grid_header finds nothing, a header at offset 0
   whose rank tables (+0x18) sit at a halfword-aligned offset, every other signature test kept */
static long find_grid_header_relaxed(ab_ctx *c, const uint8_t *d, size_t L, ab_lines *log)
{
    if (L < 0x28)
        return -1;
    uint32_t v[9];
    for (int k = 0; k < 9; k++)
        v[k] = ab_rd_u32(d + 4 * k);
    int16_t n = (int16_t)ab_rd_u16(d + 0x24);
    uint32_t offs[5] = {v[0], v[2], v[4], v[6], v[8]};
    if (v[7] != 0xC || !(n > 0))
        return -1;
    for (int k = 0; k < 5; k++)
        if (!offs[k] || offs[k] >= L)
            return -1;
    if ((v[0] | v[2] | v[4] | v[8]) & 3 || v[6] & 1)
        return -1;
    for (int k = 0; k + 1 < 5; k++)
        if (offs[k] > offs[k + 1])
            return -1;
    if (v[1] != (v[2] - v[0]) / 12 || v[5] != (v[6] - v[4]) / 2 || v[8] + 64 * (uint64_t)n > L)
        return -1;
    if (log)
        ab_lines_push(log, ab_fmt(c, "grid header at 0 with the rank tables at the halfword-aligned offset %#x", v[6]));
    return 0;
}

static long prim_size(unsigned hdr, unsigned cnt)
{
    unsigned t = hdr & 0xF000, wide = hdr & 0x800;
    if (t == 0x1000)
        return wide ? 0x24 + cnt * 0x30 : 0x14 + cnt * 0x18;
    if (t == 0x2000)
        return 0x1C;
    if (t == 0x4000)
        return wide ? 0x2C : 0x18;
    if (t == 0x8000)
        return wide ? 0x24 : 0x14;
    return -1;
}

/* collision_probe.walk_cell: the cell's prim offsets, or -1 when it does not decode */
static int walk_cell(const uint8_t *d, size_t L, size_t c, size_t *prims, int max)
{
    if (c + 0x1C > L)
        return -1;
    float a[6];
    for (int k = 0; k < 6; k++)
        a[k] = ab_rd_f32(d + c + 4 * k);
    if (!(a[0] <= a[3] && a[1] <= a[4] && a[2] <= a[5]))
        return -1;
    for (int k = 0; k < 6; k++)
        if (!(fabs((double)a[k]) < 1e5))
            return -1;
    int16_t n = (int16_t)ab_rd_u16(d + c + 0x18);
    if (n < 0 || n > 4096 || n > max)
        return -1;
    size_t o = c + 0x1C;
    for (int i = 0; i < n; i++) {
        if (o + 4 > L)
            return -1;
        long sz = prim_size(ab_rd_u16(d + o), d[o + 2]);
        if (sz < 0 || o + (size_t)sz > L)
            return -1;
        prims[i] = o;
        o += (size_t)sz;
    }
    return n;
}

/* validate(): non-unit normals, polys with fewer than three on-plane vertices, and warped polys
   (three or more on the plane, one off it); counts[3] = those, its log line pushed when log is set */
static int validate(const vec3 *verts, const cpoly *polys, size_t n, ab_lines *log, const char *label)
{
    int bad_n = 0, bad_p = 0, warped = 0;
    for (size_t i = 0; i < n; i++) {
        const cpoly *q = &polys[i];
        double sq[3];
        for (int k = 0; k < 3; k++)
            sq[k] = (double)q->plane[k] * q->plane[k];
        if (fabs(sqrt(ab_py_sum(sq, 3)) - 1.0) > 0.01)
            bad_n++;
        uint32_t on = 0;
        double worst = 0;
        for (uint32_t j = 0; j < q->cnt; j++) {
            double pr[3];
            for (int k = 0; k < 3; k++)
                pr[k] = (double)verts[q->idx[j]].v[k] * q->plane[k];
            double dev = fabs(ab_py_sum(pr, 3) - q->plane[3]);
            if (dev <= 0.1)
                on++;
            if (j == 0 || dev > worst)
                worst = dev;
        }
        if (on < 3)
            bad_p++;
        else if (worst > 0.1)
            warped++;
    }
    if (log) {
        char w[48] = "";
        if (warped)
            snprintf(w, sizeof w, ", warped quads: %d", warped);
        ab_lines_push(log, ab_fmt(log->c, "  %s: %zu polys -- non-unit normals: %d, off-plane verts: %d%s", label, n,
                                  bad_n, bad_p, w));
    }
    return bad_n == 0 && bad_p == 0;
}

const char *ab_collision_bake(ab_ctx *c, const char *const *files, int nfiles, ab_buf *out, ab_lines *log)
{
    ab_buf all;
    ab_buf_init(&all, c);
    for (int i = 0; i < nfiles; i++) {
        ab_view f = ab_extract(c, files[i]);
        ab_put(&all, f.p, f.n);
    }
    return ab_collision_bake_bytes(c, all.p, all.n, out, log);
}

static const char *bake_bytes(ab_ctx *c, const uint8_t *d, size_t L, ab_buf *out, ab_lines *log, int relaxed);

const char *ab_collision_bake_bytes(ab_ctx *c, const uint8_t *d, size_t L, ab_buf *out, ab_lines *log)
{
    return bake_bytes(c, d, L, out, log, 0);
}

const char *ab_collision_bake_bytes_a13(ab_ctx *c, const uint8_t *d, size_t L, ab_buf *out, ab_lines *log)
{
    return bake_bytes(c, d, L, out, log, 1);
}

static const char *bake_bytes(ab_ctx *c, const uint8_t *d, size_t L, ab_buf *out, ab_lines *log, int relaxed)
{
    pool_t pool = {c, NULL, 0, 0, NULL, 0};
    cpoly *polys = NULL;
    size_t np = 0, cap = 0;
#define PUSH(q)                                                                                 \
    do {                                                                                        \
        if (np == cap) {                                                                        \
            cap = cap ? cap * 2 : 4096;                                                         \
            polys = ab_realloc(c, polys, cap * sizeof *polys);                                  \
        }                                                                                       \
        polys[np++] = (q);                                                                      \
    } while (0)
    uint32_t flags = 0;
    long gb = find_grid_header(d, L);
    if (gb < 0 && relaxed)
        gb = find_grid_header_relaxed(c, d, L, log);
    size_t gbase = (size_t)gb, rank_count = 0, vcnt = 0, tab_off = 0, node_off = 0, vert_off = 0;
    if (gb >= 0) {
        uint32_t h[9];
        for (int k = 0; k < 9; k++)
            h[k] = ab_rd_u32(d + gbase + 4 * k);
        vert_off = h[0];
        vcnt = h[1];
        size_t en_off = h[2], il_off = h[4];
        tab_off = h[6];
        node_off = h[8];
        int nn = (int16_t)ab_rd_u16(d + gbase + 0x24);
        if (gbase + vert_off + 12 * vcnt > L)
            ab_fail(c, "grid vertices leave the data");
        vec3 *gv = ab_alloc(c, (vcnt ? vcnt : 1) * sizeof *gv);
        for (size_t i = 0; i < vcnt; i++)
            for (int k = 0; k < 3; k++)
                gv[i].v[k] = ab_rd_f32(d + gbase + vert_off + 12 * i + 4 * k);
        cpoly *gp = ab_alloc(c, (size_t)nn * sizeof *gp);
        for (int i = 0; i < nn; i++) {
            size_t o = gbase + node_off + 64 * (size_t)i;
            cpoly *q = &gp[i];
            q->cnt = d[o + 0x18];
            q->attr = d[o + 0x1A];
            q->cls = d[o + 0x1B];
            uint32_t iloff = ab_rd_u32(d + o + 0x1C), enoff = ab_rd_u32(d + o + 0x20);
            for (int k = 0; k < 4; k++)
                q->plane[k] = ab_rd_f32(d + o + 0x24 + 4 * k);
            size_t ia = gbase + il_off + iloff, ea = gbase + en_off + enoff;
            if (ia + 2 * (size_t)q->cnt > L || ea + 12 * (size_t)q->cnt > L)
                ab_fail(c, "grid node %d leaves the data", i);
            q->idx = ab_alloc(c, (q->cnt ? q->cnt : 1) * sizeof *q->idx);
            for (uint32_t k = 0; k < q->cnt; k++) {
                long x = (int16_t)ab_rd_u16(d + ia + 2 * k);
                if (x < 0)
                    x += (long)vcnt;     /* a Python negative index */
                if (x < 0 || (size_t)x >= vcnt)
                    ab_fail(c, "grid node %d: vertex index out of range", i);
                q->idx[k] = (uint32_t)x;
            }
            q->ens = d + ea;
            q->set = 4;
        }
        if (log)
            ab_lines_push(log, ab_fmt(c, "grid section @0x%lX: %zu verts, %d polygon nodes", gb, vcnt, nn));
        uint32_t *remap = ab_alloc(c, (vcnt ? vcnt : 1) * sizeof *remap);
        for (size_t i = 0; i < vcnt; i++)
            remap[i] = intern(&pool, gv[i].v);
        for (size_t i = 0; i < vcnt; i++)
            if (memcmp(pool.v[remap[i]].v, gv[i].v, 12))
                ab_fail(c, "grid vertex %zu: the de-duplicated pool changes its bits", i);
        if (validate(gv, gp, (size_t)nn, log, "grid")) {
            flags |= 1 | 2 | 4 | 8;
            rank_count = (size_t)nn;
            for (int i = 0; i < nn; i++) {
                for (uint32_t k = 0; k < gp[i].cnt; k++)
                    gp[i].idx[k] = remap[gp[i].idx[k]];
                PUSH(gp[i]);
            }
        } else if (log)
            ab_lines_push(log, "  grid validation FAILED -- exporting cells only (flat-floor fallback in the port)");
    } else if (log)
        ab_lines_push(log, "no grid section header found -- exporting cells only (flat-floor fallback in the port)");
    size_t first_cell = np;
    /* the cell lists' n-gons */
    size_t *prims = ab_alloc(c, 4097 * sizeof *prims);
    uint32_t *nz = ab_alloc(c, 4096 * sizeof *nz);
    for (size_t o = 0; o + 8 < L;) {
        uint32_t N = ab_rd_u32(d + o);
        int taken = 0;
        if (N >= 2 && N <= 4096 && o + 4 + 4 * (size_t)N <= L) {
            uint32_t nnz = 0;
            for (uint32_t k = 0; k < N; k++) {
                uint32_t x = ab_rd_u32(d + o + 4 + 4 * k) & 0x3FFFFFFF;
                if (x)
                    nz[nnz++] = x;
            }
            int sorted = 1;
            for (uint32_t k = 1; k < nnz; k++)
                if (nz[k - 1] > nz[k])
                    sorted = 0;
            if (nnz >= 2 && sorted && nz[0] >= 4 + 4 * N && o + nz[nnz - 1] + 0x1C <= L) {
                int ok = 1;
                for (uint32_t k = 0; k < nnz && ok; k++)
                    ok = walk_cell(d, L, o + nz[k], prims, 4096) >= 0;
                if (ok) {
                    for (uint32_t k = 0; k < nnz; k++) {
                        int n = walk_cell(d, L, o + nz[k], prims, 4096);
                        for (int j = 0; j < n; j++) {
                            size_t po = prims[j];
                            if ((ab_rd_u16(d + po) & 0xF000) != 0x1000)
                                continue;
                            unsigned cnt = d[po + 2];
                            if (cnt < 3 || cnt > 64)
                                continue;
                            if (po + 0x14 + 24 * (size_t)cnt > L)
                                ab_fail(c, "a cell n-gon leaves the data");
                            cpoly q;
                            memset(&q, 0, sizeof q);
                            for (int m = 0; m < 4; m++)
                                q.plane[m] = ab_rd_f32(d + po + 4 + 4 * m);
                            q.cnt = cnt;
                            q.idx = ab_alloc(c, cnt * sizeof *q.idx);
                            for (unsigned m = 0; m < cnt; m++) {
                                float v[3];
                                for (int e = 0; e < 3; e++)
                                    v[e] = ab_rd_f32(d + po + 0x14 + 12 * m + 4 * e);
                                q.idx[m] = intern(&pool, v);
                            }
                            q.ens = d + po + 0x14 + 12 * (size_t)cnt;
                            q.set = 2;
                            PUSH(q);
                        }
                    }
                    o += 4 + 4 * (size_t)N;
                    taken = 1;
                }
            }
        }
        if (!taken)
            o += 4;
    }
#undef PUSH
    if (log) {
        uint8_t *seen = ab_alloc(c, pool.n + 1);
        memset(seen, 0, pool.n + 1);
        size_t nv = 0;
        for (size_t i = first_cell; i < np; i++)
            for (uint32_t k = 0; k < polys[i].cnt; k++)
                if (!seen[polys[i].idx[k]]) {
                    seen[polys[i].idx[k]] = 1;
                    nv++;
                }
        ab_lines_push(log, ab_fmt(c, "cell world: %zu n-gons (%zu verts)", np - first_cell, nv));
        validate(pool.v, polys + first_cell, np - first_cell, log, "cells");
    }
    if (!np)
        ab_fail(c, "nothing decoded -- refusing to write an empty EMCL");
    float bb[6];
    for (int k = 0; k < 3; k++) {
        bb[k] = bb[k + 3] = pool.v[0].v[k];
        for (size_t i = 1; i < pool.n; i++) {
            float x = pool.v[i].v[k];
            if (x < bb[k])        /* min(): the first of equal values stays */
                bb[k] = x;
            if (x > bb[k + 3])
                bb[k + 3] = x;
        }
    }
    ab_buf_init(out, c);
    ab_buf b = *out;
    ab_put(&b, "EMCL", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, (uint32_t)pool.n);
    ab_put_u32(&b, (uint32_t)np);
    ab_put_u32(&b, 0);
    ab_put_u32(&b, flags);
    for (int k = 0; k < 6; k++)
        ab_put_f32(&b, bb[k]);
    for (size_t i = 0; i < pool.n; i++)
        ab_put(&b, pool.v[i].v, 12);
    size_t nidx = 0;
    for (size_t i = 0; i < np; i++) {
        for (int k = 0; k < 4; k++)
            ab_put_f32(&b, polys[i].plane[k]);
        ab_put_u32(&b, (uint32_t)nidx);
        ab_put_u8(&b, polys[i].cnt);
        ab_put_u8(&b, polys[i].set);
        ab_put_u8(&b, polys[i].attr);
        ab_put_u8(&b, polys[i].cls);
        nidx += polys[i].cnt;
    }
    for (size_t i = 0; i < np; i++)
        for (uint32_t k = 0; k < polys[i].cnt; k++) {
            if (polys[i].idx[k] > 0xFFFF)
                ab_fail(c, "a pool index does not fit 16 bits");
            ab_put_u16(&b, polys[i].idx[k]);
        }
    if (nidx & 1)
        ab_put_u16(&b, 0);
    for (size_t i = 0; i < np; i++)
        ab_put(&b, polys[i].ens, 12 * (size_t)polys[i].cnt);
    uint8_t *hdr = b.p;
    hdr[0x10] = (uint8_t)nidx;
    hdr[0x11] = (uint8_t)(nidx >> 8);
    hdr[0x12] = (uint8_t)(nidx >> 16);
    hdr[0x13] = (uint8_t)(nidx >> 24);
    if (rank_count) {
        size_t start = b.n;
        ab_put(&b, "EMRK", 4);
        ab_put_u32(&b, 1);
        ab_put_u32(&b, (uint32_t)rank_count);
        ab_put_u32(&b, 0);
        ab_put_u32(&b, (uint32_t)vcnt);
        ab_put(&b, d + gbase + vert_off, 12 * vcnt);
        for (size_t i = 0; i < rank_count; i++)
            ab_put(&b, d + gbase + node_off + 64 * i, 0x18);
        if (gbase + tab_off + 24 * rank_count > L)
            ab_fail(c, "grid tables leave the data");
        ab_put(&b, d + gbase + tab_off, 24 * rank_count);
        if ((b.n - start) & 3)
            ab_put_zero(&b, 4 - ((b.n - start) & 3));
        ab_put(&b, "EMAX", 4);
        ab_put_u32(&b, 1);
        ab_put_u32(&b, (uint32_t)rank_count);
        for (size_t i = 0; i < rank_count; i++)
            ab_put(&b, d + gbase + node_off + 64 * i + 0x34, 12);
    }
    *out = b;
    return ab_fmt(c, "(%zu bytes): %zu verts, %zu polys, %zu indices, flags=0x%X, bbox X[%.1f,%.1f] Y[%.1f,%.1f] Z[%.1f,%.1f]",
                  b.n, pool.n, np, nidx, flags, (double)bb[0], (double)bb[3], (double)bb[1], (double)bb[4],
                  (double)bb[2], (double)bb[5]);
}

void step_collision(ab_ctx *c)
{
    ab_buf b;
    ab_collision_bake(c, FILES, (int)(sizeof FILES / sizeof *FILES), &b, NULL);
    ab_write_buf(c, "scene_snow/snow.emcl", &b);
    ab_lines L2;
    if (ab_out_exists(c, "scene_snow/scene.txt"))
        ab_lines_read(&L2, c, "scene_snow/scene.txt");
    else
        ab_lines_init(&L2, c);
    static const char *const P[] = {"collision "};
    ab_lines_drop_prefix(&L2, P, 1);
    ab_lines_push(&L2, "collision snow.emcl");
    ab_lines_write(&L2, "scene_snow/scene.txt");
}
