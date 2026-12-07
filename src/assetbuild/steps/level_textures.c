/* level_world_textures@PROFILE (tools/export_level_world_textures.py --profile P, the disc-only
 * path): per sub, every TEX0 the area's delivered banks, the bound library models and resources
 * (the census rows of tools/texture_census.json), the shared producers and the recorded pages
 * reference, checked against the census digest; one EMOT per (mode, costume) texture packet from
 * the GS memory the disc uploads leave, and world_texture_catalog.json. */
#include "../ab.h"
#include "../ab_gsworld.h"
#include "../ab_level.h"
#include "../ab_tex.h"
#include "../ab_texsrc.h"
#include <stdlib.h>
#include <string.h>

#define POOL_LIBRARY 0x28A56Cu      /* D_0028A56C: the chunk27 library */
#define MODEL_BANK 0x28A59Cu        /* D_0028A59C: the area model bank */
#define STATIC_BANK_PTR 0x28A5A0u   /* D_0028A5A0: the static-object bank */
#define DYNAMIC_PTR 0x28A5A4u       /* D_0028A5A4: the dynamic list */
#define RESOURCES 0x28A490u
#define RESOURCE_COUNT 0xAF
#define DYN_ENTRY 0x860u
#define UNIT 0x820u
#define AREA00_SHA256 "86fb5d594ca8963d13404933cfd7bd2fbe2268b2468a83aa399fd2c1558b8784"

static const uint64_t FLOOR_TEX0[3] = {0x20048CC155422242ull, 0x20048E4155422256ull, 0x20048BA199422040ull};
static const uint32_t AREA00_PACKETS[] = {0x828990, 0x828A60, 0x828AF0, 0x828CD0};

static void add(ab_texset *s, uint64_t t, const char *label) { ab_texset_add(s, t, ab_texset_label(s, label)); }

/* export_page_textures.drawable */
static int drawable(uint64_t t)
{
    ab_tex0f f = ab_tex0_fields(t);
    return (f.psm == AB_PSMT8 || f.psm == AB_PSMT4) && !f.cpsm && !f.csm && !f.csa && f.tcc == 1 && f.tw > 0 &&
           f.tw <= 10 && f.th > 0 && f.th <= 10;
}

/* texture_census.bindings: "a@b" hex pairs */
static int bindings(ab_ctx *c, ab_json *items, uint32_t (*out)[2])
{
    int n = (int)ab_j_len(items);
    for (int i = 0; i < n; i++) {
        const char *s = ab_j_as_str(ab_j_at(items, (size_t)i));
        const char *at = strchr(s, '@');
        if (!at)
            ab_fail(c, "census binding %s: not a@b", s);
        out[i][0] = (uint32_t)strtoul(s, NULL, 16);
        out[i][1] = (uint32_t)strtoul(at + 1, NULL, 16);
    }
    return n;
}

static int32_t s32(ab_ctx *c, ab_view v, size_t at) { return (int32_t)ab_u32(c, v, at); }

/* export_area01_world_textures.resource_bytes + export_level_world_textures.resource_bytes */
static ab_view resource_bytes(ab_ctx *c, const ab_level *lv, uint32_t ident, uint32_t m, const char **label,
                              const char *who)
{
    ab_view data;
    const char **names;
    int nf = ab_extract_region_files(c, "chunk03", &names);
    const char *global = NULL;
    for (int i = 0; i < nf; i++) {
        const char *id = strstr(names[i], "_id");
        if (id && (uint32_t)strtoul(id + 3, NULL, 16) == ident)
            global = names[i];
    }
    if (global) {
        data = ab_extract(c, global);
        if ((uint64_t)m + data.n > 0x2000000u || memcmp(lv->ram + m, data.p, data.n))
            ab_fail(c, "D_0028A490[%#x] = %#x does not hold %s", ident, m, global);
        *label = global;
    } else {
        const ab_lrow *r = ab_level_locate(lv, m);
        if (!r)
            ab_fail(c, "%s binds resource %#x (%#x) outside sector 3 and the load map", who, ident, m);
        data = ab_level_read(c, lv, m, r->addr + r->size - m);
        *label = r->label;
    }
    uint32_t blocks = ab_u32(c, data, 0), qwc = ab_u32(c, data, 4), bones = ab_u32(c, data, 8),
             extent = ab_u32(c, data, 12);
    if (qwc == blocks * BLOCK_QWORDS && extent == 0x40 + 16 * qwc && bones < 256) {
        size_t needed = extent + 0x50 * (size_t)bones;
        if (needed > data.n)
            data = ab_level_read(c, lv, m, needed);
    }
    return data;
}

/* export_area01_world_textures.resource_model_tex0 */
static void resource_model_tex0(ab_ctx *c, ab_texset *s, ab_view d, uint32_t ident, const char *label)
{
    uint32_t blocks = ab_u32(c, d, 0), qwc = ab_u32(c, d, 4) & 0xFFFF;
    if (qwc == blocks * FACE_BLOCK_QWORDS)
        ab_face_tex0(c, s, d, 0, label);
    else
        ab_block_tex0(c, s, d, 0, ab_model_record(c, d, 0, (int)ident, NULL), label);
}

typedef struct { int models, statics, dynamic; ab_json *pages; } inventory;

/* export_level_world_textures.collect over the disc-built image and the census rows */
static void collect(ab_ctx *c, const ab_level *lv, ab_json *facts, ab_texset *keys, inventory *inv)
{
    /* the model bank: the load-map rows contiguous from the one holding D_0028A59C */
    uint32_t table = ab_level_u32(lv, MODEL_BANK);
    int k = -1;
    for (int i = 0; i < lv->nrows && k < 0; i++)
        if (lv->rows[i].addr <= table && table - lv->rows[i].addr < lv->rows[i].size)
            k = i;
    if (k < 0)
        ab_fail(c, "model bank %#x outside the load map", table);
    uint32_t end = lv->rows[k].addr + lv->rows[k].size;
    for (int i = k + 1; i < lv->nrows && lv->rows[i].addr == end; i++)
        end = lv->rows[i].addr + lv->rows[i].size;
    ab_view bank = ab_level_read(c, lv, table, end - table);
    uint32_t count = ab_u32(c, bank, 0);
    if (!(count > 0 && count < 256))
        ab_fail(c, "model bank count %u", count);
    for (uint32_t id = 0; id < count; id++) {
        int32_t off = s32(c, bank, 4 + 4 * (size_t)id) >> 2 << 2;
        if (off < 0)
            ab_fail(c, "world model %u at a negative offset", id);
        uint32_t blocks = ab_model_record(c, bank, (size_t)off, (int)id, NULL);
        ab_block_tex0(c, keys, bank, (size_t)off, blocks, ab_fmt(c, "world model %u", id));
    }
    inv->models = (int)count;
    /* export_area01_level.bank_objects: entries 1.. of the static bank */
    uint32_t sb = ab_level_u32(lv, STATIC_BANK_PTR);
    uint32_t scount = ab_u32(c, ab_level_read(c, lv, sb, 4), 0);
    if (!(scount > 0 && scount < 0x8000))
        ab_fail(c, "static bank %#x: count %u", sb, scount);
    ab_view words = ab_level_read(c, lv, sb + 4, 4 * (size_t)scount);
    for (uint32_t i = 0; i < scount; i++) {
        uint32_t obj = sb + (uint32_t)(s32(c, words, 4 * (size_t)i) >> 2 << 2);
        uint32_t units = ab_u32(c, ab_level_read(c, lv, obj, 4), 0);
        if (i == 0)
            continue;
        ab_view d = ab_level_read(c, lv, obj, 0x40 + (size_t)UNIT * units);
        ab_block_tex0(c, keys, d, 0, units, ab_fmt(c, "static object %u", i));
    }
    inv->statics = (int)scount - 1;
    /* func_001D5370.c's area/sub arms */
    static const int DYN[][2] = {{1, 0}, {1, 1}, {3, 1}, {4, 0}, {4, 1}, {6, 0}, {6, 1}, {15, 0}, {7, 0}, {7, 3},
                                 {8, 0}, {8, 3}, {0x10, 0}, {0x10, 1}, {0x11, 0}, {0x15, 0}};
    inv->dynamic = 0;
    for (size_t i = 0; i < sizeof DYN / sizeof DYN[0]; i++)
        if (DYN[i][0] == lv->area && DYN[i][1] == lv->sub) {
            uint32_t base = ab_level_u32(lv, DYNAMIC_PTR);
            uint32_t n = ab_u32(c, ab_level_read(c, lv, base, 4), 0);
            if (n >= 0x100)
                ab_fail(c, "dynamic list %#x: count %u", base, n);
            for (uint32_t e = 0; e < n; e++) {
                ab_view d = ab_level_read(c, lv, base + 0x10 + DYN_ENTRY * e, DYN_ENTRY);
                if (ab_u32(c, d, 0) != 1)
                    ab_fail(c, "dynamic model extent");
                for (int v = 0; v < 3; v++)
                    add(keys, ab_u64(c, d, 0x50 + 64 * (size_t)v) & AB_CLD_MASK, ab_fmt(c, "dynamic record %u", e));
            }
            inv->dynamic = (int)n;
        }
    /* every census row binds over the one disc-built image */
    ab_view library = ab_extract(c, "chunk27/f01_id37.bin");
    uint32_t lbase = ab_level_u32(lv, POOL_LIBRARY);
    uint32_t entries[RESOURCE_COUNT];
    for (int i = 0; i < RESOURCE_COUNT; i++)
        entries[i] = ab_level_u32(lv, RESOURCES + 4 * (uint32_t)i);
    size_t nfacts = ab_j_len(facts);
    for (size_t f = 0; f < nfacts; f++) {
        ab_json *fact = ab_j_at(facts, f);
        if ((uint64_t)lbase + 0x40 > 0x2000000u || library.n < 0x40 || memcmp(lv->ram + lbase, library.p, 0x40))
            ab_fail(c, "D_0028A56C does not hold the library");
        ab_json *lj = ab_j_get(fact, "library");
        uint32_t (*b)[2] = ab_alloc(c, sizeof(uint32_t[2]) * (ab_j_len(lj) + 1));
        int nb = bindings(c, lj, b);
        for (int i = 0; i < nb; i++) {
            int32_t off = s32(c, library, 4 + 4 * (size_t)b[i][0]) >> 2 << 2;
            uint32_t blocks = ab_model_record(c, library, (size_t)off, (int)b[i][0], NULL);
            ab_block_tex0(c, keys, library, (size_t)off, blocks,
                          ab_fmt(c, "AREA%02d library model 0x%x (owner %08X)", lv->area, b[i][0], b[i][1]));
        }
        ab_json *rj = ab_j_get(fact, "resource");
        b = ab_alloc(c, sizeof(uint32_t[2]) * (ab_j_len(rj) + 1));
        nb = bindings(c, rj, b);
        for (int i = 0; i < nb; i++) {
            if (b[i][0] >= RESOURCE_COUNT)
                ab_fail(c, "resource id %#x outside D_0028A490", b[i][0]);
            const char *label;
            ab_view d = resource_bytes(c, lv, b[i][0], entries[b[i][0]], &label, "bound owner");
            resource_model_tex0(c, keys, d, b[i][0],
                                ab_fmt(c, "resource 0x%x (%s, owner %08X)", b[i][0], label, b[i][1]));
        }
        if (lv->area == 1) {
            ab_json *fj = ab_j_get(fact, "face");
            b = ab_alloc(c, sizeof(uint32_t[2]) * (ab_j_len(fj) + 1));
            nb = bindings(c, fj, b);
            for (int i = 0; i < nb; i++) {
                if (b[i][1] != 0x47 && b[i][1] != 0x48)
                    ab_fail(c, "unestablished face type %#x", b[i][1]);
                const char *label;
                ab_view d = resource_bytes(c, lv, 0x88, entries[0x88], &label, "bound face");
                resource_model_tex0(c, keys, d, 0x88, ab_fmt(c, "face 0x88 (%s)", label));
            }
        }
    }
    /* the shared producers: the player's models (Roger's dropped), the chain page (not the flame) */
    ab_texset shared;
    ab_texset_init(&shared, c);
    ab_player_tex0(c, &shared);
    for (int i = 0; i < shared.n; i++) {
        ab_texent *e = &shared.e[i];
        if (!drawable(e->tex0))
            continue;
        for (int l = 0; l < shared.nlabels; l++)
            if ((e->mask[l >> 6] >> (l & 63) & 1) && strncasecmp(shared.labels[l], "roger", 5))
                add(keys, e->tex0, shared.labels[l]);
    }
    ab_texset page;
    ab_texset_init(&page, c);
    ab_page_tex0(c, &page, ab_extract(c, "OVERLAY/AREA11.BIN"));
    for (int i = 0; i < page.n; i++)
        for (int l = 0; l < page.nlabels; l++)
            if ((page.e[i].mask[l >> 6] >> (l & 63) & 1) && !strstr(page.labels[l], "flame descriptor"))
                add(keys, page.e[i].tex0, page.labels[l]);
    if (lv->area == 0) {
        ab_view ov = ab_extract(c, "OVERLAY/AREA00.BIN");
        if (ov.n != 0x9F80 || memcmp(ov.p, "MWo3", 4) || ab_u32(c, ov, 4) != 1 || ab_u32(c, ov, 8) != OVERLAY_VADDR)
            ab_fail(c, "extract/OVERLAY/AREA00.BIN: not the original overlay");
        if (strcmp(ab_sha256_hex(c, ov.p, ov.n), AREA00_SHA256))
            ab_fail(c, "extract/OVERLAY/AREA00.BIN: not the pinned AREA00 overlay");
        for (size_t i = 0; i < sizeof AREA00_PACKETS / sizeof AREA00_PACKETS[0]; i++)
            add(keys, ab_u64(c, ov, AREA00_PACKETS[i] - OVERLAY_VADDR + 0x70) & AB_CLD_MASK,
                ab_fmt(c, "AREA00 packet %08X", AREA00_PACKETS[i]));
        add(keys, FLOOR_TEX0[2] & AB_CLD_MASK, "AREA00 ripple surface");
    }
    if (lv->area == 1)
        for (int i = 0; i < 3; i++)
            add(keys, FLOOR_TEX0[i] & AB_CLD_MASK, "AREA01 floor/ripple surface");
    inv->pages = ab_j_arr(c);
    for (size_t f = 0; f < nfacts; f++) {
        ab_json *fact = ab_j_at(facts, f), *pg = ab_j_get(fact, "page"), *pk = ab_j_get(pg, "keys");
        const char *name = ab_j_as_str(ab_j_get(fact, "name"));
        for (size_t i = 0; i < ab_j_len(pk); i++)
            add(keys, strtoull(ab_j_as_str(ab_j_at(pk, i)), NULL, 16), ab_fmt(c, "page %s", name));
        ab_json *row = ab_j_obj(c);
        ab_j_set(row, "capture", ab_j_str(c, name));
        ab_j_set(row, "textures", ab_j_int(c, (int64_t)ab_j_len(pk)));
        ab_j_set(row, "skipped_owner_units", ab_j_int(c, ab_j_as_int(ab_j_get(pg, "skipped_owner_units"))));
        ab_j_set(row, "batches", ab_j_int(c, ab_j_as_int(ab_j_get(pg, "batches"))));
        ab_j_push(inv->pages, row);
    }
}

static void world_textures(ab_ctx *c, const char *profile, int sub)
{
    ab_level lv;
    ab_level_open(c, &lv, profile, sub);
    const char *scope = ab_fmt(c, "%s.%d", profile, sub);
    ab_json *census = ab_data_json(c, "tools/texture_census.json");
    ab_json *srow = ab_j_get(ab_j_get(census, "scopes"), scope);
    if (!srow)
        ab_fail(c, "%s: no row in texture_census.json", scope);
    ab_json *facts = ab_j_get(srow, "captures");
    for (size_t i = 0; i < ab_j_len(facts); i++)
        if (!ab_j_get(ab_j_at(facts, i), "page"))
            ab_fail(c, "%s: the census row has no page replay", scope);
    ab_texset keys;
    ab_texset_init(&keys, c);
    inventory inv;
    collect(c, &lv, facts, &keys, &inv);
    ab_texent **e;
    int n = ab_texset_sorted(&keys, &e);
    /* texture_census.check_keys */
    ab_buf dg;
    ab_buf_init(&dg, c);
    for (int i = 0; i < n; i++)
        ab_printf(&dg, "%s%llx", i ? "," : "", (unsigned long long)e[i]->tex0);
    ab_json *pin = ab_j_get(ab_j_get(census, "outputs"), ab_fmt(c, "level_world_textures/%s", scope));
    if (!pin)
        ab_fail(c, "level_world_textures/%s: no key digest in texture_census.json", scope);
    if (ab_j_as_int(ab_j_get(pin, "count")) != n ||
        strcmp(ab_j_as_str(ab_j_get(pin, "sha256")), ab_sha256_hex(c, dg.p, dg.n)))
        ab_fail(c, "level_world_textures/%s: %d keys differ from the census", scope, n);
    ab_texent **fixed = ab_alloc(c, sizeof(ab_texent *) * ((size_t)n + 1));
    int nfixed = 0;
    for (int i = 0; i < n; i++) {
        if (!e[i]->tex0)
            continue;
        if (!drawable(e[i]->tex0 | (1ull << 34)) || (ab_tex0_fields(e[i]->tex0).tfx != 0 &&
                                                     ab_tex0_fields(e[i]->tex0).tfx != 2))
            ab_fail(c, "TEX0 %#018llx: unsupported fixed material", (unsigned long long)e[i]->tex0);
        fixed[nfixed++] = e[i];
    }
    /* the (mode, costume) pairs in census-row order, then (0, 0) */
    int pairs[64][2], np = 0;
    for (size_t i = 0; i <= ab_j_len(facts); i++) {
        int m = 0, cos = 0;
        if (i < ab_j_len(facts)) {
            ab_json *pr = ab_j_get(ab_j_at(facts, i), "pair");
            m = (int)ab_j_as_int(ab_j_at(pr, 0));
            cos = (int)ab_j_as_int(ab_j_at(pr, 1));
        }
        int seen = 0;
        for (int j = 0; j < np; j++)
            seen |= pairs[j][0] == m && pairs[j][1] == cos;
        if (!seen) {
            if (np == 64)
                ab_fail(c, "too many texture packets");
            pairs[np][0] = m;
            pairs[np++][1] = cos;
        }
    }
    const char *out = ab_level_outdir(c, profile, sub);
    ab_json *variants = ab_j_arr(c);
    uint8_t **tx = ab_alloc(c, sizeof(uint8_t *) * ((size_t)nfixed + 1));
    size_t *sz = ab_alloc(c, sizeof(size_t) * ((size_t)nfixed + 1));
    for (int p = 0; p < np; p++) {
        ab_gsimg world = ab_fl_world(c, lv.area, sub, pairs[p][0], pairs[p][1]);
        ab_residency res;
        ab_residency_init(c, &res, &world);
        for (int i = 0; i < nfixed; i++)
            tx[i] = ab_tex_resident(c, &res, fixed[i]->tex0, AB_TEXF_T4_ELSE, &sz[i]);
        ab_buf b;
        ab_buf_init(&b, c);
        ab_emot(&b, fixed, tx, sz, nfixed);
        const char *name = ab_fmt(c, "world_textures_mode%d_costume%d.emot", pairs[p][0], pairs[p][1]);
        ab_write_buf(c, ab_fmt(c, "%s/%s", out, name), &b);
        ab_json *v = ab_j_obj(c), *caps = ab_j_arr(c);
        for (size_t i = 0; i < ab_j_len(facts); i++) {
            ab_json *fact = ab_j_at(facts, i), *pr = ab_j_get(fact, "pair");
            if (ab_j_as_int(ab_j_at(pr, 0)) == pairs[p][0] && ab_j_as_int(ab_j_at(pr, 1)) == pairs[p][1])
                ab_j_push(caps, ab_j_str(c, ab_j_as_str(ab_j_get(fact, "name"))));
        }
        ab_j_set(v, "mode", ab_j_int(c, pairs[p][0]));
        ab_j_set(v, "costume", ab_j_int(c, pairs[p][1]));
        ab_j_set(v, "file", ab_j_str(c, name));
        ab_j_set(v, "bytes", ab_j_int(c, (int64_t)b.n));
        ab_j_set(v, "sha256", ab_j_str(c, ab_sha256_hex(c, b.p, b.n)));
        ab_j_set(v, "captures", caps);
        ab_j_push(variants, v);
    }
    ab_json *r = ab_j_obj(c), *inventory_j = ab_j_obj(c), *textures = ab_j_arr(c);
    ab_j_set(r, "profile", ab_j_str(c, profile));
    ab_j_set(r, "area", ab_j_int(c, lv.area));
    ab_j_set(r, "sub", ab_j_int(c, sub));
    ab_j_set(r, "reference_keys", ab_j_int(c, n));
    ab_j_set(r, "fixed_textures", ab_j_int(c, nfixed));
    ab_j_set(r, "unresolved_keys", ab_j_int(c, n - nfixed));
    ab_j_set(r, "native_ready", ab_j_bool(c, 0));
    ab_j_set(r, "scope", ab_j_str(c, "all delivered bank references, bound library/resources, shared producers, "
                                     "and recorded pages"));
    ab_j_set(r, "limitation", ab_j_str(c, "zero references retained; draw-class/live-GS binding and unrecorded "
                                          "routes need proof"));
    ab_j_set(r, "capture_count", ab_j_int(c, (int64_t)ab_j_len(facts)));
    ab_j_set(inventory_j, "models", ab_j_int(c, inv.models));
    ab_j_set(inventory_j, "static_objects", ab_j_int(c, inv.statics));
    ab_j_set(inventory_j, "dynamic_entries", ab_j_int(c, inv.dynamic));
    ab_j_set(inventory_j, "pages", inv.pages);
    ab_j_set(r, "inventory", inventory_j);
    ab_j_set(r, "variants", variants);
    for (int i = 0; i < n; i++) {
        ab_json *t = ab_j_obj(c);
        ab_j_set(t, "tex0", ab_j_str(c, ab_fmt(c, "%llu", (unsigned long long)e[i]->tex0)));
        ab_j_set(t, "users", ab_texset_users(&keys, e[i]));
        ab_j_set(t, "storage", ab_j_str(c, e[i]->tex0 ? "disc" : "requires-draw-class-or-live-GS"));
        ab_j_push(textures, t);
    }
    ab_j_set(r, "textures", textures);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, r, 2, 0);
    ab_puts(&b, "\n");
    ab_write_buf(c, ab_fmt(c, "%s/world_texture_catalog.json", out), &b);
}

/* one sub (area03x_textures runs the level tools per sub) */
void ab_level_world_textures_sub(ab_ctx *c, const char *profile, int sub) { world_textures(c, profile, sub); }

static const char *step_profile(ab_ctx *c)
{
    const char *at = strchr(ab_step_name(c), '@');
    if (!at)
        ab_fail(c, "step %s names no profile", ab_step_name(c));
    return at + 1;
}

void step_level_world_textures(ab_ctx *c)
{
    const char *profile = step_profile(c);
    const int *subs;
    int n = ab_level_subs(profile, &subs);
    if (!n)
        ab_fail(c, "unknown profile %s", profile);
    for (int i = 0; i < n; i++)
        world_textures(c, profile, subs[i]);
}

/* ---- player_texture_variants@PROFILE (tools/export_player_texture_variants.py, disc-only) ---- */

/* the base EMOT's {TEX0: texels} */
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

static void player_variants(ab_ctx *c, const char *profile, int sub)
{
    static const struct { int mode, costume; uint32_t kind; const char *file; } PAIRS[] = {
        {0, 1, 0x3E, "chunk28/f03_id3e.bin"}, {0, 2, 0x3F, "chunk28/f04_id3f.bin"},
        {1, 0, 0x40, "chunk28/f05_id40.bin"}, {1, 1, 0x3E, "chunk28/f03_id3e.bin"},
        {1, 2, 0x3F, "chunk28/f04_id3f.bin"}, {2, 0, 0x3D, "chunk28/f02_id3d.bin"},
    };
    ab_level lv;
    ab_level_open(c, &lv, profile, sub);
    const char *scope = ab_fmt(c, "%s.%d", profile, sub);
    ab_json *srow = ab_j_get(ab_j_get(ab_data_json(c, "tools/texture_census.json"), "scopes"), scope);
    if (!srow)
        ab_fail(c, "%s: no row in texture_census.json", scope);
    ab_json *facts = ab_j_get(srow, "captures");
    for (size_t i = 0; i < ab_j_len(facts); i++)
        if (!ab_j_get(ab_j_at(facts, i), "page"))
            ab_fail(c, "%s: the census row has no page replay", scope);
    ab_texset keys;
    ab_texset_init(&keys, c);
    inventory inv;
    collect(c, &lv, facts, &keys, &inv);
    ab_texent **e;
    int n = ab_texset_sorted(&keys, &e);
    const char *out = ab_level_outdir(c, profile, sub);
    emot_ent *base;
    int nbase = read_emot(c, ab_read_out(c, ab_fmt(c, "%s/world_textures_mode0_costume0.emot", out)), &base);
    /* the (0, 0) decode of the fixed keys must equal the base file, which holds exactly them */
    {
        ab_gsimg world = ab_fl_world(c, lv.area, sub, 0, 0);
        ab_residency res;
        ab_residency_init(c, &res, &world);
        int nfixed = 0;
        for (int i = 0; i < n; i++) {
            if (!e[i]->tex0)
                continue;
            nfixed++;
            size_t sz;
            uint8_t *px = ab_tex_resident(c, &res, e[i]->tex0, AB_TEXF_T4_ELSE, &sz);
            const emot_ent *b = emot_find(base, nbase, e[i]->tex0);
            if (!b || b->n != sz || memcmp(b->px, px, sz))
                ab_fail(c, "%s/%d: the (0, 0) decode differs from world_textures_mode0_costume0.emot", profile, sub);
        }
        if (nfixed != nbase)
            ab_fail(c, "%s/%d: the (0, 0) decode differs from world_textures_mode0_costume0.emot", profile, sub);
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
        int added = 0;
        for (int i = 0; i < n; i++)
            if (e[i]->tex0)
                ab_texset_add(&all, e[i]->tex0, 0);
        for (int i = 0; i < mk.n; i++) {
            int in = 0;
            if (mk.e[i].tex0)
                for (int j = 0; j < n && !in; j++)
                    in = e[j]->tex0 == mk.e[i].tex0;
            added += !in;
            ab_texset_add(&all, mk.e[i].tex0, 0);
        }
        ab_texent **ae;
        int na = ab_texset_sorted(&all, &ae);
        ab_gsimg world = ab_fl_world(c, lv.area, sub, PAIRS[p].mode, PAIRS[p].costume);
        ab_residency res;
        ab_residency_init(c, &res, &world);
        uint8_t **tx = ab_alloc(c, sizeof(uint8_t *) * ((size_t)na + 1));
        size_t *sz = ab_alloc(c, sizeof(size_t) * ((size_t)na + 1));
        for (int i = 0; i < na; i++)
            tx[i] = ab_tex_resident(c, &res, ae[i]->tex0, AB_TEXF_T4_ELSE, &sz[i]);
        int changed = 0;
        for (int i = 0; i < na; i++) {
            const emot_ent *b = emot_find(base, nbase, ae[i]->tex0);
            if (!b || (b->n == sz[i] && !memcmp(b->px, tx[i], sz[i])))
                continue;                       /* not a recorded key, or unchanged */
            changed++;
            const ab_texent *ke = NULL;
            for (int j = 0; j < n && !ke; j++)
                if (e[j]->tex0 == ae[i]->tex0)
                    ke = e[j];
            int player = 0;
            for (int l = 0; ke && l < keys.nlabels; l++)
                if ((ke->mask[l >> 6] >> (l & 63) & 1) && !strncmp(keys.labels[l], "player", 6))
                    player = 1;
            if (!player)
                ab_fail(c, "%s/%d: pair (%d, %d) changes a non-player texture", profile, sub, PAIRS[p].mode,
                        PAIRS[p].costume);
        }
        ab_buf b;
        ab_buf_init(&b, c);
        ab_emot(&b, ae, tx, sz, na);
        const char *name = ab_fmt(c, "world_textures_mode%d_costume%d.emot", PAIRS[p].mode, PAIRS[p].costume);
        ab_write_buf(c, ab_fmt(c, "%s/%s", out, name), &b);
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
    ab_j_set(r, "profile", ab_j_str(c, profile));
    ab_j_set(r, "sub", ab_j_int(c, sub));
    ab_j_set(r, "base", ab_j_str(c, "world_textures_mode0_costume0.emot"));
    ab_j_set(r, "variants", rows);
    ab_j_set(r, "limitation", ab_j_str(c, "pairs without a cross_checked recording: the texels are the disc replay "
                                          "of 00200890 only"));
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, r, 1, 0);
    ab_puts(&j, "\n");
    ab_write_buf(c, ab_fmt(c, "%s/player_texture_variants.json", out), &j);
}

void step_player_texture_variants(ab_ctx *c)
{
    const char *profile = step_profile(c);
    const int *subs;
    int n = ab_level_subs(profile, &subs);
    if (!n)
        ab_fail(c, "unknown profile %s", profile);
    for (int i = 0; i < n; i++)
        player_variants(c, profile, subs[i]);
}

/* one sub (area03x_textures runs the level tools per sub) */
void ab_player_texture_variants_sub(ab_ctx *c, const char *profile, int sub) { player_variants(c, profile, sub); }
