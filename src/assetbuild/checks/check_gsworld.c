/* check:gsworld - the GS memory after a New Game into each area/sub (FirstLevel.world), and the
 * first level with each status page module open then closed, as SHA-256 of the 4 MB and of the
 * covered-block bitmap, written as checks/gsworld.json (tools/assetbuild/check_foundations.py). */
#include "../ab.h"
#include "../ab_gsworld.h"

static void add(ab_ctx *c, ab_json *out, const char *key, const ab_gsimg *g)
{
    ab_json *r = ab_j_arr(c);
    ab_j_push(r, ab_j_str(c, ab_sha256_hex(c, g->lm, AB_GS_LOCALMEM)));
    ab_j_push(r, ab_j_str(c, ab_sha256_hex(c, g->covered, AB_GS_BLOCKS)));
    ab_j_set(out, key, r);
}

void check_gsworld(ab_ctx *c)
{
    ab_json *out = ab_j_obj(c);
    static const int cases[][4] = {   /* area, sub, mode, costume */
        { 11, 0, 0, 0 }, { 11, 0, 1, 2 }, { 0, 0, 0, 0 }, { 0, 2, 0, 1 }, { 1, 1, 0, 0 }, { 4, 0, 2, 0 },
        { 13, 0, 0, 0 }, { 19, 1, 0, 0 }, { 21, 0, 0, 0 },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        ab_gsimg g = ab_fl_world(c, cases[i][0], cases[i][1], cases[i][2], cases[i][3]);
        add(c, out, ab_fmt(c, "world %d.%d mode %d costume %d", cases[i][0], cases[i][1], cases[i][2], cases[i][3]), &g);
    }
    ab_gsimg w = ab_fl_world(c, 11, 0, 0, 0);
    static const int pages[] = { 0x1D, 0x1E, 0x20 };
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; i++) {
        ab_gsimg p = ab_fl_page(c, &w, pages[i]);
        add(c, out, ab_fmt(c, "page 0x%x", pages[i]), &p);
        ab_gsimg q = ab_fl_page_close(c, &p, 0, 0);
        add(c, out, ab_fmt(c, "page 0x%x closed", pages[i]), &q);
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, out, -1, 1);
    ab_write_buf(c, "checks/gsworld.json", &b);
}
