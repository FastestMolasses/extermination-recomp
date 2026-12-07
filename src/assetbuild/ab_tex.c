/* ab_tex.c - see ab_tex.h. GS local-memory layout: Sony GS User's Manual (PSMT8 / PSMT4 pages,
 * CLUT storage mode CSM1). */
#include "ab_tex.h"
#include "ab_gs.h"
#include <stdlib.h>
#include <string.h>

/* CLUT16 (PSMT4) entry k lives in word CLUT16_WORD[k] of the CLUT block */
static const int CLUT16_WORD[16] = {0, 1, 4, 5, 8, 9, 12, 13, 2, 3, 6, 7, 10, 11, 14, 15};

ab_tex0f ab_tex0_fields(uint64_t t)
{
    ab_tex0f f;
    f.tbp = (int)(t & 0x3FFF);
    f.tbw = (int)((t >> 14) & 0x3F);
    f.psm = (int)((t >> 20) & 0x3F);
    f.tw = (int)((t >> 26) & 0xF);
    f.th = (int)((t >> 30) & 0xF);
    f.tcc = (int)((t >> 34) & 1);
    f.tfx = (int)((t >> 35) & 3);
    f.cbp = (int)((t >> 37) & 0x3FFF);
    f.cpsm = (int)((t >> 51) & 0xF);
    f.csm = (int)((t >> 55) & 1);
    f.csa = (int)((t >> 56) & 0x1F);
    return f;
}

uint8_t *ab_tex_decode(ab_ctx *c, const uint8_t *lm, uint64_t t, size_t *n)
{
    return ab_tex_decode_as(c, lm, t, 0, n);
}

uint8_t *ab_tex_decode_as(ab_ctx *c, const uint8_t *lm, uint64_t t, int form, size_t *n)
{
    ab_tex0f f = ab_tex0_fields(t);
    if (f.tw > 10 || f.th > 10)
        ab_fail(c, "TEX0 %#llx: %dx%d texels", (unsigned long long)t, 1 << f.tw, 1 << f.th);
    int w = 1 << f.tw, h = 1 << f.th, ppr = f.tbw * 64 / 128;
    if (ppr < 1)
        ppr = 1;
    uint8_t pal[1024];
    int t8 = f.psm == AB_PSMT8 || ((form & AB_TEXF_T8_ELSE) && f.psm != AB_PSMT4);
    int t4 = !t8 && (f.psm == AB_PSMT4 || (form & AB_TEXF_T4_ELSE));
    if (t8) {
        if ((size_t)f.cbp * 256 + 1024 > AB_GS_LOCALMEM)
            ab_fail(c, "TEX0 %#llx: the CLUT runs past GS memory", (unsigned long long)t);
        ab_gs_clut256(lm, (uint32_t)f.cbp, pal);
    } else if (t4) {
        if ((size_t)f.cbp * 256 + 64 > AB_GS_LOCALMEM)
            ab_fail(c, "TEX0 %#llx: the CLUT runs past GS memory", (unsigned long long)t);
        const uint8_t *blk = lm + (size_t)f.cbp * 256;
        for (int k = 0; k < 16; k++)
            memcpy(pal + 4 * k, blk + 4 * CLUT16_WORD[k], 4);
    } else {
        ab_fail(c, "TEX0 %#llx: PSM %#x is not PSMT8 / PSMT4", (unsigned long long)t, f.psm);
    }
    if (form & AB_TEXF_ALPHA2)
        for (int k = 3; k < (t8 ? 1024 : 64); k += 4)
            pal[k] = pal[k] >= 0x80 ? 255 : (uint8_t)(pal[k] * 2);
    uint8_t *out = ab_alloc(c, (size_t)w * h * 4);
    uint8_t *o = out;
    for (int yy = 0; yy < h; yy++)
        for (int x = 0; x < w; x++, o += 4) {
            int y = (form & AB_TEXF_VFLIP) ? h - 1 - yy : yy;
            unsigned i;
            if (t8) {
                i = lm[((uint32_t)f.tbp * 256 + ab_gs_psmt8_byte(x, y, ppr)) & 0x3FFFFF];
            } else {
                uint32_t a = (uint32_t)f.tbp * 512 + ab_gs_psmt4_nibble(x, y, ppr);
                uint8_t b = lm[(a >> 1) & 0x3FFFFF];
                i = (a & 1) ? (b >> 4) & 0xF : b & 0xF;
            }
            memcpy(o, pal + 4 * i, 4);
        }
    *n = (size_t)w * h * 4;
    return out;
}

void ab_residency_init(ab_ctx *c, ab_residency *r, const ab_gsimg *g)
{
    static const uint8_t fills[2] = {0x00, 0xA5};
    r->lm = g->lm;
    for (int k = 0; k < 2; k++) {
        r->probe[k] = ab_alloc(c, AB_GS_LOCALMEM);
        memcpy(r->probe[k], g->lm, AB_GS_LOCALMEM);
        for (size_t b = 0; b < AB_GS_BLOCKS; b++)
            if (!g->covered[b])
                memset(r->probe[k] + b * 256, fills[k], 256);
    }
}

uint8_t *ab_tex_resident(ab_ctx *c, const ab_residency *r, uint64_t t, int form, size_t *n)
{
    size_t n0, n1;
    uint8_t *out = ab_tex_decode_as(c, r->lm, t, form, n);
    uint8_t *p0 = ab_tex_decode_as(c, r->probe[0], t, form, &n0);
    uint8_t *p1 = ab_tex_decode_as(c, r->probe[1], t, form, &n1);
    if (memcmp(out, p0, *n) || memcmp(out, p1, *n))
        ab_fail(c, "TEX0 %#018llx: reads GS blocks no disc upload of the route writes",
                (unsigned long long)t);
    return out;
}

/* ---- TEX0 sets ---- */

void ab_texset_init(ab_texset *s, ab_ctx *c)
{
    memset(s, 0, sizeof *s);
    s->c = c;
    s->nslot = 1024;
    s->slot = ab_alloc(c, sizeof(int) * (size_t)s->nslot);
    for (int i = 0; i < s->nslot; i++)
        s->slot[i] = -1;
}

int ab_texset_label(ab_texset *s, const char *name)
{
    for (int i = 0; i < s->nlabels; i++)
        if (!strcmp(s->labels[i], name))
            return i;
    if (s->nlabels == AB_TEXSET_LABELS)
        ab_fail(s->c, "more than %d texture users", AB_TEXSET_LABELS);
    s->labels[s->nlabels] = ab_strdup(s->c, name);
    return s->nlabels++;
}

static uint32_t hash64(uint64_t t)
{
    t ^= t >> 33;
    t *= 0xff51afd7ed558ccdull;
    t ^= t >> 33;
    return (uint32_t)t;
}

void ab_texset_add(ab_texset *s, uint64_t t, int label)
{
    if ((s->n + 1) * 2 > s->nslot) {
        int ns = s->nslot * 2;
        int *slot = ab_alloc(s->c, sizeof(int) * (size_t)ns);
        for (int i = 0; i < ns; i++)
            slot[i] = -1;
        for (int k = 0; k < s->n; k++) {
            uint32_t h = hash64(s->e[k].tex0) & (uint32_t)(ns - 1);
            while (slot[h] >= 0)
                h = (h + 1) & (uint32_t)(ns - 1);
            slot[h] = k;
        }
        s->slot = slot;
        s->nslot = ns;
    }
    uint32_t h = hash64(t) & (uint32_t)(s->nslot - 1);
    while (s->slot[h] >= 0 && s->e[s->slot[h]].tex0 != t)
        h = (h + 1) & (uint32_t)(s->nslot - 1);
    if (s->slot[h] < 0) {
        if (s->n == s->cap) {
            s->cap = s->cap ? s->cap * 2 : 256;
            s->e = ab_realloc(s->c, s->e, sizeof(ab_texent) * (size_t)s->cap);
        }
        memset(&s->e[s->n], 0, sizeof s->e[s->n]);
        s->e[s->n].tex0 = t;
        s->e[s->n].alive = 1;
        s->slot[h] = s->n++;
    }
    s->e[s->slot[h]].mask[label >> 6] |= 1ull << (label & 63);
}

static int cmp_ent(const void *a, const void *b)
{
    uint64_t x = (*(ab_texent *const *)a)->tex0, y = (*(ab_texent *const *)b)->tex0;
    return x < y ? -1 : x > y;
}

int ab_texset_sorted(ab_texset *s, ab_texent ***out)
{
    ab_texent **v = ab_alloc(s->c, sizeof(*v) * (size_t)(s->n + 1));
    int m = 0;
    for (int i = 0; i < s->n; i++)
        if (s->e[i].alive)
            v[m++] = &s->e[i];
    qsort(v, (size_t)m, sizeof *v, cmp_ent);
    *out = v;
    return m;
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

ab_json *ab_texset_users(ab_texset *s, const ab_texent *e)
{
    const char *names[AB_TEXSET_LABELS];
    int m = 0;
    for (int i = 0; i < s->nlabels; i++)
        if (e->mask[i >> 6] >> (i & 63) & 1)
            names[m++] = s->labels[i];
    qsort(names, (size_t)m, sizeof names[0], cmp_str);
    ab_json *a = ab_j_arr(s->c);
    for (int i = 0; i < m; i++)
        ab_j_push(a, ab_j_str(s->c, names[i]));
    return a;
}

int ab_texset_only(const ab_texset *s, const ab_texent *e, int label)
{
    for (int i = 0; i < s->nlabels; i++)
        if ((e->mask[i >> 6] >> (i & 63) & 1) != (i == label))
            return 0;
    return 1;
}

int ab_texset_any_not_prefixed(const ab_texset *s, const ab_texent *e, const char *prefix)
{
    size_t n = strlen(prefix);
    for (int i = 0; i < s->nlabels; i++)
        if ((e->mask[i >> 6] >> (i & 63) & 1) && strncmp(s->labels[i], prefix, n))
            return 1;
    return 0;
}

void ab_emot(ab_buf *out, ab_texent **e, uint8_t **texels, size_t *sizes, int n)
{
    ab_put(out, "EMOT", 4);
    ab_put_u32(out, 1);
    ab_put_u32(out, (uint32_t)n);
    ab_put_u32(out, 0);
    size_t at = 0x10 + 24 * (size_t)n;
    for (int i = 0; i < n; i++) {
        ab_tex0f f = ab_tex0_fields(e[i]->tex0);
        ab_put_u64(out, e[i]->tex0);
        ab_put_u32(out, 1u << f.tw);
        ab_put_u32(out, 1u << f.th);
        ab_put_u32(out, (uint32_t)at);
        ab_put_u32(out, 0);
        at += sizes[i];
    }
    for (int i = 0; i < n; i++)
        ab_put(out, texels[i], sizes[i]);
}
