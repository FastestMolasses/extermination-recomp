#ifndef EM_SPU2_VOICE_H
#define EM_SPU2_VOICE_H

#include <stdint.h>

#include "game/em_spu2_dsp.h"

/* One SPU2 voice playing ADPCM from an SPU2 local memory image, at 48 kHz.
 * Measured against the fork's audio tap over an isolated original voice
 * (docs/SPU2_OUTPUT.md "Voice path"; tools/test_spu2_voice_reference.py):
 *   - the ADPCM prediction rounds: (s1 * f0 + s2 * f1 + 32) >> 6
 *     (the port's exporters and em_iop_stream truncate; 187 of 1,900 samples
 *     differ that way);
 *   - output n interpolates the decoded samples i..i+3, i = counter >> 12, with
 *     em_spu2_gaussian (the counter starts at 0 at key-on and advances by the
 *     pitch after each sample);
 *   - the envelope level used for output n is the level after n steps.
 * Not measured: the non-loop end's exact sample (the driver's ENVX snapshots
 * bound it; this model ends the voice when i + 3 passes the end block's last
 * sample), loops, shift values above 12 and filters above 4 (kept as the
 * port's decoder treats them), pitch above 0x3FFF. */

int em_spu2_adpcm_block(const uint8_t block[16], int32_t history[2], int16_t out[28]);

typedef struct {
    const uint8_t *ram;     /* the SPU2 local memory, 2 MiB                   */
    uint32_t ram_bytes;
    uint32_t ssa, block;    /* byte addresses: start, block decoded last      */
    uint32_t loop;          /* loop start block (flag bit 2), byte address    */
    int32_t history[2];
    int16_t window[4 + 28]; /* decoded samples from `base` on                 */
    uint64_t base, decoded; /* sample index of window[0]; samples decoded     */
    uint64_t counter;       /* 4.12 position since key-on                     */
    uint16_t pitch;
    uint8_t flags, on;
    EmSpu2Adsr adsr;
    EmSpu2Volume volume[2];
} EmSpu2Voice;

void em_spu2_voice_key_on(EmSpu2Voice *v, const uint8_t *ram, uint32_t ram_bytes, uint32_t ssa,
                          uint16_t pitch, uint16_t adsr1, uint16_t adsr2);
/* One 48 kHz sample: the post-envelope mono sample (returned) and the two
 * post-volume sides (out[2]); 0 once the voice is off. */
int16_t em_spu2_voice_step(EmSpu2Voice *v, int16_t out[2]);

#endif
