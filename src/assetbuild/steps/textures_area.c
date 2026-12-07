/* The per-area texture catalogs at the assets/ root, the disc-only path:
 *   area01_world_textures   tools/export_area01_world_textures.py (collect + export)
 *   area00_world_textures   tools/export_area00_world_textures.py (both subs)
 *   area02_world_textures   tools/export_area02_world_textures.py (both subs)
 *   area04_world_textures   tools/export_area04_world_textures.py (sub 0)
 * and area03x_textures@03x / @04x (tools/export_area03x_textures.py: level_world_textures,
 * level_shadow_receivers and player_texture_variants per sub into build/area03x/assets/tree/).
 *
 * The catalogs' keys come from the same sources as level_world_textures (steps/level_textures.c):
 * the area's delivered model bank and static objects (AREA01 also its dynamic records), the
 * library / resource / face models the census rows of tools/texture_census.json bind, the
 * player's shared models and the chain page's producers; AREA00 adds its overlay packets and the
 * two surface materials. They differ in their users' labels ("AREA01 world model 3",
 * "AREA00 resource 0xf (...)"), in which census rows bind (AREA01: the first row only; the
 * others: every row over the one disc-built image), in the zero key (AREA00 / 02 / 04 drop it)
 * and in the report (FirstLevel.sources, per-texture SHA-256). The texels are the first level
 * loader's GS memory for the area / sub (mode 0, costume 0), checked by the census digest. */
#include "../ab.h"
#include "../ab_gsworld.h"
#include "../ab_level.h"
#include "../ab_restab.h"
#include "../ab_status.h"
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

/* export_area01_world_textures.FLOOR_TEX0: 001E9E60's two floor-field words, 001E7D20's ripple */
static const uint64_t FLOOR_TEX0[3] = {0x20048CC155422242ull, 0x20048E4155422256ull, 0x20048BA199422040ull};
/* export_area00_world_textures.PACKETS: the source records AREA00's owners hand 001CFBE0 */
static const uint32_t AREA00_PACKETS[] = {0x828990, 0x828A60, 0x828AF0, 0x828CD0};

typedef struct {
    int area, sub;
    int area01;         /* export_area01_world_textures' collect; else export_area00/02/04's */
} style;

static void add(ab_texset *s, uint64_t t, const char *label) { ab_texset_add(s, t, ab_texset_label(s, label)); }

static int32_t s32(ab_ctx *c, ab_view v, size_t at) { return (int32_t)ab_u32(c, v, at); }

/* export_page_textures.drawable */
static int drawable(uint64_t t)
{
    ab_tex0f f = ab_tex0_fields(t);
    return (f.psm == AB_PSMT8 || f.psm == AB_PSMT4) && !f.cpsm && !f.csm && !f.csa && f.tcc == 1 && f.tw > 0 &&
           f.tw <= 10 && f.th > 0 && f.th <= 10;
}

/* texture_census.bindings: "a@b" hex pairs */
static int bindings(ab_ctx *c, ab_json *items, uint32_t (**out)[2])
{
    int n = (int)ab_j_len(items);
    uint32_t (*b)[2] = ab_alloc(c, sizeof(uint32_t[2]) * ((size_t)n + 1));
    for (int i = 0; i < n; i++) {
        const char *s = ab_j_as_str(ab_j_at(items, (size_t)i));
        const char *at = strchr(s, '@');
        if (!at)
            ab_fail(c, "census binding %s: not a@b", s);
        b[i][0] = (uint32_t)strtoul(s, NULL, 16);
        b[i][1] = (uint32_t)strtoul(at + 1, NULL, 16);
    }
    *out = b;
    return n;
}

/* export_area01_world_textures.resource_bytes: a sector-3 file (checked against the RAM), or the
   rest of the load-map row the entry lies in */
static ab_view resource_bytes(ab_ctx *c, const ab_level *lv, uint32_t ident, uint32_t m, const char **source,
                              const char *who)
{
    const char **names;
    int nf = ab_extract_region_files(c, "chunk03", &names);
    const char *global = NULL;
    for (int i = 0; i < nf; i++) {
        const char *id = strstr(names[i], "_id");
        if (id && (uint32_t)strtoul(id + 3, NULL, 16) == ident)
            global = names[i];
    }
    if (global) {
        ab_view data = ab_extract(c, global);
        if ((uint64_t)m + data.n > 0x2000000u || memcmp(lv->ram + m, data.p, data.n))
            ab_fail(c, "D_0028A490[%#x] = %#x does not hold %s", ident, m, global);
        *source = global;
        return data;
    }
    const ab_lrow *r = ab_level_locate(lv, m);
    if (!r)
        ab_fail(c, "%s binds resource %#x (%#x) outside sector 3 and the load map", who, ident, m);
    *source = r->label;
    return ab_level_read(c, lv, m, r->addr + r->size - m);
}

/* export_area01_world_textures.resource_model_tex0: a block model or a face resource */
static void resource_model_tex0(ab_ctx *c, ab_texset *s, ab_view d, uint32_t ident, const char *label)
{
    uint32_t blocks = ab_u32(c, d, 0), qwc = ab_u32(c, d, 4) & 0xFFFF;
    if (qwc == blocks * FACE_BLOCK_QWORDS)
        ab_face_tex0(c, s, d, 0, label);
    else
        ab_block_tex0(c, s, d, 0, ab_model_record(c, d, 0, (int)ident, NULL), label);
}

/* library_tex0 + resource_tex0 of one census row over the disc-built image */
static void bound_models(ab_ctx *c, const ab_level *lv, ab_json *fact, ab_texset *keys)
{
    ab_view library = ab_extract(c, "chunk27/f01_id37.bin");
    uint32_t lbase = ab_level_u32(lv, POOL_LIBRARY);
    if ((uint64_t)lbase + 0x40 > 0x2000000u || library.n < 0x40 || memcmp(lv->ram + lbase, library.p, 0x40))
        ab_fail(c, "D_0028A56C does not hold the library");
    uint32_t (*b)[2];
    int nb = bindings(c, ab_j_get(fact, "library"), &b);
    for (int i = 0; i < nb; i++) {
        int32_t off = s32(c, library, 4 + 4 * (size_t)b[i][0]) >> 2 << 2;
        uint32_t blocks = ab_model_record(c, library, (size_t)off, (int)b[i][0], NULL);
        ab_block_tex0(c, keys, library, (size_t)off, blocks,
                      ab_fmt(c, "AREA%02d library model 0x%x (owner %08X)", lv->area, b[i][0], b[i][1]));
    }
    uint32_t entries[RESOURCE_COUNT];
    for (int i = 0; i < RESOURCE_COUNT; i++)
        entries[i] = ab_level_u32(lv, RESOURCES + 4 * (uint32_t)i);
    nb = bindings(c, ab_j_get(fact, "resource"), &b);
    for (int i = 0; i < nb; i++) {
        if (b[i][0] >= RESOURCE_COUNT)
            ab_fail(c, "resource id %#x outside D_0028A490", b[i][0]);
        const char *source;
        const char *who = ab_fmt(c, "owner %08X", b[i][1]);
        ab_view d = resource_bytes(c, lv, b[i][0], entries[b[i][0]], &source, who);
        resource_model_tex0(c, keys, d, b[i][0],
                            ab_fmt(c, "AREA%02d resource 0x%x (%s, %s)", lv->area, b[i][0], source, who));
    }
    if (lv->area != 1)
        return;
    /* FACE_BY_TYPE: 001BA8E0's face resource by the owner's +0x0D type */
    nb = bindings(c, ab_j_get(fact, "face"), &b);
    for (int i = 0; i < nb; i++) {
        if (b[i][1] != 0x47 && b[i][1] != 0x48)
            ab_fail(c, "owner %08X passes 001BA8E0 type %#x (not mapped)", b[i][0], b[i][1]);
        const char *source;
        ab_view d = resource_bytes(c, lv, 0x88, entries[0x88], &source, ab_fmt(c, "owner %08X", b[i][0]));
        resource_model_tex0(c, keys, d, 0x88, ab_fmt(c, "AREA01 face 0x88 (%s, owner %08X 001BA8E0)", source, b[i][0]));
    }
}

/* the shared producers: the player's models (Roger's dropped, drawable only) and the chain page
   (not the flame descriptor) */
static void shared_producers(ab_ctx *c, ab_texset *keys)
{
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
}

/* the zero key's entry (NULL when absent) */
static ab_texent *find(ab_texset *s, uint64_t t)
{
    for (int i = 0; i < s->n; i++)
        if (s->e[i].tex0 == t)
            return &s->e[i];
    return NULL;
}

static int has_labels(const ab_texent *e)
{
    for (int i = 0; i < AB_TEXSET_LABELS / 64; i++)
        if (e->mask[i])
            return 1;
    return 0;
}

static void collect(ab_ctx *c, const ab_level *lv, const style *st, ab_json *facts, ab_texset *keys)
{
    /* the model bank: image.read(table, span end - table) */
    uint32_t table = ab_level_u32(lv, MODEL_BANK);
    uint32_t span_end = lv->rows[lv->nrows - 1].addr + lv->rows[lv->nrows - 1].size;
    if (table >= span_end)
        ab_fail(c, "model bank %#x past the load map", table);
    ab_view bank = ab_level_read(c, lv, table, span_end - table);
    uint32_t count = ab_u32(c, bank, 0);
    if (!(count > 0 && count < 256))
        ab_fail(c, "model bank count %u", count);
    for (uint32_t id = 0; id < count; id++) {
        int32_t off = s32(c, bank, 4 + 4 * (size_t)id) >> 2 << 2;
        if (off < 0)
            ab_fail(c, "model %u at a negative offset", id);
        uint32_t blocks = ab_model_record(c, bank, (size_t)off, (int)id, NULL);
        ab_block_tex0(c, keys, bank, (size_t)off, blocks,
                      st->area01 ? ab_fmt(c, "AREA01 world model %u", id) : ab_fmt(c, "AREA%02d model %u", st->area, id));
    }
    /* export_area01_level.bank_objects: entries 1.. of the static bank */
    uint32_t sb = ab_level_u32(lv, STATIC_BANK_PTR);
    uint32_t scount = ab_u32(c, ab_level_read(c, lv, sb, 4), 0);
    if (!(scount > 0 && scount < 0x8000))
        ab_fail(c, "static bank %#x: count %u", sb, scount);
    ab_view words = ab_level_read(c, lv, sb + 4, 4 * (size_t)scount);
    for (uint32_t i = 1; i < scount; i++) {
        uint32_t obj = sb + (uint32_t)(s32(c, words, 4 * (size_t)i) >> 2 << 2);
        uint32_t units = ab_u32(c, ab_level_read(c, lv, obj, 4), 0);
        ab_view d = ab_level_read(c, lv, obj, 0x40 + (size_t)UNIT * units);
        ab_block_tex0(c, keys, d, 0, units, ab_fmt(c, "AREA%02d static object %u", st->area, i));
    }
    if (st->area01) {
        /* export_area01_level.dynamic_entries: the original dynamic kernel reads three vertices */
        uint32_t base = ab_level_u32(lv, DYNAMIC_PTR);
        uint32_t n = ab_u32(c, ab_level_read(c, lv, base, 4), 0);
        if (n >= 0x100)
            ab_fail(c, "dynamic list %#x: count %u", base, n);
        for (uint32_t e = 0; e < n; e++) {
            ab_view d = ab_level_read(c, lv, base + 0x10 + DYN_ENTRY * e, DYN_ENTRY);
            if (ab_u32(c, d, 0) != 1)
                ab_fail(c, "AREA01 dynamic record extent");
            for (int v = 0; v < 3; v++)
                add(keys, ab_u64(c, d, 0x50 + 64 * (size_t)v) & AB_CLD_MASK, ab_fmt(c, "AREA01 dynamic record %u", e));
        }
        /* export(): collect(..., rows[0]): the first census row's bindings */
        if (!ab_j_len(facts))
            ab_fail(c, "01.0: the census row has no captures");
        bound_models(c, lv, ab_j_at(facts, 0), keys);
        add(keys, FLOOR_TEX0[0] & AB_CLD_MASK, "AREA01 floor field (001E9E60)");
        add(keys, FLOOR_TEX0[1] & AB_CLD_MASK, "AREA01 floor field (001E9E60)");
        add(keys, FLOOR_TEX0[2] & AB_CLD_MASK, "AREA01 ripple surface (001E7D20)");
    } else {
        /* D_0028A5A4 is not read; every census row binds over the one disc-built image */
        for (size_t f = 0; f < ab_j_len(facts); f++)
            bound_models(c, lv, ab_j_at(facts, f), keys);
        /* a zero TEX0 is not a texture: AREA00's must be model 0's alone; AREA02 / 04 drop any */
        ab_texent *z = find(keys, 0);
        if (st->area == 0) {
            if (!z || !z->alive || !ab_texset_only(keys, z, ab_texset_label(keys, "AREA00 model 0")))
                ab_fail(c, "AREA00: the zero TEX0 is not model 0's alone");
        }
        if (z && z->alive) {
            z->alive = 0;
            memset(z->mask, 0, sizeof z->mask);
        }
    }
    shared_producers(c, keys);
    if (st->area == 0) {
        ab_view ov = ab_extract(c, "OVERLAY/AREA00.BIN");
        if (ov.n != 0x9F80 || memcmp(ov.p, "MWo3", 4) || ab_u32(c, ov, 4) != 1 || ab_u32(c, ov, 8) != OVERLAY_VADDR)
            ab_fail(c, "extract/OVERLAY/AREA00.BIN: not the original overlay");
        if (strcmp(ab_sha256_hex(c, ov.p, ov.n), AREA00_SHA256))
            ab_fail(c, "extract/OVERLAY/AREA00.BIN: not the pinned AREA00 overlay");
        for (size_t i = 0; i < sizeof AREA00_PACKETS / sizeof AREA00_PACKETS[0]; i++)
            add(keys, ab_u64(c, ov, AREA00_PACKETS[i] - OVERLAY_VADDR + 0x70) & AB_CLD_MASK,
                ab_fmt(c, "AREA00 packet %08X", AREA00_PACKETS[i]));
        add(keys, FLOOR_TEX0[0] & AB_CLD_MASK, "001E9E60 surface");
        add(keys, FLOOR_TEX0[2] & AB_CLD_MASK, "001E7D20 ripple surface");
    }
    /* the materials: the surface words are TCC 0 MODULATE; every other key a drawable CLUT texture
       with TFX 0 or 2 (a dropped zero key that a later source named again fails here too) */
    for (int i = 0; i < keys->n; i++) {
        ab_texent *e = &keys->e[i];
        if (!e->alive) {
            if (has_labels(e))
                ab_fail(c, "AREA%02d: the zero TEX0 is named again after it was dropped", st->area);
            continue;
        }
        uint64_t t = e->tex0;
        ab_tex0f f = ab_tex0_fields(t);
        int surface = 0;
        for (int k = 0; k < 3; k++)
            if ((st->area01 || k != 1) && t == (FLOOR_TEX0[k] & AB_CLD_MASK))
                surface = 1;
        int ok = surface ? f.tcc == 0 && f.tfx == 0 && drawable(t | 1ull << 34) : drawable(t) && (f.tfx == 0 || f.tfx == 2);
        if (!ok)
            ab_fail(c, "unsupported AREA%02d material %#llx", st->area, (unsigned long long)t);
    }
}

/* ---- FirstLevel.sources: (caller, label, DATA.DAT offset, size, extract file(s)) per upload ---- */

/* FirstLevel._extract_span: the chunk's f*_id*.bin files tile its region in file order; the names
   the section [off, off + size) spans, each sliced [lo:hi] unless whole */
static const char *extract_span(ab_ctx *c, const char *chunk, uint32_t off, uint32_t size)
{
    const char **names;
    int n = ab_extract_region_files(c, chunk, &names);
    ab_buf b;
    ab_buf_init(&b, c);
    uint64_t pos = 0, got = 0;
    int files = 0;
    for (int i = 0; i < n; i++) {
        const char *base = strrchr(names[i], '/');
        base = base ? base + 1 : names[i];
        size_t bl = strlen(base);
        if (base[0] != 'f' || !strstr(base, "_id") || bl < 4 || strcmp(base + bl - 4, ".bin"))
            continue;
        files++;
        uint64_t len = ab_extract(c, names[i]).n;
        if (pos + len > off && pos < (uint64_t)off + size) {
            uint64_t lo = (off > pos ? off : pos) - pos;
            uint64_t hi = ((uint64_t)off + size < pos + len ? (uint64_t)off + size : pos + len) - pos;
            ab_printf(&b, "%s%s", b.n ? " + " : "", names[i]);
            if (lo != 0 || hi != len)
                ab_printf(&b, "[0x%llx:0x%llx]", (unsigned long long)lo, (unsigned long long)hi);
            got += hi - lo;
        }
        pos += len;
    }
    if (!files)
        ab_fail(c, "%s: no extracted files", chunk);
    if (got != size)
        ab_fail(c, "%s [%#x, +%#x): the extract differs from DATA.DAT", chunk, off, size);
    ab_put(&b, "", 1);
    return (const char *)b.p;
}

static void source(ab_ctx *c, ab_json *arr, const char *caller, const char *label, const ab_block *b,
                   const char *chunk, uint32_t off, uint32_t size)
{
    ab_json *row = ab_j_arr(c);
    ab_j_push(row, ab_j_str(c, caller));
    ab_j_push(row, ab_j_str(c, label));
    ab_j_push(row, ab_j_int(c, (int64_t)b->offset + off));
    ab_j_push(row, ab_j_int(c, size));
    ab_j_push(row, ab_j_str(c, extract_span(c, chunk, off, size)));
    ab_j_push(arr, row);
}

static uint32_t entry_word(ab_ctx *c, const ab_block *b, uint32_t k, int second)
{
    if (0x20 + 8 * (size_t)k + 8 > b->room)
        ab_fail(c, "descriptor entry %u is outside the block", k);
    return ab_rd_u32(b->raw + 0x20 + 8 * k + 4 * second);
}

/* module_sections (area 0) / area_sections (area 1) */
static void sections(ab_ctx *c, ab_json *arr, const ab_block *b, const char *label, const char *chunk, int area,
                     const char *caller_a, const char *caller_b)
{
    uint32_t first = area ? b->first : 0;
    for (uint32_t k = first; k < first + b->count; k++)
        source(c, arr, caller_a, ab_fmt(c, "%s A%u", label, k), b, chunk, entry_word(c, b, k, 0),
               entry_word(c, b, k, 1));
    uint32_t pos = b->resident;
    for (uint32_t i = 0; i < b->b_count; i++) {
        uint32_t size = entry_word(c, b, first + b->count + i, 1);
        source(c, arr, caller_b, ab_fmt(c, "%s B%u", label, i), b, chunk, pos, size);
        pos += size;
    }
}

static void slot(ab_ctx *c, ab_json *arr, const char *caller, int sector, uint32_t s)
{
    ab_block b = ab_top_block(c, sector);
    uint32_t region, size;
    ab_status_module_slot(c, &b, s, &region, &size);
    source(c, arr, caller, ab_fmt(c, "sector %d slot 0x%x", sector, s), &b, ab_fmt(c, "chunk%02d", sector), region,
           size);
}

/* FirstLevel().world(area, sub) (mode 0, costume 0): its sources in upload order */
static ab_json *world_sources(ab_ctx *c, int area, int sub)
{
    ab_json *arr = ab_j_arr(c);
    ab_block lib = ab_top_block(c, 0x1B);
    sections(c, arr, &lib, "sector 27", "chunk27", 0, "001AB7E0 step 3: 001FF1E0(0x1B)",
             "001AB7E0 step 3: 001FF1E0(0x1B)");
    slot(c, arr, "001AD1A0: 00200830(D_0028A564)", 0x1B, 0x35);
    int sector = area + 4;
    ab_block top = ab_top_block(c, sector);
    const char *a = "001FFCD0 state 4: 001FF590(tag, 1)", *b7 = "001FFCD0 state 7/11";
    sections(c, arr, &top, ab_fmt(c, "sector %d", sector), ab_fmt(c, "chunk%02d", sector), 1, a, b7);
    slot(c, arr, "001FFCD0 state 7: 00200890", 3, 0x08);    /* player_texture_slot(0, 0) */
    if (ab_rd_u32(ab_index_descriptor(c, sector).p + 0x18)) {
        ab_block n = ab_nested_block(c, sector, sub);
        sections(c, arr, &n, ab_fmt(c, "sector %d nested %d", sector, sub), ab_fmt(c, "chunk%02d.n%d", sector, sub),
                 1, a, b7);
    }
    return arr;
}

/* ---- the export ---- */

static void export_catalog(ab_ctx *c, const style *st, const char *census_scope, const char *output,
                           const char *stem)
{
    ab_level lv;
    ab_level_open(c, &lv, ab_fmt(c, "%02d", st->area), st->sub);
    ab_json *census = ab_data_json(c, "tools/texture_census.json");
    ab_json *srow = ab_j_get(ab_j_get(census, "scopes"), census_scope);
    if (!srow)
        ab_fail(c, "%s: no row in texture_census.json", census_scope);
    ab_json *facts = ab_j_get(srow, "captures");
    ab_texset keys;
    ab_texset_init(&keys, c);
    collect(c, &lv, st, facts, &keys);
    ab_texent **e;
    int n = ab_texset_sorted(&keys, &e);
    /* texture_census.check_keys */
    ab_buf dg;
    ab_buf_init(&dg, c);
    for (int i = 0; i < n; i++)
        ab_printf(&dg, "%s%llx", i ? "," : "", (unsigned long long)e[i]->tex0);
    ab_json *pin = ab_j_get(ab_j_get(census, "outputs"), output);
    if (!pin)
        ab_fail(c, "%s: no key digest in texture_census.json; refusing a disc-only catalog", output);
    if (ab_j_as_int(ab_j_get(pin, "count")) != n || strcmp(ab_j_as_str(ab_j_get(pin, "sha256")), ab_sha256_hex(c, dg.p, dg.n)))
        ab_fail(c, "%s: %d keys differ from the census", output, n);
    /* O.disc_texels over FirstLevel.world(area, sub) */
    ab_gsimg world = ab_fl_world(c, st->area, st->sub, 0, 0);
    ab_residency res;
    ab_residency_init(c, &res, &world);
    uint8_t **tx = ab_alloc(c, sizeof(uint8_t *) * ((size_t)n + 1));
    size_t *sz = ab_alloc(c, sizeof(size_t) * ((size_t)n + 1));
    for (int i = 0; i < n; i++)
        tx[i] = ab_tex_resident(c, &res, e[i]->tex0, AB_TEXF_T4_ELSE, &sz[i]);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_emot(&b, e, tx, sz, n);
    ab_write_buf(c, ab_fmt(c, "%s.emot", stem), &b);
    /* the report */
    ab_json *r = ab_j_obj(c), *caps = ab_j_arr(c), *textures = ab_j_arr(c);
    for (size_t i = 0; i < ab_j_len(facts); i++)
        ab_j_push(caps, ab_j_str(c, ab_j_as_str(ab_j_get(ab_j_at(facts, i), "name"))));
    ab_j_set(r, "area", ab_j_int(c, st->area));
    ab_j_set(r, "sub", ab_j_int(c, st->sub));
    if (!st->area01)
        ab_j_set(r, "reference", ab_j_str(c, "fork"));   /* reference_root.label(): the default mode */
    ab_j_set(r, "count", ab_j_int(c, n));
    ab_j_set(r, "bytes", ab_j_int(c, (int64_t)b.n));
    ab_j_set(r, "captures", caps);
    ab_j_set(r, "sources", world_sources(c, st->area, st->sub));
    for (int i = 0; i < n; i++) {
        ab_json *t = ab_j_obj(c);
        ab_j_set(t, "tex0", ab_j_str(c, ab_fmt(c, "0x%016llx", (unsigned long long)e[i]->tex0)));
        ab_j_set(t, "users", ab_texset_users(&keys, e[i]));
        if (st->area01)
            ab_j_set(t, "bytes", ab_j_int(c, (int64_t)sz[i]));
        ab_j_set(t, "sha256", ab_j_str(c, ab_sha256_hex(c, tx[i], sz[i])));
        ab_j_push(textures, t);
    }
    ab_j_set(r, "textures", textures);
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, r, st->area01 ? 1 : 2, 0);
    ab_puts(&j, "\n");
    ab_write_buf(c, ab_fmt(c, "%s.json", stem), &j);
}

void step_area01_world_textures(ab_ctx *c)
{
    style st = {1, 0, 1};
    export_catalog(c, &st, "01.0", "area01_world_textures", "area01_world_textures");
}

static void area_subs(ab_ctx *c, int area, int nsubs)
{
    for (int sub = 0; sub < nsubs; sub++) {
        style st = {area, sub, 0};
        export_catalog(c, &st, ab_fmt(c, "%02d.%d", area, sub), ab_fmt(c, "area%02d_world_textures/%d", area, sub),
                       ab_fmt(c, "area%02d_sub%d_world_textures", area, sub));
    }
}

void step_area00_world_textures(ab_ctx *c) { area_subs(c, 0, 2); }
void step_area02_world_textures(ab_ctx *c) { area_subs(c, 2, 2); }
void step_area04_world_textures(ab_ctx *c) { area_subs(c, 4, 1); }

/* ---- area03x_textures@PROFILE: the three level tools per sub, into build/area03x/assets/tree/ ---- */

void ab_level_world_textures_sub(ab_ctx *c, const char *profile, int sub);     /* steps/level_textures.c */
void ab_player_texture_variants_sub(ab_ctx *c, const char *profile, int sub);  /* steps/level_textures.c */
void ab_level_shadow_receivers_sub(ab_ctx *c, const char *profile, int sub);   /* steps/level_shadows.c */

void step_area03x_textures(ab_ctx *c)
{
    const char *at = strchr(ab_step_name(c), '@');
    if (!at || (strcmp(at + 1, "03x") && strcmp(at + 1, "04x")))
        ab_fail(c, "step %s: not a 03x / 04x profile", ab_step_name(c));
    const int *subs;
    int n = ab_level_subs(at + 1, &subs);
    for (int i = 0; i < n; i++) {
        ab_level_world_textures_sub(c, at + 1, subs[i]);
        ab_level_shadow_receivers_sub(c, at + 1, subs[i]);
        ab_player_texture_variants_sub(c, at + 1, subs[i]);
    }
}
