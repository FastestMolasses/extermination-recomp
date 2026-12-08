/* em_gs_frame_live.c - see em_gs_frame_live.h. */
#include "game/em_gs_frame_live.h"

#include <stdio.h>
#include <string.h>

#include "em_settings.h"
#include "game/em_frame.h"
#include "game/em_display_env_live.h"
#include "game/em_effects_live.h"
#include "game/em_render_context_live.h"
#include "game/em_status_gs_page.h"

#define HEAD_MAX 0x800u

/* The original memory the GS frame's state blocks are read from. */
static const uint8_t *reader(void *ctx, uint32_t address, uint32_t size)
{
    (void)ctx;
    const uint8_t *p = em_rcl_bytes(address, size);
    return p ? p : em_effects_live_window(address, size);
}

int em_gs_frame_live_install(EmGfx *gfx)
{
    if (em_settings()->gpu_renderer)
        return 0;
    if (em_gfx_gs_world_enable(gfx, 1, reader, NULL) < 0) {
        fprintf(stderr, "gs frame: the renderer cannot run the GS frame\n");
        return -1;
    }
    if (em_gfx_gs_memory_load(gfx, EM_GS_FRAME_LIVE_MEMORY) < 0) {
        fprintf(stderr, "gs frame: %s is missing or malformed (run tools/export_gs_memory.py)\n",
                EM_GS_FRAME_LIVE_MEMORY);
        return -1;
    }
    return 0;
}

int em_gs_frame_live_kick(EmGfx *gfx)
{
    const int gs = em_gfx_gs_world_enabled(gfx);
    /* The head goes to the renderer, with either renderer, once the render
     * context is bound: before the bind the bring-up's 001D1EF0 is not run,
     * so its frames' head takes the Z-only clear where the original's takes
     * the black one (RENDER_CONTEXT.md 9.4), and the renderer is not told
     * which buffer those frames draw. */
    const int head = em_rcl_bound();
    if (!gs && !head) return 0;
    static uint8_t env[HEAD_MAX], clear[HEAD_MAX];
    uint32_t env_bytes = 0, clear_bytes = 0;
    const char *why = NULL;
    if (em_rcl_kick_head(env, sizeof env, &env_bytes, clear, sizeof clear, &clear_bytes, &why) < 0) {
        fprintf(stderr, "gs frame: the kicked list's head is not 001D2300's: %s\n", why ? why : "?");
        return -1;
    }
    if (head) {
        /* the buffer this list draws is the one the next step U shows: the
         * display environment of the other value of D_00810E80 */
        const uint8_t *b = em_frame_d810E80();
        uint64_t dispfb = 0;
        if (!b || em_display_env_live_dispfb((int32_t)((b[0] | b[1] << 8) ^ 1u), &dispfb) < 0) {
            fprintf(stderr, "gs frame: no display environment for the kicked buffer (step R)\n");
            return -1;
        }
        if (em_gfx_gs_head(gfx, env, env_bytes, clear, clear_bytes, dispfb) < 0) {
            fprintf(stderr, "gs frame: the frame faulted: %s\n", em_gfx_gs_world_fault(gfx));
            return -1;
        }
    }
    if (!gs) return 0;
    /* No world frame recorded (the status screen's close frame with its
     * transition fade, the head-alone frames between the pages): the list
     * still reaches the GS, so its head and slot 1 go onto the model's
     * memory; what the frame presents stays em_gfx_gs_head's choice. */
    if (!em_gfx_gs_world_recording(gfx))
        return head ? em_sgp_memory_frame(gfx, env, env_bytes, clear, clear_bytes) : 0;
    /* The list's slot-1 segment, which 001D2300 sends after slot 0 and the
     * chain page (em_status_gs_page): its register packets into the body
     * before the kick, a stream with transfers right after it. */
    if (em_sgp_world_slot1(gfx) < 0) return -1;
    if (em_gfx_gs_world_kick(gfx, env, env_bytes, clear, clear_bytes) < 0) {
        fprintf(stderr, "gs frame: the frame faulted: %s\n", em_gfx_gs_world_fault(gfx));
        return -1;
    }
    return em_sgp_world_tail(gfx);
}

int em_gs_frame_live_cost(void *gfx, struct EmFrameGsCost *out)
{
    if (!out) return -1;
    memset(out, 0, sizeof *out);
    EmGfxGsCost c;
    EmGfxPresentCost pc;
    const int gs = em_gfx_gs_world_cost((EmGfx *)gfx, &c) == 0;
    const int present = em_gfx_present_cost((EmGfx *)gfx, &pc) == 0;
    if (!gs && !present) return -1;
    if (gs) {
        out->wall_ns = c.wall_ns;
        out->cpu_max_ns = c.cpu_max_ns;
        out->runs = c.runs;
        out->workers = c.workers;
    }
    if (present) {
        out->has_present = 1;
        out->display_wait_ns = pc.display_wait_ns;
        out->field_wait_ns = pc.field_wait_ns;
    }
    return 0;
}
