/* The CPU GS model's four-pixel blocks against its scalar loops
 * (em_gs_raster.c section 9c, docs/PERFORMANCE.md L1 / P25; the triangles' setup, P40).
 *
 * A seeded random sweep of primitives, biased to the states the specialized
 * span loops take (CT32 frames, Z24 / Z32, bilinear decoded textures, every
 * blend, alpha test, AFAIL, TFX, TCC, fog, FBMSK, FBA, PABE, COLCLAMP, UV
 * and STQ with ordinary and wild S, T, Q, every wrap mode with ordinary and
 * crossed regions, frame and Z buffers that share pages, scissors to the
 * 2047 edge, slivers and large primitives), with uploads and CLUT loads
 * between primitives. Every batch is drawn three times from the same
 * memory image by 1, 3 and 8 row bands in lockstep:
 *   - with EmGs.simd_off (the scalar loops: the reference),
 *   - four pixels at a time,
 *   - four pixels at a time under EmGs.spec_check (every primitive a loop
 *     takes also drawn by the generic path and compared; a difference
 *     aborts),
 * and all 4 MiB of local memory, the drawn and refused counts and the pixel
 * counters must be equal. It fails if the blocks drew too few of the pixels
 * (the sweep would prove nothing).
 *
 * Default: 12 batches (about 10 s under the sanitizers); EM_TEST_FULL=1: 600,
 * or the count given as the argument. */
#include "gs/em_gs_raster.h"
#include "gs/em_gs_simd.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t rs = 0x9E3779B97F4A7C15ull;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (uint32_t)(rs >> 16); }
static uint32_t rr(uint32_t n) { return rnd() % n; }
static uint64_t fnv(const uint8_t *p, size_t n)
{
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i + 8 <= n; i += 8) {
        uint64_t v;
        memcpy(&v, p + i, 8);
        h = (h ^ v) * 0x100000001b3ull;
        h ^= h >> 29;
    }
    return h;
}
static uint32_t f32w(float f) { uint32_t w; memcpy(&w, &f, 4); return w; }

static const unsigned fpsms[4] = {EM_GS_PSMCT32, EM_GS_PSMCT24, EM_GS_PSMCT16, EM_GS_PSMCT16S};
static const unsigned zpsms[4] = {0, 1, 2, 10};
static const unsigned tpsms[3] = {EM_GS_PSMCT32, EM_GS_PSMT8, EM_GS_PSMT4};

/* A HOST -> LOCAL transfer of random IMAGE data onto a texture's texels. */
static void upload(EmGs *G, uint64_t tex)
{
    const unsigned dpsm = (unsigned)(tex >> 20) & 0x3F;
    const uint64_t bp = tex & 0x3FFF, dbw = (tex >> 14) & 0x3F;
    const uint32_t tw = 1u << ((tex >> 26) & 15), th = 1u << ((tex >> 30) & 15);
    const uint64_t w = 1 + rr(tw < 64 ? tw : 64), h = 1 + rr(th < 32 ? th : 32);
    em_gs_write(G, EM_GS_BITBLTBUF, bp << 32 | dbw << 48 | (uint64_t)dpsm << 56);
    em_gs_write(G, EM_GS_TRXPOS, (uint64_t)rr(tw - (uint32_t)w + 1) << 32 | (uint64_t)rr(th - (uint32_t)h + 1) << 48);
    em_gs_write(G, EM_GS_TRXREG, w | h << 32);
    em_gs_write(G, EM_GS_TRXDIR, 0);
    const unsigned bpp = dpsm == EM_GS_PSMCT32 ? 32 : dpsm == EM_GS_PSMT8 ? 8 : 4;
    const size_t bytes = (size_t)(w * h * bpp + 7) / 8, qw = (bytes + 15) / 16;
    uint8_t *pk = malloc(16 + qw * 16);
    const uint64_t tag[2] = {(uint64_t)qw | (2ull << 58), 0};
    memcpy(pk, tag, 16);
    for (size_t i = 0; i < qw * 16; ++i) pk[16 + i] = (uint8_t)rnd();
    em_gs_gif(G, pk, 16 + qw * 16);
    free(pk);
}

typedef struct {
    uint64_t hash, prims, pixels, refused, loop_pixels, vec, checked;
    uint64_t pix[6];
} Out;

/* mode 0: scalar loops; 1: blocks; 2: blocks under spec_check */
static void batch(uint8_t *mem, unsigned bands, uint64_t seed, int nprim, int mode, Out *o)
{
    EmGs *g = calloc(bands, sizeof *g);
    for (unsigned k = 0; k < bands; ++k) {
        em_gs_init(&g[k], mem);
        g[k].spec_off = mode == 0 ? EM_GS_SPEC_OFF_BLOCKS : 0;
        g[k].spec_check = mode == 2;
        if (bands > 1) {
            g[k].band_count = bands;
            g[k].band_index = k;
            g[k].band_shift = (unsigned)(seed % 3);
            g[k].tee = k + 1 < bands ? &g[k + 1] : NULL;
        }
    }
    rs = seed;
    EmGs *G = &g[0];
    const uint64_t blocks0 = em_gs_block_pixels();
    /* the batch's texture pool */
    uint64_t pool[4], pcbp[4], pclamp[4][3];
    for (unsigned k = 0; k < 4; ++k) {
        const unsigned tpsm = tpsms[rr(3)];
        const uint64_t tw = 3 + rr(6), th = 3 + rr(6);
        pool[k] = (uint64_t)(5000 + rr(7000)) | (uint64_t)(1 + rr(8)) << 14 | (uint64_t)tpsm << 20 | tw << 26 | th << 30;
        pcbp[k] = 12200 + rr(4000);
        for (unsigned c = 0; c < 3; ++c) {
            const uint32_t w = 1u << tw, h = 1u << th;
            const uint64_t mnu = rr(w), mxu = mnu + rr(w - (uint32_t)mnu), mnv = rr(h), mxv = mnv + rr(h - (uint32_t)mnv);
            switch (rr(5)) {
            case 0: pclamp[k][c] = rr(2) | (uint64_t)rr(2) << 2; break;
            case 1: pclamp[k][c] = 2 | 2 << 2 | mnu << 4 | mxu << 14 | mnv << 24 | mxv << 34; break;
            case 2: pclamp[k][c] = 3 | 3 << 2 | (uint64_t)rr(w) << 4 | (uint64_t)rr(w) << 14 | (uint64_t)rr(h) << 24
                                   | (uint64_t)rr(h) << 34; break;
            case 3:     /* a crossed region (MINU > MAXU): clampi's order shows */
                pclamp[k][c] = 2 | 2 << 2 | mxu << 4 | mnu << 14 | mxv << 24 | mnv << 34; break;
            default: pclamp[k][c] = rr(4) | (uint64_t)rr(4) << 2 | (uint64_t)rr(1024) << 4 | (uint64_t)rr(1024) << 14
                                    | (uint64_t)rr(1024) << 24 | (uint64_t)rr(1024) << 34; break;
            }
        }
    }
    for (int i = 0; i < nprim; ++i) {
        const unsigned fpsm = rr(12) ? EM_GS_PSMCT32 : fpsms[rr(4)];
        const uint64_t fbp = rr(6) ? rr(120) : rr(2) ? rr(512) : 511 - rr(4), fbw = rr(3) ? 8 : 1 + rr(32);
        const uint64_t fbmsk = rr(4) ? 0 : ((uint64_t)rnd() << 16 | rnd()) & 0xFFFFFFFFull;
        em_gs_write(G, EM_GS_FRAME_1, fbp | (fbw << 16) | ((uint64_t)fpsm << 24) | (fbmsk << 32));
        /* the Z buffer: elsewhere, the frame's own pages, or the pages just after */
        const uint64_t zbp = rr(8) == 0 ? fbp : rr(8) == 0 ? (fbp + 1 + rr(3)) & 511 : rr(6) ? rr(150) : rr(512);
        const unsigned zpsm = rr(8) ? (rr(3) ? 1 : 0) : zpsms[rr(4)];
        em_gs_write(G, EM_GS_ZBUF_1, zbp | ((uint64_t)zpsm << 24) | ((uint64_t)(rr(3) == 0) << 32));
        em_gs_write(G, EM_GS_XYOFFSET_1, 0);
        uint32_t sx0 = rr(4) ? rr(600) : rr(2048), sy0 = rr(4) ? rr(400) : rr(2048);
        uint32_t sx1 = sx0 + rr(rr(3) ? 400 : 1000), sy1 = sy0 + rr(rr(3) ? 300 : 800);
        if (sx1 > 2047) sx1 = 2047;
        if (sy1 > 2047) sy1 = 2047;
        if (rr(6) == 0) { sx0 = 0; sx1 = 511; sy0 = 0; sy1 = 223; }
        em_gs_write(G, EM_GS_SCISSOR_1, sx0 | ((uint64_t)sx1 << 16) | ((uint64_t)sy0 << 32) | ((uint64_t)sy1 << 48));
        const uint64_t ate = rr(2) == 0, atst = rr(8), aref = rr(2) ? rr(256) : rr(3) * 64 + rr(2), afail = rr(4);
        const uint64_t date = rr(30) == 0, datm = rr(2), zte = rr(6) != 0, ztst = rr(8) ? 1 + rr(3) : 0;
        em_gs_write(G, EM_GS_TEST_1, ate | atst << 1 | aref << 4 | afail << 12 | date << 14 | datm << 15 | zte << 16 | ztst << 17);
        em_gs_write(G, EM_GS_ALPHA_1, rr(256) | ((uint64_t)(rr(4) ? rr(256) : rr(2) ? 128 : 255) << 32));
        em_gs_write(G, EM_GS_FBA_1, rr(6) == 0);
        em_gs_write(G, EM_GS_PABE, rr(5) == 0);
        em_gs_write(G, EM_GS_COLCLAMP, rr(4) != 0);
        em_gs_write(G, EM_GS_DTHE, rr(8) == 0);
        em_gs_write(G, EM_GS_DIMX, ((uint64_t)rnd() << 32) | rnd());
        em_gs_write(G, EM_GS_SCANMSK, rr(24) ? 0 : rr(4));
        em_gs_write(G, EM_GS_FOGCOL, rnd() & 0xFFFFFF);
        const unsigned tex = rr(5) != 0, fst = rr(3) == 0;
        if (tex) {
            const unsigned k = rr(4);
            em_gs_write(G, EM_GS_TEX0_1, pool[k] | (uint64_t)rr(2) << 34 | (uint64_t)rr(4) << 35 | pcbp[k] << 37
                        | (uint64_t)rr(2) << 61);
            const uint64_t mag = rr(8) != 0;
            em_gs_write(G, EM_GS_TEX1_1, mag << 5 | mag << 6);
            em_gs_write(G, EM_GS_CLAMP_1, pclamp[k][rr(3)]);
            em_gs_write(G, EM_GS_TEXA, rr(256) | (uint64_t)(rr(2) << 15) | ((uint64_t)rr(256) << 32));
        }
        const unsigned kind = rr(10) < 4 ? 6 : rr(10) < 8 ? 3 : rr(7);
        const unsigned fge = rr(3) == 0, abe = rr(2) == 0, iip = rr(2);
        em_gs_write(G, EM_GS_PRIM, kind | (iip << 3) | (tex << 4) | (fge << 5) | (abe << 6) | (fst << 8));
        const unsigned nv = kind == 6 ? 2 : kind == 0 ? 1 : kind == 1 ? 2 : kind <= 3 ? 3 : 4;
        const int cx = (int)(sx0 + rr(sx1 - sx0 + 1)), cy = (int)(sy0 + rr(sy1 - sy0 + 1));
        /* (span 1: triangles with a row or two, or no pixel at all) */
        const int span = rr(5) == 0 ? 500 : rr(3) == 0 ? (rr(3) == 0 ? 1 : 6) : 120;
        /* colour channels and the fog weight the three vertices share (bits
         * 0..3 R, G, B, A, bit 4 the fog): the loops take such an attribute
         * as a constant (PERFORMANCE.md P40) */
        const unsigned csame = rr(3) == 0 ? rr(32) : rr(8) == 0 ? 31u : 0u;
        uint64_t rgba0 = 0, fog0 = 0;
        const uint32_t z = rnd() | (uint32_t)rr(4) << 30;
        const unsigned wild = rr(30) == 0, qsame = rr(3) == 0;
        /* one Q with texel coordinates past the affine rule's range: the
         * eight-lane S, T, Q rows */
        const unsigned qbig = qsame && rr(6) == 0;
        /* a sliver with extreme colours, fog and Z: the attributes run past
         * their ranges at the pixels its edges cover (the clamps) */
        const unsigned sliver = kind >= 3 && kind <= 5 && rr(5) == 0;
        /* vertices on pixel centres with colours, fog and Z at their ends:
         * a row along an edge whose attribute is 0 lands on either side of
         * 0 (the clamps at 0) */
        const unsigned snap = !sliver && rr(4) == 0;
        int px[4] = {0, 0, 0, 0}, py[4] = {0, 0, 0, 0};
        const float q0 = rr(3) ? 1.0f : 0.01f + (float)rr(400) / 100.0f;
        for (unsigned v = 0; v < nv; ++v) {
            float q = qsame ? q0 : rr(3) ? 1.0f : 0.01f + (float)rr(400) / 100.0f;
            float s = ((float)rr(4000) - 1000.0f) / 1000.0f * q, t = ((float)rr(4000) - 1000.0f) / 1000.0f * q;
            if (qbig) { s *= 2e6f; t *= 2e6f; }
            if (wild) {
                /* S, T, Q the divide's tests refuse or clamp */
                switch (rr(8)) {
                case 0: q = 0.0f; break;
                case 1: q = -1.0f; break;
                case 2: q = INFINITY; break;
                case 3: q = NAN; break;
                case 4: s = INFINITY; break;
                case 5: t = NAN; break;
                case 6: q = 1e-30f; break;
                default: s = 3e37f; t = -3e37f; q = 1e-6f; break;
                }
            }
            const uint64_t rgba = sliver || snap ? (rr(2) ? 255u : 0u) | (rr(2) ? 255u : 0u) << 8 | (rr(2) ? 255u : 0u) << 16
                                           | (uint64_t)(rr(2) ? 255u : 0u) << 24
                                         : rr(256) | (rr(256) << 8) | (rr(256) << 16) | ((uint64_t)rr(256) << 24);
            if (v == 0) rgba0 = rgba;
            uint64_t rgbav = rgba;
            for (unsigned ch = 0; ch < 4; ++ch)
                if (csame >> ch & 1)
                    rgbav = (rgbav & ~(0xFFull << (8 * ch))) | (rgba0 & (0xFFull << (8 * ch)));
            em_gs_write(G, EM_GS_RGBAQ, rgbav | ((uint64_t)f32w(q) << 32));
            if (tex) {
                if (fst) em_gs_write(G, EM_GS_UV, rr(1 << 14) | ((uint64_t)rr(1 << 14) << 16));
                else em_gs_write(G, EM_GS_ST, f32w(s) | ((uint64_t)f32w(t) << 32));
            }
            int x = (cx + (int)rr(2 * (uint32_t)span + 1) - span) * 16 + (int)rr(16);
            int y = (cy + (int)rr(2 * (uint32_t)span + 1) - span) * 16 + (int)rr(16);
            if (sliver && v == 1 && rr(4)) {
                /* mostly along a row: the sliver's pixels are runs */
                y = py[0] + (int)rr(33) - 16;
            }
            if (sliver && v >= 2) {
                /* near the line through the two vertices before, a few 1/16 pixels off it */
                const int t = (int)rr(17);
                x = px[v - 2] + (px[v - 1] - px[v - 2]) * t / 16 + (int)rr(9) - 4;
                y = py[v - 2] + (py[v - 1] - py[v - 2]) * t / 16 + (int)rr(9) - 4;
            }
            if (x < 0) x = 0;
            if (y < 0) y = 0;
            if (snap) { x &= ~15; y &= ~15; }
            px[v] = x; py[v] = y;
            const uint32_t zz = sliver || snap ? (rr(3) ? (rr(2) ? 0u : 0xFFFFFFFFu) : rnd())
                                       : rr(3) ? z : rr(4) ? rnd() : rr(2) ? 0u : 0xFFFFFFFFu;
            uint64_t fogv = sliver || snap ? (rr(2) ? 255u : 0u) : rr(256);
            if (v == 0) fog0 = fogv;
            if (csame >> 4 & 1) fogv = fog0;
            if (rr(2)) {
                em_gs_write(G, EM_GS_XYZF2, (uint64_t)(x & 0xFFFF) | ((uint64_t)(y & 0xFFFF) << 16) | ((uint64_t)(zz & 0xFFFFFF) << 32)
                            | (fogv << 56));
            } else {
                em_gs_write(G, EM_GS_FOG, fogv << 56);
                em_gs_write(G, EM_GS_XYZ2, (uint64_t)(x & 0xFFFF) | ((uint64_t)(y & 0xFFFF) << 16) | ((uint64_t)zz << 32));
            }
        }
        if (rr(4) == 0) em_gs_write(G, EM_GS_TEXFLUSH, 0);
        if (rr(5) == 0) upload(G, pool[rr(4)]);
        if (rr(8) == 0)         /* a CLUT load */
            em_gs_write(G, EM_GS_TEX0_1, (pool[rr(4)] & ~(0x3Full << 20)) | (uint64_t)(rr(2) ? EM_GS_PSMT8 : EM_GS_PSMT4) << 20
                        | pcbp[rr(4)] << 37 | (uint64_t)rr(32) << 56 | 1ull << 61);
    }
    em_gs_flush(G);
    memset(o, 0, sizeof *o);
    o->vec = em_gs_block_pixels() - blocks0;
    o->hash = fnv(mem, EM_GS_MEM_BYTES);
    o->prims = g[0].drawn_prims;
    o->refused = g[0].refused_prims;
    for (unsigned k = 0; k < bands; ++k) {
        o->pixels += g[k].drawn_pixels;
        o->loop_pixels += g[k].spc.pixels[0] + g[k].spc.pixels[1] + g[k].spc.pixels[2];
        o->checked += g[k].spc.checked;
        o->pix[0] += g[k].pix.samples; o->pix[1] += g[k].pix.samples_bil; o->pix[2] += g[k].pix.zfail;
        o->pix[3] += g[k].pix.zfail_tex; o->pix[4] += g[k].pix.zfail_bil; o->pix[5] += g[k].pix.datefail_tex;
        g[k].tee = NULL;
        em_gs_release(&g[k]);
    }
    free(g);
}

static int same(const Out *a, const Out *b)
{
    return a->hash == b->hash && a->prims == b->prims && a->pixels == b->pixels && a->refused == b->refused
        && a->loop_pixels == b->loop_pixels && memcmp(a->pix, b->pix, sizeof a->pix) == 0;
}

int main(int argc, char **argv)
{
    const char *full = getenv("EM_TEST_FULL");
    const int batches = argc > 1 ? atoi(argv[1]) : full && full[0] == '1' ? 600 : 12;
    uint8_t *init = malloc(EM_GS_MEM_BYTES), *mem = malloc(EM_GS_MEM_BYTES);
    if (!init || !mem) return 2;
    rs = 12345;
    for (size_t i = 0; i < EM_GS_MEM_BYTES; ++i) init[i] = (uint8_t)rnd();
    uint64_t prims = 0, pixels = 0, loop_pixels = 0, vec = 0, checked = 0;
    int bad = 0;
    for (int b = 0; b < batches && !bad; ++b) {
        static const unsigned bandset[3] = {1, 3, 8};
        for (int k = 0; k < 3 && !bad; ++k) {
            Out o[3];
            for (int mode = 0; mode < 3; ++mode) {
                memcpy(mem, init, EM_GS_MEM_BYTES);
                batch(mem, bandset[k], 0xC0FFEEull * (uint64_t)(b + 1) + 7, b % 8 == 7 ? 400 : 60, mode, &o[mode]);
            }
            if (!same(&o[0], &o[1]) || !same(&o[0], &o[2])) {
                printf("FAIL batch %d bands %u: scalar hash %016llx pixels %llu; blocks %016llx %llu; checked blocks %016llx %llu\n",
                       b, bandset[k], (unsigned long long)o[0].hash, (unsigned long long)o[0].pixels,
                       (unsigned long long)o[1].hash, (unsigned long long)o[1].pixels, (unsigned long long)o[2].hash,
                       (unsigned long long)o[2].pixels);
                bad = 1;
            }
            if (o[0].vec != 0) {
                printf("FAIL batch %d: the scalar run drew %llu pixels in blocks\n", b, (unsigned long long)o[0].vec);
                bad = 1;
            }
            if (k == 0) { prims += o[1].prims; pixels += o[1].pixels; }
            loop_pixels += o[1].loop_pixels; vec += o[1].vec; checked += o[2].checked;
        }
    }
    free(init);
    free(mem);
    if (bad) return 1;
#if EM_GS_SIMD
    /* the blocks must have drawn most of the loops' pixels */
    if (vec * 2 < loop_pixels || vec == 0) {
        printf("FAIL: the blocks drew %llu of the loops' %llu pixels\n", (unsigned long long)vec, (unsigned long long)loop_pixels);
        return 1;
    }
#endif
    printf("PASS gs_simd_test: %d batches at 1, 3 and 8 bands, scalar = blocks = checked blocks: %llu primitives, %llu pixels "
           "at one band; the loops drew %llu pixels over all bands, %llu of them in blocks (%s); %llu primitives checked "
           "against the generic path\n", batches, (unsigned long long)prims, (unsigned long long)pixels,
           (unsigned long long)loop_pixels, (unsigned long long)vec,
#if !EM_GS_SIMD
           "no vector layer on this host",
#elif EM_GS_SIMD_NATIVE
           "native forms",
#else
           "generic forms",
#endif
           (unsigned long long)checked);
    return 0;
}
