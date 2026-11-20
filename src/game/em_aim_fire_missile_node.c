/* em_aim_fire_missile_node.c - the missile node's model bytes and
 * model-node workers (see em_aim_fire_missile_node.h).
 *
 * Nothing here computes: every worker names the original callee it stands
 * for and calls that callee's one translation. */
#include "game/em_aim_fire_missile_node.h"

#include <stdio.h>
#include <string.h>

#include "game/em_aim_fire_missile.h"
#include "game/em_area11_boxes.h"
#include "game/em_area11_roger.h"
#include "game/em_owner_draw_live.h"
#include "game/em_owner_services_original.h"
#include "game/em_roger_actor_original.h"

typedef uint32_t u32;

#define BONES_MAX 1u                 /* the library model 0x25 holds one bone */
#define FN_001CAA00 0x001CAA00u      /* 001CA5F0 kind 0 */

typedef struct {
    uint32_t generation;
    int live;
    u32 model;                       /* +0x44 */
    u32 method;                      /* +0x4C */
    uint8_t has_model;
    u32 word[BONES_MAX];             /* +0x110 as the behaviour stored it */
    uint8_t wword[4 * BONES_MAX];    /* its written mask */
    EmOwnerBone bone[BONES_MAX];     /* the typed views of the popped slots */
    u32 popped[BONES_MAX];           /* their original slot addresses */
    unsigned held;
    const EmOwnerModel *view;        /* the model's owner-services view */
} Missile;

static struct {
    EmActorPool *pool;
    EmSceneState *scene;
    int attached;
    u32 fault;
    Missile rec[EM_ACTOR_POOL_CAPACITY];
    unsigned live_end;               /* rec[live_end..] were never claimed */
    Missile *current;
    EmRogerActor stack;              /* 001AF780 / 001AF800 on the one stack */
    EmOwnerServices services;        /* 001C6150 / 001C62C0 */
    EmOwnerServicesScratch scratch;
    EmWorldModels models;            /* the bound library models, by address */
    EmOwnerServicesOwner view;
} S;

static int fail(u32 address, const char *what)
{
    if (!S.fault) {
        S.fault = address ? address : EM_AIM_FIRE_MISSILE_CALLBACK;
        fprintf(stderr, "missile node: %s at %08X (stack %08X/%d, services %08X/%d)\n", what, (unsigned)S.fault,
                (unsigned)S.stack.fault.address, (int)S.stack.fault.code, (unsigned)S.services.fault.address,
                (int)S.services.fault.code);
    }
    return -1;
}

uint32_t em_aim_fire_missile_node_fault(void) { return S.fault; }

static u32 rd32(const uint8_t *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }

static int index_of(const EmActor *a)
{
    if (!S.pool || !a || a < S.pool->records || a >= S.pool->records + EM_ACTOR_POOL_CAPACITY) return -1;
    return (int)(a - S.pool->records);
}

static Missile *missile_of(const EmActor *a)
{
    const int i = index_of(a);
    if (i < 0 || !a->allocated) return NULL;
    Missile *m = &S.rec[i];
    return m->live && m->generation == a->generation ? m : NULL;
}

int em_aim_fire_missile_node_attach(EmActorPool *pool, EmSceneState *scene)
{
    S.attached = 0;
    const EmRogerActorWorld *slots = em_area11_boxes_slot_world();
    if (!pool || !scene || !slots || !slots->d00275BCC) {
        fprintf(stderr, "missile node: the bone-slot stack is missing\n");
        return -1;
    }
    memset(S.rec, 0, sizeof S.rec);
    S.live_end = 0;
    memset(&S.models, 0, sizeof S.models);
    S.pool = pool;
    S.scene = scene;
    S.fault = 0;
    S.current = NULL;
    memset(&S.stack, 0, sizeof S.stack);
    S.stack.world = *slots;
    memset(&S.services, 0, sizeof S.services);
    S.services.world.scratch = &S.scratch;
    S.attached = 1;
    return 0;
}

int em_aim_fire_missile_node_claim(EmActor *actor)
{
    const int i = index_of(actor);
    if (!S.attached || S.fault || i < 0 || !actor->allocated || actor->callback != EM_AIM_FIRE_MISSILE_CALLBACK)
        return fail(0x001872C0u, "no claimable record");
    Missile *m = &S.rec[i];
    memset(m, 0, sizeof *m);
    m->generation = actor->generation;
    m->live = 1;
    if ((unsigned)i >= S.live_end) S.live_end = (unsigned)i + 1u;
    return 0;
}

int em_aim_fire_missile_node_owns(const EmActor *actor) { return S.attached && missile_of(actor) != NULL; }

void em_aim_fire_missile_node_set_current(EmActor *actor) { S.current = actor ? missile_of(actor) : NULL; }

static void *span(u32 address, size_t size, u32 base, size_t count, void *bytes)
{
    return bytes && size && address >= base && size <= count && (uint64_t)address + size <= (uint64_t)base + count
               ? (uint8_t *)bytes + (address - base)
               : NULL;
}

void *em_aim_fire_missile_node_field(uint32_t address, size_t size, int write)
{
    if (!S.attached || S.fault || !size || size > EM_ACTOR_RECORD_SIZE) return NULL;
    /* A popped slot's bind (+0x00..+0x3F) and world (+0x90..+0xCF). */
    for (unsigned i = 0; i < S.live_end; ++i) {
        Missile *m = &S.rec[i];
        if (!m->live || !missile_of(&S.pool->records[i])) continue;
        for (unsigned k = 0; k < m->held; ++k) {
            void *p = span(address, size, m->popped[k], 64, m->bone[k].bind);
            if (!p) p = span(address, size, m->popped[k] + 0x90u, 64, m->bone[k].world);
            if (p) return p;
        }
    }
    if (address < EM_ACTOR_POOL_BASE) return NULL;
    const unsigned index = (address - EM_ACTOR_POOL_BASE) / EM_ACTOR_RECORD_SIZE;
    if (index >= EM_ACTOR_POOL_CAPACITY) return NULL;
    Missile *m = missile_of(&S.pool->records[index]);
    if (!m) return NULL;
    const u32 base = EM_ACTOR_POOL_BASE + index * EM_ACTOR_RECORD_SIZE;
    void *p;
    if (!write && m->has_model) {
        if ((p = span(address, size, base + 0x44u, 4, &m->model))) return p;
        if ((p = span(address, size, base + 0x4Cu, 4, &m->method))) return p;
    }
    if ((p = span(address, size, base + 0x110u, 4u * BONES_MAX, m->word))) {
        uint8_t *mask = m->wword + (address - base - 0x110u);
        if (write) {
            memset(mask, 1, size);
            return p;
        }
        for (size_t k = 0; k < size; ++k)
            if (!mask[k]) return NULL;
        return p;
    }
    return NULL;
}

/* ---- the workers -------------------------------------------------------- */

static Missile *node_arg(uint64_t a, EmActor **actor)
{
    const u32 address = (u32)a;
    if (!S.pool || address < EM_ACTOR_POOL_BASE || (address - EM_ACTOR_POOL_BASE) % EM_ACTOR_RECORD_SIZE) return NULL;
    const unsigned index = (address - EM_ACTOR_POOL_BASE) / EM_ACTOR_RECORD_SIZE;
    if (index >= EM_ACTOR_POOL_CAPACITY) return NULL;
    if (actor) *actor = &S.pool->records[index];
    return missile_of(&S.pool->records[index]);
}

/* The slot a +0x110 word names: one this node popped. */
static EmOwnerBone *bone_of(Missile *m, u32 word)
{
    for (unsigned k = 0; k < m->held; ++k)
        if (m->popped[k] == word) return &m->bone[k];
    return NULL;
}

/* The owner-services view of a node: its header bytes, model and the slots
 * its +0x110 words name (each word as the behaviour stored it). */
static int owner_view(Missile *m, const EmActor *a, EmOwnerServicesOwner *o)
{
    memset(o, 0, sizeof *o);
    o->drawn = a->drawn;
    o->cls = a->cls;
    o->kind = a->model;
    o->lifecycle = a->u04[0];
    o->bones_held = a->bones;
    o->bone_count = a->u0A[2];
    o->model_id = a->param;
    o->flags2 = a->flags2;
    o->model = m->has_model ? m->view : NULL;
    memcpy(o->scale, a->f60, sizeof o->scale);
    memcpy(o->pos, a->pos, sizeof o->pos);
    memcpy(o->rot, a->rot, sizeof o->rot);
    o->attachment = a->w90;
    o->collapsed_bone = (int16_t)a->h94;
    o->pose_bone = a->b98;
    if (o->bone_count > BONES_MAX) return -1;
    for (unsigned k = 0; k < o->bone_count; ++k) {
        for (unsigned b = 0; b < 4; ++b)
            if (!m->wword[4 * k + b]) return -1;
        o->bone[k] = bone_of(m, m->word[k]);
        if (!o->bone[k]) return -1;
    }
    return 0;
}

int em_aim_fire_missile_node_call(EmAimFireTargetCall *c)
{
    EmActor *a = NULL;
    Missile *m = NULL;
    switch (c->function) {
    case 0x001CA6E0u: case 0x001C62C0u: case FN_001CAA00:
        if (!S.attached || !(m = node_arg(c->a[0], &a))) return 0;
        break;
    case 0x001C6150u: case 0x001AF780u: case 0x001CB5B0u:
        if (!S.attached || !(m = S.current)) return 0;
        break;
    default:
        return 0;
    }
    if (S.fault) return -1;
    switch (c->function) {
    case 0x001CA6E0u: {
        /* 001CA6E0(node, model) = 001CA5E0(node, model, 0): +0x44 = model,
         * 001CA5F0(node, 0): +0x4C = 001CAA00. The model (header, blocks,
         * skeleton records) joins this module's bank at its address. */
        const u32 handle = (u32)c->a[1];
        const uint8_t *head = em_area11_roger_resource(handle, 0x40);
        if (!head) return fail(0x001CA6E0u, "the model is not in the Roger export");
        const u32 bones = rd32(head + 8), skeleton = rd32(head + 0xC);
        if (bones == 0 || bones > BONES_MAX || skeleton > 0x01000000u)
            return fail(0x001CA6E0u, "a model with more bones than a missile node holds");
        const u32 size = skeleton + 0x50u * bones;
        const uint8_t *all = em_area11_roger_resource(handle, size);
        const EmWorldModel *entry = em_world_models_at(&S.models, handle);
        if (!all || (!entry && em_world_models_add(&S.models, handle, all, size, &entry) < 0) || !entry)
            return fail(0x001CA6E0u, "the model does not parse");
        if (em_owner_services_model_001CA5E0(&m->model, &m->method, handle, 0) < 0 || m->method != FN_001CAA00)
            return fail(0x001CA6E0u, "001CA5E0 refused the bind");
        m->view = &entry->model;
        m->has_model = 1;
        return 1;
    }
    case 0x001C6150u: {
        const EmWorldModel *entry = em_world_models_at(&S.models, (u32)c->a[0]);
        uint8_t count = 0;
        if (!entry || em_owner_services_001C6150(&S.services, &entry->model, &count) < 0)
            return fail(0x001C6150u, "001C6150 of a model no missile node bound");
        c->v0 = count;
        return 1;
    }
    case 0x001AF780u: {
        /* The slot at the stack cursor (0 while fewer than 31 are free),
         * popped for the node whose behaviour runs. */
        u32 word = 0;
        if (em_roger_actor_001AF780(&S.stack, &word) < 0) return fail(0x001AF780u, "001AF780 faulted");
        c->v0 = word;
        if (!word) return 1;
        if (m->held >= BONES_MAX) return fail(0x001AF780u, "more slots than the model's bones");
        memset(&m->bone[m->held], 0, sizeof m->bone[m->held]);
        m->popped[m->held++] = word;
        return 1;
    }
    case 0x001CB5B0u:
        /* anim_bone_array_setup: D_00275B40 = D_00275B48 + 0x110, the
         * node's own slots, which the tick already points it at. */
        return 1;
    case 0x001C62C0u: {
        EmOwnerServicesOwner o;
        if (owner_view(m, a, &o) < 0) return fail(0x001C62C0u, "a +0x110 word names no slot the node popped");
        return em_owner_services_001C62C0(&S.services, &o) < 0 ? fail(0x001C62C0u, "001C62C0 faulted") : 1;
    }
    case FN_001CAA00: {
        /* +0x4C (001CAA00): em_owner_draw_live over the node's owner view,
         * the model from this module's bank (the Roger export's model at
         * its original address); the unit is drawn with the walk's. */
        if (!m->has_model || m->method != FN_001CAA00) return fail(FN_001CAA00, "not a bound missile node");
        EmOwnerServicesOwner *o = &S.view;
        if (owner_view(m, a, o) < 0) return fail(FN_001CAA00, "a +0x110 word names no slot the node popped");
        u32 rgb[4];
        memcpy(rgb, a->f80, sizeof rgb);
        if (em_owner_draw_live_001CAA00(&S.models, o, rgb, em_actor_pool_address(S.pool, a)) < 0)
            return fail(FN_001CAA00, "001CAA00 faulted (the missile node)");
        return 1;
    }
    default:
        return 0;
    }
}

int em_aim_fire_missile_node_001AF800(EmActor *actor)
{
    Missile *m = S.attached ? missile_of(actor) : NULL;
    if (!m) return 0;
    if (S.fault) return -1;
    /* 001AF800 (em_roger_actor_001AF800, its own slot loop) over the
     * node's +0x09, +0x0C and the +0x110 words it stored. */
    if (actor->bones > BONES_MAX) return fail(0x001AF800u, "001AF800: +0x09 names a slot past the node's");
    EmRogerActorRecord v;
    memset(&v, 0, sizeof v);
    v.address = em_actor_pool_address(S.pool, actor);
    v.bones_held = actor->bones;
    v.bone_count = actor->u0A[2];
    for (unsigned k = 0; k < actor->bones; ++k) {
        for (unsigned b = 0; b < 4; ++b)
            if (!m->wword[4 * k + b]) return fail(0x001AF800u, "001AF800: a +0x110 word was never stored");
        v.bone[k] = m->word[k];
    }
    if (em_roger_actor_001AF800(&S.stack, &v) < 0) return fail(0x001AF800u, "001AF800 faulted");
    actor->bones = v.bones_held;
    actor->u0A[2] = v.bone_count;
    memset(m, 0, sizeof *m);
    return 1;
}
