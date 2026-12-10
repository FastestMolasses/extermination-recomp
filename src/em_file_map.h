/* em_file_map - a whole asset file as read-only bytes (host code only; no
 * original counterpart).
 *
 * The large packs (the module loader's sectors, the streamed audio) are
 * read a few sectors at a time, the way the original read its disc. Mapping
 * them gives the same bytes as reading the whole file into the heap, but
 * the host keeps in memory only the pages the game touches, shares them
 * with its file cache, and may drop them under memory pressure: the start
 * is faster and the resident size smaller (docs/PERFORMANCE.md P20).
 *
 * Where the host has no mmap, or the mapping fails, the file is read into
 * the heap as before. The bytes must not be written through the pointer. */
#ifndef EM_FILE_MAP_H
#define EM_FILE_MAP_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(__unix__) || defined(__APPLE__)
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#define EM_FILE_MAP_MMAP 1
#else
#define EM_FILE_MAP_MMAP 0
#endif

typedef struct {
    const uint8_t *data;
    size_t size;
    int mapped;                        /* 1: munmap, 0: free */
} EmFileMap;

/* 0 with the file's bytes, -1 when it cannot be opened or read (or is
 * empty). */
static inline int em_file_map_open(EmFileMap *m, const char *path)
{
    m->data = NULL;
    m->size = 0;
    m->mapped = 0;
#if EM_FILE_MAP_MMAP
    {
        const int fd = open(path, O_RDONLY);
        if (fd < 0) return -1;
        struct stat st;
        if (fstat(fd, &st) == 0 && st.st_size > 0) {
            void *p = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
            if (p != MAP_FAILED) {
                close(fd);
                m->data = p;
                m->size = (size_t)st.st_size;
                m->mapped = 1;
                return 0;
            }
        }
        close(fd);
    }
#endif
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    long n = -1;
    uint8_t *b = NULL;
    if (fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0 &&
        (b = malloc((size_t)n)) && fread(b, 1, (size_t)n, f) == (size_t)n) {
        fclose(f);
        m->data = b;
        m->size = (size_t)n;
        return 0;
    }
    fclose(f);
    free(b);
    return -1;
}

static inline void em_file_map_close(EmFileMap *m)
{
    if (!m->data) return;
#if EM_FILE_MAP_MMAP
    if (m->mapped) munmap((void *)(uintptr_t)m->data, m->size);
    else
#endif
        free((void *)(uintptr_t)m->data);
    m->data = NULL;
    m->size = 0;
    m->mapped = 0;
}

#endif
