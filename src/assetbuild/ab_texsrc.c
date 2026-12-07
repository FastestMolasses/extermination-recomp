/* ab_texsrc.c - see ab_texsrc.h. */
#include "ab_texsrc.h"
#include <stdio.h>
#include <string.h>

static const int EQUIPMENT_IDS[] = {0x2F, 0x30, 0x40, 0x6D, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38,
                                    0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x6A};
static const int ITEM_IDS[] = {0x72};
static const int ROGER_EQUIPMENT_IDS[] = {0x6B};
static const int SHOT_IDS[] = {0x07, 0x08, 0x0B, 0x0D, 0x0E, 0x0F, 0x19};
static const int BREAK_IDS[] = {0x1C, 0x1E, 0x22};

/* export_world_models.model_record: the block count; *bytes = skeleton + 0x50 bones */
uint32_t ab_model_record(ab_ctx *c, ab_view d, size_t off, int ident, size_t *bytes)
{
    uint32_t blocks = ab_u32(c, d, off), qwc = ab_u32(c, d, off + 4), bones = ab_u32(c, d, off + 8),
             skel = ab_u32(c, d, off + 12);
    if (blocks < 1 || qwc != blocks * BLOCK_QWORDS || bones > 0xFF || skel != 0x40 + 16 * qwc)
        ab_fail(c, "model %#04x: header %u/%#x/%u/%#x is not a block model", ident, blocks, qwc, bones, skel);
    for (uint32_t b = 0; b < blocks; b++) {
        size_t blk = off + 0x40 + 16 * BLOCK_QWORDS * b, tl = blk + 16 * (BLOCK_QWORDS - 1);
        if (ab_u32(c, d, blk) || ab_u32(c, d, blk + 4) || ab_u32(c, d, blk + 8) != 0x01000404 ||
            ab_u32(c, d, blk + 12) != 0x6C808000 || ab_u32(c, d, tl) != (b ? 0x17000000u : 0x14000000u) ||
            ab_u32(c, d, tl + 4) || ab_u32(c, d, tl + 8) || ab_u32(c, d, tl + 12))
            ab_fail(c, "model %#04x block %u: VIF codes are not STCYCL + UNPACK 128 + MSCAL/MSCNT", ident, b);
    }
    if (bytes)
        *bytes = skel + 0x50u * bones;
    return blocks;
}

void ab_block_tex0(ab_ctx *c, ab_texset *s, ab_view d, size_t off, uint32_t blocks, const char *label)
{
    int l = ab_texset_label(s, label);
    for (uint32_t b = 0; b < blocks; b++) {
        size_t blk = off + 0x40 + 16 * BLOCK_QWORDS * b;
        for (int i = 0; i < 32; i++)
            ab_texset_add(s, ab_u64(c, d, blk + 16 + 64 * (size_t)i) & AB_CLD_MASK, l);
    }
}

void ab_face_tex0(ab_ctx *c, ab_texset *s, ab_view d, size_t off, const char *label)
{
    uint32_t blocks = ab_u32(c, d, off), w04 = ab_u32(c, d, off + 4);
    if (!(blocks > 0 && blocks < 0x100) || (w04 & 0xFFFF) != blocks * FACE_BLOCK_QWORDS)
        ab_fail(c, "%s: not a face resource (%u blocks, +0x04 %#x)", label, blocks, w04);
    int l = ab_texset_label(s, label);
    for (uint32_t b = 0; b < blocks; b++) {
        size_t blk = off + 0x40 + 16 * FACE_BLOCK_QWORDS * b;
        if (ab_u32(c, d, blk + 8) != 0x01000404 || ab_u32(c, d, blk + 12) != 0x6C008000 ||
            ab_u32(c, d, blk + 16 * 257 + 8) != 0x01000404 || ab_u32(c, d, blk + 16 * 257 + 12) != 0x6C608100)
            ab_fail(c, "%s: block %u is not UNPACK 256 + UNPACK 96", label, b);
        for (int i = 0; i < 32; i++) {
            size_t q = 11 * (size_t)i;
            ab_texset_add(s, ab_u64(c, d, blk + 16 * (q + (q < 256 ? 1 : 2))) & AB_CLD_MASK, l);
        }
    }
}

/* export_object_textures.player_tex0: the player, the equipment / item / shot / break library
   models, Roger's model and face, Dennis's face */
void ab_player_tex0(ab_ctx *c, ab_texset *s)
{
    /* player_tex0 */
    ab_view player = ab_extract(c, "chunk28/f00_id3b.bin");
    size_t pbytes;
    uint32_t pblocks = ab_model_record(c, player, 0, 0x3B, &pbytes);
    if (pbytes > player.n)
        ab_fail(c, "chunk28/f00_id3b.bin: the model needs %#zx bytes, the file has %#zx", pbytes, player.n);
    ab_block_tex0(c, s, ab_sub(c, player, 0, pbytes), 0, pblocks, "player 0x3b");
    ab_view lib = ab_extract(c, "chunk27/f01_id37.bin");
    uint32_t lcount = ab_u32(c, lib, 0);
    static const struct { const char *kind; const int *ids; int n; } kinds[] = {
        {"equipment", EQUIPMENT_IDS, (int)(sizeof EQUIPMENT_IDS / sizeof EQUIPMENT_IDS[0])},
        {"item", ITEM_IDS, 1},
        {"roger equipment", ROGER_EQUIPMENT_IDS, 1},
        {"shot", SHOT_IDS, (int)(sizeof SHOT_IDS / sizeof SHOT_IDS[0])},
        {"break", BREAK_IDS, (int)(sizeof BREAK_IDS / sizeof BREAK_IDS[0])},
    };
    for (size_t k = 0; k < sizeof kinds / sizeof kinds[0]; k++)
        for (int j = 0; j < kinds[k].n; j++) {
            int id = kinds[k].ids[j];
            if ((uint32_t)id >= lcount)
                ab_fail(c, "chunk27/f01_id37.bin: %s id %#x outside the table (%u)", kinds[k].kind, id, lcount);
            int32_t o = (int32_t)ab_u32(c, lib, 4 + 4 * (size_t)id) >> 2 << 2;
            if (o < 0)
                ab_fail(c, "chunk27/f01_id37.bin: %s id %#x at a negative offset", kinds[k].kind, id);
            uint32_t blocks = ab_model_record(c, lib, (size_t)o, id, NULL);
            ab_block_tex0(c, s, lib, (size_t)o, blocks, ab_fmt(c, "%s 0x%x", kinds[k].kind, id));
        }
    ab_view roger = ab_extract(c, "chunk15/f18_id94.bin");
    ab_block_tex0(c, s, roger, 0x35000, ab_model_record(c, roger, 0x35000, 0x47, NULL), "roger 0x47");
    ab_face_tex0(c, s, roger, 0x86000, "roger face 0x88");
    ab_face_tex0(c, s, ab_extract(c, "chunk03/f16_id18.bin"), 0, "dennis face 0x18");
}

/* ---- export_page_textures.tex0_set: the chain page's producers ---- */

#define DECAL_TEX0 0x2004290511322469ull
#define MARKER_TEX0 0x20045B0599421EF0ull
#define DOT_TEX0 0x20045BA5154222DCull
#define CABLE_SPRITE_TEX0 0x20045B2599421E98ull
#define CABLE_STRIP_TEX0 0x20045D8555422188ull
#define WEATHER_DESCRIPTOR 0x00255170u
#define FLAME_FILE_OFFSET 0x4E40u

static void page_add(ab_texset *s, uint64_t t, const char *label)
{
    ab_texset_add(s, t & AB_CLD_MASK, ab_texset_label(s, label));
}

void ab_page_tex0(ab_ctx *c, ab_texset *s, ab_view ov)
{
    static const uint64_t RING[3] = {0x20040F8555322078ull, 0x200418851532218Cull, 0x2004108555322080ull};
    static const uint64_t FLARE[2] = {0x20045D05554221F6ull, 0x20048D0599422050ull};
    static const uint32_t EXTRA_BLOCKS[] = {0x002560D0, 0x00256160, 0x00255620, 0x002561F0, 0x00255590,
                                            0x00268480, 0x00268510, 0x00255320};
    ab_view elf = ab_elf(c);
    if (ov.n < 12 || memcmp(ov.p, "MWo3", 4) || ab_u32(c, ov, 8) != OVERLAY_VADDR)
        ab_fail(c, "extract/OVERLAY/AREA11.BIN: not the AREA11 overlay at 0x823500");
    uint32_t blocks[1 + 8 + 8];
    int nb = 0;
    blocks[nb++] = 0x00253670;
    for (int k = 0; k < 8; k++)
        blocks[nb++] = 0x002565E0 + 0x90 * (uint32_t)k;
    for (size_t k = 0; k < sizeof EXTRA_BLOCKS / sizeof EXTRA_BLOCKS[0]; k++)
        blocks[nb++] = EXTRA_BLOCKS[k];
    for (int k = 0; k < nb; k++)
        page_add(s, ab_u64(c, elf, blocks[k] + 0x70 - 0x100000 + 0x300),
                 ab_fmt(c, "001CFBE0 source 0x%08x", blocks[k]));
    page_add(s, ab_u64(c, elf, WEATHER_DESCRIPTOR + 0x70 - 0x100000 + 0x300),
             ab_fmt(c, "001CFFE0 weather descriptor 0x%08x", WEATHER_DESCRIPTOR));
    page_add(s, ab_u64(c, ov, FLAME_FILE_OFFSET + 0x70), "001D04B0 flame descriptor 0x00828340");
    page_add(s, DECAL_TEX0, "001F8D30 decal");
    page_add(s, MARKER_TEX0, "001F4D40 / 001F4BF0 glow marker");
    page_add(s, DOT_TEX0, "001854E0 / 00185760 laser dot");
    for (int k = 0; k < 3; k++)
        page_add(s, RING[k], "001F0460 ring decal");
    for (int k = 0; k < 2; k++)
        page_add(s, FLARE[k], "00187780 / 00187690 lamp flare");
    page_add(s, CABLE_SPRITE_TEX0, "001EAB50 cable-hit sprite");
    page_add(s, CABLE_STRIP_TEX0, "0021A500 cable strand strip");
}

/* the chunk15 files f00..fNN concatenated (export_world_models / export_static_world) */
ab_view ab_chunk15(ab_ctx *c)
{
    const char **names;
    int n = ab_extract_region_files(c, "chunk15", &names);
    if (n <= 0)
        ab_fail(c, "chunk15: no extracted files");
    size_t total = 0;
    ab_view *v = ab_alloc(c, sizeof(ab_view) * (size_t)n);
    for (int i = 0; i < n; i++) {
        const char *base = strrchr(names[i], '/') ? strrchr(names[i], '/') + 1 : names[i];
        char want[8];
        snprintf(want, sizeof want, "f%02d_id", i);
        if (strncmp(base, want, strlen(want)))
            ab_fail(c, "chunk15: the chunk files are not f00..f%02d", n - 1);
        v[i] = ab_extract(c, names[i]);
        total += v[i].n;
    }
    uint8_t *p = ab_alloc(c, total);
    size_t at = 0;
    for (int i = 0; i < n; i++) {
        memcpy(p + at, v[i].p, v[i].n);
        at += v[i].n;
    }
    return (ab_view){p, total};
}

size_t ab_static_bank_extent(ab_ctx *c, ab_view cat, size_t base, uint32_t *count, uint32_t **offs)
{
    uint32_t n = ab_u32(c, cat, base);
    if (!(n > 1 && n < 0x10000))
        ab_fail(c, "bank entry count %#x: not a bank", n);
    uint32_t *eoff = ab_alloc(c, sizeof(uint32_t) * n);
    size_t span = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t off = ab_u32(c, cat, base + 4 + 4 * (size_t)i) >> 2 << 2;   /* 001C6120 */
        if ((off & 0x80000000u) || base + (size_t)off + 0x40 > cat.n)
            ab_fail(c, "bank entry %u: offset %#x outside the files", i, off);
        size_t o = base + off, end;
        if (i == 0) {
            end = (size_t)off + 0x20 + (size_t)ab_u32(c, cat, o) * ab_u32(c, cat, o + 4) * 16;
        } else {
            uint32_t blocks = ab_u32(c, cat, o);
            if ((blocks & 0x80000000u) || blocks > 0x10000)
                ab_fail(c, "bank entry %u: block count %#x", i, blocks);
            end = (size_t)off + 0x40 + (size_t)blocks * 0x820;
        }
        eoff[i] = off;
        if (end > span)
            span = end;
    }
    span = (span + 15) & ~(size_t)15;
    if (base + span > cat.n)
        ab_fail(c, "bank span %#zx runs past the files", span);
    *count = n;
    if (offs)
        *offs = eoff;
    return span;
}
