#include "game/em_world_textures_live.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "em_file_map.h"

#define CLD_MASK (~(UINT64_C(7) << 61))
#define FILE_MAX (64u * 1024u * 1024u)

typedef struct {
    uint64_t tex0;
    uint32_t width, height;
    const uint8_t *pixels;
} Texture;

static struct {
    unsigned area, subarea;
    unsigned mode, costume;   /* 00200890's D_00810707 / D_00810C60: the player's texture packet */
    EmGfx *ready;
    int failed;
} S = {11u, 0u, 0u, 0u, NULL, 0};

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int supported(void)
{
    /* The player's other texture packets (00200890 slots 9..0xC) have
     * catalogs for AREA00 / 01 / 02 / 04 / 06 / 13 / 22 (every recorded sub, tools/
     * export_player_texture_variants.py), and AREA11 sub 0 (tools/
     * export_area11_player_variants.py: the guided run's cable from AREA17
     * arrives with costume 2). */
    if ((S.mode || S.costume) && !(((S.area == 11u && S.subarea == 0u) || S.area == 0x16u || S.area == 6u || S.area == 0x0Du || S.area == 1u ||
                                    S.area == 4u || S.area == 0u || S.area == 2u || S.area == 0x0Fu ||
                                    S.area == 3u || S.area == 0x13u || S.area == 8u || S.area == 7u ||
                                    S.area == 0x0Eu || S.area == 0x11u || S.area == 0x10u || S.area == 0x14u ||
                                    S.area == 0x15u || S.area == 0x12u) && S.mode <= 2u &&
                                   S.costume <= 2u))
        return 0;
    if ((S.area == 8u || S.area == 7u) && (S.subarea == 2u || S.subarea == 3u)) return 1;
    return ((S.area == 0u || S.area == 2u || S.area == 0x0Fu || S.area == 4u || S.area == 0x13u) && S.subarea <= 1u) ||
           (S.area == 0u && S.subarea == 2u) || (S.area == 6u && S.subarea == 1u) || (S.area == 1u && S.subarea == 1u) || (S.area == 0x0Eu && S.subarea == 0u) || (S.area == 0x11u && S.subarea == 0u) || (S.area == 0x12u && S.subarea == 0u) ||
           (S.area == 2u && S.subarea == 2u) || (S.area == 0x10u && S.subarea <= 1u) ||
           ((S.area == 0x14u || S.area == 0x15u) && S.subarea == 0u) ||
           (S.area == 3u && S.subarea <= 2u) ||
           (S.subarea == 0u && (S.area == 11u || S.area == 1u || S.area == 4u || S.area == 0x16u || S.area == 6u ||
                                S.area == 0x0Du || S.area == 3u || S.area == 8u || S.area == 7u));
}

static int fail(const char *what, const char *path)
{
    if (!S.failed)
        fprintf(stderr, "world textures: AREA%02u/%u: %s%s%s\n", S.area, S.subarea,
                what, path ? ": " : "", path ? path : "");
    S.failed = 1;
    return -1;
}

int em_world_textures_live_player_packet(unsigned mode, unsigned costume)
{
    /* Every mode above 1 uploads slot 9 whatever the costume (00200890):
     * one catalog, (2, 0). */
    if (mode >= 2u) {
        mode = 2u;
        costume = 0u;
    }
    /* Below mode 2, 00200890 (byte-matched) tests D_00810C60 against 2 and
     * 1 only: any other value sends the costume-0 packet of the mode
     * (D_0028A4B0 / D_0028A4C0), so it uses the costume-0 catalog. (The
     * writers 001AF2C0 / 001B07C0 / 00214570 store only 0, 1 and 2.) */
    if (costume != 1u && costume != 2u) costume = 0u;
    if (mode == S.mode && costume == S.costume) return S.failed ? -1 : 0;
    S.mode = mode;
    S.costume = costume;
    S.ready = NULL;           /* the next frame uploads the catalog with the new packet */
    if (!supported()) {
        char what[96];
        snprintf(what, sizeof what, "no catalog for the player's texture packet (mode %u, costume %u)", mode,
                 costume);
        return fail(what, NULL);
    }
    return 0;
}

int em_world_textures_live_bind(unsigned area, unsigned subarea)
{
    S.area = area;
    S.subarea = subarea;
    S.ready = NULL;
    S.failed = 0;
    return supported() ? 0 : fail("no verified catalog for this delivery", NULL);
}

/* The shared texture store (tools/emot_store.py, docs/PERFORMANCE.md P36):
 * a version-2 catalog is an index whose texels are in the store it names,
 * mapped once and kept for the run (the pages a run never draws from are
 * never read). A version-1 catalog holds its texels itself. Both give the
 * same entries: an index entry is the version-1 entry (TEX0, width,
 * height, the version-1 offset) and its texels' offset in the store. */
#define STORE_MAX 4u
static struct {
    char path[256];
    EmFileMap map;
} stores[STORE_MAX];
static unsigned store_count;

/* "a/b/../c" -> "a/c", so one store is mapped once whichever catalog names it */
static void normalize(char *path)
{
    for (char *up; (up = strstr(path, "/../"));) {
        char *prev = up;
        while (prev > path && prev[-1] != '/') prev--;
        if (up - prev == 2 && prev[0] == '.' && prev[1] == '.') break;
        memmove(prev, up + 4, strlen(up + 4) + 1);
    }
}

static const EmFileMap *store_open(const char *index_path, const uint8_t *head)
{
    char rel[33], path[256];
    memcpy(rel, head + 0x20, 32);
    rel[32] = 0;
    const char *slash = strrchr(index_path, '/');
    const int dir = slash ? (int)(slash - index_path + 1) : 0;
    if (!rel[0] || (size_t)snprintf(path, sizeof path, "%.*s%s", dir, index_path, rel) >= sizeof path) return NULL;
    normalize(path);
    unsigned i;
    for (i = 0; i < store_count; ++i)
        if (!strcmp(stores[i].path, path)) break;
    if (i == store_count) {
        if (store_count == STORE_MAX || em_file_map_open(&stores[i].map, path) != 0) return NULL;
        const EmFileMap *m = &stores[i].map;
        if (m->size < 0x20 || memcmp(m->data, "EMTS", 4) || rd32(m->data + 4) != 1u || rd32(m->data + 12) ||
            (uint64_t)rd32(m->data + 16) + ((uint64_t)rd32(m->data + 20) << 32) + 0x20u != m->size) {
            em_file_map_close(&stores[i].map);
            return NULL;
        }
        memcpy(stores[i].path, path, strlen(path) + 1);
        store_count++;
    }
    /* the index was made with this store (its id: the texels' SHA-256, first 8 bytes) */
    return memcmp(head + 0x18, stores[i].map.data + 0x18, 8) ? NULL : &stores[i].map;
}

/* Parse all inputs before touching the GPU registry. Aliases between the
 * object/page catalogs must name identical pixels; CLD is an upload flag,
 * not part of the backend's texture key. The backend copies each buffer. */
static int catalog(const char *path, uint8_t **storage, Texture *textures, unsigned *count)
{
    FILE *f = fopen(path, "rb");
    if (!f) return fail("missing catalog", path);
    long size = -1;
    if (fseek(f, 0, SEEK_END) == 0) size = ftell(f);
    if (size < 16 || size > FILE_MAX || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return fail("invalid catalog size", path);
    }
    uint8_t *data = malloc((size_t)size);
    *storage = data;
    const int read_ok = data && fread(data, 1, (size_t)size, f) == (size_t)size;
    fclose(f);
    if (!read_ok) return fail("cannot read catalog", path);
    const uint32_t version = rd32(data + 4);
    if (memcmp(data, "EMOT", 4) || (version != 1u && version != 2u) || rd32(data + 12))
        return fail("invalid catalog header", path);
    const uint32_t n = rd32(data + 8);
    const uint64_t table_end = 16u + 24u * (uint64_t)n;
    /* the version-1 file's size: the file, or the index's record of it */
    uint64_t v1_size = (uint64_t)size;
    const uint8_t *table = data + 16u, *texels = data;
    uint64_t texels_size = (uint64_t)size, stride = 24u;
    if (version == 2u) {
        const EmFileMap *store;
        v1_size = size >= 0x40 ? rd32(data + 16) : 0u;
        if (size < 0x40 || rd32(data + 20) || (uint64_t)size != 0x40u + 32u * (uint64_t)n || v1_size < 16u ||
            v1_size > FILE_MAX)
            return fail("invalid catalog index", path);
        if (!(store = store_open(path, data)))
            return fail("missing or mismatched texture store", path);
        table = data + 0x40u;
        texels = store->data;
        texels_size = store->size;
        stride = 32u;
    }
    if (n > EM_GFX_OBJECT_TEX_MAX)
        return fail("catalog exceeds device texture capacity", path);
    if (!n || table_end > v1_size)
        return fail("invalid catalog table", path);
    for (uint32_t i = 0; i < n; ++i) {
        const uint8_t *e = table + stride * i;
        const uint64_t key = ((uint64_t)rd32(e) | (uint64_t)rd32(e + 4) << 32) & CLD_MASK;
        const uint32_t w = rd32(e + 8), h = rd32(e + 12), at = rd32(e + 16);
        const uint32_t tw = (uint32_t)(key >> 26) & 15u, th = (uint32_t)(key >> 30) & 15u;
        const uint64_t bytes = 4u * (uint64_t)w * h;
        if (tw > 10u || th > 10u || w != (1u << tw) || h != (1u << th) || rd32(e + 20) ||
            at < table_end || at > v1_size || bytes > v1_size - at)
            return fail("invalid catalog texture", path);
        /* where the texels are: the version-1 offset, or the store's */
        const uint64_t from = version == 2u ? (uint64_t)rd32(e + 24) | (uint64_t)rd32(e + 28) << 32 : at;
        if (from < (version == 2u ? 0x20u : table_end) || from > texels_size || bytes > texels_size - from)
            return fail("invalid catalog texture", path);
        unsigned j;
        for (j = 0; j < *count; ++j) {
            const Texture *t = &textures[j];
            if (t->tex0 != key) continue;
            if (t->width != w || t->height != h || memcmp(t->pixels, texels + from, (size_t)bytes))
                return fail("conflicting TEX0 pixels", path);
            break;
        }
        if (j != *count) continue;
        if (*count == EM_GFX_OBJECT_TEX_MAX) return fail("too many texture keys", path);
        textures[(*count)++] = (Texture){key, w, h, texels + from};
    }
    return 0;
}

/* The catalog files of the bound delivery and player packet (1 or 2; mid
 * holds a built path). */
static unsigned catalog_paths(char mid[96], const char *paths[2])
{
    paths[0] = "assets/scene_snow/object_textures.emot";
    paths[1] = "assets/scene_snow/page_textures.emot";
    const unsigned files = S.area == 11u ? 2u : 1u;
    if (S.area == 1u) paths[0] = "assets/area01_world_textures.emot";
    if (S.area == 0u)
        paths[0] = S.subarea == 0u ? "assets/area00_sub0_world_textures.emot"
                                   : "assets/area00_sub1_world_textures.emot";
    if (S.area == 2u)   /* tools/export_area02_world_textures.py */
        paths[0] = S.subarea == 0u ? "assets/area02_sub0_world_textures.emot"
                                   : "assets/area02_sub1_world_textures.emot";
    if (S.area == 4u)   /* tools/export_area04_world_textures.py (sub 0 only) */
        paths[0] = "assets/area04_sub0_world_textures.emot";
    /* tools/export_level_world_textures.py --profile 22 / 06 / 13 (mode 0,
     * costume 0: the recorded deliveries) */
    if (S.area == 0x16u || S.area == 6u || S.area == 0x0Du || S.area == 0x0Fu || S.area == 3u || S.area == 8u ||
        S.area == 7u || (S.area == 4u && S.subarea == 1u) || (S.area == 0u && S.subarea == 2u) ||
        (S.area == 1u && S.subarea == 1u) || (S.area == 2u && S.subarea == 2u) || S.area == 0x0Eu || S.area == 0x11u ||
        S.area == 0x10u || S.area == 0x14u || S.area == 0x15u || S.area == 0x12u || ((S.mode || S.costume) && S.area != 11u)) {
        snprintf(mid, 96, "assets/levels/%02u/sub%u/world_textures_mode%u_costume%u.emot", S.area, S.subarea,
                 S.mode, S.costume);
        paths[0] = mid;
    }
    /* tools/export_level_world_textures.py --profile 19 / 19s1 (AREA19) */
    if (S.area == 0x13u) {
        snprintf(mid, 96, "assets/levels/%s/world_textures_mode%u_costume%u.emot",
                 S.subarea ? "19s1/sub1" : "19/sub0", S.mode, S.costume);
        paths[0] = mid;
    }
    /* tools/export_area11_player_variants.py: AREA11's object catalog
     * for the other player packets (the page catalog serves every pair) */
    if (S.area == 11u && (S.mode || S.costume)) {
        snprintf(mid, 96, "assets/scene_snow/object_textures_mode%u_costume%u.emot", S.mode, S.costume);
        paths[0] = mid;
    }
    return files;
}

int em_world_textures_live_ensure(EmGfx *gfx)
{
    if (!gfx || S.failed) return -1;
    if (S.ready == gfx) return 0;
    if (!supported()) return fail("no verified catalog for this delivery", NULL);
    char mid[96];
    const char *paths[2];
    const unsigned files = catalog_paths(mid, paths);
    Texture textures[EM_GFX_OBJECT_TEX_MAX];
    uint8_t *storage[2] = {NULL, NULL};
    unsigned count = 0;
    int rc = 0;
    for (unsigned i = 0; i < files && rc == 0; ++i)
        rc = catalog(paths[i], &storage[i], textures, &count);
    if (rc == 0) {
        rc = em_gfx_world_textures_reset(gfx);
        for (unsigned i = 0; i < count && rc == 0; ++i) {
            const Texture *t = &textures[i];
            rc = em_gfx_gs_texture(gfx, t->tex0, t->pixels, t->width, t->height);
        }
        if (rc != 0) {
            /* A failed upload must not leave a usable partial catalog. */
            (void)em_gfx_world_textures_reset(gfx);
            rc = fail("device rejected catalog", NULL);
        }
    }
    for (unsigned i = 0; i < files; ++i) free(storage[i]);
    if (rc == 0) S.ready = gfx;
    return rc;
}
