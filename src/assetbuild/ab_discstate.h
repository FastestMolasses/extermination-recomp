/* ab_discstate.h - the EE state of AREA11's first world frame, built from the disc by executing the
 * original code on the EE interpreter (the port's tools/export_disc_state.py first_frame). */
#ifndef AB_DISCSTATE_H
#define AB_DISCSTATE_H
#include "ab.h"
#include "ee/ee_cpu.h"

typedef struct {
    uint8_t *mem;              /* 32 MB EE RAM (arena) */
    uint8_t spad[EE_SPAD];
    uint32_t nodes[0x101];     /* the actor list after the first tick */
    int nnodes;
    uint32_t freed[0x101];     /* the state-3 nodes their own next tick freed */
    int nfreed;
    ee_kick *kicks;            /* arena copy */
    size_t nkicks;
    int flame_held;            /* times the flame's first tick was held */
    uint64_t steps;
} ab_discstate;

void ab_first_frame(ab_ctx *c, ab_discstate *s);
/* the EE interpreter over an arena RAM image, failing the step on any fault */
void ab_ee_init(ab_ctx *c, ee_cpu *e, uint8_t *mem);
uint32_t ab_jal_return(ab_ctx *c, const ee_cpu *e, uint32_t routine, uint32_t size, uint32_t callee);

#endif
