/* em_owner_draw_live.c - see em_owner_draw_live.h and docs/OWNER_DRAW.md. */
#include "game/em_owner_draw_live.h"
#include "game/em_norender.h"
#include "game/em_world_textures_live.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/em_actor_light_001D89D0.h"
#include "game/em_area01_math_owner.h"
#include "game/em_area02_math.h"
#include "game/em_area02_misc.h"
#include "game/em_anim_runtime_rest.h"
#include "game/em_face_attach.h"
#include "game/em_frame.h"
#include "game/em_game_internal.h"
#include "game/em_object_unit.h"
#include "game/em_area11_boxes.h"
#include "game/em_area11_roger.h"
#include "game/em_diag.h"
#include "game/em_effects_live.h"
#include "game/em_packet_chain_original.h"
#include "game/em_render_context_live.h"

/* Original addresses of the canonical storage this module reads through the
 * render context (em_render_context_live.h lists its ranges). */
#define D_00810610 0x00810610u   /* the view matrix (the live camera's pool) */
#define D_00810700 0x00810700u   /* area / sub-area bytes */
#define D_00251C50 0x00251C50u   /* the room rig table: 45 x 0x78 */
#define D_00253170 0x00253170u   /* 001D8340's fold seed */
#define D_00275674 0x00275674u   /* the GS block (arena) address word */
#define D_00275688 0x00275688u   /* the rig pointer word */
#define D_00250FB0 0x00250FB0u   /* 001CB3C0's attachment offset (3 words, render_context.emrc) */
#define SPR_3AC0 0x70003AC0u     /* the view-projection 001D1C50 copies */
#define CTX EM_RCL_CONTEXT
#define ARENA_END 0x007635C0u    /* the packet arena ends where the chain table starts */
#define POINT_LIGHT_WORDS (32u * 32u)
/* Page units kept per frame: host bookkeeping, not an original limit (the
 * original is bounded by the packet arena). 128 refused AREA16 g61's frame
 * where [10]'s boot effect 001F4840 breaks into its 001F3E30 mode-2 pieces
 * (2026-11-17); 512 is the chain page's own unit capacity
 * (EM_CHAIN_PAGE_UNITS_MAX). */
#define EM_OWNER_DRAW_LIVE_PAGE_UNITS 512u
#define METHOD_UNITS 1024u     /* EM_CHAIN_PAGE_WALKED_MAX */
#define METHOD_MODELS 32u

static struct {
    /* D_00817BC0, the rig record 001D8130 loads and 001D8340 / 001D8690
     * read. Only 001D89D0's chain reads or writes it. */
    uint32_t rig[EM_ACTOR_LIGHT_RIG_WORDS];
    const uint32_t *points;               /* context +0x220 (the point-light slots), per draw */
    EmActorLight light;
    EmOwnerDraw draw;
    EmOwnerServices services;
    EmOwnerServicesScratch spr;
    EmOwnerServicesChannel channel;
    uint32_t cursor_address;              /* the channel's original address at `channel.cursor` base */
    uint8_t *cursor_base;
    const uint32_t *owner_rgb;
    /* The frame's units, and the calls' log (this frame's, the last drawn
     * frame's). */
    EmObjectUnitPieces units[EM_OWNER_DRAW_LIVE_UNITS];
    uint32_t unit_count;
    EmOwnerDrawLiveLog log[EM_OWNER_DRAW_LIVE_UNITS], last[EM_OWNER_DRAW_LIVE_UNITS];
    uint32_t log_count, last_count;
    uint32_t unit_frame;
    /* The frame's units drawn so far (em_owner_draw_live_flush_walk), and
     * the first unit the post-step 0015C160 built (post_frame's). */
    uint32_t drawn;
    uint32_t post_first, post_frame;
    const EmWorldModels *bank;
    /* 001CB3C0 (the +0x90 attachment): the anim rest whose region table
     * serves its EE-address reads (the call's regions), and the face
     * attachment over this module's views. */
    EmAnimRest rest;
    EmFaceAttach face;
    uint32_t record;                      /* the owner's record address (001CB3C0 a0) */
    const EmOwnerDrawLiveRegion *regions;
    unsigned region_count;
    /* The attached calls' samples (this frame's, the last drawn frame's). */
    EmOwnerDrawLiveSample sample[EM_OWNER_DRAW_LIVE_SAMPLES], last_sample[EM_OWNER_DRAW_LIVE_SAMPLES];
    uint32_t sample_count, last_sample_count;
    /* 001CABA0: the four channel slots (only channel 3, context +0x1C, is
     * opened), and this frame's class-2 units by address. */
    EmOwnerServicesChannel channels[4];
    uint32_t ch3_address;
    uint8_t *ch3_base;
    EmObjectUnitPieces page_units[EM_OWNER_DRAW_LIVE_PAGE_UNITS];
    uint32_t page_address[EM_OWNER_DRAW_LIVE_PAGE_UNITS];
    uint32_t page_count, page_frame;
    /* The frame's draw-method units (001CB140's), which the chain page
     * walks as passes, and the blocks their REFs name. */
    uint32_t method_unit[METHOD_UNITS], method_count, method_frame;
    struct { uint32_t address, size; const uint8_t *bytes; } method_model[METHOD_MODELS];
    uint32_t method_models;
    const EmOwnerServicesOwner *page_owner;
    uint32_t page_record;
    EmOwnerDrawLivePageLog page_log[EM_OWNER_DRAW_LIVE_PAGE_LOG];
    uint32_t page_log_count;
    /* 001F3E30's mode-0 draw: the library models it bound (Roger export),
     * the open unit's start (001C7900's) and the token's bytes. */
    EmWorldModels library;
    uint32_t library_frame; /* the frame the library bank was filled in */
    uint32_t open_start, open_frame;
    int open;
    EmOwnerDrawLiveRegion token_region;
    /* 001CB4F0's units (the status hub's models, STATUS_FIELD.md 3j): the
     * models they REF (placed at their original addresses), this frame's
     * units by their channel-0 start, which the status list's walk draws
     * where it meets them (em_status_gs_page). */
    EmWorldModels status_bank;
    EmObjectUnitPieces status_units[EM_OWNER_DRAW_LIVE_STATUS_UNITS];
    uint32_t status_address[EM_OWNER_DRAW_LIVE_STATUS_UNITS];
    uint8_t status_state[EM_OWNER_DRAW_LIVE_STATUS_UNITS]; /* 1: the unit REFs its GS state */
    uint32_t status_count, status_frame;
    /* 001CB480's channel 1 (the status slot-1 list, +0x14) */
    uint32_t ch1_address;
    uint8_t *ch1_base;
} L;

static int report(uint32_t address, const char *what)
{
    fprintf(stderr, "em_owner_draw_live: %s (%08X)\n", what, (unsigned)address);
    return -1;
}

static const uint32_t *words(uint32_t address, uint32_t size)
{
    return (const uint32_t *)(const void *)em_rcl_bytes(address, size);
}

static uint32_t *words_mut(uint32_t address, uint32_t size)
{
    return (uint32_t *)(void *)em_rcl_bytes_mut(address, size);
}

/* ------------------------------------------------ the channel cursor */

/* The context's channel-0 cursor word (+0x10) as a host channel; the words
 * between the cursor and the arena's end are the channel's room. */
static int channel_open(void)
{
    uint32_t *cursor = words_mut(CTX + 0x10u, 4);
    if (!cursor || *cursor >= ARENA_END) return -1;
    uint8_t *p = em_rcl_bytes_mut(*cursor, ARENA_END - *cursor);
    if (!p) return -1;
    L.cursor_address = *cursor;
    L.cursor_base = p;
    L.channel.cursor = p;
    L.channel.end = p + (ARENA_END - *cursor);
    return 0;
}

static uint32_t channel_address(void)
{
    return L.cursor_address + (uint32_t)(L.channel.cursor - L.cursor_base);
}

static int channel_store(void)
{
    uint32_t *cursor = words_mut(CTX + 0x10u, 4);
    if (!cursor) return -1;
    *cursor = channel_address();
    return 0;
}

/* ------------------------------------------------ the workers */

static int w_001CA7B0(void *ctx, const float position[3], uint32_t radius, int32_t *flags)
{
    (void)ctx;
    uint32_t p[4] = {0, 0, 0, 0};
    memcpy(p, position, 12);
    return em_owner_draw_001CA7B0(&L.draw, p, radius, flags);
}

static int w_001D8C20(void *ctx, int32_t mode)
{
    (void)ctx;
    uint32_t *m = words_mut(CTX + 0x246Cu, 4);
    if (!m) return -1;
    *m = (uint32_t)mode;
    return 0;
}

static int w_owner_rgb(void *ctx, const EmOwnerServicesOwner *owner, uint32_t rgb[4])
{
    (void)ctx;
    (void)owner;
    if (!L.owner_rgb) return -1;
    memcpy(rgb, L.owner_rgb, 16);
    return 0;
}

static int w_001D1F80(void *ctx, int32_t a0, int32_t a1, int32_t a2)
{
    (void)ctx;
    /* The veil module writes at the context's cursor word: hand it over and
     * take it back. */
    if (channel_store() < 0) return -1;
    if (em_rcl_001D1F80(a0, a1, a2) < 0) return -1;
    const uint32_t *cursor = words(CTX + 0x10u, 4);
    if (!cursor || *cursor < L.cursor_address || *cursor > ARENA_END) return -1;
    L.channel.cursor = L.cursor_base + (*cursor - L.cursor_address);
    return 0;
}

static int w_001CA940(void *ctx, int32_t flags, const EmOwnerModel *model)
{
    (void)ctx;
    return em_owner_draw_001CA940(&L.draw, flags, model);
}

/* The face attachment's 001D1F80(0, 1, 0): the same cursor handover. */
static int face_1F80(void *ctx, int32_t a0, int32_t a1, int32_t a2)
{
    return w_001D1F80(ctx, a0, a1, a2);
}

/* The face attachment's 001D2910: the live render context's. */
static int face_2910(void *ctx, int32_t a0, uint32_t *result)
{
    (void)ctx;
    return em_rcl_001D2910(a0, result);
}

/* 001CB3C0(owner): em_face_attach_001CB3C0 over this module's channel,
 * scratch, owner-draw and light views (the rig record of 001D89D0), with
 * the call's regions as the EE bytes it reads by address (the record's
 * +0x80..+0x97, the attachment slot, the face resource), D_00250FB0 from
 * the render context's .data and the owner's node array as D_00275B40. */
static int face_bind(EmOwnerServicesOwner *owner)
{
    const uint32_t *offset = words(D_00250FB0, 12);
    if (!offset) return report(D_00250FB0, "D_00250FB0 is not in the render context's .data");
    if (!L.regions || L.region_count > EM_POSE_REGION_MAX)
        return report(0x001CB3C0u, "an owner with +0x90 != 0 drawn without the attachment's regions");
    EmAnimRest *r = &L.rest;
    memset(r, 0, sizeof *r);
    for (unsigned i = 0; i < L.region_count; ++i)
        r->world.region[i] = (EmPoseRegion){L.regions[i].address, L.regions[i].size,
                                            (uint8_t *)(uintptr_t)L.regions[i].bytes, 0};
    r->world.region_count = L.region_count;
    r->world.channel = &L.channel;
    r->world.channel_count = 1;
    r->world.scratch = &L.spr;
    r->workers.ctx = &L.face;
    r->workers.w_001D88B0 = em_face_attach_w_001D88B0;
    EmFaceAttach *f = &L.face;
    memset(f, 0, sizeof *f);
    f->world.anim = r;
    f->world.draw = &L.draw.world;
    f->world.light = &L.light;
    f->world.context_address = CTX;
    f->world.d00250FB0 = offset;
    f->world.d00275B40 = owner->bone;
    f->world.d00275B40_count = owner->bone_count;
    f->workers.w_001D1F80 = face_1F80;
    f->workers.w_001D2910 = face_2910;
    return 0;
}

static int w_001CB3C0(void *ctx, EmOwnerServicesOwner *owner)
{
    (void)ctx;
    if (face_bind(owner) < 0) return -1;
    EmFaceAttach *f = &L.face;
    EmAnimRest *r = &L.rest;
    if (em_face_attach_001CB3C0(f, L.record) < 0) {
        fprintf(stderr, "em_owner_draw_live: 001CB3C0 of %08X faulted: %08X/%d (anim rest %08X/%d, light %08X/%d)\n",
                (unsigned)L.record, (unsigned)f->fault.address, (int)f->fault.code, (unsigned)r->fault.address,
                (int)r->fault.code, (unsigned)L.light.fault.address, (int)L.light.fault.code);
        return -1;
    }
    return 0;
}

/* Every view, re-pointed before each draw (the render context's storage is
 * fixed, but its bind can come after this module's first use). */
static int bind_views(const EmWorldModels *bank)
{
    const uint32_t *view = words(D_00810610, 64);
    const uint32_t *planes = words(CTX + 0x2410u, 64);
    const uint32_t *c0c = words(CTX + 0x0Cu, 4), *c9c = words(CTX + 0x9Cu, 4);
    const uint32_t *arena = words(D_00275674, 4);
    uint32_t *c50 = words_mut(CTX + 0x50u, 16);
    uint32_t *mode = words_mut(CTX + 0x246Cu, 4);
    uint32_t *rigword = words_mut(D_00275688, 4);
    const uint32_t *c2380 = words(CTX + 0x2380u, 64);
    const uint32_t *table = words(D_00251C50, EM_ACTOR_LIGHT_TABLE_ENTRIES * 0x78u);
    const uint32_t *seed = words(D_00253170, 16);
    const uint8_t *area = em_rcl_bytes(D_00810700, 2);
    const uint32_t *vp = words(SPR_3AC0, 64);
    if (!view || !planes || !c0c || !c9c || !arena || !c50 || !mode || !rigword || !c2380 || !table ||
        !seed || !area || !vp)
        return report(0x00275670u, "the render context is not loaded and bound (a view is missing)");
    /* The point-light slots are the context's own +0x220 (the one pool,
     * em_rcl_point_lights), loaded with the area's lights. */
    L.points = words(CTX + 0x220u, POINT_LIGHT_WORDS * 4u);
    if (!g.point_lights_loaded || !L.points)
        return report(0x001D8340u, "the point-light pool (context +0x220) is not loaded");

    EmOwnerDrawWorld *d = &L.draw.world;
    d->d00810610 = view;
    d->ctx_2410 = planes;
    d->ctx_0C = c0c;
    d->ctx_9C = c9c;
    d->d00275674 = arena;
    d->channel = &L.channel;
    d->channel_count = 1;
    d->ctx_50 = c50;
    d->ctx_50_count = 4;
    d->models = bank;

    EmActorLightWorld *w = &L.light.world;
    w->d00275688 = rigword;
    w->d00817BC0 = L.rig;
    w->ctx_246C = (const int32_t *)(const void *)mode;
    w->ctx_000C = c0c;
    w->ctx_0220 = L.points;
    w->ctx_2380 = c2380;
    w->d00810700 = area;
    w->d00251C50 = table;
    w->d00253170 = seed;
    w->d00810610 = view;

    memcpy(L.spr.s3AC0, vp, 64);
    return 0;
}

/* ------------------------------------------------ the unit */

/* A REF target: the model bank, then the call's attachment regions (the
 * face resource's blocks, 001D3E40's REF to face + 0x40), then the render
 * context's storage. */
static const uint8_t *resolve(void *ctx, uint32_t address, uint32_t bytes)
{
    const uint8_t *p = em_world_models_bytes(ctx, address, bytes);
    if (p) return p;
    for (unsigned i = 0; i < L.region_count && L.regions; ++i) {
        const EmOwnerDrawLiveRegion *g = &L.regions[i];
        if (g->bytes && bytes <= g->size && address >= g->address && address - g->address <= g->size - bytes)
            return g->bytes + (address - g->address);
    }
    return em_rcl_bytes(address, bytes);
}

static uint8_t *morph_bytes(void *ctx, uint32_t address, uint32_t size, int write)
{
    (void)ctx;
    return write ? NULL : (uint8_t *)(uintptr_t)resolve(NULL, address, size);
}

static int morph_worker(void *ctx, uint32_t function, const uint32_t *a, unsigned na,
                          const uint32_t *f, unsigned nf, uint32_t *v0, uint32_t *f0)
{
    EmOwnerServicesOwner *owner = ctx;
    (void)f; (void)nf; (void)f0; *v0 = 0;
    switch (function) {
    case 0x001C7420u:
        return na == 3 && a[0] == L.record
                   ? em_owner_services_001C7420(&L.services, owner, a[1], a[2], NULL) : -1;
    case 0x001CB2C0u:
        return na == 3 ? em_anim_rest_001CB2C0(&L.rest, a[0], a[1], a[2]) : -1;
    case 0x001D1F80u:
        return na == 3 ? w_001D1F80(NULL, a[0], a[1], a[2]) : -1;
    case 0x001D3F50u:
        return na == 1 ? em_face_attach_001D3F50(&L.face, a[0]) : -1;
    default: return -1;
    }
}

int em_owner_draw_live_001CB360(EmOwnerServicesOwner *owner, const uint32_t rgb[4], uint32_t record,
                                const EmOwnerDrawLiveRegion *regions, unsigned region_count)
{
    if (!owner || !rgb || !regions || !region_count || region_count > EM_OWNER_DRAW_LIVE_REGIONS)
        return report(0x001CB360u, "missing morph-model views");
    if (em_rcl_fault() || bind_views(NULL) < 0 || channel_open() < 0) return -1;
    const uint32_t frame = em_frame_counter();
    if (L.unit_frame != frame) {
        L.unit_frame = frame; L.unit_count = L.log_count = L.sample_count = L.drawn = 0;
    }
    if (L.unit_count >= EM_OWNER_DRAW_LIVE_UNITS) return report(0x001CB360u, "unit storage is full");
    EmActorLightBinding binding = {0};
    binding.light = &L.light; binding.w_owner_rgb = w_owner_rgb;
    L.owner_rgb = rgb; L.record = record; L.regions = regions; L.region_count = region_count;
    memset(&L.light.fault, 0, sizeof L.light.fault);
    memset(&L.draw.fault, 0, sizeof L.draw.fault);
    memset(&L.services, 0, sizeof L.services);
    L.services.world.d00275B40 = owner->bone;
    L.services.world.d00275B40_count = owner->bone_count;
    L.services.world.scratch = &L.spr;
    L.services.world.channel = &L.channel; L.services.world.channel_count = 1;
    L.services.workers.ctx = &binding;
    L.services.workers.w_001D89D0 = em_actor_light_w_001D89D0;
    const uint8_t *start = L.channel.cursor;
    EmA01Math math = {0}; math.ctx = owner; math.view = morph_bytes; math.call = morph_worker;
    int rc = face_bind(owner);
    if (!rc) rc = em_area01_math_001CB360(&math, record);
    if (!rc) rc = channel_store();
    if (!rc) {
        const char *why = NULL;
        EmObjectUnitPieces *unit = &L.units[L.unit_count];
        uint32_t size = (uint32_t)(L.channel.cursor - start);
        rc = em_object_unit_parse_one(start, size, resolve, NULL, unit, &why);
        if (!rc && (unit->bytes != size || unit->unit.program != EM_GFX_OBJECT_FACE)) rc = -1;
        if (!rc) ++L.unit_count;
        else fprintf(stderr, "em_owner_draw_live: 001CB360 unit refused: %s\n", why ? why : "unit shape");
    }
    L.owner_rgb = NULL; L.regions = NULL; L.region_count = 0;
    return rc < 0 ? report(0x001CB360u, "morph-model draw faulted") : 0;
}

static uint32_t fnv(uint32_t h, const uint32_t *w, uint32_t n)
{
    for (uint32_t i = 0; i < n; ++i)
        for (unsigned b = 0; b < 4u; ++b) h = (h ^ ((w[i] >> (8u * b)) & 0xFFu)) * 16777619u;
    return h;
}

/* 001D8C20(mode), then 001D89D0(owner, 0x70003400, 0x70003440, owner +
 * 0x80) over the same views (see the header). */
int em_owner_draw_live_light(int32_t mode, const EmOwnerServicesOwner *owner, const uint32_t rgb[4],
                             float a[16], float b[16])
{
    if (!owner || !rgb || !a || !b) return report(0x001D89D0u, "NULL argument");
    if (em_rcl_fault()) return report(em_rcl_fault(), "the render context has faulted");
    if (bind_views(NULL) < 0) return -1;
    if (w_001D8C20(NULL, mode) < 0) return report(0x001D8C20u, "the context +0x246C view is missing");
    static EmActorLightBinding binding;
    binding.light = &L.light;
    binding.ctx = NULL;
    binding.w_owner_rgb = w_owner_rgb;
    L.owner_rgb = rgb;
    memset(&L.light.fault, 0, sizeof L.light.fault);
    const int rc = em_actor_light_w_001D89D0(&binding, owner, a, b);
    L.owner_rgb = NULL;
    if (rc < 0)
        return report(L.light.fault.address, "001D89D0 faulted");
    return 0;
}

/* 001D8C20(mode) alone (001CB4F0's mode reset after its draw). */
int em_owner_draw_live_light_mode(int32_t mode)
{
    if (em_rcl_fault()) return report(em_rcl_fault(), "the render context has faulted");
    if (w_001D8C20(NULL, mode) < 0) return report(0x001D8C20u, "the context +0x246C view is missing");
    return 0;
}

int em_owner_draw_live_001CAA00(const EmWorldModels *bank, EmOwnerServicesOwner *owner,
                                const uint32_t rgb[4], uint32_t record)
{
    return em_owner_draw_live_001CAA00_attached(bank, owner, rgb, record, NULL, 0);
}

/* The bytes of the call's region holding [address, address + size), or
 * NULL. */
static const uint8_t *region_bytes(const EmOwnerDrawLiveRegion *regions, unsigned count, uint32_t address,
                                   uint32_t size)
{
    for (unsigned i = 0; i < count; ++i) {
        const EmOwnerDrawLiveRegion *g = &regions[i];
        if (g->bytes && size <= g->size && address >= g->address && address - g->address <= g->size - size)
            return g->bytes + (address - g->address);
    }
    return NULL;
}

/* An attached call's inputs, before 001CAA00 runs (see the header). */
static EmOwnerDrawLiveSample *sample_inputs(const EmOwnerServicesOwner *owner, uint32_t record,
                                            const EmOwnerDrawLiveRegion *regions, unsigned count)
{
    if (L.sample_count >= EM_OWNER_DRAW_LIVE_SAMPLES) return NULL;
    EmOwnerDrawLiveSample *m = &L.sample[L.sample_count];
    memset(m, 0, sizeof *m);
    m->frame = em_frame_counter();
    m->record = record;
    for (unsigned i = 0; i < count; ++i)
        if (regions[i].address == record && regions[i].bytes) {
            m->record_size = regions[i].size < EM_OWNER_DRAW_LIVE_SAMPLE_RECORD ? regions[i].size
                                                                               : EM_OWNER_DRAW_LIVE_SAMPLE_RECORD;
            memcpy(m->record_bytes, regions[i].bytes, m->record_size);
        }
    m->node_count = owner->bone_count;
    for (uint32_t k = 0; k < owner->bone_count && k < EM_OWNER_SERVICES_MAX_BONES; ++k)
        if (owner->bone[k]) memcpy(m->nodes[k], owner->bone[k]->world, 64);
    const uint8_t *slot = owner->attachment ? region_bytes(regions, count, owner->attachment, 0xD0) : NULL;
    if (slot) {
        m->slot_address = owner->attachment;
        memcpy(m->slot, slot, sizeof m->slot);
    }
    const EmOwnerDrawWorld *d = &L.draw.world;
    memcpy(m->view_810610, d->d00810610, 64);
    memcpy(m->planes_2410, d->ctx_2410, 64);
    memcpy(m->vp_3AC0, L.spr.s3AC0, 64);
    m->ctx_0C = *d->ctx_0C;
    m->ctx_9C = *d->ctx_9C;
    memcpy(m->rig, L.rig, sizeof m->rig);
    m->rig_word = *L.light.world.d00275688;
    memcpy(m->area, L.light.world.d00810700, 2);
    ++L.sample_count;
    return m;
}

static void log_face(EmOwnerDrawLiveLog *log, const EmObjectUnitPieces *p)
{
    if (em_diag_digests()) {                      /* the tick log's only (em_diag.h) */
        uint32_t h = fnv(2166136261u, p->color, 16);
        h = fnv(h, p->nodes, 32);
        log->face = fnv(h, p->weights, 8);
    }
    log->face_bytes = p->bytes;
}

int em_owner_draw_live_001CAA00_attached(const EmWorldModels *bank, EmOwnerServicesOwner *owner,
                                         const uint32_t rgb[4], uint32_t record,
                                         const EmOwnerDrawLiveRegion *regions, unsigned region_count)
{
    if (!bank || !owner || !rgb) return report(0x001CAA00u, "NULL argument");
    if (region_count > EM_OWNER_DRAW_LIVE_REGIONS || (region_count && !regions))
        return report(0x001CB3C0u, "more attachment regions than EM_OWNER_DRAW_LIVE_REGIONS");
    if (em_rcl_fault()) return report(em_rcl_fault(), "the render context has faulted");
    if (bind_views(bank) < 0) return -1;
    if (channel_open() < 0) return report(0x00811CD0u, "the channel-0 cursor is outside the packet arena");
    const uint32_t frame = em_frame_counter();
    if (L.unit_frame != frame) {
        L.unit_frame = frame;
        L.unit_count = 0;
        L.log_count = 0;
        L.sample_count = 0;
        L.drawn = 0;
    }
    if (L.log_count >= EM_OWNER_DRAW_LIVE_UNITS)
        return report(0x001CAA00u, "more 001CAA00 calls in one frame than EM_OWNER_DRAW_LIVE_UNITS");
    EmOwnerDrawLiveLog *log = &L.log[L.log_count++];
    memset(log, 0, sizeof *log);
    log->record = record;
    {
        const float *point = owner->pos;          /* 001CAA00's position */
        if (owner->pose_bone != 0xFF && owner->pose_bone < owner->bone_count && owner->bone[owner->pose_bone])
            point = owner->bone[owner->pose_bone]->world + 12;
        memcpy(log->point, point, sizeof log->point);
        log->pose = 2166136261u;
        if (em_diag_digests())                     /* the tick log's only (em_diag.h) */
            for (uint32_t k = 0; k < owner->bone_count && k < EM_OWNER_SERVICES_MAX_BONES; ++k)
                if (owner->bone[k])
                    log->pose = fnv(log->pose, (const uint32_t *)(const void *)owner->bone[k]->world, 16);
    }

    static EmActorLightBinding binding;
    binding.light = &L.light;
    binding.ctx = NULL;
    binding.w_owner_rgb = w_owner_rgb;
    L.owner_rgb = rgb;
    memset(&L.light.fault, 0, sizeof L.light.fault);
    memset(&L.draw.fault, 0, sizeof L.draw.fault);

    EmOwnerServices *s = &L.services;
    memset(s, 0, sizeof *s);
    s->world.d00275B40 = owner->bone;              /* 001CB590: the owner's own +0x110 */
    s->world.d00275B40_count = owner->bone_count;
    s->world.scratch = &L.spr;
    s->world.channel = &L.channel;
    s->world.channel_count = 1;
    s->workers.ctx = &binding;
    s->workers.w_001CA7B0 = w_001CA7B0;
    s->workers.w_001D8C20 = w_001D8C20;
    s->workers.w_001D89D0 = em_actor_light_w_001D89D0;
    s->workers.w_001D1F80 = w_001D1F80;
    s->workers.w_001CA940 = w_001CA940;
    s->workers.w_001CB3C0 = w_001CB3C0;

    const uint32_t start = channel_address();
    uint8_t *const unit = L.channel.cursor;
    L.record = record;
    L.regions = regions;
    L.region_count = region_count;
    EmOwnerDrawLiveSample *sample = region_count ? sample_inputs(owner, record, regions, region_count) : NULL;
    const int rc = em_owner_services_001CAA00(s, owner);
    L.owner_rgb = NULL;
    if (rc < 0 || s->fault.code) {
        L.regions = NULL;
        L.region_count = 0;
        fprintf(stderr, "em_owner_draw_live: 001CAA00 faulted: services %08X/%d, draw %08X/%d, light %08X/%d\n",
                (unsigned)s->fault.address, (int)s->fault.code, (unsigned)L.draw.fault.address,
                (int)L.draw.fault.code, (unsigned)L.light.fault.address, (int)L.light.fault.code);
        return -1;
    }
    if (channel_store() < 0) {
        L.regions = NULL;
        L.region_count = 0;
        return report(0x00811CD0u, "the channel-0 cursor could not be stored");
    }
    const uint32_t used = channel_address() - start;
    if (sample) {
        sample->unit_address = start;
        sample->unit_bytes = used < EM_OWNER_DRAW_LIVE_SAMPLE_UNIT ? used : EM_OWNER_DRAW_LIVE_SAMPLE_UNIT;
        memcpy(sample->unit, unit, sample->unit_bytes);
    }
    if (!used) {                                   /* 001CA7B0 culled it, no attachment */
        L.regions = NULL;
        L.region_count = 0;
        return owner->attachment ? report(0x001CB3C0u, "an owner with +0x90 != 0 appended no face unit") : 0;
    }
    /* The bytes are the owner's unit (unless 001CA7B0 culled it), then
     * 001CB3C0's face unit while +0x90 != 0 (appended even for a culled
     * body). Each is parsed in build order and kept for the flush. */
    EmObjectUnitPieces *p = NULL;
    uint32_t at = 0;
    unsigned parsed = 0;
    while (at < used) {
        if (L.unit_count >= EM_OWNER_DRAW_LIVE_UNITS) {
            L.regions = NULL;
            L.region_count = 0;
            return report(0x001CAA00u, "more drawn units in one frame than EM_OWNER_DRAW_LIVE_UNITS");
        }
        const char *why = NULL;
        EmObjectUnitPieces *q = &L.units[L.unit_count];
        const int one = em_object_unit_parse_one(unit + at, used - at, resolve, (void *)bank, q, &why);
        const int face = !one && q->unit.program == EM_GFX_OBJECT_FACE;
        /* The owner unit comes first and never after a face; the face unit
         * only with +0x90 != 0, at most once. */
        if (!one && ((face && !owner->attachment) || (!face && parsed) || (face && at + q->bytes != used))) {
            why = "the owner's bytes are not [owner unit][001CB3C0's face unit]";
        }
        if (one || why) {
            fprintf(stderr, "em_owner_draw_live: the unit at %08X is refused: %s\n", (unsigned)(start + at),
                    why ? why : "(no reason)");
            L.regions = NULL;
            L.region_count = 0;
            return -1;
        }
        if (face) {
            log_face(log, q);
            if (sample) sample->face_bytes = q->bytes;
        } else {
            p = q;
        }
        ++L.unit_count;
        ++parsed;
        at += q->bytes;
    }
    L.regions = NULL;
    L.region_count = 0;
    if (owner->attachment && !log->face_bytes)       /* 001CB3C0 always appends its unit */
        return report(0x001CB3C0u, "an owner with +0x90 != 0 appended no face unit");
    L.bank = bank;
    log->bytes = used - log->face_bytes;
    if (!p) return 0;                              /* the body was culled: the face alone */
    log->clip = p->unit.clip;
    if (!em_diag_digests()) return 0;              /* the digests: the tick log's only */
    const uint32_t basis = 2166136261u;
    log->points = fnv(basis, L.points, POINT_LIGHT_WORDS);
    log->colour = fnv(basis, p->color, 16);
    log->light = log->position = log->light_rig = basis;
    for (uint32_t k = 0; k < p->unit.node_count; ++k) {
        log->position = fnv(log->position, p->nodes + 32u * k, 16);
        log->light = fnv(log->light, p->nodes + 32u * k + 16u, 16);
        for (uint32_t r = 0; r < 4u; ++r)       /* lanes y, z: the rig slots 1 and 2 */
            log->light_rig = fnv(log->light_rig, p->nodes + 32u * k + 16u + 4u * r + 1u, 2);
    }
    return 0;
}

/* ------------------------------------------------ 001CABA0 (channel 3) */

/* The context's channel-3 cursor word (+0x1C) as host channel 3. */
static int ch3_open(void)
{
    memset(L.channels, 0, sizeof L.channels);
    uint32_t *cursor = words_mut(CTX + 0x1Cu, 4);
    if (!cursor || *cursor >= ARENA_END) return -1;
    uint8_t *p = em_rcl_bytes_mut(*cursor, ARENA_END - *cursor);
    if (!p) return -1;
    L.ch3_address = *cursor;
    L.ch3_base = p;
    L.channels[3].cursor = p;
    L.channels[3].end = p + (ARENA_END - *cursor);
    return 0;
}

static uint32_t ch3_address(const uint8_t *at) { return L.ch3_address + (uint32_t)(at - L.ch3_base); }

static int ch3_store(void)
{
    uint32_t *cursor = words_mut(CTX + 0x1Cu, 4);
    if (!cursor) return -1;
    *cursor = ch3_address(L.channels[3].cursor);
    return 0;
}

/* 001D1F80(3, a1, a2): the veil module writes at context +0x1C. */
static int ch3_1F80(void *ctx, int32_t a0, int32_t a1, int32_t a2)
{
    (void)ctx;
    if (a0 != 3 || ch3_store() < 0) return -1;
    if (em_rcl_001D1F80(a0, a1, a2) < 0) return -1;
    const uint32_t *cursor = words(CTX + 0x1Cu, 4);
    if (!cursor || *cursor < L.ch3_address || *cursor > ARENA_END) return -1;
    L.channels[3].cursor = L.ch3_base + (*cursor - L.ch3_address);
    return 0;
}

static int w_001D3990(void *ctx, const EmOwnerModel *model)
{
    (void)ctx;
    const EmWorldModel *m = L.bank ? em_world_models_of(L.bank, model) : NULL;
    if (!m) return report(0x001D3990u, "001D3990 of a model outside the owner's bank");
    return em_owner_draw_001D3900(&L.draw, 3, m->address, m->w04, ch3_1F80, NULL);
}

static int w_001D3D90(void *ctx, const EmOwnerModel *model)
{
    (void)ctx;
    const EmWorldModel *m = L.bank ? em_world_models_of(L.bank, model) : NULL;
    if (!m) return report(0x001D3D90u, "001D3D90 of a model outside the owner's bank");
    return em_owner_draw_001D3CF0(&L.draw, 3, m->address, m->w04, ch3_1F80, NULL);
}

int em_owner_draw_live_001D3990_at(uint32_t model, uint32_t w04)
{
    if (em_rcl_fault() || ch3_open()<0) return -1;
    /* This submit needs no actor, animation, rig, or parsed model bank. */
    EmOwnerDraw draw={0};
    draw.world.ctx_0C=words(CTX+0x0Cu,4);
    draw.world.ctx_9C=words(CTX+0x9Cu,4);
    draw.world.d00275674=words(D_00275674,4);
    draw.world.ctx_50=words_mut(CTX+0x50u,16);
    draw.world.ctx_50_count=4;
    draw.world.channel=L.channels; draw.world.channel_count=4;
    if (em_owner_draw_001D3900(&draw,3,model,w04,ch3_1F80,NULL)<0)
        return report(draw.fault.address,"001D3990 raw-model submit faulted");
    return ch3_store();
}

int em_owner_draw_live_001D3D90_at(uint32_t model, uint32_t w04)
{
    if (em_rcl_fault() || ch3_open()<0) return -1;
    EmOwnerDraw draw={0};
    draw.world.ctx_0C=words(CTX+0x0Cu,4);
    draw.world.ctx_9C=words(CTX+0x9Cu,4);
    draw.world.d00275674=words(D_00275674,4);
    draw.world.ctx_50=words_mut(CTX+0x50u,16);
    draw.world.ctx_50_count=4;
    draw.world.channel=L.channels; draw.world.channel_count=4;
    if (em_owner_draw_001D3CF0(&draw,3,model,w04,ch3_1F80,NULL)<0)
        return report(draw.fault.address,"001D3D90 raw-model submit faulted");
    return ch3_store();
}

/* Parse into the next slot, but publish its address only after the caller's
 * original work succeeds. This cache owns no original packet bytes. */
static int page_parse(uint32_t start, uint32_t end, EmObjectUnitResolve resolver, void *ctx, int light)
{
    if (!resolver || end<start || end-start<16)
        return report(start,"raw-model page unit has missing inputs");
    uint32_t size=end-start;
    const uint8_t *unit=em_rcl_bytes(start,size);
    uint16_t qwc=1; uint32_t target=1;
    if (unit) { memcpy(&qwc,unit+size-16,2);memcpy(&target,unit+size-12,4); }
    if (!unit || unit[size-13]!=0x60u || qwc || target)
        return report(start,"raw-model unit does not end in RET");
    uint32_t frame=em_frame_counter();
    if (L.page_frame!=frame) { L.page_frame=frame; L.page_count=0; L.page_log_count=0; }
    if (L.page_count>=EM_OWNER_DRAW_LIVE_PAGE_UNITS)
        return report(start,"raw-model page unit cache is full");
    const char *why=NULL;
    EmObjectUnitPieces *q=&L.page_units[L.page_count];
    int rc=light==2 ? em_object_unit_parse_light_clip(unit,size-16,resolver,ctx,q,&why)
         : light ? em_object_unit_parse_light(unit,size-16,resolver,ctx,q,&why)
                 : em_object_unit_parse(unit,size-16,resolver,ctx,q,&why);
    if (rc<0 || q->unit.gs_class!=2u) {
        fprintf(stderr,"em_owner_draw_live: raw-model unit at %08X refused: %s\n",(unsigned)start,
                why ? why : "not a class-2 unit");
        return -1;
    }
    return 0;
}

int em_owner_draw_live_page_register(uint32_t start, uint32_t end,
                                      EmObjectUnitResolve resolver, void *ctx)
{
    if (em_rcl_fault() || page_parse(start,end,resolver,ctx,0)<0) return -1;
    L.page_address[L.page_count++]=start;
    return 0;
}

static int caac0_packet(const uint32_t position[4], uint32_t start, EmObjectUnitResolve resolver, void *ctx,
                        int light);
/* 1 when the list at start opens as an object unit does (001C7420 /
 * 001C7900's colour CNT: a CNT tag of 5 quadwords), 0 when it does not, -1
 * (reported) when it cannot be read. A list that does not is not an object
 * unit: 001CAAC0 files it on the page as it is (its depth key and 001CB760
 * are the same), and the page walk follows it as the original's DMA does
 * (em_chain_page; an unknown tag there is its own fault). AREA17's creature
 * haze 001E04E0 (decomp src/func_001E04E0.c) is one: its list begins with
 * what its 001D6B10, 001D1F80, 001D6BA0 and 001D1FF0 (channel 3) put at the
 * cursor, then 15 CNT rows of one VIF DIRECT each, 001D1F20 / 001D1FF0's
 * packets and the closing RET; it sets its own draw environment, so it is
 * also a pass (own_environment). */
static int object_unit_start(uint32_t start)
{
    const uint8_t *u=em_rcl_bytes(start,16);
    if (!u) return report(start,"001CAAC0's list is outside the render context");
    uint32_t tag;
    memcpy(&tag,u,4);
    return ((tag>>28)&7u)==1u && (tag&0xFFFFu)==5u;
}
/* 1 when the list at start opens with its own draw environment: its first
 * CNT carries a VIF DIRECT whose GIF packet (PACKED, A+D) writes FRAME_1
 * (register 0x4C), as 001D6B10's 001D6930 leaves it at channel 3's cursor
 * (render to a texture page; the list REFs the frame's draw environment
 * back at its end). 0 when it does not, -1 (reported) when it cannot be
 * read. AREA17's creature haze 001E04E0 is one (001D6B10(3, 0x258000, 8,
 * 8) first). The page consumer draws such a list as a pass
 * (em_rcl_page_pass), as AREA16's water chain (001CAAC0_chain). */
static int own_environment(uint32_t start)
{
    const uint8_t *t=em_rcl_bytes(start,16);
    if (!t) return report(start,"001CAAC0's list is outside the render context");
    uint32_t tag; memcpy(&tag,t,4);
    const uint32_t qwc=tag&0xFFFFu;
    if (((tag>>28)&7u)!=1u || !qwc) return 0;                 /* a CNT with data */
    const uint8_t *d=em_rcl_bytes(start,16u+16u*qwc);
    if (!d) return report(start,"001CAAC0's first CNT is outside the render context");
    /* the VIF codes: the data's words (the tag's upper half is not
     * transferred: the page's DMA runs without TTE, em_chain_page) */
    uint32_t vif[4*64]; const uint32_t nv=4u*(qwc<64u?qwc:64u);
    for (uint32_t i=0;i<nv;++i) memcpy(&vif[i],d+16u+4u*i,4);
    for (uint32_t i=0;i<nv;++i) {
        const uint32_t cmd=(vif[i]>>24)&0x7Fu;
        if (cmd==0x00u || cmd==0x10u || cmd==0x11u || cmd==0x13u) continue;   /* NOP, FLUSHE / FLUSH / FLUSHA */
        if (cmd!=0x50u) return 0;                                  /* DIRECT only */
        /* the GIF data starts at the next quadword boundary */
        const uint32_t off=16u+4u*(i+1u), gif=(off+15u)&~15u, size=16u*(vif[i]&0xFFFFu);
        if (gif+size>16u+16u*qwc || size<16u) return 0;
        uint64_t g; memcpy(&g,d+gif,8);
        uint64_t regs; memcpy(&regs,d+gif+8u,8);
        const uint32_t nloop=(uint32_t)(g&0x7FFFu), flg=(uint32_t)(g>>58)&3u, nreg=(uint32_t)(g>>60)&15u;
        if (flg!=0u || nreg!=1u || (regs&15u)!=0xEu || 16u+16u*nloop>size) return 0;
        for (uint32_t k=0;k<nloop;++k)
            if (d[gif+16u+16u*k+8u]==0x4Cu) return 1;
        return 0;
    }
    return 0;
}

int em_owner_draw_live_001CAAC0_packet(const uint32_t position[4], uint32_t start,
                                      EmObjectUnitResolve resolver, void *ctx)
{
    return caac0_packet(position, start, resolver, ctx, 1);
}
int em_owner_draw_live_001CAAC0_sprite(const uint32_t position[4], uint32_t start,
                                      EmObjectUnitResolve resolver, void *ctx)
{
    return caac0_packet(position, start, resolver, ctx, 2);
}
static int caac0_packet(const uint32_t position[4], uint32_t start, EmObjectUnitResolve resolver, void *ctx,
                        int light)
{
    const uint32_t *cursor=words(CTX+0x1Cu,4), *vp=words(SPR_3AC0,64);
    EmPacketChain *pc=em_rcl_packet_chain();
    if (!position || !cursor || !vp || !pc)
        return report(0x001CAAC0u,"raw-model page insertion has missing inputs");
    const int unit=object_unit_start(start);
    if (unit<0) return -1;
    if (unit && page_parse(start,*cursor,resolver,ctx,light)<0) return -1;
    EmOwnerServicesScratch scratch={0}; memcpy(scratch.s3AC0,vp,64);
    EmAnimRest rest={0};
    rest.world.region[0]=(EmPoseRegion){0x7F000000u,16,(uint8_t *)(const void *)position,0};
    rest.world.region_count=1; rest.world.scratch=&scratch;
    rest.workers.ctx=pc; rest.workers.w_001CB760=em_packet_chain_w_001CB760;
    if (em_anim_rest_001CAAC0(&rest,0x7F000000u,start,NULL)<0)
        return report(rest.fault.address,"raw-model depth insertion faulted");
    if (unit) L.page_address[L.page_count++]=start;
    else {
        const int own=own_environment(start);
        if (own<0) return -1;
        if (own && em_rcl_page_pass(start)<0)
            return report(0x001CAAC0u,"raw-model depth insertion: no pass slot left");
    }
    return 0;
}

int em_owner_draw_live_001CAAC0_chain(const uint32_t position[4], uint32_t start)
{
    const uint32_t *vp=words(SPR_3AC0,64);
    EmPacketChain *pc=em_rcl_packet_chain();
    if (!position || !vp || !pc)
        return report(0x001CAAC0u,"chain depth insertion has missing inputs");
    EmOwnerServicesScratch scratch={0}; memcpy(scratch.s3AC0,vp,64);
    EmAnimRest rest={0};
    rest.world.region[0]=(EmPoseRegion){0x7F000000u,16,(uint8_t *)(uintptr_t)position,0};
    rest.world.region_count=1; rest.world.scratch=&scratch;
    rest.workers.ctx=pc; rest.workers.w_001CB760=em_packet_chain_w_001CB760;
    if (em_anim_rest_001CAAC0(&rest,0x7F000000u,start,NULL)<0)
        return report(rest.fault.address,"chain depth insertion faulted");
    /* The chain sets its own draw environment (001D6B10 renders the ripple
     * texture: FRAME_1 into a texture page) and REFs the frame's back: the
     * page consumer draws it as a pass (em_rcl_page_pass). */
    if (em_rcl_page_pass(start)<0)
        return report(0x001CAAC0u,"chain depth insertion: no pass slot left");
    return 0;
}

/* 001CAAC0(owner + 0xB0, node): em_anim_rest_001CAAC0 over the owner's
 * +0xB0 quadword and the scratchpad view-projection, its 001CB760 the
 * render context's packet chain (the page D_007635C0). */
static int w_001CAAC0(void *ctx, const EmOwnerServicesOwner *owner, const uint8_t *node)
{
    (void)ctx;
    EmPacketChain *pc = em_rcl_packet_chain();
    if (!pc || !owner || L.page_owner != owner) return -1;
    EmAnimRest *r = &L.rest;
    memset(r, 0, sizeof *r);
    r->world.region[0] = (EmPoseRegion){L.page_record + 0xB0u, 16, (uint8_t *)(uintptr_t)owner->pos, 0};
    r->world.region_count = 1;
    r->world.scratch = &L.spr;
    r->workers.ctx = pc;
    r->workers.w_001CB760 = em_packet_chain_w_001CB760;
    int32_t key = 0;
    if (em_anim_rest_001CAAC0(r, L.page_record + 0xB0u, ch3_address(node), &key) < 0)
        return report(r->fault.address, "001CAAC0 faulted");
    return 0;
}

/* 001CACC0's passes (001D39A0 / 001D3DA0 on channel 3, GS class 3). */
static int w_001D39A0(void *ctx, const EmOwnerModel *model)
{
    (void)ctx;
    const EmWorldModel *m = L.bank ? em_world_models_of(L.bank, model) : NULL;
    if (!m) return report(0x001D39A0u, "001D39A0 of a model outside the owner's bank");
    return em_owner_draw_001D39A0(&L.draw, 3, m->address, m->w04, ch3_1F80, NULL);
}

static int w_001D3DA0(void *ctx, const EmOwnerModel *model)
{
    (void)ctx;
    const EmWorldModel *m = L.bank ? em_world_models_of(L.bank, model) : NULL;
    if (!m) return report(0x001D3DA0u, "001D3DA0 of a model outside the owner's bank");
    return em_owner_draw_001D3DA0(&L.draw, 3, m->address, m->w04, ch3_1F80, NULL);
}

/* 001CACC0's 001CB760(D_007635C0, 0, node) (an owner with +0x02 bit 0x40):
 * the render context's packet chain, the unit's start by its address. */
static int w_001CB760_node(void *ctx, uint32_t table, int32_t id, const uint8_t *node)
{
    (void)ctx;
    EmPacketChain *pc = em_rcl_packet_chain();
    if (!pc || !node) return -1;
    if (em_packet_chain_w_001CB760(pc, table, id, ch3_address(node)) < 0)
        return report(0x001CB760u, "001CB760 faulted");
    return 0;
}

static int page_draw(const EmWorldModels *bank, EmOwnerServicesOwner *owner, const uint32_t rgb[4],
                     uint32_t record, uint32_t fn);

int em_owner_draw_live_001CABA0(const EmWorldModels *bank, EmOwnerServicesOwner *owner,
                                const uint32_t rgb[4], uint32_t record)
{
    return page_draw(bank, owner, rgb, record, 0x001CABA0u);
}

int em_owner_draw_live_001CACC0(const EmWorldModels *bank, EmOwnerServicesOwner *owner,
                                const uint32_t rgb[4], uint32_t record)
{
    return page_draw(bank, owner, rgb, record, 0x001CACC0u);
}

/* 001CABA0 (class 2) or 001CACC0 (class 3) over the same views. */
static int page_draw(const EmWorldModels *bank, EmOwnerServicesOwner *owner, const uint32_t rgb[4],
                     uint32_t record, uint32_t fn)
{
    const int kind3 = fn == 0x001CACC0u;
    const uint32_t gs_class = kind3 ? 3u : 2u;
    if (!bank || !owner || !rgb) return report(fn, "NULL argument");
    if (em_rcl_fault()) return report(em_rcl_fault(), "the render context has faulted");
    if (bind_views(bank) < 0) return -1;
    if (ch3_open() < 0) return report(0x00811CDCu, "the channel-3 cursor is outside the packet arena");
    const uint32_t frame = em_frame_counter();
    if (L.page_frame != frame) {
        L.page_frame = frame;
        L.page_count = 0;
        L.page_log_count = 0;
    }
    if (L.page_log_count >= EM_OWNER_DRAW_LIVE_PAGE_LOG)
        return report(fn, "more 001CABA0 / 001CACC0 calls in one frame than EM_OWNER_DRAW_LIVE_PAGE_LOG");
    EmOwnerDrawLivePageLog *log = &L.page_log[L.page_log_count++];
    memset(log, 0, sizeof *log);
    log->record = record;
    memcpy(log->rgb, rgb, sizeof log->rgb);
    if (L.page_count >= EM_OWNER_DRAW_LIVE_PAGE_UNITS)
        return report(fn, "more 001CABA0 / 001CACC0 units in one frame than EM_OWNER_DRAW_LIVE_PAGE_UNITS");
    L.bank = bank;
    EmOwnerDrawWorld *d = &L.draw.world;
    d->channel = L.channels;
    d->channel_count = 4;
    static EmActorLightBinding binding;
    binding.light = &L.light;
    binding.ctx = NULL;
    binding.w_owner_rgb = w_owner_rgb;
    L.owner_rgb = rgb;
    memset(&L.light.fault, 0, sizeof L.light.fault);
    memset(&L.draw.fault, 0, sizeof L.draw.fault);
    EmOwnerServices *s = &L.services;
    memset(s, 0, sizeof *s);
    s->world.d00275B40 = owner->bone;              /* 001CB590: the owner's own +0x110 */
    s->world.d00275B40_count = owner->bone_count;
    s->world.scratch = &L.spr;
    s->world.channel = L.channels;
    s->world.channel_count = 4;
    s->workers.ctx = &binding;
    s->workers.w_001CA7B0 = w_001CA7B0;
    s->workers.w_001D8C20 = w_001D8C20;
    s->workers.w_001D89D0 = em_actor_light_w_001D89D0;
    s->workers.w_001D3990 = w_001D3990;
    s->workers.w_001D3D90 = w_001D3D90;
    s->workers.w_001CAAC0 = w_001CAAC0;
    s->workers.w_001D39A0 = w_001D39A0;
    s->workers.w_001D3DA0 = w_001D3DA0;
    s->workers.w_001CB760 = w_001CB760_node;
    L.page_owner = owner;
    L.page_record = record;
    const uint32_t start = L.ch3_address;
    uint8_t *const unit = L.channels[3].cursor;
    const int rc = kind3 ? em_owner_services_001CACC0(s, owner, owner->model)
                         : em_owner_services_001CABA0(s, owner, owner->model);
    L.owner_rgb = NULL;
    L.page_owner = NULL;
    d->channel = &L.channel;                       /* 001CAA00's single channel 0 */
    d->channel_count = 1;
    if (rc < 0 || s->fault.code) {
        fprintf(stderr, "em_owner_draw_live: %08X faulted: services %08X/%d, draw %08X/%d, light %08X/%d\n",
                (unsigned)fn, (unsigned)s->fault.address, (int)s->fault.code, (unsigned)L.draw.fault.address,
                (int)L.draw.fault.code, (unsigned)L.light.fault.address, (int)L.light.fault.code);
        return -1;
    }
    if (ch3_store() < 0) return report(0x00811CDCu, "the channel-3 cursor could not be stored");
    const uint32_t used = ch3_address(L.channels[3].cursor) - start;
    log->bytes = used;
    if (!used) return 0;                           /* 001CA7B0 culled it */
    /* [the class-2 unit][the RET tag]: the page CALLs the unit's start. */
    if (used < 0x10u || unit[used - 0x10u + 3u] != 0x60u)
        return report(start, "001CABA0's / 001CACC0's bytes do not end in its RET tag");
    const char *why = NULL;
    EmObjectUnitPieces *q = &L.page_units[L.page_count];
    if (em_object_unit_parse(unit, used - 0x10u, resolve, (void *)bank, q, &why) < 0 ||
        q->unit.gs_class != gs_class) {
        fprintf(stderr, "em_owner_draw_live: the %08X unit at %08X is refused: %s\n", (unsigned)fn,
                (unsigned)start, why ? why : "not the method's GS class");
        return -1;
    }
    L.page_address[L.page_count++] = start;
    log->clip = q->unit.clip;
    if (!em_diag_digests()) return 0;              /* the digests: the tick log's only */
    const uint32_t basis = 2166136261u;
    log->colour = fnv(basis, q->color, 16);
    log->light = log->position = basis;
    for (uint32_t k = 0; k < q->unit.node_count; ++k) {
        log->position = fnv(log->position, q->nodes + 32u * k, 16);
        log->light = fnv(log->light, q->nodes + 32u * k + 16u, 16);
    }
    return 0;
}

/* ------------------------------------------------ the draw methods */

/* The frame's method units and their model table start over each frame:
 * em_owner_draw_live_page_method_bytes answers only for the frame that
 * drew them (the chain page's walk at step V). The table's bytes are
 * AREA01 live's resource() views: the module loader's storage (which a
 * disc read over the same interval frees and replaces) or the Roger
 * export's library and door banks (loaded once, never freed). A free
 * inside the table's one frame would need a slot-2 read after slot 0's
 * draws over a model's interval. Measured 2026-12-08 (FINISH_LINE section
 * 82): every one of the 36 loader frees and area-bank installs in the
 * status_pages side run, the level smoke through a01_arrival and the
 * AREA06 / AREA13 mid-route beats (drawn) came in a frame with no owner
 * unit and no method unit: area banks are read while the area loads (the
 * pool draws nothing) and screen modules into their own buffer from
 * 0x019A3F40 while the status screens own the frame. */
static void method_frame(void)
{
    const uint32_t frame = em_frame_counter();
    if (L.method_frame != frame) {
        L.method_frame = frame;
        L.method_count = 0;
        L.method_models = 0;
    }
}

static int method_model(const EmWorldModel *m)
{
    const uint32_t address = m->address + 0x40u, size = m->w04 * 16u;
    for (uint32_t i = 0; i < L.method_models; ++i)
        if (L.method_model[i].address == address) return 0;
    if (L.method_models >= METHOD_MODELS) return report(address, "more method models in one frame than the table holds");
    L.method_model[L.method_models].address = address;
    L.method_model[L.method_models].size = size;
    L.method_model[L.method_models].bytes = m->bytes + 0x40u;
    L.method_models++;
    return 0;
}

int em_owner_draw_live_page_method(uint32_t address)
{
    if (L.method_frame != em_frame_counter()) return 0;
    for (uint32_t i = 0; i < L.method_count; ++i)
        if (L.method_unit[i] == address) return 1;
    return 0;
}

uint32_t em_owner_draw_live_page_method_count(void)
{
    return L.method_frame == em_frame_counter() ? L.method_count : 0u;
}

const uint8_t *em_owner_draw_live_page_method_bytes(uint32_t address, uint32_t size)
{
    if (L.method_frame != em_frame_counter()) return NULL;
    for (uint32_t i = 0; i < L.method_models; ++i) {
        const uint32_t a = L.method_model[i].address, n = L.method_model[i].size;
        if (address >= a && size <= n && address - a <= n - size) return L.method_model[i].bytes + (address - a);
    }
    return NULL;
}

static int ch3_load(void);

/* The list a method puts after 001C7420 (the channel-3 cursor in the context
 * word). */
static int method_list(uint32_t method, const EmWorldModel *m, const uint32_t rgb[4])
{
    if (method == 0x001CB1F0u) return em_owner_draw_001D42E0(&L.draw, 3, m->address, m->w04) < 0 ? -1 : ch3_store();
    if (ch3_store() < 0) return -1;
    int rc;
    if (method == 0x001CB060u) {
        const uint8_t *copy = em_rcl_bytes(0x0026E510u, 16);     /* 001D6B10's t0 */
        rc = copy ? em_rcl_001D3F60(3, m->address, m->w04, copy) : -1;
        /* 001CAFA0: the draw environment again, the region */
        if (rc == 0) rc = em_rcl_001D1F20(3);
        if (rc == 0) rc = em_rcl_001D1FF0(3, 1);
    } else {
        const int six = method == 0x001CB2B0u;
        const uint8_t *data = em_effects_live_window(six ? 0x0026E4C0u : 0x0026E470u, 0x50u);
        if (!data) return report(0x0026E470u, "the method's rows are not mapped (re-export effect_tables.emet)");
        /* D_00251BD0 / D_00251C10: the render context's storage of those
         * bytes, whose +0x10..+0x1B 001D40E0 / 001D4440 store. */
        uint8_t *colours = em_rcl_bytes_mut(six ? 0x00251C10u : 0x00251BD0u, 64u);
        if (!colours) return report(0x00251BD0u, "the method's colour rows are not in the render context's storage");
        rc = em_rcl_001D40E0(3, six, m->address, m->w04, rgb, data, data + 16, colours);
    }
    return rc < 0 ? -1 : ch3_load();
}

int em_owner_draw_live_method(uint32_t method, const EmWorldModels *bank, EmOwnerServicesOwner *owner,
                              const uint32_t rgb[4], uint32_t position_address, const uint32_t position[4])
{
    if (!bank || !owner || !rgb || !position) return report(0x001CB140u, "NULL argument");
    if (em_rcl_fault()) return report(em_rcl_fault(), "the render context has faulted");
    if (bind_views(bank) < 0) return -1;
    if (ch3_open() < 0) return report(CTX + 0x1Cu, "the channel-3 cursor is outside the packet arena");
    method_frame();
    if (L.method_count >= METHOD_UNITS) return report(0x001CB140u, "more method units in one frame than METHOD_UNITS");
    const EmWorldModel *m = em_world_models_of(bank, owner->model);
    if (!m) return report(0x001D42E0u, "001CB140 of a model outside the owner's bank");
    if (method_model(m) < 0) return -1;
    L.bank = bank;
    EmOwnerDrawWorld *d = &L.draw.world;
    d->channel = L.channels;
    d->channel_count = 4;
    static EmActorLightBinding binding;
    binding.light = &L.light;
    binding.ctx = NULL;
    binding.w_owner_rgb = w_owner_rgb;
    L.owner_rgb = rgb;
    memset(&L.light.fault, 0, sizeof L.light.fault);
    memset(&L.draw.fault, 0, sizeof L.draw.fault);
    EmOwnerServices *s = &L.services;
    memset(s, 0, sizeof *s);
    s->world.d00275B40 = owner->bone;
    s->world.d00275B40_count = owner->bone_count;
    s->world.scratch = &L.spr;
    s->world.channel = L.channels;
    s->world.channel_count = 4;
    s->workers.ctx = &binding;
    s->workers.w_001D89D0 = em_actor_light_w_001D89D0;
    const uint32_t start = L.ch3_address;
    EmOwnerServicesChannel *c = &L.channels[3];
    const int32_t mode = method == 0x001CB1F0u ? 5 : method == 0x001CB130u ? 4 : method == 0x001CB2B0u ? 6 : 3;
    int rc = w_001D8C20(NULL, mode);
    if (rc == 0) rc = em_owner_services_001C7420(s, owner, EM_OWNER_SERVICES_COLOR_VU_ADDRESS, 3, NULL);
    if (rc == 0) rc = method_list(method, m, rgb);
    L.owner_rgb = NULL;
    d->channel = &L.channel;                                      /* 001CAA00's single channel 0 */
    d->channel_count = 1;
    if (rc < 0 || s->fault.code) {
        fprintf(stderr, "em_owner_draw_live: %08X faulted: services %08X/%d, draw %08X/%d, light %08X/%d\n",
                (unsigned)method, (unsigned)s->fault.address, (int)s->fault.code, (unsigned)L.draw.fault.address,
                (int)L.draw.fault.code, (unsigned)L.light.fault.address, (int)L.light.fault.code);
        return -1;
    }
    if (!c->cursor || !c->end || c->cursor > c->end || c->end - c->cursor < 0x10)
        return report(0x001CB140u, "no room for the RET tag");
    uint8_t *t = c->cursor;
    t[3] = 0x60;                                                  /* the RET tag */
    t[4] = t[5] = t[6] = t[7] = 0;
    t[0] = t[1] = 0;
    c->cursor = t + 0x10;
    if (ch3_store() < 0) return report(CTX + 0x1Cu, "the channel-3 cursor could not be stored");
    if (method == 0x001CB060u) {
        /* 001CAFA0: slot 0xFFD on the page, the frame copy's turn */
        if (em_rcl_001CB760(0x007635C0u, 0xFFD000, start) < 0) return report(0x001CB760u, "001CB760 faulted");
        if (w_001D8C20(NULL, 0) < 0) return report(0x001D8C20u, "the context +0x246C view is missing");
        L.method_unit[L.method_count++] = start;
        return 0;
    }
    /* 001CAAC0(D_00275B44 + 0xB0, p): the depth of the owner being ticked */
    EmPacketChain *pc = em_rcl_packet_chain();
    if (!pc) return report(0x001CAAC0u, "no packet chain");
    EmAnimRest *r = &L.rest;
    memset(r, 0, sizeof *r);
    r->world.region[0] = (EmPoseRegion){position_address, 16, (uint8_t *)(uintptr_t)position, 0};
    r->world.region_count = 1;
    r->world.scratch = &L.spr;
    r->workers.ctx = pc;
    r->workers.w_001CB760 = em_packet_chain_w_001CB760;
    int32_t key = 0;
    if (em_anim_rest_001CAAC0(r, position_address, start, &key) < 0)
        return report(r->fault.address, "001CAAC0 faulted");
    if (w_001D8C20(NULL, 0) < 0) return report(0x001D8C20u, "the context +0x246C view is missing");
    L.method_unit[L.method_count++] = start;
    return 0;
}

/* ------------------------------------------------ AREA02's 001CAF60 */

/* The channel-3 cursor as the memory routines see it (context +0x1C) and as
 * the channel translations hold it (L.channels[3]): one copy at a time. */
static int ch3_load(void)
{
    const uint32_t *cursor = words(CTX + 0x1Cu, 4);
    if (!cursor || *cursor < L.ch3_address || *cursor > ARENA_END) return -1;
    L.channels[3].cursor = L.ch3_base + (*cursor - L.ch3_address);
    return 0;
}

static struct {
    EmOwnerServicesOwner *owner;
    uint32_t record, current;    /* the record; D_00275B44 (the owner being ticked) */
    uint32_t fault;
} A2;

static int a2_fail(uint32_t address)
{
    if (!A2.fault) A2.fault = address;
    return -1;
}

/* Memory of the memory-addressed routines: D_00275B44, then the render
 * context's storage (the cursor words, the packet arena; writable), then the
 * model bank and the call's regions (read only: the routines store only to
 * the context's storage). */
static uint8_t *a2_view(void *ctx, uint32_t address, uint32_t size)
{
    (void)ctx;
    if (address == 0x00275B44u && size == 4) return (uint8_t *)&A2.current;
    uint8_t *p = em_rcl_bytes_mut(address, size);
    if (p) return p;
    p = (uint8_t *)(uintptr_t)resolve((void *)(uintptr_t)L.bank, address, size);
    if (!p) a2_fail(address);
    return p;
}

/* 001D37D0 / 001D3AD0 (chan 3) after 001D3A30's list record. */
static int a2_submit(uint32_t fn, int32_t chan, uint32_t model)
{
    const uint8_t *w = resolve((void *)(uintptr_t)L.bank, model + 4u, 4);
    uint32_t w04;
    if (chan != 3 || !w) return a2_fail(model);
    memcpy(&w04, w, 4);
    if (ch3_load() < 0) return a2_fail(CTX + 0x1Cu);
    const int rc = fn == 0x001D37D0u ? em_owner_draw_001D37D0(&L.draw, chan, model, w04)
                                     : em_owner_draw_001D3AD0(&L.draw, chan, model, w04);
    if (rc < 0) return a2_fail(L.draw.fault.address ? L.draw.fault.address : fn);
    return ch3_store() < 0 ? a2_fail(CTX + 0x1Cu) : 0;
}

static int a2_misc_call(void *ctx, EmArea02MiscCall *c)
{
    (void)ctx;
    c->v0 = 0;
    switch (c->fn) {
    case 0x001D1F80u:
        /* The veil module writes at the context's cursor word itself. */
        if (c->na < 3) return a2_fail(c->fn);
        return em_rcl_001D1F80((int32_t)c->a[0], (int32_t)c->a[1], (int32_t)c->a[2]) < 0 ? a2_fail(c->fn) : 0;
    case 0x001D37D0u: case 0x001D3AD0u:
        if (c->na < 2) return a2_fail(c->fn);
        return a2_submit(c->fn, (int32_t)c->a[0], (uint32_t)c->a[1]);
    default:
        return a2_fail(c->fn);
    }
}

/* 001D3AC0 / 001D3CE0 (model): em_area02_misc's translations over the
 * context's storage (D_00275670, the context words, the packet arena). */
static int a2_list(uint32_t fn, uint32_t model, uint32_t sp)
{
    const uint32_t *cursor = words(CTX + 0x1Cu, 4);
    if (!cursor || *cursor >= ARENA_END) return a2_fail(CTX + 0x1Cu);
    EmArea02MiscRegion regions[3] = {
        {0x00275670u, 4, em_rcl_bytes_mut(0x00275670u, 4)},
        {CTX, 0xA0u, em_rcl_bytes_mut(CTX, 0xA0u)},
        {*cursor, ARENA_END - *cursor, em_rcl_bytes_mut(*cursor, ARENA_END - *cursor)},
    };
    for (unsigned i = 0; i < 3; ++i)
        if (!regions[i].bytes) return a2_fail(regions[i].base);
    EmArea02Misc m;
    memset(&m, 0, sizeof m);
    m.regions = regions;
    m.region_count = 3;
    m.call = a2_misc_call;
    m.sp = sp;
    const int rc = fn == 0x001D3AC0u ? em_area02_misc_001D3AC0(&m, model) : em_area02_misc_001D3CE0(&m, model);
    if (rc < 0) return a2_fail(m.fault_address ? m.fault_address : fn);
    return 0;
}

static int a2_call(void *ctx, EmArea02MathCall *c)
{
    (void)ctx;
    EmOwnerServicesOwner *o = A2.owner;
    c->v0 = 0;
    c->f0 = 0;
    switch (c->fn) {
    case 0x001CA7B0u: {
        /* 001CA7B0(node + 0xB0; radius): the owner's +0xB0 quadword. */
        if (c->na != 1 || c->nf != 1 || (uint32_t)c->a[0] != A2.record + 0xB0u) return a2_fail(c->fn);
        uint32_t p[4];
        memcpy(p, o->pos, sizeof p);
        int32_t flags = 0;
        if (em_owner_draw_001CA7B0(&L.draw, p, c->f[0], &flags) < 0) return a2_fail(L.draw.fault.address);
        c->v0 = (uint64_t)(int64_t)flags;
        return 0;
    }
    case 0x001D8C20u:
        if (c->na != 1) return a2_fail(c->fn);
        return w_001D8C20(NULL, (int32_t)c->a[0]) < 0 ? a2_fail(CTX + 0x246Cu) : 0;
    case 0x001C7420u:
        if (c->na != 3 || (uint32_t)c->a[0] != A2.record) return a2_fail(c->fn);
        if (ch3_load() < 0) return a2_fail(CTX + 0x1Cu);
        if (em_owner_services_001C7420(&L.services, o, (int32_t)c->a[1], (int32_t)c->a[2], NULL) < 0 ||
            L.services.fault.code)
            return a2_fail(L.services.fault.address ? L.services.fault.address : c->fn);
        return ch3_store() < 0 ? a2_fail(CTX + 0x1Cu) : 0;
    case 0x001D3AC0u: case 0x001D3CE0u:
        if (c->na != 1) return a2_fail(c->fn);
        return a2_list(c->fn, (uint32_t)c->a[0], c->sp);
    case 0x001CAAC0u: {
        /* 001CAAC0(D_00275B44 + 0xB0, start): the page's depth insertion of
         * the unit from start (its RET is in place). */
        if (c->na != 2 || (uint32_t)c->a[0] != A2.record + 0xB0u) return a2_fail(c->fn);
        EmPacketChain *pc = em_rcl_packet_chain();
        if (!pc) return a2_fail(c->fn);
        EmAnimRest *r = &L.rest;
        memset(r, 0, sizeof *r);
        r->world.region[0] = (EmPoseRegion){A2.record + 0xB0u, 16, (uint8_t *)(uintptr_t)o->pos, 0};
        r->world.region_count = 1;
        r->world.scratch = &L.spr;
        r->workers.ctx = pc;
        r->workers.w_001CB760 = em_packet_chain_w_001CB760;
        int32_t key = 0;
        if (em_anim_rest_001CAAC0(r, A2.record + 0xB0u, (uint32_t)c->a[1], &key) < 0)
            return a2_fail(r->fault.address);
        return 0;
    }
    default:
        return a2_fail(c->fn);
    }
}

int em_owner_draw_live_001CAF60(const EmWorldModels *bank, EmOwnerServicesOwner *owner,
                                const uint32_t rgb[4], uint32_t record, uint32_t current, uint32_t sp,
                                const EmOwnerDrawLiveRegion *regions, unsigned region_count)
{
    if (!bank || !owner || !rgb || !regions || !region_count || region_count > EM_OWNER_DRAW_LIVE_REGIONS)
        return report(0x001CAF60u, "NULL argument or missing record views");
    if (current != record) return report(record, "001CAF60 of an owner other than D_00275B44");
    if (em_rcl_fault()) return report(em_rcl_fault(), "the render context has faulted");
    if (bind_views(bank) < 0) return -1;
    if (ch3_open() < 0) return report(CTX + 0x1Cu, "the channel-3 cursor is outside the packet arena");
    const uint32_t frame = em_frame_counter();
    if (L.page_frame != frame) {
        L.page_frame = frame;
        L.page_count = 0;
        L.page_log_count = 0;
    }
    if (L.page_count >= EM_OWNER_DRAW_LIVE_PAGE_UNITS)
        return report(0x001CAF60u, "more page units in one frame than EM_OWNER_DRAW_LIVE_PAGE_UNITS");
    L.bank = bank;
    EmOwnerDrawWorld *d = &L.draw.world;
    d->channel = L.channels;
    d->channel_count = 4;
    static EmActorLightBinding binding;
    binding.light = &L.light;
    binding.ctx = NULL;
    binding.w_owner_rgb = w_owner_rgb;
    L.owner_rgb = rgb;
    memset(&L.light.fault, 0, sizeof L.light.fault);
    memset(&L.draw.fault, 0, sizeof L.draw.fault);
    EmOwnerServices *s = &L.services;
    memset(s, 0, sizeof *s);
    s->world.d00275B40 = owner->bone;
    s->world.d00275B40_count = owner->bone_count;
    s->world.scratch = &L.spr;
    s->world.channel = L.channels;
    s->world.channel_count = 4;
    s->workers.ctx = &binding;
    s->workers.w_001D89D0 = em_actor_light_w_001D89D0;
    memset(&A2, 0, sizeof A2);
    A2.owner = owner;
    A2.record = record;
    A2.current = current;
    const uint32_t start = L.ch3_address;
    uint8_t *const unit = L.channels[3].cursor;
    if (ch3_store() < 0) return report(CTX + 0x1Cu, "the channel-3 cursor could not be stored");
    EmArea02Math m;
    memset(&m, 0, sizeof m);
    m.call = a2_call;
    m.sp = sp;
    m.view = a2_view;
    L.regions = regions;
    L.region_count = region_count;
    int rc = em_area02_math_001CAF60(&m, record);
    L.regions = NULL;
    L.region_count = 0;
    L.owner_rgb = NULL;
    d->channel = &L.channel;                       /* 001CAA00's single channel 0 */
    d->channel_count = 1;
    if (rc < 0 || A2.fault) {
        fprintf(stderr, "em_owner_draw_live: 001CAF60 faulted at %08X (math %d/%08X, draw %08X/%d, light %08X/%d)\n",
                (unsigned)A2.fault, (int)m.fault, (unsigned)m.fault_address, (unsigned)L.draw.fault.address,
                (int)L.draw.fault.code, (unsigned)L.light.fault.address, (int)L.light.fault.code);
        return -1;
    }
    if (ch3_load() < 0) return report(CTX + 0x1Cu, "the channel-3 cursor left the packet arena");
    const uint32_t used = ch3_address(L.channels[3].cursor) - start;
    if (!used) return 0;                           /* 001CA7B0 culled it */
    if (used < 0x10u || unit[used - 0x10u + 3u] != 0x60u)
        return report(start, "001CAE40's bytes do not end in its RET tag");
    const char *why = NULL;
    EmObjectUnitPieces *q = &L.page_units[L.page_count];
    if (em_object_unit_parse(unit, used - 0x10u, resolve, (void *)bank, q, &why) < 0) {
        fprintf(stderr, "em_owner_draw_live: the 001CAE40 unit at %08X is refused: %s\n", (unsigned)start,
                why ? why : "unit shape");
        return -1;
    }
    L.page_address[L.page_count++] = start;
    return 0;
}

/* ------------------------------------------------ 001F3E30's mode-0 draw */

int em_owner_draw_live_001CA7B0(const uint32_t position[4], uint32_t radius, int32_t *flags)
{
    if (!position || !flags) return report(0x001CA7B0u, "NULL argument");
    if (em_rcl_fault()) return report(em_rcl_fault(), "the render context has faulted");
    if (bind_views(NULL) < 0) return -1;
    memset(&L.draw.fault, 0, sizeof L.draw.fault);
    return em_owner_draw_001CA7B0(&L.draw, position, radius, flags) < 0
               ? report(L.draw.fault.address, "001CA7B0 faulted")
               : 0;
}

int em_owner_draw_live_001C7900(const uint32_t m[16], uint32_t token, const uint8_t token_bytes[16], int32_t vuaddr,
                                int32_t chan)
{
    if (!m || !token_bytes || (chan != 0 && chan != 3))
        return report(0x001C7900u, "001C7900 outside channels 0/3, or NULL");
    if (em_rcl_fault()) return report(em_rcl_fault(), "the render context has faulted");
    if (bind_views(NULL) < 0) return -1;
    if ((chan == 3 ? ch3_open() : channel_open()) < 0)
        return report(CTX + 0x10u + 4u * (uint32_t)chan, "the upload cursor is outside the packet arena");
    const uint32_t frame = em_frame_counter();
    if (chan == 0 && L.unit_frame != frame) {
        L.unit_frame = frame;
        L.unit_count = 0;
        L.log_count = 0;
        L.sample_count = 0;
        L.drawn = 0;
    }
    /* em_anim_rest_001C7900 with em_face_attach's 001D88B0 (as 001CB3C0's
     * 001C7900): the token's 16 bytes are its only EE read. */
    if (chan == 0) L.token_region = (EmOwnerDrawLiveRegion){token, 16, token_bytes};
    EmAnimRest *r = &L.rest;
    memset(r, 0, sizeof *r);
    r->world.region[0] = (EmPoseRegion){token, 16, (uint8_t *)(uintptr_t)token_bytes, 0};
    r->world.region_count = 1;
    r->world.channel = chan == 3 ? L.channels : &L.channel;
    r->world.channel_count = chan == 3 ? 4 : 1;
    r->world.scratch = &L.spr;
    r->workers.ctx = &L.face;
    r->workers.w_001D88B0 = em_face_attach_w_001D88B0;
    EmFaceAttach *f = &L.face;
    memset(f, 0, sizeof *f);
    f->world.anim = r;
    f->world.draw = &L.draw.world;
    f->world.light = &L.light;
    f->world.context_address = CTX;
    memset(&L.light.fault, 0, sizeof L.light.fault);
    uint8_t *first = NULL;
    const uint32_t start = chan == 3 ? ch3_address(L.channels[3].cursor) : channel_address();
    if (em_anim_rest_001C7900(r, m, token, vuaddr, chan, &first) < 0 || f->fault.code) {
        fprintf(stderr, "em_owner_draw_live: 001C7900 faulted: %08X/%d (light %08X/%d, face %08X/%d)\n",
                (unsigned)r->fault.address, (int)r->fault.code, (unsigned)L.light.fault.address,
                (int)L.light.fault.code, (unsigned)f->fault.address, (int)f->fault.code);
        return -1;
    }
    if ((chan == 3 ? ch3_store() : channel_store()) < 0)
        return report(CTX + 0x10u + 4u * (uint32_t)chan, "the upload cursor could not be stored");
    if (chan == 0) {
        L.open = 1;
        L.open_start = start;
        L.open_frame = frame;
    }
    return 0;
}

int em_owner_draw_live_001CA940_library(int32_t flags, uint32_t model)
{
    if (!L.open || L.open_frame != em_frame_counter())
        return report(0x001CA940u, "001CA940 without its 001C7900 in the same frame");
    L.open = 0;
    /* The bank holds this frame's models only (em_world_models_frame).
     * Its world-bank entries point into em_area11_boxes' bank file, which
     * every area reset frees and replaces (001AF8E0's bind, twice on an
     * AREA06 load), so a bank kept across frames would hold freed bytes and
     * refuse the area's own model again as "another model at its address"
     * (FINISH_LINE section 82). The Roger export's entries never move, and
     * re-adding them each frame parses the same bytes. */
    em_world_models_frame(&L.library, &L.library_frame, em_frame_counter());
    if (bind_views(&L.library) < 0) return -1;
    /* The model (header, blocks, skeleton records) from the Roger export,
     * at its library address. */
    /* A model of the area's world bank (001F3E30 of slot 0x43: AREA06's beam
     * pieces), else the library's. */
    const EmWorldModels *world = em_area11_boxes_world_models();
    const EmWorldModel *resident = world ? em_world_models_at(world, model) : NULL;
    const uint8_t *m = resident ? resident->bytes : em_area11_roger_resource(model, 0x40);
    if (!m) return report(model, "001CA940 of a model outside the Roger export and the world bank");
    const uint32_t bones = (uint32_t)m[8] | (uint32_t)m[9] << 8 | (uint32_t)m[10] << 16 | (uint32_t)m[11] << 24;
    const uint32_t skeleton = (uint32_t)m[12] | (uint32_t)m[13] << 8 | (uint32_t)m[14] << 16 | (uint32_t)m[15] << 24;
    if (bones > 0xFFu || skeleton > 0x01000000u) return report(model, "not a block model");
    const EmWorldModel *entry = NULL;
    const uint8_t *all = resident ? resident->bytes : em_area11_roger_resource(model, skeleton + 0x50u * bones);
    if (!all || em_world_models_add(&L.library, model, all, skeleton + 0x50u * bones, &entry) < 0)
        return report(model, "the library model does not parse");
    if (channel_open() < 0) return report(0x00811CD0u, "the channel-0 cursor is outside the packet arena");
    memset(&L.draw.fault, 0, sizeof L.draw.fault);
    if (em_owner_draw_001CA940_at(&L.draw, flags, entry->address, entry->w04) < 0)
        return report(L.draw.fault.address, "001CA940 faulted");
    if (channel_store() < 0) return report(0x00811CD0u, "the channel-0 cursor could not be stored");
    const uint32_t used = channel_address() - L.open_start;
    if (L.unit_count >= EM_OWNER_DRAW_LIVE_UNITS)
        return report(0x001CA940u, "more drawn units in one frame than EM_OWNER_DRAW_LIVE_UNITS");
    const uint8_t *unit = em_rcl_bytes(L.open_start, used);
    const char *why = NULL;
    EmObjectUnitPieces *q = &L.units[L.unit_count];
    if (!unit || em_object_unit_parse_inherit(unit, used, resolve, (void *)&L.library, q, &why) < 0) {
        fprintf(stderr, "em_owner_draw_live: the 001F3E30 unit at %08X is refused: %s\n", (unsigned)L.open_start,
                why ? why : "unreadable");
        return -1;
    }
    L.bank = &L.library;
    ++L.unit_count;
    return 0;
}

const EmObjectUnitPieces *em_owner_draw_live_page_unit(uint32_t address)
{
    if (L.page_frame != em_frame_counter()) return NULL;
    for (uint32_t i = 0; i < L.page_count; ++i)
        if (L.page_address[i] == address) return &L.page_units[i];
    return NULL;
}

/* ------------------------------------------------ 001CB4F0 (the hub's models) */

/* The status draws' frame. Their bank is a parse of the memory each draw
 * reads now: the original's 001CB4F0 / 001CB480 read the model at its
 * address on every call, with nothing kept between frames. The bytes
 * behind an address are host storage that can move: a screen-module load
 * that rewrites module 0x1E's interval (a MAP opened, left and opened
 * again) gets fresh storage from em_module_loader's region_for and frees
 * the old, so a bank kept across frames would hold the freed bytes and
 * refuse the reloaded model as "another model at its address" (the side
 * smoke's status_pages beat, FINISH_LINE section 80). The bank therefore
 * starts empty with each frame's first status draw; within a frame a
 * second model at the same address still faults. */
static void status_frame_begin(void)
{
    const uint32_t frame = em_frame_counter();
    if (L.status_frame == frame) return;
    L.status_frame = frame;
    L.status_count = 0;
    em_world_models_empty(&L.status_bank);
}

int em_owner_draw_live_001CB4F0(EmOwnerServicesOwner *owner, const uint32_t rgb[4], uint32_t record,
                                uint32_t model, const uint8_t *model_bytes, uint32_t model_size)
{
    if (!owner || !rgb || !model_bytes) return report(0x001CB4F0u, "NULL argument");
    if (em_rcl_fault()) return report(em_rcl_fault(), "the render context has faulted");
    status_frame_begin();
    const EmWorldModel *entry = NULL;
    if (em_world_models_add(&L.status_bank, model, model_bytes, model_size, &entry) < 0)
        return report(model, "001CB4F0's model does not parse (or another model lies at its address)");
    if (bind_views(&L.status_bank) < 0) return -1;
    if (channel_open() < 0) return report(0x00811CD0u, "the channel-0 cursor is outside the packet arena");
    if (L.status_count >= EM_OWNER_DRAW_LIVE_STATUS_UNITS)
        return report(0x001CB4F0u, "more 001CB4F0 units in one frame than EM_OWNER_DRAW_LIVE_STATUS_UNITS");
    /* saved = 001D2910(0); 001D2830(0, 0); 001D8C20(1) */
    uint32_t saved = 0;
    if (em_rcl_001D2910(0, &saved) < 0 || em_rcl_001D2830(0, 0) < 0)
        return report(0x001D2830u, "001D2910 / 001D2830 faulted");
    if (w_001D8C20(NULL, 1) < 0) return report(0x001D8C20u, "the context +0x246C view is missing");
    static EmActorLightBinding binding;
    binding.light = &L.light;
    binding.ctx = NULL;
    binding.w_owner_rgb = w_owner_rgb;
    L.owner_rgb = rgb;
    memset(&L.light.fault, 0, sizeof L.light.fault);
    memset(&L.draw.fault, 0, sizeof L.draw.fault);
    EmOwnerServices *sv = &L.services;
    memset(sv, 0, sizeof *sv);
    sv->world.d00275B40 = owner->bone;
    sv->world.d00275B40_count = owner->bone_count;
    sv->world.scratch = &L.spr;
    sv->world.channel = &L.channel;
    sv->world.channel_count = 1;
    sv->workers.ctx = &binding;
    sv->workers.w_001D89D0 = em_actor_light_w_001D89D0;
    const uint32_t start = channel_address();
    uint8_t *const unit = L.channel.cursor;
    L.record = record;
    uint8_t *first = NULL;
    /* 001C7420(e, 0x3F5, 0); 001D1F80(0, 1, 0); 001D38F0(model) = 001D38A0(0, model) */
    int rc = em_owner_services_001C7420(sv, owner, 0x3F5, 0, &first);
    L.owner_rgb = NULL;
    if (rc < 0 || sv->fault.code) {
        fprintf(stderr, "em_owner_draw_live: 001CB4F0's 001C7420 faulted: services %08X/%d, light %08X/%d\n",
                (unsigned)sv->fault.address, (int)sv->fault.code, (unsigned)L.light.fault.address,
                (int)L.light.fault.code);
        return -1;
    }
    if (w_001D1F80(NULL, 0, 1, 0) < 0) return report(0x001D1F80u, "001D1F80(0, 1, 0) faulted");
    if (em_owner_draw_001D38A0(&L.draw, 0, entry->address, entry->w04) < 0)
        return report(L.draw.fault.address, "001D38A0 faulted");
    if (channel_store() < 0) return report(0x00811CD0u, "the channel-0 cursor could not be stored");
    /* 001D8C20(0); 001D2830(0, saved) */
    if (w_001D8C20(NULL, 0) < 0 || em_rcl_001D2830(0, (int32_t)saved) < 0)
        return report(0x001D2830u, "001D8C20 / 001D2830 faulted");
    const uint32_t used = channel_address() - start;
    const char *why = NULL;
    EmObjectUnitPieces *q = &L.status_units[L.status_count];
    if (em_object_unit_parse_one(unit, used, resolve, (void *)&L.status_bank, q, &why) < 0 || q->bytes != used ||
        q->unit.program != EM_GFX_OBJECT_KERNEL) {
        fprintf(stderr, "em_owner_draw_live: 001CB4F0's unit at %08X is refused: %s\n", (unsigned)start,
                why ? why : "not one object unit");
        return -1;
    }
    L.status_state[L.status_count] = 1;
    L.status_address[L.status_count++] = start;
    return 0;
}

/* The context's channel-1 cursor word (+0x14: the status slot-1 list the
 * page builders also append to) as host channel 1 of L.channels. */
static int ch1_open(void)
{
    memset(L.channels, 0, sizeof L.channels);
    uint32_t *cursor = words_mut(CTX + 0x14u, 4);
    if (!cursor || *cursor >= ARENA_END) return -1;
    uint8_t *p = em_rcl_bytes_mut(*cursor, ARENA_END - *cursor);
    if (!p) return -1;
    L.ch1_address = *cursor;
    L.ch1_base = p;
    L.channels[1].cursor = p;
    L.channels[1].end = p + (ARENA_END - *cursor);
    return 0;
}

static uint32_t ch1_address(void) { return L.ch1_address + (uint32_t)(L.channels[1].cursor - L.ch1_base); }

int em_owner_draw_live_001CB480(EmOwnerServicesOwner *owner, const uint32_t rgb[4], uint32_t record,
                                uint32_t model, const uint8_t *model_bytes, uint32_t model_size)
{
    if (!owner || !rgb || !model_bytes) return report(0x001CB480u, "NULL argument");
    if (em_rcl_fault()) return report(em_rcl_fault(), "the render context has faulted");
    status_frame_begin();
    const EmWorldModel *entry = NULL;
    if (em_world_models_add(&L.status_bank, model, model_bytes, model_size, &entry) < 0)
        return report(model, "001CB480's model does not parse (or another model lies at its address)");
    if (bind_views(&L.status_bank) < 0) return -1;
    if (ch1_open() < 0) return report(0x00811CD4u, "the channel-1 cursor is outside the packet arena");
    if (L.status_count >= EM_OWNER_DRAW_LIVE_STATUS_UNITS)
        return report(0x001CB480u, "more status units in one frame than EM_OWNER_DRAW_LIVE_STATUS_UNITS");
    /* saved = 001D2910(0); 001D8C20(2); 001D2830(0, 0) */
    uint32_t saved = 0;
    if (em_rcl_001D2910(0, &saved) < 0) return report(0x001D2910u, "001D2910 faulted");
    if (w_001D8C20(NULL, 2) < 0) return report(0x001D8C20u, "the context +0x246C view is missing");
    if (em_rcl_001D2830(0, 0) < 0) return report(0x001D2830u, "001D2830 faulted");
    static EmActorLightBinding binding;
    binding.light = &L.light;
    binding.ctx = NULL;
    binding.w_owner_rgb = w_owner_rgb;
    L.owner_rgb = rgb;
    memset(&L.light.fault, 0, sizeof L.light.fault);
    memset(&L.draw.fault, 0, sizeof L.draw.fault);
    EmOwnerServices *sv = &L.services;
    memset(sv, 0, sizeof *sv);
    sv->world.d00275B40 = owner->bone;
    sv->world.d00275B40_count = owner->bone_count;
    sv->world.scratch = &L.spr;
    sv->world.channel = L.channels;
    sv->world.channel_count = 2;
    sv->workers.ctx = &binding;
    sv->workers.w_001D89D0 = em_actor_light_w_001D89D0;
    const uint32_t start = ch1_address();
    uint8_t *const unit = L.channels[1].cursor;
    L.record = record;
    uint8_t *first = NULL;
    /* 001C7420(e, 0x3F5, 1); 001D3BA0(1, model): no 001D1F80 (the slot-1
     * list's GS state stays in force) */
    int rc = em_owner_services_001C7420(sv, owner, 0x3F5, 1, &first);
    L.owner_rgb = NULL;
    if (rc < 0 || sv->fault.code) {
        fprintf(stderr, "em_owner_draw_live: 001CB480's 001C7420 faulted: services %08X/%d, light %08X/%d\n",
                (unsigned)sv->fault.address, (int)sv->fault.code, (unsigned)L.light.fault.address,
                (int)L.light.fault.code);
        return -1;
    }
    L.draw.world.channel = L.channels;
    L.draw.world.channel_count = 2;
    rc = em_owner_draw_001D3BA0(&L.draw, 1, entry->address, entry->w04);
    L.draw.world.channel = &L.channel;
    L.draw.world.channel_count = 1;
    if (rc < 0) return report(L.draw.fault.address, "001D3BA0 faulted");
    uint32_t *cursor = words_mut(CTX + 0x14u, 4);
    if (!cursor) return report(0x00811CD4u, "the channel-1 cursor could not be stored");
    *cursor = ch1_address();
    /* 001D2830(0, saved) */
    if (em_rcl_001D2830(0, (int32_t)saved) < 0) return report(0x001D2830u, "001D2830 faulted");
    const uint32_t used = ch1_address() - start;
    const char *why = NULL;
    EmObjectUnitPieces *q = &L.status_units[L.status_count];
    if (em_object_unit_parse_inherit(unit, used, resolve, (void *)&L.status_bank, q, &why) < 0 || q->bytes != used ||
        q->unit.program != EM_GFX_OBJECT_KERNEL) {
        fprintf(stderr, "em_owner_draw_live: 001CB480's unit at %08X is refused: %s\n", (unsigned)start,
                why ? why : "not one object unit");
        return -1;
    }
    L.status_state[L.status_count] = 0;
    L.status_address[L.status_count++] = start;
    return 0;
}

const EmObjectUnitPieces *em_owner_draw_live_status_unit(uint32_t address, int *own_state)
{
    if (L.status_frame != em_frame_counter()) return NULL;
    for (uint32_t i = 0; i < L.status_count; ++i)
        if (L.status_address[i] == address) {
            if (own_state) *own_state = L.status_state[i];
            return &L.status_units[i];
        }
    return NULL;
}

uint32_t em_owner_draw_live_status_count(void)
{
    return L.status_frame == em_frame_counter() ? L.status_count : 0;
}

/* ------------------------------------------------ the frame's draw */

static int load_textures(EmGfx *gfx)
{
    return em_world_textures_live_ensure(gfx);
}

int em_owner_draw_live_textures(EmGfx *gfx)
{
    if (!gfx) return report(0, "no graphics device");
    return load_textures(gfx);
}

void em_owner_draw_live_post_step(void)
{
    const uint32_t frame = em_frame_counter();
    L.post_frame = frame;
    L.post_first = L.unit_frame == frame ? L.unit_count : 0;
}

/* Draw the kept units [L.drawn, end) of this frame in build order. */
static int draw_units(EmGfx *gfx, uint32_t end)
{
    const uint32_t frame = em_frame_counter();
    if (L.unit_frame != frame) {                   /* units of an earlier frame are never drawn */
        L.unit_count = 0;
        L.log_count = 0;
        L.sample_count = 0;
        L.drawn = 0;
    }
    if (end > L.unit_count) end = L.unit_count;
    int rc = 0;
    if (L.drawn < end && em_norender()) {
        /* EM_NO_RENDER: the units' kernels and the GS model's draw are the
         * picture only; the bookkeeping is the draw's own. */
        L.drawn = end;
    } else if (L.drawn < end) {
        if (!gfx) rc = report(0, "no graphics device");
        else if (load_textures(gfx) < 0) rc = -1;
        for (uint32_t i = L.drawn; !rc && i < end; ++i)
            if (em_gfx_object_unit(gfx, &L.units[i].unit) < 0)
                rc = report(L.units[i].model_address, "em_gfx_object_unit refused a unit (reason above)");
        L.drawn = end;
    }
    return rc;
}

int em_owner_draw_live_flush_walk(EmGfx *gfx)
{
    return em_owner_draw_live_flush_walk_to(gfx, UINT32_MAX);
}

int em_owner_draw_live_flush_walk_to(EmGfx *gfx, uint32_t end)
{
    const uint32_t frame = em_frame_counter();
    const uint32_t walk = L.post_frame == frame && L.unit_frame == frame ? L.post_first : UINT32_MAX;
    return draw_units(gfx, end < walk ? end : walk);
}

int em_owner_draw_live_flush(EmGfx *gfx)
{
    const int rc = draw_units(gfx, UINT32_MAX);
    memcpy(L.last, L.log, sizeof L.log[0] * L.log_count);
    L.last_count = L.log_count;
    L.log_count = 0;
    memcpy(L.last_sample, L.sample, sizeof L.sample[0] * L.sample_count);
    L.last_sample_count = L.sample_count;
    L.sample_count = 0;
    L.unit_count = 0;
    L.drawn = 0;
    return rc;
}

uint32_t em_owner_draw_live_count(void)
{
    return L.unit_frame == em_frame_counter() ? L.unit_count : 0;
}

const EmObjectUnitPieces *em_owner_draw_live_unit(uint32_t i)
{
    return i < em_owner_draw_live_count() ? &L.units[i] : NULL;
}

int em_owner_draw_live_log(EmOwnerDrawLiveLog *out, int capacity)
{
    int n = 0;
    for (uint32_t i = 0; i < L.last_count && n < capacity; ++i) out[n++] = L.last[i];
    return n;
}

int em_owner_draw_live_page_log(EmOwnerDrawLivePageLog *out, int capacity, uint32_t *frame)
{
    if (frame) *frame = L.page_frame;
    int n = 0;
    for (uint32_t i = 0; i < L.page_log_count && n < capacity; ++i) out[n++] = L.page_log[i];
    return n;
}

int em_owner_draw_live_samples(const EmOwnerDrawLiveSample **out)
{
    if (out) *out = L.last_sample;
    return (int)L.last_sample_count;
}

uint8_t *em_owner_draw_live_memory(uint32_t address, uint32_t size)
{
    if (!size) return NULL;
    _Static_assert(offsetof(EmOwnerServicesScratch, s3440) == 0x40, "scratch B offset");
    _Static_assert(offsetof(EmOwnerServicesScratch, s3480) == 0x80, "scratch C offset");
    if (address >= 0x70003400u && address - 0x70003400u < 0xC0u &&
        size <= 0xC0u - (address - 0x70003400u))
        return (uint8_t *)(void *)L.spr.s3400 + address - 0x70003400u;
    if (address >= 0x00817BC0u && address - 0x00817BC0u < sizeof L.rig &&
        size <= sizeof L.rig - (address - 0x00817BC0u))
        return (uint8_t *)(void *)L.rig + address - 0x00817BC0u;
    return NULL;
}

void em_owner_draw_live_reset(void)
{
    L.sample_count = L.last_sample_count = 0;
    L.unit_count = 0;
    L.log_count = L.last_count = 0;
    L.unit_frame = 0;
    L.drawn = 0;
    L.post_frame = L.post_first = 0;
    L.bank = NULL;
    L.status_count = L.status_frame = 0;
    em_world_models_empty(&L.status_bank);
    em_world_models_empty(&L.library);
    L.library_frame = 0;
}
