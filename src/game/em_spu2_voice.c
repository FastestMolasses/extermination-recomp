#include "game/em_spu2_voice.h"

#include <string.h>

/* ADPCM prediction filters: PSX-SPX "SPU ADPCM Samples" (public). */
static const int32_t filters[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};

int em_spu2_adpcm_block(const uint8_t block[16], int32_t history[2], int16_t out[28])
{
    int shift = block[0] & 15, filter = block[0] >> 4;
    if (filter > 4) filter = 0;    /* unmeasured: the port decoder's rule */
    if (shift > 12) shift = 12;    /* unmeasured: the port decoder's rule */
    for (int i = 0; i < 28; ++i) {
        int nibble = (block[2 + (i >> 1)] >> ((i & 1) * 4)) & 15;
        if (nibble > 7) nibble -= 16;
        /* measured: the prediction rounds (+32) before the shift by 6 */
#ifndef EM_SPU2_MUTATE_ADPCM_ROUND
        const int32_t round = 32;
#else
        const int32_t round = 0;   /* test-only: the port exporters' truncation */
#endif
        int32_t x = nibble * (1 << (12 - shift)) +
                    ((history[0] * filters[filter][0] + history[1] * filters[filter][1] + round) >> 6);
        x = em_spu2_clamp(x);
        history[1] = history[0];
        history[0] = x;
        out[i] = (int16_t)x;
    }
    return block[1];
}

static int decode_next(EmSpu2Voice *v)
{
    /* The block after the one decoded last: an end block (flag bit 0)
     * repeats from the loop start when bit 1 is set, else the voice ends. */
    uint32_t next = v->block + 16;
    if (v->decoded) {
        if (v->flags & 1) {
            if (!(v->flags & 2)) return 0;
            next = v->loop;
        }
    } else {
        next = v->ssa;
    }
    if (next + 16 > v->ram_bytes) return 0;
    int16_t pcm[28];
    v->block = next;
    v->flags = (uint8_t)em_spu2_adpcm_block(v->ram + next, v->history, pcm);
    if (v->flags & 4) v->loop = next;
    /* keep the last four samples before this block, then the block */
    const uint64_t keep = v->decoded - v->base;
    if (keep > 4) {
        memmove(v->window, v->window + (keep - 4), 4 * sizeof v->window[0]);
        v->base += keep - 4;
    }
    memcpy(v->window + (v->decoded - v->base), pcm, sizeof pcm);
    v->decoded += 28;
    return 1;
}

void em_spu2_voice_key_on(EmSpu2Voice *v, const uint8_t *ram, uint32_t ram_bytes, uint32_t ssa,
                          uint16_t pitch, uint16_t adsr1, uint16_t adsr2)
{
    EmSpu2Volume volume[2];
    memcpy(volume, v->volume, sizeof volume);
    memset(v, 0, sizeof *v);
    memcpy(v->volume, volume, sizeof volume);
    v->ram = ram;
    v->ram_bytes = ram_bytes;
    v->ssa = v->loop = ssa & ~15u;
    v->pitch = pitch > 0x3FFF ? 0x3FFF : pitch;
    v->on = 1;
    em_spu2_adsr_key_on(&v->adsr, adsr1, adsr2);
}

int16_t em_spu2_voice_step(EmSpu2Voice *v, int16_t out[2])
{
    const int16_t gain[2] = {em_spu2_volume_step(&v->volume[0]),
                             em_spu2_volume_step(&v->volume[1])};
    out[0] = out[1] = 0;
    if (!v->on) return 0;
    const uint64_t i = v->counter >> 12;
    while (v->decoded < i + 4)
        if (!decode_next(v)) {
            v->on = 0;
            v->adsr.level = 0;
            v->adsr.phase = EM_SPU2_ADSR_OFF;
            return 0;
        }
    int16_t history[4];
#ifndef EM_SPU2_MUTATE_WINDOW
    for (unsigned k = 0; k < 4; ++k) history[k] = v->window[i + k - v->base];
#else
    /* test-only: the window one sample earlier (i-1..i+2) */
    for (unsigned k = 0; k < 4; ++k)
        history[k] = i + k >= 1 + v->base ? v->window[i + k - 1 - v->base] : 0;
#endif
    const int16_t sample = em_spu2_apply_gain(em_spu2_gaussian(history, (uint16_t)(v->counter & 0xFFF)),
                                              (int16_t)v->adsr.level);
    out[0] = em_spu2_apply_gain(sample, gain[0]);
    out[1] = em_spu2_apply_gain(sample, gain[1]);
    em_spu2_adsr_step(&v->adsr);
    if (v->adsr.phase == EM_SPU2_ADSR_OFF) v->on = 0;
    v->counter += v->pitch;
    return sample;
}
