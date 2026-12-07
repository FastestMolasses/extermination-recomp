/* The later areas' level steps (the LEVELS lane): the port's tools/export_area22_level.py,
 * export_area06_level.py, export_area13_level.py (export_target: AREA13 and AREA19 sub 0),
 * export_area19_level.py, on the shared level writer (ab_area.c, steps/area_level.c). Each is
 * export_area01_level.py's pipeline over another load-map builder (ab_level.c: AREA22's flat id
 * rows, AREA06's id relabelling, AREA13's top + nested): the zone EMDLs with their GS material
 * codes, the static bank (and AREA06's dynamic list) as EMSC windows, the cell directory, the
 * grid section's collision EMCL, cells.json and level.json. The disc-only path: the capture checks
 * (load map vs RAM, kicks, GS freezes, cell hulls, collision RAM, background vs GS freeze, the
 * ctx room block, drums) need recorded captures and are skipped, as the Python skips them. */
#include "../ab.h"
#include "../ab_area.h"
#include "../ab_levels.h"
#include "../ab_restab.h"
#include "../ab_discstate.h"
#include "../ab_text.h"
#include "../ab_sfx.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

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

static ab_json *hexs(ab_ctx *c, uint64_t v) { return ab_j_str(c, ab_fmt(c, "0x%llx", (unsigned long long)v)); }

/* ---- the descriptors' relocation lists (export_area01_common._files after the section table) ---- */

int ab_lv_relocs(ab_ctx *c, const uint8_t *d, uint32_t room, ab_lv_reloc **out)
{
    uint32_t first = ab_rd_u16(d + 0x0C), count = ab_rd_u16(d + 0x0E), n = ab_rd_u32(d + 0x1C);
    uint32_t at = 0x20 + 8 * (first + count);
    if (at + 4 * (size_t)n > room)
        ab_fail(c, "descriptor file list runs past its block");
    ab_lv_reloc *e = ab_alloc(c, sizeof *e * ((size_t)n + 1));
    for (uint32_t i = 0; i < n; i++) {
        uint32_t w = ab_rd_u32(d + at + 4 * i);
        e[i] = (ab_lv_reloc){w >> 24, w & 0xFFFFFF};
    }
    *out = e;
    return (int)n;
}

const uint8_t *ab_lv_top(ab_ctx *c, const ab_level *lv) { return ab_index_descriptor(c, lv->area + 4).p; }

const uint8_t *ab_lv_nested(ab_ctx *c, const ab_level *lv)
{
    return ab_index_descriptor(c, lv->area + 4).p + 0x100 + 0x70 * lv->sub;
}

/* {hex id: hex address} sorted by id, each word D_0028A490[id] checked equal to its formula: the
   top list at D_0028A73C, the nested list (nested != 0) at D_0028A740 */
ab_json *ab_lv_relocations_json(ab_ctx *c, const ab_level *lv, int nested, uint32_t where[256], int has[256])
{
    memset(has, 0, sizeof(int) * 256);
    for (int which = 0; which < 1 + !!nested; which++) {
        ab_lv_reloc *e;
        int n = which ? ab_lv_relocs(c, ab_lv_nested(c, lv), 0x70, &e) : ab_lv_relocs(c, ab_lv_top(c, lv), 0x100, &e);
        uint32_t base = ab_level_u32(lv, which ? D_0028A740 : D_0028A73C);
        for (int i = 0; i < n; i++) {
            if (has[e[i].id])
                ab_fail(c, "id %#x relocated by both lists", e[i].id);
            has[e[i].id] = 1;
            where[e[i].id] = base + e[i].off;
            uint32_t got = ab_level_u32(lv, D_0028A490 + 4 * e[i].id);
            if (got != base + e[i].off)
                ab_fail(c, "D_0028A490[%#x] = %#x, not the %s cursor + %#x", e[i].id, got, which ? "nested" : "top",
                        e[i].off);
        }
    }
    ab_json *o = ab_j_obj(c);
    for (int id = 0; id < 256; id++)
        if (has[id])
            ab_j_set(o, ab_fmt(c, "0x%x", id), hexs(c, where[id]));
    return o;
}

/* the report's load map: [{address, id, bytes, extracted_source, source_offset}] */
ab_json *ab_lv_load_map_json(ab_ctx *c, const ab_level *lv, int source_dir)
{
    ab_json *a = ab_j_arr(c);
    for (int i = 0; i < lv->nrows; i++) {
        const ab_lrow *r = &lv->rows[i];
        const char *src = r->file;
        if (!source_dir) {
            const char *s = strrchr(src, '/');
            src = s ? s + 1 : src;
        }
        ab_json *o = ab_j_obj(c);
        ab_j_set(o, "address", hexs(c, r->addr));
        ab_j_set(o, "id", ab_j_str(c, r->label));
        ab_j_set(o, "bytes", ab_j_int(c, r->size));
        ab_j_set(o, "extracted_source", ab_j_str(c, src));
        ab_j_set(o, "source_offset", hexs(c, r->foff));
        ab_j_push(a, o);
    }
    return a;
}

static ab_json *id_row(ab_ctx *c, uint32_t id, uint32_t addr, int64_t n)
{
    ab_json *r = ab_j_arr(c);
    ab_j_push(r, ab_j_str(c, ab_fmt(c, "id%02x", id)));
    ab_j_push(r, ab_j_int(c, addr));
    if (n >= 0)
        ab_j_push(r, ab_j_int(c, n));
    return r;
}

static ab_json *sections_json(ab_ctx *c, const uint8_t *d, uint32_t lo, uint32_t hi)
{
    ab_json *s = ab_j_arr(c);
    for (uint32_t k = lo; k < hi; k++) {
        ab_json *p = ab_j_arr(c);
        ab_j_push(p, ab_j_int(c, ab_rd_u32(d + 0x20 + 8 * k)));
        ab_j_push(p, ab_j_int(c, ab_rd_u32(d + 0x24 + 8 * k)));
        ab_j_push(s, p);
    }
    return s;
}

/* the ids a resident region tiles: [(idXX, address, length)] */
static ab_json *ids_json(ab_ctx *c, const uint8_t *d, uint32_t room, uint32_t base)
{
    ab_lv_reloc *e;
    int n = ab_lv_relocs(c, d, room, &e);
    uint32_t length = ab_rd_u32(d + 8) - ab_rd_u32(d + 0x14);
    ab_json *ids = ab_j_arr(c);
    for (int i = 0; i < n; i++)
        ab_j_push(ids, id_row(c, e[i].id, base + e[i].off, (int64_t)(i + 1 < n ? e[i + 1].off : length) - e[i].off));
    return ids;
}

/* the load builder's info dict as the report prints it ({k: hex(v) if int else v}) */
ab_json *ab_lv_load_info_json(ab_ctx *c, const ab_level *lv)
{
    const uint8_t *top = ab_lv_top(c, lv);
    uint32_t tcur = ab_level_u32(lv, D_0028A73C), ncur = ab_level_u32(lv, D_0028A740);
    if (ab_rd_u32(lv->ram + 0x289BC0) != (uint32_t)lv->area + 4 ||
        memcmp(lv->ram + 0x289BC0, top, 0x800))
        ab_fail(c, "the descriptor buffer D_00289BC0 is not INDEX.IDX sector %d", lv->area + 4);
    if (!strcmp(lv->builder, "flat")) {
        uint32_t first = ab_rd_u16(top + 0x0C), count = ab_rd_u16(top + 0x0E);
        ab_json *o = ab_j_obj(c);
        ab_j_set(o, "rambuf", ab_j_str(c, "equal to the disc sector"));
        ab_j_set(o, "chunk", ab_j_str(c, ab_fmt(c, "chunk%02d", lv->area + 4)));
        ab_j_set(o, "nested", ab_j_null(c));
        ab_j_set(o, "resident", hexs(c, ab_rd_u32(top + 0x14)));
        ab_j_set(o, "top_cursor", hexs(c, tcur));
        ab_j_set(o, "nested_cursor", hexs(c, ncur));
        ab_j_set(o, "ids", ids_json(c, top, 0x100, tcur));
        ab_j_set(o, "sections", sections_json(c, top, 0, first + count));
        ab_j_set(o, "upload_sections", sections_json(c, top, first, first + count));
        return o;
    }
    if (!strcmp(lv->builder, "ids")) {
        const uint8_t *nested = ab_lv_nested(c, lv);
        ab_json *o = ab_area_block_info_json(c, lv);
        ab_j_set(o, "ids", ids_json(c, nested, 0x70, ncur));
        ab_lv_reloc *e;
        int n = ab_lv_relocs(c, top, 0x100, &e);
        ab_json *t = ab_j_arr(c);
        for (int i = 0; i < n; i++)
            ab_j_push(t, id_row(c, e[i].id, tcur + e[i].off, -1));
        ab_j_set(o, "top_ids", t);
        ab_j_set(o, "resident_length", hexs(c, ab_rd_u32(nested + 8) - ab_rd_u32(nested + 0x14)));
        return o;
    }
    if (!strcmp(lv->builder, "both")) {
        const uint8_t *nested = ab_lv_nested(c, lv);
        uint32_t tlen = ab_rd_u32(top + 8) - ab_rd_u32(top + 0x14), nlen = ab_rd_u32(nested + 8) - ab_rd_u32(nested + 0x14);
        ab_json *o = ab_j_obj(c);
        ab_j_set(o, "rambuf", ab_j_str(c, "equal to the disc sector"));
        ab_j_set(o, "chunk", ab_j_str(c, ab_fmt(c, "chunk%02d", lv->area + 4)));
        ab_j_set(o, "nested", ab_j_str(c, ab_fmt(c, "chunk%02d.n%d", lv->area + 4, lv->sub)));
        ab_j_set(o, "resident", hexs(c, ab_rd_u32(top + 0x14)));
        ab_j_set(o, "nested_resident", hexs(c, ab_rd_u32(nested + 0x14)));
        ab_j_set(o, "top_cursor", hexs(c, tcur));
        ab_j_set(o, "nested_cursor", hexs(c, ncur));
        ab_j_set(o, "top_length", hexs(c, tlen));
        ab_j_set(o, "nested_length", hexs(c, nlen));
        ab_j_set(o, "cursor_gap", hexs(c, ncur - (tcur + tlen)));
        ab_j_set(o, "ids", ids_json(c, top, 0x100, tcur));
        ab_j_set(o, "nested_ids", ids_json(c, nested, 0x70, ncur));
        ab_j_set(o, "sections", sections_json(c, top, 0, (uint32_t)ab_rd_u16(top + 0x0C) + ab_rd_u16(top + 0x0E)));
        ab_j_set(o, "nested_sections",
                 sections_json(c, nested, 0, (uint32_t)ab_rd_u16(nested + 0x0C) + ab_rd_u16(nested + 0x0E)));
        return o;
    }
    ab_fail(c, "load info of the %s builder: not modelled here", lv->builder);
}

/* the cell directory's disc bytes (check_cells): `span` = export_area13_level.directory_span (the
   directory may run on into the contiguous rows after its own) */
ab_view ab_lv_cells(ab_ctx *c, const ab_level *lv, int span, ab_cells *cells)
{
    uint32_t table = ab_level_u32(lv, D_0028A5A8);
    const ab_lrow *r = ab_level_locate(lv, table);
    if (!r)
        ab_fail(c, "cell directory 0x%x outside the load map", table);
    uint32_t end = r->addr + r->size;
    while (span) {
        const ab_lrow *m = ab_level_locate(lv, end);
        if (!m || m->addr != end)
            break;
        end = m->addr + m->size;
    }
    ab_view tail = ab_level_read(c, lv, table, end - table);
    ab_cell_directory(c, tail.p, tail.n, cells);
    return (ab_view){tail.p, cells->size};
}

/* cells.json's "cells" object: address, count, bytes, sha256, flag_uids, moved_uids (none), then
   flag_calls (when asked), drums and captures (none on the disc path) */
ab_json *ab_lv_cells_json(ab_ctx *c, const ab_level *lv, ab_view cb, const ab_cells *cells, int flag_calls)
{
    ab_json *cj = ab_j_obj(c), *fl = ab_j_obj(c);
    for (uint32_t u = 0; u < cells->count; u++)
        if (cells->present[u] && cells->flags[u])
            ab_j_set(fl, ab_fmt(c, "%u", u), ab_j_int(c, cells->flags[u]));
    ab_j_set(cj, "address", hexs(c, ab_level_u32(lv, D_0028A5A8)));
    ab_j_set(cj, "count", ab_j_int(c, cells->count));
    ab_j_set(cj, "bytes", ab_j_int(c, cells->size));
    ab_j_set(cj, "sha256", ab_j_str(c, ab_sha256_hex(c, cb.p, cb.n)));
    ab_j_set(cj, "flag_uids", fl);
    ab_j_set(cj, "moved_uids", ab_j_arr(c));
    if (flag_calls)
        ab_j_set(cj, "flag_calls", ab_j_obj(c));
    ab_j_set(cj, "drums", ab_j_arr(c));
    ab_j_set(cj, "captures", ab_j_arr(c));
    return cj;
}

static ab_json *one_capture(ab_ctx *c, const ab_level *lv)
{
    return ab_j_push(ab_j_arr(c), ab_j_str(c, ab_area_capture_name(c, lv)));
}

static ab_json *descriptor_buffer(ab_ctx *c, const ab_level *lv)
{
    return ab_j_set(ab_j_obj(c), ab_area_capture_name(c, lv), ab_j_str(c, "equal to the disc sector"));
}



/* ---- area22_level (tools/export_area22_level.py) ---- */

void step_area22_level(ab_ctx *c)
{
    ab_area_lvl L;
    const char *out = "area22/sub0", *level = "area22/sub0/level";
    ab_area_level_zones(c, &L, "22", 0, level, 0);
    const ab_level *lv = &L.lv;
    uint32_t where[256];
    int has[256];
    ab_json *rel = ab_lv_relocations_json(c, lv, 0, where, has);
    if (has[0x41] || has[0x45])
        ab_fail(c, "the descriptor relocates id 0x41 / 0x45; the stale-pointer model does not apply");
    if (ab_level_locate(lv, L.dyn_base))
        ab_fail(c, "D_0028A5A4 = 0x%x lies in the load map; a dynamic list is not modelled", L.dyn_base);

    ab_cells cells;
    ab_view cb = ab_lv_cells(c, lv, 0, &cells);
    ab_write(c, ab_fmt(c, "%s/area22_cells.bin", out), cb.p, cb.n);
    ab_json *coll = ab_area_collision_section(c, lv, ab_fmt(c, "%s/area22.emcl", out));
    ab_json *top = ab_j_obj(c);
    ab_j_set(top, "cells", ab_lv_cells_json(c, lv, cb, &cells, 0));
    ab_j_set(top, "collision", coll);
    ab_area_write_json(c, ab_fmt(c, "%s/cells.json", out), top);

    ab_json *rep = ab_j_obj(c);
    ab_j_set(rep, "area", ab_j_int(c, 22));
    ab_j_set(rep, "sub", ab_j_int(c, 0));
    ab_j_set(rep, "captures", one_capture(c, lv));
    ab_j_set(rep, "excluded_captures", ab_j_arr(c));
    ab_j_set(rep, "load_map", ab_lv_load_map_json(c, lv, 0));
    ab_j_set(rep, "load_info", ab_lv_load_info_json(c, lv));
    ab_j_set(rep, "load_map_bytes_equal", ab_j_obj(c));
    ab_j_set(rep, "descriptor_buffer", descriptor_buffer(c, lv));
    ab_j_set(rep, "relocations", rel);
    ab_json *sp = ab_j_obj(c);
    ab_j_set(sp, "d_0028a594", hexs(c, ab_level_u32(lv, D_0028A594)));
    ab_j_set(sp, "d_0028a5a4", hexs(c, L.dyn_base));
    ab_j_set(sp, "note", ab_j_str(c, "ids 0x41 and 0x45 are not in the descriptor relocation list; both words keep "
                                     "the previous area's values"));
    ab_j_set(rep, "stale_pointers", sp);
    ab_j_set(rep, "static_bank", ab_area_static_bank_json(c, &L));
    ab_json *dl = ab_j_obj(c);
    ab_j_set(dl, "d_0028a5a4", hexs(c, L.dyn_base));
    ab_j_set(dl, "drawn", ab_j_bool(c, 0));
    ab_j_set(dl, "note", ab_j_str(c, "D_0028A5A4 lies outside the load map (not relocated at the AREA22 load); no "
                                     "capture draws a kernel-0x00237450 kick"));
    ab_j_set(rep, "dynamic_list", dl);
    ab_j_set(rep, "kicks", ab_j_null(c));
    ab_j_set(rep, "distinct_level_refs", ab_j_null(c));
    ab_j_set(rep, "level_state", ab_area_level_state_json(c, L.prim));
    ab_j_set(rep, "textures", L.textures);
    ab_j_set(rep, "zones", L.zones);
    ab_j_set(rep, "background", ab_j_arr(c));
    ab_j_set(rep, "ctx_room_block", ab_j_arr(c));
    ab_j_set(rep, "ram_source",
             ab_j_str(c, ab_fmt(c, "disc (%s): the RAM checks were skipped", ab_area_capture_name(c, lv))));
    ab_area_write_json(c, ab_fmt(c, "%s/level.json", level), rep);
}

/* ---- area06_level (tools/export_area06_level.py): sub 0 with its dynamic list ---- */

void step_area06_level(ab_ctx *c)
{
    ab_write(c, "area06/loaded_sub_proof.json", "{}\n", 3);
    ab_area_lvl L;
    const char *out = "area06/sub0", *level = "area06/sub0/level";
    ab_area_level_zones(c, &L, "06", 0, level, 1);
    const ab_level *lv = &L.lv;
    ab_json *info = ab_lv_load_info_json(c, lv);
    if (strcmp(ab_j_as_str(ab_j_get(info, "nested")), "chunk10.n0"))
        ab_fail(c, "AREA06 sub 0: nested block %s", ab_j_as_str(ab_j_get(info, "nested")));
    uint32_t where[256];
    int has[256];
    ab_json *rel = ab_lv_relocations_json(c, lv, 1, where, has);
    if (!has[0x44] || !has[0x45] || where[0x44] != L.bank || where[0x45] != L.dyn_base)
        ab_fail(c, "D_0028A5A0 / D_0028A5A4 are not the relocated ids 0x44 / 0x45");
    ab_view dyn = ab_level_read(c, lv, L.dyn_base, 0x10 + (size_t)DYN_ENTRY * L.ndyn);
    ab_emsc_write(c, ab_fmt(c, "%s/dynamic_objects.emsc", level), L.dyn_base, dyn);

    ab_cells cells;
    ab_view cb = ab_lv_cells(c, lv, 0, &cells);
    ab_write(c, ab_fmt(c, "%s/area06_cells.bin", out), cb.p, cb.n);
    ab_json *coll = ab_area_collision_section(c, lv, ab_fmt(c, "%s/area06.emcl", out));
    ab_json *top = ab_j_obj(c);
    ab_j_set(top, "cells", ab_lv_cells_json(c, lv, cb, &cells, 1));
    ab_j_set(top, "collision", coll);
    ab_area_write_json(c, ab_fmt(c, "%s/cells.json", out), top);

    ab_json *rep = ab_j_obj(c);
    ab_j_set(rep, "area", ab_j_int(c, 6));
    ab_j_set(rep, "sub", ab_j_int(c, 0));
    ab_j_set(rep, "captures", one_capture(c, lv));
    ab_j_set(rep, "excluded_captures", ab_j_arr(c));
    ab_j_set(rep, "load_map", ab_lv_load_map_json(c, lv, 1));
    ab_j_set(rep, "load_info", info);
    ab_j_set(rep, "load_map_bytes_equal", ab_j_obj(c));
    ab_j_set(rep, "descriptor_buffer", descriptor_buffer(c, lv));
    ab_j_set(rep, "relocations", rel);
    ab_j_set(rep, "static_bank", ab_area_static_bank_json(c, &L));
    ab_json *dl = ab_j_obj(c);
    ab_j_set(dl, "address", hexs(c, L.dyn_base));
    ab_j_set(dl, "entries", ab_j_int(c, L.ndyn));
    ab_j_set(dl, "source", ab_j_str(c, ab_area_label_of(c, lv, L.dyn_base)));
    ab_j_set(dl, "sha256", ab_j_str(c, ab_sha256_hex(c, dyn.p, dyn.n)));
    ab_j_set(dl, "note", ab_j_str(c, "kernel 0x00237450 with the entry +0x34 translation; exported raw, not as EMDL"));
    ab_j_set(rep, "dynamic_list", dl);
    ab_j_set(rep, "kicks", ab_j_null(c));
    ab_j_set(rep, "distinct_level_refs", ab_j_null(c));
    ab_j_set(rep, "level_state", ab_area_level_state_json(c, L.prim));
    ab_j_set(rep, "textures", L.textures);
    ab_j_set(rep, "zones", L.zones);
    ab_j_set(rep, "background", ab_j_arr(c));
    ab_j_set(rep, "ctx_room_block", ab_j_arr(c));
    ab_j_set(rep, "spawn_bit_0x80_captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source",
             ab_j_str(c, ab_fmt(c, "disc (%s): the RAM checks were skipped", ab_area_capture_name(c, lv))));
    ab_area_write_json(c, ab_fmt(c, "%s/level.json", level), rep);
}

/* ---- the background (export_area13_level.export_background on the disc path) ---- */

static int bg_stop(ee_cpu *e, void *ud) { (void)e; (void)ud; return 1; }
static int bg_flare_point(ee_cpu *e, void *ud) { (void)ud; e->r[2] = ~0ull; return 0; }   /* returns -1 */
static int bg_flare_sprite(ee_cpu *e, void *ud) { (void)e; (void)ud; return 0; }          /* appends nothing */

/* export_disc_state.area_background: one world frame's render channel 3 over the load image, by the
   original code alone (001D0F20, 001C1DC0, [001D2830(0x24, 1)], 001D1AE0, 001C1D00 in state 1 up to
   001E0CF0's end or its next builder 001E1AD0; the flare point / sprite held) */
uint8_t *ab_lv_background_frame(ab_ctx *c, const uint8_t *ram, int ending)
{
    uint8_t *mem = ab_alloc(c, EE_RAM);
    memcpy(mem, ram, EE_RAM);
    ee_cpu *e = ab_alloc(c, sizeof *e);
    ab_ee_init(c, e, mem);
    ee_call(e, 0x1D0F20, NULL, 0);
    ee_call(e, 0x1C1DC0, NULL, 0);
    if (ending) {
        uint32_t a[2] = {0x24, 1};
        ee_call(e, 0x1D2830, a, 2);
    }
    uint32_t bi = (uint32_t)(int32_t)(int16_t)(mem[0x810E80] | mem[0x810E81] << 8);
    ee_call(e, 0x1D1AE0, &bi, 1);
    const uint32_t state = 0x7F000;
    uint8_t kept[4];
    memcpy(kept, mem + state, 4);
    memcpy(mem + state, "\1\0\0\0", 4);
    ee_hook_set(e, ab_jal_return(c, e, 0x1C1D00, 0xC0, 0x1E0CF0), bg_stop, NULL);
    ee_hook_set(e, 0x1E1AD0, bg_stop, NULL);
    ee_hook_set(e, 0x1D72D0, bg_flare_point, NULL);
    ee_hook_set(e, 0x1D75E0, bg_flare_sprite, NULL);
    uint32_t arg = state;
    if (!ee_call(e, 0x1C1D00, &arg, 1))
        ab_fail(c, "001C1D00 returned without reaching 001E0CF0's end");
    memcpy(mem + state, kept, 4);
    ee_free(e);
    return mem;
}

/* the background of one disc load: NULL (JSON null) when 001C1F50 does not arm flags 0x20/0x21;
   else background.embg under `out` and the report's background_asset. `scratch` names the Python's
   scratch folder under the port's build/ (its summary line prints the scratch asset's path) */
ab_json *ab_lv_background(ab_ctx *c, const ab_level *lv, const char *out, const char *scratch, int ending,
                          int *armed)
{
    uint8_t *frame = ab_lv_background_frame(c, lv->ram, ending);
    uint32_t ctx = ab_rd_u32(frame + 0x275670) & 0x1FFFFFF;
    *armed = (ab_rd_u32(frame + ctx + 0x174) & 3) == 3;
    if (!*armed)
        return ab_j_null(c);
    ab_buf b;
    ab_bg_info in;
    ab_background_embg(c, frame, lv->area, lv->sub, &b, &in);
    ab_write_buf(c, ab_fmt(c, "%s/background.embg", out), &b);
    const char *cap = ab_area_capture_name(c, lv);
    ab_json *log = ab_j_arr(c);
    for (size_t i = 0; i < in.nsections / 2; i++)
        ab_j_push(log, ab_j_str(c, ab_fmt(c, "background: DMA'd section %#x+%#x", in.sections[2 * i],
                                          in.sections[2 * i + 1])));
    for (size_t i = 0; i < in.ntransfers / 6; i++) {
        const uint32_t *t = in.transfers + 6 * i;
        ab_j_push(log, ab_j_str(c, ab_fmt(c, "background: transfer DBP %#x DBW %u (%u,%u) %ux%u", t[0], t[1], t[2],
                                          t[3], t[4], t[5])));
    }
    ab_j_push(log, ab_j_str(c, ab_fmt(c, "background: %s: TEX0 0x%016llx %ux%u, CLAMP_1 %#llx, TEX1_1 %#llx, TEST_1 "
                                         "%#llx, ZBUF_1 %#llx, RGBAQ 0x%08x, PRIM %#x",
                                      ab_area_abs(c, ab_fmt(c, AB_MEM "%s/background/%s/background.embg", scratch, cap)),
                                      (unsigned long long)in.tex0, in.w, in.h, (unsigned long long)in.clamp,
                                      (unsigned long long)in.tex1, (unsigned long long)in.test,
                                      (unsigned long long)in.zbuf, in.rgbaq, in.prim)));
    ab_json *o = ab_j_obj(c), *size = ab_j_arr(c);
    ab_j_push(size, ab_j_int(c, in.w));
    ab_j_push(size, ab_j_int(c, in.h));
    ab_j_set(o, "file", ab_j_str(c, "background.embg"));
    ab_j_set(o, "bytes", ab_j_int(c, (int64_t)b.n));
    ab_j_set(o, "sha256", ab_j_str(c, ab_sha256_hex(c, b.p, b.n)));
    ab_j_set(o, "captures_equal", one_capture(c, lv));
    ab_j_set(o, "texels_equal_gs_freeze", ab_j_arr(c));
    ab_j_set(o, "tex0", hexs(c, in.tex0));
    ab_j_set(o, "size", size);
    ab_j_set(o, "log", log);
    return o;
}

/* scene.txt: the lines without a "background " key, then "background background.embg" */
static void background_line(ab_ctx *c, const char *out)
{
    const char *rel = ab_fmt(c, "%s/scene.txt", out);
    ab_lines L;
    ab_lines_read(&L, c, rel);
    static const char *const P[] = {"background "};
    ab_lines_drop_prefix(&L, P, 1);
    ab_lines_push(&L, "background background.embg");
    ab_lines_write(&L, rel);
}

/* ---- export_area13_level.export_target (disc path) ---- */

typedef struct {
    const char *profile;    /* the level profile (tools/disc_cursors.json) */
    const char *name;       /* "area13": the target, its EMCL and cells file names */
    int sub;
    const char *out;        /* the target's folder relative to the output root */
    const char *scratch;    /* C.SCRATCH relative to the port's build/ */
    const char *previous;   /* PREVIOUS[target].name */
    int dynamic;            /* export_area15_level.export_dynamic: the nested list relocates id 0x45 */
} target_spec;

static const uint32_t STALE_IDS[5][2] = {{0x41, D_0028A594}, {0x42, D_0028A598}, {0x43, D_0028A59C},
                                         {0x44, D_0028A5A0}, {0x46, D_0028A5A8}};

void ab_lv_export_target(ab_ctx *c, const target_spec *T)
{
    ab_area_lvl L;
    const char *level = ab_fmt(c, "%s/level", T->out);
    ab_area_level_zones(c, &L, T->profile, T->sub, level, T->dynamic);
    const ab_level *lv = &L.lv;
    ab_json *info = ab_lv_load_info_json(c, lv);
    uint32_t where[256];
    int has[256];
    ab_json *rel = ab_lv_relocations_json(c, lv, strcmp(lv->builder, "flat") != 0, where, has);
    if (T->dynamic) {
        if (!has[0x45])
            ab_fail(c, "the descriptor relocates no id 0x45");
        if (L.dyn_base != where[0x45])
            ab_fail(c, "D_0028A5A4 = 0x%x is not the relocated id 0x45 0x%x", L.dyn_base, where[0x45]);
    } else if (has[0x45])
        ab_fail(c, "the descriptor relocates id 0x45; the stale-pointer model does not apply");
    for (int k = 0; k < 5; k++)
        if ((T->dynamic || has[STALE_IDS[k][0]]) &&
            (!has[STALE_IDS[k][0]] || where[STALE_IDS[k][0]] != ab_level_u32(lv, STALE_IDS[k][1])))
            ab_fail(c, "D_%08X is not the relocated id %#x", STALE_IDS[k][1], STALE_IDS[k][0]);
    ab_view dyn = {0};
    if (T->dynamic) {
        dyn = ab_level_read(c, lv, L.dyn_base, 0x10 + (size_t)DYN_ENTRY * L.ndyn);
        ab_emsc_write(c, ab_fmt(c, "%s/dynamic_objects.emsc", level), L.dyn_base, dyn);
    }

    int armed;
    ab_json *bg = ab_lv_background(c, lv, T->out, T->scratch, 0, &armed);

    ab_cells cells;
    ab_view cb = ab_lv_cells(c, lv, 1, &cells);
    ab_write(c, ab_fmt(c, "%s/%s_cells.bin", T->out, T->name), cb.p, cb.n);
    ab_json *coll = ab_area_collision_section_relaxed(c, lv, ab_fmt(c, "%s/%s.emcl", T->out, T->name));
    if (armed && !T->dynamic)     /* export_dynamic adds no scene line (export_target does) */
        background_line(c, T->out);
    ab_json *top = ab_j_obj(c);
    ab_j_set(top, "cells", ab_lv_cells_json(c, lv, cb, &cells, 1));
    ab_j_set(top, "collision", coll);
    ab_area_write_json(c, ab_fmt(c, "%s/cells.json", T->out), top);

    ab_json *rep = ab_j_obj(c);
    ab_j_set(rep, "target", ab_j_str(c, T->name));
    ab_j_set(rep, "area", ab_j_int(c, lv->area));
    ab_j_set(rep, "sub", ab_j_int(c, T->sub));
    ab_j_set(rep, "captures", one_capture(c, lv));
    ab_j_set(rep, "excluded_captures", ab_j_arr(c));
    ab_j_set(rep, "load_map", ab_lv_load_map_json(c, lv, 1));
    ab_j_set(rep, "load_info", info);
    ab_j_set(rep, "load_map_bytes_equal", ab_j_obj(c));
    ab_j_set(rep, "descriptor_buffer", descriptor_buffer(c, lv));
    ab_j_set(rep, "relocations", rel);
    ab_json *st = ab_j_obj(c);
    if (T->dynamic) {
        ab_j_set(st, "address", hexs(c, L.dyn_base));
        ab_j_set(st, "relocated_id", ab_j_str(c, "0x45"));
        ab_j_set(st, "entries", ab_j_int(c, L.ndyn));
        ab_j_set(st, "sha256", ab_j_str(c, ab_sha256_hex(c, dyn.p, dyn.n)));
        ab_j_set(st, "previous_capture", ab_j_str(c, T->previous));
        ab_j_set(st, "previous_value", ab_j_null(c));
        ab_j_set(st, "note", ab_j_str(c, "D_0028A5A4 = the relocated id 0x45 (001FFCD0 state 11); kernel 0x00237450 "
                                         "with the entry +0x34 translation; exported raw, not as EMDL"));
        ab_j_set(rep, "dynamic_list", st);
    } else {
        ab_j_set(st, "value", ab_j_null(c));
        ab_j_set(st, "previous_capture", ab_j_str(c, T->previous));
        ab_j_set(st, "previous_value", ab_j_null(c));
        ab_j_set(st, "inside_load_map", ab_j_null(c));
        ab_j_set(st, "note", ab_j_str(c, "id 0x45 is not in the relocation list; the word keeps the previous area's "
                                         "value; no capture draws a kernel-0x00237450 kick"));
        ab_j_set(rep, "stale_d_0028a5a4", st);
    }
    ab_j_set(rep, "static_bank", ab_area_static_bank_json(c, &L));
    ab_j_set(rep, "kicks", ab_j_arr(c));
    ab_j_set(rep, "distinct_level_refs", ab_j_null(c));
    ab_j_set(rep, "level_state", ab_area_level_state_json(c, L.prim));
    ab_j_set(rep, "textures", L.textures);
    ab_j_set(rep, "zones", L.zones);
    ab_j_set(rep, "background", ab_j_arr(c));
    ab_j_set(rep, "background_asset", bg);
    ab_j_set(rep, "ctx_room_block", ab_j_arr(c));
    ab_j_set(rep, "ram_source",
             ab_j_str(c, ab_fmt(c, "disc (%s): the RAM checks were skipped", ab_area_capture_name(c, lv))));
    ab_area_write_json(c, ab_fmt(c, "%s/level.json", level), rep);
}

/* the DiscCapture's name of a profile's area/sub (only the pinned cursor is needed) */
static const char *disc_capture_name(ab_ctx *c, const char *profile, int area, int sub)
{
    ab_level lv;
    memset(&lv, 0, sizeof lv);
    lv.area = area;
    lv.sub = sub;
    ab_json *rows = ab_j_get(ab_j_get(ab_data_json(c, "tools/disc_cursors.json"), "areas"),
                             ab_fmt(c, "%02d.%d", area, sub));
    ab_json *pr = rows ? ab_j_get(rows, profile) : NULL;
    if (!pr)
        ab_fail(c, "tools/disc_cursors.json: area %d sub %d has no profile %s", area, sub, profile);
    lv.cursor = (uint32_t)strtoul(ab_j_as_str(ab_j_get(pr, "cursor73c")), NULL, 16);
    return ab_area_capture_name(c, &lv);
}

/* export_area19_level.sub_proof / export_area13_level.main on the disc path: each image named
   (subs: the profile's subs in order, nsub of them) */
static void disc_sub_proof_subs(ab_ctx *c, const char *rel, const char *profile, int area, const int *subs, int nsub)
{
    ab_json *o = ab_j_obj(c);
    for (int i = 0; i < nsub; i++)
        ab_j_set(o, disc_capture_name(c, profile, area, subs[i]),
                 ab_j_str(c, "not compared: disc only (no recorded capture)"));
    ab_area_write_json(c, rel, o);
}

static void disc_sub_proof(ab_ctx *c, const char *rel, const char *profile, int area, int sub)
{
    disc_sub_proof_subs(c, rel, profile, area, &sub, 1);
}

void step_area13_level(ab_ctx *c)
{
    static const target_spec A13 = {"13", "area13", 0, "area13/sub0", "area13/assets/area13", "a04b_03_reader", 0};
    static const target_spec A19 = {"19", "area19", 0, "area13/area19/sub0", "area13/assets/area19", "a13_04_hatch",
                                    0};
    ab_lv_export_target(c, &A13);
    disc_sub_proof(c, "area13/area19/loaded_sub_proof.json", "19", 19, 0);
    ab_lv_export_target(c, &A19);
}

void step_area19_level(ab_ctx *c)
{
    static const target_spec A19 = {"19", "area19", 0, "area19/sub0", "area19/assets/area19", "a13_04_hatch", 0};
    disc_sub_proof(c, "area19/loaded_sub_proof.json", "19", 19, 0);
    ab_lv_export_target(c, &A19);
}

/* ---- the level part of the _split steps' scratch trees: export_area03x_level, 13x, 15, 19x and
   19s1, into the memory folder mem:<tree>/assets/tree/ (the Python's build/<tree>/assets/tree/) ---- */

#define TREE(t) AB_MEM t "/assets/tree"

void ab_level_tree(ab_ctx *c, const char *tree)
{
    if (!strcmp(tree, "area03x")) {
        /* export_area03x_level: 03_1 and 04_1 through export_dynamic, 03_2 through export_target */
        static const target_spec K[3] = {
            {"03x", "area03", 1, TREE("area03x") "/03_1/sub1", "area03x/assets/scratch/03_1/area03", "no-previous-capture", 1},
            {"03x", "area03", 2, TREE("area03x") "/03_2/sub2", "area03x/assets/scratch/03_2/area03", "a03b_04_back", 0},
            {"04x", "area04", 1, TREE("area03x") "/04_1/sub1", "area03x/assets/scratch/04_1/area04", "no-previous-capture", 1},
        };
        for (int k = 0; k < 3; k++)
            ab_lv_export_target(c, &K[k]);
    } else if (!strcmp(tree, "area13x")) {
        static const target_spec T = {"13x", "area13", 0, TREE("area13x") "/sub0", "area13x/assets/scratch/area13",
                                      "a19_02_duct_back", 0};
        ab_lv_export_target(c, &T);
    } else if (!strcmp(tree, "area15")) {
        /* export_area15_level: sub 0 through export_dynamic, sub 1 through export_target */
        static const target_spec T[2] = {
            {"15", "area15", 0, TREE("area15") "/part0/sub0", "area15/assets/scratch/area15", "a19d_19_flights", 1},
            {"15", "area15", 1, TREE("area15") "/part1/sub1", "area15/assets/scratch/area15", "a15_00_door14", 0},
        };
        ab_lv_export_target(c, &T[0]);
        ab_lv_export_target(c, &T[1]);
        static const int subs[2] = {0, 1};
        disc_sub_proof_subs(c, TREE("area15") "/loaded_sub_proof.json", "15", 15, subs, 2);
    } else if (!strcmp(tree, "area19x")) {
        static const target_spec T = {"19x", "area19", 0, TREE("area19x") "/sub0", "area19x/assets/scratch/area19",
                                      "a13d_07_hatch63", 0};
        disc_sub_proof(c, TREE("area19x") "/loaded_sub_proof.json", "19x", 19, 0);
        ab_lv_export_target(c, &T);
    } else if (!strcmp(tree, "area19s1")) {
        static const target_spec T = {"19s1", "area19", 1, TREE("area19s1") "/sub1", "area19s1/assets/scratch/area19",
                                      "a19c_05_door27", 0};
        disc_sub_proof(c, TREE("area19s1") "/loaded_sub_proof.json", "19s1", 19, 1);
        ab_lv_export_target(c, &T);
    } else
        ab_fail(c, "no level tree %s", tree);
}

/* the five _level steps of the split areas write nothing: their _split step runs ab_level_tree */
void step_area03x_level(ab_ctx *c) { (void)c; }
void step_area13x_level(ab_ctx *c) { (void)c; }
void step_area15_level(ab_ctx *c) { (void)c; }
void step_area19x_level(ab_ctx *c) { (void)c; }
void step_area19s1_level(ab_ctx *c) { (void)c; }

/* check:levels_split (tools/assetbuild/check_foundations.py levels_split): the five scratch trees'
   level and sound parts, built in the memory folder as the _split steps build them, written out
   under checks/levels_split/<tree>/ for comparison with the Python's build/<tree>/assets/tree/ */
void check_levels_split(ab_ctx *c)
{
    static const char *const TREES[5] = {"area03x", "area13x", "area15", "area19x", "area19s1"};
    ab_json *digests = ab_j_obj(c);
    for (int t = 0; t < 5; t++) {
        ab_level_tree(c, TREES[t]);
        ab_sfx_tree(c, TREES[t]);
        const char *prefix = ab_fmt(c, AB_MEM "%s/assets/tree/", TREES[t]);
        const char **names;
        int n = ab_mem_list(c, prefix, &names);
        for (int i = 0; i < n; i++) {
            ab_view v = ab_read_out(c, names[i]);
            const char *rel = ab_fmt(c, "%s/%s", TREES[t], names[i] + strlen(prefix));
            ab_write(c, ab_fmt(c, "checks/levels_split/%s", rel), v.p, v.n);
            ab_j_set(digests, rel, ab_j_str(c, ab_sha256_hex(c, v.p, v.n)));
        }
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, digests, -1, 1);
    ab_write_buf(c, "checks/levels_split.json", &b);
}
