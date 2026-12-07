/* ab_discstate.c - AREA11's first world frame from the disc (ab_discstate.h). The steps are the
 * port's tools/export_disc_state.py first_frame, in the order a New Game reaches them:
 *  1. the boot's render builder 001D0F20;
 *  2. the game task in slot 0, 001AB740(0, 001ACEC0); the scratchpad task pointer 0x70003B6C names
 *     the table D_0028A750;
 *  3. New Game 001AD230, then 001AD360 step 4 (task byte +0xA = 4), which must leave the area bytes
 *     D_00810700..702 = 0x0B, 0, 0;
 *  4. the AREA11 overlay at 0x823500 and its init 008237C0;
 *  5. 0x1AE040 state 0 (task bytes +0xA = +0xB = 0), which must advance to state 1;
 *  6. main-loop step B 001D1AE0(D_00810E80), then 0x1AE040 state 1 until 001AE5E0's actor walk
 *     001AFD70(0) returns; the flame's behaviour 008235F0 is held (its draw reaches VU0 VMINI,
 *     outside the measured model);
 *  7. the nodes left in state 3 run their own next tick (001AFD70(0) with every other behaviour
 *     held) and must free themselves. */
#include "ab_discstate.h"
#include "ab_restab.h"
#include "ab_internal.h"

static void ee_fail(void *ud, const char *msg) { ab_fail((ab_ctx *)ud, "EE: %s", msg); }

void ab_ee_init(ab_ctx *c, ee_cpu *e, uint8_t *mem)
{
    ee_init(e, mem, ab_alloc(c, EE_STACK), ee_fail, c);
    e->dmac_model = 1;
}

uint32_t ab_jal_return(ab_ctx *c, const ee_cpu *e, uint32_t routine, uint32_t size, uint32_t callee)
{
    uint32_t word = (3u << 26) | (callee >> 2), site = 0;
    int n = 0;
    for (uint32_t a = routine; a < routine + size; a += 4)
        if (ee_u32(e, a) == word) {
            site = a;
            n++;
        }
    if (n != 1)
        ab_fail(c, "0x%x: %d calls of 0x%x", routine, n, callee);
    return site + 8;
}

static int hook_stop(ee_cpu *e, void *ud) { (void)e; (void)ud; return 1; }
static int hook_held(ee_cpu *e, void *ud)
{
    if (ud)
        (*(int *)ud)++;
    e->r[2] = 0;
    return 0;
}

static int list_nodes(ab_ctx *c, const ee_cpu *e, uint32_t *out)
{
    int n = 0;
    for (uint32_t node = ee_u32(e, 0x275BC0); node; node = ee_u32(e, node + 0x1C)) {
        if (n > 0x100)
            ab_fail(c, "the actor list does not end");
        out[n++] = node;
    }
    return n;
}

void ab_first_frame(ab_ctx *c, ab_discstate *s)
{
    memset(s, 0, sizeof *s);
    ab_view ov = ab_extract(c, "OVERLAY/AREA11.BIN");
    if (ov.n != 0x7800 || memcmp(ov.p, "MWo3", 4) || ab_rd_u32(ov.p + 4) != 9 || ab_rd_u32(ov.p + 8) != 0x823500)
        ab_fail(c, "OVERLAY/AREA11.BIN: not the SCUS-97112 AREA11 overlay");
    ab_restab t;
    ab_restab_build(c, &t, 11, 0, -1);
    uint8_t *mem = ab_first_level_memory(c, &t);
    memcpy(mem + 0x823500, ov.p, ov.n);
    ee_cpu *e = ab_alloc(c, sizeof *e);
    ab_ee_init(c, e, mem);
    const uint32_t slot = 0x28A750;
    ee_call(e, 0x1D0F20, NULL, 0);                             /* 1 */
    uint32_t a2[2] = { 0, 0x1ACEC0 };
    ee_call(e, 0x1AB740, a2, 2);                               /* 2 */
    ee_save(e, 0x70003B6C, slot, 4);
    ee_call(e, 0x1AD230, NULL, 0);                             /* 3 */
    mem[slot + 0xA] = 4;
    ee_call(e, 0x1AD360, NULL, 0);
    if (mem[0x810700] != 0x0B || mem[0x810701] || mem[0x810702])
        ab_fail(c, "001AD360 left the area bytes %02x%02x%02x", mem[0x810700], mem[0x810701], mem[0x810702]);
    ee_call(e, 0x8237C0, NULL, 0);                             /* 4 */
    mem[slot + 0xA] = 0;                                       /* 5 */
    mem[slot + 0xB] = 0;
    ee_call(e, 0x1AE040, NULL, 0);
    if (mem[slot + 0xB] != 1)
        ab_fail(c, "0x1AE040 state 0 did not advance to state 1");
    uint32_t bi = (uint32_t)(int32_t)(int16_t)(mem[0x810E80] | mem[0x810E81] << 8);   /* 6 */
    ee_call(e, 0x1D1AE0, &bi, 1);
    uint32_t stop_at = ab_jal_return(c, e, 0x1AE5E0, 0xD0, 0x1AFD70);
    ee_hook_set(e, stop_at, hook_stop, NULL);
    ee_hook_set(e, 0x8235F0, hook_held, &s->flame_held);
    if (!ee_call(e, 0x1AE040, NULL, 0))
        ab_fail(c, "0x1AE040 state 1 returned before the actor walk ended");
    ee_hook_clear(e, stop_at);
    ee_hook_clear(e, 0x8235F0);
    s->nnodes = list_nodes(c, e, s->nodes);
    /* 7: state-3 nodes' own tick, every other behaviour held */
    uint32_t live[0x101];
    int nlive = 0, nterm = 0;
    uint32_t term[0x101];
    for (int i = 0; i < s->nnodes; i++) {
        uint32_t n = s->nodes[i], cb = ee_u32(e, n + 16);
        if (mem[n + 4] == 3)
            term[nterm++] = n;
        else
            live[nlive++] = cb;
    }
    for (int i = 0; i < nterm; i++)
        for (int k = 0; k < nlive; k++)
            if (ee_u32(e, term[i] + 16) == live[k])
                ab_fail(c, "a state-3 behaviour is shared with a live node: 0x%x", live[k]);
    if (nterm) {
        for (int k = 0; k < nlive; k++)
            ee_hook_set(e, live[k], hook_held, NULL);
        uint32_t zero = 0;
        ee_call(e, 0x1AFD70, &zero, 1);
        for (int k = 0; k < nlive; k++)
            ee_hook_clear(e, live[k]);
        uint32_t left[0x101];
        int nleft = list_nodes(c, e, left);
        for (int i = 0; i < nterm; i++)
            for (int k = 0; k < nleft; k++)
                if (left[k] == term[i])
                    ab_fail(c, "a state-3 node survived its own tick");
        memcpy(s->freed, term, sizeof term[0] * (size_t)nterm);
        s->nfreed = nterm;
    }
    s->mem = mem;
    memcpy(s->spad, e->spad, EE_SPAD);
    s->nkicks = e->nkicks;
    s->kicks = ab_alloc(c, sizeof *s->kicks * (e->nkicks ? e->nkicks : 1));
    if (e->nkicks)
        memcpy(s->kicks, e->kicks, sizeof *s->kicks * e->nkicks);
    s->steps = e->steps;
    ee_free(e);
}
