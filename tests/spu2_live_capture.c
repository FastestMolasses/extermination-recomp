/* The LIVE SFX path against the ORIGINAL's mixed output (tools/test_spu2_voice_reference.py
 * "live", docs/SPU2_OUTPUT.md "Voice path").
 *
 * Arguments: a file of the sample's PCM16 as the SFX registry exporter decodes it
 * (tools/export_sfx_registry.py sample_pcm, from the capture's SPU2 memory), the fork's audio tap
 * (tap.wav), the first and last tap sample to try as the key-on sample, the number of samples to
 * compare, then pitch, ADSR1, ADSR2, VOLL, VOLR and how many voices play it together.
 *
 * The voices are keyed in the port's own SFX driver (em_sfx_driver_apply: KON) and rendered by
 * em_sfx_driver_render, the Original output's renderer, at 48 kHz; its float output is turned
 * back into the integer bus it sums (each voice contributes multiples of 1/32768). The bus then
 * goes through the core chain of tests/spu2_voice_capture.c (core 0 master, core 1 AVOL, core 1
 * master, each a floored Q15 product, with the tap's level before the key-on added first): that
 * chain is not in the live output yet (FINISH_LINE.md section 33 step 4). Prints, for the best
 * key-on sample, the samples of either side that differ. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/em_sfx_bank.h"
#include "game/em_spu2_gauss.h"

static void *slurp(const char *path, long *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot read %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    fseek(f, 0, SEEK_SET);
    void *data = malloc((size_t)*size);
    if (!data || fread(data, 1, (size_t)*size, f) != (size_t)*size) exit(2);
    fclose(f);
    return data;
}

int main(int argc, char **argv)
{
    if (argc != 12) {
        fprintf(stderr, "usage: pcm tap first last count pitch adsr1 adsr2 voll volr voices\n");
        return 2;
    }
    long pcm_size, wav_size;
    int16_t *pcm = slurp(argv[1], &pcm_size);
    const uint8_t *wav = slurp(argv[2], &wav_size);
    if (pcm_size < 2 || wav_size < 44 || memcmp(wav + 36, "data", 4)) return 2;
    const int16_t *tap = (const int16_t *)(wav + 44);
    const long frames = (wav_size - 44) / 4;
    const long first = atol(argv[3]), last = atol(argv[4]), count = atol(argv[5]);
    const uint16_t pitch = (uint16_t)strtoul(argv[6], NULL, 0);
    const uint16_t adsr1 = (uint16_t)strtoul(argv[7], NULL, 0), adsr2 = (uint16_t)strtoul(argv[8], NULL, 0);
    const uint16_t vol[2] = {(uint16_t)strtoul(argv[9], NULL, 0), (uint16_t)strtoul(argv[10], NULL, 0)};
    const int voices = atoi(argv[11]);
    if (first < 1 || last + count >= frames || voices < 1 || voices > 24 || count > 8192) return 2;
    EmSfxSample sample = {.frames = (uint32_t)(pcm_size / 2), .loop_start = 0xFFFFFFFFu /* em_sfx_bank.c EMSR_NO_LOOP */, .pcm = pcm};
    static EmSfxRegistry registry;
    static EmSfxDriver driver;
    static float out[2 * 8192];
    const int16_t master = em_spu2_sat16((0x3FFF) * 2), avol = 0x7FFF;
    long best = -1, best_k0 = 0, best_first_diff = -1;
    for (long k0 = first; k0 <= last; ++k0) {
        const int16_t base[2] = {tap[2 * (k0 - 1)], tap[2 * (k0 - 1) + 1]};
        int constant = 1;
        for (long s = k0 - 200; s < k0 && s >= 0; ++s)
            constant &= tap[2 * s] == base[0] && tap[2 * s + 1] == base[1];
        if (!constant) continue;
        em_sfx_driver_init(&driver, &registry, 0);
        uint32_t mask = 0;
        for (int k = 0; k < voices; ++k) {
            EmSfxVoice *v = &driver.voices[k];
            v->next_sample = &sample;
            v->pitch = pitch;
            v->volume[0] = vol[0];
            v->volume[1] = vol[1];
            v->adsr1 = adsr1;
            v->adsr2 = adsr2;
            mask |= 1u << k;
        }
        em_sfx_driver_apply(&driver, 0xA, 0, mask, 0);
        memset(out, 0, sizeof(float) * 2u * (size_t)count);
        em_sfx_driver_render(&driver, out, (unsigned)count, 48000);
        long differ = 0, first_diff = -1;
        for (long n = 0; n < count; ++n) {
            for (int side = 0; side < 2; ++side) {
                const double scaled = (double)out[2 * n + side] * 32768.0;
                const int32_t voice_sum = (int32_t)lrint(scaled);
                if ((double)voice_sum != scaled) { fprintf(stderr, "not a 1/32768 multiple at %ld\n", n); return 2; }
                int16_t x = em_spu2_sat16(base[side] + voice_sum);
                x = em_spu2_q15(x, master);   /* core 0 master */
                x = em_spu2_q15(x, avol);     /* core 1 external input */
                x = em_spu2_q15(x, master);   /* core 1 master */
                if (x != tap[2 * (k0 + n) + side]) {
                    differ++;
                    if (first_diff < 0) first_diff = n;
                }
            }
        }
        if (best < 0 || differ < best) {
            best = differ;
            best_k0 = k0;
            best_first_diff = first_diff;
        }
    }
    printf("live sfx pitch %04X x%d: key-on at tap sample %ld, %ld samples x 2 sides, %ld differ (first %ld)\n",
           pitch, voices, best_k0, count, best, best_first_diff);
    return best < 0;
}
