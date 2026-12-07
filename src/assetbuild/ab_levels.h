/* ab_levels.h - report pieces the later area level exporters share (steps/levels_area.c): the
 * descriptors' relocation lists, the id-labelled load map and builder info as the reports print
 * them, the cell directory with export_area13_level.directory_span, cells.json's cells object. */
#ifndef AB_LEVELS_H
#define AB_LEVELS_H
#include "ab.h"
#include "ab_area.h"

typedef struct { uint32_t id, off; } ab_lv_reloc;

/* the descriptor's file list (+0x1C entries after the section table, id << 24 | offset) */
int ab_lv_relocs(ab_ctx *c, const uint8_t *d, uint32_t room, ab_lv_reloc **out);
const uint8_t *ab_lv_top(ab_ctx *c, const ab_level *lv);      /* INDEX.IDX sector area + 4 */
const uint8_t *ab_lv_nested(ab_ctx *c, const ab_level *lv);   /* its nested block of lv->sub */
/* {hex id: hex address}: the top list at D_0028A73C (and the nested list at D_0028A740), each word
   D_0028A490[id] checked; where/has receive the addresses by id */
ab_json *ab_lv_relocations_json(ab_ctx *c, const ab_level *lv, int nested, uint32_t where[256], int has[256]);
/* [{address, id, bytes, extracted_source, source_offset}]; source_dir: "chunkNN.nI/f.bin", else the
   file name alone */
ab_json *ab_lv_load_map_json(ab_ctx *c, const ab_level *lv, int source_dir);
/* the builder's info dict ({k: hex(v) if int else v}) */
ab_json *ab_lv_load_info_json(ab_ctx *c, const ab_level *lv);
ab_view ab_lv_cells(ab_ctx *c, const ab_level *lv, int span, ab_cells *cells);
ab_json *ab_lv_cells_json(ab_ctx *c, const ab_level *lv, ab_view cb, const ab_cells *cells, int flag_calls);

/* export_level.export_background (steps/disc_textures.c): the summary line's values and the disc
   upload replay's transfers (6 words each) and sections (2 words each) */
typedef struct {
    uint64_t tex0, clamp, tex1, test, zbuf;
    uint32_t w, h, rgbaq, prim;
    uint32_t *transfers, *sections;
    size_t ntransfers, nsections;
} ab_bg_info;
void ab_background_embg(ab_ctx *c, const uint8_t *ram, int area, int sub, ab_buf *b, ab_bg_info *info);

/* the level part of a _split step's scratch tree ("area03x", "area13x", "area15", "area19x",
   "area19s1"): export_area03x_level / 13x / 15 / 19x / 19s1 into mem:<tree>/assets/tree/ */
void ab_level_tree(ab_ctx *c, const char *tree);

#endif
