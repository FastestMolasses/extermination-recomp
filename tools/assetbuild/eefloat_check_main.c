/* eefloat_check_main.c - reads "kind a b c d e expected" lines (hex) that
 * tools/assetbuild/check_eefloat.py writes from the Python model and recomputes each with
 * src/assetbuild/ee/ee_float.c; prints the mismatches and a count. Test tool only. */
#include "ee/ee_float.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    FILE *f = argc > 1 ? fopen(argv[1], "r") : stdin;
    if (!f)
        return 2;
    char kind[16];
    unsigned a, b, c, d, e, want;
    long n = 0, bad = 0;
    while (fscanf(f, "%15s %x %x %x %x %x %x", kind, &a, &b, &c, &d, &e, &want) == 7) {
        unsigned got = 0;
        int rc = 0;
        if (!strcmp(kind, "add")) got = eef_add(a, b);
        else if (!strcmp(kind, "sub")) got = eef_sub(a, b);
        else if (!strcmp(kind, "mul")) got = eef_mul(a, b);
        else if (!strcmp(kind, "div")) got = eef_div(a, b);
        else if (!strcmp(kind, "madd")) got = eef_madd(a, b, c);
        else if (!strcmp(kind, "msub")) got = eef_msub(a, b, c);
        else if (!strcmp(kind, "neg")) got = eef_neg(a);
        else if (!strcmp(kind, "cvtws")) got = eef_cvt_w_s(a);
        else if (!strcmp(kind, "cvtsw")) got = eef_cvt_s_w(a);
        else if (!strcmp(kind, "ceq")) got = (unsigned)eef_c_eq(a, b);
        else if (!strcmp(kind, "clt")) got = (unsigned)eef_c_lt(a, b);
        else if (!strcmp(kind, "cle")) got = (unsigned)eef_c_le(a, b);
        else if (!strcmp(kind, "vsqrt")) got = vu_sqrt(a);
        else if (!strcmp(kind, "vdiv")) rc = vu_div(a, b, (int)c, (int)d, &got);
        else if (!strncmp(kind, "vu", 2)) rc = vu_lane((int)(c >> 8), (int)(c & 0xFF), (int)(signed char)d, a, b, e, &got);
        else {
            fprintf(stderr, "unknown kind %s\n", kind);
            return 2;
        }
        if (rc)
            got = 0xDEADDEAD;
        if (got != want) {
            if (bad < 10)
                printf("MISMATCH %s %08x %08x %08x %08x %08x: C %08x Python %08x\n", kind, a, b, c, d, e, got, want);
            bad++;
        }
        n++;
    }
    printf("%ld cases, %ld mismatches\n", n, bad);
    return bad ? 1 : 0;
}
