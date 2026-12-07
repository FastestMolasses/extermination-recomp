/* areaNN_shadow_receivers (the port's tools/export_area01_shadow_receivers.py and its wrappers
 * export_area00/02/04_shadow_receivers.py, the disc-only path): the static bank's EMSR as
 * level_shadow_receivers makes it (ab_shadow_emsr in level_shadows.c), written at the assets/ root
 * with the older report (no profile, SHA or capture paths; the wrappers add area, sub and the
 * reference mode, "fork" by default). */
#include "../ab.h"

void ab_shadow_emsr(ab_ctx *c, const char *profile, int sub, ab_buf *out, uint32_t *table_out, uint32_t *nobj_out,
                    uint32_t *blocks_out, size_t *words_out);

static void area_shadow(ab_ctx *c, const char *profile, int sub, const char *stem, int wrapped)
{
    ab_buf b;
    uint32_t table, nobj, blocks;
    size_t words;
    ab_shadow_emsr(c, profile, sub, &b, &table, &nobj, &blocks, &words);
    ab_write_buf(c, ab_fmt(c, "%s.emsr", stem), &b);
    ab_json *r = ab_j_obj(c);
    ab_j_set(r, "captures", ab_j_int(c, 0));
    ab_j_set(r, "table", ab_j_str(c, ab_fmt(c, "0x%x", table)));
    ab_j_set(r, "objects", ab_j_int(c, nobj));
    ab_j_set(r, "blocks", ab_j_int(c, blocks));
    ab_j_set(r, "grid_words", ab_j_int(c, (int64_t)words));
    ab_j_set(r, "box_models", ab_j_int(c, 2));
    ab_j_set(r, "compared_bytes", ab_j_int(c, 0));
    ab_j_set(r, "bytes", ab_j_int(c, (int64_t)b.n));
    if (wrapped) {
        ab_j_set(r, "area", ab_j_int(c, profile[0] == '0' ? profile[1] - '0' : 10 * (profile[0] - '0') + profile[1] - '0'));
        ab_j_set(r, "sub", ab_j_int(c, sub));
        ab_j_set(r, "reference", ab_j_str(c, "fork"));
    }
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, r, 2, 0);
    ab_puts(&j, "\n");
    ab_write_buf(c, ab_fmt(c, "%s.json", stem), &j);
}

void step_area01_shadow_receivers(ab_ctx *c) { area_shadow(c, "01", 0, "area01_shadow_receivers", 0); }

void step_area00_shadow_receivers(ab_ctx *c)
{
    area_shadow(c, "00", 0, "area00_sub0_shadow_receivers", 1);
    area_shadow(c, "00", 1, "area00_sub1_shadow_receivers", 1);
}

void step_area02_shadow_receivers(ab_ctx *c)
{
    area_shadow(c, "02", 0, "area02_sub0_shadow_receivers", 1);
    area_shadow(c, "02", 1, "area02_sub1_shadow_receivers", 1);
}

void step_area04_shadow_receivers(ab_ctx *c) { area_shadow(c, "04", 0, "area04_sub0_shadow_receivers", 1); }
