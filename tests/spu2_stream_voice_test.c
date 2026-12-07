/* The stream voices' interpolation (em_iop_stream spu_sample_bus) against em_spu2_voice, the voice
 * model proven sample for sample on the fork's audio tap (docs/SPU2_OUTPUT.md "Voice path"):
 * the same ADPCM in SPU2 memory (blocks of every filter and shift, a loop start, a repeating
 * end), the same pitch, a held envelope level and the same volumes. No isolated stream voice
 * exists on the fork, so this proves that the stream path's block walk, look-ahead and loop give
 * the proven model's output, not the stream on its own capture. Built twice by the Makefile: with
 * EM_SPU2_MUTATE_WINDOW the model's window is one sample earlier and every case must differ.
 * The backend's static functions are reached by including its source. */
#include "game/em_iop_stream.c"

#include "game/em_spu2_voice.h"

static uint32_t rng = 0x12345678u;
static uint32_t next(void) { rng = rng * 1664525u + 1013904223u; return rng >> 8; }

static long run(EmIopStream *s, uint16_t pitch, uint32_t ssa, int blocks, int loop_block, long count)
{
    uint8_t *ram = s->spu_ram;
    for (int b = 0; b < blocks; ++b) {
        uint8_t *blk = ram + ssa + 16u * (uint32_t)b;
        blk[0] = (uint8_t)((next() % 5) << 4 | next() % 13);
        blk[1] = (uint8_t)((b == loop_block ? 4 : 0) | (b == blocks - 1 ? (loop_block >= 0 ? 3 : 1) : 0));
        for (int k = 2; k < 16; ++k) blk[k] = (uint8_t)next();
    }
    EmIopSpuVoice *p = &s->spu[0];
    memset(p, 0, sizeof *p);
    p->ssa = ssa;
    p->pitch = pitch;
    p->vol[0] = 0x3FFF;
    p->vol[1] = 0x2345;
    p->adsr2 = 0x1FC0;                      /* sustain, linear increase, rate 0x7F: held */
    spu_key_on(s, p);
    p->env.level = 0x7FFF;
    p->env.phase = EM_SFX_ENV_SUSTAIN;
    EmSpu2Voice v;
    memset(&v, 0, sizeof v);
    em_spu2_volume_write(&v.volume[0], 0x3FFF);
    em_spu2_volume_write(&v.volume[1], 0x2345);
    em_spu2_voice_key_on(&v, ram, EM_SPU_RAM_SIZE, ssa, pitch, 0, 0x1FC0);
    v.adsr.level = 0x7FFF;
    v.adsr.phase = EM_SPU2_ADSR_SUSTAIN;
    long differ = 0;
    for (long n = 0; n < count; ++n) {
        float l, r;
        int16_t want[2];
        int32_t sum[2][2];
        spu_sample_bus(s, sum);
        l = (float)(sum[0][0] + sum[1][0]) / 32768.0f;
        r = (float)(sum[0][1] + sum[1][1]) / 32768.0f;
        em_spu2_voice_step(&v, want);
        if (l * 32768.0f != (float)want[0] || r * 32768.0f != (float)want[1]) differ++;
    }
    return differ;
}

int main(void)
{
    EmIopStream *s = em_iop_stream_create();
    if (!s) return 2;
    static const struct { uint16_t pitch; int blocks, loop; long count; } cases[] = {
        {0x1000, 40, 3, 4000},    /* the streams' pitch, looping past the end three times */
        {0x0EB3, 40, 7, 4000},    /* the measured voice's pitch */
        {0x2000, 30, 0, 4000},    /* two samples a step: a block end inside the step */
        {0x1000, 12, -1, 400},    /* a non-repeating end */
    };
    long total = 0, worst = -1;
    for (unsigned c = 0; c < sizeof cases / sizeof cases[0]; ++c) {
        const long d = run(s, cases[c].pitch, 0x20000u + 0x1000u * c, cases[c].blocks, cases[c].loop, cases[c].count);
        printf("pitch %04X, %d blocks, loop %d: %ld of %ld samples differ\n",
               cases[c].pitch, cases[c].blocks, cases[c].loop, d, cases[c].count);
        total += d;
        if (worst < 0 || d < worst) worst = d;
    }
    em_iop_stream_destroy(s);
#ifndef EM_SPU2_MUTATE_WINDOW
    printf("stream voice = model: %s\n", total == 0 ? "PASS" : "FAIL");
    return total != 0;
#else
    (void)total;
    printf("mutation window: %s\n", worst > 0 ? "caught in every case" : "NOT caught");
    return worst > 0 ? 0 : 1;
#endif
}
