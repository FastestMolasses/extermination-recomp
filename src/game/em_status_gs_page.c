/* em_status_gs_page.c - see em_status_gs_page.h. */
#include "game/em_status_gs_page.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "em_gfx.h"
#include "em_settings.h"
#include "game/em_battery_ui.h"
#include "game/em_collision_world.h"
#include "game/em_fade_packets.h"
#include "game/em_frame.h"
#include "game/em_message_glyph_original.h"
#include "game/em_message_live.h"
#include "game/em_object_unit.h"
#include "game/em_owner_draw_live.h"
#include "game/em_player_stage_workers.h"
#include "game/em_render_context_live.h"
#include "game/em_sdk_math_original.h"
#include "game/em_status_background.h"
#include "game/em_status_pages_live.h"
#include "game/em_status_runtime.h"
#include "game/em_ui_font_raw.h"
#include "game/em_ui_packet_original.h"
#include "gs/em_gs_world.h"

#define D_00275670 0x00275670u
#define D_00275674 0x00275674u
#define ARENA 0x0028F700u
#define SLOT1_BASE (ARENA + 0xC9000u) /* 001D1AE0's +0x14 cursor for index 0 */
#define SLOT1_SIZE 0x95760u           /* the index stride: slot 2's buffer follows */
#define RUNS_2D_MAX 256u

_Static_assert(sizeof(EmStatusBackground) == 0x60, "D_002655A0 is three 0x20-byte blocks");

static struct {
    int installed;
    EmUfrFonts fonts;
    uint16_t nibbles[16];
    EmMessageGlyph glyph;  /* the page text's own 001CC1E0 runs */
    uint64_t bg_tex0;      /* the background call's TEX0 */
    EmStatusBackground bg_before; /* D_002655A0 before the frame's 0020A7A0 (the dump) */
    int bg_seen;
    const char *fault;
    int reported;
    unsigned long packets;
    uint32_t frame_start;
    int frame_hub;         /* the hub's leaves built packets (the dump's flag 16) */
    int frame_page, frame_any, frame_item, frame_pages; /* a page's packets, any packets, the ITEM
                                                          * root's, a bound status page's */
    FILE *dump;
    unsigned dumped;
    unsigned long dump_from; /* EM_STATUS_GS_DUMP_FROM */
    /* the GS field of the bound pages (Original profile) */
    int field_on;          /* the GS frame draws the bound pages */
    int field;             /* this frame is drawn by the GS model */
    int boot;              /* this frame is the boot title's (em_sgp_title_claim): the builders and the
                            * screen effects' REFs write slot 1 before the area's render-context bind */
    int slot1_off;         /* EM_SLOT1_FIELD=0: world frames leave slot 1 undrawn */
    uint8_t *vif, *gif;    /* the kicked list's VIF stream and its GIF data */
    size_t vif_cap, gif_cap;
    /* a world frame's slot-1 packets (em_sgp_world_slot1): the cursor
     * ranges of this frame's 2D layer (the letterbox REF, the message
     * service's glyph runs, the fade REF: what the GPU overlay pass draws
     * when slot 1 is not drawn into the field), and the stream left for
     * after the kick */
    uint32_t runs_2d[RUNS_2D_MAX][2];
    unsigned run_2d_count;
    int runs_2d_over;
    size_t tail_bytes;
    /* the frame (em_frame_serial) whose 2D layer the GS field holds */
    uint32_t in_field_serial;
    int in_field_set;
    /* the screen effects' blocks D_0028A7B0 / D_0028A8E0 (em_fade_packets,
     * held by the render context so every list walker reads them) */
    EmFadePackets *fpk;
    int fpk_ready;
    unsigned effect_refs;  /* this frame's letterbox and fade REFs */
    FILE *s1log;           /* EM_SLOT1_LOG (a diagnostic) */
    int s1log_tried;
    unsigned units_drawn;  /* the status object units the list walk drew */
} G;

/* EM_SLOT1_LOG=<file> (a diagnostic; it changes nothing drawn): one line per
 * frame whose GS field took a 2D layer, "<counter> world|status runs <n>
 * effects <m>" (the 2D ranges and the letterbox / fade REFs of its slot 1). */
static void slot1_log(const char *kind)
{
    if (!G.s1log_tried) {
        G.s1log_tried = 1;
        const char *p = getenv("EM_SLOT1_LOG");
        if (p && p[0] && !(G.s1log = fopen(p, "w"))) fprintf(stderr, "status GS page: cannot write %s\n", p);
    }
    if (G.s1log && (G.run_2d_count || G.effect_refs))
        fprintf(G.s1log, "%u %s runs %u effects %u\n", (unsigned)em_frame_counter(), kind, G.run_2d_count,
                G.effect_refs);
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int word(uint32_t address, uint32_t *out)
{
    const uint8_t *p = em_rcl_bytes(address, 4);
    if (!p) return 0;
    *out = rd32(p);
    return 1;
}

static int fault(const char *why, const char *detail)
{
    if (!G.fault) G.fault = why;
    if (!G.reported) {
        G.reported = 1;
        fprintf(stderr, "status GS page: fault: %s%s%s\n", why, detail ? ": " : "", detail ? detail : "");
    }
    return 0;
}

/* The bytes a builder may touch: the slot-1 cursor word and the frame's
 * slot-1 buffer (the frame head's index, context +0x9C). */
static uint8_t *bytes(void *ctx, uint32_t address, uint32_t size)
{
    (void)ctx;
    uint32_t context, index;
    if (!word(D_00275670, &context) || !word(context + 0x9Cu, &index) || index > 1u) return NULL;
    if (address == context + 0x14u && size == 4u) return em_rcl_bytes_mut(address, size);
    const uint32_t base = SLOT1_BASE + index * SLOT1_SIZE;
    if (address < base || size > SLOT1_SIZE || address - base > SLOT1_SIZE - size) return NULL;
    return em_rcl_bytes_mut(address, size);
}

static int to_int(void *ctx, uint32_t bits, int32_t *result)
{
    (void)ctx;
    *result = em_player_float_to_int(bits);
    return 1;
}

/* 0011E2A8 / 0011DE90 (em_sdk_math_original over the loaded world's tables,
 * em_collision_world_sdk): 1, or 0 when no world is loaded or the
 * translation faulted (its fault word). */
static int trig(void *ctx, int cosine, uint32_t bits, uint32_t *result)
{
    (void)ctx;
    EmSdkMathContext *sdk = em_collision_world_sdk();
    if (!sdk || sdk->fault) return 0;
    float x;
    memcpy(&x, &bits, 4);
    const float r = cosine ? em_sdk_math_original_float_0011DE90(sdk, x) : em_sdk_math_original_float_0011E2A8(sdk, x);
    if (sdk->fault) return 0;
    memcpy(result, &r, 4);
    return 1;
}

static int active(void)
{
    return G.installed && (em_rcl_bound() || (G.boot && em_rcl_loaded()));
}

/* A fresh EmUip over the live context for one call. */
static int uip(EmUip *u)
{
    uint32_t context, blocks;
    if (!word(D_00275670, &context) || !word(D_00275674, &blocks)) return fault("D_00275670 / D_00275674 unmapped", NULL);
    static const EmUipMemory mem = {NULL, bytes, to_int, trig};
    if (!em_uip_init(u, &mem, context, blocks)) return fault("em_uip_init", NULL);
    u->nibbles = G.nibbles;
    u->font_tall = G.fonts.tall;
    u->font_tall_size = EM_UFR_TALL_BYTES;
    u->font_small = G.fonts.small;
    u->font_small_size = EM_UFR_SMALL_BYTES;
    return 1;
}

static int done(const EmUip *u, int rc, const char *builder)
{
    if (rc < 0) return fault(builder, u->fault);
    G.packets++;
    return 1;
}

/* An EmMessageTextStyle from the 8 bytes of a style record. */
static EmMessageTextStyle style_of(uint64_t record)
{
    EmMessageTextStyle s;
    s.color = (int32_t)(uint32_t)record;
    s.glyph = (uint8_t)(record >> 32);
    s.flag = (uint8_t)(record >> 40);
    s.pad[0] = (uint8_t)(record >> 48);
    s.pad[1] = (uint8_t)(record >> 56);
    return s;
}

/* ---- the glyph runs' workers: 001CC8A0(1, ...) and 001CC3B0 ------------- */

static int slot1_cursor(uint32_t *cursor);

/* Keeps [before, after) as a range of the frame's 2D layer (a glyph run's
 * packets, the letterbox's or the fade's REF) for em_sgp_world_slot1: a
 * world frame drawn with D_008106C4 set leaves them to the GPU overlay
 * pass (em_message_live_render, em_frame.c's bars and fade), which keeps
 * their order. A frame with more ranges than the list holds marks it full
 * (its slot 1 is then refused). */
static void run_2d(uint32_t before, uint32_t after)
{
    if (after <= before) return;
    if (G.run_2d_count && G.runs_2d[G.run_2d_count - 1][1] == before)
        G.runs_2d[G.run_2d_count - 1][1] = after;
    else if (G.run_2d_count < RUNS_2D_MAX) {
        G.runs_2d[G.run_2d_count][0] = before;
        G.runs_2d[G.run_2d_count++][1] = after;
    } else
        G.runs_2d_over = 1;
}

/* The slot-1 range a glyph run's packet took (from `before` to the cursor
 * now). Returns ok. */
static int glyph_run(int known, uint32_t before, int ok)
{
    uint32_t after = 0;
    if (ok && known && slot1_cursor(&after)) run_2d(before, after);
    return ok;
}

static int glyph_upload(void *ctx, const EmMessageGlyphUpload *up)
{
    (void)ctx;
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    G.frame_any = 1;
    uint32_t before = 0;
    const int known = slot1_cursor(&before);
    return glyph_run(known, before, done(&u, em_uip_001CC8A0(&u, 1, up->x, up->y, (int32_t)up->offset), "001CC8A0"));
}

static int glyph_flush(void *ctx, const EmMessageGlyphFlush *f)
{
    (void)ctx;
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    G.frame_any = 1;
    uint32_t before = 0;
    const int known = f->slot == 1 && slot1_cursor(&before);
    return glyph_run(known, before,
                     done(&u, em_uip_001CC3B0(&u, f->slot, f->x, f->y, f->u_end, f->v_end, f->width, f->height,
                                              f->style),
                          "001CC3B0"));
}

static const EmMessageGlyphWorkers k_glyph_sink = {NULL, glyph_upload, glyph_flush};

/* ---- the BATTERY page's leaves (em_battery_ui's sink) -------------------- */

static int bg_mode(void *ctx, int slot, int mode)
{
    (void)ctx;
    EmUip u;
    if (!uip(&u)) return 0;
    return done(&u, em_uip_00207D00(&u, slot, mode), "00207D00 (0020A7A0)");
}

static int bg_sprite(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t rgba)
{
    (void)ctx;
    EmUip u;
    if (!uip(&u)) return 0;
    return done(&u, em_uip_00207E40(&u, 1, x, y, w, h, rgba, G.bg_tex0), "00207E40 (0020A7A0)");
}

static int s_background(void *ctx, uint64_t tex0, uint32_t *token)
{
    (void)ctx;
    if (G.fault) return 0;
    static const EmStatusBackgroundEmit emit = {NULL, bg_mode, bg_sprite};
    const int on = active();
    G.bg_tex0 = tex0;
    if (on) G.frame_page = 1;
    if (!G.bg_seen) {
        em_status_background_live_state(&G.bg_before);
        G.bg_seen = 1;
    }
    if (em_status_background_live_step(on ? &emit : NULL, token) != 1)
        return G.fault ? 0 : fault("0020A7A0 at its call time", NULL);
    return 1;
}

static int s_draw_background(void *ctx, EmGfx *gfx, uint32_t token, float u, float v, float w, float h)
{
    (void)ctx;
    return em_status_background_render_step(gfx, token, u, v, w, h) == 1 ? 1
                                                                          : fault("0020A7A0's sprites (render)", NULL);
}

static int s_blend(void *ctx, int32_t slot, int32_t mode)
{
    (void)ctx;
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    G.frame_page = 1;
    return done(&u, em_uip_00207D00(&u, slot, mode), "00207D00");
}

static int s_sprite(void *ctx, int32_t slot, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t rgba,
                    uint64_t tex0)
{
    (void)ctx;
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    G.frame_page = 1;
    return done(&u, em_uip_00207E40(&u, slot, x, y, w, h, rgba, tex0), "00207E40");
}

static int s_rectangle(void *ctx, int32_t slot, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t rgba)
{
    (void)ctx;
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    G.frame_page = 1;
    return done(&u, em_uip_00207F80(&u, slot, x0, y0, x1, y1, rgba), "00207F80");
}

/* 00207F80 called from gameplay code (AREA21's Gatling 0x8297C0 draws its
 * two gauge bars with it every seated frame): the same slot-1 packet,
 * counted as the frame's other packets (as the glyph runs), not as a
 * status page's. 1, or 0 on a refusal. */
int em_sgp_00207F80(int32_t slot, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t rgba)
{
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    G.frame_any = 1;
    return done(&u, em_uip_00207F80(&u, slot, x0, y0, x1, y1, rgba), "00207F80 (gameplay)");
}

/* The radar's 00207D00 / 00207E40 / 00208040 from gameplay code
 * (0022E7F0 / 0022E630 through em_sight_live): the same builders as the
 * pages' (em_uip_*), counted as the frame's other packets. */
int em_sgp_00207D00(int32_t slot, int32_t mode)
{
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    G.frame_any = 1;
    return done(&u, em_uip_00207D00(&u, slot, mode), "00207D00 (gameplay)");
}

int em_sgp_00207E40(int32_t slot, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t rgba, uint64_t tex0)
{
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    G.frame_any = 1;
    return done(&u, em_uip_00207E40(&u, slot, x, y, w, h, rgba, tex0), "00207E40 (gameplay)");
}

int em_sgp_00208040(int32_t slot, const uint32_t a[2], const uint32_t b[2], const uint32_t c[2], uint32_t rgba)
{
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    G.frame_any = 1;
    return done(&u, em_uip_00208040(&u, slot, a, b, c, rgba), "00208040 (gameplay)");
}

/* 001CBA50 called from gameplay code (the weapon sights' frame text,
 * em_sight_live): the same run as the pages' (em_uip_001CBA50), counted
 * as the frame's other packets. */
int em_sgp_001CBA50(int32_t slot, int32_t x, int32_t y, int32_t advance, int32_t height, const uint8_t *text,
                    uint32_t avail, const uint8_t style[8])
{
    if (G.fault) return 0;
    if (!active()) return 1;
    if (!text || !style) return fault("001CBA50 (gameplay): text or style missing", NULL);
    uint64_t record = 0;
    for (unsigned i = 0; i < 8; ++i) record |= (uint64_t)style[i] << (8 * i);
    const EmMessageTextStyle st = style_of(record);
    EmUip u;
    if (!uip(&u)) return 0;
    G.frame_any = 1;
    return done(&u, em_uip_001CBA50(&u, slot, x, y, advance, height, text, avail, &st), "001CBA50 (gameplay)");
}

/* 00207D90(slot, x0, y0, x1, y1): SCISSOR_1 (DATABASE's 00213CC0 scroll:
 * the list's window, then the whole field again; STATUS_FIELD.md 3g). */
static int s_scissor(void *ctx, int32_t slot, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    (void)ctx;
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    G.frame_page = 1;
    return done(&u, em_uip_00207D90(&u, slot, x0, y0, x1, y1), "00207D90");
}

/* 00209280's text: 001CBA50(1, x, y, w, h, text, style) or 001CC1E0(1, x,
 * y, w, h, text, style) over the style record's bytes. */
static int s_text(void *ctx, int proportional, int32_t x, int32_t y, int32_t w, int32_t h, const char *text,
                  uint64_t style)
{
    (void)ctx;
    if (G.fault) return 0;
    if (!active()) return 1;
    if (!text) return fault("00209280's text missing", NULL);
    const EmMessageTextStyle st = style_of(style);
    const uint32_t avail = (uint32_t)strlen(text) + 1u;
    G.frame_page = 1;
    if (proportional) {
        if (em_message_glyph_cc1e0(&G.glyph, 1, x, y, w, h, (const uint8_t *)text, avail, &st) < 0)
            return G.fault ? 0 : fault("001CC1E0", G.glyph.fault);
        return 1;
    }
    EmUip u;
    if (!uip(&u)) return 0;
    const int rc = em_uip_001CBA50(&u, 1, x, y, w, h, (const uint8_t *)text, avail, &st);
    if (rc < 0) return fault("001CBA50", u.fault);
    G.packets++;
    return 1;
}

static const EmBatteryUISink k_battery_sink = {NULL,     s_background, s_draw_background, s_blend,
                                               s_sprite, s_rectangle,  s_text};

/* ---- the ITEM root's leaves (em_status_runtime's item sink) --------------
 * 0020F170 and 0020F2A0 call 0020A7A0, 00207D00 and 00207E40 as the BATTERY
 * page does (the functions above), and 0020AC70 its sixteen 00208AB0(pos,
 * colour, D_00273580, angle) = 001D66A0(1, ...) fans. The colour quadword
 * is 0020AC70's int[3] on its stack plus the word above it, which
 * 0020AC70 never writes (its frame's top word, sp + 0x5C). Measured:
 * every captured fan holds 0 there (test_ui_packet_reference's decode
 * asserts it), so 0 is passed. Why it is 0 is a hypothesis only (the top
 * word of a 128-bit $ra an earlier callee at the same depth saved;
 * STATUS_FIELD.md 3e). It is the centre vertex's RGBAQ alpha: blend mode 1
 * (additive, FIX 0x80) does not use it for the colour, but the
 * interpolated alpha is written to the framebuffer's alpha bits, so a
 * nonzero value would change GS local memory. D_00273580, the rim's
 * colour, is sixteen zero bytes of the ELF's data that nothing writes. */
static int s_fan(void *ctx, const float pos[4], int32_t colour, float angle, const float trig[4])
{
    (void)ctx;
    (void)angle; /* trig holds the worker results 001D66A0 computes from it */
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    uint32_t a1[4], t[4];
    memcpy(a1, pos, sizeof a1);
    memcpy(t, trig, sizeof t);
    const uint32_t a2[4] = {(uint32_t)colour, (uint32_t)colour, (uint32_t)colour, 0u};
    static const uint32_t k_d00273580[4] = {0u, 0u, 0u, 0u};
    G.frame_page = 1;
    return done(&u, em_uip_001D66A0(&u, 1, a1, a2, k_d00273580, t), "001D66A0 (0020AC70)");
}

static int i_background(void *ctx, uint64_t tex0, uint32_t *token)
{
    G.frame_item = 1;
    return s_background(ctx, tex0, token);
}

static int i_blend(void *ctx, int32_t slot, int32_t mode)
{
    G.frame_item = 1;
    return s_blend(ctx, slot, mode);
}

static int i_sprite(void *ctx, int32_t slot, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t rgba,
                    uint64_t tex0)
{
    G.frame_item = 1;
    return s_sprite(ctx, slot, x, y, w, h, rgba, tex0);
}

static const EmStatusItemSink k_item_sink = {NULL, i_background, i_blend, i_sprite, s_fan};

/* ---- the bound status pages' leaves (em_status_pages_live's sink) --------
 * EQUIPMENT 00214570 and EVENT 00215870 (STATUS_FIELD.md 3f), DATABASE
 * 00214020 (3g) and SPR4 00211970 with its part pages (3h): 0020A7A0,
 * 00207D00, 00207E40, 00207F80 (0020CCB0's marker), 00207D90 (DATABASE's
 * scroll) and the small-font runs 001CBA50 (DATABASE's page numbers,
 * SPR4's number fields) as the BATTERY page's above, and SPR4's 0020AC70
 * fans as the ITEM root's; their 001CC1E0 runs are the message service's
 * glyph packets (k_glyph_sink). */
static int p_background(void *ctx, uint64_t tex0, uint32_t *token)
{
    G.frame_pages = 1;
    return s_background(ctx, tex0, token);
}

static int p_blend(void *ctx, int32_t slot, int32_t mode)
{
    G.frame_pages = 1;
    return s_blend(ctx, slot, mode);
}

static int p_sprite(void *ctx, int32_t slot, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t rgba,
                    uint64_t tex0)
{
    G.frame_pages = 1;
    return s_sprite(ctx, slot, x, y, w, h, rgba, tex0);
}

static int p_rectangle(void *ctx, int32_t slot, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t rgba)
{
    G.frame_pages = 1;
    return s_rectangle(ctx, slot, x0, y0, x1, y1, rgba);
}

static int p_scissor(void *ctx, int32_t slot, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    G.frame_pages = 1;
    return s_scissor(ctx, slot, x0, y0, x1, y1);
}

/* 001CBA50(1, x, y, w, h, text, style): s_text (the BATTERY page's) over
 * the style record's 8 bytes (em_status_pages_live hands it the small-font
 * runs only; a bound page's 001CC1E0 reaches the list through
 * em_message_live's glyph sink, k_glyph_sink). Reached by DATABASE's
 * record (002134C0(t, 1)'s page numbers: 001CBA50 with D_00275870;
 * STATUS_FIELD.md 3g), not by the first level's EQUIPMENT / EVENT frames
 * (their text is the message service's glyph runs: 3f); a slot other than
 * 1 or no style record (style 0) is a form no capture shows: it faults. */
static int p_text(void *ctx, int proportional, int32_t slot, int32_t x, int32_t y, int32_t w, int32_t h,
                  const char *text, const uint8_t *style)
{
    G.frame_pages = 1;
    if (slot != 1 || !style) return fault("a bound page's text run with a slot other than 1 or no style", NULL);
    uint64_t record = 0;
    for (unsigned i = 0; i < 8; ++i) record |= (uint64_t)style[i] << (8 * i);
    return s_text(ctx, proportional, x, y, w, h, text, record);
}

/* 0020AC70's fans (SPR4's selector, 002125B0: STATUS_FIELD.md 3h): s_fan,
 * the ITEM root's, its colour word four 0 as there (the SPR4 captures'
 * fans hold 0 too: test_ui_packet_reference's decode asserts it). */
static int p_fan(void *ctx, const float pos[4], int32_t colour, float angle, const float trig[4])
{
    G.frame_pages = 1;
    return s_fan(ctx, pos, colour, angle, trig);
}

/* 00208AD0's arc bands (HEALING's health gauge: STATUS_FIELD.md 3i):
 * 002082B0(1, record) over the record's 24 floats. */
static int p_arc(void *ctx, const float record[24])
{
    (void)ctx;
    G.frame_pages = 1;
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    uint32_t d[24];
    memcpy(d, record, sizeof d);
    G.frame_page = 1;
    return done(&u, em_uip_002082B0(&u, 1, d), "002082B0");
}

/* MAP's marker (00210F30): 00208040(slot, a, b, c, rgba), each corner the
 * bits of its +0 and +8 floats (STATUS_FIELD.md 3k). */
static int p_flat(void *ctx, int32_t slot, const uint32_t a[2], const uint32_t b[2], const uint32_t c[2],
                  uint32_t rgba)
{
    (void)ctx;
    G.frame_pages = 1;
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    G.frame_page = 1;
    return done(&u, em_uip_00208040(&u, slot, a, b, c, rgba), "00208040");
}

static const EmStatusPagesSink k_pages_sink = {NULL,        p_background, p_blend, p_sprite, p_rectangle,
                                               p_scissor,   p_text,       p_fan,   p_arc,    p_flat};

/* ---- the hub's leaves (em_status_runtime's hub sink) ----------------------
 * 0020CDC0's hub frame (STATUS_FIELD.md 3j): its 0020A7A0 at call time, then
 * 00209DF0's leaf calls (em_status_hub_ui_emit: 00207D00, 00207E40,
 * 00207F80, 002082B0, 00208750, 0020AC70's fans, the text runs 001CBA50 /
 * 001CC1E0) and the presenter line's 001CC1E0 runs. */
static int h_background(void *ctx, uint64_t tex0, uint32_t *token)
{
    G.frame_hub = 1;
    return s_background(ctx, tex0, token);
}

static int h_blend(void *ctx, int32_t slot, int32_t mode)
{
    G.frame_hub = 1;
    return s_blend(ctx, slot, mode);
}

static int h_sprite(void *ctx, int32_t slot, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t rgba,
                    uint64_t tex0)
{
    G.frame_hub = 1;
    return s_sprite(ctx, slot, x, y, w, h, rgba, tex0);
}

static int h_rectangle(void *ctx, int32_t slot, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t rgba)
{
    G.frame_hub = 1;
    return s_rectangle(ctx, slot, x0, y0, x1, y1, rgba);
}

static int h_arc(void *ctx, const float record[24])
{
    G.frame_hub = 1;
    return p_arc(ctx, record);
}

static int h_fan(void *ctx, const float pos[4], int32_t colour, float angle, const float trig[4])
{
    G.frame_hub = 1;
    return s_fan(ctx, pos, colour, angle, trig);
}

/* 00208750(16, ...): the marker's nine strips (em_uip_00208750, the vertex
 * words the export holds). */
static int h_marker(void *ctx, int32_t n, const uint32_t *vertices)
{
    (void)ctx;
    G.frame_hub = 1;
    if (G.fault) return 0;
    if (!active()) return 1;
    EmUip u;
    if (!uip(&u)) return 0;
    G.frame_page = 1;
    return done(&u, em_uip_00208750(&u, n, vertices), "00208750");
}

/* 001CBA50(1, ...) or 001CC1E0(1, ...) (style NULL: the original's null
 * style pointer, 001CC1E0's only). */
static int h_text(void *ctx, int proportional, int32_t x, int32_t y, int32_t w, int32_t h, const char *text,
                  const uint64_t *style)
{
    G.frame_hub = 1;
    if (style) return s_text(ctx, proportional, x, y, w, h, text, *style);
    if (G.fault) return 0;
    if (!active()) return 1;
    if (!text || !proportional) return fault("a hub text run without a style that is not 001CC1E0's", NULL);
    G.frame_page = 1;
    if (em_message_glyph_cc1e0(&G.glyph, 1, x, y, w, h, (const uint8_t *)text, (uint32_t)strlen(text) + 1u,
                               NULL) < 0)
        return G.fault ? 0 : fault("001CC1E0", G.glyph.fault);
    return 1;
}

static const EmStatusHubSink k_hub_sink = {
    NULL, h_background, {NULL, h_blend, h_sprite, h_rectangle, h_arc, h_marker, h_fan, h_text}};

/* ---- 001CCB10: the glyph strip page and its CLUT ----------------------------
 * The boot's 001CCB10 (decomp src/func_001CCB10.c, func_001CCBD0.c,
 * func_001CCE80.c): 001CCBD0(0x1B00, 0x1B80, 0) sends one 8 x 8 PSMCT32
 * transfer of colour 0 to each GS block 0x1B00..0x1B80, then one of the grey
 * ramp to block 0x1B67 (em_uip_001CCB10_chain builds the kicks). The
 * Original profile's GS model takes them as one upload chain
 * (em_gfx_gs_upload), which writes the same local memory. */
int em_sgp_001CCB10(EmGfx *gfx)
{
    uint8_t *chain = malloc(EM_UIP_001CCB10_CHAIN_BYTES);
    if (!chain) return -1;
    const size_t n = em_uip_001CCB10_chain(chain, EM_UIP_001CCB10_CHAIN_BYTES);
    const int rc = n ? em_gfx_gs_upload(gfx, chain, n) : -1;
    free(chain);
    return rc < 0 ? -1 : 0;
}

/* ---- the bound pages in the GS field (STATUS_FIELD.md section 3d) --------- */

int em_sgp_field_claim(void)
{
    if (!G.field_on || G.fault) return 0;
    if (!G.frame_page) {
        fault("a status page frame (BATTERY, ITEM root, EQUIPMENT, EVENT, DATABASE, SPR4) whose page built no "
              "slot-1 packets",
              NULL);
        return -1;
    }
    G.field = 1;
    return 1;
}

int em_sgp_field_claim_page(void)
{
    G.frame_pages = 1;
    if (!G.field_on || G.fault) return 0;
    G.field = 1;
    return 1;
}

int em_sgp_field_claim_hub(void)
{
    if (!G.field_on || G.fault) return 0;
    if (!G.frame_hub) {
        fault("a hub frame whose leaves built no slot-1 packets", NULL);
        return -1;
    }
    G.field = 1;
    return 1;
}

int em_sgp_title_claim(void)
{
    if (!G.installed || !G.field_on || G.fault || !em_rcl_loaded()) return 0;
    G.boot = 1;
    G.field = 1;
    return 1;
}

int em_sgp_field_frame(void)
{
    return G.field;
}

/* fault() for the callers that return -1. */
static int refuse(const char *why, const char *detail)
{
    fault(why, detail);
    return -1;
}

static int grow(uint8_t **buf, size_t *cap, size_t need)
{
    if (need <= *cap) return 1;
    size_t c = *cap ? *cap : 0x40000u;
    while (c < need) c *= 2u;
    if (c > (16u << 20)) return 0;
    uint8_t *p = realloc(*buf, c);
    if (!p) return 0;
    *buf = p;
    *cap = c;
    return 1;
}

/* The bytes a list sends from `address`: the render context's storage, or
 * the screen effects' blocks its letterbox and fade REFs point at. */
static const uint8_t *sent(uint32_t address, uint32_t size)
{
    const uint8_t *p = em_rcl_bytes(address, size);
    return p ? p : G.fpk_ready ? em_fpk_bytes(G.fpk, address, size) : NULL;
}

/* The pending VIF stream's GIF data appended at *gn (VIF NOP / FLUSHE /
 * FLUSH / FLUSHA pass, DIRECT / DIRECTHL kept; any other VIF code is not a
 * status page's list outside an object unit). 0, or -1 (reported). */
static int vif_flush(size_t *vn, size_t *gn)
{
    if (!*vn) return 0;
    if (!grow(&G.gif, &G.gif_cap, *gn + *vn) || em_gs_vif_direct(G.vif, *vn, 0, G.gif, G.gif_cap, gn) < 0)
        return refuse("the kicked list sends VIF codes other than NOP / FLUSH / DIRECT outside an object unit", NULL);
    *vn = 0;
    return 0;
}

static uint8_t *gif_room(size_t *gn, size_t bytes)
{
    if (!grow(&G.gif, &G.gif_cap, *gn + bytes)) return NULL;
    uint8_t *p = G.gif + *gn;
    *gn += bytes;
    return p;
}

static void put64(uint8_t *p, uint64_t v)
{
    for (unsigned i = 0; i < 8; ++i) p[i] = (uint8_t)(v >> (8 * i));
}

/* A status object unit (the hub's 001CB4F0 or MAP's 001CB480,
 * em_owner_draw_live) where its tags stand in the list: what the GS
 * receives from it, as GIF data: the GS state its REF 9 sends (D_00815360,
 * set 1 class 0: VIF DIRECT; 001CB480's units have none), then every triangle the VU1 programs kick (em_object_unit_run, in kick
 * order) as A+D writes of TEX0_1, PRIM (the template's; the clip pass's
 * prim - 1) and each vertex's RGBAQ, ST and XYZF2: the register values the
 * kernel's GIF packets carry (the world frame's GS recorder takes the same,
 * gsw_object). 0, or -1 (reported). */
static EmObjectUnitResult G_unit;
static int unit_gif(const EmObjectUnitPieces *pc, int own_state, size_t *gn)
{
    if (own_state) { /* 001CB4F0's REF 9 (001CB480's units send none: the list's state holds) */
        const uint8_t *state = sent(EM_OBJECT_UNIT_GS_STATE, 9u * 16u);
        if (!state) return refuse("the object units' GS state block D_00815360 is not in the render context", NULL);
        if (!grow(&G.gif, &G.gif_cap, *gn + 9u * 16u) ||
            em_gs_vif_direct(state, 9u * 16u, 0, G.gif, G.gif_cap, gn) < 0)
            return refuse("the object units' GS state block is not VIF DIRECT data", NULL);
    }
    if (pc->unit.gs_class != 0u) return refuse("a status object unit of a GS class other than 0", NULL);
    if (em_object_unit_run(&pc->unit, &G_unit) < 0)
        return refuse("the VU1 programs refused a status object unit", G_unit.why);
    uint32_t done_tri = 0;
    while (done_tri < G_unit.count) {
        uint32_t n = G_unit.count - done_tri;
        if (n > 0x7FFFu / 11u) n = 0x7FFFu / 11u;
        uint8_t *p = gif_room(gn, 16u + 16u * 11u * n);
        if (!p) return refuse("a status object unit's GIF data is too long", NULL);
        put64(p, (uint64_t)(11u * n) | 0x8000u | (uint64_t)1u << 60);   /* NLOOP, EOP, PACKED, NREG 1 */
        put64(p + 8, 0xEu);                                               /* A+D */
        p += 16;
        for (uint32_t i = 0; i < n; ++i) {
            const EmObjectUnitTriangle *t = &G_unit.tri[done_tri + i];
            put64(p, t->tex0), put64(p + 8, 0x06u), p += 16;
            put64(p, t->pass ? G_unit.prim - 1u : G_unit.prim), put64(p + 8, 0x00u), p += 16;
            for (unsigned c = 0; c < 3u; ++c) {
                const EmObjectUnitVertex *v = &t->v[c];
                put64(p, (uint64_t)v->rgba[0] | (uint64_t)v->rgba[1] << 8 | (uint64_t)v->rgba[2] << 16 |
                             (uint64_t)v->rgba[3] << 24 | (uint64_t)v->q << 32);
                put64(p + 8, 0x01u), p += 16;
                put64(p, (uint64_t)v->s | (uint64_t)v->t << 32), put64(p + 8, 0x02u), p += 16;
                put64(p, (uint64_t)v->x | (uint64_t)v->y << 16 | (uint64_t)(v->z & 0xFFFFFFu) << 32 |
                             (uint64_t)v->f << 56);
                put64(p + 8, 0x04u), p += 16;
            }
        }
        done_tri += n;
    }
    G.units_drawn++;
    return 0;
}

/* The GIF data the kicked list sends from tag `chain` (VIF1 source chain,
 * TTE off: CNT, NEXT, REF, REFS, CALL, RET, END; the data at original
 * addresses in the render context's storage): its VIF DIRECT data, and at
 * the start of each of this frame's 001CB4F0 units (the hub's models on
 * channel 0) the unit's GS output (unit_gif), the walk going on after the
 * unit's bytes. 0, or -1 (reported). */
static int list_gif(uint32_t chain, size_t *gif_bytes)
{
    char at[64];
    uint32_t t = chain, stack[2];
    unsigned depth = 0;
    size_t vn = 0, gn = 0;
    G.units_drawn = 0;
    for (unsigned tags = 0;; ++tags) {
        snprintf(at, sizeof at, "tag %08X", (unsigned)t);
        if (tags >= 0x10000u) return refuse("the kicked list does not end", at);
        int own_state = 1;
        const EmObjectUnitPieces *pc = depth == 0 ? em_owner_draw_live_status_unit(t, &own_state) : NULL;
        if (pc) {
            if (vif_flush(&vn, &gn) < 0 || unit_gif(pc, own_state, &gn) < 0) return -1;
            t += pc->bytes;
            continue;
        }
        const uint8_t *tag = em_rcl_bytes(t, 16);
        if (!tag) return refuse("a DMA tag of the kicked list is not in the render context's storage", at);
        const uint64_t lo = (uint64_t)rd32(tag) | (uint64_t)rd32(tag + 4) << 32;
        const uint32_t qwc = (uint32_t)lo & 0xFFFFu, id = (uint32_t)(lo >> 28) & 7u;
        const uint32_t addr = (uint32_t)(lo >> 32) & 0x7FFFFFFFu;
        if (lo >> 63) return refuse("a DMA tag of the kicked list names scratchpad memory", at);
        uint32_t data, next = 0;
        int end = 0;
        switch (id) {
        case 1: data = t + 16u; next = t + 16u + 16u * qwc; break;                 /* CNT */
        case 2: data = t + 16u; next = addr; break;                                /* NEXT */
        case 3: case 4: data = addr; next = t + 16u; break;                        /* REF, REFS */
        case 5:                                                                    /* CALL */
            if (depth >= 2u) return refuse("the kicked list CALLs deeper than two", at);
            stack[depth++] = t + 16u + 16u * qwc;
            data = t + 16u;
            next = addr;
            break;
        case 6:                                                                    /* RET */
            data = t + 16u;
            if (depth) next = stack[--depth]; else end = 1;
            break;
        case 7: data = t + 16u; end = 1; break;                                    /* END */
        default: return refuse("a DMA tag of the kicked list is REFE", at);
        }
        if (qwc) {
            const uint8_t *p = sent(data, 16u * qwc);
            if (!p) return refuse("data the kicked list sends is not in the render context's storage", at);
            if (!grow(&G.vif, &G.vif_cap, vn + 16u * qwc)) return refuse("the kicked list is too long", at);
            memcpy(G.vif + vn, p, 16u * qwc);
            vn += 16u * qwc;
        }
        if (end) break;
        t = next;
    }
    if (vif_flush(&vn, &gn) < 0) return -1;
    if (!grow(&G.gif, &G.gif_cap, 16u)) return refuse("the kicked list is too long", NULL);
    if (G.units_drawn != em_owner_draw_live_status_count())
        return refuse("the kicked list does not hold every 001CB4F0 unit of the frame", NULL);
    *gif_bytes = gn;
    return 0;
}

/* EM_STATUS_GS_KICK_DIR=<dir> (developer / comparison): the GIF data a
 * claimed status frame sends the GS model, as <dir>/k<counter>.gif, from
 * the frame EM_STATUS_GS_DUMP_FROM names on (at most 64 files): its
 * primitives line up with a fork GS dump's (tools/gs_dump_prims.py). */
static void kick_dump(size_t bytes)
{
    static int parsed, count;
    static const char *dir;
    static unsigned long from;
    if (!parsed) {
        parsed = 1;
        dir = getenv("EM_STATUS_GS_KICK_DIR");
        const char *f = getenv("EM_STATUS_GS_DUMP_FROM");
        from = f && *f ? strtoul(f, NULL, 10) : 0;
    }
    if (!dir || !*dir || count >= 64 || em_frame_counter() < from) return;
    char path[512];
    snprintf(path, sizeof path, "%s/k%u.gif", dir, (unsigned)em_frame_counter());
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fwrite(G.gif, 1, bytes, f);
    fclose(f);
    count++;
}

int em_sgp_kick(EmGfx *gfx)
{
    if (!G.field) return 0;
    G.field = 0;
    if (G.fault) return -1;
    uint32_t chain = 0, kicks = 0, bank = 0, slot = 0;
    uint64_t frame = 0, scissor = 0;
    int called = 0;
    if (em_rcl_kick(&chain, &kicks) < 0) return refuse("no kicked list (001D2300)", NULL);
    if (em_rcl_kick_called_001E0DF0(&called) < 0 || called)
        return refuse("a status page's list that CALLs the background (001E0DF0)", NULL);
    if (em_rcl_draw_env(&bank, &slot, &frame, &scissor) < 0)
        return refuse("no draw environment for the kicked buffer", NULL);
    size_t bytes = 0;
    if (list_gif(chain, &bytes) < 0) return -1;
    if (!G.boot) kick_dump(bytes);   /* the status pages' frames; the boot title's are not dumped, so
                                      * the title route's static state stays the New Game switch's */
    if (em_gfx_gs_gif_frame(gfx, G.gif, bytes, frame, scissor) < 0)
        return refuse("the GS frame refused the status page's list", em_gfx_gs_world_fault(gfx));
    G.in_field_serial = em_frame_serial();   /* its slot 1, the 2D layer, drawn with it */
    G.in_field_set = 1;
    slot1_log("status");
    return 0;
}

/* ---- a world frame's slot-1 packets (GS_EXACT.md section 9 "Slot 1") ----- */

static int in_run_2d(uint32_t t)
{
    for (unsigned i = 0; i < G.run_2d_count; ++i)
        if (t >= G.runs_2d[i][0] && t < G.runs_2d[i][1]) return 1;
    return 0;
}

/* The VIF stream of the kicked list's slot-1 segment of buffer `index`
 * (001D2300 NEXTs from the main list to D_0028F700 + 0xC9000 + index *
 * 0x95760 and 001D2160 NEXTs back at its end: the walk ends at the first
 * NEXT that leaves the buffer), with `skip_2d` the 2D layer's tags left
 * out, then its GIF data. The tags are walked as the VIF1 channel's source
 * chain walks them (list_gif): CNT, NEXT, REF, REFS, and CALL / RET with
 * the channel's two-deep address stack, END and a RET with an empty stack
 * ending the transfer. A segment can hold CALLs: an object unit's
 * vif_append_ref_tag (001D2090) appends a REF of one quadword and a CALL of
 * its VU1 kernel (001D38A0 -> 001D37D0 on channel 1: REF 8 of D_00816440,
 * REF 1 of D_00275674's block, CALL 0x0023C750, in every frame of guided
 * take g02's map pick-up script, rows 3957..4045). A CALL whose target is
 * outside the render context's storage is refused: such a unit's GS output
 * comes from VU1 programs, which this walk does not run. 0, or -1
 * (reported). */
static int slot1_gif(uint32_t index, int skip_2d, size_t *gif_bytes)
{
    char at[64];
    const uint32_t base = SLOT1_BASE + index * SLOT1_SIZE;
    uint32_t t = base, stack[2];
    unsigned depth = 0;
    size_t vn = 0;
    for (unsigned tags = 0;; ++tags) {
        snprintf(at, sizeof at, "tag %08X", (unsigned)t);
        if (tags >= 0x40000u) return refuse("a world frame's slot-1 segment does not end", at);
        const uint8_t *tag = em_rcl_bytes(t, 16);
        if (!tag)
            return refuse(depth ? "a slot-1 CALL's target is not in the render context's storage (an object "
                                  "unit's VU1 kernel: this walk runs no VU1 program)"
                                : "a slot-1 DMA tag is not in the render context's storage",
                          at);
        const uint64_t lo = (uint64_t)rd32(tag) | (uint64_t)rd32(tag + 4) << 32;
        const uint32_t qwc = (uint32_t)lo & 0xFFFFu, id = (uint32_t)(lo >> 28) & 7u;
        const uint32_t addr = (uint32_t)(lo >> 32) & 0x7FFFFFFFu;
        if (lo >> 63) return refuse("a slot-1 DMA tag names scratchpad memory", at);
        uint32_t data, next = 0;
        int end = 0;
        switch (id) {
        case 1: data = t + 16u; next = t + 16u + 16u * qwc; break;   /* CNT */
        case 2: data = t + 16u; next = addr; break;                  /* NEXT */
        case 3: case 4: data = addr; next = t + 16u; break;          /* REF, REFS */
        case 5:                                                      /* CALL */
            if (depth >= 2u) return refuse("a slot-1 DMA CALL deeper than two", at);
            stack[depth++] = t + 16u + 16u * qwc;
            data = t + 16u;
            next = addr;
            break;
        case 6:                                                      /* RET */
            data = t + 16u;
            if (depth) next = stack[--depth]; else end = 1;
            break;
        case 7: data = t + 16u; end = 1; break;                      /* END */
        default: return refuse("a slot-1 DMA tag is REFE", at);
        }
        if (qwc && !(skip_2d && in_run_2d(t))) {
            const uint8_t *p = sent(data, 16u * qwc);
            if (!p) return refuse("data slot 1 sends is not in the render context's storage", at);
            if (!grow(&G.vif, &G.vif_cap, vn + 16u * qwc)) return refuse("a world frame's slot 1 is too long", at);
            memcpy(G.vif + vn, p, 16u * qwc);
            vn += 16u * qwc;
        }
        if (end) break;
        if (depth == 0 && !(id == 5 || id == 6)) {
            if (id == 2 && (next < base || next - base >= SLOT1_SIZE)) break;
            if (next < base || next - base >= SLOT1_SIZE)
                return refuse("a slot-1 DMA tag leads out of the buffer before the segment's end", at);
        }
        t = next;
    }
    size_t used = 0;
    if (!grow(&G.gif, &G.gif_cap, vn ? vn : 16u) || em_gs_vif_direct(G.vif, vn, 0, G.gif, G.gif_cap, &used) < 0)
        return refuse("a world frame's slot 1 sends VIF codes other than NOP / FLUSH / DIRECT", NULL);
    *gif_bytes = used;
    return 0;
}

/* Whether GIF data draw or transfer: a vertex kick (XYZ2 / XYZF2, PACKED
 * or A+D, or REGLIST) or a REGLIST / IMAGE packet. */
static int gif_draws(const uint8_t *p, size_t bytes)
{
    size_t off = 0;
    while (off + 16u <= bytes) {
        const uint64_t lo = (uint64_t)rd32(p + off) | (uint64_t)rd32(p + off + 4) << 32;
        const uint64_t hi = (uint64_t)rd32(p + off + 8) | (uint64_t)rd32(p + off + 12) << 32;
        off += 16u;
        const unsigned nloop = (unsigned)(lo & 0x7FFFu), flg = (unsigned)((lo >> 58) & 3u);
        unsigned nreg = (unsigned)(lo >> 60);
        if (!nreg) nreg = 16u;
        if (flg != 0u) {
            if (nloop) return 1;
            continue;
        }
        for (unsigned l = 0; l < nloop; ++l)
            for (unsigned r = 0; r < nreg; ++r, off += 16u) {
                const unsigned desc = (unsigned)(hi >> (4u * r)) & 15u;
                if (off + 16u > bytes) return 1;
                const unsigned reg = desc == 0xEu ? p[off + 8] : desc;
                if (reg == 4u || reg == 5u || (desc == 0xEu && reg >= 0x50u && reg <= 0x54u)) return 1;
            }
    }
    return 0;
}

int em_sgp_world_slot1(EmGfx *gfx)
{
    G.tail_bytes = 0;
    if (!G.field_on || G.slot1_off || G.field || !gfx || !em_gfx_gs_world_recording(gfx)) return 0;
    if (G.fault) return -1;
    if (G.runs_2d_over) return refuse("a world frame with more 2D ranges than the slot-1 walk keeps", NULL);
    uint32_t context, index;
    const uint8_t *c4 = em_rcl_bytes(0x008106C4u, 1);
    if (!word(D_00275670, &context) || !word(context + 0x9Cu, &index) || index > 1u || !c4)
        return refuse("no render context for a world frame's slot 1", NULL);
    size_t bytes = 0;
    if (slot1_gif(index, c4[0] != 0, &bytes) < 0) return -1;
    if (c4[0]) {
        /* 001D2300 with D_008106C4 set kicks slot 1 BEFORE slot 0 and the
         * page; the recorded body cannot take it there. Its state blocks
         * alone draw nothing; anything more stops the game. Its 2D layer
         * (the bars, the glyph runs, the fade) is left to the GPU overlay
         * pass, as before GS_EXACT.md 9 "Slot 1". */
        if (gif_draws(G.gif, bytes))
            return refuse("a world frame whose slot 1 draws, kicked before the world (D_008106C4 set)", NULL);
        return 0;
    }
    /* the frame's 2D layer is in the field: no overlay pass for it */
    G.in_field_serial = em_frame_serial();
    G.in_field_set = 1;
    slot1_log("world");
    if (!bytes) return 0;
    if (em_gs_gif_registers_only(G.gif, bytes)) {
        if (em_gfx_gs_world_gif(gfx, G.gif, bytes) < 0)
            return refuse("the GS frame refused a world frame's slot 1", em_gfx_gs_world_fault(gfx));
        return 0;
    }
    G.tail_bytes = bytes;
    return 0;
}

int em_sgp_memory_frame(EmGfx *gfx, const void *env, size_t env_bytes, const void *clear, size_t clear_bytes)
{
    if (!G.field_on || G.field || !gfx || !env || !env_bytes || em_gfx_gs_world_recording(gfx)) return 0;
    if (G.fault) return -1;
    /* a frame that drew its picture some other way (the GPU renderer's
     * draws, e.g. g02's map pick-up script, whose slot 1 holds an object
     * unit) does not reach the memory: its list is not walked for it */
    if (!em_gfx_gs_memory_wanted(gfx)) return 0;
    if (env_bytes % 16u || clear_bytes % 16u || (clear_bytes && !clear))
        return refuse("a head without a picture that is not whole quadwords", NULL);
    /* the head, then slot 1 whole, 2D layer included (001D2300 sends the
     * head first; with D_008106C4 set slot 1 goes before slot 0, which here
     * holds no recorded draws of the port's) */
    uint32_t context, index;
    size_t bytes = 0;
    if (!G.slot1_off) {
        if (!word(D_00275670, &context) || !word(context + 0x9Cu, &index) || index > 1u)
            return refuse("no render context for a frame without a picture", NULL);
        if (slot1_gif(index, 0, &bytes) < 0) return -1;
    }
    const size_t head = env_bytes + clear_bytes;
    if (!grow(&G.vif, &G.vif_cap, head + bytes)) return refuse("a frame without a picture is too long", NULL);
    memcpy(G.vif, env, env_bytes);
    if (clear_bytes) memcpy(G.vif + env_bytes, clear, clear_bytes);
    if (bytes) memcpy(G.vif + head, G.gif, bytes);
    if (em_gfx_gs_memory_gif(gfx, G.vif, head + bytes) < 0)
        return refuse("the GS frame refused a frame without a picture", em_gfx_gs_world_fault(gfx));
    return 0;
}

int em_sgp_world_tail(EmGfx *gfx)
{
    const size_t bytes = G.tail_bytes;
    G.tail_bytes = 0;
    if (!bytes) return 0;
    if (em_gfx_gs_world_tail(gfx, G.gif, bytes) < 0)
        return refuse("the GS frame refused a world frame's slot 1 (after the kick)", em_gfx_gs_world_fault(gfx));
    return 0;
}

/* ---- the screen effects' packet halves (em_frame's EmFrameSlot1) ---------- */

/* The quadword at the slot-1 cursor for an effect's REF, or NULL when the
 * frame has no slot 1 here (no render context: nothing walks it). A cursor
 * outside the frame's slot-1 buffer is a fault. */
static uint8_t *effect_tag(uint32_t *cursor)
{
    if (!active() || G.fault) return NULL;
    if (!slot1_cursor(cursor)) return fault("no slot-1 cursor for a screen effect's REF", NULL), NULL;
    uint8_t *tag = bytes(NULL, *cursor, 16);
    if (!tag) fault("a screen effect's REF outside the frame's slot-1 buffer", NULL);
    return tag;
}

static void effect_appended(uint32_t cursor)
{
    uint32_t context;
    if (!word(D_00275670, &context)) return;
    uint8_t *c = bytes(NULL, context + 0x14u, 4);
    if (!c) {
        fault("the slot-1 cursor word is not writable", NULL);
        return;
    }
    const uint32_t next = cursor + 16u;
    c[0] = (uint8_t)next;
    c[1] = (uint8_t)(next >> 8);
    c[2] = (uint8_t)(next >> 16);
    c[3] = (uint8_t)(next >> 24);
    run_2d(cursor, next);
    G.effect_refs++;
}

static void slot1_letterbox(int parity, int32_t level, int draw)
{
    if (!G.fpk_ready) return;
    uint32_t cursor = 0;
    uint8_t *tag = draw ? effect_tag(&cursor) : NULL;
    em_fpk_001AEBE0(G.fpk, parity, level, tag != NULL, tag);
    if (tag) effect_appended(cursor);
}

static void slot1_fade(int parity, int16_t level, uint8_t colour, int draw)
{
    if (!G.fpk_ready) return;
    uint32_t cursor = 0;
    uint8_t *tag = draw ? effect_tag(&cursor) : NULL;
    em_fpk_001AEE70(G.fpk, parity, level, (int8_t)colour, tag != NULL, tag);
    if (tag) effect_appended(cursor);
}

void em_sgp_2d_layer_drawn(void)
{
    G.in_field_serial = em_frame_serial();
    G.in_field_set = 1;
    slot1_log("veil");
}

int em_sgp_2d_in_field(void)
{
    return G.in_field_set && G.in_field_serial == em_frame_serial();
}

static const EmFrameSlot1 k_slot1 = {slot1_letterbox, slot1_fade, em_sgp_2d_in_field};

/* D_0024A8C0, the bars' corners 001AE900 reads (eight halfwords), from the
 * render context's fade export (tools/export_render_context.py). */
static int load_corners(int16_t corners[8])
{
    FILE *f = fopen(EM_SGP_FADE_PATH, "rb");
    uint8_t b[0x30];
    const int ok = f && fread(b, 1, sizeof b, f) == sizeof b && memcmp(b, "EMRC", 4) == 0 && rd32(b + 4) == 1 &&
                   rd32(b + 8) == 1 && rd32(b + 0x10) == 0x0024A8C0u && rd32(b + 0x14) == 16u &&
                   rd32(b + 0x18) == 0x20u;
    if (f) fclose(f);
    if (!ok) {
        fprintf(stderr, "status GS page: %s is missing or not the fade export (run tools/export_render_context.py)\n",
                EM_SGP_FADE_PATH);
        return -1;
    }
    for (int i = 0; i < 8; ++i) corners[i] = (int16_t)(b[0x20 + 2 * i] | b[0x21 + 2 * i] << 8);
    return 0;
}

/* ---- install, frame hooks ------------------------------------------------- */

int em_sgp_install(const char *font_path)
{
    const char *why = NULL;
    memset(&G, 0, sizeof G);
    if (em_ufr_load(font_path, &G.fonts, &why) != 0) {
        fprintf(stderr, "status GS page: %s: %s (the decomp's tools/export_font.py writes it)\n",
                font_path ? font_path : "(null)", why ? why : "?");
        return -1;
    }
    em_ufr_nibbles(G.nibbles);
    if (!em_message_glyph_init(&G.glyph, &k_glyph_sink)) {
        fprintf(stderr, "status GS page: the glyph runs cannot be bound\n");
        return -1;
    }
    const char *dump = getenv("EM_STATUS_GS_DUMP");
    if (dump && *dump) {
        G.dump = fopen(dump, "wb");
        if (!G.dump) {
            fprintf(stderr, "status GS page: cannot write %s\n", dump);
            return -1;
        }
        const char *from = getenv("EM_STATUS_GS_DUMP_FROM");
        G.dump_from = from && *from ? strtoul(from, NULL, 10) : 0;
    }
    /* The Original profile's GS frame draws the bound pages; the boot's
     * 001CCB10 then reaches its local memory too. */
    EmGfx *gfx = em_frame_gfx();
    G.field_on = gfx && em_gfx_gs_world_enabled(gfx) && !em_settings()->gpu_renderer;
    /* EM_SLOT1_FIELD=0 (developer / test A-B switch): a world frame's slot-1
     * packets are not drawn (the field as before GS_EXACT.md 9 "Slot 1") */
    const char *slot1 = getenv("EM_SLOT1_FIELD");
    G.slot1_off = slot1 && slot1[0] == '0';
    if (G.field_on && em_sgp_001CCB10(gfx) != 0) {
        fprintf(stderr, "status GS page: the GS model refused 001CCB10's uploads: %s\n",
                em_gfx_gs_world_fault(gfx) ? em_gfx_gs_world_fault(gfx) : "?");
        return -1;
    }
    /* 001AB430's 001AEA50: the screen effects' blocks */
    int16_t corners[8];
    if (load_corners(corners) < 0) return -1;
    G.fpk = em_rcl_fade_packets();
    em_fpk_001AEA50(G.fpk, corners);
    G.fpk_ready = 1;
    G.installed = 1;
    em_frame_set_slot1(&k_slot1);
    em_battery_ui_set_sink(&k_battery_sink);
    em_status_runtime_set_item_sink(&k_item_sink);
    em_status_pages_live_set_sink(&k_pages_sink);
    em_status_runtime_set_hub_sink(&k_hub_sink);
    em_message_live_set_glyph_sink(&k_glyph_sink, em_sgp_2d_in_field);
    return 0;
}

static int slot1_cursor(uint32_t *cursor)
{
    uint32_t context;
    return word(D_00275670, &context) && word(context + 0x14u, cursor);
}

void em_sgp_frame_begin(void)
{
    G.frame_page = G.frame_any = G.frame_item = G.frame_pages = G.frame_hub = G.bg_seen = 0;
    G.field = 0;
    G.boot = 0;
    G.run_2d_count = 0;
    G.runs_2d_over = 0;
    G.effect_refs = 0;
    G.tail_bytes = 0;
    if (!G.installed || !em_rcl_bound() || !slot1_cursor(&G.frame_start)) G.frame_start = 0;
}

static void put32(FILE *f, uint32_t v)
{
    const uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    fwrite(b, 1, 4, f);
}

void em_sgp_frame_end(void)
{
    uint32_t end;
    if (!G.dump || G.dumped >= EM_SGP_DUMP_FRAMES || em_frame_counter() < G.dump_from || !(G.frame_page || G.frame_any || G.frame_pages || G.frame_hub) ||
        !G.frame_start ||
        !slot1_cursor(&end) || end < G.frame_start)
        return;
    const uint8_t *p = end > G.frame_start ? em_rcl_bytes(G.frame_start, end - G.frame_start) : NULL;
    if (end > G.frame_start && !p) return;
    fwrite("SGPF", 1, 4, G.dump);
    put32(G.dump, em_frame_counter());
    put32(G.dump, G.frame_start);
    put32(G.dump, end);
    put32(G.dump, (G.frame_item ? 2u : G.frame_pages ? 8u : G.frame_page ? 1u : 0u) | (G.bg_seen ? 4u : 0u) |
                      (G.frame_hub ? 16u : 0u));
    if (p) fwrite(p, 1, end - G.frame_start, G.dump);
    if (G.bg_seen) fwrite(&G.bg_before, 1, sizeof G.bg_before, G.dump);
    fflush(G.dump);
    G.dumped++;
}

const char *em_sgp_fault(void)
{
    return G.fault;
}

unsigned long em_sgp_packets(void)
{
    return G.packets;
}
