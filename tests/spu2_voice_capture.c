/* The voice path against the ORIGINAL's mixed output (tools/test_spu2_voice_reference.py,
 * docs/SPU2_OUTPUT.md "Voice path").
 *
 * Arguments: the SPU2 local memory read before the key-on (decomp
 * build/fork_refs/spu2_voice/<job>/spu2_ram_T0.bin), the fork's audio tap (tap.wav), the
 * first and last tap sample to try as the key-on sample, the number of samples to compare,
 * then the voice: start address (bytes), pitch, ADSR1, ADSR2, VOLL, VOLR, and how many voices
 * play it together (the game keys two identical voices for a menu sound).
 *
 * Each voice is em_spu2_voice (ADPCM from the memory image, Gaussian, envelope, volume); the
 * voices are summed into core 0's dry bus with the tap's level before the key-on added (the
 * effect return of an earlier sound, constant there), and the bus goes through core 0's
 * master volume (0x3FFF), core 1's external input volume AVOL (0x7FFF) and core 1's master
 * volume (0x3FFF), each a Q15 product rounded down (SPU2_OUTPUT.md "Step 2": the original
 * initialization's words). The comparison window ends before this sound's own effect return
 * arrives. Prints, for the best key-on sample, the samples of either side that differ. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/em_spu2_voice.h"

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
    if (argc != 13) {
        fprintf(stderr, "usage: ram tap first last count ssa pitch adsr1 adsr2 voll volr voices\n");
        return 2;
    }
    long ram_size, wav_size;
    const uint8_t *ram = slurp(argv[1], &ram_size);
    const uint8_t *wav = slurp(argv[2], &wav_size);
    if (ram_size != 0x200000 || wav_size < 44 || memcmp(wav + 36, "data", 4)) return 2;
    const int16_t *tap = (const int16_t *)(wav + 44);
    const long frames = (wav_size - 44) / 4;
    const long first = atol(argv[3]), last = atol(argv[4]), count = atol(argv[5]);
    const uint32_t ssa = (uint32_t)strtoul(argv[6], NULL, 0);
    const uint16_t pitch = (uint16_t)strtoul(argv[7], NULL, 0);
    const uint16_t adsr1 = (uint16_t)strtoul(argv[8], NULL, 0), adsr2 = (uint16_t)strtoul(argv[9], NULL, 0);
    const uint16_t vol[2] = {(uint16_t)strtoul(argv[10], NULL, 0), (uint16_t)strtoul(argv[11], NULL, 0)};
    const int voices = atoi(argv[12]);
    if (first < 1 || last + count >= frames || voices < 1 || voices > 24) return 2;
    const int16_t master = em_spu2_fixed_volume(0x3FFF), avol = 0x7FFF;
    long best = -1, best_k0 = 0, best_first_diff = -1;
    for (long k0 = first; k0 <= last; ++k0) {
        /* the level before the key-on: constant over the 200 samples before it */
        const int16_t base[2] = {tap[2 * (k0 - 1)], tap[2 * (k0 - 1) + 1]};
        int constant = 1;
        for (long s = k0 - 200; s < k0 && s >= 0; ++s)
            constant &= tap[2 * s] == base[0] && tap[2 * s + 1] == base[1];
        if (!constant) continue;
        EmSpu2Voice v[24];
        memset(v, 0, sizeof v);
        for (int k = 0; k < voices; ++k) {
            em_spu2_volume_write(&v[k].volume[0], vol[0]);
            em_spu2_volume_write(&v[k].volume[1], vol[1]);
            em_spu2_voice_key_on(&v[k], ram, 0x200000, ssa, pitch, adsr1, adsr2);
        }
        long differ = 0, first_diff = -1;
        for (long n = 0; n < count; ++n) {
            int32_t bus[2] = {base[0], base[1]};
            for (int k = 0; k < voices; ++k) {
                int16_t out[2];
                em_spu2_voice_step(&v[k], out);
                bus[0] += out[0];
                bus[1] += out[1];
            }
            for (int side = 0; side < 2; ++side) {
                int16_t x = em_spu2_clamp(bus[side]);
                x = em_spu2_apply_gain(x, master);   /* core 0 master */
                x = em_spu2_apply_gain(x, avol);     /* core 1 external input */
                x = em_spu2_apply_gain(x, master);   /* core 1 master */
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
    const char *bus_out = getenv("EM_SPU2_BUS_OUT");
    if (bus_out && best >= 0) {
        /* the voices' sum (core 0's dry and wet bus: no level added), from the key-on on */
        FILE *f = fopen(bus_out, "wb");
        EmSpu2Voice v[24];
        memset(v, 0, sizeof v);
        for (int k = 0; k < voices; ++k) {
            em_spu2_volume_write(&v[k].volume[0], vol[0]);
            em_spu2_volume_write(&v[k].volume[1], vol[1]);
            em_spu2_voice_key_on(&v[k], ram, 0x200000, ssa, pitch, adsr1, adsr2);
        }
        for (long n = 0; f && n < 40000; ++n) {
            int32_t bus[2] = {0, 0};
            for (int k = 0; k < voices; ++k) {
                int16_t out[2];
                em_spu2_voice_step(&v[k], out);
                bus[0] += out[0];
                bus[1] += out[1];
            }
            const int16_t pair[2] = {em_spu2_clamp(bus[0]), em_spu2_clamp(bus[1])};
            fwrite(pair, sizeof pair, 1, f);
        }
        if (f) fclose(f);
    }
    printf("voice %06X pitch %04X x%d: key-on at tap sample %ld, %ld samples x 2 sides, %ld differ (first %ld)\n",
           ssa, pitch, voices, best_k0, count, best, best_first_diff);
    return best < 0;
}
