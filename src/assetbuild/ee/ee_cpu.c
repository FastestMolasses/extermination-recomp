/* ee_cpu.c - the EE interpreter (ee_cpu.h). Each rule follows the Python core it ports
 * (tools/test_player_slide_reference.py EE.execute / cop1 / cop2 / mmi / branch / run, with
 * test_render_verify_rest_reference.RvrEE and export_disc_state.DiscEE); instruction encodings
 * per the EE Core Instruction Set Manual (Sony), COP1 and VU0 macro arithmetic per ee_float.c. */
#include "ee_cpu.h"
#include "ee_float.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define M32 0xFFFFFFFFull

static void failf(ee_cpu *e, const char *fmt, ...) __attribute__((noreturn, format(printf, 2, 3)));
#include <stdarg.h>
static void failf(ee_cpu *e, const char *fmt, ...)
{
    char msg[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    e->fail(e->fail_ud, msg);
    abort();   /* fail does not return */
}

static uint64_t sx32(uint64_t v)
{
    v &= M32;
    return (v & 0x80000000u) ? (v | 0xFFFFFFFF00000000ull) : v;
}

void ee_init(ee_cpu *e, uint8_t *mem, uint8_t *stack, void (*fail)(void *, const char *), void *ud)
{
    memset(e, 0, sizeof *e);
    e->mem = mem;
    e->stack = stack;
    memset(stack, 0, EE_STACK);
    e->vf[0][3] = 0x3F800000u;
    e->limit = 50000000;
    e->r[28] = 0x27D370;
    e->r[29] = EE_STACK_TOP;
    e->fail = fail;
    e->fail_ud = ud;
}

void ee_free(ee_cpu *e)
{
    free(e->kicks);
    e->kicks = NULL;
    e->nkicks = e->capkicks = 0;
}

static unsigned hslot(uint32_t pc) { return (pc >> 2) * 2654435761u % EE_HOOKS; }

void ee_hook_set(ee_cpu *e, uint32_t pc, ee_hook_fn fn, void *ud)
{
    unsigned i = hslot(pc);
    for (int k = 0; k < EE_HOOKS; k++, i = (i + 1) % EE_HOOKS) {
        if (e->hooks[i].fn && e->hooks[i].pc != pc)
            continue;
        if (!e->hooks[i].fn) {
            if (e->nhooks + 1 >= EE_HOOKS)
                failf(e, "too many hooks");
            e->nhooks++;
        }
        e->hooks[i] = (ee_hook){ pc, fn, ud };
        return;
    }
    failf(e, "hook table full");
}

static ee_hook *hook_at(ee_cpu *e, uint32_t pc)
{
    if (!e->nhooks)
        return NULL;
    unsigned i = hslot(pc);
    for (int k = 0; k < EE_HOOKS; k++, i = (i + 1) % EE_HOOKS) {
        if (!e->hooks[i].fn)
            return NULL;
        if (e->hooks[i].pc == pc)
            return &e->hooks[i];
    }
    return NULL;
}

void ee_hook_clear(ee_cpu *e, uint32_t pc)
{
    /* rebuild without pc (keeps the probe chains valid) */
    ee_hook old[EE_HOOKS];
    memcpy(old, e->hooks, sizeof old);
    memset(e->hooks, 0, sizeof e->hooks);
    e->nhooks = 0;
    for (int i = 0; i < EE_HOOKS; i++)
        if (old[i].fn && old[i].pc != pc)
            ee_hook_set(e, old[i].pc, old[i].fn, old[i].ud);
}

/* ---- memory (EE._where; DiscEE's hardware window first) ---- */

static uint8_t *where(ee_cpu *e, uint64_t address, int size)
{
    uint32_t a = (uint32_t)address;
    if (a >= 0x70000000u && a < 0x70004000u) {
        if (a - 0x70000000u + (uint32_t)size > EE_SPAD)
            failf(e, "scratchpad access 0x%x + %d runs past its end", a, size);
        return e->spad + (a - 0x70000000u);
    }
    if (a >= 0x7F000000u && a < 0x7F100000u) {
        if (a - 0x7F000000u + (uint32_t)size > EE_STACK)
            failf(e, "stack access 0x%x + %d runs past its end", a, size);
        return e->stack + (a - 0x7F000000u);
    }
    if (a < 0x40000000u) {
        uint32_t at = a & 0x1FFFFFF;
        if (at + (uint32_t)size > EE_RAM)
            failf(e, "RAM access 0x%x + %d runs past its end", a, size);
        return e->mem + at;
    }
    failf(e, "address 0x%x is outside the modelled memory", a);
}

static int dmac_reg(uint32_t a, int *ch, int *reg)
{
    uint32_t base = a & ~0xFFu, r = a & 0xFF;
    int c = base == 0x10008000u ? 0 : base == 0x10009000u ? 1 : base == 0x1000A000u ? 2 : -1;
    if (c < 0 || (r != 0 && r != 0x10 && r != 0x20 && r != 0x30))
        return 0;
    *ch = c;
    *reg = (int)(r >> 4);
    return 1;
}

static int is_hw(ee_cpu *e, uint64_t address)
{
    uint32_t a = (uint32_t)address;
    return e->dmac_model && a >= 0x10000000u && a < 0x20000000u;
}

uint64_t ee_load(ee_cpu *e, uint64_t address, int size)
{
    if (is_hw(e, address)) {
        int ch, reg;
        if (!dmac_reg((uint32_t)address, &ch, &reg) || size != 4)
            failf(e, "hardware read 0x%x is not modelled", (uint32_t)address);
        uint32_t v = e->dmac[ch][reg];
        return reg == 0 ? (v & ~0x100u) : v;
    }
    const uint8_t *p = where(e, address, size);
    uint64_t v = 0;
    for (int i = size - 1; i >= 0; i--)
        v = (v << 8) | p[i];
    return v;
}

void ee_save(ee_cpu *e, uint64_t address, uint64_t value, int size)
{
    if (is_hw(e, address)) {
        int ch, reg;
        if (!dmac_reg((uint32_t)address, &ch, &reg) || size != 4)
            failf(e, "hardware write 0x%x is not modelled", (uint32_t)address);
        uint32_t v = (uint32_t)value;
        e->dmac[ch][reg] = v;
        if (reg == 0 && (v & 0x100)) {
            if (ch == 1 && !(v & 1))
                failf(e, "VIF1 kick to memory");
            if (e->nkicks == e->capkicks) {
                e->capkicks = e->capkicks ? e->capkicks * 2 : 64;
                e->kicks = realloc(e->kicks, e->capkicks * sizeof *e->kicks);
                if (!e->kicks)
                    failf(e, "out of memory");
            }
            e->kicks[e->nkicks++] = (ee_kick){ ch, v, e->dmac[ch][1], e->dmac[ch][2], e->dmac[ch][3] };
        }
        return;
    }
    uint8_t *p = where(e, address, size);
    for (int i = 0; i < size; i++)
        p[i] = (uint8_t)(value >> (8 * i));
}

uint32_t ee_u32(const ee_cpu *e, uint32_t address)
{
    const uint8_t *p = e->mem + (address & 0x1FFFFFF);
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* ---- VU0 macro (EE.macro, RvrEE's VCLIPW) ---- */

static double flt(uint32_t w)
{
    uint32_t exponent = w & 0x7F800000u;
    if (!exponent)
        return (w & 0x80000000u) ? -0.0 : 0.0;
    if (exponent == 0x7F800000u) {
        double v = ldexp(1.0 + (double)(w & 0x7FFFFF) / 8388608.0, 128);
        return (w & 0x80000000u) ? -v : v;
    }
    float f;
    memcpy(&f, &w, 4);
    return (double)f;
}

static void macro(ee_cpu *e, uint32_t word)
{
    int op = word & 63, fs = word >> 11 & 31, ft = word >> 16 & 31, fd = word >> 6 & 31;
    int mask = word >> 21 & 15;
    if (op >= 60 && ((((word >> 6) & 31) << 2) | (op & 3)) == 0x1F) {   /* clip test of x, y, z against |w| */
        double w = fabs(flt(e->vf[ft][3]));
        double x[3];
        for (int i = 0; i < 3; i++)
            x[i] = flt(e->vf[fs][i]);
        uint32_t f = (uint32_t)(x[0] > w) | (uint32_t)(x[0] < -w) << 1 | (uint32_t)(x[1] > w) << 2 |
                     (uint32_t)(x[1] < -w) << 3 | (uint32_t)(x[2] > w) << 4 | (uint32_t)(x[2] < -w) << 5;
        e->clip = ((e->clip << 6) | f) & 0xFFFFFF;
        return;
    }
    uint32_t x[4], y[4], acc[4], res[4];
    memcpy(x, e->vf[fs], sizeof x);
    memcpy(y, e->vf[ft], sizeof y);
    memcpy(acc, e->vacc, sizeof acc);
    int has[4] = { 0, 0, 0, 0 };
    int destination = fd, accumulate = 0, kind = -1, bc = -1, swz = 0;
    if (op < 4) { kind = VU_ADDBC; bc = op; }
    else if (op < 8) { kind = VU_SUBBC; bc = op - 4; }
    else if (op < 12) { kind = VU_MADDBC; bc = op - 8; }
    else if (op >= 24 && op < 28) { kind = VU_MULBC; bc = op - 24; }
    else if (op == 28) kind = VU_MULQ;
    else if (op == 32) kind = VU_ADDQ;
    else if (op == 40) kind = VU_ADD;
    else if (op == 42) kind = VU_MUL;
    else if (op == 44) kind = VU_SUB;
    else if (op == 46) { kind = VU_OPMSUB; swz = 1; }
    else if (op >= 60) {
        int special = (((word >> 6) & 31) << 2) | (op & 3);
        destination = ft;
        if (special == 0x30 || special == 0x31) {                       /* copy, or copy rotated by one lane */
            uint32_t raw[4];
            for (int i = 0; i < 4; i++)
                raw[i] = e->vf[fs][special == 0x31 ? (i + 1) % 4 : i];
            for (int lane = 0; lane < 4; lane++)
                if ((mask & (8 >> lane)) && ft)
                    e->vf[ft][lane] = raw[lane];
            return;
        }
        if (special >= 0x18 && special <= 0x1B) { kind = VU_MULABC; bc = special - 0x18; accumulate = 1; }
        else if (special >= 0x08 && special <= 0x0B) { kind = VU_MADDABC; bc = special - 0x08; accumulate = 1; }
        else if (special == 0x2E) { kind = VU_OPMULA; swz = 1; accumulate = 1; }
        else if (special == 0x39) {                                     /* Q = square root */
            e->q = vu_sqrt(y[word >> 23 & 3]);
            return;
        } else if (special == 0x38) {                                   /* Q = quotient */
            int fsf = word >> 21 & 3, ftf = word >> 23 & 3;
            if (vu_div(x[fsf], y[ftf], fsf, ftf, &e->q))
                failf(e, "vdiv fsf=%d ftf=%d does not occur in the original", fsf, ftf);
            return;
        } else if (special == 0x3B || special == 0x2F)                 /* waits: no effect */
            return;
        else
            failf(e, "VU special 0x%x (word 0x%08x) the model does not define", special, word);
    } else
        failf(e, "VU op %d (word 0x%08x) the model does not define", op, word);
    static const int sw_s[3] = { 1, 2, 0 }, sw_t[3] = { 2, 0, 1 };
    for (int i = 0; i < 4; i++) {
        if (!(mask & (8 >> i)) || (swz && i >= 3))
            continue;
        uint32_t s = swz ? x[sw_s[i]] : x[i];
        uint32_t t = swz ? y[sw_t[i]] : bc >= 0 ? y[bc] : (kind == VU_MULQ || kind == VU_ADDQ) ? e->q : y[i];
        if (vu_lane(kind, mask, bc, s, t, acc[i], &res[i]))
            failf(e, "%s dest=0x%x bc=%d does not occur in the original", vu_op_names[kind], mask, bc);
        has[i] = 1;
    }
    for (int i = 0; i < 4; i++) {
        if (!has[i])
            continue;
        if (accumulate)
            e->vacc[i] = res[i];
        else if (destination)
            e->vf[destination][i] = res[i];
    }
}

/* ---- COP1 / COP2 / MMI ---- */

static void cop1(ee_cpu *e, uint32_t word, uint32_t pc)
{
    int rs = word >> 21 & 31, rt = word >> 16 & 31, fs = word >> 11 & 31, fd = word >> 6 & 31;
    if (rs == 0) {                                   /* FPR to GPR */
        if (rt)
            e->r[rt] = sx32(e->f[fs]);
        return;
    }
    if (rs == 4) {                                   /* GPR to FPR */
        e->f[fs] = (uint32_t)e->r[rt];
        return;
    }
    if (rs == 2) {                                   /* FPU control read: 0 */
        if (rt)
            e->r[rt] = 0;
        return;
    }
    if (rs == 6)                                     /* FPU control write: ignored */
        return;
    uint32_t a = e->f[fs], b = e->f[rt];
    int fn = word & 63;
    if (rs == 20) {
        if (fn == 32) {
            e->f[fd] = eef_cvt_s_w(a);
            return;
        }
        failf(e, "COP1.W function %d at 0x%x is not measured", fn, pc);
    }
    if (rs != 16)
        failf(e, "COP1 rs %d at 0x%x", rs, pc);
    switch (fn) {
    case 0: e->f[fd] = eef_add(a, b); return;
    case 1: e->f[fd] = eef_sub(a, b); return;
    case 2: e->f[fd] = eef_mul(a, b); return;
    case 3: e->f[fd] = eef_div(a, b); return;
    case 24: e->acc = eef_add(a, b); return;
    case 25: e->acc = eef_sub(a, b); return;
    case 26: e->acc = eef_mul(a, b); return;
    case 28: e->f[fd] = eef_madd(e->acc, a, b); return;
    case 29: e->f[fd] = eef_msub(e->acc, a, b); return;
    case 6: e->f[fd] = a; return;
    case 7: e->f[fd] = eef_neg(a); return;
    case 36: e->f[fd] = eef_cvt_w_s(a); return;
    case 48: e->cond = 0; return;
    case 50: e->cond = eef_c_eq(a, b); return;
    case 52: e->cond = eef_c_lt(a, b); return;
    case 54: e->cond = eef_c_le(a, b); return;
    default: failf(e, "COP1.S function %d at 0x%x is not measured", fn, pc);
    }
}

static void cop2(ee_cpu *e, uint32_t word, uint32_t pc)
{
    int rs = word >> 21 & 31, rt = word >> 16 & 31, rd = word >> 11 & 31;
    if (rs == 2 || rs == 6) {                        /* VU0 control registers: CLIP only */
        if (rd != 18)
            failf(e, "cfc2/ctc2 register %d at 0x%x", rd, pc);
        if (rs == 2) {
            if (rt)
                e->r[rt] = e->clip;
        } else
            e->clip = (uint32_t)(e->r[rt] & 0xFFFFFF);
        return;
    }
    if (rs == 1) {                                   /* VF to 128-bit GPR */
        if (rt) {
            e->r[rt] = (uint64_t)e->vf[rd][0] | (uint64_t)e->vf[rd][1] << 32;
            e->rh[rt] = (uint64_t)e->vf[rd][2] | (uint64_t)e->vf[rd][3] << 32;
        }
        return;
    }
    if (rs == 5) {                                   /* 128-bit GPR to VF */
        if (rd) {
            uint64_t lo = e->r[rt], hi = e->rh[rt];
            e->vf[rd][0] = (uint32_t)lo;
            e->vf[rd][1] = (uint32_t)(lo >> 32);
            e->vf[rd][2] = (uint32_t)hi;
            e->vf[rd][3] = (uint32_t)(hi >> 32);
        }
        return;
    }
    if (rs >= 16) {
        macro(e, word);
        return;
    }
    failf(e, "COP2 rs %d at 0x%x", rs, pc);
}

static void put128(ee_cpu *e, int rd, uint64_t lo, uint64_t hi)
{
    if (rd) {
        e->r[rd] = lo;
        e->rh[rd] = hi;
    }
}

static void mmi(ee_cpu *e, uint32_t word, uint32_t pc)
{
    int rs = word >> 21 & 31, rt = word >> 16 & 31, rd = word >> 11 & 31;
    int fn = word & 63, sub = word >> 6 & 31;
    uint64_t al = e->r[rs], ah = e->rh[rs], bl = e->r[rt], bh = e->rh[rt];
    if (fn == 0x18) {                                                  /* pipeline-1 multiply */
        int64_t p = (int64_t)(int32_t)(uint32_t)e->r[rs] * (int64_t)(int32_t)(uint32_t)e->r[rt];
        e->lo1 = sx32((uint64_t)p);
        e->hi1 = sx32((uint64_t)p >> 32);
        if (rd)
            e->r[rd] = e->lo1;
    } else if (fn == 0x28 && sub == 0x18) {                            /* bytes added with unsigned saturation */
        uint64_t out[2] = { 0, 0 }, a[2] = { al, ah }, b[2] = { bl, bh };
        for (int h = 0; h < 2; h++)
            for (int i = 0; i < 8; i++) {
                unsigned s = (unsigned)((a[h] >> 8 * i) & 255) + (unsigned)((b[h] >> 8 * i) & 255);
                out[h] |= (uint64_t)(s > 255 ? 255 : s) << 8 * i;
            }
        put128(e, rd, out[0], out[1]);
    } else if (fn == 0x29 && sub == 0x12) put128(e, rd, al | bl, ah | bh);           /* 128-bit or */
    else if (fn == 0x29 && sub == 0x13) put128(e, rd, ~(al | bl), ~(ah | bh));       /* 128-bit nor */
    else if (fn == 0x09 && sub == 0x12) put128(e, rd, al & bl, ah & bh);             /* 128-bit and */
    else if (fn == 0x09 && sub == 0x13) put128(e, rd, al ^ bl, ah ^ bh);             /* 128-bit xor */
    else if (fn == 0x09 && sub == 0x0E) put128(e, rd, bl, al);                       /* low doublewords joined */
    else if (fn == 0x29 && sub == 0x0E) put128(e, rd, ah, bh);                       /* high doublewords joined */
    else if ((fn == 0x08 || fn == 0x28) && sub == 0x12) {                            /* words interleaved, low or high half */
        uint64_t a = fn == 0x08 ? al : ah, b = fn == 0x08 ? bl : bh;
        put128(e, rd, (b & M32) | (a & M32) << 32, (b >> 32) | (a >> 32) << 32);
    } else if (fn == 0x29 && sub == 0x1B) {                                          /* halfword 0 of each half repeated */
        uint64_t lo = bl & 0xFFFF, hi = bh & 0xFFFF;
        put128(e, rd, lo * 0x0001000100010001ull, hi * 0x0001000100010001ull);
    } else
        failf(e, "MMI 0x%x/0x%x at 0x%x", fn, sub, pc);
}

/* ---- one non-branch instruction (EE.execute) ---- */

static void execute(ee_cpu *e, uint32_t word, uint32_t pc)
{
    uint64_t *r = e->r;
    int op = word >> 26, rs = word >> 21 & 31, rt = word >> 16 & 31, rd = word >> 11 & 31;
    uint32_t imm = word & 0xFFFF;
    int64_t simm = (int16_t)imm;
    uint64_t v;
    if (op == 0) {
        int fn = word & 63, sa = word >> 6 & 31;
        uint64_t a = r[rs], b = r[rt];
        switch (fn) {
        case 0: v = sx32((b & M32) << sa); break;
        case 2: v = sx32((b & M32) >> sa); break;
        case 3: v = sx32((uint64_t)((int32_t)(uint32_t)b >> sa)); break;
        case 4: v = sx32((b & M32) << (a & 31)); break;
        case 6: v = sx32((b & M32) >> (a & 31)); break;
        case 7: v = sx32((uint64_t)((int32_t)(uint32_t)b >> (a & 31))); break;
        case 10: v = b == 0 ? a : r[rd]; break;
        case 11: v = b != 0 ? a : r[rd]; break;
        case 15: return;
        case 16: v = e->hi; break;
        case 18: v = e->lo; break;
        case 20: v = b << (a & 63); break;
        case 22: v = b >> (a & 63); break;
        case 23: v = (uint64_t)((int64_t)b >> (a & 63)); break;
        case 24: case 25: {
            uint64_t p = fn == 24 ? (uint64_t)((int64_t)(int32_t)(uint32_t)a * (int64_t)(int32_t)(uint32_t)b)
                                  : (a & M32) * (b & M32);
            e->lo = sx32(p);
            e->hi = sx32(p >> 32);
            v = e->lo;
            break;
        }
        case 26: {
            int64_t x = (int32_t)(uint32_t)a, y = (int32_t)(uint32_t)b;
            if (y) {
                int64_t q = x / y;     /* C truncates, as the Python's abs()-based quotient */
                e->lo = sx32((uint64_t)q);
                e->hi = sx32((uint64_t)(x - q * y));
            }
            return;
        }
        case 27: {
            uint64_t x = a & M32, y = b & M32;
            if (y) {
                e->lo = sx32(x / y);
                e->hi = sx32(x % y);
            }
            return;
        }
        case 32: case 33: v = sx32(a + b); break;
        case 34: case 35: v = sx32(a - b); break;
        case 36: v = a & b; break;
        case 37: v = a | b; break;
        case 38: v = a ^ b; break;
        case 39: v = ~(a | b); break;
        case 42: v = (int64_t)a < (int64_t)b; break;
        case 43: v = a < b; break;
        case 44: case 45: v = a + b; break;
        case 46: case 47: v = a - b; break;
        case 56: v = b << sa; break;
        case 58: v = b >> sa; break;
        case 59: v = (uint64_t)((int64_t)b >> sa); break;
        case 60: v = b << (sa + 32); break;
        case 62: v = b >> (sa + 32); break;
        case 63: v = (uint64_t)((int64_t)b >> (sa + 32)); break;
        default: failf(e, "SPECIAL function %d at 0x%x", fn, pc);
        }
        if (rd)
            r[rd] = v;
        return;
    }
    uint64_t ea = r[rs] + (uint64_t)simm;
    switch (op) {
    case 8: case 9: v = sx32(r[rs] + (uint64_t)simm); break;
    case 10: v = (int64_t)r[rs] < simm; break;
    case 11: v = r[rs] < (uint64_t)simm; break;
    case 12: v = r[rs] & imm; break;
    case 13: v = r[rs] | imm; break;
    case 14: v = r[rs] ^ imm; break;
    case 15: v = sx32((uint64_t)imm << 16); break;
    case 24: case 25: v = r[rs] + (uint64_t)simm; break;
    case 32: v = (uint64_t)(int64_t)(int8_t)ee_load(e, ea, 1); break;
    case 33: v = (uint64_t)(int64_t)(int16_t)ee_load(e, ea, 2); break;
    case 35: v = sx32(ee_load(e, ea, 4)); break;
    case 36: v = ee_load(e, ea, 1); break;
    case 37: v = ee_load(e, ea, 2); break;
    case 39: v = ee_load(e, ea, 4); break;
    case 55: v = ee_load(e, ea, 8); break;
    case 30: {                                                         /* 128-bit load */
        uint64_t at = ea & ~15ull;
        if (rt) {
            r[rt] = ee_load(e, at, 8);
            e->rh[rt] = ee_load(e, at + 8, 8);
        }
        return;
    }
    case 31: {                                                         /* 128-bit store */
        uint64_t at = ea & ~15ull;
        ee_save(e, at, r[rt], 8);
        ee_save(e, at + 8, e->rh[rt], 8);
        return;
    }
    case 40: ee_save(e, ea, r[rt], 1); return;
    case 41: ee_save(e, ea, r[rt], 2); return;
    case 43: ee_save(e, ea, r[rt], 4); return;
    case 63: ee_save(e, ea, r[rt], 8); return;
    case 49: e->f[rt] = (uint32_t)ee_load(e, ea, 4); return;           /* FPR load */
    case 57: ee_save(e, ea, e->f[rt], 4); return;                      /* FPR store */
    case 54: {                                                         /* VF load (vf0 stays constant) */
        uint64_t at = ea & ~15ull;
        for (int i = 0; i < 4; i++)
            e->vf[rt][i] = (uint32_t)ee_load(e, at + 4 * (uint64_t)i, 4);
        if (rt == 0) {
            e->vf[0][0] = e->vf[0][1] = e->vf[0][2] = 0;
            e->vf[0][3] = 0x3F800000u;
        }
        return;
    }
    case 62: {                                                         /* VF store */
        uint64_t at = ea & ~15ull;
        for (int i = 0; i < 4; i++)
            ee_save(e, at + 4 * (uint64_t)i, e->vf[rt][i], 4);
        return;
    }
    case 47: case 51: return;                                          /* cache and prefetch: no effect */
    case 17: cop1(e, word, pc); return;
    case 18: cop2(e, word, pc); return;
    case 28: mmi(e, word, pc); return;
    case 16:
        if (rs == 0) {
            v = 0;
            break;
        }
        return;
    default: failf(e, "opcode %d (word 0x%08x) at 0x%x", op, word, pc);
    }
    if (rt)
        r[rt] = v;
}

/* EE.branch: -1 for a plain instruction, else taken (0/1); *likely */
static int branch(ee_cpu *e, uint32_t word, uint32_t pc, uint32_t *target, int *likely)
{
    int op = word >> 26, rs = word >> 21 & 31, rt = word >> 16 & 31;
    *target = pc + 4 + (uint32_t)((int32_t)(int16_t)(word & 0xFFFF) << 2);
    uint64_t *r = e->r;
    if (op == 4 || op == 5 || op == 20 || op == 21) {
        int taken = r[rs] == r[rt];
        if (op == 5 || op == 21)
            taken = !taken;
        *likely = op >= 20;
        return taken;
    }
    if (op == 6 || op == 7 || op == 22 || op == 23) {
        int64_t value = (int64_t)r[rs];
        *likely = op >= 22;
        return (op == 6 || op == 22) ? value <= 0 : value > 0;
    }
    if (op == 1) {
        if (!(rt <= 3 || (rt >= 0x10 && rt <= 0x13)))
            failf(e, "REGIMM %d at 0x%x", rt, pc);
        int64_t value = (int64_t)r[rs];
        int kind = rt & 3;
        int taken = (kind == 0 || kind == 2) ? value < 0 : value >= 0;
        if (rt & 0x10)
            r[31] = pc + 8;
        *likely = (rt & 2) != 0;
        return taken;
    }
    if (op == 17 && rs == 8) {
        *likely = (rt & 2) != 0;
        return e->cond == (rt & 1);
    }
    return -1;
}

int ee_run(ee_cpu *e, uint32_t pc)
{
    uint64_t steps = 0;
    for (;;) {
        if (pc == EE_RETURN) {
            e->steps += steps;
            return 0;
        }
        ee_hook *h = hook_at(e, pc);
        if (h) {
            if (h->fn(e, h->ud)) {
                e->steps += steps;
                return 1;
            }
            pc = (uint32_t)e->r[31];
            continue;
        }
        if (e->code_hi && (pc < e->code_lo || pc >= e->code_hi))
            failf(e, "0x%x: outside the code under test", pc);
        uint32_t word = (uint32_t)ee_load(e, pc, 4);
        if (++steps > e->limit)
            failf(e, "step limit at 0x%x", pc);
        int op = word >> 26;
        if (op == 2 || op == 3) {
            if (op == 3)
                e->r[31] = pc + 8;
            execute(e, (uint32_t)ee_load(e, pc + 4, 4), pc + 4);
            pc = (pc & 0xF0000000u) | ((word & 0x3FFFFFF) << 2);
            continue;
        }
        if (op == 0 && ((word & 63) == 8 || (word & 63) == 9)) {
            uint32_t target = (uint32_t)e->r[word >> 21 & 31];
            if ((word & 63) == 9) {
                int rd = word >> 11 & 31;
                if (rd)
                    e->r[rd] = pc + 8;
            }
            execute(e, (uint32_t)ee_load(e, pc + 4, 4), pc + 4);
            pc = target;
            continue;
        }
        uint32_t target;
        int likely;
        int taken = branch(e, word, pc, &target, &likely);
        if (taken < 0) {
            execute(e, word, pc);
            pc += 4;
        } else if (taken) {
            execute(e, (uint32_t)ee_load(e, pc + 4, 4), pc + 4);
            pc = target;
        } else if (likely)
            pc += 8;
        else {
            execute(e, (uint32_t)ee_load(e, pc + 4, 4), pc + 4);
            pc += 8;
        }
    }
}

int ee_call(ee_cpu *e, uint32_t entry, const uint32_t *args, int nargs)
{
    for (int i = 0; i < nargs; i++)
        e->r[4 + i] = sx32(args[i]);
    e->r[31] = EE_RETURN;
    return ee_run(e, entry);
}
