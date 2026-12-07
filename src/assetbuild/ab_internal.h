/* ab_internal.h - the builder's driver state (core + driver only; steps use ab.h). */
#ifndef AB_INTERNAL_H
#define AB_INTERNAL_H

#include "ab.h"
#include <setjmp.h>
#include <stdio.h>

typedef struct { const uint8_t *p; size_t n; uint32_t root_extent, root_len; } ab_disc;
typedef struct { char name[40]; size_t off, n; } ab_xfile;
typedef struct { const uint8_t *data; size_t data_n; const uint8_t *idx; size_t idx_n; ab_xfile *files; size_t nfiles; } ab_archive;

struct ab_hdr;
struct ab_memfile;
struct ab_ctx {
    ab_disc disc;
    ab_archive arc;
    ab_view elf;
    uint8_t *elf_own;
    char out[4096];
    char ref[4096];
    jmp_buf *jb;
    char err[1024];
    struct ab_hdr *arena;
    FILE *log;
    const char *step;
    struct ab_memfile *mem;     /* the step's memory folder ("mem:" paths), in the arena */
};

int ab_disc_map(ab_disc *d, const char *path, char *err, size_t errn);
void ab_disc_unmap(ab_disc *d);
int ab_disc_find(const ab_disc *d, const char *path, uint32_t *extent, uint32_t *len, int *isdir);
int ab_disc_list(const ab_disc *d, const char *dirpath,
                 void (*fn)(void *ud, const char *name, uint32_t extent, uint32_t len), void *ud);
int ab_archive_open(ab_archive *a, const ab_disc *d, char *err, size_t errn);
void ab_archive_close(ab_archive *a);
void ab_arena_free(ab_ctx *c);
int ab_mkdirs(const char *path);

/* the step table (ab_steps.c) */
typedef void (*ab_step_fn)(ab_ctx *c);
extern const char *const ab_step_names[];
extern const int ab_nsteps;
ab_step_fn ab_step_lookup(const char *name);

#endif
