/* ab_texsrc.h - TEX0 sources shared by the texture steps: the block / face model scans of the
 * port's tools/export_object_textures.py (block_tex0, face_tex0, player_tex0),
 * export_world_models.model_record and export_page_textures.tex0_set. Each adds
 * {TEX0 with CLD cleared: label} to a TEX0 set. */
#ifndef AB_TEXSRC_H
#define AB_TEXSRC_H
#include "ab.h"
#include "ab_tex.h"

#define BLOCK_QWORDS 0x82u
#define FACE_BLOCK_QWORDS 0x163u
#define OVERLAY_VADDR 0x823500u

/* export_world_models.model_record: the block count, checked; *bytes = skeleton + 0x50 bones */
uint32_t ab_model_record(ab_ctx *c, ab_view d, size_t off, int ident, size_t *bytes);
/* every vertex TEX0 of the blocks of the model at off (no checks, as the Python) */
void ab_block_tex0(ab_ctx *c, ab_texset *s, ab_view d, size_t off, uint32_t blocks, const char *label);
/* every vertex TEX0 of the face resource at off (block layout checked) */
void ab_face_tex0(ab_ctx *c, ab_texset *s, ab_view d, size_t off, const char *label);
/* player_tex0: the player 0x3b, the library's equipment / item / roger equipment / shot / break
   models, Roger's model and face, Dennis's face */
void ab_player_tex0(ab_ctx *c, ab_texset *s);
/* tex0_set(elf, AREA11 overlay): the chain page's producers */
void ab_page_tex0(ab_ctx *c, ab_texset *s, ab_view ov);

/* the chunk15 files f00..fNN concatenated (export_props' "chunk15 concat view": the AREA11 model
   table at +0x123000, the static-object bank at +0x304000) */
ab_view ab_chunk15(ab_ctx *c);
/* export_static_world.bank_extent: the span (rounded up to 16) of the static-object bank at
   cat + base (entry 0 a table, entries 1..n-1 objects of 0x820-byte blocks); *n = the entry count
   and, when offs is given, *offs = each entry's offset from base */
size_t ab_static_bank_extent(ab_ctx *c, ab_view cat, size_t base, uint32_t *n, uint32_t **offs);

#endif
