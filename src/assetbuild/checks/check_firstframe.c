/* check:firstframe - AREA11's first world frame on the native EE interpreter, as SHA-256 of the
 * EE RAM and scratchpad, the actor list, the freed nodes and every DMA kick, written as
 * checks/firstframe.json (tools/assetbuild/check_foundations.py compares export_disc_state). */
#include "../ab.h"
#include "../ab_discstate.h"

void check_firstframe(ab_ctx *c)
{
    ab_discstate s;
    ab_first_frame(c, &s);
    static const char *const ch[3] = { "VIF0", "VIF1", "GIF" };
    ab_json *out = ab_j_obj(c);
    ab_j_set(out, "mem_sha256", ab_j_str(c, ab_sha256_hex(c, s.mem, EE_RAM)));
    ab_j_set(out, "spad_sha256", ab_j_str(c, ab_sha256_hex(c, s.spad, EE_SPAD)));
    ab_json *n = ab_j_arr(c), *f = ab_j_arr(c), *k = ab_j_arr(c);
    for (int i = 0; i < s.nnodes; i++)
        ab_j_push(n, ab_j_uint(c, s.nodes[i]));
    for (int i = 0; i < s.nfreed; i++)
        ab_j_push(f, ab_j_uint(c, s.freed[i]));
    for (size_t i = 0; i < s.nkicks; i++) {
        ab_json *r = ab_j_arr(c);
        ab_j_push(r, ab_j_str(c, ch[s.kicks[i].channel]));
        ab_j_push(r, ab_j_uint(c, s.kicks[i].chcr));
        ab_j_push(r, ab_j_uint(c, s.kicks[i].madr));
        ab_j_push(r, ab_j_uint(c, s.kicks[i].qwc));
        ab_j_push(r, ab_j_uint(c, s.kicks[i].tadr));
        ab_j_push(k, r);
    }
    ab_j_set(out, "nodes", n);
    ab_j_set(out, "freed", f);
    ab_j_set(out, "kicks", k);
    ab_j_set(out, "flame_held", ab_j_int(c, s.flame_held));
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, out, -1, 1);
    ab_write_buf(c, "checks/firstframe.json", &b);
}
