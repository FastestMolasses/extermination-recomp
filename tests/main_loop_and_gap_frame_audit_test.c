/* main_loop_and_gap_frame_audit_test.c - recording stubs for the live frame
 * loop em_frame.c, used by the report script
 * tools/test_main_loop_and_gap_frame_audit_reference.py
 * (docs/MAIN_LOOP_AND_GAP.md section 4). It is NOT part of the lane's make
 * target: it re-declares the modules em_frame.c calls, so it has to follow
 * em_frame.c whenever the coordinator changes it.
 *
 * The report script links src/game/em_frame.c with this file into a shared
 * library (no window, no GPU, no audio device) and calls mlg_audit_run.
 * Every module em_frame.c calls is replaced here by a stub that appends its
 * name to a log, so one em_frame_step shows the exact order in which the
 * live loop calls its steps. The report maps those names onto the original
 * steps of 0x1AAE40 and lists the deviations from the translation's order. No
 * behaviour of the stubbed modules is claimed; only the call order of
 * em_frame.c is measured.
 *
 * Scenarios (mlg_audit_run):
 *   0  an ordinary frame (D_00821058 != 1 in the original)
 *   1  the task dispatch arms the movie and the movie pump finishes at once
 *   2  the task dispatch arms the movie and the pump plays two more steps
 *
 * mlg_movie_exchanges (tools/test_movie_exchange_order.py): a run of steps
 * around one movie, logging each loop top, each sound field (one exchange)
 * and which pump call queued what, so the test can place every queued
 * command on the exchange that carries it.
 */
#include "em_gamepad.h"
#include "em_gfx.h"
#include "em_input.h"
#include "em_platform.h"
#include "game/em_fade.h"
#include "game/em_frame.h"
#include "game/em_task.h"

#include <stdio.h>
#include <string.h>

static char s_log[8192];
static size_t s_len;
static int s_scenario;
static int s_movie_steps;

static void rec(const char *name)
{
    size_t n = strlen(name);
    if (s_len + n + 2 >= sizeof s_log) return;
    memcpy(s_log + s_len, name, n);
    s_len += n;
    s_log[s_len++] = ' ';
    s_log[s_len] = '\0';
}

/* ---- platform, gfx, input ------------------------------------------------ */

bool em_window_poll(EmWindow *win, EmEvent *out) { (void)win; (void)out; rec("poll"); return false; }
void em_gamepad_poll(void) { rec("gamepad"); }
void em_gfx_begin_frame(EmGfx *gfx, float r, float g, float b, float a)
{ (void)gfx; (void)r; (void)g; (void)b; (void)a; rec("begin"); }
void em_gfx_gs_world_drop(EmGfx *gfx) { (void)gfx; }
/* Not part of the audited order (like em_gfx_gs_world_drop): the present tag
 * only labels the frame in the presentation log, the display release hands the
 * picture back after a movie, and the pad record is the input unpack. */
void em_gfx_present_tag(EmGfx *gfx, uint64_t tag) { (void)gfx; (void)tag; }
void em_gfx_gs_display_release(EmGfx *gfx) { (void)gfx; }
void em_pad_record_001B5BC0(EmPadUnpack *u, const uint8_t rec[5], const uint8_t *prev)
{ (void)rec; (void)prev; memset(u, 0, sizeof *u); }
void em_gfx_end_frame(EmGfx *gfx) { (void)gfx; rec("end"); }
void em_gfx_overlay_canvas(EmGfx *gfx, float w, float h) { (void)gfx; (void)w; (void)h; rec("overlay"); }
void em_gfx_overlay_rect_add(EmGfx *gfx, float x, float y, float w, float h, const float rgb[3])
{ (void)gfx; (void)x; (void)y; (void)w; (void)h; (void)rgb; rec("overlay"); }
void em_gfx_overlay_rect_sub(EmGfx *gfx, float x, float y, float w, float h, const float rgb[3])
{ (void)gfx; (void)x; (void)y; (void)w; (void)h; (void)rgb; rec("overlay"); }
void em_gfx_overlay_rect_sub_before_text(EmGfx *gfx, float x, float y, float w, float h,
                                         const float rgb[3])
{ (void)gfx; (void)x; (void)y; (void)w; (void)h; (void)rgb; rec("overlay"); }
void em_input_init(void) {}
void em_input_handle_event(const EmEvent *ev) { (void)ev; }
void em_input_pad(EmPadState *out) { memset(out, 0, sizeof *out); rec("input_pad"); }
/* the controller stays attached (em_frame.c pad_presence: no pull-out in the audit) */
int em_input_gamepad_attached(void) { return 1; }
int em_input_keyboard_active(void) { return 0; }
const char *em_pad_button_name(int bit_index) { (void)bit_index; return "?"; }
void em_pad_raw(const EmPadState *pad, uint8_t raw[8]) { (void)pad; memset(raw, 0, 8); rec("pad_raw"); }
uint16_t em_pad_swap(uint16_t mask) { return mask; }
int em_pad_unpack(EmPadUnpack *u, const uint8_t raw[8], unsigned port, int analog)
{ (void)u; (void)raw; (void)port; (void)analog; rec("unpack"); return 1; }

/* ---- game modules -------------------------------------------------------- */

void em_task_init(void) {}
/* mlg_movie_exchanges' state: the step that arms the movie, the pump calls
 * so far, the movie's pump calls, and the commands queued since the last
 * exchange (a bit per kind). */
static int s_mx_on, s_mx_arm_top, s_mx_tops, s_mx_calls, s_mx_movie_calls, s_mx_queued;
static int s_mx_log[512], s_mx_len;

static void mx(int event)
{
    if (s_mx_len < (int)(sizeof s_mx_log / sizeof s_mx_log[0])) s_mx_log[s_mx_len++] = event;
}

void em_task_dispatch(void)
{
    rec("task_dispatch");
    if (s_mx_on) {
        mx(-1);                                   /* a loop top */
        if (s_mx_tops++ == s_mx_arm_top) {
            em_frame_set_movie_active(1);
            s_mx_queued |= 1;                     /* the prologue (001FBC50 / 001F9B20) */
        }
        return;
    }
    if (s_scenario != 0) em_frame_set_movie_active(1);
}

void em_transition_fade_init(EmTransitionFade *f) { memset(f, 0, sizeof *f); }
void em_transition_fade_clear(EmTransitionFade *f, uint8_t c) { (void)f; (void)c; }
void em_transition_fade_full(EmTransitionFade *f, uint8_t c) { (void)f; (void)c; }
void em_transition_fade_out(EmTransitionFade *f, int16_t s, uint8_t c) { (void)f; (void)s; (void)c; }
void em_transition_fade_in(EmTransitionFade *f, int16_t s, uint8_t c) { (void)f; (void)s; (void)c; }
void em_transition_fade_flash(EmTransitionFade *f, int16_t s) { (void)f; (void)s; }
int em_transition_fade_tick(EmTransitionFade *f) { (void)f; rec("transition_fade_tick"); return 0; }
void em_screen_fade_init(EmScreenFade *f) { memset(f, 0, sizeof *f); }
void em_screen_fade_out(EmScreenFade *f, int16_t s) { (void)f; (void)s; }
void em_screen_fade_in(EmScreenFade *f, int16_t s) { (void)f; (void)s; }
int em_screen_fade_tick(EmScreenFade *f, uint8_t r, uint8_t s)
{ (void)f; (void)r; (void)s; rec("screen_fade_tick"); return 0; }

static int message_tick(void *ctx) { (void)ctx; rec("message_tick"); return 0; }
static int sound_field(void *ctx)
{
    (void)ctx;
    rec("field");
    if (s_mx_on) {
        mx(s_mx_queued);                          /* one exchange and what it carries */
        s_mx_queued = 0;
    }
    return 0;
}
static int sound_step_h(void *ctx) { (void)ctx; rec("step_h"); return 0; }
static void message_render(void *ctx, EmGfx *gfx) { (void)ctx; (void)gfx; rec("message_render"); }

static int movie_pump(void *user)
{
    (void)user;
    rec("movie_pump");
    if (s_mx_on) {
        /* pump call j queues kind bit 2 + j (j = 0: the arming step, the
         * first 001009C8 wait's period); the last call returns 0 and
         * queues the epilogue (001F9BF0, bit 1) */
        const int j = s_mx_calls++;
        s_mx_queued |= 4 << j;
        if (s_mx_calls < s_mx_movie_calls) return 1;
        s_mx_queued |= 2;
        em_frame_set_movie_active(0);
        return 0;
    }
    if (s_movie_steps > 0) { s_movie_steps--; return 1; }
    return 0;
}

/* Run em_frame_step until one engine frame has completed (the counter
 * advanced) or 8 presentation steps passed; "step" separates presentation
 * steps and "counter+1" / "parity^1" mark the engine-frame bookkeeping.
 * Returns the log (valid until the next call). */
/* The pad block D_00810E40..69 as libpad's negotiation leaves it (the
 * game's is em_pad_actuator's; every capture holds these bytes): state 6,
 * phase 4, actuator byte 1, ready 1, mode id 7. */
static uint8_t s_pad_head[0x2A];
static void pad_head_stable(void)
{
    memset(s_pad_head, 0, sizeof s_pad_head);
    s_pad_head[0x0C] = 6; s_pad_head[0x10] = 4; s_pad_head[0x11] = 1; s_pad_head[0x12] = 1;
    s_pad_head[0x14] = 7;
    em_frame_set_pad_block(s_pad_head);
}

const char *mlg_audit_run(int scenario)
{
    static EmFrameMessageService service = { message_tick, message_render, NULL };
    static EmFrameSoundService sound = { sound_field, sound_step_h, NULL, NULL };
    s_scenario = scenario;
    s_movie_steps = scenario == 2 ? 2 : 0;
    em_frame_init(NULL, NULL);
    pad_head_stable();
    em_frame_set_message_service(&service);
    em_frame_set_sound_service(&sound);
    em_frame_set_movie_pump(movie_pump, NULL);
    s_len = 0;                   /* em_frame_init's own pad read is not a step */
    s_log[0] = '\0';
    uint32_t counter = em_frame_counter(), parity = em_frame_parity();
    for (int i = 0; i < 8 && em_frame_counter() == counter; i++) {
        rec("step");
        em_frame_step();
    }
    if (em_frame_parity() != parity) rec("parity^1");
    if (em_frame_counter() == counter + 1) rec("counter+1");
    return s_log;
}

/* Steps around one movie: `before` ordinary iterations, the movie armed in
 * the next one's task dispatch and played for `movie_calls` pump calls
 * (2..27), then `after` ordinary iterations. Fills `out` with the events
 * in order: -1 a loop top (the task dispatch), else one exchange with the
 * bits of what it carries (1 the prologue, 2 the epilogue, 4 << j what
 * pump call j queued). Returns the count. */
int mlg_movie_exchanges(int before, int movie_calls, int after, int *out, int cap)
{
    static EmFrameMessageService service = { message_tick, message_render, NULL };
    static EmFrameSoundService sound = { sound_field, sound_step_h, NULL, NULL };
    if (movie_calls < 2 || movie_calls > 27) return -1;
    s_scenario = 0;
    s_movie_steps = 0;
    em_frame_init(NULL, NULL);
    pad_head_stable();
    em_frame_set_message_service(&service);
    em_frame_set_sound_service(&sound);
    em_frame_set_movie_pump(movie_pump, NULL);
    s_mx_on = 1;
    s_mx_arm_top = before;
    s_mx_tops = s_mx_calls = s_mx_queued = s_mx_len = 0;
    s_mx_movie_calls = movie_calls;
    for (int i = 0; i < 4096 && s_mx_tops < before + 1 + after; i++) em_frame_step();
    s_mx_on = 0;
    em_frame_set_movie_active(0);
    int n = s_mx_len < cap ? s_mx_len : cap;
    memcpy(out, s_mx_log, (size_t)n * sizeof *out);
    return n;
}
