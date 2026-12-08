/* em_spu2_live.c — the SPU2 core stage in the live output. See em_spu2_live.h. */
#include "game/em_spu2_live.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "em_settings.h"
#include "game/em_sfx.h"
#include "game/em_spu2_core.h"
#include "game/em_spu2_effects.h"
#include "game/em_startup_audio.h"
#include "game/em_stream_live.h"

#define SPU2_EFFECTS "assets/spu2/effects.emrv"

enum { CHUNK = 256, CHANGES = 32 };

/* Host output (em_spu2_live_host_state): the stage, the SPU2 local memory it keeps the effect
 * work areas in, and whether it runs. */
static struct {
    EmSpu2Core core;
    _Atomic int ready;
    int16_t ram[0x100000];
} L;

const void *em_spu2_live_host_state(size_t *size)
{
    *size = sizeof L;
    return &L;
}

int em_spu2_live_init(void)
{
    if (atomic_load_explicit(&L.ready, memory_order_acquire)) return 0;
    if (em_settings()->sound_dry_mix) return -1;
    if (em_spu2_core_init(&L.core, L.ram)) return -1;
    static EmSpu2Effects effects;
    const int have = em_spu2_effects_load(&effects, SPU2_EFFECTS) == 0;
    if (!have)
        fprintf(stderr, "spu2 stage: %s missing or invalid: the effects (reverb) are off\n", SPU2_EFFECTS);
    /* BVOL starts at 0 and MMIX at the movie wrapper's 0xFFCC: from then on both follow the
     * driver's writes (commands 0x46 / 0x47 and 0x4E, in the change stream below). */
    for (unsigned c = 0; c < 2; ++c) {
        L.core.mmix[c] = 0xFFCC;
        L.core.effect_write[c] = have && em_spu2_core_effect_mode(&L.core, &effects, c, 4) == 0;
        L.core.avol[c] = 0x7FFF;
        L.core.bvol[1][c] = 0;
        em_spu2_core_master(&L.core, c, 0x3FFF, 0x3FFF);
    }
    atomic_store_explicit(&L.ready, 1, memory_order_release);
    return 0;
}

int em_spu2_live_active(int device_rate)
{
    return device_rate == 48000 && atomic_load_explicit(&L.ready, memory_order_acquire);
}

/* A register write from the IOP: EVOL (0x16, 0x15's depths), MVOL (0x28), BVOL (0x46 / 0x47)
 * or MMIX (0x4E). */
static void apply_change(const EmIopEvolChange *c)
{
    switch (c->kind) {
    case EM_IOP_CHANGE_MASTER:
        em_spu2_core_master(&L.core, c->core, c->left, c->right);
        break;
    case EM_IOP_CHANGE_BVOL:
        L.core.bvol[c->core & 1][0] = (int16_t)c->left;
        L.core.bvol[c->core & 1][1] = (int16_t)c->right;
        break;
    case EM_IOP_CHANGE_MMIX:
        L.core.mmix[c->core & 1] = c->left;
        break;
    default:
        em_spu2_core_effect_volume(&L.core, c->core, c->left, c->right);
        break;
    }
}

void em_spu2_live_render(float *out, int frames, int device_rate)
{
    static int32_t bus[CHUNK][2][2][2];
    static int16_t input[CHUNK][2];
    EmIopEvolChange changes[CHANGES];
    for (int done = 0; done < frames;) {
        const int n = frames - done < CHUNK ? frames - done : CHUNK;
        memset(bus, 0, sizeof bus[0] * (size_t)n);
        memset(input, 0, sizeof input[0] * (size_t)n);
        em_sfx_mix_bus(bus, n, device_rate);
        em_startup_audio_mix_bus(bus, n, device_rate);
        const int k = em_stream_live_mix_bus(bus, input, n, device_rate, changes, CHANGES);
        int next = 0;
        for (int f = 0; f < n; ++f) {
            for (; next < k && changes[next].frame <= (uint64_t)f; ++next)
                apply_change(&changes[next]);
            int32_t dry[2][2], wet[2][2];
            for (unsigned c = 0; c < 2; ++c)
                for (unsigned side = 0; side < 2; ++side) {
                    dry[c][side] = bus[f][c][0][side];
                    wet[c][side] = bus[f][c][1][side];
                }
            const int16_t in[2][2] = {{0, 0}, {input[f][0], input[f][1]}};
            int16_t o[2];
            em_spu2_core_step_input(&L.core, (const int32_t (*)[2])dry, (const int32_t (*)[2])wet, in, o);
            out[2 * (done + f)] = (float)o[0] / 32768.0f;
            out[2 * (done + f) + 1] = (float)o[1] / 32768.0f;
        }
        for (; next < k; ++next)
            apply_change(&changes[next]);
        done += n;
    }
}
