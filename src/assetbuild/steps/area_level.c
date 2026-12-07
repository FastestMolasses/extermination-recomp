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

static void level_export(ab_ctx *c, const level_spec *S)
{
    ab_level lv;
    ab_level_open(c, &lv, S->profile, S->sub);
    uint32_t cells_table = ab_level_u32(&lv, D_0028A5A8);
    uint32_t bank = ab_level_u32(&lv, D_0028A5A0), dyn_base = ab_level_u32(&lv, D_0028A5A4);
    ab_bank_obj *objs;
    int nobj = ab_bank_objects(c, &lv, bank, &objs);
    uint32_t ndyn = ab_rd_u32(ab_level_read(c, &lv, dyn_base, 4).p);
    if (ndyn >= 0x100)
        ab_fail(c, "dynamic list 0x%x: %u entries", dyn_base, ndyn);
    uint32_t prim = ab_level_template_prim(c);
    const char *level = ab_fmt(c, "%s/level", S->out);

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
    ab_view dyn_bytes = ab_level_read(c, &lv, dyn_base, 0x10 + (size_t)DYN_ENTRY * ndyn);
    ab_emsc_write(c, ab_fmt(c, "%s/dynamic_objects.emsc", level), dyn_base, dyn_bytes);

    /* the cell directory, up to the end of the file holding it */
    const ab_lrow *cr = ab_level_locate(&lv, cells_table);
    if (!cr)
        ab_fail(c, "cell table 0x%x is outside the load map", cells_table);
    ab_view tail = ab_level_read(c, &lv, cells_table, cr->addr + cr->size - cells_table);
    ab_cells cells;
    ab_cell_directory(c, tail.p, tail.n, &cells);
    ab_write(c, ab_fmt(c, "%s/%s", S->out, S->cells_name), tail.p, cells.size);

    ab_json *coll = ab_area_collision(c, &lv, ab_fmt(c, "%s/%s", S->out, S->emcl_name));

    ab_json *rep = ab_j_obj(c);
    ab_j_set(rep, "area", ab_j_int(c, lv.area));
    ab_j_set(rep, "sub", ab_j_int(c, lv.sub));
    ab_j_set(rep, "load_map", ab_area_load_map_json(c, &lv));
    ab_j_set(rep, "load_info", ab_area_block_info_json(c, &lv));
    ab_j_set(rep, "load_map_bytes_equal", ab_j_obj(c));
    ab_j_set(rep, "descriptor_buffer", ab_j_obj(c));
    ab_json *sb = ab_j_obj(c), *span = ab_j_arr(c);
    ab_j_push(span, hexs(c, bank));
    ab_j_push(span, hexs(c, hi));
    ab_j_set(sb, "address", hexs(c, bank));
    ab_j_set(sb, "objects", ab_j_int(c, nobj));
    ab_j_set(sb, "grid", ab_j_null(c));
    ab_j_set(sb, "span", span);
    ab_j_set(sb, "sha256", ab_j_str(c, ab_sha256_hex(c, bank_bytes.p, bank_bytes.n)));
    ab_j_set(rep, "static_bank", sb);
    ab_json *dl = ab_j_obj(c);
    ab_j_set(dl, "address", hexs(c, dyn_base));
    ab_j_set(dl, "entries", ab_j_int(c, ndyn));
    ab_j_set(dl, "sha256", ab_j_str(c, ab_sha256_hex(c, dyn_bytes.p, dyn_bytes.n)));
    ab_j_set(dl, "note", ab_j_str(c, "kernel 0x00237450 with the entry +0x34 translation; exported raw, not as EMDL"));
    ab_j_set(rep, "dynamic_list", dl);
    ab_j_set(rep, "kicks", ab_j_null(c));
    ab_j_set(rep, "distinct_level_refs", ab_j_null(c));
    ab_json *ls = ab_j_obj(c);
    ab_j_set(ls, "prim", hexs(c, prim));
    ab_j_set(ls, "test_1", hexs(c, AB_GS_CLASS0_TEST));
    ab_j_set(ls, "alpha_1", hexs(c, AB_GS_CLASS0_ALPHA));
    ab_j_set(ls, "tex1_1", hexs(c, AB_GS_CLASS0_TEX1));
    ab_j_set(ls, "clamp_1", hexs(c, AB_GS_CLASS0_CLAMP));
    ab_j_set(rep, "level_state", ls);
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
    ab_j_set(rep, "textures", tx);
    ab_j_set(rep, "zones", zrows);
    ab_json *cj = ab_j_obj(c), *b29 = ab_j_arr(c);
    for (uint32_t u = 0; u < cells.count; u++)
        if (cells.present[u] && (cells.flags[u] & 1))
            ab_j_push(b29, ab_j_int(c, u));
    ab_j_set(cj, "address", hexs(c, cells_table));
    ab_j_set(cj, "count", ab_j_int(c, cells.count));
    ab_j_set(cj, "bytes", ab_j_int(c, cells.size));
    ab_j_set(cj, "sha256", ab_j_str(c, ab_sha256_hex(c, tail.p, cells.size)));
    ab_j_set(cj, "bit29_uids", b29);
    ab_j_set(cj, "moved_uids", ab_j_arr(c));
    ab_j_set(cj, "captures", ab_j_arr(c));
    ab_j_set(rep, "cells", cj);
    ab_j_set(rep, "collision", coll);
    ab_j_set(rep, "background", ab_j_arr(c));
    ab_j_set(rep, "ctx_room_block", ab_j_arr(c));
    ab_j_set(rep, "ram_source",
             ab_j_str(c, ab_fmt(c, "disc (%s): the RAM checks were skipped", ab_area_capture_name(c, &lv))));
    ab_buf jb;
    ab_buf_init(&jb, c);
    ab_json_dump(&jb, rep, 1, 0);
    ab_put(&jb, "\n", 1);
    ab_write_buf(c, ab_fmt(c, "%s/level.json", level), &jb);
}

void step_area01_level(ab_ctx *c)
{
    static const level_spec S = {"01", 0, "area01", "area01_cells.bin", "area01.emcl"};
    level_export(c, &S);
}
