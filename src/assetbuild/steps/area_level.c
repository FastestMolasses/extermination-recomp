/* The area level steps (the port's tools/export_area01_level.py and its per-area copies) on the
 * shared level writer ab_area.c: the static bank's zone EMDLs with their GS material codes, the bank
 * and dynamic list as EMSC windows, the cell directory, the collision EMCL and scene.txt line, and
 * level.json. The disc-only path: the capture checks (kicks, GS freezes, cell hulls, collision RAM,
 * background, ctx room block) need recorded captures and are skipped, as the Python skips them. */
#include "../ab.h"
#include "../ab_area.h"
#include "../ab_gsworld.h"
#include <string.h>

#define D_0028A5A0 0x28A5A0u
#define D_0028A5A4 0x28A5A4u
#define D_0028A5A8 0x28A5A8u
#define UNIT 0x820u
#define DYN_ENTRY 0x860u

typedef struct {
    const char *profile;
    int sub;
    const char *out;        /* "area01" */
    const char *cells_name; /* "area01_cells.bin" */
    const char *emcl_name;  /* "area01.emcl" */
} level_spec;

static ab_json *hexs(ab_ctx *c, uint64_t v) { return ab_j_str(c, ab_fmt(c, "0x%llx", (unsigned long long)v)); }

typedef struct {
    ab_level lv;
    uint32_t bank, dyn_base, ndyn, hi, prim;
    int nobj;
    ab_view bank_bytes;
    ab_json *zones, *textures;
} lvl;

/* the zones, their GS materials and the static bank window of one area/sub into `level` */
static void level_zones(ab_ctx *c, lvl *L, const char *profile, int sub, const char *level, int dynamic)
{
    ab_level_open(c, &L->lv, profile, sub);
    ab_level *lvp = &L->lv;
#define lv (*lvp)
    uint32_t bank = ab_level_u32(&lv, D_0028A5A0), dyn_base = ab_level_u32(&lv, D_0028A5A4);
    ab_bank_obj *objs;
    int nobj = ab_bank_objects(c, &lv, bank, &objs);
    uint32_t ndyn = 0;
    if (dynamic) {
        ndyn = ab_rd_u32(ab_level_read(c, &lv, dyn_base, 4).p);
        if (ndyn >= 0x100)
            ab_fail(c, "dynamic list 0x%x: %u entries", dyn_base, ndyn);
    }
    uint32_t prim = ab_level_template_prim(c);
    uint32_t *xfer, *secs;
    size_t nx, ns;
    uint8_t *lm = ab_gs_area_localmem_log(c, lv.area, lv.sub, &xfer, &nx, &secs, &ns);

    /* build_zones + texture_alphas over objects[1:] */
    ab_zone *zones = ab_alloc(c, sizeof *zones * (size_t)(nobj + 1));
    int nz = 0;
    ab_alphas alphas;
    ab_alphas_init(&alphas, c);
    for (int i = 1; i < nobj; i++) {
        const char *label = ab_area_label_of(c, &lv, objs[i].obj + 0x40);
        ab_zone *z = NULL;
        for (int k = 0; k < nz; k++)
            if (!strcmp(zones[k].label, label))
                z = &zones[k];
        if (!z) {
            z = &zones[nz++];
            ab_zone_init(z, c, label);
            z->first_id = objs[i].ident;
        }
        ab_view d = ab_level_read(c, &lv, objs[i].obj + 0x40, (size_t)UNIT * objs[i].units);
        ab_zone_add(c, z, d.p, d.n, &alphas);
        if (objs[i].ident < z->first_id)
            z->first_id = objs[i].ident;
        if (objs[i].ident > z->last_id)
            z->last_id = objs[i].ident;
        z->nids++;
    }
    /* sorted by the file's place in the load map (a stable sort of first-use order) */
    int *order = ab_alloc(c, sizeof(int) * (size_t)(nz + 1));
    for (int i = 0; i < nz; i++)
        order[i] = i;
    for (int i = 1; i < nz; i++)
        for (int j = i; j > 0 && ab_area_label_order(&lv, zones[order[j - 1]].label) >
                                     ab_area_label_order(&lv, zones[order[j]].label); j--) {
            int t = order[j];
            order[j] = order[j - 1];
            order[j - 1] = t;
        }
    ab_json *zrows = ab_j_arr(c);
    for (int n = 0; n < nz; n++) {
        ab_zone *z = &zones[order[n]];
        if (z->bad)
            ab_fail(c, "%s: %ld records with a non-zero palette slot", z->label, z->bad);
        const char *base = strrchr(z->label, '/');
        base = base ? base + 1 : z->label;
        const char *dot = strchr(base, '.');
        const char *name = ab_fmt(c, "%02d_%.*s.emdl", n, dot ? (int)(dot - base) : (int)strlen(base), base);
        const char *sha = ab_zone_write(c, z, ab_fmt(c, "%s/%s", level, name), lm, prim, &alphas);
        ab_json *r = ab_j_obj(c);
        ab_j_set(r, "zone", ab_j_str(c, name));
        ab_j_set(r, "source", ab_j_str(c, z->label));
        ab_j_set(r, "objects", ab_j_int(c, z->nids));
        ab_j_set(r, "first_object", ab_j_int(c, z->first_id));
        ab_j_set(r, "last_object", ab_j_int(c, z->last_id));
        ab_j_set(r, "records", ab_j_int(c, z->records));
        ab_j_set(r, "vertices", ab_j_int(c, z->m.nv));
        ab_j_set(r, "triangles", ab_j_int(c, z->m.ntri / 3));
        ab_j_set(r, "textures", ab_j_int(c, z->m.ntex));
        ab_j_set(r, "untextured_vertices", ab_j_int(c, ab_zone_untextured(z)));
        ab_j_set(r, "sha256", ab_j_str(c, sha));
        ab_j_push(zrows, r);
    }

    /* the bank and the dynamic list as EMSC windows */
    uint32_t hi = 0;
    for (int i = 0; i < nobj; i++) {
        uint32_t e = objs[i].obj + 0x40 + UNIT * objs[i].units;
        if (e > hi)
            hi = e;
    }
    ab_view bank_bytes = ab_level_read(c, &lv, bank, hi - bank);
    ab_emsc_write(c, ab_fmt(c, "%s/static_bank.emsc", level), bank, bank_bytes);
    ab_json *tx = ab_j_obj(c), *ta = ab_j_arr(c), *sa = ab_j_arr(c);
    for (size_t i = 0; i < nx; i += 6) {
        ab_json *row = ab_j_arr(c);
        for (int k = 0; k < 6; k++)
            ab_j_push(row, ab_j_int(c, xfer[i + k]));
        ab_j_push(ta, row);
    }
    for (size_t i = 0; i < ns; i += 2) {
        ab_json *row = ab_j_arr(c);
        ab_j_push(row, ab_j_int(c, secs[i]));
        ab_j_push(row, ab_j_int(c, secs[i + 1]));
        ab_j_push(sa, row);
    }
    ab_j_set(tx, "source", ab_j_str(c, "level-load GS upload replayed from the disc image"));
    ab_j_set(tx, "transfers", ta);
    ab_j_set(tx, "sections", sa);
    ab_j_set(tx, "texture_comparisons_with_captures", ab_j_int(c, 0));
#undef lv
    L->bank = bank;
    L->dyn_base = dyn_base;
    L->ndyn = ndyn;
    L->hi = hi;
    L->prim = prim;
    L->nobj = nobj;
    L->bank_bytes = bank_bytes;
    L->zones = zrows;
    L->textures = tx;
}

static ab_json *static_bank_json(ab_ctx *c, const lvl *L)
{
    ab_json *sb = ab_j_obj(c), *span = ab_j_arr(c);
    ab_j_push(span, hexs(c, L->bank));
    ab_j_push(span, hexs(c, L->hi));
    ab_j_set(sb, "address", hexs(c, L->bank));
    ab_j_set(sb, "objects", ab_j_int(c, L->nobj));
    ab_j_set(sb, "grid", ab_j_null(c));
    ab_j_set(sb, "span", span);
    ab_j_set(sb, "sha256", ab_j_str(c, ab_sha256_hex(c, L->bank_bytes.p, L->bank_bytes.n)));
    return sb;
}

static ab_json *level_state_json(ab_ctx *c, uint32_t prim)
{
    ab_json *ls = ab_j_obj(c);
    ab_j_set(ls, "prim", hexs(c, prim));
    ab_j_set(ls, "test_1", hexs(c, AB_GS_CLASS0_TEST));
    ab_j_set(ls, "alpha_1", hexs(c, AB_GS_CLASS0_ALPHA));
    ab_j_set(ls, "tex1_1", hexs(c, AB_GS_CLASS0_TEX1));
    ab_j_set(ls, "clamp_1", hexs(c, AB_GS_CLASS0_CLAMP));
    return ls;
}

/* check_cells over the disc image: the directory up to the end of the file holding it */
static ab_view cell_bytes(ab_ctx *c, const ab_level *lv, ab_cells *cells)
{
    uint32_t cells_table = ab_level_u32(lv, D_0028A5A8);
    const ab_lrow *cr = ab_level_locate(lv, cells_table);
    if (!cr)
        ab_fail(c, "cell table 0x%x is outside the load map", cells_table);
    ab_view tail = ab_level_read(c, lv, cells_table, cr->addr + cr->size - cells_table);
    ab_cell_directory(c, tail.p, tail.n, cells);
    return (ab_view){tail.p, cells->size};
}

static void write_json(ab_ctx *c, const char *rel, ab_json *j)
{
    ab_buf jb;
    ab_buf_init(&jb, c);
    ab_json_dump(&jb, j, 1, 0);
    ab_put(&jb, "\n", 1);
    ab_write_buf(c, rel, &jb);
}


static void level_export(ab_ctx *c, const level_spec *S)
{
    lvl L;
    const char *level = ab_fmt(c, "%s/level", S->out);
    level_zones(c, &L, S->profile, S->sub, level, 1);
    const ab_level *lvp = &L.lv;
    ab_view dyn_bytes = ab_level_read(c, lvp, L.dyn_base, 0x10 + (size_t)DYN_ENTRY * L.ndyn);
    ab_emsc_write(c, ab_fmt(c, "%s/dynamic_objects.emsc", level), L.dyn_base, dyn_bytes);
    ab_cells cells;
    ab_view cb = cell_bytes(c, lvp, &cells);
    ab_write(c, ab_fmt(c, "%s/%s", S->out, S->cells_name), cb.p, cb.n);
    ab_json *coll = ab_area_collision(c, lvp, ab_fmt(c, "%s/%s", S->out, S->emcl_name));
    ab_json *rep = ab_j_obj(c);
    ab_j_set(rep, "area", ab_j_int(c, lvp->area));
    ab_j_set(rep, "sub", ab_j_int(c, lvp->sub));
    ab_j_set(rep, "load_map", ab_area_load_map_json(c, lvp));
    ab_j_set(rep, "load_info", ab_area_block_info_json(c, lvp));
    ab_j_set(rep, "load_map_bytes_equal", ab_j_obj(c));
    ab_j_set(rep, "descriptor_buffer", ab_j_obj(c));
    ab_j_set(rep, "static_bank", static_bank_json(c, &L));
    ab_json *dl = ab_j_obj(c);
    ab_j_set(dl, "address", hexs(c, L.dyn_base));
    ab_j_set(dl, "entries", ab_j_int(c, L.ndyn));
    ab_j_set(dl, "sha256", ab_j_str(c, ab_sha256_hex(c, dyn_bytes.p, dyn_bytes.n)));
    ab_j_set(dl, "note", ab_j_str(c, "kernel 0x00237450 with the entry +0x34 translation; exported raw, not as EMDL"));
    ab_j_set(rep, "dynamic_list", dl);
    ab_j_set(rep, "kicks", ab_j_null(c));
    ab_j_set(rep, "distinct_level_refs", ab_j_null(c));
    ab_j_set(rep, "level_state", level_state_json(c, L.prim));
    ab_j_set(rep, "textures", L.textures);
    ab_j_set(rep, "zones", L.zones);
    ab_json *cj = ab_j_obj(c), *b29 = ab_j_arr(c);
    for (uint32_t u = 0; u < cells.count; u++)
        if (cells.present[u] && (cells.flags[u] & 1))
            ab_j_push(b29, ab_j_int(c, u));
    ab_j_set(cj, "address", hexs(c, ab_level_u32(lvp, D_0028A5A8)));
    ab_j_set(cj, "count", ab_j_int(c, cells.count));
    ab_j_set(cj, "bytes", ab_j_int(c, cells.size));
    ab_j_set(cj, "sha256", ab_j_str(c, ab_sha256_hex(c, cb.p, cb.n)));
    ab_j_set(cj, "bit29_uids", b29);
    ab_j_set(cj, "moved_uids", ab_j_arr(c));
    ab_j_set(cj, "captures", ab_j_arr(c));
    ab_j_set(rep, "cells", cj);
    ab_j_set(rep, "collision", coll);
    ab_j_set(rep, "background", ab_j_arr(c));
    ab_j_set(rep, "ctx_room_block", ab_j_arr(c));
    ab_j_set(rep, "ram_source",
             ab_j_str(c, ab_fmt(c, "disc (%s): the RAM checks were skipped", ab_area_capture_name(c, lvp))));
    write_json(c, ab_fmt(c, "%s/level.json", level), rep);
}

void step_area01_level(ab_ctx *c)
{
    static const level_spec S = {"01", 0, "area01", "area01_cells.bin", "area01.emcl"};
    level_export(c, &S);
}

/* ---- area00_level (tools/export_area00_level.py): both subs' zones and static bank, no dynamic
   list (D_0028A5A4 still holds AREA01's), then sub 0's cell directory and collision with
   cells.json at the area root ---- */

#define AREA00_SUB_SPLIT 0x15CE380u   /* the first resident address where the n0 and n1 loads differ */
#define D_0028A59C 0x28A59Cu
#define D_0028A598 0x28A598u

void step_area00_level(ab_ctx *c)
{
    lvl L[2];
    for (int sub = 0; sub < 2; sub++) {
        const char *level = ab_fmt(c, "area00/sub%d/level", sub);
        level_zones(c, &L[sub], "00", sub, level, 0);
        const ab_level *lvp = &L[sub].lv;
        if (strcmp(ab_j_as_str(ab_j_get(ab_area_block_info_json(c, lvp), "nested")), ab_fmt(c, "chunk04.n%d", sub)))
            ab_fail(c, "AREA00 sub %d: not the chunk04.n%d load", sub, sub);
        ab_json *caps = ab_j_arr(c);
        ab_j_push(caps, ab_j_str(c, ab_area_capture_name(c, lvp)));
        ab_json *rep = ab_j_obj(c);
        ab_j_set(rep, "area", ab_j_int(c, 0));
        ab_j_set(rep, "sub", ab_j_int(c, sub));
        ab_j_set(rep, "captures", caps);
        ab_j_set(rep, "load_map", ab_area_load_map_json(c, lvp));
        ab_j_set(rep, "load_info", ab_area_block_info_json(c, lvp));
        ab_j_set(rep, "load_map_bytes_equal", ab_j_obj(c));
        ab_json *buf = ab_j_obj(c);
        ab_j_set(buf, ab_area_capture_name(c, lvp), ab_j_str(c, "equal to the disc sector"));
        ab_j_set(rep, "descriptor_buffer", buf);
        ab_j_set(rep, "static_bank", static_bank_json(c, &L[sub]));
        ab_json *dl = ab_j_obj(c);
        ab_j_set(dl, "d_0028a5a4", hexs(c, L[sub].dyn_base));
        ab_j_set(dl, "drawn", ab_j_bool(c, 0));
        ab_j_set(dl, "note", ab_j_str(c, "stage 0x000N is not in 001D5370's dynamic-pass switch; no capture draws a "
                                         "kernel-0x00237450 kick; D_0028A5A4 is the AREA01 value"));
        ab_j_set(rep, "dynamic_list", dl);
        ab_j_set(rep, "kicks", ab_j_null(c));
        ab_j_set(rep, "distinct_level_refs", ab_j_null(c));
        ab_j_set(rep, "level_state", level_state_json(c, L[sub].prim));
        ab_j_set(rep, "textures", L[sub].textures);
        ab_j_set(rep, "zones", L[sub].zones);
        ab_j_set(rep, "background", ab_j_arr(c));
        ab_j_set(rep, "ctx_room_block", ab_j_arr(c));
        ab_json *sh = ab_j_obj(c);
        ab_j_set(sh, "loaded_sub_proof", ab_j_obj(c));
        ab_j_set(rep, "shared", sh);
        ab_j_set(rep, "ram_source",
                 ab_j_str(c, ab_fmt(c, "disc (%s): the RAM checks were skipped", ab_area_capture_name(c, lvp))));
        write_json(c, ab_fmt(c, "%s/level.json", level), rep);
    }
    /* the two loads share everything below AREA00_SUB_SPLIT, where the grid, the cell directory and
       the model bank live */
    const ab_level *l0 = &L[0].lv, *l1 = &L[1].lv;
    uint32_t lo = 0xFFFFFFFFu;
    for (int i = 0; i < l0->nrows; i++)
        if (l0->rows[i].addr >= 0x13E0B80u && l0->rows[i].addr < lo)
            lo = l0->rows[i].addr;
    if (lo >= AREA00_SUB_SPLIT ||
        memcmp(ab_level_read(c, l0, lo, AREA00_SUB_SPLIT - lo).p, ab_level_read(c, l1, lo, AREA00_SUB_SPLIT - lo).p,
               AREA00_SUB_SPLIT - lo))
        ab_fail(c, "AREA00: the sub loads differ below 0x%x", AREA00_SUB_SPLIT);
    if (!memcmp(ab_level_read(c, l0, AREA00_SUB_SPLIT, 16).p, ab_level_read(c, l1, AREA00_SUB_SPLIT, 16).p, 16))
        ab_fail(c, "AREA00: the sub loads agree at 0x%x", AREA00_SUB_SPLIT);
    static const uint32_t PTRS[3] = {D_0028A598, D_0028A5A8, D_0028A59C};
    for (int k = 0; k < 3; k++) {
        uint32_t a = ab_level_u32(l0, PTRS[k]);
        if (a < lo || a >= AREA00_SUB_SPLIT)
            ab_fail(c, "AREA00: pointer 0x%x = 0x%x is not in the shared load", PTRS[k], a);
    }
    ab_cells cells;
    ab_view cb = cell_bytes(c, l0, &cells);
    ab_write(c, "area00/area00_cells.bin", cb.p, cb.n);
    ab_json *coll = ab_area_collision(c, l0, "area00/area00.emcl");
    ab_json *cj = ab_j_obj(c), *fl = ab_j_obj(c);
    for (uint32_t u = 0; u < cells.count; u++)
        if (cells.present[u] && cells.flags[u])
            ab_j_set(fl, ab_fmt(c, "%u", u), ab_j_int(c, cells.flags[u]));
    ab_j_set(cj, "address", hexs(c, ab_level_u32(l0, D_0028A5A8)));
    ab_j_set(cj, "count", ab_j_int(c, cells.count));
    ab_j_set(cj, "bytes", ab_j_int(c, cells.size));
    ab_j_set(cj, "sha256", ab_j_str(c, ab_sha256_hex(c, cb.p, cb.n)));
    ab_j_set(cj, "flag_uids", fl);
    ab_j_set(cj, "moved_uids", ab_j_arr(c));
    ab_j_set(cj, "flag_calls", ab_j_obj(c));
    ab_j_set(cj, "captures", ab_j_arr(c));
    ab_json *top = ab_j_obj(c);
    ab_j_set(top, "cells", cj);
    ab_j_set(top, "collision", coll);
    write_json(c, "area00/cells.json", top);
}

/* ---- the sub exporters of export_area02_level.py / export_area04_level.py: per sub, the zones,
   the static bank (and the dynamic list where the map holds it), the cell directory, the grid
   section's EMCL (run_collision over the section alone) and cells.json, then level.json ---- */

typedef struct {
    const char *profile;
    int area, sub;
    const char *dyn_note;       /* NULL: a dynamic list in the map, exported; else the "not drawn" note */
    int flag_calls;             /* cells.json carries flag_calls */
} sub_spec;

static void sub_export(ab_ctx *c, const sub_spec *S)
{
    const char *out = ab_fmt(c, "area%02d/sub%d", S->area, S->sub);
    const char *level = ab_fmt(c, "%s/level", out);
    lvl L;
    level_zones(c, &L, S->profile, S->sub, level, !S->dyn_note);
    const ab_level *lvp = &L.lv;
    if (strcmp(ab_j_as_str(ab_j_get(ab_area_block_info_json(c, lvp), "nested")),
               ab_fmt(c, "chunk%02d.n%d", S->area + 4, S->sub)))
        ab_fail(c, "AREA%02d sub %d: not the chunk%02d.n%d load", S->area, S->sub, S->area + 4, S->sub);
    int in_map = ab_level_locate(lvp, L.dyn_base) != NULL;
    if (S->dyn_note ? in_map : !in_map)
        ab_fail(c, "sub %d: D_0028A5A4 = 0x%x %s the load map", S->sub, L.dyn_base, in_map ? "lies in" : "outside");
    ab_view dyn_bytes = {0};
    if (!S->dyn_note) {
        dyn_bytes = ab_level_read(c, lvp, L.dyn_base, 0x10 + (size_t)DYN_ENTRY * L.ndyn);
        ab_emsc_write(c, ab_fmt(c, "%s/dynamic_objects.emsc", level), L.dyn_base, dyn_bytes);
    }
    ab_cells cells;
    ab_view cb = cell_bytes(c, lvp, &cells);
    ab_write(c, ab_fmt(c, "%s/area%02d_cells.bin", out, S->area), cb.p, cb.n);
    ab_json *cj = ab_j_obj(c), *fl = ab_j_obj(c);
    for (uint32_t u = 0; u < cells.count; u++)
        if (cells.present[u] && cells.flags[u])
            ab_j_set(fl, ab_fmt(c, "%u", u), ab_j_int(c, cells.flags[u]));
    ab_j_set(cj, "address", hexs(c, ab_level_u32(lvp, D_0028A5A8)));
    ab_j_set(cj, "count", ab_j_int(c, cells.count));
    ab_j_set(cj, "bytes", ab_j_int(c, cells.size));
    ab_j_set(cj, "sha256", ab_j_str(c, ab_sha256_hex(c, cb.p, cb.n)));
    ab_j_set(cj, "flag_uids", fl);
    ab_j_set(cj, "moved_uids", ab_j_arr(c));
    if (S->flag_calls)
        ab_j_set(cj, "flag_calls", ab_j_obj(c));
    ab_j_set(cj, "captures", ab_j_arr(c));
    ab_json *coll = ab_area_collision_section(c, lvp, ab_fmt(c, "%s/area%02d.emcl", out, S->area));
    ab_json *top = ab_j_obj(c);
    ab_j_set(top, "cells", cj);
    ab_j_set(top, "collision", coll);
    write_json(c, ab_fmt(c, "%s/cells.json", out), top);

    const char *cap = ab_area_capture_name(c, lvp);
    ab_json *caps = ab_j_arr(c), *buf = ab_j_obj(c);
    ab_j_push(caps, ab_j_str(c, cap));
    ab_j_set(buf, cap, ab_j_str(c, "equal to the disc sector"));
    ab_json *rep = ab_j_obj(c);
    ab_j_set(rep, "area", ab_j_int(c, S->area));
    ab_j_set(rep, "sub", ab_j_int(c, S->sub));
    ab_j_set(rep, "captures", caps);
    ab_j_set(rep, "load_map", ab_area_load_map_json(c, lvp));
    ab_j_set(rep, "load_info", ab_area_block_info_json(c, lvp));
    ab_j_set(rep, "load_map_bytes_equal", ab_j_obj(c));
    ab_j_set(rep, "descriptor_buffer", buf);
    ab_j_set(rep, "static_bank", static_bank_json(c, &L));
    ab_json *dl = ab_j_obj(c);
    if (S->dyn_note) {
        ab_j_set(dl, "d_0028a5a4", hexs(c, L.dyn_base));
        ab_j_set(dl, "drawn", ab_j_bool(c, 0));
        ab_j_set(dl, "note", ab_j_str(c, S->dyn_note));
    } else {
        ab_j_set(dl, "address", hexs(c, L.dyn_base));
        ab_j_set(dl, "entries", ab_j_int(c, L.ndyn));
        ab_j_set(dl, "source", ab_j_str(c, ab_area_label_of(c, lvp, L.dyn_base)));
        ab_j_set(dl, "sha256", ab_j_str(c, ab_sha256_hex(c, dyn_bytes.p, dyn_bytes.n)));
        ab_j_set(dl, "note", ab_j_str(c, "kernel 0x00237450 with the entry +0x34 translation; exported raw, not as EMDL"));
    }
    ab_j_set(rep, "dynamic_list", dl);
    ab_j_set(rep, "kicks", ab_j_null(c));
    ab_j_set(rep, "distinct_level_refs", ab_j_null(c));
    ab_j_set(rep, "level_state", level_state_json(c, L.prim));
    ab_j_set(rep, "textures", L.textures);
    ab_j_set(rep, "zones", L.zones);
    ab_j_set(rep, "background", ab_j_arr(c));
    ab_j_set(rep, "ctx_room_block", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ab_j_str(c, ab_fmt(c, "disc (%s): the RAM checks were skipped", cap)));
    write_json(c, ab_fmt(c, "%s/level.json", level), rep);
}

/* loaded_sub_proof.json with no captures: no rows */
static void empty_proof(ab_ctx *c, int area) { ab_write(c, ab_fmt(c, "area%02d/loaded_sub_proof.json", area), "{}\n", 3); }

void step_area02_level(ab_ctx *c)
{
    empty_proof(c, 2);
    for (int sub = 0; sub < 2; sub++) {
        sub_spec S = {"02", 2, sub, "D_0028A5A4 lies outside the load map (the AREA01 value); no capture draws a "
                                    "kernel-0x00237450 kick", 1};
        sub_export(c, &S);
    }
}

void step_area04_level(ab_ctx *c)
{
    empty_proof(c, 4);
    sub_spec S = {"04", 4, 0, NULL, 0};
    sub_export(c, &S);
}

/* ---- for the area "assets" steps (steps/assets_*.c): level_zones over a profile/sub into a
   caller's folder ---- */
void ab_area_zones(ab_ctx *c, const char *profile, int sub, const char *level, int dynamic, ab_area_zone_set *o)
{
    lvl *L = ab_alloc(c, sizeof *L);
    level_zones(c, L, profile, sub, level, dynamic);
    o->lv = L->lv;
    o->bank = L->bank;
    o->dyn_base = L->dyn_base;
    o->ndyn = L->ndyn;
    o->hi = L->hi;
    o->prim = L->prim;
    o->nobj = L->nobj;
    o->bank_bytes = L->bank_bytes;
    o->zones = L->zones;
    o->textures = L->textures;
}
