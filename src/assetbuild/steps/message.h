/* message.h - the message service's EMMD (tools/export_message_data.py), shared by message_data and
 * the per-area table steps (steps/tables_areas.c). Defined in steps/message_data.c. */
#ifndef AB_MESSAGE_H
#define AB_MESSAGE_H
#include "../ab.h"

typedef struct {
    uint32_t global_table, area_table;      /* D_00264DD0[0], D_00264DD0[area + 1] */
    uint32_t global_count, area_count, stream_rows;
    size_t global_bank, area_bank;          /* bytes */
} ab_emmd_info;

/* export_message_data.bank_extent: the bank at d + base, bounded by its own header */
ab_view ab_message_bank_extent(ab_ctx *c, ab_view d, size_t base);
/* export_message_data.export with AREA = area and the area bank `abank` (already bounded). With
   global_only (export_area22_tables.message_blob): D_00264DD0[area + 1] must be 0, and the file
   carries no area records and no area bank (abank is ignored). */
void ab_message_emmd(ab_ctx *c, int area, ab_view abank, int global_only, ab_buf *out, ab_emmd_info *info);

#endif
