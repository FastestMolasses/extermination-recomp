/* startup_screens: the logo and title screens (the decomp's tools/export_startup.py).
 *
 * Replays each screen module's first PSMCT32 image transfer into a 4 MB GS local memory, then
 * samples the textures 001AB9D0/001ABC60/001ABE10/001AC7F0 draw through 001ABF90/00207E40 (TEX0
 * values below) and composes the 512x448 screens in 001ABF90's order. */
#include "../ab.h"
#include "../ab_gs.h"

#include <string.h>

#define W 512
#define H 448
#define LOCAL (4u * 1024 * 1024)

static const struct { int module; uint64_t tex0[4]; } LOGOS[3] = {
    { 40, { 0x2005C40621322A00ull, 0x2005C48621322A40ull, 0x2005C60621322C00ull, 0x2005C68621322C40ull } },
    { 41, { 0x2006040621422E00ull, 0x2006042621422E40ull, 0x2006048621422F00ull, 0x2006048621422F40ull } },
    { 41, { 0x2006000621322A00ull, 0x2006008621322A40ull, 0x2006020621322C00ull, 0x2006028621322C40ull } },
};
static const uint64_t TITLE[4] = { 0x2005F00621322A00ull, 0x2005F08621322A40ull, 0x2005F20621322C00ull, 0x2005F28621322C40ull };
static const uint64_t MENU[3][3] = {
    { 0x2005F425E1422E40ull, 0x2005F405E1422E80ull, 0x2005F405E1422F00ull },
    { 0x2005F405E1422E00ull, 0x2005F485E1422EC0ull, 0x2005F405E1422F00ull },
    { 0x2005F405E1422E00ull, 0x2005F405E1422E80ull, 0x2005F4A5E1422F40ull },
};

typedef struct { uint8_t *local; uint8_t *covered; size_t written; } module_t;   /* covered: per 256-byte block */
typedef struct { int w, h; uint8_t *rgba; } tex_t;

static int reg_get(ab_view d, uint64_t key, uint64_t *val)
{
    int found = 0;
    for (size_t i = 16; i < 112; i += 16)
        if (ab_rd_u64(d.p + i + 8) == key) {
            *val = ab_rd_u64(d.p + i);
            found = 1;   /* later writes win, as the Python dict does */
        }
    return found;
}

static module_t upload_module(ab_ctx *c, ab_view d, const char *name)
{
    if (d.n < 128)
        ab_fail(c, "%s: truncated screen module", name);
    uint64_t bb, pos, dir;
    if (!reg_get(d, 0x50, &bb) || !reg_get(d, 0x51, &pos) || !reg_get(d, 0x53, &dir) || dir != 0)
        ab_fail(c, "%s: missing host-to-local image registers", name);
    if (((bb >> 56) & 63) || pos)
        ab_fail(c, "%s: expected PSMCT32 transfer at (0,0)", name);
    int w, h;
    if (!ab_gs_first_trxreg(d.p, d.n, 0, &w, &h))
        ab_fail(c, "%s: missing TRXREG", name);
    uint32_t base = (uint32_t)((bb >> 32) & 16383) * 256;
    int ppr = (int)((bb >> 48) & 63);
    if (!(w > 0 && w <= 1024) || !(h > 0 && h <= 1024) || !ppr)
        ab_fail(c, "%s: invalid transfer geometry", name);
    long start = ab_gs_find_image_block(d.p, d.n, (size_t)w * h * 4, 0);
    if (start < 0)
        ab_fail(c, "%s: missing or truncated IMAGE payload", name);
    module_t m = { ab_alloc(c, LOCAL), ab_alloc(c, LOCAL / 256), (size_t)w * h * 4 };
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint32_t dst = base + ab_gs_psmct32_word(x, y, ppr) * 4;
            if (dst + 4 > LOCAL)
                ab_fail(c, "%s: transfer exceeds local memory", name);
            memcpy(m.local + dst, d.p + start + ((size_t)y * w + x) * 4, 4);
            m.covered[dst / 256] = 1;
        }
    return m;
}

/* export_startup.write_screen_modules: the GS blocks each module's upload writes (EMSB v1, for the
 * port's GS model): "EMSB", version 1, module count; per module its id and run count, per run its
 * first block and block count, then the blocks' bytes. An upload that writes part of a block is
 * refused. */
static void write_screen_modules(ab_ctx *c, const module_t *mods, const int *numbers, int count)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMSB", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, (uint32_t)count);
    for (int i = 0; i < count; i++) {
        const module_t *m = &mods[numbers[i]];
        uint32_t blocks = 0, runs = 0;
        for (uint32_t k = 0; k < LOCAL / 256; k++)
            if (m->covered[k]) {
                blocks++;
                if (k == 0 || !m->covered[k - 1]) runs++;
            }
        if (m->written != (size_t)blocks * 256)
            ab_fail(c, "module %d: the upload writes part of a block", numbers[i]);
        ab_put_u32(&b, (uint32_t)numbers[i]);
        ab_put_u32(&b, runs);
        for (uint32_t k = 0; k < LOCAL / 256; k++) {
            if (!m->covered[k] || (k && m->covered[k - 1])) continue;
            uint32_t n = 0;
            while (k + n < LOCAL / 256 && m->covered[k + n]) n++;
            ab_put_u32(&b, k);
            ab_put_u32(&b, n);
            ab_put(&b, m->local + (size_t)k * 256, (size_t)n * 256);
        }
    }
    ab_write_buf(c, "startup/screen_modules.emsb", &b);
}

static uint32_t palette_address(uint32_t cbp, int index, int psm)
{
    if (psm == 0x13)
        index = (index & ~24) | ((index & 8) << 1) | ((index & 16) >> 1);
    int x = psm == 0x13 ? index % 16 : index % 8, y = psm == 0x13 ? index / 16 : index / 8;
    return cbp * 256 + ab_gs_psmct32_word(x, y, 1) * 4;
}

static tex_t texture(ab_ctx *c, const module_t *m, uint64_t tex0)
{
    uint32_t base = (uint32_t)(tex0 & 16383), bw = (uint32_t)((tex0 >> 14) & 63);
    int psm = (int)((tex0 >> 20) & 63);
    uint32_t cbp = (uint32_t)((tex0 >> 37) & 16383);
    int w = 1 << ((tex0 >> 26) & 15), h = 1 << ((tex0 >> 30) & 15);
    if ((psm != 0x13 && psm != 0x14) || ((tex0 >> 51) & 0x3ff))
        ab_fail(c, "unsupported texture/palette format 0x%llx", (unsigned long long)tex0);
    if (!bw || w > 1024 || h > 1024)
        ab_fail(c, "invalid texture geometry");
    tex_t t = { w, h, ab_alloc(c, (size_t)w * h * 4) };
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int index;
            if (psm == 0x13) {
                uint32_t at = base * 256 + ab_gs_psmt8_byte(x, y, (int)(bw / 2));
                if (at >= LOCAL || !m->covered[at / 256])
                    ab_fail(c, "texture reads outside module upload: 0x%x", at);
                index = m->local[at];
            } else {
                uint32_t nib = base * 512 + ab_gs_psmt4_nibble(x, y, (int)(bw / 2));
                uint32_t at = nib / 2;
                if (at >= LOCAL || !m->covered[at / 256])
                    ab_fail(c, "texture reads outside module upload: 0x%x", at);
                index = (m->local[at] >> (4 * (nib & 1))) & 15;
            }
            uint32_t at = palette_address(cbp, index, psm);
            if (at >= LOCAL || !m->covered[at / 256])
                ab_fail(c, "palette reads outside module upload: 0x%x", at);
            uint8_t *dst = t.rgba + ((size_t)y * w + x) * 4;
            dst[0] = m->local[at];
            dst[1] = m->local[at + 1];
            dst[2] = m->local[at + 2];
            int a = m->local[at + 3] * 2;
            dst[3] = (uint8_t)(a > 255 ? 255 : a);
        }
    return t;
}

static void sprite(ab_ctx *c, uint8_t *canvas, tex_t t, int x, int y, int w, int h)
{
    if (t.w != w || t.h != h)
        ab_fail(c, "unexpected scaled startup sprite");
    for (int dy = y > 0 ? y : 0; dy < (y + h < H ? y + h : H); dy++)
        for (int dx = x > 0 ? x : 0; dx < (x + w < W ? x + w : W); dx++) {
            const uint8_t *src = t.rgba + ((size_t)(h - 1 - (dy - y)) * w + (dx - x)) * 4;
            uint8_t *dst = canvas + ((size_t)dy * W + dx) * 4;
            int alpha = (src[3] + 1) / 2;
            for (int k = 0; k < 3; k++) {
                int v = dst[k] + (((src[k] - dst[k]) * alpha) >> 7);
                dst[k] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
            }
        }
}

static uint8_t *compose(ab_ctx *c, const module_t *m, const uint64_t bg[4], int cursor)
{
    uint8_t *canvas = ab_alloc(c, (size_t)W * H * 4);
    for (size_t i = 0; i < (size_t)W * H; i++)
        canvas[i * 4 + 3] = 0xFF;
    static const int order[4] = { 2, 3, 0, 1 };
    for (int i = 0; i < 4; i++) {
        int k = order[i];
        sprite(c, canvas, texture(c, m, bg[k]), (k & 1) * 256, (k >> 1) * 256, 256, 256);
    }
    if (cursor >= 0) {
        static const int ys[3] = { 260, 294, 324 };
        for (int i = 0; i < 3; i++)
            sprite(c, canvas, texture(c, m, MENU[cursor][i]), 127, ys[i], 256, 128);
    }
    return canvas;
}

static void write_emui(ab_ctx *c, const char *name, const uint8_t *pixels)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMUI", 4);
    ab_put_u32(&b, 1); ab_put_u32(&b, W); ab_put_u32(&b, H); ab_put_u32(&b, 1);
    const unsigned hw[8] = { 0, 0, W, H, 0, 0, W, H };
    for (int i = 0; i < 8; i++)
        ab_put_u16(&b, hw[i]);
    ab_put(&b, pixels, (size_t)W * H * 4);
    ab_write_buf(c, ab_fmt(c, "startup/%s.emui", name), &b);
}

void step_startup_screens(ab_ctx *c)
{
    static const int numbers[3] = { 1, 40, 41 };
    module_t mods[42];
    ab_json *sources = ab_j_obj(c);
    for (int i = 0; i < 3; i++) {
        const char **names;
        char region[16];
        snprintf(region, sizeof region, "chunk%02d", numbers[i]);
        int n = ab_extract_region_files(c, region, &names);
        if (n != 1)
            ab_fail(c, "expected one section in %s; got %d", region, n);
        ab_view d = ab_extract(c, names[0]);
        mods[numbers[i]] = upload_module(c, d, names[0]);
        ab_json *src = ab_j_obj(c);
        ab_j_set(src, "path", ab_j_str(c, ab_fmt(c, "extract/%s", names[0])));
        ab_j_set(src, "sha256", ab_j_str(c, ab_sha256_hex(c, d.p, d.n)));
        ab_j_set(sources, ab_fmt(c, "%d", numbers[i]), src);
    }
    ab_json *screens = ab_j_arr(c);
    for (int i = 0; i < 3; i++) {
        char name[16];
        snprintf(name, sizeof name, "logo_%d", i);
        write_emui(c, name, compose(c, &mods[LOGOS[i].module], LOGOS[i].tex0, -1));
        ab_j_push(screens, ab_j_str(c, name));
    }
    for (int i = 0; i < 3; i++) {
        char name[16];
        snprintf(name, sizeof name, "title_%d", i);
        write_emui(c, name, compose(c, &mods[1], TITLE, i));
        ab_j_push(screens, ab_j_str(c, name));
    }
    /* the uploads themselves: the port's Original profile draws the title through its GS model */
    write_screen_modules(c, mods, numbers, 3);
    ab_json *man = ab_j_obj(c);
    ab_j_set(man, "sources", sources);
    ab_j_set(man, "screens", screens);
    ab_json *canvas = ab_j_arr(c);
    ab_j_push(canvas, ab_j_int(c, W));
    ab_j_push(canvas, ab_j_int(c, H));
    ab_j_set(man, "canvas", canvas);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, man, 2, 0);
    ab_put_u8(&b, '\n');
    ab_write_buf(c, "startup/manifest.json", &b);
}

/* game_over and ending_screens (tools/export_game_over.py, --module 0x27 / 0x37): the game-over
 * screen (001AD4E0's 001ABF90 arguments) and the two ending pictures (001AD740's sets). */
static const struct { int module; const char *name; uint64_t tex0[4]; } FINAL_SCREENS[3] = {
    { 0x27, "game_over", { 0x2005C00621322A00ull, 0x2005C08621322A40ull, 0x2005C20621322C00ull, 0x2005C28621322C40ull } },
    { 0x37, "ending_0", { 0x2006440621322E00ull, 0x2006448621322E40ull, 0x2006460621323000ull, 0x2006468621323040ull } },
    { 0x37, "ending_1", { 0x2006400621322A00ull, 0x2006408621322A40ull, 0x2006420621322C00ull, 0x2006428621322C40ull } },
};

/* export_game_over.upload_all: every PSMCT32 host-to-local transfer in the module, in order */
static module_t upload_all(ab_ctx *c, ab_view d, const char *name)
{
    module_t m = { ab_alloc(c, LOCAL), ab_alloc(c, LOCAL / 256), 0 };
    int transfers = 0;
    for (size_t at = 0; at + 16 < d.n; at += 16) {
        if (ab_rd_u64(d.p + at + 8) != 0x50)
            continue;
        uint64_t bb = ab_rd_u64(d.p + at);
        if ((bb >> 56) & 63)
            ab_fail(c, "%s: a transfer at 0x%zx is not PSMCT32", name, at);
        int w, h;
        if (!ab_gs_first_trxreg(d.p, d.n, at, &w, &h))
            ab_fail(c, "%s: the transfer at 0x%zx has no TRXREG", name, at);
        uint32_t base = (uint32_t)((bb >> 32) & 16383) * 256;
        int ppr = (int)((bb >> 48) & 63);
        long start = ab_gs_find_image_block(d.p, d.n, (size_t)w * h * 4, at);
        if (start < 0 || !ppr)
            ab_fail(c, "%s: the transfer at 0x%zx has no IMAGE payload", name, at);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                uint32_t dst = base + ab_gs_psmct32_word(x, y, ppr) * 4;
                if (dst + 4 > LOCAL)
                    ab_fail(c, "%s: transfer exceeds local memory", name);
                memcpy(m.local + dst, d.p + start + ((size_t)y * w + x) * 4, 4);
                m.covered[dst / 256] = 1;
            }
        transfers++;
    }
    if (!transfers)
        ab_fail(c, "%s: no image transfer", name);
    return m;
}

void step_final_screens(ab_ctx *c)
{
    int module = strcmp(ab_step_name(c), "ending_screens") ? 0x27 : 0x37;
    const char **names;
    char region[16];
    snprintf(region, sizeof region, "chunk%02d", module);
    int n = ab_extract_region_files(c, region, &names);
    if (n != 1)
        ab_fail(c, "expected one section in %s; got %d", region, n);
    ab_view d = ab_extract(c, names[0]);
    module_t m = module == 0x27 ? upload_module(c, d, names[0]) : upload_all(c, d, names[0]);
    for (int i = 0; i < 3; i++) {
        if (FINAL_SCREENS[i].module != module)
            continue;
        const uint8_t *pixels = compose(c, &m, FINAL_SCREENS[i].tex0, -1);
        ab_json *r = ab_j_obj(c);
        ab_j_set(r, "module", ab_j_int(c, module));
        /* the Python writes its own extract path; the decomp-relative form names the same file */
        ab_j_set(r, "source", ab_j_str(c, ab_fmt(c, "../extermination-decomp/extract/%s", names[0])));
        ab_j_set(r, "source_sha256", ab_j_str(c, ab_sha256_hex(c, d.p, d.n)));
        ab_json *t = ab_j_arr(c);
        for (int k = 0; k < 4; k++)
            ab_j_push(t, ab_j_str(c, ab_fmt(c, "0x%llx", (unsigned long long)FINAL_SCREENS[i].tex0[k])));
        ab_j_set(r, "tex0", t);
        ab_json *cv = ab_j_arr(c);
        ab_j_push(cv, ab_j_int(c, W));
        ab_j_push(cv, ab_j_int(c, H));
        ab_j_set(r, "canvas", cv);
        ab_j_set(r, "pixels_sha256", ab_j_str(c, ab_sha256_hex(c, pixels, (size_t)W * H * 4)));
        write_emui(c, FINAL_SCREENS[i].name, pixels);
        ab_buf b;
        ab_buf_init(&b, c);
        ab_json_dump(&b, r, 2, 0);
        ab_put_u8(&b, '\n');
        ab_write_buf(c, ab_fmt(c, "startup/%s.json", FINAL_SCREENS[i].name), &b);
    }
}
