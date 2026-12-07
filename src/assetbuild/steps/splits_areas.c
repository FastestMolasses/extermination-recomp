/* steps/splits_areas.c - the five `_split` steps (tools/export_area03x_split.py, area13x, area15,
 * area19x, area19s1): each places or compares a scratch tree the Python builds under the port's
 * build/<tree>/assets/tree/ from its _level, _tables, _sfx (and for area03x, _textures) steps.
 *
 * Natively the tree is built in the step's memory folder (mem:<tree>/assets/tree/..., ab.h) by the
 * same producers the scratch steps run: ab_level_tree, ab_tables_tree, ab_sfx_tree and, for
 * area03x, the three level texture tools per sub (ab_level_outdir("03x"/"04x") is the memory
 * folder). Then each split writes what its Python writes:
 *   area03x   each key's sub folder plus its tables.json to levels/03/sub1, 03/sub2, 04/sub1;
 *   area13x   area13/reload/: every file that differs from assets/area13/ plus reload.json;
 *   area15    area15/: both parts' sub files, the side files once, the proof, area15.json;
 *   area19x   area19/reload/: what differs from assets/area19/ or is new, plus reload.json;
 *   area19s1  area19s1/: sub1/, the side files that differ from assets/area19/'s, sub1.json.
 * The Python also removes stale files of an earlier run from its output folders; the builder only
 * writes, into a fresh output folder. */
#include "../ab.h"
#include "../ab_levels.h"
#include "../ab_sfx.h"
#include "../ab_tables.h"
#include <string.h>

void ab_level_world_textures_sub(ab_ctx *c, const char *profile, int sub);     /* steps/level_textures.c */
void ab_player_texture_variants_sub(ab_ctx *c, const char *profile, int sub);  /* steps/level_textures.c */
void ab_level_shadow_receivers_sub(ab_ctx *c, const char *profile, int sub);   /* steps/level_shadows.c */
int ab_level_subs(const char *profile, const int **subs);                      /* ab_level.c */

typedef struct {
    const char *prefix;         /* "mem:<tree>/assets/tree/" */
    const char **rel;           /* the tree's files, relative to it, in PurePosixPath order */
    int n;
} tree;

static ab_view tree_file(ab_ctx *c, const tree *t, const char *rel)
{
    return ab_read_out(c, ab_fmt(c, "%s%s", t->prefix, rel));
}

/* the scratch tree as the recipe's steps before the split build it (recipe order) */
static tree build_tree(ab_ctx *c, const char *name, int textures)
{
    tree t = {ab_fmt(c, AB_MEM "%s/assets/tree/", name), NULL, 0};
    ab_level_tree(c, name);
    ab_tfile *f;
    int n = ab_tables_tree(c, ab_fmt(c, "%s_tables", name), &f);
    for (int i = 0; i < n; i++)
        ab_write(c, ab_fmt(c, "%s%s", t.prefix, f[i].rel), f[i].data.p, f[i].data.n);
    ab_sfx_tree(c, name);
    if (textures) {
        static const char *const PROFILES[2] = {"03x", "04x"};      /* area03x_textures@03x, @04x */
        for (int p = 0; p < 2; p++) {
            const int *subs;
            int ns = ab_level_subs(PROFILES[p], &subs);
            for (int i = 0; i < ns; i++) {
                ab_level_world_textures_sub(c, PROFILES[p], subs[i]);
                ab_level_shadow_receivers_sub(c, PROFILES[p], subs[i]);
                ab_player_texture_variants_sub(c, PROFILES[p], subs[i]);
            }
        }
    }
    const char **names;
    t.n = ab_mem_list(c, t.prefix, &names);
    size_t pl = strlen(t.prefix);
    t.rel = ab_alloc(c, sizeof *t.rel * (size_t)(t.n + 1));
    for (int i = 0; i < t.n; i++)
        t.rel[i] = names[i] + pl;
    ab_path_sort(t.rel, t.n);
    return t;
}

static int starts(const char *s, const char *p) { return strncmp(s, p, strlen(p)) == 0; }

static const char *base_name(const char *rel)
{
    const char *s = strrchr(rel, '/');
    return s ? s + 1 : rel;
}

static int ends_with(const char *s, const char *e)
{
    size_t n = strlen(s), m = strlen(e);
    return n >= m && !strcmp(s + n - m, e);
}

static int same(ab_view a, ab_view b) { return a.n == b.n && (!a.n || !memcmp(a.p, b.p, a.n)); }

static ab_json *sha(ab_ctx *c, ab_view v) { return ab_j_str(c, ab_sha256_hex(c, v.p, v.n)); }

static void write_json(ab_ctx *c, const char *rel, ab_json *j)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, j, 1, 0);
    ab_put(&b, "\n", 1);
    ab_write_buf(c, rel, &b);
}

static ab_json *str_list(ab_ctx *c, const char *const *v, int n)
{
    ab_json *a = ab_j_arr(c);
    for (int i = 0; i < n; i++)
        ab_j_push(a, ab_j_str(c, v[i]));
    return a;
}

/* hex() of a Python int */
static ab_json *hexj(ab_ctx *c, uint32_t v) { return ab_j_str(c, ab_fmt(c, "0x%x", v)); }

/* word_diffs: [[offset, old word, new word]] (hex) of two equal-length blobs, else None */
static ab_json *word_diffs(ab_ctx *c, ab_view nw, ab_view old)
{
    if (nw.n != old.n)
        return ab_j_null(c);
    ab_json *out = ab_j_arr(c);
    size_t full = nw.n - nw.n % 4;
    for (size_t k = 0; k < full; k += 4)
        if (memcmp(nw.p + k, old.p + k, 4)) {
            ab_json *row = ab_j_arr(c);
            ab_j_push(row, hexj(c, (uint32_t)k));
            ab_j_push(row, hexj(c, ab_rd_u32(old.p + k)));
            ab_j_push(row, hexj(c, ab_rd_u32(nw.p + k)));
            ab_j_push(out, row);
        }
    if (nw.n % 4 && memcmp(nw.p + full, old.p + full, nw.n % 4)) {
        ab_json *row = ab_j_arr(c);
        ab_j_push(row, ab_j_str(c, "tail"));
        ab_j_push(row, ab_j_null(c));
        ab_j_push(row, ab_j_null(c));
        ab_j_push(out, row);
    }
    return out;
}

/* ---- area03x_split: export_area03x_split.main ---- */

void step_area03x_split(ab_ctx *c)
{
    static const struct { const char *key, *place, *sub; } PLACES[3] = {
        {"03_1", "levels/03", "sub1"}, {"03_2", "levels/03", "sub2"}, {"04_1", "levels/04", "sub1"}};
    static const char *const SIDE03[4][2] = {
        {"spawn_table.emsp", "levels/03/spawn_table.emsp"},
        {"door_destinations.emsp", "levels/03/door_destinations.emsp"},
        {"scripts.emsc", "levels/03/scripts.emsc"},
        {"overlay_data.emsc", "levels/03/overlay_data.emsc"}};
    static const char *const SIDE04[4][2] = {
        {"door_destinations.emsp", "area04/door_destinations.emsp"},
        {"overlay_data.emsc", "area04/overlay_data.emsc"},
        {"scripts.emsc", "area04/area04_scripts/scripts.emsc"},
        {"spawn_table.emsp", "area04/spawn_table.emsp"}};
    tree t = build_tree(c, "area03x", 1);
    for (int k = 0; k < 3; k++) {
        const char *key = PLACES[k].key;
        /* the side files are compared with the area's export; the Python reports a difference and
           goes on (both must exist) */
        const char *const (*side)[2] = key[1] == '3' ? SIDE03 : SIDE04;
        for (int i = 0; i < 4; i++) {
            ab_view got = tree_file(c, &t, ab_fmt(c, "%s/%s", key, side[i][0]));
            ab_view want = ab_read_out(c, side[i][1]);
            (void)same(got, want);
        }
        const char *from = ab_fmt(c, "%s/%s/", key, PLACES[k].sub);
        for (int i = 0; i < t.n; i++)
            if (starts(t.rel[i], from)) {
                ab_view v = tree_file(c, &t, t.rel[i]);
                ab_write(c, ab_fmt(c, "%s/%s/%s", PLACES[k].place, PLACES[k].sub, t.rel[i] + strlen(from)), v.p, v.n);
            }
        ab_view tj = tree_file(c, &t, ab_fmt(c, "%s/tables.json", key));
        ab_write(c, ab_fmt(c, "%s/%s/tables.json", PLACES[k].place, PLACES[k].sub), tj.p, tj.n);
    }
}

/* ---- area13x_split / area19x_split: the reload/ folder and reload.json ---- */

typedef struct {
    const char *tree;           /* scratch tree name */
    const char *area;           /* the first export, "area13" / "area19" */
    const char *const *skip;    /* its top-level folders not compared */
    int nskip;
    const char *old_key;        /* "a13" / "first": the record's tree / sha256 / bytes key prefix */
    const char *const *captures;
    int ncaptures;
    int allow_added;            /* area19x: files the first export lacks are "added" */
} reload_spec;

static int skipped(const reload_spec *s, const char *rel)
{
    size_t n = strcspn(rel, "/");
    for (int i = 0; i < s->nskip; i++)
        if (strlen(s->skip[i]) == n && !strncmp(rel, s->skip[i], n))
            return 1;
    return 0;
}

static void reload_split(ab_ctx *c, const reload_spec *s)
{
    tree t = build_tree(c, s->tree, 0);
    const char **all;
    int nall = ab_out_list(c, s->area, &all);
    const char **old = ab_alloc(c, sizeof *old * (size_t)(nall + 1));
    int nold = 0;
    for (int i = 0; i < nall; i++)
        if (!skipped(s, all[i]))
            old[nold++] = all[i];
    int *in_old = ab_alloc(c, sizeof(int) * (size_t)(t.n + 1));
    int lacking = 0;
    for (int i = 0; i < nold; i++) {
        int seen = 0;
        for (int k = 0; k < t.n && !seen; k++)
            seen = !skipped(s, t.rel[k]) && !strcmp(old[i], t.rel[k]);
        if (!seen)
            lacking++;
    }
    int added = 0;
    for (int k = 0; k < t.n; k++) {
        for (int i = 0; i < nold && !in_old[k]; i++)
            in_old[k] = !strcmp(old[i], t.rel[k]);
        added += !in_old[k] && !skipped(s, t.rel[k]);
    }
    if (lacking || (!s->allow_added && added))
        ab_fail(c, "%s: the scratch tree and assets/%s/ hold different file sets (%d only in the export, %d only "
                   "in the tree)", ab_step_name(c), s->area, lacking, added);

    ab_json *rec = ab_j_obj(c);
    ab_j_set(rec, "source_tree", ab_j_str(c, ab_fmt(c, "build/%s/assets/tree", s->tree)));
    ab_j_set(rec, ab_fmt(c, "%s_tree", s->old_key), ab_j_str(c, ab_fmt(c, "assets/%s", s->area)));
    ab_j_set(rec, "captures", str_list(c, s->captures, s->ncaptures));
    ab_json *ident = ab_j_obj(c), *diff = ab_j_obj(c), *add = s->allow_added ? ab_j_obj(c) : NULL;
    ab_j_set(rec, "identical", ident);
    ab_j_set(rec, "differing", diff);
    if (add)
        ab_j_set(rec, "added", add);
    for (int k = 0; k < t.n; k++) {
        const char *rel = t.rel[k];
        if (skipped(s, rel))                        /* tree_files skips the same folders in the tree */
            continue;
        ab_view nb = tree_file(c, &t, rel);
        if (!in_old[k]) {
            ab_json *row = ab_j_obj(c);
            ab_j_set(row, "sha256", sha(c, nb));
            ab_j_set(row, "bytes", ab_j_uint(c, nb.n));
            ab_j_set(add, rel, row);
        } else {
            ab_view ob = ab_read_out(c, ab_fmt(c, "%s/%s", s->area, rel));
            if (same(nb, ob)) {
                ab_j_set(ident, rel, sha(c, nb));
                continue;
            }
            ab_json *row = ab_j_obj(c);
            ab_j_set(row, "sha256", sha(c, nb));
            ab_j_set(row, ab_fmt(c, "%s_sha256", s->old_key), sha(c, ob));
            ab_j_set(row, "bytes", ab_j_uint(c, nb.n));
            ab_j_set(row, ab_fmt(c, "%s_bytes", s->old_key), ab_j_uint(c, ob.n));
            if (!ends_with(rel, ".json") && !ends_with(rel, ".txt"))
                ab_j_set(row, "words", word_diffs(c, nb, ob));
            ab_j_set(diff, rel, row);
        }
        ab_write(c, ab_fmt(c, "%s/reload/%s", s->area, rel), nb.p, nb.n);
    }
    write_json(c, ab_fmt(c, "%s/reload/reload.json", s->area), rec);
}

void step_area13x_split(ab_ctx *c)
{
    static const char *const SKIP[2] = {"area19", "reload"};
    static const char *const CAPS[13] = {
        "a13b_00_ladder_up", "a13b_01_door17", "a13b_02_button15", "a13b_03_door8", "a13b_04_lift_call",
        "a13b_s0_roof_ladder", "a13c_00_recharger", "a13c_01_to_machine", "a13c_02_battery", "a13c_03_blast",
        "a13c_04_cure", "a13c_05_boom", "a13c_06_south"};          /* export_area13x_common.CAPTURE_NAMES */
    static const reload_spec S = {"area13x", "area13", SKIP, 2, "a13", CAPS, 13, 0};
    reload_split(c, &S);
}

void step_area19x_split(ab_ctx *c)
{
    static const char *const SKIP[1] = {"reload"};
    static const char *const CAPS[3] = {"a19b_00_arrival", "a19b_01_ledge", "a19b_02_ladder1023"};
    static const reload_spec S = {"area19x", "area19", SKIP, 1, "first", CAPS, 3, 1};
    reload_split(c, &S);
}

/* ---- area15_split: export_area15_split.split ---- */

static const char *const SIDE15[4] = {"spawn_table.emsp", "door_destinations.emsp", "scripts.emsc", "overlay_data.emsc"};

static int side15(const char *n)
{
    for (int i = 0; i < 4; i++)
        if (!strcmp(n, SIDE15[i]))
            return 1;
    return 0;
}

static int str_cmp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

void step_area15_split(ab_ctx *c)
{
    tree t = build_tree(c, "area15", 0);
    /* tree_files: {published path: tree path} */
    const char **pub = ab_alloc(c, sizeof *pub * (size_t)(t.n + 1)), **src = ab_alloc(c, sizeof *src * (size_t)(t.n + 1));
    int n = 0;
    for (int i = 0; i < t.n; i++) {
        const char *rel = t.rel[i];
        if (!strcmp(rel, "loaded_sub_proof.json")) {
            pub[n] = rel;
            src[n++] = rel;
            continue;
        }
        int s = starts(rel, "part0/") ? 0 : starts(rel, "part1/") ? 1 : -1;
        if (s < 0)
            ab_fail(c, "the tree holds files outside the parts and the proof: %s", rel);
        const char *r = rel + 6, *sub = ab_fmt(c, "sub%d/", s);
        if (starts(r, sub)) {
            pub[n] = r;
            src[n++] = rel;
        } else if (!strcmp(r, "tables.json")) {
            pub[n] = ab_fmt(c, "sub%d/tables.json", s);
            src[n++] = rel;
        } else if (side15(r)) {
            if (s == 0) {
                pub[n] = r;
                src[n++] = rel;
            }
        } else
            ab_fail(c, "the tree holds files outside the parts and the proof: %s", rel);
    }
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < 5; i++) {
            const char *nm = i < 4 ? SIDE15[i] : "tables.json";
            if (!ab_out_exists(c, ab_fmt(c, "%spart%d/%s", t.prefix, s, nm)))
                ab_fail(c, "the tree lacks part%d/%s", s, nm);
        }
    if (!ab_out_exists(c, ab_fmt(c, "%sloaded_sub_proof.json", t.prefix)))
        ab_fail(c, "the tree lacks loaded_sub_proof.json");
    for (int i = 0; i < 4; i++)
        if (!same(tree_file(c, &t, ab_fmt(c, "part0/%s", SIDE15[i])), tree_file(c, &t, ab_fmt(c, "part1/%s", SIDE15[i]))))
            ab_fail(c, "the side file %s differs between the subs", SIDE15[i]);

    /* sorted(files.items()): str order of the published paths */
    int *ord = ab_alloc(c, sizeof(int) * (size_t)(n + 1));
    const char **keys = ab_alloc(c, sizeof *keys * (size_t)(n + 1));
    memcpy(keys, pub, sizeof *keys * (size_t)n);
    qsort(keys, (size_t)n, sizeof *keys, str_cmp);
    for (int i = 0; i < n; i++)
        for (int k = 0; k < n; k++)
            if (pub[k] == keys[i])
                ord[i] = k;

    ab_json *rec = ab_j_obj(c);
    ab_j_set(rec, "source_tree", ab_j_str(c, "build/area15/assets/tree"));
    ab_json *caps = ab_j_obj(c);
    static const char *const CAP0[1] = {"a19d_20_door50"}, *const CAP1[1] = {"a15_01_door51"};   /* SUBS[s]['capture'] */
    ab_j_set(caps, "sub0", str_list(c, CAP0, 1));
    ab_j_set(caps, "sub1", str_list(c, CAP1, 1));
    ab_j_set(rec, "captures", caps);
    ab_json *files = ab_j_obj(c), *same1 = ab_j_arr(c);
    ab_j_set(rec, "files", files);
    ab_j_set(rec, "sub1_same_as_sub0", same1);
    ab_view *data = ab_alloc(c, sizeof *data * (size_t)(n + 1));
    for (int i = 0; i < n; i++) {
        int k = ord[i];
        data[k] = tree_file(c, &t, src[k]);
        ab_json *row = ab_j_obj(c);
        ab_j_set(row, "sha256", sha(c, data[k]));
        ab_j_set(row, "bytes", ab_j_uint(c, data[k].n));
        ab_j_set(files, pub[k], row);
        ab_write(c, ab_fmt(c, "area15/%s", pub[k]), data[k].p, data[k].n);
    }
    for (int i = 0; i < n; i++) {
        int k = ord[i];
        if (!starts(pub[k], "sub1/"))
            continue;
        const char *twin = ab_fmt(c, "sub0/%s", pub[k] + 5);
        for (int j = 0; j < n; j++)
            if (!strcmp(pub[j], twin) && same(data[j], data[k]))
                ab_j_push(same1, ab_j_str(c, pub[k]));
    }
    write_json(c, "area15/area15.json", rec);
}

/* ---- area19s1_split: export_area19s1_split.split ---- */

void step_area19s1_split(ab_ctx *c)
{
    static const char *const SIDE[6] = {"spawn_table.emsp", "door_destinations.emsp", "scripts.emsc",
                                        "overlay_data.emsc", "tables.json", "loaded_sub_proof.json"};
    static const char *const CAPS[2] = {"a19c_06_ladder959", "a19c_07_door52"};   /* export_area19s1_common */
    tree t = build_tree(c, "area19s1", 0);
    int nown = 0;
    for (int i = 0; i < t.n; i++) {
        if (starts(t.rel[i], "sub1/")) {
            nown++;
            continue;
        }
        int side = 0;
        for (int k = 0; k < 6; k++)
            side |= !strcmp(base_name(t.rel[i]), SIDE[k]);
        if (!side)
            ab_fail(c, "the tree holds files outside sub1/ and the side files: %s", t.rel[i]);
    }
    for (int k = 0; k < 6; k++)
        if (!ab_out_exists(c, ab_fmt(c, "%s%s", t.prefix, SIDE[k])))
            ab_fail(c, "the tree lacks %s", SIDE[k]);
    if (!nown)
        ab_fail(c, "the tree lacks sub1/");

    ab_json *rec = ab_j_obj(c);
    ab_j_set(rec, "source_tree", ab_j_str(c, "build/area19s1/assets/tree"));
    ab_j_set(rec, "area_tree", ab_j_str(c, "assets/area19"));
    ab_j_set(rec, "captures", str_list(c, CAPS, 2));
    ab_j_set(rec, "sub", ab_j_int(c, 1));
    ab_json *files = ab_j_obj(c), *placed = ab_j_obj(c), *ident = ab_j_obj(c), *twins = ab_j_obj(c);
    ab_j_set(rec, "files", files);
    ab_j_set(rec, "side_placed", placed);
    ab_j_set(rec, "side_identical", ident);
    ab_j_set(rec, "same_as_sub0", twins);

    /* the sub-0 files: assets/area19/reload/sub0/ and sub0/, when sub0/ exists */
    const char **s0, **r0;
    int ns0 = ab_out_list(c, "area19/sub0", &s0), nr0 = ns0 ? ab_out_list(c, "area19/reload/sub0", &r0) : 0;
    int nzero = nr0 + ns0;
    const char **zero = ab_alloc(c, sizeof *zero * (size_t)(nzero + 1));
    for (int i = 0; i < nr0; i++)
        zero[i] = ab_fmt(c, "reload/sub0/%s", r0[i]);
    for (int i = 0; i < ns0; i++)
        zero[nr0 + i] = ab_fmt(c, "sub0/%s", s0[i]);
    qsort(zero, (size_t)nzero, sizeof *zero, str_cmp);          /* sorted(k for k in sub0 ...) */

    for (int i = 0; i < t.n; i++) {
        if (!starts(t.rel[i], "sub1/"))
            continue;
        const char *rel = t.rel[i] + 5;
        ab_view data = tree_file(c, &t, t.rel[i]);
        ab_json *row = ab_j_obj(c);
        ab_j_set(row, "sha256", sha(c, data));
        ab_j_set(row, "bytes", ab_j_uint(c, data.n));
        ab_j_set(files, rel, row);
        ab_json *tw = NULL;
        for (int k = 0; k < nzero; k++) {
            if (strcmp(base_name(zero[k]), base_name(rel)))
                continue;
            if (!same(ab_read_out(c, ab_fmt(c, "area19/%s", zero[k])), data))
                continue;
            if (!tw)
                tw = ab_j_arr(c);
            ab_j_push(tw, ab_j_str(c, zero[k]));
        }
        if (tw)
            ab_j_set(twins, rel, tw);
        ab_write(c, ab_fmt(c, "area19s1/sub1/%s", rel), data.p, data.n);
    }
    for (int k = 0; k < 6; k++) {
        ab_view data = tree_file(c, &t, SIDE[k]);
        const char *first = ab_fmt(c, "area19/%s", SIDE[k]);
        int has = ab_out_exists(c, first);
        ab_view old = has ? ab_read_out(c, first) : (ab_view){NULL, 0};
        if (has && same(old, data)) {
            ab_j_set(ident, SIDE[k], sha(c, data));
            continue;
        }
        ab_json *row = ab_j_obj(c);
        ab_j_set(row, "sha256", sha(c, data));
        ab_j_set(row, "area_sha256", has ? sha(c, old) : ab_j_null(c));
        ab_j_set(placed, SIDE[k], row);
        ab_write(c, ab_fmt(c, "area19s1/%s", SIDE[k]), data.p, data.n);
    }
    write_json(c, "area19s1/sub1.json", rec);
}
