/* The reverb's whole loop against the ORIGINAL's effect memory and mixed output
 * (tools/test_spu2_effect_output_reference.py, docs/SPU2_OUTPUT.md "Step 3: the output path").
 *
 * Arguments: the exported effects (assets/spu2/effects.emrv), core 0's effect work area read at
 * one main-loop top (the fx table's row A, int16 words), the voices' wet bus (int16 L/R pairs
 * from their key-on sample on: tests/spu2_voice_capture.c EM_SPU2_BUS_OUT), the fork's audio
 * tap (tap.wav), the key-on's tap sample, the effect cursor at row A, the 48 kHz frame (from row
 * A) of the bus's first sample, the effect return volume (EVOL, both sides), the number of
 * frames to run, then pairs (frames run, area file) of later reads to compare word for word.
 *
 * The model (em_spu2_reverb_process with the original's mode-4 settings) runs from row A's
 * memory on the left channel; frame F takes the bus sample F - offset. Its return reaches the
 * tap one sample after the frame's own input sample (the return of the call fed bus sample b is
 * mixed with dry sample b + 1), and the tap is core 0's dry voices plus that return, clamped,
 * through core 0's master, core 1's AVOL and core 1's master (the chain tests/spu2_voice_capture.c
 * proves). From frame 40 on (the upsampler's history holds only this run's outputs) every sample
 * of both sides is compared. Prints the memory reads that differ and the tap samples that
 * differ. */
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

int main(int argc, char **argv)
{
    if (argc < 10 || (argc - 10) % 2) {
        fprintf(stderr, "usage: effects area bus tap keyon cursor offset evol frames [frames area]...\n");
        return 2;
    }
    EmSpu2Effects effects;
    if (em_spu2_effects_load(&effects, argv[1])) return 2;
    long area_size, bus_size, wav_size;
    int16_t *area = slurp(argv[2], &area_size);
    const int16_t *bus = slurp(argv[3], &bus_size);
    const uint8_t *wav = slurp(argv[4], &wav_size);
    if (wav_size < 44 || memcmp(wav + 36, "data", 4)) return 2;
    const int16_t *tap = (const int16_t *)(wav + 44);
    const long tap_frames = (wav_size - 44) / 4, bus_frames = bus_size / 4;
    const long key_on = atol(argv[5]), offset = atol(argv[7]), frames = atol(argv[9]);
    const unsigned cursor = (unsigned)atoi(argv[6]);
    const int16_t evol = (int16_t)strtol(argv[8], NULL, 0);
    const EmSpu2Effect *mode = &effects.core[0][effects.initial_mode[0]];
    const uint32_t size = mode->end - mode->start + 1;
    if (area_size != (long)size * 2 || key_on + frames >= tap_frames) return 2;
    static int16_t ram[0x100000];
    memcpy(ram + mode->start, area, (size_t)area_size);
    /* The stage as the original's initialization configures it (docs/SPU2_OUTPUT.md "Step 2"):
     * MMIX 0x0FF0 / 0x0FFC, ATTR bit 7 set on both cores, both effects in their initial mode,
     * AVOL 0x7FFF on core 1, the masters restored to 0x3FFF (probe_spu2_master_restore.py),
     * EVOL as given on both cores. Core 0's effect resumes at row A's cursor, left channel. */
    EmSpu2Core core;
    if (em_spu2_core_init(&core, ram)) return 3;
    core.mmix[0] = 0x0FF0;
    core.mmix[1] = 0x0FFC;
    core.effect_write[0] = core.effect_write[1] = 1;
    core.avol[0] = core.avol[1] = 0x7FFF;
    for (unsigned c = 0; c < 2; ++c) {
        if (em_spu2_core_effect_mode(&core, &effects, c, effects.initial_mode[c])) return 3;
        em_spu2_core_effect_volume(&core, c, (uint16_t)evol, (uint16_t)evol);
        for (unsigned side = 0; side < 2; ++side) em_spu2_volume_write(&core.master[c][side], 0x3FFF);
    }
    EmSpu2Reverb *r = &core.effect[0];
    r->cursor = mode->start + cursor;
    r->channel = 0;
    long compared = 0, differ = 0, first_diff = -1, reads = 0, read_differ = 0;
    int next = 10;
    long best_words = 0, want_size = 0;
    int16_t *want = NULL;
    for (long f = 0; f < frames; ++f) {
        /* frame f's effect step takes bus sample f - offset: the stage's sample d = f - offset */
        const long d = f - offset;
        int32_t dry[2][2] = {{0, 0}, {0, 0}};
        if (d >= 0 && d < bus_frames) { dry[0][0] = bus[2 * d]; dry[0][1] = bus[2 * d + 1]; }
        int16_t out[2];
        em_spu2_core_step(&core, dry, dry, out);   /* every voice sends to the effect (EON) */
        if (f >= 41 && d >= 0) {   /* the return mixed here is frame f - 1's */
            for (int side = 0; side < 2; ++side) {
                compared++;
                if (out[side] != tap[2 * (key_on + d) + side]) {
                    differ++;
                    if (first_diff < 0) first_diff = f;
                }
            }
        }
        /* a read lands near frame n, its tap distance from row A (the fork mixes lazily, and on
         * odd frames it reads between the two channels of a step): the memory must equal the
         * read after one of frames n - 1 .. n + 2; a frame off by one differs in one channel's
         * four writes, so the window does not hide a wrong word elsewhere */
        if (next + 1 < argc) {
            const long n = atol(argv[next]);
            if (f + 1 >= n - 1 && f + 1 <= n + 2) {
                if (!want) want = slurp(argv[next + 1], &want_size);
                long words = 0;
                for (uint32_t w = 0; w < size && (long)w * 2 < want_size; ++w)
                    words += ram[mode->start + w] != want[w];
                if (f + 1 == n - 1 || words < best_words) best_words = words;
                if (f + 1 == n + 2) {
                    reads++;
                    if (best_words) {
                        read_differ++;
                        printf("memory near frame %ld: %ld of %u words differ\n", n, best_words, size);
                    }
                    free(want);
                    want = NULL;
                    next += 2;
                }
            }
        }
    }
    printf("effect memory: %ld of %ld reads differ; tap: %ld of %ld samples differ (first frame %ld)\n",
           read_differ, reads, differ, compared, first_diff);
    return 0;
}
