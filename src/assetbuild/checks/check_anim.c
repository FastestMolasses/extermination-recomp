/* check:anim - the three clip bakes of ab_anim.c over every clip of the player bank
 * (chunk28/f01_id3c.bin), written as checks/anim.json for tools/assetbuild/check_foundations.py:
 *  - "bake N": export_native.bake_id74_clips(bank, [N]) (sampled keys, NLERP, host doubles; the
 *    recentre and the in-place conversion of a travelling clip);
 *  - "oclip N": OpeningClip(bank, directory word N & ~3) baked at rate 1 for its length, as the
 *    port's clip exporters do (palette, then every channel's advance);
 *  - "empc N": every clip the EMPC bank can hold that plays once (21 nodes, follow-on -2, no
 *    blend, no event table), in banks of up to 64 by id, each played for its length under the EE
 *    float model as the door / pickup exporters play theirs.
 * Each value is "frames nodes sha256" of the float32 palettes; a case the bake refuses is "error"
 * (the Python side records an exception the same way). */
#include "../ab.h"
#include "../ab_anim.h"
#include "../ab_internal.h"
#include <math.h>
#include <string.h>

static int try_begin(ab_ctx *c, jmp_buf *jb, jmp_buf **outer)
{
    *outer = c->jb;
    c->jb = jb;
    return 0;
}

static void put_f(ab_ctx *c, ab_buf *b, double x)
{
    float r = (float)x;
    if (isinf(r) && !isinf(x))
        ab_fail(c, "float too large to pack");
    ab_put_f32(b, r);
}

static const char *bake_case(ab_ctx *c, ab_view bank, int id)
{
    ab_bake bk;
    ab_bake_clips(c, bank, &id, 1, &bk);
    ab_buf b;
    ab_buf_init(&b, c);
    for (size_t i = 0; i < (size_t)bk.nframes * (size_t)bk.nodes; i++)
        for (int col = 0; col < 4; col++)
            for (int r = 0; r < 4; r++)
                put_f(c, &b, bk.frames[i].m[col][r]);
    return ab_fmt(c, "%d %d %s", bk.nframes, bk.nodes, ab_sha256_hex(c, b.p, b.n));
}

static const char *oclip_case(ab_ctx *c, ab_view bank, uint32_t id)
{
    ab_oclip o;
    ab_oclip_open(c, &o, bank, ab_u32(c, bank, 4 + 4 * (size_t)id) & ~3u);
    ab_fmat *pal = ab_alloc(c, sizeof(ab_fmat) * ((size_t)o.bones + 1));
    ab_buf b;
    ab_buf_init(&b, c);
    for (int f = 0; f < o.length; f++) {
        ab_oclip_palette(c, &o, pal);
        for (int i = 0; i < o.bones; i++)
            for (int col = 0; col < 4; col++)
                for (int r = 0; r < 4; r++)
                    ab_put_f32(&b, pal[i].m[col][r]);
        ab_oclip_step(c, &o, 1.0);
    }
    return ab_fmt(c, "%d %d %s", o.length, o.bones, ab_sha256_hex(c, b.p, b.n));
}

static const char *empc_case(ab_ctx *c, const ab_pbank *pb, uint32_t id)
{
    ab_pplay p;
    ab_pplay_begin(c, &p, pb, id);
    ab_buf b;
    ab_buf_init(&b, c);
    for (uint32_t f = 0; f < p.clip->duration; f++) {
        float pal[22][16];
        ab_pplay_palette(c, &p, pal);
        ab_pplay_advance(c, &p);
        for (int i = 0; i < 22; i++)
            for (int k = 0; k < 16; k++)
                ab_put_f32(&b, pal[i][k]);
    }
    return ab_fmt(c, "%u 22 %s", p.clip->duration, ab_sha256_hex(c, b.p, b.n));
}

void check_anim(ab_ctx *c)
{
    ab_json *out = ab_j_obj(c);
    ab_view bank = ab_extract(c, "chunk28/f01_id3c.bin");
    uint32_t count = ab_u32(c, bank, 0);
    uint16_t *eligible = ab_alloc(c, sizeof(uint16_t) * count);
    int ne = 0;
    for (uint32_t id = 0; id < count; id++) {
        jmp_buf jb, *outer;
        const char *res = "error";
        try_begin(c, &jb, &outer);
        if (setjmp(jb) == 0)
            res = bake_case(c, bank, (int)id);
        c->jb = outer;
        ab_j_set(out, ab_fmt(c, "bake %u", id), ab_j_str(c, res));
        res = "error";
        try_begin(c, &jb, &outer);
        if (setjmp(jb) == 0)
            res = oclip_case(c, bank, id);
        c->jb = outer;
        ab_j_set(out, ab_fmt(c, "oclip %u", id), ab_j_str(c, res));
        /* EMPC eligibility: the header the pose-channel exporter asserts, and a clip it can open */
        int ok = 0;
        try_begin(c, &jb, &outer);
        if (setjmp(jb) == 0) {
            size_t at = ab_u32(c, bank, 4 + 4 * (size_t)id);
            if (ab_u16(c, bank, at) == 21 && (int16_t)ab_u16(c, bank, at + 4) == -2 && ab_u16(c, bank, at + 6) == 0 &&
                ab_u32(c, bank, at + 20) == 0) {
                ab_oclip o;
                ab_oclip_open(c, &o, bank, at);
                ok = 1;
            }
        }
        c->jb = outer;
        if (ok)
            eligible[ne++] = (uint16_t)id;
    }
    for (int start = 0; start < ne; start += 64) {
        int n = ne - start < 64 ? ne - start : 64;
        ab_pbank pb;
        int parsed = 0;
        jmp_buf jb, *outer;
        try_begin(c, &jb, &outer);
        if (setjmp(jb) == 0) {
            ab_buf e;
            ab_buf_init(&e, c);
            ab_empc_build(c, bank, eligible + start, (size_t)n, &e);
            ab_pbank_parse(c, (ab_view){e.p, e.n}, &pb);
            parsed = 1;
        }
        c->jb = outer;
        for (int k = 0; k < n; k++) {
            const char *res = "error";
            if (parsed) {
                try_begin(c, &jb, &outer);
                if (setjmp(jb) == 0)
                    res = empc_case(c, &pb, eligible[start + k]);
                c->jb = outer;
            }
            ab_j_set(out, ab_fmt(c, "empc %u", eligible[start + k]), ab_j_str(c, res));
        }
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, out, -1, 1);
    ab_write_buf(c, "checks/anim.json", &b);
}
