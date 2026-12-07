/* check:level - every area export profile's disc-built load image (ab_level.c): the pinned
 * D_0028A73C, SHA-256 of the 32 MB EE RAM (tools/disc_capture.DiscCapture's ram) and the load
 * map rows (address, extract file, file offset, size, label), written as checks/level.json
 * (tools/assetbuild/check_foundations.py runs the profiles' own build_load_map). */
#include "../ab.h"
#include "../ab_level.h"

void check_level(ab_ctx *c)
{
    static const char *const names[] = {"00", "01", "02", "03", "07", "08", "04", "06", "13", "13x", "15", "19",
                                        "19x", "19s1", "22", "03x", "04x", "00s2", "06s1", "01s1", "02s2", "14",
                                        "17", "16", "20", "21", "18"};
    ab_json *out = ab_j_obj(c);
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        const int *subs;
        int n = ab_level_subs(names[i], &subs);
        for (int k = 0; k < n; k++) {
            ab_level lv;
            ab_level_open(c, &lv, names[i], subs[k]);
            ab_json *o = ab_j_obj(c), *rows = ab_j_arr(c);
            ab_j_set(o, "cursor", ab_j_str(c, ab_fmt(c, "0x%x", lv.cursor)));
            ab_j_set(o, "ram", ab_j_str(c, ab_sha256_hex(c, lv.ram, 0x2000000)));
            for (int r = 0; r < lv.nrows; r++) {
                ab_json *x = ab_j_arr(c);
                ab_j_push(x, ab_j_int(c, lv.rows[r].addr));
                ab_j_push(x, ab_j_str(c, lv.rows[r].file));
                ab_j_push(x, ab_j_int(c, lv.rows[r].foff));
                ab_j_push(x, ab_j_int(c, lv.rows[r].size));
                ab_j_push(x, ab_j_str(c, lv.rows[r].label));
                ab_j_push(rows, x);
            }
            ab_j_set(o, "rows", rows);
            ab_j_set(out, ab_fmt(c, "%s.%d", names[i], subs[k]), o);
        }
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, out, -1, 1);
    ab_write_buf(c, "checks/level.json", &b);
}
