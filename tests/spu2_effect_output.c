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

#include "game/em_spu2_dsp.h"
#include "game/em_spu2_effects.h"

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
    EmSpu2Reverb r;
    if (em_spu2_reverb_init(&r, ram, 0x100000, mode->start, mode->end) ||
        em_spu2_effects_apply(&effects, 0, effects.initial_mode[0], &r)) return 3;
    r.cursor = mode->start + cursor;
    r.channel = 0;
    r.write_enabled = 1;
    r.return_volume[0] = r.return_volume[1] = evol;
    const int16_t master = em_spu2_fixed_volume(0x3FFF), avol = 0x7FFF;
    long compared = 0, differ = 0, first_diff = -1, reads = 0, read_differ = 0;
    int next = 10;
    long best_words = 0;
    for (long f = 0; f < frames; ++f) {
        const long b = f - offset;
        int16_t in[2] = {0, 0}, ret[2];
        if (b >= 0 && b < bus_frames) { in[0] = bus[2 * b]; in[1] = bus[2 * b + 1]; }
        em_spu2_reverb_process(&r, in, ret);
        const long d = b + 1;   /* the dry sample this return is mixed with */
        if (f >= 40 && d >= 0) {
            for (int side = 0; side < 2; ++side) {
                const int32_t dry = d < bus_frames ? bus[2 * d + side] : 0;
                int16_t x = em_spu2_clamp(dry + ret[side]);
                x = em_spu2_apply_gain(x, master);   /* core 0 master */
                x = em_spu2_apply_gain(x, avol);     /* core 1 external input */
                x = em_spu2_apply_gain(x, master);   /* core 1 master */
                compared++;
                if (x != tap[2 * (key_on + d) + side]) {
                    differ++;
                    if (first_diff < 0) first_diff = f;
                }
            }
        }
        /* a read lands between frames n and n + 1 of its tap distance n (the fork mixes lazily
         * and reads between the two channels of a step on odd frames): the memory must equal
         * the read at one of the two, so every read is compared after both */
        while (next + 1 < argc && (atol(argv[next]) == f + 1 || atol(argv[next]) + 1 == f + 1)) {
            long n;
            int16_t *want = slurp(argv[next + 1], &n);
            long words = 0;
            for (uint32_t w = 0; w < size && (long)w * 2 < n; ++w) words += ram[mode->start + w] != want[w];
            free(want);
            if (atol(argv[next]) == f + 1) {
                best_words = words;
                break;   /* compare again after the next frame */
            }
            if (words > best_words) words = best_words;
            reads++;
            if (words) {
                read_differ++;
                printf("memory near frame %ld: %ld of %u words differ\n", f, words, size);
            }
            next += 2;
        }
    }
    printf("effect memory: %ld of %ld reads differ; tap: %ld of %ld samples differ (first frame %ld)\n",
           read_differ, reads, differ, compared, first_diff);
    return 0;
}
