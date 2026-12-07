/* The port's SFX voices (em_sfx_driver_render_bus, the live SFX producer's SPU2 side) against
 * the ORIGINAL's per-core voice sums on the fork (tools/test_spu2_sfx_voices_reference.py,
 * docs/SPU2_OUTPUT.md "The envelope steps first").
 *
 * Arguments: the samples file (u32 count, then per sample u32 frames, u32 loop start or
 * 0xFFFFFFFF, u32 stored frames, int16 PCM: the registry exporter's decode of the sample in the
 * capture's SPU2 memory), the commands file (lines "sample command voice a b": the driver's
 * commands 1, 3, 5, 6, 0xA, 0xB rebuilt from the fork's event log, each applied before the tap
 * sample it takes effect in), the stage columns (16 int32 per tap sample, as
 * tests/spu2_core_gameplay.c), the core, the ENVX reads file (lines "sample voice value": the
 * driver's ENVX polls; the value is the state after sample - 1).
 *
 * Every voice of the core is set wet (the window's EON), the driver renders one 48 kHz frame per
 * tap sample, and the core's dry and wet sums must equal the fork's voices_dry / voices_wet on
 * every sample, and each voice's envelope the fork's ENVX at every read. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/em_sfx_bank.h"

enum { COLUMNS = 16, MAX_SAMPLES = 64 };

int main(int argc, char **argv)
{
    if (argc != 6) {
        fprintf(stderr, "usage: samples commands columns core envx\n");
        return 2;
    }
    const unsigned core = (unsigned)atoi(argv[4]);
    if (core > 1) return 2;
    FILE *f = fopen(argv[1], "rb");
    uint32_t count;
    if (!f || fread(&count, 4, 1, f) != 1 || count > MAX_SAMPLES) return 2;
    static EmSfxSample samples[MAX_SAMPLES];
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t head[3];
        if (fread(head, 4, 3, f) != 3) return 2;
        samples[i].frames = head[0];
        samples[i].loop_start = head[1];
        samples[i].pcm = malloc((size_t)head[2] * 2);
        if (!samples[i].pcm || fread(samples[i].pcm, 2, head[2], f) != head[2]) return 2;
    }
    fclose(f);
    static EmSfxRegistry registry;
    static EmSfxDriver driver;
    registry.samples = samples;
    registry.sample_count = count;
    em_sfx_driver_init(&driver, &registry, 0);
    em_sfx_driver_apply(&driver, 0xC, 0, core ? 0 : 0xFFFFFF, core ? 0xFFFFFF : 0);

    f = fopen(argv[3], "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f) / (COLUMNS * 4);
    fseek(f, 0, SEEK_SET);
    int32_t *cols = malloc((size_t)n * COLUMNS * 4);
    if (!cols || fread(cols, COLUMNS * 4, (size_t)n, f) != (size_t)n) return 2;
    fclose(f);

    FILE *commands = fopen(argv[2], "r"), *reads = fopen(argv[5], "r");
    if (!commands || !reads) return 2;
    long at, read_at;
    int command, voice, read_voice, value;
    unsigned a, b;
    int have = fscanf(commands, "%ld %d %d %u %u", &at, &command, &voice, &a, &b) == 5;
    int have_read = fscanf(reads, "%ld %d %d", &read_at, &read_voice, &value) == 3;
    long differ = 0, first = -1, envx = 0, envx_differ = 0, first_envx = -1;
    for (long i = 0; i < n; ++i) {
        while (have && at <= i) {
            if (voice < 0 || voice >= EM_SFX_VOICES) return 2;
            em_sfx_driver_apply(&driver, command, voice, a, b);
            have = fscanf(commands, "%ld %d %d %u %u", &at, &command, &voice, &a, &b) == 5;
        }
        int32_t bus[1][2][2][2];
        memset(bus, 0, sizeof bus);
        em_sfx_driver_render_bus(&driver, bus, 1);
        const int32_t *row = cols + COLUMNS * i + 4 * core;
        if (bus[0][core][0][0] != row[0] || bus[0][core][0][1] != row[1] ||
            bus[0][core][1][0] != row[2] || bus[0][core][1][1] != row[3]) {
            if (first < 0) first = i;
            ++differ;
        }
        while (have_read && read_at - 1 <= i) {
            if (read_at - 1 == i) {
                if (read_voice < 0 || read_voice >= EM_SFX_VOICES) return 2;
                const EmSfxVoice *v = &driver.voices[read_voice];
                ++envx;
                if ((v->on ? v->envelope.level : 0) != value) {
                    if (first_envx < 0) first_envx = read_at;
                    ++envx_differ;
                }
            }
            have_read = fscanf(reads, "%ld %d %d", &read_at, &read_voice, &value) == 3;
        }
    }
    printf("voices: %ld of %ld samples differ (first %ld); envx: %ld of %ld reads differ (first %ld)\n",
           differ, n, first, envx_differ, envx, first_envx);
    return 0;
}
