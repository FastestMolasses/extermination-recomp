/* second_half_static (tools/export_second_half_assets.py --kind static): per second-half target
 * (export_second_half_common's AREA14, AREA16 subs 0 and 1, AREA17, AREA18, AREA20, AREA21) the
 * capture-free tables over the pinned ELF and overlay: sub<s>/roster.emro, spawn_table.emsp,
 * door_destinations.emsp, scripts.emsc (AREA18 has no chains), overlay_data.emsc and static.json.
 *
 * Checks as the Python's: each overlay's pinned sha256 and MWo3 header, the INDEX.IDX layout
 * (flat or one nested block per sub), each sub's id-0x45 rule, the door row and the scripts window
 * against the pinned values. The one check the native build cannot make is the chain entries
 * against the decomp's committed overlay C (export_area13_tables.c_script_entries): a player has
 * no decomp, so `not_in_c_001BA1A0_calls` carries the pinned decomp's answer (none). static.json's
 * `files` lists the files this step wrote (the tree of a recipe-order run at this step). */
#include "../ab.h"
#include "../ab_assets.h"
#include "../ab_restab.h"
#include "assets_targets.h"

static void write_json(ab_ctx *c, const char *rel, ab_json *j)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, j, 1, 0);
    ab_put(&b, "\n", 1);
    ab_write_buf(c, rel, &b);
}

/* header_check */
static ab_json *header_check(ab_ctx *c, const ab_sh_target *t, ab_view ov)
{
    uint32_t w[7];
    for (int i = 0; i < 7; i++)
        w[i] = ab_rd_u32(ov.p + 4 + 4 * i);
    /* ident, base, text, data, bss_size, bss, bss2 */
    if (memcmp(ov.p, "MWo3", 4) || w[0] != t->t.ov_id || w[1] != AB_A13_ARENA || w[5] != w[6] ||
        ov.n != 0x40 + (size_t)w[2] + w[3] || w[5] != w[1] + ov.n)
        ab_fail(c, "%s: not the MWo3 header the state table pins", t->t.name);
    ab_json *o = ab_j_obj(c);
    ab_j_set(o, "id", ab_a13_hex(c, w[0]));
    ab_j_set(o, "text", ab_a13_hex(c, w[2]));
    ab_j_set(o, "data", ab_a13_hex(c, w[3]));
    ab_j_set(o, "bss", ab_a13_hex(c, w[5]));
    ab_j_set(o, "bss_size", ab_a13_hex(c, w[4]));
    return o;
}

static int is_door(uint32_t b, const ab_sh_target *t)
{
    for (int i = 0; i < t->ndoors; i++)
        if (t->doors[i] == b)
            return 1;
    return 0;
}

/* export_doors(target, ...): export_area01_tables.export_doors when an address above the row ends
   it, else the row up to the highest door id the area's door placements (every sub) use */
static ab_json *doors(ab_ctx *c, const ab_sh_target *t, ab_view ov, const ab_a13_roster *r, ab_buf *b,
                      uint32_t *row, uint32_t *bytes)
{
    uint32_t rows[0x17];
    for (uint32_t k = 0; k < 0x17; k++)
        rows[k] = ab_a13_u32(c, ov, 0x24E140 + 4 * k);
    uint32_t me = rows[t->t.area];
    int later = 0x24E140 > me;
    for (int k = 0; k < 0x17; k++)
        later |= rows[k] > me;
    if (later)
        return ab_a13_doors(c, ov, t->t.area, r, b, row, bytes);
    int any = 0, hi = 0;
    for (int s = 0; s < t->nsubs; s++) {
        ab_a13_roster rs;
        ab_a13_walk_roster(c, ov, t->t.area, t->subs[s], &rs);
        for (uint32_t i = 0; i < rs.np; i++) {
            const uint8_t *rec = rs.placements + 0x28 * i;
            if (is_door(ab_rd_u32(rec + 0x24), t)) {
                int id = rec[3] & 0x7F;
                if (!any || id > hi)
                    hi = id;
                any = 1;
            }
        }
    }
    if (!any)
        ab_fail(c, "%s: the last door row 0x%x and no door placement bounds it", t->t.name, me);
    uint32_t n = 4u * (uint32_t)(hi + 1);
    const uint8_t *data = ab_a13_read(c, ov, me, n), *ptrs = ab_a13_read(c, ov, 0x24E140, 4 * 0x17);
    /* sorted: D_0024E140 lies below every row */
    ab_buf_init(b, c);
    ab_put(b, "EMSP", 4);
    ab_put_u32(b, 1);
    ab_put_u32(b, 2);
    ab_put_u32(b, 0);
    ab_put_u32(b, 0x24E140);
    ab_put_u32(b, 4 * 0x17);
    ab_put_u32(b, me);
    ab_put_u32(b, n);
    ab_put(b, ptrs, 4 * 0x17);
    ab_put(b, data, n);
    ab_json *o = ab_j_obj(c), *w = ab_j_arr(c), *w0 = ab_j_arr(c), *w1 = ab_j_arr(c);
    ab_j_set(o, "row", ab_a13_hex(c, me));
    ab_j_set(o, "bytes", ab_j_int(c, n));
    ab_j_set(o, "records", ab_j_int(c, n / 4));
    ab_j_set(o, "bound", ab_j_str(c, "the highest door id used"));
    ab_j_push(w0, ab_a13_hex(c, 0x24E140));
    ab_j_push(w0, ab_j_int(c, 4 * 0x17));
    ab_j_push(w1, ab_a13_hex(c, me));
    ab_j_push(w1, ab_j_int(c, n));
    ab_j_push(w, w0);
    ab_j_push(w, w1);
    ab_j_set(o, "windows", w);
    ab_j_set(o, "sha256", ab_j_str(c, ab_sha256_hex(c, data, n)));
    *row = me;
    *bytes = n;
    return o;
}

typedef struct {
    ab_buf spawn, doors, scripts, odata;
    int have_scripts;
} side_files;

static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

/* static_one(target, sub) */
static ab_json *static_one(ab_ctx *c, const ab_sh_target *t, int sub, ab_buf *roster, side_files *side)
{
    ab_view ov = ab_a13_overlay(c, &t->t);
    ab_json *rep = ab_j_obj(c);
    ab_j_set(rep, "target", ab_j_str(c, t->t.name));
    ab_j_set(rep, "sub", ab_j_int(c, sub));
    ab_j_set(rep, "overlay", header_check(c, t, ov));
    ab_j_set(rep, "overlay_sha256", ab_j_str(c, t->t.ov_sha256));
    /* layout(target) */
    int nested;
    ab_view d = ab_a13_descriptor(c, t->t.area, &nested);
    if (!!nested != !!t->t.nested)
        ab_fail(c, "%s: %d nested blocks, the Target says nested=%d", t->t.name, nested, t->t.nested);
    if (nested && nested != t->nsubs)
        ab_fail(c, "%s: %d nested blocks for %d subs", t->t.name, nested, t->nsubs);
    ab_json *lay = ab_j_obj(c), *ts = ab_j_arr(c);
    ab_j_set(lay, "chunk", ab_j_str(c, ab_fmt(c, "chunk%02d", t->t.area + 4)));
    ab_j_set(lay, "nested_blocks", ab_j_int(c, nested));
    ab_j_set(lay, "flat", ab_j_bool(c, !nested));
    ab_j_push(ts, ab_j_int(c, ab_rd_u16(d.p + 0x0C)));
    ab_j_push(ts, ab_j_int(c, ab_rd_u16(d.p + 0x0E)));
    ab_j_set(lay, "top_sections", ts);
    ab_j_set(lay, "top_resident", ab_a13_hex(c, ab_rd_u32(d.p + 0x14)));
    ab_j_set(rep, "layout", lay);
    int dyn = ab_a13_block_has_id(c, ab_a13_block(c, d, nested, sub), 0x45);
    int want = 0;
    for (int s = 0; s < t->nsubs; s++)
        if (t->subs[s] == sub)
            want = t->dynamic[s];
    if (dyn != want)
        ab_fail(c, "%s sub %d: the relocation list says dynamic=%d, SUBS says otherwise", t->t.name, sub, dyn);
    ab_j_set(rep, "dynamic", ab_j_bool(c, dyn));
    /* roster, spawn, doors */
    ab_a13_roster r;
    ab_a13_walk_roster(c, ov, t->t.area, sub, &r);
    ab_a13_encode_roster(c, ov, t->t.area, sub, &r, roster);
    ab_j_set(rep, "roster", ab_a13_roster_json(c, sub, &r, roster));
    ab_j_set(rep, "spawn", ab_a13_spawn(c, ov, t->t.area, sub, &side->spawn));
    uint32_t row, bytes;
    ab_json *dj = doors(c, t, ov, &r, &side->doors, &row, &bytes);
    if (row != t->door_row)
        ab_fail(c, "%s: door row 0x%x, not 0x%x", t->t.name, row, t->door_row);
    ab_j_set(dj, "used", ab_a13_doors_used(c, ov, &r, row, bytes, t->doors, t->ndoors));
    ab_j_set(rep, "doors", dj);
    /* scripts */
    uint32_t olo, ohi;
    ab_a13_data_window(ov, &olo, &ohi);
    ab_view odata = ab_a13_window(c, ov, olo, ohi);
    uint32_t entries[16];
    int ne = t->nentries;
    memcpy(entries, t->entries, sizeof(uint32_t) * (size_t)ne);
    qsort(entries, (size_t)ne, sizeof *entries, cmp_u32);
    ab_json *sj = ab_j_obj(c), *ej = ab_j_arr(c);
    for (int i = 0; i < ne; i++)
        ab_j_push(ej, ab_a13_hex(c, entries[i]));
    ab_j_set(sj, "entries", ej);
    ab_j_set(sj, "not_in_c_001BA1A0_calls", ab_j_arr(c));
    side->have_scripts = 0;
    if (ne) {
        uint32_t *recs;
        int nrec = ab_a13_chain_records(c, odata, olo, entries, ne, &recs);
        uint32_t slo = entries[0], shi = recs[nrec - 1] + 0x40;
        if (slo != t->window_lo || shi != t->window_hi)
            ab_fail(c, "%s: scripts window 0x%x..0x%x, not SCRIPT_WINDOWS", t->t.name, slo, shi);
        ab_view sdata = ab_a13_window(c, ov, slo, shi);
        ab_json *w = ab_j_arr(c), *ch = ab_j_obj(c);
        ab_j_push(w, ab_a13_hex(c, slo));
        ab_j_push(w, ab_a13_hex(c, shi));
        for (int i = 0; i < ne; i++)
            ab_j_set(ch, ab_fmt(c, "%08X", entries[i]), ab_j_int(c, ab_a13_walk_chain(c, sdata, slo, entries[i], NULL)));
        ab_j_set(sj, "window", w);
        ab_j_set(sj, "chains", ch);
        ab_j_set(sj, "distinct_records", ab_j_int(c, nrec));
        ab_j_set(sj, "sha256", ab_j_str(c, ab_sha256_hex(c, sdata.p, sdata.n)));
        ab_buf_init(&side->scripts, c);
        ab_a13_emsc(&side->scripts, slo, sdata);
        side->have_scripts = 1;
    } else if (t->window_lo) {
        ab_fail(c, "%s: no chains, but SCRIPT_WINDOWS names a window", t->t.name);
    }
    ab_j_set(rep, "scripts", sj);
    ab_json *oj = ab_j_obj(c), *ow = ab_j_arr(c);
    ab_j_push(ow, ab_a13_hex(c, olo));
    ab_j_push(ow, ab_a13_hex(c, ohi));
    ab_j_set(oj, "window", ow);
    ab_j_set(oj, "sha256", ab_j_str(c, ab_sha256_hex(c, odata.p, odata.n)));
    ab_j_set(rep, "overlay_data", oj);
    ab_buf_init(&side->odata, c);
    ab_a13_emsc(&side->odata, olo, odata);
    return rep;
}

static int same_buf(const ab_buf *a, const ab_buf *b) { return a->n == b->n && !memcmp(a->p, b->p, a->n); }

void step_second_half_static(ab_ctx *c)
{
    for (int k = 0; k < AB_SH_NTARGETS; k++) {
        const ab_sh_target *t = &AB_SH_TARGETS[k];
        ab_json *reports = ab_j_arr(c);
        side_files first = {0};
        int have = 0;
        ab_buf rosters[4];
        for (int s = 0; s < t->nsubs; s++) {
            side_files side = {0};
            ab_j_push(reports, static_one(c, t, t->subs[s], &rosters[s], &side));
            if (!have) {
                first = side;
                have = 1;
            } else if (!same_buf(&side.spawn, &first.spawn) || !same_buf(&side.doors, &first.doors) ||
                       side.have_scripts != first.have_scripts ||
                       (side.have_scripts && !same_buf(&side.scripts, &first.scripts)) ||
                       !same_buf(&side.odata, &first.odata)) {
                ab_fail(c, "%s: the side files differ between the subs", t->t.name);
            }
            ab_write_buf(c, ab_fmt(c, "%s/sub%d/roster.emro", t->t.name, t->subs[s]), &rosters[s]);
        }
        ab_write_buf(c, ab_fmt(c, "%s/spawn_table.emsp", t->t.name), &first.spawn);
        ab_write_buf(c, ab_fmt(c, "%s/door_destinations.emsp", t->t.name), &first.doors);
        if (first.have_scripts)
            ab_write_buf(c, ab_fmt(c, "%s/scripts.emsc", t->t.name), &first.scripts);
        ab_write_buf(c, ab_fmt(c, "%s/overlay_data.emsc", t->t.name), &first.odata);
        /* files: sorted by path parts, as Path.rglob sorted gives */
        ab_json *files = ab_j_obj(c);
        ab_j_set(files, "door_destinations.emsp", ab_j_str(c, ab_sha256_hex(c, first.doors.p, first.doors.n)));
        ab_j_set(files, "overlay_data.emsc", ab_j_str(c, ab_sha256_hex(c, first.odata.p, first.odata.n)));
        if (first.have_scripts)
            ab_j_set(files, "scripts.emsc", ab_j_str(c, ab_sha256_hex(c, first.scripts.p, first.scripts.n)));
        ab_j_set(files, "spawn_table.emsp", ab_j_str(c, ab_sha256_hex(c, first.spawn.p, first.spawn.n)));
        for (int s = 0; s < t->nsubs; s++)
            ab_j_set(files, ab_fmt(c, "sub%d/roster.emro", t->subs[s]),
                     ab_j_str(c, ab_sha256_hex(c, rosters[s].p, rosters[s].n)));
        ab_json *top = ab_j_obj(c);
        ab_j_set(top, "subs", reports);
        ab_j_set(top, "files", files);
        write_json(c, ab_fmt(c, "%s/static.json", t->t.name), top);
    }
}
