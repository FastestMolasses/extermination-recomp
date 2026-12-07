/* ab_json.c - JSON values written byte for byte as Python's json.dumps writes them, and Python's
 * repr(float) (the shortest digits that round-trip; fixed notation when the decimal exponent is
 * in [-4, 16), else d.ddde+XX). */
#include "ab.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { J_OBJ, J_ARR, J_STR, J_INT, J_UINT, J_NUM, J_BOOL, J_NULL };

struct ab_json {
    int kind;
    ab_ctx *c;
    const char *s;
    int64_t i;
    uint64_t u;
    double d;
    /* object / array members */
    const char **keys;
    ab_json **vals;
    size_t n, cap;
};

static ab_json *mk(ab_ctx *c, int kind)
{
    ab_json *j = ab_alloc(c, sizeof *j);
    j->kind = kind;
    j->c = c;
    return j;
}

ab_json *ab_j_obj(ab_ctx *c) { return mk(c, J_OBJ); }
ab_json *ab_j_arr(ab_ctx *c) { return mk(c, J_ARR); }
ab_json *ab_j_str(ab_ctx *c, const char *s) { ab_json *j = mk(c, J_STR); j->s = ab_strdup(c, s); return j; }
ab_json *ab_j_int(ab_ctx *c, int64_t v) { ab_json *j = mk(c, J_INT); j->i = v; return j; }
ab_json *ab_j_uint(ab_ctx *c, uint64_t v) { ab_json *j = mk(c, J_UINT); j->u = v; return j; }
ab_json *ab_j_num(ab_ctx *c, double v) { ab_json *j = mk(c, J_NUM); j->d = v; return j; }
ab_json *ab_j_bool(ab_ctx *c, int v) { ab_json *j = mk(c, J_BOOL); j->i = v != 0; return j; }
ab_json *ab_j_null(ab_ctx *c) { return mk(c, J_NULL); }

static void grow(ab_json *j)
{
    if (j->n < j->cap)
        return;
    j->cap = j->cap ? j->cap * 2 : 8;
    j->keys = ab_realloc(j->c, j->keys, j->cap * sizeof *j->keys);
    j->vals = ab_realloc(j->c, j->vals, j->cap * sizeof *j->vals);
}

ab_json *ab_j_set(ab_json *o, const char *key, ab_json *v)
{
    if (o->kind != J_OBJ)
        ab_fail(o->c, "json: set on a non-object");
    for (size_t i = 0; i < o->n; i++)
        if (!strcmp(o->keys[i], key)) {   /* Python dict: replace in place, keep order */
            o->vals[i] = v;
            return o;
        }
    grow(o);
    o->keys[o->n] = ab_strdup(o->c, key);
    o->vals[o->n++] = v;
    return o;
}

ab_json *ab_j_push(ab_json *a, ab_json *v)
{
    if (a->kind != J_ARR)
        ab_fail(a->c, "json: push on a non-array");
    grow(a);
    a->vals[a->n++] = v;
    return a;
}

ab_json *ab_j_get(ab_json *o, const char *key)
{
    for (size_t i = 0; i < o->n; i++)
        if (!strcmp(o->keys[i], key))
            return o->vals[i];
    return NULL;
}

/* ---- repr(float) ------------------------------------------------------------------------------- */

void ab_py_float(ab_buf *b, double v)
{
    if (isnan(v)) { ab_puts(b, "nan"); return; }
    if (isinf(v)) { ab_puts(b, v < 0 ? "-inf" : "inf"); return; }
    if (v == 0) { ab_puts(b, signbit(v) ? "-0.0" : "0.0"); return; }
    char tmp[64];
    int prec;
    for (prec = 1; prec <= 17; prec++) {
        snprintf(tmp, sizeof tmp, "%.*e", prec - 1, v);
        if (strtod(tmp, NULL) == v)
            break;
    }
    /* tmp = [-]d[.ddd]e[+-]XX : collect the digits and the exponent */
    const char *p = tmp;
    int neg = 0;
    if (*p == '-') { neg = 1; p++; }
    char digits[32];
    int nd = 0;
    while (*p && *p != 'e') {
        if (*p >= '0' && *p <= '9')
            digits[nd++] = *p;
        p++;
    }
    int e10 = atoi(p + 1);
    while (nd > 1 && digits[nd - 1] == '0')
        nd--;
    digits[nd] = 0;
    int decpt = e10 + 1;     /* value = 0.DIGITS x 10^decpt */
    if (neg)
        ab_put_u8(b, '-');
    if (decpt > -4 && decpt <= 16) {
        if (decpt <= 0) {
            ab_puts(b, "0.");
            for (int i = 0; i < -decpt; i++)
                ab_put_u8(b, '0');
            ab_put(b, digits, (size_t)nd);
        } else if (decpt >= nd) {
            ab_put(b, digits, (size_t)nd);
            for (int i = nd; i < decpt; i++)
                ab_put_u8(b, '0');
            ab_puts(b, ".0");
        } else {
            ab_put(b, digits, (size_t)decpt);
            ab_put_u8(b, '.');
            ab_put(b, digits + decpt, (size_t)(nd - decpt));
        }
    } else {
        ab_put_u8(b, (unsigned char)digits[0]);
        if (nd > 1) {
            ab_put_u8(b, '.');
            ab_put(b, digits + 1, (size_t)(nd - 1));
        }
        int x = decpt - 1;
        ab_printf(b, "e%c%02d", x < 0 ? '-' : '+', x < 0 ? -x : x);
    }
}

char *ab_py_float_str(ab_ctx *c, double v)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_py_float(&b, v);
    ab_put_u8(&b, 0);
    return (char *)b.p;
}

/* ---- dump -------------------------------------------------------------------------------------- */

static void put_str(ab_buf *b, const char *s)
{
    static const char hx[] = "0123456789abcdef";
    ab_put_u8(b, '"');
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        unsigned ch = *p;
        uint32_t cp;
        int len;
        if (ch < 0x80) { cp = ch; len = 1; }
        else if ((ch & 0xE0) == 0xC0) { cp = ch & 0x1F; len = 2; }
        else if ((ch & 0xF0) == 0xE0) { cp = ch & 0x0F; len = 3; }
        else { cp = ch & 0x07; len = 4; }
        for (int k = 1; k < len; k++)
            cp = cp << 6 | (p[k] & 0x3F);
        p += len;
        switch (cp) {
        case '"': ab_puts(b, "\\\""); continue;
        case '\\': ab_puts(b, "\\\\"); continue;
        case '\n': ab_puts(b, "\\n"); continue;
        case '\r': ab_puts(b, "\\r"); continue;
        case '\t': ab_puts(b, "\\t"); continue;
        case '\b': ab_puts(b, "\\b"); continue;
        case '\f': ab_puts(b, "\\f"); continue;
        default: break;
        }
        if (cp >= 0x20 && cp < 0x7F) {
            ab_put_u8(b, cp);
            continue;
        }
        uint32_t units[2];
        int nu = 1;
        if (cp >= 0x10000) {
            cp -= 0x10000;
            units[0] = 0xD800 | (cp >> 10);
            units[1] = 0xDC00 | (cp & 0x3FF);
            nu = 2;
        } else
            units[0] = cp;
        for (int k = 0; k < nu; k++) {
            char e[7] = { '\\', 'u', hx[units[k] >> 12 & 15], hx[units[k] >> 8 & 15], hx[units[k] >> 4 & 15], hx[units[k] & 15], 0 };
            ab_puts(b, e);
        }
    }
    ab_put_u8(b, '"');
}

typedef struct { const char *item, *key; int indent, sort; } dump_opts;

static void newline(ab_buf *b, const dump_opts *o, int level)
{
    ab_put_u8(b, '\n');
    for (int i = 0; i < o->indent * level; i++)
        ab_put_u8(b, ' ');
}

static const char **sort_ctx_keys;
static int idx_cmp(const void *a, const void *b)
{
    return strcmp(sort_ctx_keys[*(const size_t *)a], sort_ctx_keys[*(const size_t *)b]);
}

static void dump(ab_buf *b, const ab_json *v, const dump_opts *o, int level)
{
    switch (v->kind) {
    case J_STR: put_str(b, v->s); return;
    case J_INT: ab_printf(b, "%lld", (long long)v->i); return;
    case J_UINT: ab_printf(b, "%llu", (unsigned long long)v->u); return;
    case J_BOOL: ab_puts(b, v->i ? "true" : "false"); return;
    case J_NULL: ab_puts(b, "null"); return;
    case J_NUM:
        if (isnan(v->d)) ab_puts(b, "NaN");
        else if (isinf(v->d)) ab_puts(b, v->d < 0 ? "-Infinity" : "Infinity");
        else ab_py_float(b, v->d);
        return;
    case J_ARR:
    case J_OBJ: {
        int obj = v->kind == J_OBJ;
        if (!v->n) {
            ab_puts(b, obj ? "{}" : "[]");
            return;
        }
        size_t *order = ab_alloc(v->c, v->n * sizeof *order);
        for (size_t i = 0; i < v->n; i++)
            order[i] = i;
        if (obj && o->sort) {
            /* stable insertion sort by key (keys are unique) */
            sort_ctx_keys = v->keys;
            qsort(order, v->n, sizeof *order, idx_cmp);
        }
        ab_put_u8(b, obj ? '{' : '[');
        for (size_t k = 0; k < v->n; k++) {
            size_t i = order[k];
            if (k)
                ab_puts(b, o->item);
            if (o->indent >= 0)
                newline(b, o, level + 1);
            if (obj) {
                put_str(b, v->keys[i]);
                ab_puts(b, o->key);
            }
            dump(b, v->vals[i], o, level + 1);
        }
        if (o->indent >= 0)
            newline(b, o, level);
        ab_put_u8(b, obj ? '}' : ']');
        return;
    }
    }
}

void ab_json_dump(ab_buf *b, const ab_json *v, int indent, int sort_keys)
{
    dump_opts o = { indent >= 0 ? "," : ", ", ": ", indent, sort_keys };
    dump(b, v, &o, 0);
}

void ab_json_dump_sep(ab_buf *b, const ab_json *v, const char *item_sep, const char *key_sep, int sort_keys)
{
    dump_opts o = { item_sep, key_sep, -1, sort_keys };
    dump(b, v, &o, 0);
}
