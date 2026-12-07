/* ab_scene.h - AREA11's scene manifest pieces shared by the scene steps and their self-check:
 * the character light rig D_00251C50 (the decomp's export_level.lightrig_read) and its light
 * directions as the original rotates (0, 1, 0) (export_level.lightrig_angles_to_dir: 001D8340's
 * rotations through 001029E8's sine/cosine polynomial, every step rounded to binary32 and then
 * truncated toward zero, the coefficients read from the boot ELF at 0x241100). */
#ifndef AB_SCENE_H
#define AB_SCENE_H
#include "ab.h"

/* lightrig_angles_to_dir's trunc32: the binary32 nearest x, stepped one unit toward zero when
   that rounded away from zero (a value too large for binary32 fails, as struct.pack does) */
double ab_scene_trunc32(ab_ctx *c, double x);

/* the four polynomial coefficients at 0x241100 */
void ab_scene_coefficients(ab_ctx *c, double coef[4]);

/* lightrig_angles_to_dir(ax, ay, coefficients) */
void ab_scene_angles_to_dir(ab_ctx *c, double ax, double ay, const double coef[4], double dir[3]);

/* lightrig_read: the record keyed (area << 8) | sub, else row 0 (*matched 0) */
typedef struct {
    int index, matched;
    uint32_t key;
    double fog[2];
    int32_t fogcol[3];
    double dir[3][3], col[3][4], amb[3];
} ab_lightrig;
void ab_scene_lightrig(ab_ctx *c, int area, int sub, ab_lightrig *r);

#endif
