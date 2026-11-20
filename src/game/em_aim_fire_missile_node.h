/* em_aim_fire_missile_node.h - the missile node's model: the record 001872C0
 * allocates (pool class 1, +0x10 = 0018B3E0, em_aim_fire_missile), its model
 * bytes and its model-node workers. docs/FINISH_LINE.md C13.
 *
 * This module adds no behaviour of its own. The record's other bytes are
 * em_aim_fire_runtime's (the pool fields and the written-before-read bytes
 * +0x28, +0xA0, +0xD0..+0x10F, +0x1F0). It keeps, per claimed record:
 *   +0x44, +0x4C the model and the draw method (001CA6E0(node, model) =
 *                001CA5E0(node, model, 0): +0x4C = 001CAA00), read only
 *   +0x110       the bone slot words (the behaviour's stores of 001AF780's
 *                results), readable once written
 *   a slot's +0x00..+0x3F and +0x90..+0xCF (the typed EmOwnerBone of each
 *                slot the node popped: its bind and world matrices)
 *
 * Workers (em_aim_fire_missile_node_call), each the callee's one
 * translation, only for a claimed node (the others return 0: not handled):
 *   001CA6E0(n, m)       +0x44 = m, +0x4C = 001CAA00
 *                        (em_owner_services_model_001CA5E0 kind 0); the
 *                        model (the Roger export's library model 0x25:
 *                        header, blocks, skeleton records) joins this
 *                        module's table-less bank at its address
 *   001C6150(model)      em_owner_services_001C6150 (the model's +0x08)
 *   001AF780()           em_roger_actor_001AF780 on the one slot stack
 *   001CB5B0(count)      nothing: D_00275B40 is the node's +0x110 (the
 *                        runtime points it there for the tick, as the
 *                        walk's 001CB590 does)
 *   001C62C0(node)       bone_init_default_1: em_owner_services_001C62C0
 *   001CAA00(node)       the +0x4C draw: em_owner_draw_live_001CAA00 over
 *                        the node's owner view, its units drawn with the
 *                        walk's
 * 001C6120 is em_aim_fire_flash's (the Roger export's table D_0028A56C).
 *
 * Fail-stop: the first fault is latched (em_aim_fire_missile_node_fault());
 * every later entry returns -1. */
#ifndef EM_AIM_FIRE_MISSILE_NODE_H
#define EM_AIM_FIRE_MISSILE_NODE_H

#include <stddef.h>
#include <stdint.h>

#include "game/em_actor_pool.h"
#include "game/em_aim_fire_target.h"
#include "game/em_scene_state.h"

#ifdef __cplusplus
extern "C" {
#endif

/* At each area build, after the pool reset and the boxes' 001AF710 (the
 * Roger export must be loaded). 0, or -1. */
int em_aim_fire_missile_node_attach(EmActorPool *pool, EmSceneState *scene);
uint32_t em_aim_fire_missile_node_fault(void);
/* A record whose +0x10 became 0018B3E0 (the root call that allocated it
 * returned): its model bytes start unwritten. 0, or -1. */
int em_aim_fire_missile_node_claim(EmActor *actor);
/* 1 when `actor` is a claimed missile node of this generation. */
int em_aim_fire_missile_node_owns(const EmActor *actor);
/* The node whose behaviour runs (its slots receive 001AF780's pops); NULL
 * outside the tick. */
void em_aim_fire_missile_node_set_current(EmActor *actor);
/* The record bytes listed above, by original address. NULL outside. */
void *em_aim_fire_missile_node_field(uint32_t address, size_t size, int write);
/* The workers above. 1 handled, 0 not one of them, -1 a fault. */
int em_aim_fire_missile_node_call(EmAimFireTargetCall *f);
/* 001AF800 for a missile node: 1 handled, 0 not one, -1 a fault. */
int em_aim_fire_missile_node_001AF800(EmActor *actor);

#ifdef __cplusplus
}
#endif

#endif /* EM_AIM_FIRE_MISSILE_NODE_H */
