/* em_status_gs_page.h - the status pages' GS packets, built live into the
 * render context's slot-1 arena (docs/STATUS_FIELD.md section 5, step 3).
 * Prefix em_sgp_.
 *
 * The original builds a status frame's whole 2D layer as slot-1 packets at
 * the time its page code calls the leaf builders (the background 0020A7A0,
 * 00207D00 / 00207E40 / 00207F80, the text runs 001CBA50 / 001CC1E0 and the
 * message service's glyph uploads 001CC8A0 and flushes 001CC3B0); step V
 * closes and kicks the chain. This module binds those calls to the byte
 * translations (em_ui_packet_original) over the one render context
 * (em_render_context_live): the slot cursor D_00275670 + 0x14 and the slot-1
 * buffer of the frame (D_0028F700 + 0xC9000 + index * 0x95760, the frame
 * head's), which are the only bytes it may write. The packets are the
 * original's memory in both profiles; the Original profile draws the BATTERY
 * page's and the ITEM root's frames from them (below).
 *
 * Bound so far: the BATTERY page (em_battery_ui's sink: the leaves of
 * 002149F0's draw and the background, which now runs at its call time), the
 * ITEM root (em_status_runtime's item sink: 0020F170 / 0020F2A0's leaves,
 * their background at its call time, and 0020AC70's 00207D00(1, 1) and
 * sixteen 001D66A0 fans; STATUS_FIELD.md 3e), the ITEM children EQUIPMENT
 * and EVENT, the hub's DATABASE and SPR4 with its part pages
 * (em_status_pages_live's sink: their leaves and background at their call
 * time, SPR4's 0020AC70 fans too; STATUS_FIELD.md 3f, 3g, 3h) and
 * the message service's
 * glyph runs (em_message_live's glyph sink), in every frame. The fonts are
 * the resources' bytes rebuilt from assets/font.emfn (em_ui_font_raw);
 * D_0026E350 is em_ufr_nibbles.
 *
 * Fail-stop: a builder's refusal (a packet past the frame's slot-1 buffer
 * among them) latches here, is reported once, and refuses the caller's
 * call, which fails its page or the message service.
 *
 * The GS field (Original profile; STATUS_FIELD.md sections 3d, 3e): with the
 * GS frame enabled (em_gs_frame_live), a frame whose status draw is the
 * BATTERY page, the ITEM root or a bound page (EQUIPMENT, EVENT, DATABASE, SPR4;
 * em_status_runtime_render) is not drawn by
 * the GPU: at step V the
 * kicked list (em_rcl_kick: the head, channels 0 and 1, the page; all VIF
 * DIRECT data) is walked into its GIF data and run whole through the CPU GS
 * model (em_gfx_gs_gif_frame), which presents its field; the message
 * service's GPU glyph strips are not drawn over it (their packets are in
 * the list). The model's local memory has what the list reads: the boot's
 * 001CCB10 (em_sgp_001CCB10, the glyph strip page and its CLUT), the page
 * module uploads and the 00200970(1) restore (em_status_runtime).
 *
 * EM_STATUS_GS_DUMP=<file> (developer / test): every frame in which a bound
 * caller built packets appends one record at step V, before the close:
 * "SGPF", u32 frame counter, u32 the slot-1 cursor at the frame head, u32
 * the cursor now, u32 flags (1: the BATTERY page drew; 2: the ITEM root
 * drew; 8: a bound status page (EQUIPMENT, EVENT, DATABASE, SPR4, HEALING, MAP) drew; 16:
 * the hub's leaves drew; 4: a 0020A7A0 ran), then the bytes
 * between the two cursors, then (flag 4) the 96 bytes of D_002655A0 before
 * the frame's first 0020A7A0 (tools/test_status_gs_page.py). At most
 * EM_SGP_DUMP_FRAMES records; EM_STATUS_GS_DUMP_FROM=<n> starts them at the
 * frame whose engine counter is n (a late page of a long chain). EM_PRESENT_LOG (em_gfx_metal.m) names the
 * frames presented as fields, with each field's hash. */
#ifndef EM_STATUS_GS_PAGE_H
#define EM_STATUS_GS_PAGE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EM_SGP_FONT_PATH "assets/font.emfn"
/* D_0024A8C0, the letterbox corners (tools/export_render_context.py) */
#define EM_SGP_FADE_PATH "assets/render_context_fade.emrc"
#define EM_SGP_DUMP_FRAMES 4000u

struct EmGfx;

/* Load the fonts and bind the sinks (em_battery_ui, em_message_live; call
 * after em_message_live_install). 0, or -1 (reported: the font export is
 * missing or malformed). */
int em_sgp_install(const char *font_path);
/* Main-loop step B, after 001D1AE0: the frame's slot-1 start. */
void em_sgp_frame_begin(void);
/* Main-loop step V, before 001D2300: the dump record. */
void em_sgp_frame_end(void);
/* The boot's 001CCB10 into the Original profile's GS model (em_gfx_gs_upload:
 * the glyph strip page 0x1B00..0x1B80 zeroed, the grey-ramp CLUT at 0x1B67).
 * em_sgp_install calls it when the GS frame is enabled. 0, or -1. */
int em_sgp_001CCB10(struct EmGfx *gfx);
/* em_status_runtime_render's BATTERY, ITEM root and bound page draws: 1, the GS frame
 * draws this frame (the caller draws nothing); 0, the GPU renderer draws it
 * (the GS frame is off); -1, a fault (the page built no packets this frame;
 * reported). */
int em_sgp_field_claim(void);
/* em_status_runtime_render's draw of a bound page (EQUIPMENT, EVENT,
 * DATABASE, SPR4; STATUS_FIELD.md 3f to 3h): as em_sgp_field_claim, but the
 * page may have built no packets: its code returns before any leaf on the
 * frame it leaves (EQUIPMENT state 1's Circle, DATABASE state 1's, for
 * example) and in SPR4's states 0, 2 and 3 (a part page module's load),
 * and the original then kicks
 * the list without them. Marks the frame a bound page's (the dump's flag
 * 8) in both profiles. 1 or 0, as em_sgp_field_claim. */
int em_sgp_field_claim_page(void);
/* em_status_runtime_render's draw of the hub (STATUS_FIELD.md 3j), when its
 * models are 001CB4F0 units: as em_sgp_field_claim, the hub's leaves must
 * have built packets this frame (the dump's flag 16). The kick draws the
 * frame's units where the list's tags stand (channel 0, after slot 1). */
int em_sgp_field_claim_hub(void);
/* 1 in a frame em_sgp_field_claim claimed, until its kick. */
int em_sgp_field_frame(void);
/* The title menu's frame (001AC480 sub-states 2..4 draw 001AC7F0;
 * em_title_gs): with the GS frame on, this frame's slot-1 builders and the
 * screen effects' REFs (the transition fade) write the render context's
 * slot 1 even before the area's bind (the boot's title), and step V draws
 * the kicked list through the GS model (em_sgp_kick). Call before the
 * frame's first builder. 1 claimed, 0 not (the GS frame is off: the GPU
 * renderer draws the overlay picture; or a latched fault). */
int em_sgp_title_claim(void);
/* Whether this frame's 2D layer (its slot 1: the letterbox bars, the
 * message glyph runs, the transition fade) was drawn into the GS field: a
 * world frame's slot-1 walk (em_sgp_world_slot1, D_008106C4 clear) or a
 * status page's list (em_sgp_kick). Otherwise the GPU overlay pass draws
 * them (em_frame.c frame_2d_overlays, em_message_live_render). */
int em_sgp_2d_in_field(void);
/* The load veil's list frame (em_load_veil_live) drew the whole kicked list,
 * its slot 1 included, through the GS model: this frame's 2D layer is in
 * the field (em_sgp_2d_in_field answers 1 until the next frame). */
void em_sgp_2d_layer_drawn(void);
/* Main-loop step V after 001D2300's kick (and the load veil's frame): a
 * claimed frame's list through the GS model. 0 (done, or not claimed), or
 * -1 (reported). */
int em_sgp_kick(struct EmGfx *gfx);
/* Main-loop step V after 001D2300, before the GS frame's kick of a recorded
 * world frame (Original profile; docs/GS_EXACT.md section 9 "Slot 1"): the
 * kicked list's slot-1 segment (001D2300 sends it after slot 0 and the
 * chain page) as GIF data, the 2D layer included (the letterbox bars, the
 * message glyph runs, the fade, in the original's order), into the GS frame: register packets recorded into the body
 * (em_gfx_gs_world_gif); a stream with transfers (the sights' glyph
 * uploads) kept for em_sgp_world_tail. With D_008106C4 set (slot 1 kicked
 * first) a segment that draws is refused. Nothing without the GS frame, in a
 * status page frame, or when no world frame is recorded. 0, or -1
 * (reported, latched). */
int em_sgp_world_slot1(struct EmGfx *gfx);
/* Main-loop step V in a frame without a world frame recorded and without a
 * claimed status field (the Original profile's GS frame on): the kicked
 * list's head (`env`, `clear`: em_rcl_kick_head's GIF data) and then its
 * slot-1 segment whole (the transition fade, the letterbox bars, glyph
 * runs) onto the GS model's local memory through em_gfx_gs_memory_gif,
 * which does nothing when the frame drew a picture some other way (the load
 * veil, the background, the GPU renderer). What the frame presents is
 * em_gfx_gs_head's choice, unchanged; the memory holds what the original's
 * GS wrote (docs/GS_EXACT.md section 11 "Frames that draw nothing"). 0
 * (done, or nothing to do), or -1 (reported, latched). */
int em_sgp_memory_frame(struct EmGfx *gfx, const void *env, size_t env_bytes, const void *clear,
                        size_t clear_bytes);
/* Right after the kick: the stream em_sgp_world_slot1 kept, through
 * em_gfx_gs_world_tail. 0 (done, or none), or -1 (reported). */
int em_sgp_world_tail(struct EmGfx *gfx);
/* 00207F80(slot, x0, y0, x1, y1, rgba) from gameplay code (not a status
 * page): the flat rectangle into the frame's slot-1 packets. 1, or 0 when
 * the builder refused (reported once, latched). */
int em_sgp_00207F80(int32_t slot, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t rgba);
/* 001CBA50(slot, x, y, advance, height, text, style) from gameplay code
 * (the weapon sights' frames, em_sight_live): the small-font run into the
 * frame's packets; `text` holds its NUL within `avail` bytes, `style` the
 * 8-byte style record. 1, or 0 when the builder refused (reported once,
 * latched). */
int em_sgp_001CBA50(int32_t slot, int32_t x, int32_t y, int32_t advance, int32_t height, const uint8_t *text,
                    uint32_t avail, const uint8_t style[8]);
/* The radar's builders from gameplay code (0022E7F0 / 0022E630,
 * em_sight_live): 00207D00(slot, mode), 00207E40(slot, x, y, w, h, rgba,
 * tex0), 00208040(slot, a, b, c, rgba) (each corner the bits of its +0 and
 * +8 floats) into the frame's slot-1 packets. 1, or 0 refused (reported
 * once, latched). */
int em_sgp_00207D00(int32_t slot, int32_t mode);
int em_sgp_00207E40(int32_t slot, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t rgba, uint64_t tex0);
int em_sgp_00208040(int32_t slot, const uint32_t a[2], const uint32_t b[2], const uint32_t c[2], uint32_t rgba);
/* The latched fault, or NULL. */
const char *em_sgp_fault(void);
/* Packets built so far (all builders), for the tests. */
unsigned long em_sgp_packets(void);

#ifdef __cplusplus
}
#endif

#endif
