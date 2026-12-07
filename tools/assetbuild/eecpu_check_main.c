/* eecpu_check_main.c - runs the random EE programs tools/assetbuild/check_eecpu.py writes on
 * src/assetbuild/ee/ee_cpu.c and writes each final state back, for the Python EE to compare.
 * Test tool only. Case layout (little-endian): u32 ncode, ncode words (placed at 0x100000), 4096
 * data bytes (at 0x200000), then the state block below; the output repeats the state block and
 * the data bytes, with a leading u32 fault flag. */
#include "ee/ee_cpu.h"
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint64_t r[32], rh[32], hi, lo, hi1, lo1;
    uint32_t f[32], acc, cond, vf[32][4], vacc[4], q, clip;
} state_t;

static jmp_buf jb;
static void fail(void *ud, const char *msg) { (void)ud; (void)msg; longjmp(jb, 1); }

int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    FILE *in = fopen(argv[1], "rb"), *out = fopen(argv[2], "wb");
    if (!in || !out)
        return 2;
    uint8_t *mem = calloc(1, EE_RAM), *stack = malloc(EE_STACK);
    static ee_cpu e;
    uint32_t n;
    long cases = 0;
    while (fread(&n, 4, 1, in) == 1) {
        static uint32_t code[4096];
        static uint8_t data[4096];
        state_t s;
        if (n > 4096 || fread(code, 4, n, in) != n || fread(data, 1, 4096, in) != 4096 || fread(&s, sizeof s, 1, in) != 1)
            return 3;
        ee_init(&e, mem, stack, fail, NULL);
        e.dmac_model = 1;
        memcpy(mem + 0x100000, code, 4 * n);
        memcpy(mem + 0x200000, data, 4096);
        memcpy(e.r, s.r, sizeof s.r);
        memcpy(e.rh, s.rh, sizeof s.rh);
        e.hi = s.hi; e.lo = s.lo; e.hi1 = s.hi1; e.lo1 = s.lo1;
        memcpy(e.f, s.f, sizeof s.f);
        e.acc = s.acc; e.cond = (int)s.cond;
        memcpy(e.vf, s.vf, sizeof s.vf);
        memcpy(e.vacc, s.vacc, sizeof s.vacc);
        e.q = s.q; e.clip = s.clip;
        uint32_t faulted = 0;
        if (setjmp(jb) == 0)
            ee_run(&e, 0x100000);
        else
            faulted = 1;
        memcpy(s.r, e.r, sizeof s.r);
        memcpy(s.rh, e.rh, sizeof s.rh);
        s.hi = e.hi; s.lo = e.lo; s.hi1 = e.hi1; s.lo1 = e.lo1;
        memcpy(s.f, e.f, sizeof s.f);
        s.acc = e.acc; s.cond = (uint32_t)e.cond;
        memcpy(s.vf, e.vf, sizeof s.vf);
        memcpy(s.vacc, e.vacc, sizeof s.vacc);
        s.q = e.q; s.clip = e.clip;
        fwrite(&faulted, 4, 1, out);
        fwrite(&s, sizeof s, 1, out);
        fwrite(mem + 0x200000, 1, 4096, out);
        ee_free(&e);
        cases++;
    }
    fclose(out);
    fprintf(stderr, "%ld cases run\n", cases);
    return 0;
}
