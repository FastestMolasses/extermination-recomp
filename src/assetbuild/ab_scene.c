/* ab_scene.c - see ab_scene.h. */
#include "ab_scene.h"
#include "ab_audio.h"
#include <math.h>
#include <string.h>

#define LIGHTRIG_VADDR 0x251C50u
#define LIGHTRIG_COUNT 45u
#define LIGHTRIG_SIZE 0x78u

double ab_scene_trunc32(ab_ctx *c, double x)
{
    float f = (float)x;
    if (isinf(f) && !isinf(x))
        ab_fail(c, "float too large to pack with f format");
    if (fabs((double)f) > fabs(x)) {
        uint32_t u;
        memcpy(&u, &f, 4);
        u -= 1;
        memcpy(&f, &u, 4);
    }
    return (double)f;
}

void ab_scene_coefficients(ab_ctx *c, double coef[4])
{
    const uint8_t *p = ab_elf_va(c, 0x241100, 16);
    for (int i = 0; i < 4; i++)
        coef[i] = (double)ab_rd_f32(p + 4 * i);
}

/* rotation(angle): (sine, cosine) */
static void rotation(ab_ctx *c, double angle, const double coef[4], double *s, double *co)
{
    const double half_pi = 0x1.921fb6p+0;
    double argument = ab_scene_trunc32(c, half_pi - fabs(angle));
    double square = ab_scene_trunc32(c, argument * argument);
    double terms[4];
    for (int i = 0; i < 4; i++)
        terms[i] = ab_scene_trunc32(c, coef[i] * argument);
    for (int count = 4; count >= 1; count--)
        for (int i = 0; i < count; i++)
            terms[i] = ab_scene_trunc32(c, terms[i] * square);
    double cosine = argument;
    for (int i = 3; i >= 0; i--)
        cosine = ab_scene_trunc32(c, cosine + terms[i]);
    double r = ab_scene_trunc32(c, 1.0 - ab_scene_trunc32(c, cosine * cosine));
    r = 0.0 > r ? 0.0 : r;                 /* max(r, 0.0) */
    double sine = ab_scene_trunc32(c, sqrt(r));
    *s = angle < 0.0 ? -sine : sine;
    *co = cosine;
}

void ab_scene_angles_to_dir(ab_ctx *c, double ax, double ay, const double coef[4], double dir[3])
{
    double sx, cx, sy, cy;
    rotation(c, ax, coef, &sx, &cx);
    rotation(c, ay, coef, &sy, &cy);
    dir[0] = ab_scene_trunc32(c, sy * sx);
    dir[1] = cx;
    dir[2] = ab_scene_trunc32(c, cy * sx);
}

void ab_scene_lightrig(ab_ctx *c, int area, int sub, ab_lightrig *r)
{
    uint32_t want = (uint32_t)(area << 8 | sub);
    const uint8_t *rec = ab_elf_va(c, LIGHTRIG_VADDR, LIGHTRIG_SIZE);
    memset(r, 0, sizeof *r);
    for (uint32_t i = 0; i < LIGHTRIG_COUNT; i++) {
        const uint8_t *q = ab_elf_va(c, LIGHTRIG_VADDR + i * LIGHTRIG_SIZE, LIGHTRIG_SIZE);
        if (ab_rd_u32(q) == want) {
            rec = q;
            r->index = (int)i;
            r->matched = 1;
            break;
        }
    }
    double coef[4];
    ab_scene_coefficients(c, coef);
    r->key = ab_rd_u32(rec);
    r->fog[0] = ab_rd_f32(rec + 4);
    r->fog[1] = ab_rd_f32(rec + 8);
    for (int k = 0; k < 3; k++)
        r->fogcol[k] = (int32_t)ab_rd_u32(rec + 0xC + 4 * k);
    static const unsigned base[3] = {0x20, 0x38, 0x50};
    for (int l = 0; l < 3; l++) {
        ab_scene_angles_to_dir(c, ab_rd_f32(rec + base[l]), ab_rd_f32(rec + base[l] + 4), coef, r->dir[l]);
        for (int k = 0; k < 4; k++)
            r->col[l][k] = ab_rd_f32(rec + base[l] + 8 + 4 * k);
    }
    for (int k = 0; k < 3; k++)
        r->amb[k] = ab_rd_f32(rec + 0x68 + 4 * k);
}
