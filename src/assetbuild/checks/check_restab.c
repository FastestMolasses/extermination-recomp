/* check:restab - the native resource table for the New Game load of every area/sub and for every
 * pinned cursor of tools/disc_cursors.json, written as checks/restab.json for
 * tools/assetbuild/check_foundations.py to compare with the Python ResourceTable. */
#include "../ab.h"
#include "../ab_restab.h"

static void add(ab_ctx *c, ab_json *out, const char *key, int area, int sub, int64_t cursor)
{
    ab_restab t;
    ab_restab_build(c, &t, area, sub, cursor);
    ab_json *w = ab_j_arr(c);
    for (int i = 0; i < AB_RT_WORDS; i++)
        ab_j_push(w, ab_j_uint(c, t.words[i]));
    ab_json *r = ab_j_obj(c);
    ab_j_set(r, "words", w);
    ab_j_set(r, "new_game_73c", ab_j_uint(c, t.new_game_73c));
    ab_json *loads = ab_j_arr(c);
    for (int k = 0; k < t.nloads; k++) {
        ab_json *l = ab_j_arr(c);
        ab_j_push(l, ab_j_int(c, t.loads[k].sector));
        ab_j_push(l, ab_j_uint(c, t.loads[k].base));
        ab_j_push(l, ab_j_uint(c, t.loads[k].size));
        ab_j_push(loads, l);
    }
    ab_j_set(r, "loads", loads);
    ab_j_set(out, key, r);
}

void check_restab(ab_ctx *c)
{
    ab_json *out = ab_j_obj(c);
    for (int area = 0; area < 0x17; area++) {
        ab_view raw = ab_index_descriptor(c, area + 4);
        uint32_t nested = ab_rd_u32(raw.p + 0x18);
        if (!nested && !ab_rd_u16(raw.p + 0x0C))
            continue;
        for (uint32_t sub = 0; sub < (nested ? nested : 1); sub++)
            add(c, out, ab_fmt(c, "%02d.%u", area, sub), area, (int)sub, -1);
    }
    ab_json *cur = ab_j_get(ab_data_json(c, "tools/disc_cursors.json"), "areas");
    for (size_t i = 0; i < ab_j_len(cur); i++) {
        const char *key = ab_j_key(cur, i);
        ab_json *prof = ab_j_at(cur, i);
        int area = atoi(key), sub = atoi(strchr(key, '.') + 1);
        for (size_t k = 0; k < ab_j_len(prof); k++) {
            const char *pname = ab_j_key(prof, k);
            ab_json *pv = ab_j_at(prof, k);
            if (!strcmp(pname, "default"))
                continue;
            int64_t cursor = strtoll(ab_j_as_str(ab_j_get(pv, "cursor73c")), NULL, 16);
            add(c, out, ab_fmt(c, "%s/%s", key, pname), area, sub, cursor);
        }
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, out, -1, 1);
    ab_write_buf(c, "checks/restab.json", &b);
}
