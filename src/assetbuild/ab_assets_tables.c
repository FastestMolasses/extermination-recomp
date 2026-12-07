/* ab_assets_tables.c - export_area13_tables.export_target over the disc-built load image: the
 * roster (EMRO), the area's messages (EMMD with the area bank read from the resident image at
 * *D_0028A594, or the global records only), the world model bank (EMWM over the contiguous run of
 * mapped files that holds *D_0028A59C), and the side files (spawn table, door rows, scripts window,
 * overlay data window); then the report the Python writes as tables.json. Also place()'s record
 * of sha256 per file. */
#include "ab_assets_tables.h"
#include "ab_assets_level.h"
#include "ab_texsrc.h"
#include "ab_audio.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

#define D_0028A594 0x28A594u
#define D_0028A59C 0x28A59Cu

static ab_json *hexs(ab_ctx *c, uint64_t v) { return ab_a13_hex(c, v); }
static ab_json *sha(ab_ctx *c, const void *p, size_t n) { return ab_j_str(c, ab_sha256_hex(c, p, n)); }

void ab_a13_write_json(ab_ctx *c, const char *rel, ab_json *j)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, j, 1, 0);
    ab_put(&b, "\n", 1);
    ab_write_buf(c, rel, &b);
}

/* ---- the run of contiguous mapped rows that holds an address (RunImage, bank_source) ---- */

static int row_of(ab_ctx *c, const ab_level *lv, uint32_t addr)
{
    for (int i = 0; i < lv->nrows; i++)
        if (lv->rows[i].addr <= addr && addr < lv->rows[i].addr + lv->rows[i].size)
            return i;
    ab_fail(c, "0x%x outside the load map", addr);
    return -1;
}

/* the last row of the contiguous run from row k up */
static int run_end(const ab_level *lv, int k)
{
    while (k + 1 < lv->nrows && lv->rows[k].addr + lv->rows[k].size == lv->rows[k + 1].addr)
        k++;
    return k;
}

/* ---- messages ---- */

enum { TABLES = 0x264DD0, TABLE_WORDS = 24, STREAM_NAMES = 0x275848, STREAM_LISTS = 0x264E40,
       STREAMS = 0x26EC60, COLORS = 0x26EC10, LINE_CFG = 0x264CD0, TEMPLATE = 0x264BF0,
       STYLE = 0x275C50, CURSOR = 0x264D10 };

/* export_message_data.export's tables: the record count of D_00264DD0[index] (0: no table) */
static uint32_t msg_table(ab_ctx *c, int index, uint32_t *ptr)
{
    uint32_t pointers[TABLE_WORDS], starts[TABLE_WORDS + 2 + 0x17];
    int ns = 0;
    for (int i = 0; i < TABLE_WORDS; i++) {
        pointers[i] = ab_elf_u32(c, TABLES + 4 * (uint32_t)i);
        if (pointers[i])
            starts[ns++] = pointers[i];
    }
    for (int i = 0; i < 2; i++)
        starts[ns++] = ab_elf_u32(c, STREAM_NAMES + 4 * (uint32_t)i);
    for (int i = 0; i < 0x17; i++)
        starts[ns++] = ab_elf_u32(c, STREAM_LISTS + 4 * (uint32_t)i);
    uint32_t p = pointers[index];
    *ptr = p;
    if (!p)
        return 0;
    uint32_t next = 0xFFFFFFFF;
    for (int i = 0; i < ns; i++)
        if (starts[i] > p && starts[i] < next)
            next = starts[i];
    return (next - p) / 8;
}

static uint32_t stream_rows(ab_ctx *c)
{
    for (uint32_t i = 0; i < 512; i++)
        if ((int32_t)ab_elf_u32(c, STREAMS + 16 * i) == -1)
            return i;
    ab_fail(c, "D_0026EC60 has no -1 row");
    return 0;
}

/* the EMMD v1 (export_message_data.export with AREA = the target's area; abank.n = 0 and no area
   records: export_area22_tables.message_blob) */
static void emmd(ab_ctx *c, int area, uint32_t gptr, uint32_t gcount, uint32_t aptr, uint32_t acount,
                 uint32_t nrows, ab_view gbank, ab_view abank, ab_buf *b)
{
    if (ab_elf_u32(c, LINE_CFG + 0x14) != STYLE || ab_elf_u32(c, TEMPLATE + 0x14) != 0)
        ab_fail(c, "unexpected style pointers in D_00264CD0 / D_00264BF0");
    ab_buf_init(b, c);
    ab_put(b, "EMMD", 4);
    const uint32_t hdr[8] = {1, (uint32_t)area, gcount, acount, nrows, CURSOR, (uint32_t)gbank.n, (uint32_t)abank.n};
    for (int i = 0; i < 8; i++)
        ab_put_u32(b, hdr[i]);
    ab_put(b, ab_elf_va(c, COLORS, 64), 64);
    ab_put(b, ab_elf_va(c, LINE_CFG, 20), 20);
    ab_put(b, ab_elf_va(c, TEMPLATE, 20), 20);
    ab_put(b, ab_elf_va(c, gptr, 8 * (size_t)gcount), 8 * (size_t)gcount);
    if (acount)
        ab_put(b, ab_elf_va(c, aptr, 8 * (size_t)acount), 8 * (size_t)acount);
    ab_put(b, ab_elf_va(c, STREAMS, 16 * (size_t)nrows), 16 * (size_t)nrows);
    ab_put(b, gbank.p, gbank.n);
    if (abank.n)
        ab_put(b, abank.p, abank.n);
}

static ab_json *messages(ab_ctx *c, const ab_a13_tables_spec *S, const ab_level *lv, const int64_t *rel)
{
    int area = S->t.area;
    const char *path = ab_fmt(c, "%s/message_data.emmd", S->out);
    ab_view gbank = ab_message_bank_extent(c, ab_extract(c, "chunk03/f14_id16.bin"), 0);
    uint32_t gptr, aptr;
    uint32_t gcount = msg_table(c, 0, &gptr);
    if (!gptr)
        ab_fail(c, "D_00264DD0[0] is 0");
    uint32_t nrows = stream_rows(c);
    ab_json *m = ab_j_obj(c);
    if (S->no_area_bank) {
        if (rel[0x41] >= 0)
            ab_fail(c, "%s: id 0x41 in the list, but NO_AREA_BANK", S->t.name);
        ab_j_set(m, "area_bank", ab_j_null(c));
        ab_j_set(m, "stale_word", ab_j_null(c));
        ab_j_set(m, "file", ab_j_null(c));
        ab_j_set(m, "reason", ab_j_str(c, "no id 0x41 in the nested list: no area message bank"));
        if (!S->global_only)
            return m;
        /* export_area22_tables.message_blob with MSG_TABLE_INDEX = area + 1 */
        uint32_t acount = msg_table(c, area + 1, &aptr);
        if (aptr)
            ab_fail(c, "D_00264DD0[0x%x] = 0x%x: an area table exists", area + 1, aptr);
        (void)acount;
        ab_buf b;
        emmd(c, area, gptr, gcount, 0, 0, nrows, gbank, (ab_view){0}, &b);
        ab_write_buf(c, path, &b);
        ab_j_set(m, "file", ab_j_str(c, "message_data.emmd"));
        ab_j_set(m, "global_table", hexs(c, gptr));
        ab_j_set(m, "global_records", ab_j_int(c, gcount));
        ab_j_set(m, "area_table_index", hexs(c, (uint64_t)area + 1));
        ab_j_set(m, "area_table", ab_j_int(c, 0));
        ab_j_set(m, "area_records", ab_j_int(c, 0));
        ab_j_set(m, "stream_rows", ab_j_int(c, nrows));
        ab_json *g = ab_j_obj(c);
        ab_j_set(g, "source", ab_j_str(c, "extract/chunk03/f14_id16.bin"));
        ab_j_set(g, "bytes", ab_j_int(c, (int64_t)gbank.n));
        ab_j_set(m, "global_bank", g);
        ab_j_set(m, "area_bank_bytes", ab_j_int(c, 0));
        ab_j_set(m, "sha256", sha(c, b.p, b.n));
        ab_j_set(m, "d_0028a594", ab_j_arr(c));
        ab_j_set(m, "captures_equal", ab_j_arr(c));
        return m;
    }
    /* area_bank / bank_source: the resident bytes from *D_0028A594 to the end of its run */
    uint32_t bank = ab_level_u32(lv, D_0028A594);
    int k = row_of(c, lv, bank), e = run_end(lv, k);
    if (rel[0x41] != (int64_t)bank)
        ab_fail(c, "*D_0028A594 = 0x%x is not the relocated id 0x41", bank);
    uint32_t end = lv->rows[e].addr + lv->rows[e].size;
    ab_view abank = ab_message_bank_extent(c, ab_level_read(c, lv, bank, end - bank), 0);
    uint32_t acount = msg_table(c, area + 1, &aptr);
    if (!aptr)
        ab_fail(c, "D_00264DD0[%d] is 0", area + 1);
    ab_buf b;
    emmd(c, area, gptr, gcount, aptr, acount, nrows, gbank, abank, &b);
    ab_write_buf(c, path, &b);
    ab_j_set(m, "area_table", hexs(c, aptr));
    ab_j_set(m, "area_records", ab_j_int(c, acount));
    ab_j_set(m, "global_records", ab_j_int(c, gcount));
    ab_json *ab = ab_j_obj(c), *labels = ab_j_arr(c);
    ab_j_set(ab, "source", ab_j_str(c, "the resident image from the bank address"));
    ab_j_set(ab, "bytes", ab_j_int(c, (int64_t)abank.n));
    ab_j_set(ab, "address", hexs(c, bank));
    for (int i = k; i <= e; i++)
        ab_j_push(labels, ab_j_str(c, lv->rows[i].label));
    ab_j_set(ab, "resident_files", labels);
    ab_j_set(m, "area_bank", ab);
    ab_j_set(m, "global_bank_bytes", ab_j_int(c, (int64_t)gbank.n));
    ab_j_set(m, "stream_rows", ab_j_int(c, nrows));
    ab_j_set(m, "captures_equal", ab_j_arr(c));
    ab_j_set(m, "sha256", sha(c, b.p, b.n));
    return m;
}

/* ---- world models (export_area01_tables.export_world_models over RunImage, no captures) ---- */

static ab_json *world_models(ab_ctx *c, const ab_a13_tables_spec *S, const ab_level *lv, const int64_t *rel)
{
    uint32_t table = ab_level_u32(lv, D_0028A59C);
    int k = row_of(c, lv, table), e = run_end(lv, k);
    int lo = k;
    while (lo > 0 && lv->rows[lo - 1].addr + lv->rows[lo - 1].size == lv->rows[lo].addr)
        lo--;
    (void)lo;
    uint32_t hi = lv->rows[e].addr + lv->rows[e].size;
    ab_view avail = ab_level_read(c, lv, table, hi - table);
    uint32_t count = ab_u32(c, avail, 0);
    if (!(count > 0 && count < 256))
        ab_fail(c, "model table word 0 = %u", count);
    ab_json *models = ab_j_arr(c);
    size_t span = 0;
    for (uint32_t id = 0; id < count; id++) {
        int32_t s = (int32_t)ab_u32(c, avail, 4 + 4 * (size_t)id);
        int64_t off = (int64_t)(s >> 2) * 4;
        if (off < 4 + 4 * (int64_t)count)
            ab_fail(c, "model 0x%x: offset inside the table", id);
        size_t bytes;
        uint32_t blocks = ab_model_record(c, avail, (size_t)off, (int)id, &bytes);
        uint32_t bones = ab_u32(c, avail, (size_t)off + 8), radius = ab_u32(c, avail, (size_t)off + 0x20);
        if ((size_t)off + bytes > span)
            span = (size_t)off + bytes;
        ab_json *o = ab_j_obj(c);
        ab_j_set(o, "id", hexs(c, id));
        ab_j_set(o, "offset", hexs(c, (uint64_t)off));
        ab_j_set(o, "address", hexs(c, table + (uint64_t)off));
        ab_j_set(o, "blocks", ab_j_int(c, blocks));
        ab_j_set(o, "bones", ab_j_int(c, bones));
        ab_j_set(o, "bytes", ab_j_int(c, (int64_t)bytes));
        ab_j_set(o, "radius_bits", hexs(c, radius));
        ab_j_set(o, "captured_behaviours", ab_j_arr(c));
        ab_j_set(o, "record_params_of_those_behaviours", ab_j_arr(c));
        ab_j_push(models, o);
    }
    if (rel[0x43] != (int64_t)table)
        ab_fail(c, "*D_0028A59C = 0x%x is not the relocated id 0x43", table);
    ab_view bytes = ab_sub(c, avail, 0, span);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMWM", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, table);
    ab_put_u32(&b, (uint32_t)span);
    ab_put_u32(&b, count);
    ab_put_zero(&b, 12);
    ab_put(&b, bytes.p, bytes.n);
    ab_write_buf(c, ab_fmt(c, "%s/world_models.emwm", S->out), &b);
    const char *source = lv->rows[k].label;
    ab_json *index = ab_j_obj(c);
    ab_j_set(index, "table_address", hexs(c, table));
    ab_j_set(index, "count", ab_j_int(c, count));
    ab_j_set(index, "span_bytes", ab_j_int(c, (int64_t)span));
    ab_j_set(index, "span_sha256", sha(c, bytes.p, bytes.n));
    ab_j_set(index, "models", models);
    ab_j_set(index, "verified", ab_j_arr(c));
    ab_j_set(index, "source", ab_j_str(c, source));
    ab_j_set(index, "explicit_models", ab_j_obj(c));
    ab_a13_write_json(c, ab_fmt(c, "%s/world_models.json", S->out), index);
    ab_json *r = ab_j_obj(c);
    ab_j_set(r, "table", hexs(c, table));
    ab_j_set(r, "count", ab_j_int(c, count));
    ab_j_set(r, "span", ab_j_int(c, (int64_t)span));
    ab_j_set(r, "source", ab_j_str(c, source));
    ab_j_set(r, "verified", ab_j_arr(c));
    return r;
}

/* ---- export_target ---- */

ab_json *ab_a13_tables(ab_ctx *c, const ab_a13_tables_spec *S, const ab_level *lv)
{
    ab_view ov = ab_a13_overlay(c, &S->t);
    int64_t rel[256];
    ab_a13_relocated(c, lv, rel);
    ab_json *rep = ab_j_obj(c);
    ab_j_set(rep, "target", ab_j_str(c, S->t.name));
    ab_a13_roster r;
    ab_a13_walk_roster(c, ov, S->t.area, S->t.sub, &r);
    ab_buf ro;
    ab_a13_encode_roster(c, ov, S->t.area, S->t.sub, &r, &ro);
    ab_write_buf(c, ab_fmt(c, "%s/roster.emro", S->out), &ro);
    ab_j_set(rep, "roster", ab_a13_roster_json(c, S->t.sub, &r, &ro));
    ab_j_set(rep, "messages", messages(c, S, lv, rel));
    ab_j_set(rep, "world_models", world_models(c, S, lv, rel));

    ab_buf spawn, doors;
    ab_j_set(rep, "spawn", ab_a13_spawn(c, ov, S->t.area, S->t.sub, &spawn));
    uint32_t row, bytes;
    ab_json *dj = S->doors_export ? S->doors_export(c, ov, &r, &doors, &row, &bytes, S->doors_ud)
                                  : ab_a13_doors(c, ov, S->t.area, &r, &doors, &row, &bytes);
    if (row != S->door_row)
        ab_fail(c, "door row 0x%x, not 0x%x", row, S->door_row);
    ab_j_set(dj, "used", ab_a13_doors_used(c, ov, &r, row, bytes, S->doors, S->ndoors));
    ab_j_set(rep, "doors", dj);

    uint32_t olo, ohi;
    ab_a13_data_window(ov, &olo, &ohi);
    ab_view odata = ab_a13_window(c, ov, olo, ohi);
    ab_json *sj = ab_j_obj(c);
    ab_buf scripts;
    int have_scripts = S->nentries > 0;
    if (have_scripts) {
        uint32_t *recs;
        int nrec = ab_a13_chain_records(c, odata, olo, S->entries, S->nentries, &recs);
        uint32_t slo = S->entries[0];
        for (int i = 1; i < S->nentries; i++)
            if (S->entries[i] < slo)
                slo = S->entries[i];
        uint32_t shi = recs[nrec - 1] + 0x40;
        ab_view sdata = ab_a13_window(c, ov, slo, shi);
        ab_json *w = ab_j_arr(c), *ch = ab_j_obj(c);
        ab_j_push(w, hexs(c, slo));
        ab_j_push(w, hexs(c, shi));
        int64_t total = 0;
        for (int i = 0; i < S->nentries; i++) {
            int n = ab_a13_walk_chain(c, sdata, slo, S->entries[i], NULL);
            total += n;
            ab_j_set(ch, ab_fmt(c, "%08X", S->entries[i]), ab_j_int(c, n));
        }
        ab_j_set(sj, "window", w);
        ab_j_set(sj, "chains", ch);
        ab_j_set(sj, "records", ab_j_int(c, total));
        ab_j_set(sj, "distinct_records", ab_j_int(c, nrec));
        ab_j_set(sj, "run_time_words", ab_j_obj(c));
        ab_j_set(sj, "sha256", sha(c, sdata.p, sdata.n));
        ab_buf_init(&scripts, c);
        ab_a13_emsc(&scripts, slo, sdata);
    } else {
        ab_j_set(sj, "window", ab_j_null(c));
        ab_j_set(sj, "chains", ab_j_obj(c));
        ab_j_set(sj, "records", ab_j_int(c, 0));
        ab_j_set(sj, "reason", ab_j_str(c, "the C starts no chain"));
    }
    ab_j_set(rep, "scripts", sj);
    ab_json *oj = ab_j_obj(c), *ow = ab_j_arr(c), *wr = ab_j_arr(c);
    ab_j_push(ow, hexs(c, olo));
    ab_j_push(ow, hexs(c, ohi));
    ab_j_set(oj, "window", ow);
    ab_j_set(oj, "run_time_words", ab_j_obj(c));
    for (int i = 0; i < S->nwriters; i++) {
        ab_json *t = ab_j_arr(c);
        for (int k = 0; k < 3; k++)
            ab_j_push(t, hexs(c, S->writers[i][k]));
        ab_j_push(wr, t);
    }
    ab_j_set(oj, "writers", wr);
    ab_j_set(oj, "sha256", sha(c, odata.p, odata.n));
    ab_j_set(rep, "overlay_data", oj);
    ab_buf od;
    ab_buf_init(&od, c);
    ab_a13_emsc(&od, olo, odata);
    if (S->side) {
        ab_write_buf(c, ab_fmt(c, "%s/spawn_table.emsp", S->side), &spawn);
        ab_write_buf(c, ab_fmt(c, "%s/door_destinations.emsp", S->side), &doors);
        if (have_scripts)
            ab_write_buf(c, ab_fmt(c, "%s/scripts.emsc", S->side), &scripts);
        ab_write_buf(c, ab_fmt(c, "%s/overlay_data.emsc", S->side), &od);
    }
    ab_j_set(rep, "captures", ab_j_arr(c));
    /* disc only: the Python names the recorded capture folders whose area bytes leave the target;
       the native build reads no recordings (docs/NATIVE_ASSETS.md) */
    ab_j_set(rep, "excluded_captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ab_j_str(c, ab_fmt(c, "disc (%s): the RAM checks were skipped", S->ram_source)));
    return rep;
}

/* ---- place()'s record ---- */

typedef struct {
    char **v;
    int n, cap;
} names;

static void add_name(ab_ctx *c, names *l, const char *s)
{
    if (l->n == l->cap) {
        int cap = l->cap ? 2 * l->cap : 64;
        char **v = ab_alloc(c, sizeof(char *) * (size_t)cap);
        if (l->n)
            memcpy(v, l->v, sizeof(char *) * (size_t)l->n);
        l->v = v;
        l->cap = cap;
    }
    l->v[l->n++] = (char *)ab_fmt(c, "%s", s);
}

/* every regular file under root/rel, as paths relative to root */
static void walk(ab_ctx *c, const char *root, const char *rel, names *out)
{
    const char *dir = *rel ? ab_fmt(c, "%s/%s", root, rel) : root;
#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(ab_fmt(c, "%s/*", dir), &fd);
    if (h == INVALID_HANDLE_VALUE)
        ab_fail(c, "cannot list %s", dir);
    do {
        const char *n = fd.cFileName;
        if (!strcmp(n, ".") || !strcmp(n, ".."))
            continue;
        const char *r = *rel ? ab_fmt(c, "%s/%s", rel, n) : n;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            walk(c, root, r, out);
        else
            add_name(c, out, r);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    if (!d)
        ab_fail(c, "cannot list %s", dir);
    struct dirent *de;
    while ((de = readdir(d))) {
        const char *n = de->d_name;
        if (!strcmp(n, ".") || !strcmp(n, ".."))
            continue;
        const char *r = *rel ? ab_fmt(c, "%s/%s", rel, n) : n;
        struct stat st;
        if (stat(ab_fmt(c, "%s/%s", root, r), &st))
            ab_fail(c, "cannot stat %s", r);
        if (S_ISDIR(st.st_mode))
            walk(c, root, r, out);
        else if (S_ISREG(st.st_mode))
            add_name(c, out, r);
    }
    closedir(d);
#endif
}

/* PurePosixPath order: the parts compared one by one */
static int path_cmp(const void *pa, const void *pb)
{
    const char *a = *(const char *const *)pa, *b = *(const char *const *)pb;
    for (;;) {
        size_t la = strcspn(a, "/"), lb = strcspn(b, "/");
        size_t m = la < lb ? la : lb;
        int r = memcmp(a, b, m);
        if (r)
            return r;
        if (la != lb)
            return la < lb ? -1 : 1;
        if (!a[la] || !b[lb])
            return (a[la] != 0) - (b[lb] != 0);
        a += la + 1;
        b += lb + 1;
    }
}

void ab_a13_record(ab_ctx *c, const char *dir, const char *skip, const char *const *earlier, int nearlier)
{
    names l = {0};
    walk(c, ab_fmt(c, "%s/%s", ab_out_dir(c), dir), "", &l);
    for (int k = 0; k < nearlier; k++) {
        int seen = 0;
        for (int i = 0; i < l.n && !seen; i++)
            seen = !strcmp(l.v[i], earlier[k]);
        if (!seen && ab_out_exists(c, ab_fmt(c, "%s/%s", dir, earlier[k])))
            add_name(c, &l, earlier[k]);
    }
    qsort(l.v, (size_t)l.n, sizeof *l.v, path_cmp);
    ab_json *rec = ab_j_obj(c);
    for (int i = 0; i < l.n; i++) {
        const char *base = strrchr(l.v[i], '/');
        if (!strcmp(base ? base + 1 : l.v[i], skip))      /* p.name != skip */
            continue;
        ab_view f = ab_read_out(c, ab_fmt(c, "%s/%s", dir, l.v[i]));
        ab_j_set(rec, l.v[i], sha(c, f.p, f.n));
    }
    ab_a13_write_json(c, ab_fmt(c, "%s/%s", dir, skip), rec);
}
