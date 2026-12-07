/* ab_tex.h - textures decoded from rebuilt GS local memory by their TEX0 register value, the
 * residency check, TEX0 sets with their users, and the EMOT layout (the port's
 * tools/export_object_textures.py decode / disc_texels / emot, export_disc_textures_gs.Residency). */
#ifndef AB_TEX_H
#define AB_TEX_H
#include "ab.h"
#include "ab_gsworld.h"

#define AB_CLD_MASK (~(7ull << 61))
#define AB_PSMT8 0x13
#define AB_PSMT4 0x14

typedef struct { int tbp, tbw, psm, tw, th, tcc, tfx, cbp, cpsm, csm, csa; } ab_tex0f;
ab_tex0f ab_tex0_fields(uint64_t t);

/* The texels of a PSMT8 / PSMT4 texture through its PSMCT32 CLUT (CSM1), as GS memory holds the
 * entries (R, G, B, raw alpha); width x height x 4 bytes, rows top-down. */
uint8_t *ab_tex_decode(ab_ctx *c, const uint8_t *lm, uint64_t t, size_t *n);
/* form bits: ALPHA2 scales the CLUT alpha 0..0x80 to 0..255 (min 255; clut_pair's "PNG-ready"
   alpha), VFLIP undoes the stored v-flip, T4_ELSE reads any PSM but PSMT8 as PSMT4
   (export_object_textures.decode), T8_ELSE any PSM but PSMT4 as PSMT8 (export_native's texture
   blob). AB_TEX_UI is the decomp's export_ui.decode_token_lm. */
#define AB_TEXF_ALPHA2 2
#define AB_TEXF_VFLIP 4
#define AB_TEXF_T4_ELSE 8
#define AB_TEXF_T8_ELSE 16
#define AB_TEX_UI (AB_TEXF_ALPHA2 | AB_TEXF_VFLIP)
uint8_t *ab_tex_decode_as(ab_ctx *c, const uint8_t *lm, uint64_t t, int form, size_t *n);

/* Residency: the memory plus two probes with every block no replay wrote filled with 0x00 / 0xA5;
 * a decode is resident when all three agree. */
typedef struct { const uint8_t *lm; uint8_t *probe[2]; } ab_residency;
void ab_residency_init(ab_ctx *c, ab_residency *r, const ab_gsimg *g);
/* ab_tex_decode, failing when the texture reads a block no disc upload wrote */
uint8_t *ab_tex_resident(ab_ctx *c, const ab_residency *r, uint64_t t, int form, size_t *n);

/* {TEX0: set of user labels} */
#define AB_TEXSET_LABELS 4096
typedef struct { uint64_t tex0; uint64_t mask[AB_TEXSET_LABELS / 64]; int alive; } ab_texent;
typedef struct {
    ab_ctx *c;
    const char *labels[AB_TEXSET_LABELS];
    int nlabels;
    ab_texent *e;
    int n, cap;
    int *slot;      /* open-addressing index into e, -1 empty */
    int nslot;
} ab_texset;
void ab_texset_init(ab_texset *s, ab_ctx *c);
int ab_texset_label(ab_texset *s, const char *name);    /* interned */
void ab_texset_add(ab_texset *s, uint64_t t, int label);
/* the live entries sorted by TEX0 */
int ab_texset_sorted(ab_texset *s, ab_texent ***out);
/* an entry's labels sorted as Python sorts strings, as a JSON array */
ab_json *ab_texset_users(ab_texset *s, const ab_texent *e);
int ab_texset_only(const ab_texset *s, const ab_texent *e, int label);
int ab_texset_any_not_prefixed(const ab_texset *s, const ab_texent *e, const char *prefix);

/* the EMOT file of the entries (sorted by TEX0) and their texels */
void ab_emot(ab_buf *out, ab_texent **e, uint8_t **texels, size_t *sizes, int n);

#endif
