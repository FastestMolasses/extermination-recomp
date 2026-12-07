/* The LIVE SFX producer's core-stage buses (em_sfx_driver_render_bus) for the isolated original
 * voice (tools/test_spu2_effect_output_reference.py "live", docs/SPU2_OUTPUT.md "Step 4: the
 * core stage"). Arguments: the sample's PCM as the registry exporter decodes it (int16), the
 * output file, the frame count, the pitch, ADSR1, ADSR2, VOLL, VOLR, the EON mask the exchange
 * applies (low 24 bits, high 24 bits), then the voice numbers the key-on names. The voices are
 * set as the exchange sets them, EON (command 0xC) then KON (0xA) applied, and the driver renders
 * the buses; the file gets core 0's dry sum clamped (int16 L/R pairs, the format of
 * tests/spu2_voice_capture.c EM_SPU2_BUS_OUT). Fails unless core 0's wet sum equals its dry sum
 * on every frame (every keyed voice sends) and core 1's buses stay zero. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/em_sfx_bank.h"
#include "game/em_spu2_gauss.h"

int main(int argc, char **argv)
{
    if (argc < 12) {
        fprintf(stderr, "usage: pcm out frames pitch adsr1 adsr2 voll volr eon_lo eon_hi voice...\n");
        return 2;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    int16_t *pcm = malloc((size_t)size);
    if (!pcm || fread(pcm, 1, (size_t)size, f) != (size_t)size) return 2;
    fclose(f);
    const unsigned frames = (unsigned)atoi(argv[3]);
    EmSfxSample sample = {.frames = (uint32_t)(size / 2), .loop_start = 0xFFFFFFFFu, .pcm = pcm};
    static EmSfxRegistry registry;
    static EmSfxDriver driver;
    em_sfx_driver_init(&driver, &registry, 0);
    uint64_t kon = 0;
    for (int k = 11; k < argc; ++k) {
        const int v = atoi(argv[k]);
        if (v < 0 || v >= EM_SFX_VOICES) return 2;
        EmSfxVoice *voice = &driver.voices[v];
        voice->next_sample = &sample;
        voice->pitch = (uint16_t)strtoul(argv[4], NULL, 0);
        voice->adsr1 = (uint16_t)strtoul(argv[5], NULL, 0);
        voice->adsr2 = (uint16_t)strtoul(argv[6], NULL, 0);
        voice->volume[0] = (uint16_t)strtoul(argv[7], NULL, 0);
        voice->volume[1] = (uint16_t)strtoul(argv[8], NULL, 0);
        kon |= 1ull << v;
    }
    em_sfx_driver_apply(&driver, 0xC, 0, (uint32_t)strtoul(argv[9], NULL, 0),
                        (uint32_t)strtoul(argv[10], NULL, 0));
    em_sfx_driver_apply(&driver, 0xA, 0, (uint32_t)(kon & 0xFFFFFF), (uint32_t)(kon >> 24));
    int32_t (*bus)[2][2][2] = calloc(frames, sizeof *bus);
    FILE *o = fopen(argv[2], "wb");
    if (!bus || !o) return 2;
    em_sfx_driver_render_bus(&driver, bus, frames);
    long bad = 0;
    for (unsigned n = 0; n < frames; ++n) {
        const int16_t pair[2] = {em_spu2_sat16(bus[n][0][0][0]), em_spu2_sat16(bus[n][0][0][1])};
        fwrite(pair, sizeof pair, 1, o);
        for (unsigned k = 0; k < 2; ++k)
            bad += bus[n][0][1][k] != bus[n][0][0][k] || bus[n][1][0][k] || bus[n][1][1][k];
    }
    fclose(o);
    printf("live buses: %u frames, %ld frames with a wet / core 1 mismatch\n", frames, bad);
    return bad != 0;
}
