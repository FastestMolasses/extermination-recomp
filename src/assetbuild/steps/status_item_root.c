/* item_root (tools/export_item_root.py): scene_snow/panel/item_root.emir (ab_panel's
 * ab_item_root_emir: 0020F170 / 0020F2A0 run for the six selections, their sprites decoded from the
 * GS memory of the ITEM root page state: the first level's world, the BATTERY module 0x21's upload,
 * then the ITEM root module 0x1F's) and its source report item_root_source.json, read back from the
 * file's own records plus the analog trails' float positions. The optional --capture check never
 * runs in the recipe (no "capture_sha256"). */
#include "../ab.h"
#include "../ab_gsworld.h"
#include "../ab_panel.h"
#include "../ab_tex.h"

static ab_json *pair(ab_ctx *c, int64_t a, int64_t b)
{
    ab_json *j = ab_j_arr(c);
    ab_j_push(j, ab_j_int(c, a));
    ab_j_push(j, ab_j_int(c, b));
    return j;
}

void step_item_root(ab_ctx *c)
{
    ab_gsimg world = ab_fl_world(c, 11, 0, 0, 0);
    ab_gsimg battery = ab_fl_page(c, &world, 0x21);
    ab_gsimg page = ab_fl_page(c, &battery, 0x1F);
    ab_residency res;
    ab_residency_init(c, &res, &page);
    ab_buf emir;
    ab_buf_init(&emir, c);
    ab_item_root_emir(c, &res, &emir);
    ab_write_buf(c, "scene_snow/panel/item_root.emir", &emir);

    /* the file's own records: the header, n sprite records, 6 counts, the commands, the text */
    ab_view f = {emir.p, emir.n};
    uint32_t n = ab_u32(c, f, 16), total = ab_u32(c, f, 20), lines = ab_u32(c, f, 32), white = ab_u32(c, f, 40);
    size_t sprites = 48, counts_at = sprites + 24 * (size_t)n, cmds = counts_at + 24,
           text = cmds + 32 * (size_t)total;
    uint64_t *tokens = ab_alloc(c, sizeof(uint64_t) * n);
    for (uint32_t i = 0; i < n; i++)
        tokens[i] = ab_u64(c, f, sprites + 24 * (size_t)i + 16);
    double trails[2 * 64];
    int ntrail = ab_item_root_trails(c, trails, 64), trail = 0;

    ab_json *j = ab_j_obj(c);
    ab_view elf = ab_elf(c);
    ab_j_set(j, "elf_sha256", ab_j_str(c, ab_sha256_hex(c, elf.p, elf.n)));
    ab_j_set(j, "texels", ab_j_str(c, "disc (FirstLevel.world() + pages 0x21, 0x1F)"));
    ab_json *cb = ab_j_arr(c);
    ab_j_push(cb, ab_j_str(c, "0020F170"));
    ab_j_push(cb, ab_j_str(c, "0020F2A0"));
    ab_j_set(j, "callbacks", cb);
    ab_json *counts = ab_j_arr(c);
    for (int s = 0; s < 6; s++)
        ab_j_push(counts, ab_j_int(c, ab_u32(c, f, counts_at + 4 * (size_t)s)));
    ab_j_set(j, "layout_counts", counts);
    ab_j_set(j, "texture_count", ab_j_int(c, (int64_t)n - 1));
    ab_json *layouts = ab_j_arr(c);
    size_t at = cmds;
    for (int s = 0; s < 6; s++) {
        ab_json *l = ab_j_arr(c);
        uint32_t k = ab_u32(c, f, counts_at + 4 * (size_t)s);
        for (uint32_t i = 0; i < k; i++, at += 32) {
            uint32_t v[8];
            for (int w = 0; w < 8; w++)
                v[w] = ab_u32(c, f, at + 4 * (size_t)w);
            ab_json *m = ab_j_obj(c);
            if (v[0] == 0) {
                ab_j_set(m, "kind", ab_j_str(c, "sprite"));
                ab_j_set(m, "mode", ab_j_int(c, v[1]));
                ab_j_set(m, "x", ab_j_int(c, v[3]));
                ab_j_set(m, "y", ab_j_int(c, v[4]));
                ab_j_set(m, "w", ab_j_int(c, v[5]));
                ab_j_set(m, "h", ab_j_int(c, v[6]));
                ab_j_set(m, "rgba", ab_j_int(c, v[7]));
                ab_j_set(m, "tex0", ab_j_uint(c, tokens[v[2]]));
            } else if (v[0] == 1) {
                ab_j_set(m, "kind", ab_j_str(c, "background"));
                ab_j_set(m, "tex0", ab_j_uint(c, tokens[v[2]]));
            } else {
                if (trail == ntrail)
                    ab_fail(c, "item_root: more trail commands than trail positions");
                ab_j_set(m, "kind", ab_j_str(c, "analog_trail"));
                ab_j_set(m, "x", ab_j_num(c, trails[2 * trail]));
                ab_j_set(m, "y", ab_j_num(c, trails[2 * trail + 1]));
                trail++;
            }
            ab_j_push(l, m);
        }
        ab_j_push(layouts, l);
    }
    if (trail != ntrail)
        ab_fail(c, "item_root: %d trail positions for %d trail commands", ntrail, trail);
    ab_j_set(j, "layouts", layouts);
    ab_json *help = ab_j_arr(c);
    at = text;
    for (uint32_t line = 0; line < lines; line++) {
        uint32_t len = ab_u32(c, f, at), nspans = ab_u32(c, f, at + 4);
        ab_json *h = ab_j_obj(c);
        ab_j_set(h, "group", ab_j_int(c, 1));
        ab_j_set(h, "line", ab_j_int(c, line));
        ab_j_set(h, "bytes", ab_j_int(c, (int64_t)len - 1));
        ab_json *spans = ab_j_arr(c);
        for (uint32_t s = 0; s < nspans; s++)
            ab_j_push(spans, pair(c, ab_u32(c, f, at + 8 + 8 * (size_t)s), ab_u32(c, f, at + 12 + 8 * (size_t)s)));
        ab_j_set(h, "spans", spans);
        ab_j_push(help, h);
        at += 8 + 8 * (size_t)nspans + len;
    }
    ab_j_set(j, "help", help);
    ab_json *bounds = ab_j_arr(c);
    ab_j_push(bounds, ab_j_str(c, "hover quantizer0020D930"));
    ab_j_push(bounds, ab_j_str(c, "analog trail0020AC70"));
    ab_j_set(j, "boundaries", bounds);
    ab_json *atlas = ab_j_arr(c);
    for (uint32_t i = 0; i < n; i++) {
        size_t r = sprites + 24 * (size_t)i;
        ab_json *e = ab_j_obj(c);
        ab_j_set(e, "tex0", ab_j_str(c, ab_fmt(c, "0x%llx", (unsigned long long)tokens[i])));
        ab_j_set(e, "xy", pair(c, ab_u32(c, f, r), ab_u32(c, f, r + 4)));
        ab_j_set(e, "wh", pair(c, ab_u32(c, f, r + 8), ab_u32(c, f, r + 12)));
        ab_j_push(atlas, e);
    }
    if (white != n - 1 || tokens[white] != 0)
        ab_fail(c, "item_root: the white carrier is not the last atlas entry");
    ab_j_set(j, "atlas", atlas);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, j, 2, 0);
    ab_put_u8(&b, '\n');
    ab_write_buf(c, "scene_snow/panel/item_root_source.json", &b);
}
