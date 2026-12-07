/* ee_float.c - the measured EE float model (ee_float.h), a line-for-line port of the port's
 * tools/ee_float_model.py. Python's unbounded integers become 64-bit words: every significand
 * product, quotient and aligned sum here fits, except a VU sum of operands whose exponents differ
 * by more than 39 bits; there the smaller operand only decides whether the truncated result
 * drops below the larger one, so it is replaced by a sticky 1 below the kept bits (exact under
 * truncation toward zero, the only rounding a sum uses). */
#include "ee_float.h"

#define SIGN 0x80000000u
#define MAXF 0x7F7FFFFFu
#define INF 0x7F800000u
#define QNAN 0x7FC00000u
#define INDEFINITE 0xFFC00000u

static int ex(uint32_t b) { return (int)((b >> 23) & 0xFF); }
static int is_nan(uint32_t b) { return ex(b) == 0xFF && (b & 0x7FFFFF); }
static int is_inf(uint32_t b) { return (b & 0x7FFFFFFF) == INF; }
static int is_zero(uint32_t b) { return ex(b) == 0; }
static uint32_t daz(uint32_t b) { return ex(b) == 0 ? (b & SIGN) : b; }

static int bitlen(uint64_t v)
{
    int n = 0;
    while (v) {
        n++;
        v >>= 1;
    }
    return n;
}

/* _unpack: value = m * 2^e */
static void unpack(uint32_t b, int *s, uint64_t *m, int *e)
{
    *s = (int)(b >> 31);
    if (ex(b) == 0) {
        *m = 0;
        *e = 0;
        return;
    }
    *m = (b & 0x7FFFFF) | 0x800000;
    *e = ex(b) - 150;
}

/* _pack: round sign * mag * 2^exp (mag > 0) to binary32 */
static uint32_t pack(int sign, uint64_t mag, int exp, int nearest, int inexact_below)
{
    int shift = bitlen(mag) - 24;
    uint64_t kept;
    if (shift > 0) {
        kept = mag >> shift;
        uint64_t rest = mag & ((1ull << shift) - 1);
        if (nearest) {
            uint64_t half = 1ull << (shift - 1);
            if (rest > half || (rest == half && (inexact_below || (kept & 1))))
                kept++;
        }
    } else
        kept = mag << -shift;
    exp += shift;
    if (kept >> 24) {
        kept >>= 1;
        exp++;
    }
    int biased = exp + 150;
    if (biased <= 0)
        return (uint32_t)sign << 31;
    if (biased >= 0xFF)
        return ((uint32_t)sign << 31) | MAXF;
    return ((uint32_t)sign << 31) | ((uint32_t)biased << 23) | (uint32_t)(kept & 0x7FFFFF);
}

static uint32_t saturate(uint32_t b)
{
    if (is_nan(b))
        return MAXF;
    if (is_inf(b))
        return (b & SIGN) | MAXF;
    return b;
}

static uint32_t saturate_signed(uint32_t b) { return ex(b) == 0xFF ? (b & SIGN) | MAXF : b; }

static uint32_t exact_sum(uint32_t a, uint32_t b)
{
    int sa, sb, ea, eb;
    uint64_t ma, mb;
    unpack(a, &sa, &ma, &ea);
    unpack(b, &sb, &mb, &eb);
    if (!ma && !mb)
        return (sa && sb) ? SIGN : 0;
    if (!ma)
        return b;
    if (!mb)
        return a;
    /* order so that operand 1 has the larger exponent */
    if (ea < eb) {
        int t = sa; sa = sb; sb = t;
        uint64_t tm = ma; ma = mb; mb = tm;
        t = ea; ea = eb; eb = t;
    }
    int d = ea - eb, base;
    int64_t big, small;
    if (d > 39) {
        big = (int64_t)(ma << 39);
        small = 1;            /* sticky: nonzero, below every kept bit */
        base = ea - 39;
    } else {
        big = (int64_t)(ma << d);
        small = (int64_t)mb;
        base = eb;
    }
    int64_t total = (sa ? -big : big) + (sb ? -small : small);
    if (total == 0)
        return 0;
    return pack(total < 0, (uint64_t)(total < 0 ? -total : total), base, 0, 0);
}

static uint32_t exact_product(uint32_t a, uint32_t b)
{
    int sa, sb, ea, eb;
    uint64_t ma, mb;
    unpack(a, &sa, &ma, &ea);
    unpack(b, &sb, &mb, &eb);
    if (!ma || !mb)
        return (uint32_t)(sa ^ sb) << 31;
    return pack(sa ^ sb, ma * mb, ea + eb, 0, 0);
}

/* (ma << 50) / mb by long division: the quotient is below 2^51 */
static uint32_t quotient(uint32_t a, uint32_t b, int nearest)
{
    int sa, sb, ea, eb;
    uint64_t ma, mb;
    unpack(a, &sa, &ma, &ea);
    unpack(b, &sb, &mb, &eb);
    if (!ma)
        return (uint32_t)(sa ^ sb) << 31;
    uint64_t q = ma / mb, r = ma % mb;
    for (int i = 0; i < 50; i++) {
        r <<= 1;
        q <<= 1;
        if (r >= mb) {
            r -= mb;
            q |= 1;
        }
    }
    return pack(sa ^ sb, q, ea - eb - 50, nearest, r != 0);
}

static uint32_t trim(uint32_t b, int distance)
{
    if (distance >= 25)
        return b & SIGN;
    return b & (0xFFFFFFFFu << (distance - 1));
}

static uint32_t ee_sum(uint32_t a, uint32_t b)
{
    if (ex(a) == 0xFF || ex(b) == 0xFF) {
        if (is_nan(a) || is_nan(b))
            return MAXF;
        if (is_inf(a) && is_inf(b))
            return ((a ^ b) & SIGN) ? MAXF : ((a & SIGN) | MAXF);
        return ((is_inf(a) ? a : b) & SIGN) | MAXF;
    }
    int d = ex(a) - ex(b);
    if (d > 0)
        b = trim(b, d);
    else if (d < 0)
        a = trim(a, -d);
    return exact_sum(a, b);
}

uint32_t eef_add(uint32_t a, uint32_t b) { return ee_sum(daz(a), daz(b)); }
uint32_t eef_sub(uint32_t a, uint32_t b) { return ee_sum(daz(a), daz(b) ^ SIGN); }

static uint32_t ee_raw_product(uint32_t a, uint32_t b)
{
    a = daz(a);
    b = daz(b);
    if (is_nan(a) || is_nan(b))
        return QNAN;
    if (is_inf(a) || is_inf(b)) {
        if (is_zero(a) || is_zero(b))
            return QNAN;
        return ((a ^ b) & SIGN) | INF;
    }
    return exact_product(a, b);
}

uint32_t eef_mul(uint32_t a, uint32_t b) { return saturate(ee_raw_product(a, b)); }

uint32_t eef_div(uint32_t a, uint32_t b)
{
    a = daz(a);
    b = daz(b);
    uint32_t sign = (a ^ b) >> 31;
    if (is_zero(b))
        return (sign << 31) | MAXF;
    if (ex(a) == 0xFF || ex(b) == 0xFF) {
        if (is_nan(a) || is_nan(b) || (is_inf(a) && is_inf(b)))
            return MAXF;
        return is_inf(a) ? ((sign << 31) | MAXF) : (sign << 31);
    }
    return quotient(a, b, 1);
}

uint32_t eef_madd(uint32_t acc, uint32_t a, uint32_t b) { return ee_sum(daz(acc), ee_raw_product(a, b)); }
uint32_t eef_msub(uint32_t acc, uint32_t a, uint32_t b) { return ee_sum(daz(acc), ee_raw_product(a, b) ^ SIGN); }
uint32_t eef_neg(uint32_t a) { return saturate_signed(a) ^ SIGN; }

uint32_t eef_cvt_w_s(uint32_t a)
{
    if (ex(a) >= 158)
        return (a & SIGN) ? 0x80000000u : 0x7FFFFFFFu;
    int s, x;
    uint64_t m;
    unpack(a, &s, &m, &x);
    uint64_t v = x >= 0 ? m << x : (-x >= 64 ? 0 : m >> -x);
    return (uint32_t)(s ? (uint64_t)0 - v : v);
}

uint32_t eef_cvt_s_w(uint32_t i)
{
    if (!i)
        return 0;
    int sign = (int)(i >> 31);
    return pack(sign, sign ? (1ull << 32) - i : i, 0, 0, 0);
}

static int64_t compare_key(uint32_t b)
{
    b = saturate_signed(daz(b));
    return (b & SIGN) ? -(int64_t)(b & 0x7FFFFFFF) : (int64_t)b;
}

int eef_c_eq(uint32_t a, uint32_t b) { return compare_key(a) == compare_key(b); }
int eef_c_lt(uint32_t a, uint32_t b) { return compare_key(a) < compare_key(b); }
int eef_c_le(uint32_t a, uint32_t b) { return compare_key(a) <= compare_key(b); }

/* ---- VU0 macro ---- */

static uint32_t quiet(uint32_t b) { return b | 0x00400000; }

static uint32_t vu_add_raw(uint32_t x, uint32_t y)
{
    x = daz(x);
    y = daz(y);
    if (is_nan(x))
        return quiet(x);
    if (is_nan(y))
        return quiet(y);
    if (is_inf(x) && is_inf(y))
        return ((x ^ y) & SIGN) ? INDEFINITE : x;
    if (is_inf(x))
        return x;
    if (is_inf(y))
        return y;
    return exact_sum(x, y);
}

static uint32_t vu_sub_raw(uint32_t x, uint32_t y)
{
    x = daz(x);
    y = daz(y);
    if (is_nan(x))
        return quiet(x);
    if (is_nan(y))
        return quiet(y);
    return vu_add_raw(x, y ^ SIGN);
}

static uint32_t vu_mul_raw(uint32_t x, uint32_t y)
{
    x = daz(x);
    y = daz(y);
    if (is_nan(x))
        return quiet(x);
    if (is_nan(y))
        return quiet(y);
    if (is_inf(x) || is_inf(y)) {
        if (is_zero(x) || is_zero(y))
            return INDEFINITE;
        return ((x ^ y) & SIGN) | INF;
    }
    return exact_product(x, y);
}

const char *const vu_op_names[VU_NOPS] = { "vadd", "vaddbc", "vaddq", "vsub", "vsubbc", "vmul", "vmulbc",
    "vmulq", "vmulabc", "vmaddbc", "vmaddabc", "vopmula", "vopmsub" };

/* ee_float_model.VU_FORMS: (op, dest, bc (-1: none)) -> clamp fs, clamp t, clamp acc, NaN order */
static const struct { signed char op, dest, bc, cs, ct, ca, order; } FORMS[] = {
    { VU_ADD, 1, -1, 0, 0, 0, 0 }, { VU_ADD, 14, -1, 0, 0, 0, 0 }, { VU_ADD, 15, -1, 0, 0, 0, 0 },
    { VU_ADDBC, 1, 3, 0, 0, 0, 0 }, { VU_ADDBC, 2, 0, 0, 0, 0, 0 }, { VU_ADDBC, 2, 1, 0, 0, 0, 0 },
    { VU_ADDBC, 4, 0, 0, 0, 0, 0 }, { VU_ADDBC, 4, 1, 0, 0, 0, 0 }, { VU_ADDBC, 4, 3, 0, 0, 0, 0 },
    { VU_ADDBC, 8, 0, 0, 0, 0, 0 }, { VU_ADDBC, 8, 1, 0, 0, 0, 0 }, { VU_ADDBC, 8, 2, 0, 0, 0, 0 },
    { VU_ADDBC, 8, 3, 0, 0, 0, 0 }, { VU_ADDBC, 12, 0, 0, 0, 0, 0 },
    { VU_ADDQ, 8, -1, 0, 0, 0, 0 }, { VU_ADDQ, 15, -1, 0, 0, 0, 0 },
    { VU_SUB, 1, -1, 1, 1, 0, 0 }, { VU_SUB, 3, -1, 1, 1, 0, 0 }, { VU_SUB, 8, -1, 0, 0, 0, 0 },
    { VU_SUB, 12, -1, 0, 0, 0, 0 }, { VU_SUB, 13, -1, 0, 0, 0, 0 }, { VU_SUB, 14, -1, 0, 0, 0, 0 },
    { VU_SUB, 15, -1, 1, 1, 0, 0 },
    { VU_SUBBC, 1, 0, 0, 0, 0, 0 }, { VU_SUBBC, 2, 0, 0, 0, 0, 0 }, { VU_SUBBC, 4, 0, 0, 0, 0, 0 },
    { VU_SUBBC, 8, 0, 0, 0, 0, 0 }, { VU_SUBBC, 15, 3, 1, 1, 0, 0 },
    { VU_MUL, 8, -1, 1, 0, 0, 0 }, { VU_MUL, 14, -1, 1, 0, 0, 0 }, { VU_MUL, 15, -1, 1, 1, 0, 0 },
    { VU_MULBC, 1, 0, 1, 0, 0, 0 }, { VU_MULBC, 7, 0, 1, 0, 0, 0 }, { VU_MULBC, 8, 0, 1, 0, 0, 0 },
    { VU_MULBC, 12, 0, 1, 0, 0, 0 }, { VU_MULBC, 14, 0, 1, 0, 0, 0 }, { VU_MULBC, 14, 1, 1, 0, 0, 0 },
    { VU_MULBC, 14, 2, 1, 0, 0, 0 }, { VU_MULBC, 14, 3, 1, 0, 0, 0 }, { VU_MULBC, 15, 0, 1, 1, 0, 0 },
    { VU_MULBC, 15, 3, 1, 1, 0, 0 },
    { VU_MULQ, 2, -1, 1, 0, 0, 0 }, { VU_MULQ, 12, -1, 1, 0, 0, 0 }, { VU_MULQ, 14, -1, 1, 0, 0, 0 },
    { VU_MULQ, 15, -1, 1, 1, 0, 0 },
    { VU_MULABC, 1, 2, 1, 0, 0, 0 }, { VU_MULABC, 14, 0, 1, 0, 0, 0 }, { VU_MULABC, 15, 0, 1, 0, 0, 0 },
    { VU_MULABC, 15, 1, 1, 0, 0, 0 },
    { VU_MADDBC, 1, 3, 1, 1, 1, 0 }, { VU_MADDBC, 14, 0, 1, 0, 0, 1 }, { VU_MADDBC, 14, 2, 1, 0, 0, 1 },
    { VU_MADDBC, 15, 0, 1, 0, 0, 1 }, { VU_MADDBC, 15, 3, 1, 1, 1, 0 },
    { VU_MADDABC, 14, 1, 1, 0, 0, 0 }, { VU_MADDABC, 15, 1, 1, 0, 0, 0 }, { VU_MADDABC, 15, 2, 1, 0, 0, 0 },
    { VU_MADDABC, 15, 3, 1, 0, 0, 0 },
    { VU_OPMULA, 14, -1, 0, 0, 0, 0 }, { VU_OPMSUB, 14, -1, 0, 0, 0, 0 },
};

int vu_lane(int op, int dest, int bc, uint32_t s, uint32_t t, uint32_t acc, uint32_t *out)
{
    int f = -1;
    for (int i = 0; i < (int)(sizeof FORMS / sizeof FORMS[0]); i++)
        if (FORMS[i].op == op && FORMS[i].dest == dest && FORMS[i].bc == bc) {
            f = i;
            break;
        }
    if (f < 0)
        return -1;
    if (FORMS[f].cs)
        s = saturate(s);
    if (FORMS[f].ct)
        t = saturate(t);
    switch (op) {
    case VU_ADD: case VU_ADDBC: case VU_ADDQ:
        *out = vu_add_raw(s, t);
        return 0;
    case VU_SUB: case VU_SUBBC:
        *out = vu_sub_raw(s, t);
        return 0;
    case VU_MUL: case VU_MULBC: case VU_MULQ: case VU_MULABC: case VU_OPMULA:
        *out = vu_mul_raw(s, t);
        return 0;
    default:
        break;
    }
    uint32_t product = vu_mul_raw(s, t);
    if (FORMS[f].ca)
        acc = saturate(acc);
    if (op == VU_MADDBC || op == VU_MADDABC)
        *out = FORMS[f].order ? vu_add_raw(product, acc) : vu_add_raw(acc, product);
    else
        *out = vu_sub_raw(acc, product);   /* VU_OPMSUB */
    return 0;
}

int vu_div(uint32_t a, uint32_t b, int fsf, int ftf, uint32_t *out)
{
    int nan_passes;
    if (fsf == 0 && ftf == 0)
        nan_passes = 0;
    else if (fsf == 3 && (ftf == 0 || ftf == 3))
        nan_passes = 1;
    else
        return -1;
    a = daz(a);
    b = daz(b);
    uint32_t sign = (a ^ b) >> 31;
    if (is_zero(b))
        *out = (sign << 31) | MAXF;
    else if (nan_passes && is_nan(b) && !is_nan(a))
        *out = quiet(b);
    else if (ex(a) == 0xFF || ex(b) == 0xFF) {
        if (is_nan(a) || is_nan(b) || (is_inf(a) && is_inf(b)))
            *out = MAXF;
        else
            *out = is_inf(a) ? ((sign << 31) | MAXF) : (sign << 31);
    } else
        *out = quotient(a, b, 0);
    return 0;
}

/* floor(sqrt(m * 2^60)) for m < 2^26, digit by digit over a 128-bit value held in two words */
static uint64_t isqrt_m60(uint64_t m)
{
    /* n = m << 60: hi = m >> 4, lo = (m & 15) << 60 */
    uint64_t nh = m >> 4, nl = (m & 15) << 60;
    uint64_t root = 0, remh = 0, reml = 0;
    for (int i = 63; i >= 0; i--) {
        /* rem = rem * 4 + the next two bits of n (bits 2i+1, 2i of the 128-bit n) */
        int b1 = 2 * i + 1, b0 = 2 * i;
        uint64_t two = ((b1 >= 64 ? (nh >> (b1 - 64)) : (nl >> b1)) & 1) << 1 |
                       ((b0 >= 64 ? (nh >> (b0 - 64)) : (nl >> b0)) & 1);
        remh = (remh << 2) | (reml >> 62);
        reml = (reml << 2) | two;
        /* trial = root * 4 + 1 (root < 2^43, so it fits one word) */
        uint64_t trial = (root << 2) | 1;
        root <<= 1;
        if (remh || reml >= trial) {
            if (reml < trial)
                remh--;
            reml -= trial;
            root |= 1;
        }
    }
    return root;
}

uint32_t vu_sqrt(uint32_t b)
{
    b = saturate_signed(daz(b)) & 0x7FFFFFFF;
    int s, e;
    uint64_t m;
    unpack(b, &s, &m, &e);
    if (!m)
        return 0;
    if (e & 1) {
        m <<= 1;
        e -= 1;
    }
    /* Python's (e - 60) // 2 floors; e - 60 is even here */
    return pack(0, isqrt_m60(m), (e - 60) / 2, 0, 0);
}
