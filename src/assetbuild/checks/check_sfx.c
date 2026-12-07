/* check:sfx - the disc rule's container and bank binding (ab_sfx.h) for every area/sub of the
 * disc's INDEX.IDX, not only the scopes the recipe binds, written as checks/sfx.json for
 * tools/assetbuild/check_foundations.py to compare with tools/sfx_disc_rule.py: per case either
 * "error" or the container's chunk, size and SHA-256, its banks, and the rule's slots. */
#include "../ab.h"
#include "../ab_sfx.h"
#include "../ab_restab.h"

void check_sfx(ab_ctx *c)
{
    ab_sfx_cont *global = ab_sfx_extract_cont(c, AB_SFX_GLOBAL_CONTAINER);
    ab_json *out = ab_j_obj(c);
    for (int area = 0; area < 0x17; area++) {
        uint32_t nested = ab_rd_u32(ab_index_descriptor(c, area + 4).p + 0x18);
        for (uint32_t sub = 0; sub < (nested ? nested : 1); sub++) {
            ab_json *r = ab_j_obj(c);
            ab_j_set(out, ab_fmt(c, "%d.%u", area, sub), r);
            ab_sfx_block b;
            if (ab_sfx_block_try(c, area, (int)sub, &b)) {
                ab_j_set(r, "error", ab_j_bool(c, 1));
                continue;
            }
            ab_j_set(r, "chunk", ab_j_str(c, b.chunk));
            ab_j_set(r, "bytes", ab_j_int(c, (int64_t)b.data.n));
            ab_j_set(r, "sha256", ab_j_str(c, ab_sha256_hex(c, b.data.p, b.data.n)));
            ab_json *banks = ab_j_arr(c);
            for (int k = 0; k < b.parsed.nbanks; k++) {
                ab_json *row = ab_j_arr(c);
                ab_j_push(row, ab_j_int(c, b.parsed.banks[k].hd));
                ab_j_push(row, ab_j_int(c, b.parsed.banks[k].type));
                ab_j_push(row, ab_j_int(c, b.parsed.banks[k].body_base));
                ab_j_push(row, ab_j_int(c, b.parsed.banks[k].body_size));
                ab_j_push(banks, row);
            }
            ab_j_set(r, "banks", banks);
            ab_sfx_scope s;
            memset(&s, 0, sizeof s);
            ab_sfx_rule_bind(c, &s, global, ab_sfx_cont_of(c, "area", b.data));
            ab_json *slots = ab_j_obj(c);
            for (int g = 0; g < AB_SFX_GROUPS; g++)
                for (int i = 0; i < s.ngroup[g]; i++)
                    ab_j_set(slots, ab_fmt(c, "%d.%d", g, i),
                             ab_j_str(c, ab_fmt(c, "%s#%d", s.groups[g][i].cont == global ? "global" : "area",
                                                s.groups[g][i].row)));
            ab_j_set(r, "slots", slots);
        }
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, out, -1, 1);
    ab_write_buf(c, "checks/sfx.json", &b);
}
