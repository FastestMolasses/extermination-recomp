#ifndef EM_SPU2_CORE_H
#define EM_SPU2_CORE_H

#include <stdint.h>

#include "game/em_spu2_dsp.h"
#include "game/em_spu2_effects.h"
#include "game/em_spu2_reverb.h"

/*
 * The SPU2's two-core stage at 48 kHz (docs/SPU2_OUTPUT.md "Step 4: the core stage";
 * FINISH_LINE.md section 33): what turns the voices' dry and wet sums into the output.
 * Sources: Sony's SPU2 Overview v6.0 (1.1.1 p. 10, 2.4 p. 32, 2.5 pp. 33-34, 2.6 p. 35, MMIX
 * p. 51) for the routing; the order, the floors and the one-sample effect latency measured
 * on the fork's tap over an isolated original voice (make test-spu2-effect-output, which runs
 * this stage):
 *   core c: dry = MSND x voices' dry sum + SIN x external input;
 *           wet = MSNDE x voices' wet sum + SINE x external input;
 *           out = master x clamp(dry + the effect return of the previous sample);
 *           the effect (em_spu2_reverb_process_unscaled) takes clamp(wet), and its return
 *           is mixed with the next sample's dry, scaled by EVOL as it is mixed.
 *   core 1's external input = AVOL x core 0's out (the same sample); the output is core 1's.
 * The sound data input (em_spu2_core_step_input): core 1's, the movies' PCM as the sound
 * driver's records mixed it (the 0x7FFF the fork's tap shows before BVOL is those records'
 * volume: docs/IOP_STREAM.md "The PCM input path"; the E900 movie's capture,
 * docs/SPU2_OUTPUT.md "The startup and movie routing"): input x BVOL, floored, routed by MMIX's
 * MIN / MINE bits like the voices. Gameplay writes BVOL 0 and plays no input. Owned by one thread; no allocation
 * after init.
 */
/* The default decode of core 1's DIFF source pair: 0 = as the game writes it, like core 0 (b,
 * the Original default pending the user's review, LAUNCHER_OPTIONS.md "Core 1's reverb DIFF
 * source pair"); 1 = exchanged as the fork decodes it (a, the comparisons). One line. */
#define EM_SPU2_CORE1_DIFF_EXCHANGED 0

typedef struct {
    EmSpu2Reverb effect[2];
    int16_t *ram;                  /* 2 MiB SPU2 local memory image: the effect work areas */
    uint16_t mmix[2];              /* MMIX word per core (bits: MMIX p. 51) */
    int effect_write[2];           /* ATTR bit 7 (effect area write enable) per core */
    EmSpu2Volume master[2][2];     /* MVOLL / MVOLR per core */
    int16_t avol[2];               /* core 1's external input volume (AVOLL / AVOLR), Q15 */
    int16_t bvol[2][2];            /* each core's sound data input volume (BVOLL / BVOLR), Q15 */
    int core1_diff_exchanged;      /* 1: core 1's DIFF source pair as the fork decodes it (a);
                                    * 0: as written, like core 0 (b). Read by effect_mode. */
    int16_t pending[2][2];         /* each core's effect return before EVOL (upsampled), mixed with
                                    * the next sample at that sample's EVOL */
} EmSpu2Core;

/* Zeroes the stage (masters 0, effects off, MMIX 0) over `ram` (0x100000 int16, caller-owned,
 * not cleared). Returns -1 for NULL. */
int em_spu2_core_init(EmSpu2Core *core, int16_t *ram);
/* The effect mode (its work area and settings, tools/export_spu2_effects.py) of one core;
 * keeps the area's memory and the reverb's histories. Returns -1 if invalid. */
int em_spu2_core_effect_mode(EmSpu2Core *core, const EmSpu2Effects *effects, unsigned c,
                             unsigned mode);
/* The effect return volume (EVOLL / EVOLR, the 0x16 command's words) of one core. */
void em_spu2_core_effect_volume(EmSpu2Core *core, unsigned c, uint16_t left, uint16_t right);
/* The master volume words (MVOLL / MVOLR) of one core, from the next frame on (a write lands
 * from its own sample). */
void em_spu2_core_master(EmSpu2Core *core, unsigned c, uint16_t left, uint16_t right);
/* One 48 kHz frame: dry[c][side] and wet[c][side] are core c's voices' sums (unclamped);
 * out is the final output (core 1's). No sound data input. */
void em_spu2_core_step(EmSpu2Core *core, const int32_t dry[2][2], const int32_t wet[2][2],
                       int16_t out[2]);
/* The same with input[c][side], core c's sound data input sample (as the Auto DMA delivers it,
 * before BVOL); NULL for none. */
void em_spu2_core_step_input(EmSpu2Core *core, const int32_t dry[2][2], const int32_t wet[2][2],
                             const int16_t input[2][2], int16_t out[2]);

#endif
