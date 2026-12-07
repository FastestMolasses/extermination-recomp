/* ab_text.c - see ab_text.h */
#include "ab_text.h"
#include <string.h>

int ab_starts(const char *s, const char *prefix) { return !strncmp(s, prefix, strlen(prefix)); }

void ab_lines_init(ab_lines *L, ab_ctx *c)
{
    L->c = c;
    L->n = 0;
    L->cap = 64;
    L->l = ab_alloc(c, L->cap * sizeof *L->l);
}

void ab_lines_push(ab_lines *L, const char *s) { ab_lines_insert(L, L->n, s); }

void ab_lines_insert(ab_lines *L, size_t at, const char *s)
{
    if (L->n == L->cap) {
        L->cap *= 2;
        L->l = ab_realloc(L->c, L->l, L->cap * sizeof *L->l);
    }
    if (at > L->n)
        at = L->n;
    memmove(L->l + at + 1, L->l + at, (L->n - at) * sizeof *L->l);
    L->l[at] = ab_strdup(L->c, s);
    L->n++;
}

void ab_lines_remove(ab_lines *L, size_t at)
{
    if (at >= L->n)
        return;
    memmove(L->l + at, L->l + at + 1, (L->n - at - 1) * sizeof *L->l);
    L->n--;
}

void ab_lines_split(ab_lines *L, ab_ctx *c, const uint8_t *p, size_t n)
{
    ab_lines_init(L, c);
    size_t pos = 0;
    while (pos < n) {
        size_t e = pos;
        while (e < n && p[e] != '\n' && p[e] != '\r')
            e++;
        char *s = ab_alloc(c, e - pos + 1);
        memcpy(s, p + pos, e - pos);
        if (L->n == L->cap) {
            L->cap *= 2;
            L->l = ab_realloc(c, L->l, L->cap * sizeof *L->l);
        }
        L->l[L->n++] = s;
        if (e < n && p[e] == '\r' && e + 1 < n && p[e + 1] == '\n')
            e++;
        pos = e + 1;
    }
}

void ab_lines_read(ab_lines *L, ab_ctx *c, const char *rel)
{
    ab_view v = ab_read_out(c, rel);
    ab_lines_split(L, c, v.p, v.n);
}

long ab_lines_find_prefix(const ab_lines *L, const char *const *prefixes, int n)
{
    for (size_t i = 0; i < L->n; i++)
        for (int k = 0; k < n; k++)
            if (ab_starts(L->l[i], prefixes[k]))
                return (long)i;
    return -1;
}

size_t ab_lines_drop_prefix(ab_lines *L, const char *const *prefixes, int n)
{
    size_t w = 0, dropped = 0;
    for (size_t i = 0; i < L->n; i++) {
        int hit = 0;
        for (int k = 0; k < n && !hit; k++)
            hit = ab_starts(L->l[i], prefixes[k]);
        if (hit)
            dropped++;
        else
            L->l[w++] = L->l[i];
    }
    L->n = w;
    return dropped;
}

void ab_lines_join(const ab_lines *L, ab_buf *b)
{
    for (size_t i = 0; i < L->n; i++) {
        if (i)
            ab_put_u8(b, '\n');
        ab_puts(b, L->l[i]);
    }
    ab_put_u8(b, '\n');
}

void ab_lines_write(const ab_lines *L, const char *rel)
{
    ab_buf b;
    ab_buf_init(&b, L->c);
    ab_lines_join(L, &b);
    ab_write_buf(L->c, rel, &b);
}
