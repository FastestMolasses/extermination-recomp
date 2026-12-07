/* gs_memory (tools/export_gs_memory.py): the library sheet the boot uploads (001FF1E0(0x1B)) and
 * 001AD1A0's slot 0x35 upload over it, as EMGM: "EMGM", version 1, run count, 0, then per run of
 * covered GS blocks its first block, count and bytes. */
#include "../ab.h"
#include "../ab_gsworld.h"

void step_gs_memory(ab_ctx *c)
{
    ab_gsimg g = ab_gs_new(c);
    ab_fl_library(c, &g);
    ab_fl_library_slot(c, &g);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMGM", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, 0);
    ab_put_u32(&b, 0);
    uint32_t runs = 0;
    for (uint32_t blk = 0; blk < AB_GS_BLOCKS;) {
        if (!g.covered[blk]) {
            blk++;
            continue;
        }
        uint32_t n = 1;
        while (blk + n < AB_GS_BLOCKS && g.covered[blk + n])
            n++;
        ab_put_u32(&b, blk);
        ab_put_u32(&b, n);
        ab_put(&b, g.lm + (size_t)blk * 256, (size_t)n * 256);
        runs++;
        blk += n;
    }
    ab_set_u32(&b, 8, runs);
    ab_write_buf(c, "gs_library.emgm", &b);
}
