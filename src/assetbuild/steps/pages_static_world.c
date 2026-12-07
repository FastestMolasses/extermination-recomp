/* static_world (tools/export_static_world.py): scene_snow/static_world.emsw, the AREA11
 * static-object bank the word D_0028A5A0 points at (resource 0x44; the chunk15 concatenation from
 * 0x304000, its extent read from the bank's own entry table) and the .data block 0x00253560 + 0x90
 * of the pinned boot ELF that 001E1E60 uploads.
 *
 * The Python checks the disc's resource table (D_0028A490[0x44] is the bank address and the AREA11
 * load leaves exactly these bytes there); both checks are ported. Its --verify-ram pass compares
 * the developers' recorded EE RAM captures with the bank; a player's machine has none and the
 * output does not depend on it, so it is not ported (docs/NATIVE_ASSETS.md, "Proof"). */
#include "../ab.h"
#include "../ab_audio.h"
#include "../ab_restab.h"
#include "../ab_texsrc.h"
#include <string.h>

#define SW_BANK_ADDRESS 0x01516F40u
#define SW_CONCAT_OFFSET 0x304000u      /* f12_id44.bin + 0x123000 */
#define SW_DATA_BLOCK 0x00253560u
#define SW_DATA_SIZE 0x90u

void step_static_world(ab_ctx *c)
{
    ab_view cat = ab_chunk15(c);
    uint32_t n;
    size_t span = ab_static_bank_extent(c, cat, SW_CONCAT_OFFSET, &n, NULL);
    ab_view bank = ab_sub(c, cat, SW_CONCAT_OFFSET, span);
    /* elf_block: inside the loadable section (file 0x300 .. 0x175E00) */
    if (SW_DATA_BLOCK - 0x100000u + 0x300u + SW_DATA_SIZE > 0x175E00u)
        ab_fail(c, "%#x: outside the loadable section", SW_DATA_BLOCK);
    const uint8_t *data = ab_elf_va(c, SW_DATA_BLOCK, SW_DATA_SIZE);

    /* *D_0028A5A0 = D_0028A490[0x44], the AREA11 load's relocated slot, and the bytes that load
       leaves there must be this bank */
    ab_restab t;
    ab_restab_build(c, &t, 11, 0, -1);
    if (t.words[0x44] != SW_BANK_ADDRESS)
        ab_fail(c, "D_0028A490[0x44] from the disc is %#x, not %#x", t.words[0x44], SW_BANK_ADDRESS);
    if (memcmp(ab_restab_resident(c, &t, SW_BANK_ADDRESS, span).p, bank.p, span))
        ab_fail(c, "the AREA11 load leaves other bytes at the bank address than the extract");

    /* serialize: 'EMSW', version 1, two blocks, the bank address; the table; the 16-aligned blocks */
    struct { uint32_t address; const uint8_t *p; size_t n; } blocks[2] = {
        { SW_BANK_ADDRESS, bank.p, span },
        { SW_DATA_BLOCK, data, SW_DATA_SIZE },
    };
    ab_buf out;
    ab_buf_init(&out, c);
    ab_put(&out, "EMSW", 4);
    ab_put_u32(&out, 1);
    ab_put_u32(&out, 2);
    ab_put_u32(&out, SW_BANK_ADDRESS);
    size_t at = 0x10 + 0x10 * 2;
    for (int i = 0; i < 2; i++) {
        ab_put_u32(&out, blocks[i].address);
        ab_put_u32(&out, (uint32_t)blocks[i].n);
        ab_put_u32(&out, (uint32_t)at);
        ab_put_u32(&out, 0);
        at += (blocks[i].n + 15) & ~(size_t)15;
    }
    for (int i = 0; i < 2; i++) {
        ab_put(&out, blocks[i].p, blocks[i].n);
        ab_put_zero(&out, (16 - blocks[i].n % 16) % 16);
    }
    ab_write_buf(c, "scene_snow/static_world.emsw", &out);
}
