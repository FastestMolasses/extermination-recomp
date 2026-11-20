/* em_aim_fire_missile.c - see em_aim_fire_missile.h. Every address in a
 * comment is the original instruction translated there. */
#include "game/em_aim_fire_missile.h"

#include "game/em_ee_float.h"

#define F_0       UINT32_C(0x00000000)
#define F_1       UINT32_C(0x3F800000)
#define F_4       UINT32_C(0x40800000)
#define F_6       UINT32_C(0x40C00000)
#define F_1_67    UINT32_C(0x3FD5C28F)
#define F_3_34    UINT32_C(0x4055C28F)
#define F_300     UINT32_C(0x43960000)
#define D_0028A56C UINT32_C(0x0028A56C)
#define D_00275B40 UINT32_C(0x00275B40)
#define D_00275BCC UINT32_C(0x00275BCC)
#define D_00810550 UINT32_C(0x00810550)
#define D_00810CB6 UINT32_C(0x00810CB6)
#define SPAD_3B8D UINT32_C(0x70003B8D)
#define V31B0     UINT32_C(0x700031B0)
#define P31D0     UINT32_C(0x700031D0)
#define P31D4     UINT32_C(0x700031D4)
#define V38A0     UINT32_C(0x700038A0)

typedef struct {
    EmAimFireTarget *h;
    uint32_t sp;
} Run;

static void fault(Run *r, int code, uint32_t address)
{
    if (!r->h->fault) {
        r->h->fault = code;
        r->h->fault_function = EM_AIM_FIRE_MISSILE_CALLBACK;
        r->h->fault_address = address;
    }
}

static uint8_t *memory(Run *r, uint32_t address, uint32_t size, int write)
{
    if (r->h->fault) return NULL;
    if (!r->h->map) {
        fault(r, 1, address);
        return NULL;
    }
    uint8_t *p = r->h->map(r->h->context, address, size, write);
    if (!p) fault(r, 2, address);
    return p;
}

static uint32_t readn(Run *r, uint32_t a, unsigned n)
{
    const uint8_t *p = memory(r, a, n, 0);
    uint32_t v = 0;
    if (p)
        for (unsigned i = 0; i < n; ++i) v |= (uint32_t)p[i] << (8 * i);
    return v;
}

static void put(Run *r, uint32_t a, uint32_t v, unsigned n)
{
    uint8_t *p = memory(r, a, n, 1);
    if (!p) return;
    for (unsigned i = 0; i < n; ++i) p[i] = (uint8_t)(v >> (8 * i));
    if (r->h->store) r->h->store(r->h->context, a, n);
}

static uint64_t sx(uint32_t v) { return (uint64_t)(int64_t)(int32_t)v; }

/* One callee: na argument words (a0..a3, t0, t1), nf float arguments. */
static EmAimFireTargetCall call6(Run *r, uint32_t fn, unsigned na, unsigned nf, const uint32_t a[6], uint32_t f12)
{
    EmAimFireTargetCall c = {fn, r->sp, {0, 0, 0, 0, 0, 0, 0}, {f12, 0, 0, 0, 0, 0, 0, 0}, na, nf, 0, 0};
    for (unsigned i = 0; i < na; ++i) c.a[i] = sx(a[i]);
    if (r->h->fault) return c;
    if (!r->h->call) fault(r, 1, fn);
    else if (r->h->call(r->h->context, &c) < 0) fault(r, 3, fn);
    return c;
}

static EmAimFireTargetCall call(Run *r, uint32_t fn, unsigned na, unsigned nf, uint32_t a0, uint32_t a1,
                                uint32_t a2, uint32_t a3, uint32_t f12)
{
    const uint32_t a[6] = {a0, a1, a2, a3, 0, 0};
    return call6(r, fn, na, nf, a, f12);
}

/* The first bone slot, *D_00275B40 (the node's own +0x110 in the walk). */
static uint32_t slot0(Run *r) { return readn(r, readn(r, D_00275B40, 4), 4); }

/* 0018B42C: the model, the slots, the trail, the sound and the flight. */
static void state0(Run *r, uint32_t e)
{
    const uint32_t bank = readn(r, D_0028A56C, 4);                   /* 0018B430 */
    if (r->h->fault) return;
    const uint32_t model = (uint32_t)call(r, 0x001C6120u, 2, 0, bank, 0x25, 0, 0, 0).v0;   /* 0018B434 */
    (void)call(r, 0x001CA6E0u, 2, 0, e, model, 0, 0, 0);             /* 0018B440 */
    const uint32_t m44 = readn(r, e + 0x44, 4);                      /* 0018B44C */
    if (r->h->fault) return;
    const uint32_t count = (uint32_t)call(r, 0x001C6150u, 1, 0, m44, 0, 0, 0, 0).v0;   /* 0018B448 */
    put(r, e + 0xC, count, 1);                                       /* 0018B450 */
    const int32_t free_slots = (int16_t)readn(r, D_00275BCC, 2);     /* 0018B454 */
    uint32_t n = readn(r, e + 0xC, 1);                               /* 0018B458 */
    if (r->h->fault) return;
    if (free_slots < (int32_t)n) return;                             /* 0018B45C */
    for (uint32_t i = 0;; ++i) {                                     /* 0018B488 */
        n = readn(r, e + 0xC, 1);
        if (r->h->fault) return;
        if ((int32_t)i >= (int32_t)n) break;
        const uint32_t slot = (uint32_t)call(r, 0x001AF780u, 0, 0, 0, 0, 0, 0, 0).v0;   /* 0018B474 */
        put(r, e + 0x110 + 4 * i, slot, 4);                          /* 0018B47C */
        if (r->h->fault) return;
    }
    put(r, e + 9, n, 1);                                             /* 0018B498 */
    (void)call(r, 0x001CB5B0u, 1, 0, readn(r, e + 0xC, 1), 0, 0, 0, 0);   /* 0018B49C */
    (void)call(r, 0x001C62C0u, 1, 0, e, 0, 0, 0, 0);                 /* 0018B4A4 */
    put(r, e + 4, readn(r, e + 4, 1) + 1, 1);                        /* 0018B4C8 */
    (void)call(r, 0x00103230u, 2, 1, e + 0xA0, e + 0x70, 0, 0, F_6); /* 0018B4C4 */
    (void)call(r, 0x001028D0u, 3, 0, e + 0xA0, e + 0xB0, e + 0xA0, 0, 0);   /* 0018B4D4 */
    const uint32_t trail = (uint32_t)call(r, 0x001EFE00u, 2, 0, 0x80000038u, e, 0, 0, 0).v0;   /* 0018B4E4 */
    put(r, e + 0x20, trail, 4);                                      /* 0018B4EC */
    const uint32_t track = (uint32_t)call(r, 0x001FBD50u, 3, 1, e, 0x5DE, 0, 0, F_300).v0;   /* 0018B500 */
    put(r, e + 0x1F0, track, 1);                                     /* 0018B508 */
    const uint32_t w110 = readn(r, e + 0x110, 4);                    /* 0018B510 */
    if (r->h->fault) return;
    (void)call(r, 0x001029C0u, 1, 0, w110, 0, 0, 0, 0);              /* 0018B50C */
    for (unsigned k = 0; k < 12; ++k) {                              /* 0018B514 */
        const uint32_t v = readn(r, D_00810550 + 4 * k, 4);
        const uint32_t s = slot0(r);
        put(r, s + 0x90 + 4 * k, v, 4);
    }
    const uint32_t kind = readn(r, e + 0xD, 1);                      /* 0018B604 */
    if (r->h->fault) return;
    const uint32_t blast = kind == 0 ? 0x118 : kind == 1 ? 0xB4 : 0x17C;
    const uint32_t scale = kind == 1 ? F_3_34 : F_1_67;
    const uint32_t life = kind == 0 ? 0xB3 : kind == 1 ? 0x59 : 0x5A;
    put(r, e + 0x34, blast, 2);                                      /* 0018B614 / 0018B64C / 0018B678 */
    (void)call(r, 0x00103230u, 2, 1, e + 0x70, e + 0x70, 0, 0, scale);   /* 0018B628 / 0018B660 / 0018B68C */
    put(r, e + 0x28, life, 2);                                       /* 0018B638 / 0018B670 / 0018B69C */
}

/* 0018B744: the segment, its hit response, the matrix and the draw. */
static void flight(Run *r, uint32_t e)
{
    const uint32_t hit = (uint32_t)call(r, 0x0019A570u, 4, 0, e + 0xA0, e + 0xB0, 7, 0x20, 0).v0;   /* 0018B750 */
    if (r->h->fault) return;
    if (hit) {
        (void)call(r, 0x001031E0u, 2, 0, V38A0, V31B0, 0, 0, 0);    /* 0018B76C */
        put(r, V38A0 + 0xC, F_1, 4);                                 /* 0018B77C */
        (void)call(r, 0x00102948u, 2, 0, e + 0xB0, V38A0, 0, 0, 0); /* 0018B788 */
        if (hit - 1u < 2u) {                                         /* 0018B794 */
            const uint32_t q = readn(r, P31D4, 4);                   /* 0018B7A4 */
            const uint32_t kind = q ? readn(r, q, 1) : 0;            /* 0018B7B0 */
            if (r->h->fault) return;
            if (kind) {
                const uint32_t cls = readn(r, q + 2, 1);             /* 0018B7BC */
                if (r->h->fault) return;
                if ((cls & ~UINT32_C(0xE0)) == 2) {                  /* 0018B7CC */
                    if (kind == 1) {                                 /* 0018B7D8 */
                        const uint32_t grid = readn(r, P31D0, 4);    /* 0018B7E4 */
                        const uint32_t damage = (uint32_t)(int32_t)(int16_t)readn(r, e + 0x34, 2);   /* 0018B7EC */
                        const uint32_t word = readn(r, grid + 0x1C, 4);   /* 0018B7F8 */
                        const uint32_t a[6] = {q, V38A0, e + 0xC0, word, 0x2000, damage};
                        if (r->h->fault) return;
                        (void)call6(r, 0x001B41F0u, 6, 0, a, 0);     /* 0018B7FC */
                    }
                } else {
                    put(r, q + 0x36, readn(r, e + 0x34, 2), 2);      /* 0018B814 */
                    (void)call(r, 0x00102948u, 2, 0, q + 0x70, e + 0xC0, 0, 0, 0);   /* 0018B818 */
                }
            }
        }
        put(r, e + 4, 2, 1);                                         /* 0018B828 */
    } else {
        const uint32_t probe = (uint32_t)call(r, 0x0019B6C0u, 2, 0, e + 0xA0, e + 0xB0, 0, 0, 0).v0;   /* 0018B830 */
        if (r->h->fault) return;
        if (probe) {
            (void)call(r, 0x001031E0u, 2, 0, e + 0xB0, V31B0, 0, 0, 0);   /* 0018B848 */
            const uint32_t grid = readn(r, P31D0, 4);                /* 0018B854 */
            const uint32_t surface = readn(r, grid + 0x1A, 1);       /* 0018B85C */
            if (r->h->fault) return;
            if (surface == 0x5B)                                     /* 0018B860 */
                (void)call(r, 0x001E8B90u, 1, 1, e + 0xB0, 0, 0, 0, F_4);   /* 0018B870 */
            put(r, e + 4, 2, 1);                                     /* 0018B87C */
        }
    }
    for (unsigned i = 0; i < 4; ++i)                                 /* 0018B880 */
        put(r, e + 0xA0 + 4 * i, readn(r, e + 0xB0 + 4 * i, 4), 4);
    (void)call(r, 0x001C94B0u, 4, 0, e + 0xD0, e + 0xB0, e + 0xC0, e + 0x60, 0);   /* 0018B8AC */
    for (unsigned i = 0; i < 4; ++i) {                               /* 0018B8B4 */
        const uint32_t v = readn(r, e + 0xB0 + 4 * i, 4);
        const uint32_t s = slot0(r);
        put(r, s + 0xC0 + 4 * i, v, 4);
    }
    const uint32_t method = readn(r, e + 0x4C, 4);                   /* 0018B8F4 */
    if (r->h->fault) return;
    (void)call(r, method, 1, 0, e, 0, 0, 0, 0);                      /* 0018B8F8 */
}

int em_aim_fire_missile_0018B3E0(EmAimFireTarget *h, uint32_t node)
{
    if (!h || h->fault) return -1;
    Run run = {h, h->sp - 0x40}, *r = &run;
    const uint32_t e = node;
    const uint32_t state = readn(r, e + 4, 1);                       /* 0018B3F4 */
    if (h->fault) return -1;
    switch (state) {
    case 0:
        state0(r, e);
        break;
    case 1: {
        if (readn(r, SPAD_3B8D, 1) != 0) {                           /* 0018B6A4 */
            const uint32_t trail = readn(r, e + 0x20, 4);            /* 0018B6B0 */
            if (h->fault) return -1;
            put(r, trail + 4, 2, 1);                                 /* 0018B6B8 */
            (void)call(r, 0x0011A070u, 1, 0, readn(r, e + 0x1F0, 1), 0, 0, 0, 0);   /* 0018B6C8 */
            put(r, D_00810CB6, 0, 1);                                /* 0018B6D8 */
            put(r, e + 4, 3, 1);                                     /* 0018B6E0 */
            break;
        }
        const int32_t timer = (int16_t)readn(r, e + 0x28, 2);        /* 0018B6E4 */
        if (h->fault) return -1;
        put(r, e + 0x28, (uint32_t)(timer - 1), 2);                  /* 0018B6F0 */
        if (timer == 0) put(r, e + 4, 2, 1);                         /* 0018B6F8 */
        else if (readn(r, D_00810CB6, 1) == 2) put(r, e + 4, 2, 1);  /* 0018B700 / 0018B710 */
        else
            for (unsigned i = 0; i < 3; ++i) {                       /* 0018B714 */
                const uint32_t v = readn(r, e + 0x70 + 4 * i, 4);
                const uint32_t p = readn(r, e + 0xB0 + 4 * i, 4);
                put(r, e + 0xB0 + 4 * i, em_ee_add_bits(p, v), 4);
            }
        if (h->fault) return -1;
        flight(r, e);
        break;
    }
    case 2: {
        put(r, e + 4, state + 1, 1);                                 /* 0018B90C */
        const uint32_t trail = readn(r, e + 0x20, 4);                /* 0018B910 */
        if (h->fault) return -1;
        put(r, trail + 4, 2, 1);                                     /* 0018B918 */
        (void)call(r, 0x0011A070u, 1, 0, readn(r, e + 0x1F0, 1), 0, 0, 0, 0);   /* 0018B928 */
        for (unsigned i = 0; i < 4; ++i) put(r, V38A0 + 4 * i, 0, 4);   /* 0018B934 */
        const uint32_t kind = readn(r, e + 0xD, 1);                  /* 0018B950 */
        if (h->fault) return -1;
        (void)call(r, 0x001EFFD0u, 4, 1, 0x8000006Au, e + 0xB0, V38A0, kind, F_0);   /* 0018B968 */
        (void)call(r, 0x001FBD50u, 3, 1, e, 0x5DF, 0, 0, F_300);     /* 0018B980 */
        put(r, D_00810CB6, 0, 1);                                    /* 0018B990 */
        break;
    }
    case 3:
        (void)call(r, 0x001AFC10u, 1, 0, e, 0, 0, 0, 0);             /* 0018B994 */
        break;
    default:
        break;
    }
    return h->fault ? -1 : 0;
}
