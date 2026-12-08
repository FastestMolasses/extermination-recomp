/* 001762E0: the AREA02 car's shove request on the player record. */
#ifndef EM_PLAYER_TARGET_SHOVE_H
#define EM_PLAYER_TARGET_SHOVE_H

#include <stdint.h>
#include <string.h>

#include "game/em_ee_float.h"
#include "game/em_effect_original.h"

/* 001762E0's body after its gate (D_00810700 == 2 and the 0x700031D4 owner's
 * +3 == 0x54, the AREA02 car [32]): when the record's +0 bit 0 is set, +0 = 2,
 * +0x0F = 7 (the hit request 0021C440 reads: +5 4 during the climb +0x1F0
 * 0x17, +5 0x12 otherwise) and +0x70..+0x7C = 00102760 of (x - tx, 0, z - tz,
 * 1): the unit vector away from the owner, w = 0. Its callers (00176390 and
 * 00176DC0) take the gate as passed (1) whether or not bit 0 was set. */
static inline void em_player_001762E0_shove(uint8_t *record, float x, float z, float tx, float tz)
{
    if (!(record[0] & 1)) return;
    record[0] = 2;
    record[0xF] = 7;
    float v[4] = { em_ee_sub(x, tx), 0.0f, em_ee_sub(z, tz), 1.0f };
    em_effect_original_00102760(v, v);
    memcpy(record + 0x70, v, sizeof v);
}

#endif
