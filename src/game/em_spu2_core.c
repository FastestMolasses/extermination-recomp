/* em_spu2_core.c - the SPU2's two-core stage at 48 kHz. See em_spu2_core.h. */
#include "game/em_spu2_core.h"

#include <string.h>

enum {
    MMIX_MSNDL = 1 << 11, MMIX_MSNDR = 1 << 10, MMIX_MSNDEL = 1 << 9, MMIX_MSNDER = 1 << 8,
    MMIX_SINL = 1 << 3, MMIX_SINR = 1 << 2, MMIX_SINEL = 1 << 1, MMIX_SINER = 1 << 0
};

int em_spu2_core_init(EmSpu2Core *core, int16_t *ram)
{
    if (!core || !ram) return -1;
    memset(core, 0, sizeof *core);
    core->ram = ram;
    for (unsigned c = 0; c < 2; ++c)
        if (em_spu2_reverb_init(&core->effect[c], ram, 0x100000, 0, 0)) return -1;
    return 0;
}

int em_spu2_core_effect_mode(EmSpu2Core *core, const EmSpu2Effects *effects, unsigned c,
                             unsigned mode)
{
    if (!core || c >= 2) return -1;
    if (em_spu2_effects_apply(effects, c, mode, &core->effect[c])) return -1;
#ifndef EM_SPU2_MUTATE_CORE1_DIFF   /* test-only: core 1 decoded as core 0 */
    /* Core 1 applies its two DIFF source registers (0x724, 0x728) to the opposite channels
     * from core 0's (0x324, 0x328): the game's LIBSD writes the same words to both cores (a
     * cold boot's event log), yet core 1's effect memory in gameplay matches only with the pair
     * exchanged, and the fork reads them back exchanged (docs/SPU2_OUTPUT.md "Step 4").
     * Measured on the fork; the console's own decode is not known. */
    if (c == 1) {
        EmSpu2ReverbParams *p = &core->effect[1].params;
        const int32_t left = p->diff_read[0];
        p->diff_read[0] = p->diff_read[1];
        p->diff_read[1] = left;
    }
#endif
    return 0;
}

void em_spu2_core_effect_volume(EmSpu2Core *core, unsigned c, uint16_t left, uint16_t right)
{
    if (!core || c >= 2) return;
    core->effect[c].return_volume[0] = (int16_t)left;
    core->effect[c].return_volume[1] = (int16_t)right;
}

void em_spu2_core_step(EmSpu2Core *core, const int32_t dry[2][2], const int32_t wet[2][2],
                       int16_t out[2])
{
    static const uint16_t direct[2] = {MMIX_MSNDL, MMIX_MSNDR}, direct_wet[2] = {MMIX_MSNDEL, MMIX_MSNDER};
    static const uint16_t sin_dry[2] = {MMIX_SINL, MMIX_SINR}, sin_wet[2] = {MMIX_SINEL, MMIX_SINER};
    int16_t external[2] = {0, 0}, result[2] = {0, 0};
    for (unsigned c = 0; c < 2; ++c) {
        const uint16_t mmix = core->mmix[c];
        int16_t send[2];
        int32_t dry_sum[2];
        for (unsigned side = 0; side < 2; ++side) {
            int32_t d = mmix & direct[side] ? dry[c][side] : 0;
            int32_t w = mmix & direct_wet[side] ? wet[c][side] : 0;
            if (c == 1) {   /* core 0 must not set SIN* (MMIX p. 51): only core 1 has an input */
                if (mmix & sin_dry[side]) d += external[side];
                if (mmix & sin_wet[side]) w += external[side];
            }
            send[side] = em_spu2_clamp(w);
            dry_sum[side] = d;
        }
        EmSpu2Reverb *effect = &core->effect[c];
        effect->write_enabled = core->effect_write[c];
#ifdef EM_SPU2_MUTATE_SAME_SAMPLE   /* test-only: the return mixed with its own sample */
        em_spu2_reverb_process_unscaled(effect, send, core->pending[c]);
#endif
        /* EVOL scales the return as it is mixed: a write lands from its own sample */
        for (unsigned side = 0; side < 2; ++side)
            result[side] = em_spu2_apply_gain(
                em_spu2_clamp(dry_sum[side] + em_spu2_reverb_return(effect, side, core->pending[c][side])),
                em_spu2_volume_step(&core->master[c][side]));
#ifndef EM_SPU2_MUTATE_SAME_SAMPLE
        em_spu2_reverb_process_unscaled(effect, send, core->pending[c]);
#endif
        if (c == 0)
            for (unsigned side = 0; side < 2; ++side)
                external[side] = em_spu2_apply_gain(result[side], core->avol[side]);
    }
    out[0] = result[0];
    out[1] = result[1];
}
