/* area11_player_variants (tools/export_area11_player_variants.py): AREA11's object texture
 * catalogs for the player's other texture packets (00200890's (mode, costume) pairs), each the GS
 * memory the disc builds for AREA11 with that packet (FirstLevel.world(11, 0, mode, costume)),
 * decoded for object_textures.emot's keys and the pair's player model keys. The checks: the
 * (0, 0) decode equals object_textures.emot; a pair changes only player keys; every page key
 * decodes as in page_textures.emot, and no key aliases a page texture with other texels. The
 * recorded-capture cross-check runs only where the guided recordings exist ("cross_checked"
 * stays empty natively, as on the disc-only path). */
#include "../ab.h"
#include "../ab_gsworld.h"
#include "../ab_status.h"
#include "../ab_tex.h"
#include "../ab_texsrc.h"
#include <string.h>

typedef struct { uint64_t t; const uint8_t *px; size_t n; } emot_ent;

static int read_emot(ab_ctx *c, ab_view d, emot_ent **out)
{
    if (d.n < 16 || memcmp(d.p, "EMOT", 4) || ab_u32(c, d, 4) != 1)
        ab_fail(c, "not an EMOT file");
    uint32_t n = ab_u32(c, d, 8);
    emot_ent *e = ab_alloc(c, sizeof(emot_ent) * ((size_t)n + 1));
    for (uint32_t i = 0; i < n; i++) {
        size_t at = 0x10 + 24 * (size_t)i;
        uint32_t w = ab_u32(c, d, at + 8), h = ab_u32(c, d, at + 12), off = ab_u32(c, d, at + 16);
        ab_view px = ab_sub(c, d, off, 4 * (size_t)w * h);
        e[i] = (emot_ent){ab_u64(c, d, at), px.p, px.n};
    }
    *out = e;
    return (int)n;
}

static const emot_ent *emot_find(const emot_ent *e, int n, uint64_t t)
{
    for (int i = 0; i < n; i++)
        if (e[i].t == t)
            return &e[i];
    return NULL;
}

static int same(const emot_ent *b, const uint8_t *px, size_t n) { return b && b->n == n && !memcmp(b->px, px, n); }

void step_area11_player_variants(ab_ctx *c)
{
    static const struct { int mode, costume; uint32_t kind; const char *file; } PAIRS[] = {
        {0, 1, 0x3E, "chunk28/f03_id3e.bin"}, {0, 2, 0x3F, "chunk28/f04_id3f.bin"},
        {1, 0, 0x40, "chunk28/f05_id40.bin"}, {1, 1, 0x3E, "chunk28/f03_id3e.bin"},
        {1, 2, 0x3F, "chunk28/f04_id3f.bin"}, {2, 0, 0x3D, "chunk28/f02_id3d.bin"},
    };
    ab_texset keys;
    ab_texset_init(&keys, c);
    ab_object_tex0_fixed(c, &keys);
    ab_texent **e;
    int n = ab_texset_sorted(&keys, &e);
    emot_ent *base, *page_base;
    int nbase = read_emot(c, ab_read_out(c, "scene_snow/object_textures.emot"), &base);
    int npage = read_emot(c, ab_read_out(c, "scene_snow/page_textures.emot"), &page_base);
    ab_texset pk;
    ab_texset_init(&pk, c);
    ab_page_tex0(c, &pk, ab_extract(c, "OVERLAY/AREA11.BIN"));
    ab_texent **pe;
    int np = ab_texset_sorted(&pk, &pe);
    for (int i = 0; i < np; i++) {
        ab_tex0f f = ab_tex0_fields(pe[i]->tex0);
        if (!((f.psm == AB_PSMT8 || f.psm == AB_PSMT4) && !f.cpsm && !f.csm && !f.csa && f.tcc == 1))
            ab_fail(c, "TEX0 %#018llx: not a CT32-CLUT PSMT8/PSMT4 TCC 1 texture", (unsigned long long)pe[i]->tex0);
    }
    /* the (0, 0) decode of the fixed keys equals object_textures.emot, which holds exactly them */
    {
        ab_gsimg world = ab_fl_world(c, 11, 0, 0, 0);
        ab_residency res;
        ab_residency_init(c, &res, &world);
        for (int i = 0; i < n; i++) {
            size_t sz;
            uint8_t *px = ab_tex_resident(c, &res, e[i]->tex0, AB_TEXF_T4_ELSE, &sz);
            if (!same(emot_find(base, nbase, e[i]->tex0), px, sz))
                ab_fail(c, "AREA11: the (0, 0) decode differs from object_textures.emot");
        }
        if (n != nbase)
            ab_fail(c, "AREA11: the (0, 0) decode differs from object_textures.emot");
    }
    ab_json *rows = ab_j_arr(c);
    for (size_t p = 0; p < sizeof PAIRS / sizeof PAIRS[0]; p++) {
        ab_view model = ab_extract(c, PAIRS[p].file);
        ab_texset mk;
        ab_texset_init(&mk, c);
        ab_block_tex0(c, &mk, model, 0, ab_model_record(c, model, 0, (int)PAIRS[p].kind, NULL),
                      ab_fmt(c, "player 0x%x", PAIRS[p].kind));
        ab_texset all;
        ab_texset_init(&all, c);
        for (int i = 0; i < n; i++)
            ab_texset_add(&all, e[i]->tex0, 0);
        int added = 0;
        ab_texent **me;
        int nm = ab_texset_sorted(&mk, &me);
        for (int i = 0; i < nm; i++) {
            int in = 0;
            for (int j = 0; j < n && !in; j++)
                in = e[j]->tex0 == me[i]->tex0;
            added += !in;
            ab_texset_add(&all, me[i]->tex0, 0);
        }
        ab_texent **ae;
        int na = ab_texset_sorted(&all, &ae);
        ab_gsimg world = ab_fl_world(c, 11, 0, PAIRS[p].mode, PAIRS[p].costume);
        ab_residency res;
        ab_residency_init(c, &res, &world);
        uint8_t **tx = ab_alloc(c, sizeof(uint8_t *) * ((size_t)na + 1));
        size_t *sz = ab_alloc(c, sizeof(size_t) * ((size_t)na + 1));
        for (int i = 0; i < na; i++)
            tx[i] = ab_tex_resident(c, &res, ae[i]->tex0, AB_TEXF_T4_ELSE, &sz[i]);
        int changed = 0;
        for (int i = 0; i < na; i++) {
            const ab_texent *ke = NULL;
            for (int j = 0; j < n && !ke; j++)
                if (e[j]->tex0 == ae[i]->tex0)
                    ke = e[j];
            if (!ke || same(emot_find(base, nbase, ae[i]->tex0), tx[i], sz[i]))
                continue;                       /* not a fixed key, or unchanged */
            changed++;
            int player = 0;
            for (int l = 0; l < keys.nlabels; l++)
                if ((ke->mask[l >> 6] >> (l & 63) & 1) && !strncmp(keys.labels[l], "player", 6))
                    player = 1;
            if (!player)
                ab_fail(c, "AREA11: pair (%d, %d) changes a non-player texture", PAIRS[p].mode, PAIRS[p].costume);
        }
        /* the page catalog serves every pair unchanged */
        if (np != npage)
            ab_fail(c, "AREA11: pair (%d, %d) changes a page texture", PAIRS[p].mode, PAIRS[p].costume);
        for (int i = 0; i < np; i++) {
            size_t psz;
            uint8_t *px = ab_tex_resident(c, &res, pe[i]->tex0, AB_TEXF_T4_ELSE, &psz);
            if (!same(emot_find(page_base, npage, pe[i]->tex0), px, psz))
                ab_fail(c, "AREA11: pair (%d, %d) changes a page texture", PAIRS[p].mode, PAIRS[p].costume);
        }
        for (int i = 0; i < na; i++) {
            const emot_ent *pb = emot_find(page_base, npage, ae[i]->tex0);
            if (pb && !same(pb, tx[i], sz[i]))
                ab_fail(c, "AREA11: pair (%d, %d): TEX0 %#llx aliases a page texture", PAIRS[p].mode,
                        PAIRS[p].costume, (unsigned long long)ae[i]->tex0);
        }
        ab_buf b;
        ab_buf_init(&b, c);
        ab_emot(&b, ae, tx, sz, na);
        const char *name = ab_fmt(c, "object_textures_mode%d_costume%d.emot", PAIRS[p].mode, PAIRS[p].costume);
        ab_write_buf(c, ab_fmt(c, "scene_snow/%s", name), &b);
        ab_json *r = ab_j_obj(c);
        ab_j_set(r, "mode", ab_j_int(c, PAIRS[p].mode));
        ab_j_set(r, "costume", ab_j_int(c, PAIRS[p].costume));
        ab_j_set(r, "model", ab_j_str(c, ab_fmt(c, "0x%x", PAIRS[p].kind)));
        ab_j_set(r, "file", ab_j_str(c, name));
        ab_j_set(r, "textures", ab_j_int(c, na));
        ab_j_set(r, "player_keys_added", ab_j_int(c, added));
        ab_j_set(r, "changed_player_keys", ab_j_int(c, changed));
        ab_j_set(r, "cross_checked", ab_j_arr(c));
        ab_j_set(r, "bytes", ab_j_int(c, (int64_t)b.n));
        ab_j_set(r, "sha256", ab_j_str(c, ab_sha256_hex(c, b.p, b.n)));
        ab_j_push(rows, r);
    }
    ab_json *r = ab_j_obj(c);
    ab_j_set(r, "area", ab_j_int(c, 11));
    ab_j_set(r, "sub", ab_j_int(c, 0));
    ab_j_set(r, "base", ab_j_str(c, "object_textures.emot"));
    ab_j_set(r, "pages", ab_j_str(c, "page_textures.emot"));
    ab_j_set(r, "variants", rows);
    ab_j_set(r, "limitation", ab_j_str(c, "pairs without a cross_checked recording: the texels are the disc replay "
                                          "of 00200890 only"));
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, r, 1, 0);
    ab_put_u8(&j, '\n');
    ab_write_buf(c, "scene_snow/player_texture_variants.json", &j);
}
