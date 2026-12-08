/* em_title_gs.c - see em_title_gs.h. */
#include "game/em_title_gs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "em_gfx.h"
#include "game/em_gs_texture.h"
#include "game/em_status_gs_page.h"

static struct {
    int tried, loaded, ready;
    uint8_t *file;
    size_t size;
} T;

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* The runs of `module` in the file (from its run count on), or NULL. */
static const uint8_t *module_runs(unsigned module, size_t *size)
{
    if (!T.loaded) return NULL;
    const uint8_t *p = T.file + 12, *end = T.file + T.size;
    const uint32_t modules = rd32(T.file + 8);
    for (uint32_t m = 0; m < modules; ++m) {
        if (end - p < 8) return NULL;
        const uint32_t id = rd32(p), runs = rd32(p + 4);
        const uint8_t *start = p + 4;
        p += 8;
        for (uint32_t r = 0; r < runs; ++r) {
            if (end - p < 8) return NULL;
            const uint32_t count = rd32(p + 4);
            if ((size_t)(end - p - 8) / 256u < count) return NULL;
            p += 8 + (size_t)count * 256u;
        }
        if (id == module) {
            *size = (size_t)(p - start);
            return start;
        }
    }
    return NULL;
}

int em_title_gs_load(const char *path)
{
    if (T.loaded) return 0;
    if (T.tried) return -1;
    T.tried = 1;
    FILE *f = path ? fopen(path, "rb") : NULL;
    long n = -1;
    if (f && fseek(f, 0, SEEK_END) == 0) n = ftell(f);
    uint8_t *buf = n >= 12 && fseek(f, 0, SEEK_SET) == 0 ? malloc((size_t)n) : NULL;
    const int ok = buf && fread(buf, 1, (size_t)n, f) == (size_t)n && memcmp(buf, "EMSB", 4) == 0 &&
                   rd32(buf + 4) == 1;
    if (f) fclose(f);
    if (!ok) {
        free(buf);
        fprintf(stderr, "startup: %s is missing or malformed (re-export the startup screens: the decomp's "
                        "tools/export_startup.py, or make assets): the title is drawn by the overlay\n",
                path ? path : "(null)");
        return -1;
    }
    T.file = buf;
    T.size = (size_t)n;
    T.loaded = 1;
    size_t size = 0;
    if (!module_runs(1, &size)) {
        fprintf(stderr, "startup: %s holds no module 1 (the title's textures)\n", path);
        em_title_gs_free();
        T.tried = 1;
        return -1;
    }
    return 0;
}

int em_title_gs_module(struct EmGfx *gfx, unsigned module)
{
    if (!gfx || !em_gfx_gs_world_enabled(gfx)) return 0;
    if (em_title_gs_load(EM_TITLE_GS_MODULES_PATH) < 0) return 0;
    size_t size = 0;
    const uint8_t *runs = module_runs(module, &size);
    if (!runs) return 0;
    uint8_t *chain = NULL;
    size_t bytes = 0;
    if (!em_gs_texture_runs_chain(runs, size, &chain, &bytes)) {
        fprintf(stderr, "startup: screen module %02X's GS blocks are malformed\n", module);
        return -1;
    }
    const int rc = em_gfx_gs_upload(gfx, chain, bytes);
    free(chain);
    if (rc < 0) {
        fprintf(stderr, "startup: the GS model refused screen module %02X's upload: %s\n", module,
                em_gfx_gs_world_fault(gfx) ? em_gfx_gs_world_fault(gfx) : "?");
        return -1;
    }
    if (module == 1) T.ready = 1;
    return 1;
}

int em_title_gs_ready(void)
{
    return T.ready;
}

/* 001AC7F0's TEX0 words (the decomp's src/func_001AC7F0.c): 001ABF90's
 * top left, top right, bottom left, bottom right, then per cursor value the
 * NEW GAME, LOAD GAME and OPTION sprites (the selected one's own TEX0). */
static const uint64_t k_background[4] = {0x2005F00621322A00ull, 0x2005F08621322A40ull, 0x2005F20621322C00ull,
                                         0x2005F28621322C40ull};
static const uint64_t k_menu[3][3] = {
    {0x2005F425E1422E40ull, 0x2005F405E1422E80ull, 0x2005F405E1422F00ull},
    {0x2005F405E1422E00ull, 0x2005F485E1422EC0ull, 0x2005F405E1422F00ull},
    {0x2005F405E1422E00ull, 0x2005F405E1422E80ull, 0x2005F4A5E1422F40ull},
};

int em_title_gs_001AC7F0(unsigned cursor)
{
    if (cursor > 2u) {
        fprintf(stderr, "startup: 001AC7F0 with the cursor byte %u: the original has no textures for it\n", cursor);
        return 0;
    }
    const uint32_t rgba = 0x80808080u;
    /* 001ABF90(top left, top right, bottom left, bottom right) */
    int ok = em_sgp_00207D00(1, 0) && em_sgp_00207E40(1, 0x7000, 0x8100, 256, 256, rgba, k_background[2]) &&
             em_sgp_00207E40(1, 0x8000, 0x8100, 256, 256, rgba, k_background[3]) &&
             em_sgp_00207E40(1, 0x7000, 0x7900, 256, 256, rgba, k_background[0]) &&
             em_sgp_00207E40(1, 0x8000, 0x7900, 256, 256, rgba, k_background[1]);
    ok = ok && em_sgp_00207D00(1, 0) && em_sgp_00207E40(1, 0x77F0, 0x8120, 256, 128, rgba, k_menu[cursor][0]) &&
         em_sgp_00207E40(1, 0x77F0, 0x8230, 256, 128, rgba, k_menu[cursor][1]) &&
         em_sgp_00207E40(1, 0x77F0, 0x8320, 256, 128, rgba, k_menu[cursor][2]);
    if (!ok) fprintf(stderr, "startup: 001AC7F0's packets were refused: %s\n", em_sgp_fault() ? em_sgp_fault() : "?");
    return ok;
}

void em_title_gs_free(void)
{
    free(T.file);
    memset(&T, 0, sizeof T);
}
