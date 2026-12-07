/* ab_assets_tables.c - export_area13_tables.export_target over the disc-built load image: the
 * roster (EMRO), the area's messages (EMMD with the area bank read from the resident image at
 * *D_0028A594, or the global records only), the world model bank (EMWM over the contiguous run of
 * mapped files that holds *D_0028A59C), and the side files (spawn table, door rows, scripts window,
 * overlay data window); then the report the Python writes as tables.json. Also the message and
 * world model exports the other area table exporters share, and place()'s record of sha256 per file
 * (ab_assets_tables.h). */
#include "ab_assets_tables.h"
#include "ab_area.h"
#include "ab_levels.h"
#include "ab_texsrc.h"
#include "ab_audio.h"

#define D_0028A594 0x28A594u
#define D_0028A59C 0x28A59Cu

static ab_json *hexs(ab_ctx *c, uint64_t v) { return ab_a13_hex(c, v); }
static ab_json *sha(ab_ctx *c, const void *p, size_t n) { return ab_j_str(c, ab_sha256_hex(c, p, n)); }

/* ---- messages ---- */

ab_json *ab_a13_messages(ab_ctx *c, int area, ab_view abank, const char *source, const char *rel,
                         ab_json **bank_obj)
{
    ab_buf b;
    ab_emmd_info in;
    ab_message_emmd(c, area, abank, 0, &b, &in);
    ab_write_buf(c, rel, &b);
    ab_json *j = ab_j_obj(c), *ab = ab_j_obj(c);
    ab_j_set(j, "area_table", hexs(c, in.area_table));
    ab_j_set(j, "area_records", ab_j_int(c, in.area_count));
    ab_j_set(j, "global_records", ab_j_int(c, in.global_count));
    ab_j_set(ab, "source", ab_j_str(c, source));
    ab_j_set(ab, "bytes", ab_j_int(c, (int64_t)in.area_bank));
    ab_j_set(j, "area_bank", ab);
    ab_j_set(j, "global_bank_bytes", ab_j_int(c, (int64_t)in.global_bank));
    ab_j_set(j, "stream_rows", ab_j_int(c, in.stream_rows));
    ab_j_set(j, "captures_equal", ab_j_arr(c));
    ab_j_set(j, "sha256", sha(c, b.p, b.n));
    if (bank_obj)
        *bank_obj = ab;
    return j;
}

ab_json *ab_a13_messages_resident(ab_ctx *c, const ab_level *lv, int area, const char *rel, uint32_t *bank_out)
{
    uint32_t bank = ab_level_u32(lv, D_0028A594);
    int k = -1;
    for (int i = 0; i < lv->nrows; i++)
        if (lv->rows[i].addr <= bank && bank - lv->rows[i].addr < lv->rows[i].size) {
            k = i;
            break;
        }
    if (k < 0)
        ab_fail(c, "%s: area message bank %#x outside the load map", ab_area_capture_name(c, lv), bank);
    uint32_t end = lv->rows[k].addr + lv->rows[k].size;
    ab_json *labels = ab_j_push(ab_j_arr(c), ab_j_str(c, lv->rows[k].label)), *bo;
    for (int i = k + 1; i < lv->nrows && lv->rows[i].addr == end; i++) {
        end += lv->rows[i].size;
        ab_j_push(labels, ab_j_str(c, lv->rows[i].label));
    }
    ab_view src = ab_level_read(c, lv, bank, end - bank);
    ab_json *j = ab_a13_messages(c, area, ab_message_bank_extent(c, src, 0),
                                 "the resident image from the bank address", rel, &bo);
    ab_j_set(bo, "address", hexs(c, bank));
    ab_j_set(bo, "resident_files", labels);
    if (bank_out)
        *bank_out = bank;
    return j;
}

ab_json *ab_a13_messages_global(ab_ctx *c, int area, const char *rel, ab_json *m)
{
    ab_buf b;
    ab_emmd_info in;
    ab_message_emmd(c, area, (ab_view){NULL, 0}, 1, &b, &in);
    ab_write_buf(c, rel, &b);
    ab_j_set(m, "global_table", hexs(c, in.global_table));
    ab_j_set(m, "global_records", ab_j_int(c, in.global_count));
    ab_j_set(m, "area_table_index", hexs(c, (uint64_t)area + 1));
    ab_j_set(m, "area_table", ab_j_int(c, 0));
    ab_j_set(m, "area_records", ab_j_int(c, 0));
    ab_j_set(m, "stream_rows", ab_j_int(c, in.stream_rows));
    ab_json *g = ab_j_obj(c);
    ab_j_set(g, "source", ab_j_str(c, "extract/chunk03/f14_id16.bin"));
    ab_j_set(g, "bytes", ab_j_int(c, (int64_t)in.global_bank));
    ab_j_set(m, "global_bank", g);
    ab_j_set(m, "area_bank_bytes", ab_j_int(c, 0));
    ab_j_set(m, "sha256", sha(c, b.p, b.n));
    ab_j_set(m, "d_0028a594", ab_j_arr(c));
    ab_j_set(m, "captures_equal", ab_j_arr(c));
    return m;
}

/* ---- world models (export_area01_tables.export_world_models, no captures) ---- */

void ab_a13_world_models(ab_ctx *c, const ab_level *lv, int run_only, int explicit_models, const char *dir,
                         ab_a13_wm *w)
{
    uint32_t table = ab_level_u32(lv, D_0028A59C);
    const ab_lrow *hit = ab_level_locate(lv, table);
    if (!hit)
        ab_fail(c, "world model table outside the load map");
    uint32_t end;
    if (run_only) {
        int k = (int)(hit - lv->rows);
        end = lv->rows[k].addr + lv->rows[k].size;
        for (int i = k + 1; i < lv->nrows && lv->rows[i].addr == end; i++)
            end += lv->rows[i].size;
    } else {
        end = lv->rows[lv->nrows - 1].addr + lv->rows[lv->nrows - 1].size;
    }
    ab_view avail = ab_level_read(c, lv, table, end - table);
    uint32_t count = ab_u32(c, avail, 0);
    if (count == 0 || count >= 256)
        ab_fail(c, "model table word 0 = %u", count);
    ab_json *models = ab_j_arr(c);
    size_t span = 0;
    for (uint32_t id = 0; id < count; id++) {
        int32_t o = (int32_t)ab_u32(c, avail, 4 + 4 * (size_t)id);
        o = (o >> 2) * 4;
        if (o < (int32_t)(4 + 4 * count))
            ab_fail(c, "model %#x: offset inside the table", id);
        size_t bytes;
        uint32_t blocks = ab_model_record(c, avail, (size_t)o, (int)id, &bytes);
        if ((size_t)o + bytes > span)
            span = (size_t)o + bytes;
        ab_json *e = ab_j_obj(c);
        ab_j_set(e, "id", hexs(c, id));
        ab_j_set(e, "offset", hexs(c, (uint32_t)o));
        ab_j_set(e, "address", hexs(c, table + (uint32_t)o));
        ab_j_set(e, "blocks", ab_j_int(c, blocks));
        ab_j_set(e, "bones", ab_j_int(c, ab_u32(c, avail, (size_t)o + 8)));
        ab_j_set(e, "bytes", ab_j_int(c, (int64_t)bytes));
        ab_j_set(e, "radius_bits", hexs(c, ab_u32(c, avail, (size_t)o + 0x20)));
        ab_j_set(e, "captured_behaviours", ab_j_arr(c));
        ab_j_set(e, "record_params_of_those_behaviours", ab_j_arr(c));
        ab_j_push(models, e);
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMWM", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, table);
    ab_put_u32(&b, (uint32_t)span);
    ab_put_u32(&b, count);
    ab_put_zero(&b, 12);
    ab_put(&b, avail.p, span);
    ab_write_buf(c, ab_fmt(c, "%s/world_models.emwm", dir), &b);

    ab_json *j = ab_j_obj(c);
    ab_j_set(j, "table_address", hexs(c, table));
    ab_j_set(j, "count", ab_j_int(c, count));
    ab_j_set(j, "span_bytes", ab_j_int(c, (int64_t)span));
    ab_j_set(j, "span_sha256", sha(c, avail.p, span));
    ab_j_set(j, "models", models);
    ab_j_set(j, "verified", ab_j_arr(c));
    ab_j_set(j, "source", ab_j_str(c, hit->label));
    if (explicit_models)
        ab_j_set(j, "explicit_models", ab_j_obj(c));
    ab_area_write_json(c, ab_fmt(c, "%s/world_models.json", dir), j);
    *w = (ab_a13_wm){table, count, (uint32_t)span, hit->label};
}

ab_json *ab_a13_wm_report(ab_ctx *c, const ab_a13_wm *w, int with_source)
{
    ab_json *j = ab_j_obj(c);
    ab_j_set(j, "table", hexs(c, w->table));
    ab_j_set(j, "count", ab_j_int(c, w->count));
    ab_j_set(j, "span", ab_j_int(c, w->span));
    if (with_source)
        ab_j_set(j, "source", ab_j_str(c, w->source));
    ab_j_set(j, "verified", ab_j_arr(c));
    return j;
}

/* ---- export_target ---- */

ab_json *ab_a13_tables(ab_ctx *c, const ab_a13_tables_spec *S, const ab_level *lv)
{
    ab_view ov = ab_a13_overlay(c, &S->t);
    /* relocation_problems' id -> address map */
    uint32_t where[256];
    int has[256];
    ab_lv_relocations_json(c, lv, strcmp(lv->builder, "flat") != 0, where, has);
    ab_json *rep = ab_j_obj(c);
    ab_j_set(rep, "target", ab_j_str(c, S->t.name));
    ab_a13_roster r;
    ab_a13_walk_roster(c, ov, S->t.area, S->t.sub, &r);
    if (S->placements)
        ab_a13_roster_pins(c, &r, S->t.name, S->placements, S->groups, S->ngroups);
    ab_buf ro;
    ab_a13_encode_roster(c, ov, S->t.area, S->t.sub, &r, &ro);
    ab_write_buf(c, ab_fmt(c, "%s/roster.emro", S->out), &ro);
    ab_j_set(rep, "roster", ab_a13_roster_json(c, S->t.sub, &r, &ro));

    const char *emmd = ab_fmt(c, "%s/message_data.emmd", S->out);
    ab_json *m;
    if (S->no_area_bank) {
        if (has[0x41])
            ab_fail(c, "%s: id 0x41 in the list, but NO_AREA_BANK", S->t.name);
        m = ab_j_obj(c);
        ab_j_set(m, "area_bank", ab_j_null(c));
        ab_j_set(m, "stale_word", ab_j_null(c));
        ab_j_set(m, "file", ab_j_null(c));
        ab_j_set(m, "reason", ab_j_str(c, "no id 0x41 in the nested list: no area message bank"));
        if (S->global_only) {
            ab_j_set(m, "file", ab_j_str(c, "message_data.emmd"));
            ab_a13_messages_global(c, S->t.area, emmd, m);
        }
    } else {
        uint32_t bank;
        m = ab_a13_messages_resident(c, lv, S->t.area, emmd, &bank);
        if (!has[0x41] || where[0x41] != bank)
            ab_fail(c, "*D_0028A594 = 0x%x is not the relocated id 0x41", bank);
    }
    ab_j_set(rep, "messages", m);
    ab_a13_wm w;
    ab_a13_world_models(c, lv, 1, 1, S->out, &w);
    if (!has[0x43] || where[0x43] != w.table)
        ab_fail(c, "*D_0028A59C = 0x%x is not the relocated id 0x43", w.table);
    ab_j_set(rep, "world_models", ab_a13_wm_report(c, &w, 1));

    ab_buf spawn, doors, scripts, od;
    if (S->spawn_entries) {
        uint32_t table, entries, count;
        ab_a13_spawn_rows(c, ov, S->t.area, S->t.sub, &table, &entries, &count);
        if (entries != S->spawn_entries || count != S->spawn_count)
            ab_fail(c, "%s sub-%d spawn rows %#x x%u, not the pinned ones", S->t.name, S->t.sub, entries, count);
    }
    ab_j_set(rep, "spawn", ab_a13_spawn(c, ov, S->t.area, S->t.sub, &spawn));
    ab_a13_doors_t d;
    ab_a13_doors(c, ov, S->t.area, &r, &d);
    if (d.row != S->door_row)
        ab_fail(c, "door row 0x%x, not 0x%x", d.row, S->door_row);
    ab_a13_doors_emsp(c, &d, &doors);
    ab_j_set(rep, "doors", ab_a13_doors_json(c, &d, ab_a13_doors_used(c, &r, &d, S->doors, S->ndoors)));

    ab_json *sj;
    if (S->nentries > 0) {
        uint32_t slo, shi;
        int distinct = ab_a13_scripts_window(c, ov, S->entries, S->nentries, &slo, &shi);
        sj = ab_a13_scripts(c, ov, slo, shi, S->entries, S->nentries, distinct, &scripts);
    } else {
        sj = ab_j_obj(c);
        ab_j_set(sj, "window", ab_j_null(c));
        ab_j_set(sj, "chains", ab_j_obj(c));
        ab_j_set(sj, "records", ab_j_int(c, 0));
        ab_j_set(sj, "reason", ab_j_str(c, "the C starts no chain"));
    }
    ab_j_set(rep, "scripts", sj);
    uint32_t olo, ohi;
    ab_a13_data_window(ov, &olo, &ohi);
    const char *osha;
    ab_json *oj = ab_a13_overlay_data(c, ov, olo, ohi, &od, &osha), *wr = ab_j_arr(c);
    for (int i = 0; i < S->nwriters; i++) {
        ab_json *t = ab_j_arr(c);
        for (int k = 0; k < 3; k++)
            ab_j_push(t, hexs(c, S->writers[i][k]));
        ab_j_push(wr, t);
    }
    ab_j_set(oj, "writers", wr);
    ab_j_set(oj, "sha256", ab_j_str(c, osha));
    ab_j_set(rep, "overlay_data", oj);
    if (S->side) {
        ab_write_buf(c, ab_fmt(c, "%s/spawn_table.emsp", S->side), &spawn);
        ab_write_buf(c, ab_fmt(c, "%s/door_destinations.emsp", S->side), &doors);
        if (S->nentries > 0)
            ab_write_buf(c, ab_fmt(c, "%s/scripts.emsc", S->side), &scripts);
        ab_write_buf(c, ab_fmt(c, "%s/overlay_data.emsc", S->side), &od);
    }
    ab_j_set(rep, "captures", ab_j_arr(c));
    /* disc only: the Python names the recorded capture folders whose area bytes leave the target;
       the native build reads no recordings (docs/NATIVE_ASSETS.md) */
    ab_j_set(rep, "excluded_captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source",
             ab_j_str(c, ab_fmt(c, "disc (%s): the RAM checks were skipped", ab_area_capture_name(c, lv))));
    return rep;
}

/* ---- place()'s record ---- */

void ab_a13_record(ab_ctx *c, const char *dir, const char *skip, const char *const *earlier, int nearlier)
{
    const char **here;
    int n = ab_out_list_here(c, dir, &here);
    const char **l = ab_alloc(c, sizeof *l * (size_t)(n + nearlier + 1));
    memcpy(l, here, sizeof *l * (size_t)n);
    for (int k = 0; k < nearlier; k++) {
        int seen = 0;
        for (int i = 0; i < n && !seen; i++)
            seen = !strcmp(l[i], earlier[k]);
        if (!seen && ab_out_exists(c, ab_fmt(c, "%s/%s", dir, earlier[k])))
            l[n++] = earlier[k];
    }
    ab_path_sort(l, n);
    ab_json *rec = ab_j_obj(c);
    for (int i = 0; i < n; i++) {
        const char *base = strrchr(l[i], '/');
        if (!strcmp(base ? base + 1 : l[i], skip))      /* p.name != skip */
            continue;
        ab_view f = ab_read_out(c, ab_fmt(c, "%s/%s", dir, l[i]));
        ab_j_set(rec, l[i], sha(c, f.p, f.n));
    }
    ab_area_write_json(c, ab_fmt(c, "%s/%s", dir, skip), rec);
}
