/* em_spu2_core.c - the SPU2's two-core stage at 48 kHz. See em_spu2_core.h. */
#include "game/em_spu2_core.h"

#include <string.h>

enum {
    MMIX_MSNDL = 1 << 11, MMIX_MSNDR = 1 << 10, MMIX_MSNDEL = 1 << 9, MMIX_MSNDER = 1 << 8,
    MMIX_MINL = 1 << 7, MMIX_MINR = 1 << 6, MMIX_MINEL = 1 << 5, MMIX_MINER = 1 << 4,
    MMIX_SINL = 1 << 3, MMIX_SINR = 1 << 2, MMIX_SINEL = 1 << 1, MMIX_SINER = 1 << 0
};

int em_spu2_core_init(EmSpu2Core *core, int16_t *ram)
{
    if (!core || !ram) return -1;
    memset(core, 0, sizeof *core);
    core->ram = ram;
    core->core1_diff_exchanged = EM_SPU2_CORE1_DIFF_EXCHANGED;
    for (unsigned c = 0; c < 2; ++c)
        if (em_spu2_reverb_init(&core->effect[c], ram, 0x100000, 0, 0)) return -1;
    return 0;
}

int em_spu2_core_effect_mode(EmSpu2Core *core, const EmSpu2Effects *effects, unsigned c,
                             unsigned mode)
{
    if (!core || c >= 2) return -1;
    if (em_spu2_effects_apply(effects, c, mode, &core->effect[c])) return -1;
    /* Core 1's DIFF source pair (0x724, 0x728): the game writes the same words as core 0's (a
     * cold boot's event log). The fork applies core 1's pair to the opposite channels from core 0
     * (its effect memory matches only so; docs/SPU2_OUTPUT.md "Step 4 on gameplay"); Sony's SPU2
     * Overview does not document these registers. Original decodes as written (b) pending the
     * user's review (LAUNCHER_OPTIONS.md "Core 1's reverb DIFF source pair"); the fork
     * comparisons set core1_diff_exchanged (a). */
    if (c == 1 && core->core1_diff_exchanged) {
        EmSpu2ReverbParams *p = &core->effect[1].params;
        const int32_t left = p->diff_read[0];
        p->diff_read[0] = p->diff_read[1];
        p->diff_read[1] = left;
    }
    return 0;
}

void em_spu2_core_effect_volume(EmSpu2Core *core, unsigned c, uint16_t left, uint16_t right)
{
    if (!core || c >= 2) return;
    core->effect[c].return_volume[0] = (int16_t)left;
    core->effect[c].return_volume[1] = (int16_t)right;
}

void em_spu2_core_master(EmSpu2Core *core, unsigned c, uint16_t left, uint16_t right)
{
    if (!core || c >= 2) return;
    em_spu2_volume_write(&core->master[c][0], left);
    em_spu2_volume_write(&core->master[c][1], right);
}

void em_spu2_core_step(EmSpu2Core *core, const int32_t dry[2][2], const int32_t wet[2][2],
                       int16_t out[2])
{
    em_spu2_core_step_input(core, dry, wet, NULL, out);
}

void em_spu2_core_step_input(EmSpu2Core *core, const int32_t dry[2][2], const int32_t wet[2][2],
                             const int16_t input[2][2], int16_t out[2])
{
    static const uint16_t direct[2] = {MMIX_MSNDL, MMIX_MSNDR}, direct_wet[2] = {MMIX_MSNDEL, MMIX_MSNDER};
    static const uint16_t min_dry[2] = {MMIX_MINL, MMIX_MINR}, min_wet[2] = {MMIX_MINEL, MMIX_MINER};
    static const uint16_t sin_dry[2] = {MMIX_SINL, MMIX_SINR}, sin_wet[2] = {MMIX_SINEL, MMIX_SINER};
    int16_t external[2] = {0, 0}, result[2] = {0, 0};
    for (unsigned c = 0; c < 2; ++c) {
        const uint16_t mmix = core->mmix[c];
        int16_t send[2];
        int32_t dry_sum[2];
        for (unsigned side = 0; side < 2; ++side) {
            int32_t d = mmix & direct[side] ? dry[c][side] : 0;
            int32_t w = mmix & direct_wet[side] ? wet[c][side] : 0;
            if (input) {    /* the sound data input: BVOL x (0x7FFF x the PCM), floored each */
#ifndef EM_SPU2_MUTATE_INPUT_UNITY
                const int16_t in = em_spu2_apply_gain(em_spu2_apply_gain(input[c][side], 0x7FFF),
                                                      core->bvol[c][side]);
#else   /* test-only: the PCM as it is before BVOL */
                const int16_t in = em_spu2_apply_gain(input[c][side], core->bvol[c][side]);
#endif
                if (mmix & min_dry[side]) d += in;
                if (mmix & min_wet[side]) w += in;
            }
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
