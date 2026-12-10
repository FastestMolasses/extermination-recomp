/* Exercise the production EMOT parser without selecting a live later area. */
#include "game/em_world_textures_live.c"

static Texture checked[EM_GFX_OBJECT_TEX_MAX];
static uint8_t *checked_storage;
static unsigned checked_count;

void level_texture_catalog_free(void)
{
    free(checked_storage);
    checked_storage = NULL;
    checked_count = 0;
    memset(checked, 0, sizeof checked);
}

int level_texture_catalog_load(const char *path)
{
    level_texture_catalog_free();
    S.failed = 0;
    int rc = catalog(path, &checked_storage, checked, &checked_count);
    if (rc) level_texture_catalog_free();
    return rc;
}

unsigned level_texture_catalog_count(void) { return checked_count; }
const Texture *level_texture_catalog_entry(unsigned index)
{ return index < checked_count ? &checked[index] : NULL; }

/* The catalog files the game opens for (area, sub) and the player's packet
 * (mode, costume), through the production rules (player_packet's
 * normalization, supported(), catalog_paths): 0 when there is no catalog,
 * else the count, the paths in out separated by a newline. */
unsigned level_texture_catalog_paths(unsigned area, unsigned sub, unsigned mode, unsigned costume, char *out,
                                     unsigned n)
{
    S.area = area;
    S.subarea = sub;
    S.mode = S.costume = 99u;
    S.failed = 1;                       /* quiet: a combination with no catalog is an answer here */
    (void)em_world_textures_live_player_packet(mode, costume);
    S.failed = 0;
    if (!supported()) return 0;
    char mid[96];
    const char *paths[2];
    const unsigned files = catalog_paths(mid, paths);
    snprintf(out, n, "%s\n%s", paths[0], files > 1u ? paths[1] : "");
    return files;
}

/* Both catalogs through the production parser: the same entries in the same
 * order, the same texels. The texel bytes compared, -1 when they differ, -2
 * when either is refused. */
static Texture side_a[EM_GFX_OBJECT_TEX_MAX], side_b[EM_GFX_OBJECT_TEX_MAX];
long long level_texture_catalog_compare(const char *a, const char *b)
{
    uint8_t *sa = NULL, *sb = NULL;
    unsigned na = 0, nb = 0;
    S.failed = 0;
    int ra = catalog(a, &sa, side_a, &na);
    S.failed = 0;
    int rb = catalog(b, &sb, side_b, &nb);
    long long r = 0;
    if (ra || rb) r = -2;
    else if (na != nb) r = -1;
    for (unsigned i = 0; r >= 0 && i < na; ++i) {
        const Texture *x = &side_a[i], *y = &side_b[i];
        if (x->tex0 != y->tex0 || x->width != y->width || x->height != y->height ||
            memcmp(x->pixels, y->pixels, 4u * (size_t)x->width * x->height))
            r = -1;
        else
            r += 4ll * x->width * x->height;
    }
    free(sa);
    free(sb);
    S.failed = 0;
    return r;
}
