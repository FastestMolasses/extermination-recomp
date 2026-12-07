/* ee_cpu.h - the EE interpreter the asset steps run original code on: a C port of the port's
 * Python core (tools/test_player_slide_reference.py EE, extended by test_render_verify_rest_reference
 * RvrEE and export_disc_state DiscEE): GPRs with 128-bit halves, COP1 and VU0 macro on the measured
 * float model (ee_float.c), the MMI subset the original's executed code uses, VCLIPW and the CLIP
 * register, branch-likely and delay slots, hooks by address, and (DiscEE) the three DMAC channels
 * that send EE memory to the VUs / GS. Every unmodelled instruction or address fails the run. */
#ifndef EE_CPU_H
#define EE_CPU_H
#include <stdint.h>
#include <stddef.h>

#define EE_RAM (32u << 20)
#define EE_SPAD 0x4000u
#define EE_STACK 0x100000u
#define EE_RETURN 0x0BADF00Cu
#define EE_STACK_TOP 0x7F0F0000u
#define EE_HOOKS 1024

typedef struct ee_cpu ee_cpu;
/* a hook runs instead of the code at its address; 0: continue at r31, 1: stop every run */
typedef int (*ee_hook_fn)(ee_cpu *e, void *ud);
typedef struct { uint32_t pc; ee_hook_fn fn; void *ud; } ee_hook;
typedef struct { int channel; uint32_t chcr, madr, qwc, tadr; } ee_kick;

struct ee_cpu {
    uint8_t *mem;           /* EE_RAM bytes, owned by the caller */
    uint8_t spad[EE_SPAD];
    uint8_t *stack;         /* EE_STACK bytes, owned by the caller */
    uint64_t r[32], rh[32], hi, lo, hi1, lo1;
    uint32_t f[32], acc;
    int cond;
    uint32_t vf[32][4], vacc[4], q, clip;
    ee_hook hooks[EE_HOOKS];  /* open addressing by pc */
    int nhooks;
    uint64_t steps, limit;
    uint32_t code_lo, code_hi; /* when code_hi: executing outside [code_lo, code_hi) fails */
    int dmac_model;         /* DiscEE: the DMAC registers below; other hardware addresses fail */
    uint32_t dmac[3][4];    /* VIF0 / VIF1 / GIF: CHCR, MADR, QWC, TADR */
    ee_kick *kicks;
    size_t nkicks, capkicks;
    void (*fail)(void *ud, const char *msg);   /* must not return */
    void *fail_ud;
};

/* mem/stack: caller-owned buffers (mem holds the RAM image; stack is zeroed here) */
void ee_init(ee_cpu *e, uint8_t *mem, uint8_t *stack, void (*fail)(void *, const char *), void *ud);
void ee_free(ee_cpu *e);    /* the kicks list */
void ee_hook_set(ee_cpu *e, uint32_t pc, ee_hook_fn fn, void *ud);
void ee_hook_clear(ee_cpu *e, uint32_t pc);
/* EE.call: integer args sign-extended from 32 bits into a0.., r31 = EE_RETURN; returns 1 if a hook
   stopped the run */
int ee_call(ee_cpu *e, uint32_t entry, const uint32_t *args, int nargs);
int ee_run(ee_cpu *e, uint32_t pc);
uint64_t ee_load(ee_cpu *e, uint64_t address, int size);
void ee_save(ee_cpu *e, uint64_t address, uint64_t value, int size);
uint32_t ee_u32(const ee_cpu *e, uint32_t address);     /* mem[address & 0x1FFFFFF] */

#endif
