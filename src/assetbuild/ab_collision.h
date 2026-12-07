/* ab_collision.h - the decomp's tools/export_collision.py --node-class as a callable bake
 * (steps/collision.c): the extract files byte-concatenated in order, the EMCL bytes in `out`. With
 * `log` set, the exporter's printed lines up to the "wrote" line are pushed; the return value is the
 * rest of that line after the path ("(N bytes): ... bbox X[..] Y[..] Z[..]"). */
#ifndef AB_COLLISION_H
#define AB_COLLISION_H
#include "ab.h"
#include "ab_text.h"

const char *ab_collision_bake(ab_ctx *c, const char *const *files, int nfiles, ab_buf *out, ab_lines *log);
/* the same over bytes already gathered (export_area02_level.run_collision's grid section file) */
const char *ab_collision_bake_bytes(ab_ctx *c, const uint8_t *d, size_t n, ab_buf *out, ab_lines *log);
/* the same with export_area13_level's relaxed header scan (rank tables at a halfword-aligned
   offset, header at 0 only, when the strict scan finds none); its line is pushed first */
const char *ab_collision_bake_bytes_relaxed(ab_ctx *c, const uint8_t *d, size_t n, ab_buf *out, ab_lines *log);

#endif
