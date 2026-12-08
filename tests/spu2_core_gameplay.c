/* The two-core stage over a gameplay window against the ORIGINAL on the fork
 * (tools/test_spu2_core_gameplay_reference.py, docs/SPU2_OUTPUT.md "Step 4: the core stage").
 *
 * Arguments: the exported effects (assets/spu2/effects.emrv); the fork's stage columns (per tap
 * sample 16 int32: core 0 voices_dry L R, voices_wet L R, core 1 voices_dry L R, voices_wet L R,
 * core 1 out L R, core 0 out L R, core 1 fx_out L R, core 0 fx_out L R: the returns before EVOL); the rows file
 * (lines "row target area0 area1": both cores' effect work areas read at a main-loop top and the
 * tap sample n the read lands near, the first line the start); both effects' cursor and channel
 * at tap sample 1; EVOL (both cores, both sides); the first row whose memory counts; optionally
 * an EVOL schedule (lines "sample value": the event log's EVOL writes, each set on both cores
 * before the sample it takes effect in).
 *
 * The stage (em_spu2_core_step) runs from tap sample 1 on the fork's per-core voice sums, both
 * effects resumed from the first row's memory. At each later row the memory must equal the
 * original's after one of samples n - 2 .. n + 2 (the fork mixes lazily); the effect memory is
 * then reset to the original's (the reverb's input filter has no history before the tap, so the
 * first interval's early writes differ: the warm-up the first counted row skips). From the first
 * counted row's sample on, core 1's out (the output) must equal the fork's on both sides.
 * Prints the reads that differ and the samples that differ. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/em_spu2_core.h"

enum { COLUMNS = 16, MAX_ROWS = 4096 };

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

static int16_t ram[0x100000], saved[0x100000];

static long differing(const EmSpu2Core *core, unsigned c, const int16_t *want)
{
    const EmSpu2Reverb *r = &core->effect[c];
    long words = 0;
    for (uint32_t w = r->start; w <= r->end; ++w) words += ram[w] != want[w - r->start];
    return words;
}

static long evol_at[256];
static uint16_t evol_value[256];
static int evol_count;

static void step(EmSpu2Core *core, const int32_t *cols, long n, long i, int16_t out[2])
{
    for (int k = 0; k < evol_count; ++k)
        if (evol_at[k] == i)
            for (unsigned c = 0; c < 2; ++c)
                em_spu2_core_effect_volume(core, c, evol_value[k], evol_value[k]);
    int32_t dry[2][2] = {{0, 0}, {0, 0}}, wet[2][2] = {{0, 0}, {0, 0}};
    if (i < n) {
        const int32_t *row = cols + COLUMNS * i;
        for (unsigned side = 0; side < 2; ++side) {
            dry[0][side] = row[side];
            wet[0][side] = row[2 + side];
            dry[1][side] = row[4 + side];
            wet[1][side] = row[6 + side];
        }
    }
    em_spu2_core_step(core, dry, wet, out);
}

int main(int argc, char **argv)
{
    if (argc != 8 && argc != 9) {
        fprintf(stderr, "usage: effects columns rows cursor channel evol first-row [evol-writes]\n");
        return 2;
    }
    EmSpu2Effects effects;
    if (em_spu2_effects_load(&effects, argv[1])) return 2;
    long size;
    const int32_t *cols = slurp(argv[2], &size);
    const long samples = size / (COLUMNS * 4);
    const unsigned cursor = (unsigned)atoi(argv[4]), channel = (unsigned)atoi(argv[5]);
    const uint16_t evol = (uint16_t)strtol(argv[6], NULL, 0);
    const int first_row = atoi(argv[7]);
    FILE *rows = fopen(argv[3], "r");
    if (!rows) return 2;
    static int row[MAX_ROWS];
    static long target[MAX_ROWS];
    static char area[MAX_ROWS][2][512];
    int count = 0;
    while (count < MAX_ROWS && fscanf(rows, "%d %ld %511s %511s", &row[count], &target[count],
                                      area[count][0], area[count][1]) == 4)
        ++count;
    fclose(rows);
    if (count < 2) return 2;
    if (argc == 9) {
        FILE *writes = fopen(argv[8], "r");
        unsigned value;
        if (!writes) return 2;
        while (evol_count < 256 && fscanf(writes, "%ld %u", &evol_at[evol_count], &value) == 2)
            evol_value[evol_count++] = (uint16_t)value;
        fclose(writes);
    }

    /* The stage as the original's initialization configures it (SPU2_OUTPUT.md "Step 2"), EVOL as
     * the area writes it; both effects in their initial mode at the given cursor. */
    EmSpu2Core core;
    if (em_spu2_core_init(&core, ram)) return 3;
    core.mmix[0] = 0x0FF0;
    core.mmix[1] = 0x0FFC;
    core.effect_write[0] = core.effect_write[1] = 1;
    core.avol[0] = core.avol[1] = 0x7FFF;
    /* the fork's decode of core 1's DIFF pair (a): this compares against the fork */
#ifndef EM_SPU2_MUTATE_CORE1_DIFF   /* test-only: core 1 decoded as written (b) */
    core.core1_diff_exchanged = 1;
#else
    core.core1_diff_exchanged = 0;
#endif
    for (unsigned c = 0; c < 2; ++c) {
        if (em_spu2_core_effect_mode(&core, &effects, c, effects.initial_mode[c])) return 3;
        em_spu2_core_effect_volume(&core, c, evol, evol);
        for (unsigned side = 0; side < 2; ++side) em_spu2_volume_write(&core.master[c][side], 0x3FFF);
        EmSpu2Reverb *r = &core.effect[c];
        long n;
        int16_t *start = slurp(area[0][c], &n);
        if (n != (long)(r->end - r->start + 1) * 2) return 2;
        memcpy(ram + r->start, start, (size_t)n);
        free(start);
        r->cursor = r->start + cursor;
        r->channel = channel;
    }
    /* the return (before EVOL) the fork mixes into sample 1 */
    for (unsigned side = 0; side < 2; ++side) {
        core.pending[1][side] = (int16_t)cols[COLUMNS + 12 + side];
        core.pending[0][side] = (int16_t)cols[COLUMNS + 14 + side];
    }

    long s = 1, reads = 0, read_differ = 0, compared = 0, differ = 0, first_diff = -1, from = -1;
    int16_t out[2];
    for (int k = 1; k < count; ++k) {
        if (target[k] + 2 >= samples) break;
        if (row[k] == first_row) from = target[k];
        /* the memory read lands after one of samples n - 2 .. n + 2 */
        int16_t *want[2];
        for (unsigned c = 0; c < 2; ++c) {
            long n;
            want[c] = slurp(area[k][c], &n);
        }
        while (s < target[k] - 2) {
            step(&core, cols, samples, s, out);
            if (from >= 0 && s >= from) {
                for (unsigned side = 0; side < 2; ++side) {
                    compared++;
                    if (out[side] != cols[COLUMNS * s + 8 + side]) {
                        differ++;
                        if (first_diff < 0) first_diff = s;
                    }
                }
            }
            ++s;
        }
        EmSpu2Core trial = core;
        for (unsigned c = 0; c < 2; ++c)
            memcpy(saved + core.effect[c].start, ram + core.effect[c].start,
                   (core.effect[c].end - core.effect[c].start + 1) * 2);
        long best = -1, best_at = s, words[2] = {0, 0}, best_words[2] = {0, 0};
        for (long t = s; t <= target[k] + 2; ++t) {
            if (t > s) step(&trial, cols, samples, t - 1, out);
            for (unsigned c = 0; c < 2; ++c) words[c] = differing(&trial, c, want[c]);
            if (best < 0 || words[0] + words[1] < best) {
                best = words[0] + words[1];
                best_at = t;
                best_words[0] = words[0];
                best_words[1] = words[1];
            }
        }
        for (unsigned c = 0; c < 2; ++c)
            memcpy(ram + core.effect[c].start, saved + core.effect[c].start,
                   (core.effect[c].end - core.effect[c].start + 1) * 2);
        while (s < best_at) {
            step(&core, cols, samples, s, out);
            if (from >= 0 && s >= from) {
                for (unsigned side = 0; side < 2; ++side) {
                    compared++;
                    if (out[side] != cols[COLUMNS * s + 8 + side]) {
                        differ++;
                        if (first_diff < 0) first_diff = s;
                    }
                }
            }
            ++s;
        }
        if (from >= 0) {
            reads++;
            if (best) {
                read_differ++;
                printf("row %d near sample %ld: %ld (core 0) and %ld (core 1) words differ\n",
                       row[k], target[k], best_words[0], best_words[1]);
            }
        }
        for (unsigned c = 0; c < 2; ++c) {
            memcpy(ram + core.effect[c].start, want[c],
                   (core.effect[c].end - core.effect[c].start + 1) * 2);
            free(want[c]);
        }
    }
    /* after the last read, the output to the end of the columns */
    while (from >= 0 && s + 1 < samples) {
        step(&core, cols, samples, s, out);
        for (unsigned side = 0; side < 2; ++side) {
            compared++;
            if (out[side] != cols[COLUMNS * s + 8 + side]) {
                differ++;
                if (first_diff < 0) first_diff = s;
            }
        }
        ++s;
    }
    printf("effect memory: %ld of %ld reads differ; out: %ld of %ld samples differ (first sample %ld)\n",
           read_differ, reads, differ, compared, first_diff);
    return 0;
}
