/* em_owner_draw_live.h - the default draw method 001CAA00 of the AREA11
 * world owners, live: the original unit built by the translations, drawn by
 * the object-unit renderer. Docs: docs/OWNER_DRAW.md sections 6..8.
 *
 * An owner's +0x4C call (its behaviour's draw worker) runs
 * em_owner_draw_live_001CAA00. That is em_owner_services_001CAA00 with every
 * worker bound to its translation over canonical storage:
 *   001CA7B0           em_owner_draw_001CA7B0 (the view D_00810610 and the
 *                      cull planes at context +0x2410)
 *   001D8C20(0)        context +0x246C = 0
 *   001D89D0           em_actor_light_w_001D89D0: the room rig D_00251C50,
 *                      the rig record D_00817BC0 (this module's storage) and
 *                      D_00275688, the point lights (em_point_light's pool,
 *                      the context +0x220 slots), context +0x0C / +0x2380,
 *                      D_00810700, D_00253170, D_00810610; the owner's
 *                      +0x80 colour words
 *   001C7420's packets the render context's channel-0 cursor (context +0x10)
 *                      in its packet arena, 0x70003AC0 from its scratchpad
 *   001D1F80(0, 1, 0)  the render context's veil module (em_rcl_001D1F80)
 *   001CA940           em_owner_draw_001CA940 over the AREA11 model bank
 *   001CB3C0           em_face_attach_001CB3C0 (the +0x90 attachment: the
 *                      face unit, docs/FACE_ATTACH.md) over the same
 *                      channel, scratch, light and owner-draw views, its
 *                      EE-address reads served by the caller's regions
 *                      (em_owner_draw_live_001CAA00_attached), D_00250FB0
 *                      from the render context's .data, 001D2910 the live
 *                      render context's; an owner with +0x90 != 0 drawn
 *                      without regions faults
 * The units it appends to the arena (the owner's, then 001CB3C0's face
 * unit; the face alone when 001CA7B0 culled the body) are parsed at once
 * (em_object_unit_parse_one:
 * REF targets from the render context's storage and the bank: a world model
 * bank, or a table-less one such as the player's model or the equipment
 * models) and kept for the frame. em_owner_draw_live_flush_walk draws the
 * walk's units in the order they were built (the owner walk's order),
 * em_owner_draw_live_flush the post-step's (the player's) after the
 * shadow's passes, through em_gfx_object_unit.
 *
 * Fail-stop: any fault (a worker, a view, the parse, the draw) is reported
 * with the original address and returned as -1; the caller turns it into its
 * fault. There is no stand-in draw. */
#ifndef EM_OWNER_DRAW_LIVE_H
#define EM_OWNER_DRAW_LIVE_H

#include <stdint.h>

#include "em_gfx.h"
#include "game/em_actor_light_001D89D0.h"
#include "game/em_object_unit.h"
#include "game/em_owner_draw_original.h"
#include "game/em_owner_services_original.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 001CB4F0's units kept per frame (the status hub's models). */
#define EM_OWNER_DRAW_LIVE_STATUS_UNITS 32u
/* Units kept per frame, and 001CAA00 calls logged per frame: host
 * bookkeeping for the flush and the tick log, not an original limit (the
 * original bounds a frame's draws only by the channel-0 packet arena, which
 * channel_open / channel_store check). 64 refused the AREA00 arrival's
 * frame 1 (2026-10-19); 512 is two units (the owner's and 001CB3C0's face
 * unit) for every record of the 256-slot actor pool. */
#define EM_OWNER_DRAW_LIVE_UNITS 512u
#define EM_OWNER_DRAW_LIVE_TEXTURES "assets/scene_snow/object_textures.emot"

/* 001CAA00(owner). `bank` is the model bank the owner's +0x44 points into
 * (the AREA11 world model bank, the player's model or the equipment
 * models); `rgb` the owner's +0x80..+0x8F words; `record` the owner's
 * original record address (the log's key). 0, or -1 (reported). */
int em_owner_draw_live_001CAA00(const EmWorldModels *bank, EmOwnerServicesOwner *owner,
                                const uint32_t rgb[4], uint32_t record);

/* 001CACB0's 001CABA0(owner, model) (the indicator draw: the muzzle node
 * 001F5040's +0x4C): em_owner_services_001CABA0 over the same views, on
 * channel 3 (context +0x1C): 001CA7B0 at owner +0xB0 with the model's
 * +0x20, 001D8C20(1), 001C7420 on channel 3, 001D3990 / 001D3D90
 * (em_owner_draw_001D3900 / _001D3CF0 with the veil module's 001D1F80(3, 2,
 * 2)), the RET tag, 001D8C20(0) and 001CAAC0 (em_anim_rest_001CAAC0 with
 * the render context's 001CB760: the page D_007635C0 CALLs the unit at its
 * depth). The unit is parsed at once (a class-2 object unit) and kept for
 * this frame by its address: the chain page draws it where the page CALLs
 * it (em_owner_draw_live_page_unit). 0, or -1 (reported). */
int em_owner_draw_live_001CABA0(const EmWorldModels *bank, EmOwnerServicesOwner *owner,
                                const uint32_t rgb[4], uint32_t record);
/* 001CAE30's 001CACC0(owner, model) (model kind 3's +0x4C: AREA16 sub 0's
 * [10] 0x825800): em_owner_services_001CACC0 over the same views as
 * 001CABA0, its passes 001D39A0 / 001D3DA0 (em_owner_draw_001D39A0 /
 * _001D3DA0 with the veil module's 001D1F80(3, 2, 3)), then 001CAAC0's
 * depth insertion, or (+0x02 bit 0x40) 001CB760 at slot 0 of the page
 * D_007635C0 through the render context's packet chain. The unit is parsed
 * at once as a class-3 object unit (set 2 class 3, ALPHA 0x8000000062) and
 * kept for this frame by its address, as 001CABA0's. 0, or -1 (reported). */
int em_owner_draw_live_001CACC0(const EmWorldModels *bank, EmOwnerServicesOwner *owner,
                                const uint32_t rgb[4], uint32_t record);
/* 001F3E30's mode-0 draw (the shell casing's, the barrel's particle sweep):
 * 001CA7B0(position, f12), then 001C7900(m, token, 0x3F5, 0) (the colour
 * and node CNTs on channel 0, its 001D88B0 lighting over the token's 16
 * bytes, em_face_attach's worker as 001CB3C0's), then 001CA940(flags,
 * model) with a library model (D_0028A56C's, from the Roger export). The
 * unit has no GS state REF of its own: it inherits the channel's, which is
 * class 0 (every channel-0 producer in the port sends set 1 class 0: the
 * units' REFs and the static world's, which em_gfx_gs_opaque checks). It
 * is parsed after 001CA940 and kept with the frame's units. 0, or -1. */
int em_owner_draw_live_001CA7B0(const uint32_t position[4], uint32_t radius, int32_t *flags);
/* Also supports channel 3 for 001F4A10's upload. That path writes the same
 * canonical RCL cursor/packets and draw lighting scratch; it leaves the
 * channel-0 open-unit bookkeeping alone. Its caller appends the model,
 * RET and page CALL through their existing owners. */
int em_owner_draw_live_001C7900(const uint32_t m[16], uint32_t token, const uint8_t token_bytes[16],
                                int32_t vuaddr, int32_t chan);
int em_owner_draw_live_001CA940_library(int32_t flags, uint32_t model);
/* Raw-model channel-3 worker used by 001F5F60. The caller reads the model's
 * +04 word from its canonical resource before its native boundary. */
int em_owner_draw_live_001D3990_at(uint32_t model, uint32_t model_w04);
/* The same for 001D3D90 (001D3CF0 on channel 3): 001F6210's area model
 * sprites (em_effect_manager through em_effects_live). */
int em_owner_draw_live_001D3D90_at(uint32_t model, uint32_t model_w04);
/* Register a complete channel-3 object unit ending in RET after its caller
 * has inserted the original page CALL. Parses borrowed canonical bytes into
 * the existing frame cache; writes no packet, cursor or chain state. REF
 * resource bytes must remain valid through frame flush. */
int em_owner_draw_live_page_register(uint32_t start, uint32_t end,
                                      EmObjectUnitResolve resolver, void *ctx);
/* 001CAAC0 for a complete 001F5F60 class-2 unit ending in RET.
 * Uses the existing depth/page owner and keeps the parsed unit in the same
 * frame cache as 001CABA0. Resolver bytes must outlive the frame flush. */
/* The same for 001F6210's area model sprite (a 001D3D90 unit, clip pass
 * allowed: em_object_unit_parse_light_clip). */
int em_owner_draw_live_001CAAC0_sprite(const uint32_t position[4], uint32_t start,
                                      EmObjectUnitResolve resolver, void *ctx);
int em_owner_draw_live_001CAAC0_packet(const uint32_t position[4], uint32_t start,
                                      EmObjectUnitResolve resolver, void *ctx);
/* 001CAAC0(position, start) for a packet chain that is not an object unit
 * (the AREA16 water grid's 001DB480: CNT packets of GIF DIRECT strips
 * ending in RET): only the original's depth insertion into the page
 * (em_anim_rest_001CAAC0 through the context's 001CB760); the page consumer
 * walks the chain itself (em_chain_page: CNT, VIF DIRECT, GIF PACKED), as a
 * pass (em_rcl_page_pass): the chain renders the ripple texture with its own
 * draw environment (FRAME_1 into a texture page) and REFs the frame's back. */
int em_owner_draw_live_001CAAC0_chain(const uint32_t position[4], uint32_t start);

/* A draw method of 0x26E310 that builds its own object unit on channel 3:
 * `method` 001CB1F0 (kind 10: 001CB140, light mode 5, 001D42E0), 001CB130 (kind
 * 9: 001CB070, mode 4, 001D40E0; the caller has stored the record's +0x80..
 * +0x88 = 1.0 and hands them in rgb), 001CB2B0 (class 6: 001CB200, mode 6,
 * 001D4440), 001CB060 (kind 8: 001CAFA0, mode 3, 001D3F60, 001D1F20, 001D1FF0).
 * Each: 001D8C20(mode), 001C7420(owner, 0x3F5, 3), the list, a RET tag, then
 * 001CAAC0(D_00275B44 + 0xB0, the unit's start) (001CB060: 001CB760 at slot
 * 0xFFD), 001D8C20(0). No culling. `position_address` / `position` are the
 * quadword D_00275B44 + 0xB0 (the owner being ticked, usually this one). The
 * unit stays in the arena; the chain page walks it where its CALL stands
 * (em_chain_page's object passes). 0, or -1 (reported). */
int em_owner_draw_live_method(uint32_t method, const EmWorldModels *bank, EmOwnerServicesOwner *owner,
                              const uint32_t rgb[4], uint32_t position_address, const uint32_t position[4]);
/* 1 when `address` is a method unit of this frame; their count; the bytes of
 * the model blocks their REFs name (read by the page's walk), or NULL. */
int em_owner_draw_live_page_method(uint32_t address);
uint32_t em_owner_draw_live_page_method_count(void);
const uint8_t *em_owner_draw_live_page_method_bytes(uint32_t address, uint32_t size);

/* This frame's class-2 unit 001CABA0 built at `address`, or NULL. */
const EmObjectUnitPieces *em_owner_draw_live_page_unit(uint32_t address);

/* The 001CABA0 calls of frame *frame (the last frame that made one), for
 * the level smoke (tools/test_level_smoke.py check_indicator_units): per
 * call the owner's record address, its +0x80 colour words, the channel-3
 * bytes it appended (0: 001CA7B0 culled it; the RET tag included), the
 * clip pass and FNV-1a digests of the unit's colour matrix B (its colour
 * CNT's 16 words), its nodes' lighting rows (qwords 4..7 of each) and
 * position rows (qwords 0..3). Returns the count. */
#define EM_OWNER_DRAW_LIVE_PAGE_LOG 32u
typedef struct {
    uint32_t record, rgb[4], bytes, clip;
    uint32_t colour, light, position;
} EmOwnerDrawLivePageLog;
int em_owner_draw_live_page_log(EmOwnerDrawLivePageLog *out, int capacity, uint32_t *frame);

/* An EE range 001CB3C0 reads by address (read-only). */
typedef struct {
    uint32_t address, size;
    const uint8_t *bytes;
} EmOwnerDrawLiveRegion;
#define EM_OWNER_DRAW_LIVE_REGIONS 12u    /* EM_POSE_REGION_MAX: the anim rest's region table */

/* 001CAA00(owner) for an owner whose +0x90 may be set (Roger, the player
 * while a script holds its face): `regions` must map the record's
 * +0x80..+0x97 (the colour words, +0x90, +0x94), the attachment slot
 * (+0x40..+0x63 of the 0xD0-byte slot +0x90 names) and the face resource
 * (+0x04 and its blocks from +0x40, which the face unit's REF names).
 * The regions are used only during the call (the face blocks' bytes stay
 * referenced by the kept unit until the flush: they must outlive the
 * frame). 0, or -1 (reported). */
int em_owner_draw_live_001CAA00_attached(const EmWorldModels *bank, EmOwnerServicesOwner *owner,
                                         const uint32_t rgb[4], uint32_t record,
                                         const EmOwnerDrawLiveRegion *regions, unsigned region_count);
/* Generic morph-model method. The existing AREA01 math owner supplies
 * 001CB360's sequence; its workers reuse this owner's light, packet and
 * face-submit translations. Regions include record, slots and +44 resource.
 * Resource bytes must remain valid through this frame's flush. */
int em_owner_draw_live_001CB360(EmOwnerServicesOwner *owner, const uint32_t rgb[4], uint32_t record,
                                const EmOwnerDrawLiveRegion *regions, unsigned region_count);

/* AREA02's draw method 001CAF60(record) (= 001CAE40(record, +0x44)):
 * em_area02_math's translation over the render context's storage, its
 * callees this module's: 001CA7B0 (the owner's +0xB0), 001D8C20, 001C7420
 * on channel 3, 001D3AC0 / 001D3CE0 (em_area02_misc's list records with
 * 001D37D0 / 001D3AD0 here), and 001CAAC0's depth insertion into the page.
 * The unit (from the channel-3 cursor to its RET) is kept with the frame's
 * page units. `current` is D_00275B44 (the owner being ticked: must be
 * `record`); `sp` the original stack pointer at the call; `regions` map
 * the record (its +0x44 is read). 0, or -1 (reported). */
int em_owner_draw_live_001CAF60(const EmWorldModels *bank, EmOwnerServicesOwner *owner,
                                const uint32_t rgb[4], uint32_t record, uint32_t current, uint32_t sp,
                                const EmOwnerDrawLiveRegion *regions, unsigned region_count);

/* 001CB580's 001CB4F0(owner, model) (the status hub's models, decomp
 * src/func_001CB4F0.c; docs/STATUS_FIELD.md section 3j): saved =
 * 001D2910(0), 001D2830(0, 0), 001D8C20(1), 001C7420(owner, 0x3F5, 0) (its
 * 001D89D0 in lighting mode 1, over the same bindings as 001CAA00's),
 * 001D1F80(0, 1, 0), 001D38F0(model) = 001D38A0(0, model) (no culling, no
 * clip pass), 001D8C20(0), 001D2830(0, saved), on the channel-0 cursor.
 * `model` is the original address of the model the owner's +0x44 names,
 * `model_bytes` its `model_size` bytes (header, blocks and skeleton
 * records), kept as a view until the frame's units are drawn. The unit is
 * parsed at once and kept for this frame by its start address: the status
 * list's walk draws it where its tags stand (em_status_gs_page). 0, or -1
 * (reported). */
int em_owner_draw_live_001CB4F0(EmOwnerServicesOwner *owner, const uint32_t rgb[4], uint32_t record,
                                uint32_t model, const uint8_t *model_bytes, uint32_t model_size);
/* 001CB480(owner) (the status MAP page's kind-7 draw method, decomp
 * src/func_001CB480.c; docs/STATUS_FIELD.md section 3k): saved =
 * 001D2910(0), 001D8C20(2), 001D2830(0, 0), 001C7420(owner, 0x3F5, 1) (its
 * 001D89D0 in lighting mode 2), 001D3BA0(1, model) (the object pass and
 * the clip pass), 001D2830(0, saved), on the channel-1 cursor (+0x14, the
 * status slot-1 list, between the page's own packets). No 001D1F80: the
 * unit has no GS state REF of its own; the slot-1 list's state stays in
 * force. Kept with the frame's status units, as 001CB4F0's. 0, or -1
 * (reported). */
int em_owner_draw_live_001CB480(EmOwnerServicesOwner *owner, const uint32_t rgb[4], uint32_t record,
                                uint32_t model, const uint8_t *model_bytes, uint32_t model_size);
/* This frame's status unit (001CB4F0's or 001CB480's) starting at
 * `address`, or NULL; *own_state (may be NULL) 1 when the unit REFs its GS
 * state D_00815360 (001CB4F0's), 0 when it inherits the list's (001CB480's).
 * Their count. */
const EmObjectUnitPieces *em_owner_draw_live_status_unit(uint32_t address, int *own_state);
uint32_t em_owner_draw_live_status_count(void);

/* The light of a draw method other than 001CAA00 (001CB480, the status MAP
 * page's models, docs/STATUS_PAGES.md section 7, and 001CB4F0, the status
 * hub's models in lighting mode 1, whose 001D89D0 hands it to the one
 * bound 001D8C30): 001D8C20(mode) (the
 * context's +0x246C, the one copy), then 001D89D0(owner, A, B, rgb) with
 * the same bindings as 001CAA00's (the room rig, the point lights, this
 * module's rig record D_00817BC0). `rgb` is the owner's +0x80..+0x8F words;
 * a / b receive the light matrix A and the colour matrix B (raw bits). 0, or
 * -1 (reported). */
int em_owner_draw_live_light(int32_t mode, const EmOwnerServicesOwner *owner, const uint32_t rgb[4],
                             float a[16], float b[16]);
/* 001D8C20(mode) alone: the context's +0x246C (001CB4F0 sets mode 0 after
 * its draw). 0, or -1 (reported). */
int em_owner_draw_live_light_mode(int32_t mode);

/* The last drawn frame's 001CAA00 calls, for the level smoke's capture
 * check (tools/test_level_smoke.py check_owner_units): per call the owner's
 * record address, the unit's byte count (0: 001CA7B0 culled it), the clip
 * pass, and FNV-1a digests of the colour matrix B (the colour CNT's 16
 * words), of the nodes' lighting rows (C x A, qwords 4..7 of each node), of
 * their position rows (node x VP, qwords 0..3), of the point-light slots
 * (context +0x220, the 32 x 0x80 bytes 001D89D0's fold read) and of the
 * lighting rows' lanes y and z alone (A's columns 1 and 2: the room rig's
 * slots 1 and 2, which the point-light fold does not touch); then the
 * point 001CAA00 culled and lit the owner at (owner +0xB0, or its node
 * +0x98's +0xC0: three float bit patterns) and a digest of the pose it
 * drew (every node's +0x90..+0xCF world matrix), for the owners that move
 * (the player and its equipment). */
typedef struct {
    uint32_t record, bytes, clip;
    uint32_t colour, light, position, points, light_rig;
    uint32_t point[3], pose;
    /* 001CB3C0's face unit (0 bytes: none): its bytes and a digest of its
     * colour matrix B, its one node's rows and its weights (in that order).
     * `bytes` above excludes it. */
    uint32_t face_bytes, face;
} EmOwnerDrawLiveLog;
int em_owner_draw_live_log(EmOwnerDrawLiveLog *out, int capacity);

/* The inputs and bytes of the last drawn frame's attached 001CAA00 calls
 * (those given regions: Roger, the player while a script holds its face),
 * for the level smoke's original re-execution (tools/level_smoke_face.py):
 * the record's bytes (the caller's record region), the node records'
 * +0x90..+0xCF world matrices, the attachment slot (0xD0 bytes; address 0:
 * none), the views the call read (D_00810610, context +0x2410..+0x244F,
 * the scratchpad view-projection 0x70003AC0, context +0x0C / +0x9C, the rig
 * record D_00817BC0 and D_00275688 before the call, D_00810700 / 701), and
 * every byte the call appended (the owner unit and the face unit). */
#define EM_OWNER_DRAW_LIVE_SAMPLE_RECORD 0x320u
#define EM_OWNER_DRAW_LIVE_SAMPLE_UNIT 0x1000u
#define EM_OWNER_DRAW_LIVE_SAMPLES 2u
typedef struct {
    uint32_t frame, record, record_size;
    uint8_t record_bytes[EM_OWNER_DRAW_LIVE_SAMPLE_RECORD];
    uint32_t node_count;
    uint32_t nodes[EM_OWNER_SERVICES_MAX_BONES][16];
    uint32_t slot_address;
    uint8_t slot[0xD0];
    uint32_t view_810610[16], planes_2410[16], vp_3AC0[16], ctx_0C, ctx_9C;
    uint32_t rig[EM_ACTOR_LIGHT_RIG_WORDS], rig_word;
    uint8_t area[2];
    uint32_t unit_address, unit_bytes, face_bytes;
    uint8_t unit[EM_OWNER_DRAW_LIVE_SAMPLE_UNIT];
} EmOwnerDrawLiveSample;
/* The last drawn frame's attached calls (at most EM_OWNER_DRAW_LIVE_SAMPLES):
 * the count, *out the first. */
int em_owner_draw_live_samples(const EmOwnerDrawLiveSample **out);

/* The post-step 0015C160 starts: the units built from here on in this frame
 * (the player's +0x4C) are drawn after the shadow's passes, as the original
 * orders them (docs/OWNER_DRAW.md section 10). */
void em_owner_draw_live_post_step(void);

/* Draw this frame's units (em_frame_counter) that the owner walk built,
 * i.e. those before the frame's em_owner_draw_live_post_step (all of them
 * without one), in build order. 0, or -1 (as em_owner_draw_live_flush). */
int em_owner_draw_live_flush_walk(EmGfx *gfx);
/* The walk's units up to (not including) unit `end` of the frame's build
 * order: em_render_frame draws an actor's shadow passes between them. */
int em_owner_draw_live_flush_walk_to(EmGfx *gfx, uint32_t end);

/* Draw this frame's remaining units in build order, then forget every kept
 * unit and keep the frame's calls as the last drawn frame's log. The first
 * draw registers the delivered world's texture catalog
 * (em_world_textures_live; shared with the chain page).
 * 0, or -1 (reported: a missing export, an em_gfx_object_unit refusal). */
int em_owner_draw_live_flush(EmGfx *gfx);

/* Register the delivered world's shared texture catalog with `gfx`
 * once per delivery/device, as the first draw does: the static world's triangles
 * (em_static_world_live, drawn before the owner units) sample the same
 * registry. 0, or -1 (reported). */
int em_owner_draw_live_textures(EmGfx *gfx);

/* Units kept for the current frame (the level smoke's count). */
uint32_t em_owner_draw_live_count(void);

/* Existing canonical storage, never a new allocation: scratch A/B/C at
 * 70003400..700034BF and the light rig at 00817BC0. Returns NULL outside
 * one span. An area binder may explicitly transfer the last writer's A/B
 * values here, then alias both pose and RCL views to these same bytes.
 * This accessor does not initialize, copy, reset or choose the last writer.
 * 70003AC0 remains RCL-owned and is deliberately not returned. */
uint8_t *em_owner_draw_live_memory(uint32_t address, uint32_t size);

/* Test hook: the kept unit i's parsed pieces, or NULL. */
const EmObjectUnitPieces *em_owner_draw_live_unit(uint32_t i);

/* Forget every kept unit and the registered-texture flag (a scene reset). */
void em_owner_draw_live_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* EM_OWNER_DRAW_LIVE_H */
