/* ab_core.c - the native asset builder's core: step arena and failure, byte buffers, the mapped
 * disc image (ISO9660), the DATA.DAT archive index (the decomp's extract/ names), output files
 * and hashes (SHA-1 and SHA-256 per FIPS 180-4, MD5 per RFC 1321). */
#define _FILE_OFFSET_BITS 64
#include "ab_internal.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#define ab_mkdir_os(p) _mkdir(p)
#else
#include <dirent.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#define ab_mkdir_os(p) mkdir(p, 0755)
#endif

/* ---- failure and the step arena -------------------------------------------------------------- */

typedef struct ab_hdr { struct ab_hdr *prev, *next; size_t n; size_t pad; } ab_hdr;

void ab_fail(ab_ctx *c, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(c->err, sizeof c->err, fmt, ap);
    va_end(ap);
    if (c->jb)
        longjmp(*c->jb, 1);
    fprintf(stderr, "em_assets: %s\n", c->err);
    abort();
}

void *ab_alloc(ab_ctx *c, size_t n)
{
    ab_hdr *h = calloc(1, sizeof(ab_hdr) + n);
    if (!h)
        ab_fail(c, "out of memory (%zu bytes)", n);
    h->n = n;
    h->next = c->arena;
    if (c->arena)
        c->arena->prev = h;
    c->arena = h;
    return h + 1;
}

void *ab_realloc(ab_ctx *c, void *p, size_t n)
{
    if (!p)
        return ab_alloc(c, n);
    ab_hdr *h = (ab_hdr *)p - 1, *prev = h->prev, *next = h->next;
    size_t old = h->n;
    ab_hdr *g = realloc(h, sizeof(ab_hdr) + n);
    if (!g)
        ab_fail(c, "out of memory (%zu bytes)", n);
    if (n > old)
        memset((uint8_t *)(g + 1) + old, 0, n - old);
    g->n = n;
    if (prev) prev->next = g; else c->arena = g;
    if (next) next->prev = g;
    return g + 1;
}

void ab_arena_free(ab_ctx *c)
{
    ab_hdr *h = c->arena;
    while (h) {
        ab_hdr *n = h->next;
        free(h);
        h = n;
    }
    c->arena = NULL;
    c->mem = NULL;              /* the memory folder lived in the arena */
}

char *ab_strdup(ab_ctx *c, const char *s)
{
    size_t n = strlen(s);
    char *d = ab_alloc(c, n + 1);
    memcpy(d, s, n);
    return d;
}

char *ab_fmt(ab_ctx *c, const char *fmt, ...)
{
    va_list ap, aq;
    va_start(ap, fmt);
    va_copy(aq, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    char *s = ab_alloc(c, (size_t)n + 1);
    vsnprintf(s, (size_t)n + 1, fmt, aq);
    va_end(aq);
    return s;
}

/* ---- buffers ----------------------------------------------------------------------------------- */

void ab_buf_init(ab_buf *b, ab_ctx *c) { b->c = c; b->p = NULL; b->n = b->cap = 0; }

void ab_buf_reserve(ab_buf *b, size_t extra)
{
    if (b->n + extra <= b->cap)
        return;
    size_t cap = b->cap ? b->cap : 256;
    while (cap < b->n + extra)
        cap *= 2;
    b->p = ab_realloc(b->c, b->p, cap);
    b->cap = cap;
}

void ab_put(ab_buf *b, const void *p, size_t n)
{
    ab_buf_reserve(b, n);
    if (n)
        memcpy(b->p + b->n, p, n);
    b->n += n;
}

void ab_put_zero(ab_buf *b, size_t n) { ab_buf_reserve(b, n); memset(b->p + b->n, 0, n); b->n += n; }
void ab_put_u8(ab_buf *b, unsigned v) { uint8_t x = (uint8_t)v; ab_put(b, &x, 1); }
void ab_put_u16(ab_buf *b, unsigned v) { uint8_t x[2] = { (uint8_t)v, (uint8_t)(v >> 8) }; ab_put(b, x, 2); }
void ab_put_u32(ab_buf *b, uint32_t v)
{
    uint8_t x[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
    ab_put(b, x, 4);
}
void ab_put_u64(ab_buf *b, uint64_t v) { ab_put_u32(b, (uint32_t)v); ab_put_u32(b, (uint32_t)(v >> 32)); }
void ab_put_i16(ab_buf *b, int v) { ab_put_u16(b, (unsigned)(v & 0xFFFF)); }
void ab_put_i32(ab_buf *b, int32_t v) { ab_put_u32(b, (uint32_t)v); }
void ab_put_f32(ab_buf *b, float v) { uint32_t u; memcpy(&u, &v, 4); ab_put_u32(b, u); }
void ab_put_u16be(ab_buf *b, unsigned v) { uint8_t x[2] = { (uint8_t)(v >> 8), (uint8_t)v }; ab_put(b, x, 2); }
void ab_put_u32be(ab_buf *b, uint32_t v)
{
    uint8_t x[4] = { (uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v };
    ab_put(b, x, 4);
}
void ab_put_u64be(ab_buf *b, uint64_t v) { ab_put_u32be(b, (uint32_t)(v >> 32)); ab_put_u32be(b, (uint32_t)v); }
void ab_puts(ab_buf *b, const char *s) { ab_put(b, s, strlen(s)); }

void ab_printf(ab_buf *b, const char *fmt, ...)
{
    va_list ap, aq;
    va_start(ap, fmt);
    va_copy(aq, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    ab_buf_reserve(b, (size_t)n + 1);
    vsnprintf((char *)b->p + b->n, (size_t)n + 1, fmt, aq);
    va_end(aq);
    b->n += (size_t)n;
}

void ab_set_u32(ab_buf *b, size_t at, uint32_t v)
{
    b->p[at] = (uint8_t)v; b->p[at + 1] = (uint8_t)(v >> 8);
    b->p[at + 2] = (uint8_t)(v >> 16); b->p[at + 3] = (uint8_t)(v >> 24);
}

void ab_set_u32be(ab_buf *b, size_t at, uint32_t v)
{
    b->p[at] = (uint8_t)(v >> 24); b->p[at + 1] = (uint8_t)(v >> 16);
    b->p[at + 2] = (uint8_t)(v >> 8); b->p[at + 3] = (uint8_t)v;
}

/* ---- bounded reads ----------------------------------------------------------------------------- */

static void need(ab_ctx *c, ab_view v, size_t at, size_t n)
{
    if (at > v.n || n > v.n - at)
        ab_fail(c, "read of %zu bytes at 0x%zx past the end of a %zu-byte file", n, at, v.n);
}
uint32_t ab_u32(ab_ctx *c, ab_view v, size_t at) { need(c, v, at, 4); return ab_rd_u32(v.p + at); }
uint16_t ab_u16(ab_ctx *c, ab_view v, size_t at) { need(c, v, at, 2); return ab_rd_u16(v.p + at); }
uint64_t ab_u64(ab_ctx *c, ab_view v, size_t at) { need(c, v, at, 8); return ab_rd_u64(v.p + at); }
float ab_f32(ab_ctx *c, ab_view v, size_t at) { need(c, v, at, 4); return ab_rd_f32(v.p + at); }
ab_view ab_sub(ab_ctx *c, ab_view v, size_t at, size_t n)
{
    need(c, v, at, n);
    ab_view s = { v.p + at, n };
    return s;
}

/* ---- the disc image ---------------------------------------------------------------------------- */

#define SECTOR 2048u

int ab_disc_map(ab_disc *d, const char *path, char *err, size_t errn)
{
    memset(d, 0, sizeof *d);
#ifdef _WIN32
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) { snprintf(err, errn, "cannot open the disc image %s", path); return -1; }
    LARGE_INTEGER sz;
    GetFileSizeEx(f, &sz);
    HANDLE m = CreateFileMappingA(f, NULL, PAGE_READONLY, 0, 0, NULL);
    CloseHandle(f);
    if (!m) { snprintf(err, errn, "cannot map the disc image %s", path); return -1; }
    d->p = MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0);
    CloseHandle(m);
    if (!d->p) { snprintf(err, errn, "cannot map the disc image %s", path); return -1; }
    d->n = (size_t)sz.QuadPart;
#else
    int fd = open(path, O_RDONLY);
    if (fd < 0) { snprintf(err, errn, "cannot open the disc image %s: %s", path, strerror(errno)); return -1; }
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode)) {
        close(fd);
        snprintf(err, errn, "%s is not a disc image file", path);
        return -1;
    }
    d->n = (size_t)st.st_size;
    void *p = d->n ? mmap(NULL, d->n, PROT_READ, MAP_PRIVATE, fd, 0) : MAP_FAILED;
    close(fd);
    if (p == MAP_FAILED) { snprintf(err, errn, "cannot map the disc image %s: %s", path, strerror(errno)); return -1; }
    d->p = p;
#endif
    if (d->n < 17 * SECTOR || memcmp(d->p + 16 * SECTOR, "\x01" "CD001" "\x01", 7)) {
        snprintf(err, errn, "%s: not an ISO9660 disc image (no primary volume descriptor). "
                 "Give the .iso of your Extermination disc.", path);
        ab_disc_unmap(d);
        return -1;
    }
    const uint8_t *root = d->p + 16 * SECTOR + 156;
    d->root_extent = ab_rd_u32(root + 2);
    d->root_len = ab_rd_u32(root + 10);
    return 0;
}

void ab_disc_unmap(ab_disc *d)
{
    if (d->p) {
#ifdef _WIN32
        UnmapViewOfFile((void *)d->p);
#else
        munmap((void *)d->p, d->n);
#endif
    }
    memset(d, 0, sizeof *d);
}

/* Find path (components separated by '/') from the root; 1 on success. */
int ab_disc_find(const ab_disc *d, const char *path, uint32_t *extent, uint32_t *len, int *isdir)
{
    uint32_t ext = d->root_extent, ln = d->root_len;
    int dir = 1;
    while (*path == '/')
        path++;
    while (*path) {
        const char *slash = strchr(path, '/');
        size_t plen = slash ? (size_t)(slash - path) : strlen(path);
        if (!dir)
            return 0;
        if ((uint64_t)ext * SECTOR + ln > d->n)
            return 0;
        const uint8_t *data = d->p + (size_t)ext * SECTOR;
        size_t pos = 0;
        int found = 0;
        while (pos < ln) {
            uint8_t size = data[pos];
            if (!size) {
                pos = (pos / SECTOR + 1) * SECTOR;
                continue;
            }
            if (pos + size > ln || size < 34)
                break;
            const uint8_t *it = data + pos;
            uint8_t nl = it[32];
            if (!(nl == 1 && (it[33] == 0 || it[33] == 1))) {
                size_t k = 0;
                while (k < nl && it[33 + k] != ';')
                    k++;
                if (k == plen) {
                    size_t i = 0;
                    while (i < k && toupper(it[33 + i]) == toupper((unsigned char)path[i]))
                        i++;
                    if (i == k) {
                        ext = ab_rd_u32(it + 2);
                        ln = ab_rd_u32(it + 10);
                        dir = (it[25] & 2) != 0;
                        found = 1;
                        break;
                    }
                }
            }
            pos += size;
        }
        if (!found)
            return 0;
        path += plen;
        while (*path == '/')
            path++;
    }
    *extent = ext;
    *len = ln;
    if (isdir)
        *isdir = dir;
    return 1;
}

/* List the plain files of a directory: callback per (name without ';1', extent, len). */
int ab_disc_list(const ab_disc *d, const char *dirpath,
                 void (*fn)(void *ud, const char *name, uint32_t extent, uint32_t len), void *ud)
{
    uint32_t ext, ln;
    int dir;
    if (!ab_disc_find(d, dirpath, &ext, &ln, &dir) || !dir)
        return 0;
    const uint8_t *data = d->p + (size_t)ext * SECTOR;
    size_t pos = 0;
    while (pos < ln) {
        uint8_t size = data[pos];
        if (!size) {
            pos = (pos / SECTOR + 1) * SECTOR;
            continue;
        }
        const uint8_t *it = data + pos;
        uint8_t nl = it[32];
        if (!(nl == 1 && (it[33] == 0 || it[33] == 1)) && !(it[25] & 2)) {
            char name[256];
            size_t k = 0;
            while (k < nl && it[33 + k] != ';' && k < sizeof name - 1) {
                name[k] = (char)it[33 + k];
                k++;
            }
            name[k] = 0;
            fn(ud, name, ab_rd_u32(it + 2), ab_rd_u32(it + 10));
        }
        pos += size;
    }
    return 1;
}

ab_view ab_disc_file(ab_ctx *c, const char *path)
{
    uint32_t ext, ln;
    int dir;
    if (!ab_disc_find(&c->disc, path, &ext, &ln, &dir) || dir)
        ab_fail(c, "/%s is not on this disc; is it Extermination (SCUS-97112)?", path);
    if ((uint64_t)ext * SECTOR + ln > c->disc.n)
        ab_fail(c, "the disc image is truncated (/%s runs past its end)", path);
    ab_view v = { c->disc.p + (size_t)ext * SECTOR, ln };
    return v;
}

int ab_disc_entry(ab_ctx *c, const char *path, uint32_t *lsn, uint32_t *size, char *idpath, size_t n)
{
    /* exact (case-sensitive) component match, as tools/export_streams.py iso_entry does; idpath gets
       "\\DIR\\FILE;1" from the directory records' own identifiers */
    const ab_disc *d = &c->disc;
    uint32_t ext = d->root_extent, ln = d->root_len;
    size_t used = 0;
    idpath[0] = 0;
    while (*path == '/')
        path++;
    while (*path) {
        const char *slash = strchr(path, '/');
        size_t plen = slash ? (size_t)(slash - path) : strlen(path);
        if ((uint64_t)ext * SECTOR + ln > d->n)
            return 0;
        const uint8_t *data = d->p + (size_t)ext * SECTOR;
        size_t pos = 0;
        int found = 0;
        while (pos < ln) {
            uint8_t sz = data[pos];
            if (!sz) {
                pos = (pos / SECTOR + 1) * SECTOR;
                continue;
            }
            const uint8_t *it = data + pos;
            uint8_t nl = it[32];
            size_t k = 0;
            while (k < nl && it[33 + k] != ';')
                k++;
            if (k == plen && !memcmp(it + 33, path, k)) {
                if (used + 1 + nl + 1 > n)
                    return 0;
                idpath[used++] = '\\';
                memcpy(idpath + used, it + 33, nl);
                used += nl;
                idpath[used] = 0;
                ext = ab_rd_u32(it + 2);
                ln = ab_rd_u32(it + 10);
                found = 1;
                break;
            }
            pos += sz;
        }
        if (!found)
            return 0;
        path += plen;
        while (*path == '/')
            path++;
    }
    *lsn = ext;
    *size = ln;
    return 1;
}

int ab_disc_has(ab_ctx *c, const char *path)
{
    uint32_t ext, ln;
    int dir;
    return ab_disc_find(&c->disc, path, &ext, &ln, &dir) && !dir;
}

ab_view ab_elf(ab_ctx *c) { return c->elf; }

/* ---- DATA.DAT: the regions and files tools/extract_data.py names ---------------------------- */

static int xfile_cmp(const void *a, const void *b)
{
    return strcmp(((const ab_xfile *)a)->name, ((const ab_xfile *)b)->name);
}

typedef struct { uint32_t id, off, size, flags; const uint8_t *desc; size_t desc_n; char label[24]; } ab_region;

static int region_cmp(const void *a, const void *b)
{
    const ab_region *x = a, *y = b;
    return x->off < y->off ? -1 : x->off > y->off;
}

static size_t entry_table_start(const uint8_t *desc)
{
    uint32_t flags = ab_rd_u32(desc + 0x0C);
    size_t extra = 0;
    if (ab_rd_u32(desc + 0x10)) extra += 8;
    if (flags & 0x10000) extra += 8;
    if (flags & 0x1) extra += 8;
    return 0x20 + extra;
}

int ab_archive_open(ab_archive *a, const ab_disc *d, char *err, size_t errn)
{
    memset(a, 0, sizeof *a);
    uint32_t iext, ilen, dext, dlen;
    if (!ab_disc_find(d, "DATA/INDEX.IDX", &iext, &ilen, NULL) || !ab_disc_find(d, "DATA/DATA.DAT", &dext, &dlen, NULL)) {
        snprintf(err, errn, "/DATA/INDEX.IDX or /DATA/DATA.DAT is not on this disc; is it Extermination (SCUS-97112)?");
        return -1;
    }
    if ((uint64_t)iext * SECTOR + ilen > d->n || (uint64_t)dext * SECTOR + dlen > d->n) {
        snprintf(err, errn, "the disc image is truncated (DATA.DAT runs past its end)");
        return -1;
    }
    if (!ilen || ilen % SECTOR) {
        snprintf(err, errn, "INDEX.IDX size %u is not a multiple of 0x800", ilen);
        return -1;
    }
    const uint8_t *idx = d->p + (size_t)iext * SECTOR;
    a->data = d->p + (size_t)dext * SECTOR;
    a->data_n = dlen;
    a->idx = idx;
    a->idx_n = ilen;
    size_t nchunks = ilen / SECTOR, nreg = 0, cap = 0;
    ab_region *regs = NULL;
    for (size_t s = 0; s < nchunks; s++) {
        const uint8_t *raw = idx + s * SECTOR;
        uint32_t nested = ab_rd_u32(raw + 0x18);
        for (int64_t i = -1; i < (int64_t)nested; i++) {
            const uint8_t *desc = i < 0 ? raw : raw + 0x100 + 0x70 * (size_t)i;
            size_t desc_n = i < 0 ? SECTOR : 0x70;
            if (i >= 0 && 0x100 + 0x70 * (size_t)i + 0x70 > SECTOR) {
                /* the Python slices raw[pos:pos+0x70]; a short slice still has >= 0x20 bytes */
                size_t pos = 0x100 + 0x70 * (size_t)i;
                if (pos + 0x20 > SECTOR) break;
                desc_n = SECTOR - pos;
            }
            if (!ab_rd_u32(desc + 8))
                continue;
            if (nreg == cap) {
                cap = cap ? cap * 2 : 128;
                regs = realloc(regs, cap * sizeof *regs);
            }
            ab_region *r = &regs[nreg++];
            r->id = ab_rd_u32(desc); r->off = ab_rd_u32(desc + 4);
            r->size = ab_rd_u32(desc + 8); r->flags = ab_rd_u32(desc + 12);
            r->desc = desc; r->desc_n = desc_n;
            if (i < 0) snprintf(r->label, sizeof r->label, "chunk%02zu", s);
            else snprintf(r->label, sizeof r->label, "chunk%02zu.n%lld", s, (long long)i);
        }
    }
    /* offsets are unique once the map tiles, so the sort order is the Python one */
    qsort(regs, nreg, sizeof *regs, region_cmp);
    /* tiling check (extract_data.py check_tiling) */
    uint64_t cursor = 0;
    for (size_t i = 0; i < nreg; i++) {
        if (regs[i].off != cursor) {
            snprintf(err, errn, "DATA.DAT region map does not tile at %s (0x%x, expected 0x%llx)",
                     regs[i].label, regs[i].off, (unsigned long long)cursor);
            free(regs);
            return -1;
        }
        cursor = (uint64_t)regs[i].off + regs[i].size;
    }
    if (cursor != dlen) {
        snprintf(err, errn, "DATA.DAT region map ends at 0x%llx, the file is 0x%x", (unsigned long long)cursor, dlen);
        free(regs);
        return -1;
    }
    size_t fcap = 0;
    for (size_t i = 0; i < nreg; i++) {
        ab_region *r = &regs[i];
        uint32_t count = ab_rd_u32(r->desc + 0x1C);
        size_t start = entry_table_start(r->desc);
        size_t nent = 0;
        uint32_t ents[1024][2];
        for (uint32_t k = 0; k < count && nent < 1024; k++) {
            size_t pos = start + 4 * (size_t)k;
            if (pos + 4 > r->desc_n)
                break;
            uint32_t w = ab_rd_u32(r->desc + pos);
            ents[nent][0] = w >> 24;
            ents[nent][1] = w & 0xFFFFFF;
            nent++;
        }
        if (!nent) {
            ents[0][0] = 0; ents[0][1] = 0;
            nent = 1;
        }
        for (size_t k = 0; k < nent; k++) {
            uint32_t off = ents[k][1];
            uint32_t next = k + 1 < nent ? ents[k + 1][1] : r->size;
            if (next < off || (uint64_t)r->off + next > dlen) {
                snprintf(err, errn, "DATA.DAT file table of %s is not ordered", r->label);
                free(regs);
                return -1;
            }
            if (a->nfiles == fcap) {
                fcap = fcap ? fcap * 2 : 1024;
                a->files = realloc(a->files, fcap * sizeof *a->files);
            }
            ab_xfile *f = &a->files[a->nfiles++];
            snprintf(f->name, sizeof f->name, "%s/f%02zu_id%02x.bin", r->label, k, ents[k][0]);
            f->off = (size_t)r->off + off;
            f->n = next - off;
        }
    }
    free(regs);
    qsort(a->files, a->nfiles, sizeof *a->files, xfile_cmp);
    return 0;
}

void ab_archive_close(ab_archive *a)
{
    free(a->files);
    memset(a, 0, sizeof *a);
}

static const ab_xfile *xfind(ab_ctx *c, const char *rel)
{
    ab_xfile key;
    snprintf(key.name, sizeof key.name, "%s", rel);
    return bsearch(&key, c->arc.files, c->arc.nfiles, sizeof key, xfile_cmp);
}

static int is_overlay(const char *rel) { return strncmp(rel, "OVERLAY/", 8) == 0; }

int ab_extract_has(ab_ctx *c, const char *rel)
{
    while (rel[0] == '.' && rel[1] == '/') rel += 2;
    if (strncmp(rel, "extract/", 8) == 0) rel += 8;
    if (is_overlay(rel))
        return ab_disc_has(c, rel);
    return xfind(c, rel) != NULL;
}

ab_view ab_extract(ab_ctx *c, const char *rel)
{
    while (rel[0] == '.' && rel[1] == '/') rel += 2;
    if (strncmp(rel, "extract/", 8) == 0) rel += 8;
    if (is_overlay(rel))
        return ab_disc_file(c, rel);
    const ab_xfile *f = xfind(c, rel);
    if (!f)
        ab_fail(c, "extract/%s is not in this disc's DATA.DAT", rel);
    ab_view v = { c->arc.data + f->off, f->n };
    return v;
}

int ab_extract_region_files(ab_ctx *c, const char *region, const char ***names)
{
    size_t rl = strlen(region);
    int n = 0;
    for (size_t i = 0; i < c->arc.nfiles; i++)
        if (!strncmp(c->arc.files[i].name, region, rl) && c->arc.files[i].name[rl] == '/')
            n++;
    const char **out = ab_alloc(c, sizeof(char *) * ((size_t)n + 1));
    n = 0;
    for (size_t i = 0; i < c->arc.nfiles; i++)
        if (!strncmp(c->arc.files[i].name, region, rl) && c->arc.files[i].name[rl] == '/')
            out[n++] = c->arc.files[i].name;   /* sorted already: the table is name-sorted */
    *names = out;
    return n;
}

/* ---- output files ------------------------------------------------------------------------------ */

const char *ab_out_dir(ab_ctx *c) { return c->out; }
const char *ab_step_name(ab_ctx *c) { return c->step; }

int ab_mkdirs(const char *path)
{
    char tmp[4096];
    size_t n = strlen(path);
    if (n >= sizeof tmp)
        return -1;
    memcpy(tmp, path, n + 1);
    for (size_t i = 1; i <= n; i++) {
        if (tmp[i] == '/' || tmp[i] == 0) {
            char ch = tmp[i];
            tmp[i] = 0;
            if (ab_mkdir_os(tmp) && errno != EEXIST) {
                struct stat st;
                if (stat(tmp, &st) || !S_ISDIR(st.st_mode))
                    return -1;
            }
            tmp[i] = ch;
        }
    }
    return 0;
}

static void out_path(ab_ctx *c, const char *rel, char *path, size_t n)
{
    if (strncmp(rel, "assets/", 7) == 0)
        rel += 7;
    if (rel[0] == '/' || strstr(rel, ".."))
        ab_fail(c, "bad output path %s", rel);
    if ((size_t)snprintf(path, n, "%s/%s", c->out, rel) >= n)
        ab_fail(c, "output path too long: %s", rel);
}

/* ---- the memory folder: "mem:" paths stay in the step's arena, never on disk ---- */

typedef struct ab_memfile { struct ab_memfile *next; const char *rel; ab_view v; } ab_memfile;

int ab_is_mem(const char *rel) { return strncmp(rel, AB_MEM, sizeof AB_MEM - 1) == 0; }

static ab_memfile *mem_find(ab_ctx *c, const char *rel)
{
    for (ab_memfile *m = c->mem; m; m = m->next)
        if (!strcmp(m->rel, rel))
            return m;
    return NULL;
}

int ab_mem_list(ab_ctx *c, const char *prefix, const char ***names)
{
    size_t pl = strlen(prefix);
    int n = 0;
    for (ab_memfile *m = c->mem; m; m = m->next)
        n += strncmp(m->rel, prefix, pl) == 0;
    const char **out = ab_alloc(c, sizeof *out * (size_t)(n + 1));
    n = 0;
    for (ab_memfile *m = c->mem; m; m = m->next)
        if (strncmp(m->rel, prefix, pl) == 0)
            out[n++] = m->rel;
    for (int i = 1; i < n; i++)             /* name order (byte-wise, as sorted() orders str) */
        for (int j = i; j > 0 && strcmp(out[j - 1], out[j]) > 0; j--) {
            const char *t = out[j];
            out[j] = out[j - 1];
            out[j - 1] = t;
        }
    *names = out;
    return n;
}

static void mem_write(ab_ctx *c, const char *rel, const ab_view *parts, int nparts)
{
    if (strstr(rel, ".."))
        ab_fail(c, "bad memory path %s", rel);
    size_t total = 0;
    for (int i = 0; i < nparts; i++)
        total += parts[i].n;
    uint8_t *p = ab_alloc(c, total + 1);
    size_t at = 0;
    for (int i = 0; i < nparts; i++) {
        if (parts[i].n)
            memcpy(p + at, parts[i].p, parts[i].n);
        at += parts[i].n;
    }
    ab_memfile *m = mem_find(c, rel);
    if (!m) {
        m = ab_alloc(c, sizeof *m);
        m->rel = ab_strdup(c, rel);
        m->next = c->mem;
        c->mem = m;
    }
    m->v = (ab_view){p, total};
}

void ab_writev(ab_ctx *c, const char *rel, const ab_view *parts, int nparts)
{
    if (ab_is_mem(rel)) {
        mem_write(c, rel, parts, nparts);
        return;
    }
    char path[4096], tmp[4200];
    out_path(c, rel, path, sizeof path);
    char *slash = strrchr(path, '/');
    *slash = 0;
    if (ab_mkdirs(path))
        ab_fail(c, "cannot make the folder %s", path);
    *slash = '/';
    snprintf(tmp, sizeof tmp, "%s.part", path);
    FILE *f = fopen(tmp, "wb");
    if (!f)
        ab_fail(c, "cannot write %s: %s", path, strerror(errno));
    size_t total = 0;
    for (int i = 0; i < nparts; i++) {
        if (parts[i].n && fwrite(parts[i].p, 1, parts[i].n, f) != parts[i].n) {
            fclose(f);
            remove(tmp);
            ab_fail(c, "cannot write %s (disk full?)", path);
        }
        total += parts[i].n;
    }
    if (fclose(f)) {
        remove(tmp);
        ab_fail(c, "cannot write %s (disk full?)", path);
    }
#ifdef _WIN32
    remove(path);
#endif
    if (rename(tmp, path))
        ab_fail(c, "cannot rename %s into place", path);
    if (c->log)
        fprintf(c->log, "%s\t%s\t%zu\n", c->step ? c->step : "", !strncmp(rel, "assets/", 7) ? rel + 7 : rel, total);
}

void ab_write(ab_ctx *c, const char *rel, const void *p, size_t n)
{
    ab_view v = { (const uint8_t *)p, n };
    ab_writev(c, rel, &v, 1);
}

void ab_write_buf(ab_ctx *c, const char *rel, const ab_buf *b) { ab_write(c, rel, b->p, b->n); }

/* an earlier step's file: in the output folder, else (testing one step) in the reference tree */
static int in_path(ab_ctx *c, const char *rel, char *path, size_t n)
{
    struct stat st;
    out_path(c, rel, path, n);
    if (stat(path, &st) == 0)
        return 1;
    if (c->ref[0]) {
        if (strncmp(rel, "assets/", 7) == 0)
            rel += 7;
        snprintf(path, n, "%s/%s", c->ref, rel);
        if (stat(path, &st) == 0)
            return 1;
    }
    return 0;
}

int ab_out_exists(ab_ctx *c, const char *rel)
{
    if (ab_is_mem(rel))
        return mem_find(c, rel) != NULL;
    char path[4096];
    return in_path(c, rel, path, sizeof path);
}

const char *ab_out_find(ab_ctx *c, const char *rel)
{
    char path[4096];
    if (ab_is_mem(rel) || !in_path(c, rel, path, sizeof path))
        return NULL;
    return ab_strdup(c, path);
}

ab_view ab_read_out(ab_ctx *c, const char *rel)
{
    if (ab_is_mem(rel)) {
        ab_memfile *m = mem_find(c, rel);
        if (!m)
            ab_fail(c, "%s is missing (an earlier part of the step makes it)", rel);
        return m->v;
    }
    char path[4096];
    FILE *f = in_path(c, rel, path, sizeof path) ? fopen(path, "rb") : NULL;
    if (!f)
        ab_fail(c, "%s is missing (an earlier step makes it)", rel);
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *p = ab_alloc(c, (size_t)n + 1);
    if (n > 0 && fread(p, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        ab_fail(c, "cannot read %s", path);
    }
    fclose(f);
    ab_view v = { p, (size_t)n };
    return v;
}

/* ---- listing an earlier step's folder ---- */

/* PurePosixPath order (what sorted() over Path objects gives): the parts compared one by one */
static int path_cmp(const char *a, const char *b)
{
    for (;;) {
        size_t la = strcspn(a, "/"), lb = strcspn(b, "/");
        int r = memcmp(a, b, la < lb ? la : lb);
        if (r)
            return r;
        if (la != lb)
            return la < lb ? -1 : 1;
        if (!a[la] || !b[lb])
            return (a[la] != 0) - (b[lb] != 0);
        a += la + 1;
        b += lb + 1;
    }
}

void ab_path_sort(const char **v, int n)
{
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && path_cmp(v[j - 1], v[j]) > 0; j--) {
            const char *t = v[j];
            v[j] = v[j - 1];
            v[j - 1] = t;
        }
}

typedef struct { const char **v; int n, cap; } name_list;

static void list_add(ab_ctx *c, name_list *l, const char *s)
{
    for (int i = 0; i < l->n; i++)
        if (!strcmp(l->v[i], s))
            return;
    if (l->n == l->cap) {
        int cap = l->cap ? 2 * l->cap : 64;
        const char **v = ab_alloc(c, sizeof *v * (size_t)(cap + 1));
        if (l->n)
            memcpy(v, l->v, sizeof *v * (size_t)l->n);
        l->v = v;
        l->cap = cap;
    }
    l->v[l->n++] = ab_strdup(c, s);
}

/* every regular file under root/rel (paths relative to root); a missing folder lists nothing */
static void list_walk(ab_ctx *c, const char *root, const char *rel, name_list *out)
{
    const char *dir = *rel ? ab_fmt(c, "%s/%s", root, rel) : root;
#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(ab_fmt(c, "%s/*", dir), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        const char *n = fd.cFileName;
        if (!strcmp(n, ".") || !strcmp(n, ".."))
            continue;
        const char *r = *rel ? ab_fmt(c, "%s/%s", rel, n) : n;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            list_walk(c, root, r, out);
        else
            list_add(c, out, r);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    if (!d)
        return;
    struct dirent *de;
    while ((de = readdir(d))) {
        const char *n = de->d_name;
        if (!strcmp(n, ".") || !strcmp(n, ".."))
            continue;
        const char *r = *rel ? ab_fmt(c, "%s/%s", rel, n) : n;
        struct stat st;
        if (stat(ab_fmt(c, "%s/%s", root, r), &st))
            continue;
        if (S_ISDIR(st.st_mode))
            list_walk(c, root, r, out);
        else if (S_ISREG(st.st_mode))
            list_add(c, out, r);
    }
    closedir(d);
#endif
}

static int out_list(ab_ctx *c, const char *dir, int with_ref, const char ***names)
{
    if (strncmp(dir, "assets/", 7) == 0)
        dir += 7;
    if (dir[0] == '/' || strstr(dir, ".."))
        ab_fail(c, "bad folder %s", dir);
    name_list l = {0};
    list_walk(c, ab_fmt(c, "%s/%s", c->out, dir), "", &l);
    if (with_ref && c->ref[0])
        list_walk(c, ab_fmt(c, "%s/%s", c->ref, dir), "", &l);
    if (!l.v)
        l.v = ab_alloc(c, sizeof *l.v);
    ab_path_sort(l.v, l.n);
    *names = l.v;
    return l.n;
}

int ab_out_list(ab_ctx *c, const char *dir, const char ***names) { return out_list(c, dir, 1, names); }

int ab_out_list_here(ab_ctx *c, const char *dir, const char ***names) { return out_list(c, dir, 0, names); }

/* ---- hashes ------------------------------------------------------------------------------------ */

#define ROL(x, n) (((x) << (n)) | ((x) >> (32 - (n))))
#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void md_pad(const uint8_t *p, size_t n, int be, void (*block)(void *st, const uint8_t *b), void *st)
{
    size_t full = n / 64 * 64;
    for (size_t i = 0; i < full; i += 64)
        block(st, p + i);
    uint8_t tail[128];
    size_t r = n - full;
    memset(tail, 0, sizeof tail);
    memcpy(tail, p + full, r);
    tail[r] = 0x80;
    size_t tl = r + 9 <= 64 ? 64 : 128;
    uint64_t bits = (uint64_t)n * 8;
    for (int i = 0; i < 8; i++)
        tail[be ? tl - 1 - i : tl - 8 + i] = (uint8_t)(bits >> (8 * i));
    block(st, tail);
    if (tl == 128)
        block(st, tail + 64);
}

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static void sha1_block(void *stv, const uint8_t *b)
{
    uint32_t *h = stv, w[80];
    for (int i = 0; i < 16; i++) w[i] = be32(b + 4 * i);
    for (int i = 16; i < 80; i++) w[i] = ROL(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = h[0], bb = h[1], cc = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20) { f = (bb & cc) | (~bb & d); k = 0x5A827999; }
        else if (i < 40) { f = bb ^ cc ^ d; k = 0x6ED9EBA1; }
        else if (i < 60) { f = (bb & cc) | (bb & d) | (cc & d); k = 0x8F1BBCDC; }
        else { f = bb ^ cc ^ d; k = 0xCA62C1D6; }
        uint32_t t = ROL(a, 5) + f + e + k + w[i];
        e = d; d = cc; cc = ROL(bb, 30); bb = a; a = t;
    }
    h[0] += a; h[1] += bb; h[2] += cc; h[3] += d; h[4] += e;
}

void ab_sha1(const void *p, size_t n, uint8_t out[20])
{
    uint32_t h[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
    md_pad(p, n, 1, sha1_block, h);
    for (int i = 0; i < 20; i++) out[i] = (uint8_t)(h[i / 4] >> (24 - 8 * (i % 4)));
}

static const uint32_t K256[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

static void sha256_block(void *stv, const uint8_t *b)
{
    uint32_t *h = stv, w[64];
    for (int i = 0; i < 16; i++) w[i] = be32(b + 4 * i);
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], bb = h[1], cc = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t S1 = ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t t1 = hh + S1 + ch + K256[i] + w[i];
        uint32_t S0 = ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22);
        uint32_t mj = (a & bb) ^ (a & cc) ^ (bb & cc);
        uint32_t t2 = S0 + mj;
        hh = g; g = f; f = e; e = d + t1; d = cc; cc = bb; bb = a; a = t1 + t2;
    }
    h[0] += a; h[1] += bb; h[2] += cc; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

void ab_sha256(const void *p, size_t n, uint8_t out[32])
{
    uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    md_pad(p, n, 1, sha256_block, h);
    for (int i = 0; i < 32; i++) out[i] = (uint8_t)(h[i / 4] >> (24 - 8 * (i % 4)));
}

static void md5_block(void *stv, const uint8_t *b)
{
    static const uint32_t K[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
        0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
        0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
        0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391,
    };
    static const int S[64] = { 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                               5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
                               4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                               6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21 };
    uint32_t *h = stv, m[16];
    for (int i = 0; i < 16; i++) m[i] = ab_rd_u32(b + 4 * i);
    uint32_t a = h[0], bb = h[1], cc = h[2], d = h[3];
    for (int i = 0; i < 64; i++) {
        uint32_t f;
        int g;
        if (i < 16) { f = (bb & cc) | (~bb & d); g = i; }
        else if (i < 32) { f = (d & bb) | (~d & cc); g = (5 * i + 1) % 16; }
        else if (i < 48) { f = bb ^ cc ^ d; g = (3 * i + 5) % 16; }
        else { f = cc ^ (bb | ~d); g = (7 * i) % 16; }
        f = f + a + K[i] + m[g];
        a = d; d = cc; cc = bb;
        bb = bb + ROL(f, S[i]);
    }
    h[0] += a; h[1] += bb; h[2] += cc; h[3] += d;
}

void ab_md5(const void *p, size_t n, uint8_t out[16])
{
    uint32_t h[4] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 };
    md_pad(p, n, 0, md5_block, h);
    for (int i = 0; i < 16; i++) out[i] = (uint8_t)(h[i / 4] >> (8 * (i % 4)));
}

char *ab_hex(ab_ctx *c, const uint8_t *p, size_t n)
{
    static const char hx[] = "0123456789abcdef";
    char *s = ab_alloc(c, 2 * n + 1);
    for (size_t i = 0; i < n; i++) {
        s[2 * i] = hx[p[i] >> 4];
        s[2 * i + 1] = hx[p[i] & 15];
    }
    return s;
}

char *ab_sha256_hex(ab_ctx *c, const void *p, size_t n)
{
    uint8_t d[32];
    ab_sha256(p, n, d);
    return ab_hex(c, d, 32);
}

char *ab_sha1_hex(ab_ctx *c, const void *p, size_t n)
{
    uint8_t d[20];
    ab_sha1(p, n, d);
    return ab_hex(c, d, 20);
}
