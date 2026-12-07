/* ab_status.c - helpers shared by the status-screen steps (ab_status.h). */
#include "ab_status.h"

static uint32_t table_word(ab_ctx *c, const ab_block *b, uint32_t i)
{
    size_t at = 0x20 + 8 * (size_t)(b->count + b->b_count) + 4 * (size_t)i;
    if (at + 4 > b->room)
        ab_fail(c, "pointer table runs past the block");
    return ab_rd_u32(b->raw + at);
}

void ab_status_module_slot(ab_ctx *c, const ab_block *b, uint32_t slot, uint32_t *region, uint32_t *size)
{
    for (uint32_t i = 0; i < b->files; i++) {
        uint32_t w = table_word(c, b, i);
        if (w >> 24 != slot)
            continue;
        uint32_t off = w & 0xFFFFFF, end = b->size - b->resident;
        int found = 0;
        for (uint32_t j = 0; j < b->files; j++) {
            uint32_t o = table_word(c, b, j) & 0xFFFFFF;
            if (o > off && (!found || o < end)) {
                end = o;
                found = 1;
            }
        }
        *region = b->resident + off;
        *size = end - off;
        return;
    }
    ab_fail(c, "no resource slot 0x%x", slot);
}

uint32_t ab_status_slot_offset(ab_ctx *c, const ab_block *b, uint32_t slot)
{
    uint32_t off = 0;
    int found = 0;
    for (uint32_t i = 0; i < b->files; i++) {
        uint32_t w = table_word(c, b, i);
        if (w >> 24 == slot) {
            off = w & 0xFFFFFF;
            found = 1;
        }
    }
    if (!found)
        ab_fail(c, "no resource slot 0x%x", slot);
    return off;
}

ab_view ab_status_slot_bytes(ab_ctx *c, int sector, uint32_t slot, uint64_t *offset)
{
    ab_block b = ab_top_block(c, sector);
    uint32_t region, size;
    ab_status_module_slot(c, &b, slot, &region, &size);
    if (offset)
        *offset = (uint64_t)b.offset + region;
    return ab_data_read(c, (uint64_t)b.offset + region, size);
}
