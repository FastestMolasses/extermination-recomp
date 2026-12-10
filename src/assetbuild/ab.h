/* ab.h - internals shared by the native asset builder's steps (not part of the app API).
 *
 * A step is a function `void step(ab_ctx *c)`. It reads the disc through views (zero copy, the
 * image is mapped read-only), writes files under the output folder, and fails with ab_fail(),
 * which never returns: the driver catches it, frees the step's arena and reports the message.
 * Every allocation a step makes through ab_alloc/ab_buf is freed when the step ends.
 */
#ifndef AB_H
#define AB_H

#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { const uint8_t *p; size_t n; } ab_view;

typedef struct ab_ctx ab_ctx;

/* ---- failure and memory ----------------------------------------------------------------------- */
#if defined(__GNUC__) || defined(__clang__)
#define AB_NORETURN __attribute__((noreturn))
#define AB_PRINTF(a, b) __attribute__((format(printf, a, b)))
#else
#define AB_NORETURN
#define AB_PRINTF(a, b)
#endif

AB_NORETURN void ab_fail(ab_ctx *c, const char *fmt, ...) AB_PRINTF(2, 3);
void *ab_alloc(ab_ctx *c, size_t n);              /* zeroed, freed at step end */
void *ab_realloc(ab_ctx *c, void *p, size_t n);   /* p from ab_alloc/ab_realloc or NULL */
char *ab_strdup(ab_ctx *c, const char *s);
char *ab_fmt(ab_ctx *c, const char *fmt, ...) AB_PRINTF(2, 3);

/* ---- growable byte buffer --------------------------------------------------------------------- */
typedef struct { ab_ctx *c; uint8_t *p; size_t n, cap; } ab_buf;

void ab_buf_init(ab_buf *b, ab_ctx *c);
void ab_buf_reserve(ab_buf *b, size_t extra);
void ab_put(ab_buf *b, const void *p, size_t n);
void ab_put_zero(ab_buf *b, size_t n);
void ab_put_u8(ab_buf *b, unsigned v);
void ab_put_u16(ab_buf *b, unsigned v);           /* little-endian */
void ab_put_u32(ab_buf *b, uint32_t v);
void ab_put_u64(ab_buf *b, uint64_t v);
void ab_put_i16(ab_buf *b, int v);
void ab_put_i32(ab_buf *b, int32_t v);
void ab_put_f32(ab_buf *b, float v);
void ab_put_u16be(ab_buf *b, unsigned v);
void ab_put_u32be(ab_buf *b, uint32_t v);
void ab_put_u64be(ab_buf *b, uint64_t v);
void ab_puts(ab_buf *b, const char *s);
void ab_printf(ab_buf *b, const char *fmt, ...) AB_PRINTF(2, 3);
void ab_set_u32(ab_buf *b, size_t at, uint32_t v);
void ab_set_u32be(ab_buf *b, size_t at, uint32_t v);

/* ---- little-endian reads (bounds-checked through a view) -------------------------------------- */
static inline uint32_t ab_rd_u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static inline uint16_t ab_rd_u16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static inline uint64_t ab_rd_u64(const uint8_t *p) { return (uint64_t)ab_rd_u32(p) | (uint64_t)ab_rd_u32(p + 4) << 32; }
static inline float ab_rd_f32(const uint8_t *p) { union { uint32_t u; float f; } x; x.u = ab_rd_u32(p); return x.f; }
uint32_t ab_u32(ab_ctx *c, ab_view v, size_t at);
uint16_t ab_u16(ab_ctx *c, ab_view v, size_t at);
uint64_t ab_u64(ab_ctx *c, ab_view v, size_t at);
float ab_f32(ab_ctx *c, ab_view v, size_t at);
ab_view ab_sub(ab_ctx *c, ab_view v, size_t at, size_t n);

/* ---- the disc --------------------------------------------------------------------------------- */
ab_view ab_disc_file(ab_ctx *c, const char *path);      /* "MOVIE/E900.PSS"; case-insensitive */
int ab_disc_has(ab_ctx *c, const char *path);
/* a file's start sector, size and identifier path ("\\STREAM\\MUSIC.DAT;1"); exact-case match */
int ab_disc_entry(ab_ctx *c, const char *path, uint32_t *lsn, uint32_t *size, char *idpath, size_t n);
ab_view ab_elf(ab_ctx *c);                               /* the pinned boot ELF */
ab_view ab_extract(ab_ctx *c, const char *rel);         /* the decomp's extract/ names:
                                                            "chunk15/f07_id52.bin",
                                                            "OVERLAY/AREA11.BIN" */
int ab_extract_has(ab_ctx *c, const char *rel);
/* The files of one extract region in name order (what Path.glob('*.bin') sorted gives). */
int ab_extract_region_files(ab_ctx *c, const char *region, const char ***names);

/* ---- output ----------------------------------------------------------------------------------- */
/* rel is relative to the output folder (the port's assets/); folders are made as needed. */
void ab_write(ab_ctx *c, const char *rel, const void *p, size_t n);
void ab_write_buf(ab_ctx *c, const char *rel, const ab_buf *b);
void ab_writev(ab_ctx *c, const char *rel, const ab_view *parts, int nparts);
int ab_out_exists(ab_ctx *c, const char *rel);
ab_view ab_read_out(ab_ctx *c, const char *rel);        /* a file an earlier step wrote */
/* where ab_read_out would read rel (the output folder, else the reference tree), in the arena; NULL
   when it is in neither (not for memory paths). For a step that maps large files itself. */
const char *ab_out_find(ab_ctx *c, const char *rel);
const char *ab_out_dir(ab_ctx *c);
/* The memory folder: a path that starts with "mem:" ("mem:area03x/assets/tree/03_1/sub1/scene.txt")
   names a scratch file kept in the step's arena. ab_write stores it, ab_read_out / ab_out_exists
   read it, nothing reaches the disk or the --log, and it is gone when the step ends. The builder's
   scratch trees (the Python's files under the port's build/) live here: "mem:X" stands for build/X. */
#define AB_MEM "mem:"
int ab_is_mem(const char *rel);
/* the memory files whose path starts with prefix, in name order */
int ab_mem_list(ab_ctx *c, const char *prefix, const char ***names);
/* the files under dir (an earlier step's folder) in the output folder and, when one step is tested
   alone, the reference tree: paths relative to dir, each once, in PurePosixPath order (what
   sorted(Path.rglob('*')) gives); a missing folder lists nothing */
int ab_out_list(ab_ctx *c, const char *dir, const char ***names);
/* the same, of the output folder alone (what this run's earlier steps wrote) */
int ab_out_list_here(ab_ctx *c, const char *dir, const char ***names);
/* PurePosixPath order (the parts compared one by one), in place */
void ab_path_sort(const char **v, int n);
const char *ab_step_name(ab_ctx *c);                    /* the running step's recipe name */

/* ---- hashes (hex, lower case, into out) ------------------------------------------------------- */
void ab_sha1(const void *p, size_t n, uint8_t out[20]);
void ab_sha256(const void *p, size_t n, uint8_t out[32]);
void ab_md5(const void *p, size_t n, uint8_t out[16]);
char *ab_hex(ab_ctx *c, const uint8_t *p, size_t n);
char *ab_sha256_hex(ab_ctx *c, const void *p, size_t n);
char *ab_sha1_hex(ab_ctx *c, const void *p, size_t n);

/* ---- JSON in Python's json.dumps byte format -------------------------------------------------- */
typedef struct ab_json ab_json;
ab_json *ab_j_obj(ab_ctx *c);
ab_json *ab_j_arr(ab_ctx *c);
ab_json *ab_j_str(ab_ctx *c, const char *s);
ab_json *ab_j_int(ab_ctx *c, int64_t v);
ab_json *ab_j_uint(ab_ctx *c, uint64_t v);
ab_json *ab_j_num(ab_ctx *c, double v);                 /* a Python float: repr() */
ab_json *ab_j_bool(ab_ctx *c, int v);
ab_json *ab_j_null(ab_ctx *c);
ab_json *ab_j_set(ab_json *obj, const char *key, ab_json *v);   /* returns obj; keeps order */
ab_json *ab_j_push(ab_json *arr, ab_json *v);                   /* returns arr */
ab_json *ab_j_get(ab_json *obj, const char *key);
/* indent < 0: json.dumps default (", " and ": "); indent >= 0: indent=N.
   sort_keys as json.dumps. ensure_ascii is always on (the default). */
void ab_json_dump(ab_buf *b, const ab_json *v, int indent, int sort_keys);
/* json.dumps with separators=(item_sep, key_sep) and no indent */
void ab_json_dump_sep(ab_buf *b, const ab_json *v, const char *item_sep, const char *key_sep, int sort_keys);
/* parse JSON text (the embedded committed tables, earlier steps' reports) */
ab_json *ab_json_parse(ab_ctx *c, const char *text, size_t n);
size_t ab_j_len(const ab_json *j);                       /* array/object member count */
ab_json *ab_j_at(const ab_json *j, size_t i);            /* i-th member value */
const char *ab_j_key(const ab_json *j, size_t i);
int64_t ab_j_as_int(const ab_json *j);
double ab_j_as_num(const ab_json *j);
const char *ab_j_as_str(const ab_json *j);
int ab_j_is_num(const ab_json *j);                       /* a JSON float (has . or e) */
int ab_j_is_null(const ab_json *j);
/* a committed non-disc data file embedded at build time (tools/assetbuild/gen_data.py), by its
   repository path, e.g. "tools/boot_constants_runs.json"; fails if absent */
ab_json *ab_data_json(ab_ctx *c, const char *repo_path);

/* Python's sum() over floats (CPython 3.12+: compensated, Neumaier; 0 for none) */
double ab_py_sum(const double *x, int n);

/* Python repr(float) */
void ab_py_float(ab_buf *b, double v);
char *ab_py_float_str(ab_ctx *c, double v);

#endif
