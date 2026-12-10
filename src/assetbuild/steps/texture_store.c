/* texture_store (tools/emot_store.py): the world texture catalogs as indexes over one store of
 * distinct texels, assets/world_textures.emts (the formats: the script's docstring and
 * src/game/em_world_textures_live.c). The recipe's last step: it reads every catalog the earlier
 * steps wrote (version 1, or version 2 over an earlier store when run again), keeps each distinct
 * texture once in first-use order (catalogs in path order, entries in table order), writes the
 * store, then each catalog's index. Every byte of a version-1 file is kept: the step refuses one
 * whose bytes are not all its header, its table and its entries' texels. The catalogs are mapped,
 * one at a time, so the step holds only the store in memory. */
#include "../ab.h"
#include "../../em_file_map.h"

#define STORE "world_textures.emts"
#define V1_HEAD 0x10u
#define V1_ENTRY 24u
#define V2_HEAD 0x40u
#define V2_ENTRY 32u
#define STORE_HEAD 0x20u
#define REL_MAX 32u

static const char *const excluded[] = { "scene_snow/object_textures.emot", "scene_snow/page_textures.emot" };

typedef struct { uint64_t off, size, hash; } blob;
typedef struct { uint8_t e[V1_ENTRY]; uint64_t off; } row;
typedef struct { const char *name; row *rows; uint32_t n, v1_size; } catalog;

typedef struct {
    ab_ctx *c;
    ab_buf texels;            /* the store's texels (offsets in the file: + STORE_HEAD) */
    blob *blobs;
    uint32_t nblobs, cap;     /* the table: cap slots, a power of two, at most half full */
    uint32_t *slots;          /* blob index + 1, 0 empty */
    EmFileMap stores[4];      /* earlier stores the version-2 sources point into */
    const char *store_paths[4];
    int nstores;
} st;

static uint64_t hash_bytes(const uint8_t *p, size_t n)
{
    uint64_t h = 0x9E3779B97F4A7C15ull ^ n;
    for (size_t i = 0; i + 4 <= n; i += 4) {
        h ^= ab_rd_u32(p + i);
        h *= 0x100000001B3ull;
        h ^= h >> 29;
    }
    return h;
}

static void grow(st *s)
{
    uint32_t cap = s->cap ? s->cap * 2 : 8192;
    uint32_t *slots = ab_alloc(s->c, sizeof *slots * cap);
    for (uint32_t i = 0; i < s->nblobs; i++) {
        uint32_t k = (uint32_t)s->blobs[i].hash & (cap - 1);
        while (slots[k])
            k = (k + 1) & (cap - 1);
        slots[k] = i + 1;
    }
    s->blobs = ab_realloc(s->c, s->blobs, sizeof *s->blobs * cap / 2);
    s->slots = slots;
    s->cap = cap;
}

/* the store offset of these texels, added when new */
static uint64_t place(st *s, const uint8_t *p, size_t n)
{
    if (2 * (s->nblobs + 1) > s->cap)
        grow(s);
    const uint64_t h = hash_bytes(p, n);
    uint32_t k = (uint32_t)h & (s->cap - 1);
    for (; s->slots[k]; k = (k + 1) & (s->cap - 1)) {
        const blob *b = &s->blobs[s->slots[k] - 1];
        if (b->hash == h && b->size == n && !memcmp(s->texels.p + b->off - STORE_HEAD, p, n))
            return b->off;
    }
    blob *b = &s->blobs[s->nblobs++];
    b->off = STORE_HEAD + s->texels.n;
    b->size = n;
    b->hash = h;
    s->slots[k] = s->nblobs;
    ab_put(&s->texels, p, n);
    return b->off;
}

typedef struct { uint32_t at, size; } span;

static int span_cmp(const void *a, const void *b)
{
    const span *x = a, *y = b;
    return x->at < y->at ? -1 : x->at > y->at ? 1 : x->size < y->size ? -1 : x->size > y->size;
}

/* every byte after the table is an entry's texels, to the file's end (emot_store.parse_v1) */
static void coverage(ab_ctx *c, const char *name, span *v, uint32_t n, uint64_t end, uint64_t size)
{
    qsort(v, n, sizeof *v, span_cmp);
    uint64_t pos = end;
    for (uint32_t i = 0; i < n; i++) {
        if (v[i].at > pos)
            ab_fail(c, "%s: bytes %#llx..%#x belong to no entry", name, (unsigned long long)pos, v[i].at);
        if ((uint64_t)v[i].at + v[i].size > pos)
            pos = (uint64_t)v[i].at + v[i].size;
    }
    if (pos != size)
        ab_fail(c, "%s: trailing bytes after %#llx", name, (unsigned long long)pos);
}

static const EmFileMap *source_store(st *s, const char *index_path, const uint8_t *d)
{
    char rel[REL_MAX + 1];
    memcpy(rel, d + 0x20, REL_MAX);
    rel[REL_MAX] = 0;
    const char *slash = strrchr(index_path, '/');
    char *path = ab_fmt(s->c, "%.*s%s", slash ? (int)(slash - index_path + 1) : 0, index_path, rel);
    /* "a/b/../c" -> "a/c" (os.path.normpath's ".." rule), so one store is mapped once */
    for (char *up; (up = strstr(path, "/../"));) {
        char *prev = up;
        while (prev > path && prev[-1] != '/')
            prev--;
        if (up - prev == 2 && prev[0] == '.' && prev[1] == '.')
            break;
        memmove(prev, up + 4, strlen(up + 4) + 1);
    }
    int i;
    for (i = 0; i < s->nstores; i++)
        if (!strcmp(s->store_paths[i], path))
            break;
    if (i == s->nstores) {
        if (s->nstores == 4 || em_file_map_open(&s->stores[i], path) != 0)
            ab_fail(s->c, "%s: cannot read its store %s", index_path, path);
        s->store_paths[s->nstores++] = path;
        const EmFileMap *m = &s->stores[i];
        if (m->size < STORE_HEAD || memcmp(m->data, "EMTS", 4) || ab_rd_u32(m->data + 4) != 1 ||
            ab_rd_u32(m->data + 12) || STORE_HEAD + ab_rd_u64(m->data + 0x10) != m->size)
            ab_fail(s->c, "%s: not an EMTS store", path);
    }
    if (memcmp(d + 0x18, s->stores[i].data + 0x18, 8))
        ab_fail(s->c, "%s: its store %s is another build (id differs)", index_path, path);
    return &s->stores[i];
}

static void read_catalog(st *s, catalog *cat)
{
    ab_ctx *c = s->c;
    const char *path = ab_out_find(c, cat->name);
    EmFileMap m;
    if (!path || em_file_map_open(&m, path) != 0)
        ab_fail(c, "%s is missing (an earlier step makes it)", cat->name);
    const uint8_t *d = m.data;
    const size_t size = m.size;
    if (size < 8 || memcmp(d, "EMOT", 4))
        ab_fail(c, "%s: not an EMOT catalog", cat->name);
    const uint32_t version = ab_rd_u32(d + 4);
    const EmFileMap *store = NULL;
    uint64_t end;
    if (version == 1) {
        if (size < V1_HEAD || ab_rd_u32(d + 12))
            ab_fail(c, "%s: not a version-1 EMOT catalog", cat->name);
        cat->n = ab_rd_u32(d + 8);
        if (size > UINT32_MAX || V1_HEAD + (uint64_t)V1_ENTRY * cat->n > size)
            ab_fail(c, "%s: truncated table", cat->name);
        cat->v1_size = (uint32_t)size;
    } else if (version == 2) {
        if (size < V2_HEAD || ab_rd_u32(d + 12) || ab_rd_u32(d + 0x14))
            ab_fail(c, "%s: not an EMOT catalog", cat->name);
        cat->n = ab_rd_u32(d + 8);
        cat->v1_size = ab_rd_u32(d + 0x10);
        if (V2_HEAD + (uint64_t)V2_ENTRY * cat->n != size)
            ab_fail(c, "%s: index size differs from its count", cat->name);
        if (V1_HEAD + (uint64_t)V1_ENTRY * cat->n > cat->v1_size)
            ab_fail(c, "%s: truncated table", cat->name);
        store = source_store(s, path, d);
    } else {
        ab_fail(c, "%s: not an EMOT catalog", cat->name);
    }
    end = V1_HEAD + (uint64_t)V1_ENTRY * cat->n;
    cat->rows = ab_alloc(c, sizeof *cat->rows * (cat->n ? cat->n : 1));
    span *spans = ab_alloc(c, sizeof *spans * (cat->n ? cat->n : 1));
    for (uint32_t i = 0; i < cat->n; i++) {
        const uint8_t *e = version == 1 ? d + V1_HEAD + V1_ENTRY * i : d + V2_HEAD + V2_ENTRY * i;
        const uint64_t texels = 4ull * ab_rd_u32(e + 8) * ab_rd_u32(e + 12);
        const uint32_t at = ab_rd_u32(e + 16);
        if (ab_rd_u32(e + 20) || at < end || at + texels > cat->v1_size)
            ab_fail(c, "%s: entry %u outside the file", cat->name, i);
        const uint8_t *p;
        if (version == 1) {
            p = d + at;
        } else {
            const uint64_t off = ab_rd_u64(e + 24);
            if (off < STORE_HEAD || off + texels > store->size)
                ab_fail(c, "%s: entry %u outside its store", cat->name, i);
            p = store->data + off;
        }
        memcpy(cat->rows[i].e, e, V1_ENTRY);
        cat->rows[i].off = place(s, p, (size_t)texels);
        spans[i].at = at;
        spans[i].size = (uint32_t)texels;
    }
    coverage(c, cat->name, spans, cat->n, end, cat->v1_size);
    em_file_map_close(&m);
}

static int is_catalog(const char *name)
{
    const size_t n = strlen(name);
    if (n < 5 || strcmp(name + n - 5, ".emot"))
        return 0;
    for (size_t i = 0; i < sizeof excluded / sizeof excluded[0]; i++)
        if (!strcmp(name, excluded[i]))
            return 0;
    return 1;
}

void step_texture_store(ab_ctx *c)
{
    st s;
    memset(&s, 0, sizeof s);
    s.c = c;
    ab_buf_init(&s.texels, c);
    const char **names;
    const int nall = ab_out_list(c, "", &names);
    catalog *cats = ab_alloc(c, sizeof *cats * (size_t)(nall ? nall : 1));
    int n = 0;
    for (int i = 0; i < nall; i++)
        if (is_catalog(names[i]))
            cats[n++].name = names[i];
    if (!n)
        ab_fail(c, "no catalogs");
    for (int i = 0; i < n; i++)
        read_catalog(&s, &cats[i]);

    uint8_t sha[32];
    ab_sha256(s.texels.p, s.texels.n, sha);
    ab_buf head;
    ab_buf_init(&head, c);
    ab_put(&head, "EMTS", 4);
    ab_put_u32(&head, 1);
    ab_put_u32(&head, s.nblobs);
    ab_put_u32(&head, 0);
    ab_put_u64(&head, s.texels.n);
    ab_put(&head, sha, 8);
    const ab_view store[2] = { { head.p, head.n }, { s.texels.p, s.texels.n } };
    ab_writev(c, STORE, store, 2);

    for (int i = 0; i < n; i++) {
        const catalog *cat = &cats[i];
        ab_buf b;
        ab_buf_init(&b, c);
        ab_put(&b, "EMOT", 4);
        ab_put_u32(&b, 2);
        ab_put_u32(&b, cat->n);
        ab_put_u32(&b, 0);
        ab_put_u32(&b, cat->v1_size);
        ab_put_u32(&b, 0);
        ab_put(&b, sha, 8);
        /* the store's path from the catalog's folder (os.path.relpath) */
        char rel[REL_MAX + 1];
        size_t at = 0;
        for (const char *p = cat->name; *p; p++)
            if (*p == '/') {
                if (at + 3 >= REL_MAX)
                    ab_fail(c, "%s: the store path is too long", cat->name);
                memcpy(rel + at, "../", 3);
                at += 3;
            }
        if (at + sizeof STORE > REL_MAX)
            ab_fail(c, "%s: the store path is too long", cat->name);
        memset(rel + at, 0, REL_MAX + 1 - at);
        memcpy(rel + at, STORE, sizeof STORE - 1);
        ab_put(&b, rel, REL_MAX);
        for (uint32_t k = 0; k < cat->n; k++) {
            ab_put(&b, cat->rows[k].e, V1_ENTRY);
            ab_put_u64(&b, cat->rows[k].off);
        }
        ab_write_buf(c, cat->name, &b);
    }
    for (int i = 0; i < s.nstores; i++)
        em_file_map_close(&s.stores[i]);
}
