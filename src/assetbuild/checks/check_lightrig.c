/* check:lightrig - the light-rig direction model (ab_scene.c, export_level.lightrig_angles_to_dir)
 * over many more angle pairs than the recipe uses, written as checks/lightrig.json for
 * tools/assetbuild/check_foundations.py: the key is the pair's binary32 bits "AX,AY" (hex), the
 * value the three direction components' binary32 bits. Cases: every light of the 45 rig records,
 * signed zeros and the quarter / half / full turns with their neighbours, a 1/64-radian grid over
 * [-2pi, 2pi] on each axis, and 16,000 pseudo-random pairs in [-8, 8]. */
#include "../ab.h"
#include "../ab_audio.h"
#include "../ab_scene.h"
#include <string.h>

static uint32_t bits(double x)
{
    float f = (float)x;
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}

static float from_bits(uint32_t u)
{
    float f;
    memcpy(&f, &u, 4);
    return f;
}

static void add(ab_ctx *c, ab_json *out, const double coef[4], float ax, float ay)
{
    double d[3];
    ab_scene_angles_to_dir(c, ax, ay, coef, d);
    ab_j_set(out, ab_fmt(c, "%08x,%08x", bits(ax), bits(ay)),
             ab_j_str(c, ab_fmt(c, "%08x %08x %08x", bits(d[0]), bits(d[1]), bits(d[2]))));
}

void check_lightrig(ab_ctx *c)
{
    double coef[4];
    ab_scene_coefficients(c, coef);
    ab_json *out = ab_j_obj(c);
    for (uint32_t i = 0; i < 45; i++) {
        const uint8_t *r = ab_elf_va(c, 0x251C50 + i * 0x78, 0x78);
        for (int l = 0; l < 3; l++)
            add(c, out, coef, ab_rd_f32(r + 0x20 + 0x18 * l), ab_rd_f32(r + 0x24 + 0x18 * l));
    }
    static const float special[] = {0.0f, -0.0f, 1.5707963f, -1.5707963f, 3.1415927f, -3.1415927f, 6.2831855f,
                                    -6.2831855f, 1e-30f, -1e-30f, 0.5f, -0.5f, 1.0f, -1.0f};
    size_t ns = sizeof special / sizeof special[0];
    for (size_t i = 0; i < ns; i++)
        for (size_t j = 0; j < ns; j++)
            for (int di = -2; di <= 2; di++) {
                uint32_t bi = (uint32_t)((int64_t)(bits(special[i])) + di);
                if (special[i] == 0.0f && di < 0)
                    continue;
                add(c, out, coef, from_bits(bi), special[j]);
                add(c, out, coef, special[j], from_bits(bi));
            }
    for (int k = -402; k <= 402; k++) {
        add(c, out, coef, (float)(k / 64.0), 0.25f);
        add(c, out, coef, -0.75f, (float)(k / 64.0));
    }
    uint64_t s = 0x9E3779B97F4A7C15ull;
    for (int k = 0; k < 16000; k++) {
        float v[2];
        for (int t = 0; t < 2; t++) {
            s = s * 6364136223846793005ull + 1442695040888963407ull;
            v[t] = (float)(((double)(s >> 11) / 9007199254740992.0) * 16.0 - 8.0);
        }
        add(c, out, coef, v[0], v[1]);
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, out, 0, 0);
    ab_write_buf(c, "checks/lightrig.json", &b);
}
