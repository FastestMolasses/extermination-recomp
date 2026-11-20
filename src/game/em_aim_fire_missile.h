/* em_aim_fire_missile.h - the missile launcher's projectile: the pool
 * behaviour 0018B3E0 that 001872C0 (the equipment one-shot of fire mode 5,
 * 00188630) gives the class-1 record it allocates (model byte 3, +0x0D =
 * D_0081070B, +0xB0..+0xB8 the gun's point, +0x70..+0x78 its direction).
 *
 * 0018B3E0(node), by its state +4:
 *   0  the model: 001CA6E0(node, 001C6120(D_0028A56C, 0x25)); +0x0C =
 *      001C6150(+0x44) (the bone count). When the free slot count
 *      D_00275BCC (signed halfword) is below it: return (state 0 again next
 *      tick). Else +0x110 + 4i = 001AF780() for each bone, +0x09 = +0x0C,
 *      anim_bone_array_setup (001CB5B0) and bone_init_default_1 (001C62C0);
 *      +4 + 1; +0xA0 = +0x70 * 6 (00103230), +0xA0 = +0xB0 - +0xA0
 *      (001028D0); +0x20 = 001EFE00(0x80000038, node) (the trail);
 *      +0x1F0 = 001FBD50(node, 0x5DE, 0, 300.0) (the flight sound's track
 *      byte); 001029C0(*(+0x110)) (the slot's +0x00..+0x3F); the first
 *      slot's +0x90..+0xBC = D_00810550..D_0081057C (the player's matrix
 *      rows 0..2). By +0x0D: 0 -> +0x34 = 0x118, +0x70 *= 1.67, +0x28 =
 *      0xB3; 1 -> 0xB4, 3.34, 0x59; else 0x17C, 1.67, 0x5A.
 *   1  when the byte 0x70003B8D is set: the trail's +4 = 2,
 *      0011A070(+0x1F0), D_00810CB6 = 0, +4 = 3. Else the halfword +0x28
 *      counts down (stored each tick); at 0, or when D_00810CB6 is 2 (the
 *      player's detonation), +4 = 2; else +0xB0..+0xB8 += +0x70..+0x78.
 *      Then the segment +0xA0 -> +0xB0 against the grid (0019A570(.., 7,
 *      0x20)): a hit puts the node at the hit point (0x700031B0, w 1.0;
 *      001031E0, 00102948) and, for hit kinds 1 and 2, the record
 *      *0x700031D4 (when set and its +0 is not 0): class 2 with +0 == 1
 *      takes 001B41F0(rec, 0x700038A0, +0xC0, (*0x700031D0)+0x1C, 0x2000,
 *      +0x34); another class gets +0x36 = +0x34 and +0x70 = +0xC0; +4 = 2.
 *      No hit: 0019B6C0 (the actor-less probe); a hit puts the node at
 *      0x700031B0, a water surface ((*0x700031D0)+0x1A == 0x5B) ripples
 *      (001E8B90(+0xB0, 4.0)), +4 = 2. Last: +0xA0..+0xAC = +0xB0..+0xBC;
 *      +0xD0 = build_trs_matrix(+0xB0, +0xC0, +0x60) (001C94B0); the first
 *      slot's +0xC0..+0xCC = +0xB0..+0xBC; the draw method +0x4C(node).
 *   2  +4 + 1, the trail's +4 = 2, 0011A070(+0x1F0), 0x700038A0..AC = 0,
 *      001EFFD0(0x8000006A, +0xB0, 0x700038A0, +0x0D, 0.0) (the blast),
 *      001FBD50(node, 0x5DF, 0, 300.0), D_00810CB6 = 0.
 *   3  001AFC10(node) (the free).
 * The +0x1F0 byte is compared with -1 after a zero-extending load: the
 * stop 0011A070 always runs. Read from the original instructions (the
 * decomp's C is byte-matched).
 *
 * Memory by original address through the EmAimFireTarget host (map / call /
 * store), as em_aim_fire_projectile; every callee, the indirect +0x4C draw
 * included, goes through `call`. Fail-stop as there. Verified by
 * tools/test_aim_fire_missile_reference.py. Bound by em_aim_fire_runtime
 * (the record) and em_aim_fire_missile_node (its model, slots and draw). */
#ifndef EM_AIM_FIRE_MISSILE_H
#define EM_AIM_FIRE_MISSILE_H

#include <stdint.h>

#include "game/em_aim_fire_target.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EM_AIM_FIRE_MISSILE_CALLBACK 0x0018B3E0u

int em_aim_fire_missile_0018B3E0(EmAimFireTarget *h, uint32_t node);

#ifdef __cplusplus
}
#endif

#endif /* EM_AIM_FIRE_MISSILE_H */
