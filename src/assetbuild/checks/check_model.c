/* check:model - the model-export decoders (ab_model.c) over far more of the disc than the recipe
 * uses, written as checks/model.json for tools/assetbuild/check_foundations.py:
 *  - every extract file in the raw skinned-blob form through load_mesh_sections;
 *  - every equipment-library model (chunk27/f01_id37.bin) through build_placed_mesh (identity
 *    placement) and build_office0_door_mesh, and its skeleton records;
 *  - each mesh's texture blob (build_texture_blob) over the first level's GS memory;
 *  - every clip of the player bank (chunk28/f01_id3c.bin): each node's three key streams.
 * A case the decoder refuses is recorded as "error" (the Python side records an exception the
 * same way). */
#include "../ab.h"
#include "../ab_gsworld.h"
#include "../ab_internal.h"
#include "../ab_model.h"
#include <stdio.h>
#include <string.h>

static const char *mesh_digest(ab_ctx *c, const ab_mesh *m, const uint8_t *lm)
{
    ab_buf b;
    ab_buf_init(&b, c);
    for (int v = 0; v < m->nv; v++) {
        for (int i = 0; i < 3; i++)
            ab_put_f32(&b, (float)m->pos[3 * v + i]);
        for (int i = 0; i < 3; i++)
            ab_put_f32(&b, (float)m->nrm[3 * v + i]);
        for (int i = 0; i < 2; i++)
            ab_put_f32(&b, (float)m->uv[2 * v + i]);
        ab_put_u32(&b, m->bone[v]);
        ab_put_u32(&b, m->tex[v]);
    }
    for (int i = 0; i < m->ntri; i++)
        ab_put_u32(&b, m->tri[i]);
    for (int i = 0; i < m->ntex; i++)
        ab_put_u64(&b, m->texes[i].key);
    ab_mtexel *ent = ab_alloc(c, sizeof(ab_mtexel) * ((size_t)m->ntex + 1));
    ab_buf blob;
    ab_buf_init(&blob, c);
    ab_mesh_texels(c, m, lm, ent, &blob);
    for (int i = 0; i < m->ntex; i++) {
        ab_put_u32(&b, ent[i].w);
        ab_put_u32(&b, ent[i].h);
        ab_put_u32(&b, ent[i].off);
    }
    ab_put(&b, blob.p, blob.n);
    return ab_fmt(c, "%d %d %d %d %s", m->nv, m->ntri / 3, m->ntex, m->max_slot, ab_sha256_hex(c, b.p, b.n));
}

typedef struct { int kind; ab_view d; size_t off; uint32_t id; const uint8_t *lm; const char *res; } mcase;
enum { SKINNED, PLACED, NODES, SKELETON, CLIP };

static void run_case(ab_ctx *c, mcase *k)
{
    ab_mesh m;
    if (k->kind == SKINNED) {
        ab_mesh_skinned(c, &m, k->d);
        k->res = mesh_digest(c, &m, k->lm);
    } else if (k->kind == PLACED) {
        ab_mesh_placed(c, &m, k->d, k->id);
        k->res = mesh_digest(c, &m, k->lm);
    } else if (k->kind == NODES) {
        ab_mesh_nodes(c, &m, k->d, k->off);
        k->res = mesh_digest(c, &m, k->lm);
    } else if (k->kind == SKELETON) {
        int32_t parents[256];
        const uint8_t *bind[256];
        ab_view model = ab_sub(c, k->d, k->off, k->d.n - k->off);
        int n = ab_skeleton(c, model, parents, bind, 256);
        ab_buf b;
        ab_buf_init(&b, c);
        for (int i = 0; i < n; i++) {
            ab_put_i32(&b, parents[i]);
            ab_put(&b, bind[i], 64);
        }
        k->res = ab_fmt(c, "%d %s", n, ab_sha256_hex(c, b.p, b.n));
    } else {
        int bones = ab_u16(c, k->d, k->off);
        ab_buf b;
        ab_buf_init(&b, c);
        for (int i = 0; i < bones; i++)
            for (int t = 0; t < 3; t++) {
                ab_ckey *keys;
                size_t table = k->off + ab_u32(c, k->d, k->off + 8 + 4 * (size_t)t);
                int n = ab_channel_keys(c, k->d, table, i, t == 0, &keys);
                ab_put_u32(&b, (uint32_t)n);
                for (int j = 0; j < n; j++) {
                    ab_put_u16(&b, keys[j].time);
                    ab_put_u16(&b, (unsigned)keys[j].hold);
                    for (int v = 0; v < 4; v++)
                        ab_put_f32(&b, keys[j].v[v]);
                }
            }
        k->res = ab_fmt(c, "%d %s", bones, ab_sha256_hex(c, b.p, b.n));
    }
}

static void add(ab_ctx *c, ab_json *out, const char *key, mcase *k)
{
    jmp_buf jb, *outer = c->jb;
    c->jb = &jb;
    k->res = "error";
    if (setjmp(jb) == 0)
        run_case(c, k);
    c->jb = outer;
    ab_j_set(out, key, ab_j_str(c, k->res));
}

void check_model(ab_ctx *c)
{
    static const uint8_t first[8] = {0x04, 0x04, 0x00, 0x01, 0x00, 0x80, 0x80, 0x6C};
    ab_json *out = ab_j_obj(c);
    ab_gsimg world = ab_fl_world(c, 11, 0, 0, 0);
    char region[32];
    for (int r = 0; r < 100; r++)
        for (int s = -1; s < 10; s++) {
            if (s < 0)
                snprintf(region, sizeof region, "chunk%02d", r);
            else
                snprintf(region, sizeof region, "chunk%02d.n%d", r, s);
            const char **names;
            int n = ab_extract_region_files(c, region, &names);
            for (int i = 0; i < n; i++) {
                ab_view d = ab_extract(c, names[i]);
                if (d.n < 0x50 || ab_rd_u32(d.p) >= 0x1000 || memcmp(d.p + 0x48, first, 8))
                    continue;
                mcase k = {SKINNED, d, 0, 0, world.lm, NULL};
                add(c, out, ab_fmt(c, "skinned %s", names[i]), &k);
            }
        }
    ab_view lib = ab_extract(c, "chunk27/f01_id37.bin");
    uint32_t nmodels = ab_u32(c, lib, 0);
    for (uint32_t id = 0; id < nmodels; id++) {
        uint32_t off = ab_u32(c, lib, 4 + 4 * (size_t)id);
        mcase k = {PLACED, lib, 0, id, world.lm, NULL};
        add(c, out, ab_fmt(c, "placed 0x%02x", id), &k);
        k = (mcase){NODES, lib, off, id, world.lm, NULL};
        add(c, out, ab_fmt(c, "nodes 0x%02x", id), &k);
        k = (mcase){SKELETON, lib, off, id, world.lm, NULL};
        add(c, out, ab_fmt(c, "skeleton 0x%02x", id), &k);
    }
    ab_view bank = ab_extract(c, "chunk28/f01_id3c.bin");
    uint32_t nclips = ab_u32(c, bank, 0);
    for (uint32_t id = 0; id < nclips; id++) {
        uint32_t at = ab_u32(c, bank, 4 + 4 * (size_t)id) & ~3u;
        mcase k = {CLIP, bank, at, id, NULL, NULL};
        add(c, out, ab_fmt(c, "clip %u", id), &k);
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, out, -1, 1);
    ab_write_buf(c, "checks/model.json", &b);
}
