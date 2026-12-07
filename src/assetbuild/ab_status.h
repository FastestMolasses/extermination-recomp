/* ab_status.h - helpers shared by the status-screen steps (status_pages, status_map, ...): the
 * module loaders' resource slots read from the disc (the port's tools/export_disc_textures_gs.py
 * module_slot / Block.slot_entries). */
#ifndef AB_STATUS_H
#define AB_STATUS_H
#include "ab.h"
#include "ab_restab.h"

/* module_slot over a module's pointer table (descriptor entry count + b_count): the region offset
   of resource `slot` (resident + its entry offset) and its size, which runs to the next greater
   entry offset or the end of the resident region */
void ab_status_module_slot(ab_ctx *c, const ab_block *b, uint32_t slot, uint32_t *region, uint32_t *size);
/* dict(slot_entries(module table))[slot]: the entry offset (the last entry for the slot) */
uint32_t ab_status_slot_offset(ab_ctx *c, const ab_block *b, uint32_t slot);
/* the DATA.DAT bytes of resource `slot` of module `sector`; *offset gets their DATA.DAT offset */
ab_view ab_status_slot_bytes(ab_ctx *c, int sector, uint32_t slot, uint64_t *offset);

/* export_object_textures.tex0_set's kept set (labels kept; left-out forms dead), defined in
   steps/disc_textures.c */
#include "ab_tex.h"
void ab_object_tex0_fixed(ab_ctx *c, ab_texset *s);

#endif
