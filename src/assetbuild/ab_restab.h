/* ab_restab.h - the resource table D_0028A490 after a New Game into an area, rebuilt from the
 * disc's INDEX.IDX descriptors with the loaders' own rules (the port's
 * tools/export_disc_textures_gs.py ResourceTable; docs/DISC_ONLY.md "disc-foundation"). */
#ifndef AB_RESTAB_H
#define AB_RESTAB_H
#include "ab.h"

#define AB_RT_WORDS 0xAF
#define AB_RT_TABLE 0x0028A490u
#define AB_RT_MAXLOADS 16

typedef struct {
    const uint8_t *raw;      /* the 0x100 top block or a 0x70 nested block */
    uint32_t room;           /* 0x100 or 0x70: the bytes the block's fields may use */
    uint32_t offset, size, b_count, resident, files;
    uint16_t first, count;
} ab_block;

typedef struct {
    int sector;
    uint32_t base, size;
    int has_block;
    ab_block block;
    /* an area sound bank 001FF590(0xAB / 0xAC, 0) read before the load: entry 0 at bank_at, up to
       bank_end, from DATA.DAT offset bank_src */
    int has_bank;
    uint32_t bank_at, bank_end;
    uint64_t bank_src;
} ab_load;

typedef struct {
    uint32_t words[AB_RT_WORDS];
    ab_load loads[AB_RT_MAXLOADS];
    int nloads;
    uint32_t new_game_73c;
    uint32_t c734, c738, c73c, c740, c744, c748;
    int area, sub;
} ab_restab;

ab_view ab_index_descriptor(ab_ctx *c, int sector);          /* INDEX.IDX sector (0x800 bytes) */
ab_view ab_data_read(ab_ctx *c, uint64_t offset, size_t n);   /* DATA.DAT bytes */
ab_block ab_top_block(ab_ctx *c, int sector);
ab_block ab_nested_block(ab_ctx *c, int sector, int sub);
uint32_t ab_bank_end(const uint8_t *head, uint32_t address);
/* cursor73c < 0: the New Game value */
void ab_restab_build(ab_ctx *c, ab_restab *t, int area, int sub, int64_t cursor73c);
ab_view ab_restab_resident(ab_ctx *c, const ab_restab *t, uint32_t address, size_t n);
/* 32 MB EE RAM: the ELF's LOAD segment, each load's resident region in load order, the words */
uint8_t *ab_first_level_memory(ab_ctx *c, const ab_restab *t);
/* tools/disc_capture.DiscCapture's RAM: the ELF's LOAD segment; per load its bank header, then its
   resident region; the words; D_00810700..04 (area, sub latched when nested, entry); the INDEX.IDX
   sector at D_00289BC0; the area overlay at the arena and its zeroed bss */
uint8_t *ab_disc_capture_memory(ab_ctx *c, const ab_restab *t, int entry);

#endif
