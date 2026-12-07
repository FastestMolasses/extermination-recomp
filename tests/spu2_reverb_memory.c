/* The reverb model against the original's effect memory (tools/test_spu2_reverb_memory_reference.py,
 * docs/SPU2_OUTPUT.md "Step 3: the effect memory").
 *
 * Arguments: the exported effects (assets/spu2/effects.emrv), two reads of the SPU2's 2 MiB
 * local memory from the fork (decomp build/fork_refs/spu2_regs/boot_ram), and a frame count.
 * Core 0's effect area of the original's mode 4 is copied from the first read; the model runs
 * that many 48 kHz frames with a zero wet input (no voice sounds at those ticks) from every
 * cursor position and both channel phases, and prints the fewest area words that differ
 * from the second read, with the cursor and phase that gave it. The fork's cursor is not
 * readable, so it is searched; nothing else is fitted. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/em_spu2_effects.h"

static int16_t *read_ram(const char *path)
{
    FILE *f = fopen(path, "rb");
    int16_t *ram = malloc(0x200000);
    if (!f || !ram || fread(ram, 1, 0x200000, f) != 0x200000) {
        fprintf(stderr, "cannot read %s\n", path);
        exit(2);
    }
    fclose(f);
    return ram;
}

int main(int argc, char **argv)
{
    if (argc != 5) return 2;
    EmSpu2Effects effects;
    if (em_spu2_effects_load(&effects, argv[1])) return 2;
    int16_t *before = read_ram(argv[2]), *after = read_ram(argv[3]), *ram = malloc(0x200000);
    const unsigned frames = (unsigned)atoi(argv[4]);
    const EmSpu2Effect *mode = &effects.core[0][effects.initial_mode[0]];
    const uint32_t start = mode->start, end = mode->end, size = end - start + 1;
    unsigned changed = 0;
    for (uint32_t w = start; w <= end; ++w) changed += before[w] != after[w];
    long best = -1;
    uint32_t best_cursor = 0;
    unsigned best_phase = 0;
    for (unsigned phase = 0; phase < 2; ++phase)
        for (uint32_t c = 0; c < size; ++c) {
            memcpy(ram + start, before + start, size * sizeof *ram);
            EmSpu2Reverb r;
            if (em_spu2_reverb_init(&r, ram, 0x100000, start, end) ||
                em_spu2_effects_apply(&effects, 0, effects.initial_mode[0], &r)) return 3;
            r.cursor = start + c;
            r.channel = phase;
            r.write_enabled = 1;
            const int16_t in[2] = {0, 0};
            int16_t out[2];
            for (unsigned f = 0; f < frames; ++f) em_spu2_reverb_process(&r, in, out);
            long differ = 0;
            for (uint32_t w = start; w <= end; ++w) differ += ram[w] != after[w];
            if (best < 0 || differ < best) {
                best = differ;
                best_cursor = c;
                best_phase = phase;
            }
        }
    printf("area %05X..%05X mode %u: %u words changed in the original; model %u frames from cursor %u phase %u: %ld differ\n",
           start, end, effects.initial_mode[0], changed, frames, best_cursor, best_phase, best);
    free(ram);
    free(before);
    free(after);
    return 0;
}
