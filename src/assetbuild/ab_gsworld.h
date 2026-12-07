/* ab_gsworld.h - GS local memory rebuilt from the disc's texture uploads, as the loaders replay them
 * (the port's tools/export_disc_textures_gs.py GSImage / FirstLevel; the replay of one buffer is the
 * decomp's export_level._bg_section_chain / _bg_gs_upload). */
#ifndef AB_GSWORLD_H
#define AB_GSWORLD_H
#include "ab.h"

#define AB_GS_LOCALMEM (4u << 20)
#define AB_GS_BLOCKS (AB_GS_LOCALMEM / 256)

typedef struct {
    uint8_t *lm;        /* 4 MB */
    uint8_t *covered;   /* one byte per 256-byte GS block a replay wrote */
} ab_gsimg;

ab_gsimg ab_gs_new(ab_ctx *c);
ab_gsimg ab_gs_copy(ab_ctx *c, const ab_gsimg *g);
/* 00200830(buf): the VIF1 source chain at the start of buf, its DIRECT GIF data applied */
void ab_gs_upload(ab_ctx *c, ab_gsimg *g, ab_view buf);

/* one buffer replayed into GS memory with no coverage model (export_level._bg_gs_upload) */
void ab_gs_upload_raw(ab_ctx *c, uint8_t *lm, ab_view buf);
/* export_level.background_disc_localmem: the area's own uploads into empty GS memory */
uint8_t *ab_gs_area_localmem(ab_ctx *c, int area, int sub);
/* the same, with its (transfers, sections) lists: six words per transfer (DBP, DBW, DSAX, DSAY,
   RRW, RRH), two per DMA'd section (region offset, size) */
uint8_t *ab_gs_area_localmem_log(ab_ctx *c, int area, int sub, uint32_t **transfers, size_t *ntransfers,
                                 uint32_t **sections, size_t *nsections);

/* the loaders' steps (FirstLevel) */
void ab_fl_library(ab_ctx *c, ab_gsimg *g);                 /* 001FF1E0(0x1B)'s sections */
void ab_fl_library_slot(ab_ctx *c, ab_gsimg *g);            /* 00200830(D_0028A564), slot 0x35 */
void ab_fl_player_texture(ab_ctx *c, ab_gsimg *g, int mode, int costume);   /* 00200890 */
void ab_fl_area(ab_ctx *c, ab_gsimg *g, int area, int sub, int mode, int costume);   /* 001FFCD0 */
ab_gsimg ab_fl_world(ab_ctx *c, int area, int sub, int mode, int costume);
ab_gsimg ab_fl_page(ab_ctx *c, const ab_gsimg *g, int module);  /* 001FF830(module) */
ab_gsimg ab_fl_page_close(ab_ctx *c, const ab_gsimg *g, int mode, int costume);
/* the freeze-blob layout gs_vram.read_localmem reads: 425 zero bytes, the memory, 84 zero bytes */
void ab_gs_freeze(ab_ctx *c, const ab_gsimg *g, ab_buf *out);

#endif
