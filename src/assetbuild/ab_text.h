/* ab_text.h - text manifests as lists of lines (scene.txt and the like), with the Python
 * exporters' idioms: read_text().splitlines(), insert / filter by prefix, '\n'.join(lines) + '\n'. */
#ifndef AB_TEXT_H
#define AB_TEXT_H
#include "ab.h"

typedef struct {
    ab_ctx *c;
    char **l;
    size_t n, cap;
} ab_lines;

void ab_lines_init(ab_lines *L, ab_ctx *c);
/* str.splitlines() of an output file (\n, \r\n and \r end a line) */
void ab_lines_read(ab_lines *L, ab_ctx *c, const char *rel);
void ab_lines_split(ab_lines *L, ab_ctx *c, const uint8_t *p, size_t n);
void ab_lines_push(ab_lines *L, const char *s);
void ab_lines_insert(ab_lines *L, size_t at, const char *s);   /* list.insert (at clamped to n) */
void ab_lines_remove(ab_lines *L, size_t at);
/* the first line starting with any of the `n` prefixes, or -1 */
long ab_lines_find_prefix(const ab_lines *L, const char *const *prefixes, int n);
/* drop every line starting with any of the prefixes; returns the count dropped */
size_t ab_lines_drop_prefix(ab_lines *L, const char *const *prefixes, int n);
/* '\n'.join(lines) + '\n' */
void ab_lines_write(const ab_lines *L, const char *rel);
void ab_lines_join(const ab_lines *L, ab_buf *b);
int ab_starts(const char *s, const char *prefix);

#endif
