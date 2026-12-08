/* The movie's sound through the two-core stage against the ORIGINAL's output on the fork
 * (tools/test_spu2_movie_route_reference.py, docs/SPU2_OUTPUT.md "The startup and movie
 * routing").
 *
 * Arguments: the exported effects (assets/spu2/effects.emrv); the movie's PCM as the sound
 * driver's records mix it into core 1's input (interleaved PCM16: the decoder's frames x 0x7FFF,
 * floored, em_iop_stream_pcm_mix; docs/IOP_STREAM.md "The PCM input path"); the register writes (lines "sample offset value": the
 * fork's event log's MMIX, ATTR, MVOL, EVOL, AVOL, BVOL and ADMA writes, each applied before the
 * sample it takes effect in); the tap sample of the PCM's first frame; the frames at its start
 * the original does not play; the fork's core 1 out (int32 L R per tap sample from 0).
 *
 * The stage runs from tap sample 0 (power-on registers: all zero) with no voices, that input
 * on core 1's sound data input while core 1's ADMA runs, and its output must equal the
 * fork's on every sample. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/em_spu2_core.h"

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

static int16_t ram[0x100000];

int main(int argc, char **argv)
{
    if (argc != 7) {
        fprintf(stderr, "usage: effects pcm writes first-frame-sample silent-frames out\n");
        return 2;
    }
    EmSpu2Effects effects;
    if (em_spu2_effects_load(&effects, argv[1])) return 2;
    long pcm_bytes, out_bytes;
    const int16_t *pcm = slurp(argv[2], &pcm_bytes);
    const int32_t *want = slurp(argv[6], &out_bytes);
    const long frames = pcm_bytes / 4, n = out_bytes / 8;
    const long first = atol(argv[4]), silent = atol(argv[5]);
    FILE *writes = fopen(argv[3], "r");
    if (!writes) return 2;

    EmSpu2Core core;
    if (em_spu2_core_init(&core, ram)) return 2;
    for (unsigned c = 0; c < 2; ++c)
        if (em_spu2_core_effect_mode(&core, &effects, c, 4)) return 2;
    long at;
    unsigned reg, value;
    int have = fscanf(writes, "%ld %x %x", &at, &reg, &value) == 3;
    int adma[2] = {0, 0};
    long differ = 0, first_differ = -1, sounding = 0;
    for (long i = 0; i < n; ++i) {
        while (have && at <= i) {
            const unsigned c = reg >= 0x400 ? 1 : 0, low = reg >= 0x400 ? reg - 0x400 : reg;
            const unsigned top = reg >= 0x760 ? (reg - 0x760) / 0x28 : 2;   /* 0x760.. / 0x788.. */
            const unsigned off = reg >= 0x760 ? (reg - 0x760) % 0x28 : 0;
            if (reg < 0x760 && low == 0x198) core.mmix[c] = (uint16_t)value;
            else if (reg < 0x760 && low == 0x19A) core.effect_write[c] = value >> 7 & 1;
            else if (reg < 0x760 && low == 0x1B0) adma[c] = (int)(value >> c & 1);
            else if (top < 2 && off < 4) {
                static uint16_t mvol[2][2];
                mvol[top][off / 2] = (uint16_t)value;
                em_spu2_core_master(&core, top, mvol[top][0], mvol[top][1]);
            } else if (top < 2 && off < 8) {
                static uint16_t evol[2][2];
                evol[top][(off - 4) / 2] = (uint16_t)value;
                em_spu2_core_effect_volume(&core, top, evol[top][0], evol[top][1]);
            } else if (top < 2 && off < 0xC) {
                if (top == 1) core.avol[(off - 8) / 2] = (int16_t)value;
            } else if (top < 2 && off < 0x10) {
                core.bvol[top][(off - 0xC) / 2] = (int16_t)value;
            }
            have = fscanf(writes, "%ld %x %x", &at, &reg, &value) == 3;
        }
        const int32_t zero[2][2] = {{0, 0}, {0, 0}};
        int16_t input[2][2] = {{0, 0}, {0, 0}}, out[2];
        const long k = i - first;
        if (adma[1] && k >= silent && k < frames) {
            input[1][0] = pcm[2 * k];
            input[1][1] = pcm[2 * k + 1];
        }
        em_spu2_core_step_input(&core, zero, zero, input, out);
        if (want[2 * i] || want[2 * i + 1]) sounding++;
        if (out[0] != want[2 * i] || out[1] != want[2 * i + 1]) {
            if (first_differ < 0) {
                first_differ = i;
                fprintf(stderr, "first difference at %ld: port %d %d, original %d %d\n", i, out[0], out[1],
                        want[2 * i], want[2 * i + 1]);
            }
            differ++;
        }
    }
    printf("movie: %ld of %ld samples differ (first %ld); %ld sounding\n", differ, n, first_differ, sounding);
    return 0;
}
