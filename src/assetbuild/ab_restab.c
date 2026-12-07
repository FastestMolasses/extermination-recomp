/* ab_restab.c - the resource table D_0028A490 rebuilt from the disc (ab_restab.h). The steps and
 * their original callers are the port's tools/export_disc_textures_gs.py ResourceTable docstring:
 * 001AB430 clears the words; the boot's 001FF1E0(0); 001AB7E0 step 1's sound bank; the title
 * modules (kind 1, at 0x01800000, no cursor); 001FF1E0(0x1B) and (0x1C); New Game's 001FF830
 * kind 0 of module 3; the area load 001FFCD0 (sector area + 4) with its nested block. */
#include "ab_restab.h"
#include "ab_audio.h"
#include "ab_internal.h"

#define FIRST_ADDRESS 0x00B00000u
#define TITLE_ADDRESS 0x01800000u

ab_view ab_index_descriptor(ab_ctx *c, int sector)
{
    if (sector < 0 || (size_t)(sector + 1) * 0x800 > c->arc.idx_n)
        ab_fail(c, "INDEX.IDX has no sector %d", sector);
    return (ab_view){ c->arc.idx + (size_t)sector * 0x800, 0x800 };
}

ab_view ab_data_read(ab_ctx *c, uint64_t offset, size_t n)
{
    if (offset > c->arc.data_n || n > c->arc.data_n - offset)
        ab_fail(c, "DATA.DAT read 0x%llx + 0x%zx is past its end", (unsigned long long)offset, n);
    return (ab_view){ c->arc.data + offset, n };
}

static ab_block block_at(const uint8_t *raw, uint32_t room)
{
    ab_block b;
    b.raw = raw;
    b.room = room;
    b.offset = ab_rd_u32(raw + 4);
    b.size = ab_rd_u32(raw + 8);
    b.first = ab_rd_u16(raw + 0x0C);
    b.count = ab_rd_u16(raw + 0x0E);
    b.b_count = ab_rd_u32(raw + 0x10);
    b.resident = ab_rd_u32(raw + 0x14);
    b.files = ab_rd_u32(raw + 0x1C);
    return b;
}

ab_block ab_top_block(ab_ctx *c, int sector) { return block_at(ab_index_descriptor(c, sector).p, 0x100); }

ab_block ab_nested_block(ab_ctx *c, int sector, int sub)
{
    if (sub < 0 || 0x100 + 0x70 * (sub + 1) > 0x800)
        ab_fail(c, "sector %d: nested block %d is outside the descriptor", sector, sub);
    return block_at(ab_index_descriptor(c, sector).p + 0x100 + 0x70 * sub, 0x70);
}

uint32_t ab_bank_end(const uint8_t *head, uint32_t address)
{
    return (address + ab_rd_u32(head + 0x10) + 0x40) & ~0x3Fu;
}

/* the descriptor entry the pointer table starts at (001FF1E0 / 001FF830 vs 001FFCD0) */
static uint32_t table_index(const ab_block *b, int area)
{
    return (area ? b->first : 0) + b->count + b->b_count;
}

static void add_load(ab_ctx *c, ab_restab *t, int sector, uint32_t base, uint32_t size, const ab_block *b)
{
    if (t->nloads == AB_RT_MAXLOADS)
        ab_fail(c, "resource table: too many loads");
    ab_load *l = &t->loads[t->nloads++];
    l->sector = sector;
    l->base = base;
    l->size = size;
    l->has_block = b != NULL;
    if (b)
        l->block = *b;
}

static void set_slots(ab_ctx *c, ab_restab *t, const ab_block *b, int area, uint32_t base)
{
    uint32_t ti = table_index(b, area);
    for (uint32_t i = 0; i < b->files; i++) {
        size_t at = 0x20 + 8 * (size_t)ti + 4 * i;
        if (at + 4 > b->room)
            ab_fail(c, "pointer table runs past the descriptor");
        uint32_t w = ab_rd_u32(b->raw + at), slot = w >> 24;
        if (slot >= AB_RT_WORDS)
            ab_fail(c, "resource slot 0x%x is outside the table", slot);
        t->words[slot] = base + (w & 0xFFFFFF);
    }
}

static uint32_t module_load(ab_ctx *c, ab_restab *t, int sector, uint32_t base)
{
    ab_block b = ab_top_block(c, sector);
    set_slots(c, t, &b, 0, base);
    uint32_t size = b.size - b.resident;
    add_load(c, t, sector, base, size, &b);
    return base + size;
}

/* module_slot: (region offset) of resource `slot` of a module's pointer table */
static uint32_t module_slot_offset(ab_ctx *c, const ab_block *b, uint32_t slot)
{
    uint32_t ti = table_index(b, 0);
    for (uint32_t i = 0; i < b->files; i++) {
        size_t at = 0x20 + 8 * (size_t)ti + 4 * i;
        if (at + 4 > b->room)
            ab_fail(c, "pointer table runs past the block");
        uint32_t w = ab_rd_u32(b->raw + at);
        if (w >> 24 == slot)
            return b->resident + (w & 0xFFFFFF);
    }
    ab_fail(c, "no resource slot 0x%x", slot);
}

void ab_restab_build(ab_ctx *c, ab_restab *t, int area, int sub, int64_t cursor73c)
{
    memset(t, 0, sizeof *t);
    t->c734 = FIRST_ADDRESS;
    uint32_t end = module_load(c, t, 0, FIRST_ADDRESS);
    t->c734 = t->c738 = end;
    ab_block b0 = ab_top_block(c, 0);
    uint32_t off = module_slot_offset(c, &b0, 5);
    t->c734 = t->c738 = ab_bank_end(ab_data_read(c, (uint64_t)b0.offset + off, 0x40).p, t->words[5]);
    add_load(c, t, 0, t->words[5], 0, NULL);
    static const int title[3] = { 0x28, 0x29, 1 };
    for (int i = 0; i < 3; i++)
        module_load(c, t, title[i], TITLE_ADDRESS);
    t->c734 = t->c738 = module_load(c, t, 0x1B, t->c734);
    t->c734 = t->c738 = module_load(c, t, 0x1C, t->c734);
    t->c73c = module_load(c, t, 3, t->c738);
    t->new_game_73c = t->c73c;
    int sector = area + 4;
    ab_view raw = ab_index_descriptor(c, sector);
    ab_block top = block_at(raw.p, 0x100);
    uint32_t nested = ab_rd_u32(raw.p + 0x18);
    if (nested && !(sub >= 0 && (uint32_t)sub < nested))
        ab_fail(c, "sector %d: sub %d outside the nested count %u", sector, sub, nested);
    if (!nested && !top.first)
        ab_fail(c, "sector %d: no sound bank entry 0", sector);
    uint32_t tbank_at = 0;
    int has_tbank = 0;
    if (top.first) {
        const uint8_t *head = ab_data_read(c, (uint64_t)top.offset + ab_rd_u32(top.raw + 0x20), 0x40).p;
        uint32_t entry;
        if (cursor73c < 0)
            entry = t->c73c;
        else {
            uint32_t want = (uint32_t)cursor73c;
            entry = want - (ab_bank_end(head, 0) & ~0x3Fu);
            if ((entry & 0x3F) || (want & 0x3F) || ab_bank_end(head, entry) != want)
                ab_fail(c, "sector %d: D_0028A73C 0x%x is no bank end", sector, want);
        }
        t->c73c = ab_bank_end(head, entry);
        tbank_at = entry;
        has_tbank = 1;
    } else if (cursor73c >= 0)
        t->c73c = (uint32_t)cursor73c;
    uint32_t base = t->c73c;
    set_slots(c, t, &top, 1, base);
    t->c740 = base + (top.size - top.resident);
    add_load(c, t, sector, base, top.size - top.resident, &top);
    if (has_tbank) {
        ab_load *l = &t->loads[t->nloads - 1];
        l->has_bank = 1;
        l->bank_at = tbank_at;
        l->bank_end = t->c73c;
        l->bank_src = (uint64_t)top.offset + ab_rd_u32(top.raw + 0x20);
    }
    if (!nested)
        t->c744 = t->c748 = t->c740;
    else {
        ab_block n = ab_nested_block(c, sector, sub);
        uint32_t nbank_at = t->c740;
        if (n.first)
            t->c740 = ab_bank_end(ab_data_read(c, (uint64_t)n.offset + ab_rd_u32(n.raw + 0x20), 0x40).p, t->c740);
        base = t->c740;
        set_slots(c, t, &n, 1, base);
        t->c744 = t->c748 = base + (n.size - n.resident);
        add_load(c, t, sector, base, n.size - n.resident, &n);
        if (n.first) {
            ab_load *l = &t->loads[t->nloads - 1];
            l->has_bank = 1;
            l->bank_at = nbank_at;
            l->bank_end = t->c740;
            l->bank_src = (uint64_t)n.offset + ab_rd_u32(n.raw + 0x20);
        }
    }
    t->words[0xA9] = t->c734;
    t->words[0xAA] = t->c738;
    t->words[0xAB] = t->c73c;
    t->words[0xAC] = t->c740;
    t->words[0xAD] = t->c744;
    t->words[0xAE] = t->c748;
    t->area = area;
    t->sub = sub;
}

ab_view ab_restab_resident(ab_ctx *c, const ab_restab *t, uint32_t address, size_t n)
{
    for (int k = t->nloads - 1; k >= 0; k--) {
        const ab_load *l = &t->loads[k];
        if (l->size && l->base <= address && address < l->base + l->size && l->sector != 0x28 && l->sector != 0x29) {
            if (address + n > (uint64_t)l->base + l->size)
                ab_fail(c, "0x%x + 0x%zx: leaves the resident region at 0x%x", address, n, l->base);
            return ab_data_read(c, (uint64_t)l->block.offset + l->block.resident + (address - l->base), n);
        }
    }
    ab_fail(c, "0x%x: in no resident region of the model", address);
}

uint8_t *ab_first_level_memory(ab_ctx *c, const ab_restab *t)
{
    uint8_t *mem = ab_alloc(c, 32u << 20);
    memset(mem, 0, 32u << 20);
    if (c->elf.n < 0x300 + 0x175B00)
        ab_fail(c, "the boot ELF is too short");
    memcpy(mem + 0x100000, c->elf.p + 0x300, 0x175B00);
    for (int k = 0; k < t->nloads; k++) {
        const ab_load *l = &t->loads[k];
        if (!l->size || l->sector == 0x28 || l->sector == 0x29)
            continue;
        if ((uint64_t)l->base + l->size > (32u << 20))
            ab_fail(c, "load at 0x%x runs past EE RAM", l->base);
        memcpy(mem + l->base, ab_data_read(c, (uint64_t)l->block.offset + l->block.resident, l->size).p, l->size);
    }
    for (int i = 0; i < AB_RT_WORDS; i++) {
        for (int k = 0; k < 4; k++)
            mem[AB_RT_TABLE + 4 * i + k] = (uint8_t)(t->words[i] >> (8 * k));
    }
    return mem;
}

uint8_t *ab_disc_capture_memory(ab_ctx *c, const ab_restab *t, int entry)
{
    uint8_t *mem = ab_alloc(c, 32u << 20);
    memset(mem, 0, 32u << 20);
    if (c->elf.n < 0x300 + 0x175B00)
        ab_fail(c, "the boot ELF is too short");
    memcpy(mem + 0x100000, c->elf.p + 0x300, 0x175B00);
    for (int k = 0; k < t->nloads; k++) {
        const ab_load *l = &t->loads[k];
        if (l->has_bank) {
            if (l->bank_end < l->bank_at || l->bank_end > (32u << 20))
                ab_fail(c, "bank at 0x%x runs past EE RAM", l->bank_at);
            memcpy(mem + l->bank_at, ab_data_read(c, l->bank_src, l->bank_end - l->bank_at).p, l->bank_end - l->bank_at);
        }
        if (!l->size || l->sector == 0x28 || l->sector == 0x29)
            continue;
        if ((uint64_t)l->base + l->size > (32u << 20))
            ab_fail(c, "load at 0x%x runs past EE RAM", l->base);
        memcpy(mem + l->base, ab_data_read(c, (uint64_t)l->block.offset + l->block.resident, l->size).p, l->size);
    }
    for (int i = 0; i < AB_RT_WORDS; i++)
        for (int k = 0; k < 4; k++)
            mem[AB_RT_TABLE + 4 * i + k] = (uint8_t)(t->words[i] >> (8 * k));
    int sector = t->area + 4;
    ab_view desc = ab_index_descriptor(c, sector);
    int latched = ab_rd_u32(desc.p + 0x18) ? t->sub : 0;
    mem[0x810700] = (uint8_t)t->area;
    mem[0x810701] = (uint8_t)latched;
    mem[0x810702] = (uint8_t)entry;
    mem[0x810703] = (uint8_t)t->area;
    mem[0x810704] = (uint8_t)latched;
    memcpy(mem + 0x289BC0, desc.p, 0x800);
    /* the overlay 001FFCD0 state 0 reads: the name D_00264E40[area] ("\\OVERLAY\\AREAnn.BIN;1"),
       loaded at the arena D_00275304 */
    uint32_t arena = ab_elf_u32(c, 0x275304), np = ab_elf_u32(c, 0x264E40 + 4 * (uint32_t)t->area);
    const char *full = (const char *)ab_elf_va(c, np, 1);
    size_t fl = strnlen(full, 64);
    if (fl == 64)
        ab_fail(c, "the overlay name of area %d is unterminated", t->area);
    const char *leaf = full;
    for (const char *q = full; *q; q++)
        if (*q == '\\')
            leaf = q + 1;
    size_t ll = strcspn(leaf, ";");
    ab_elf_va(c, np, fl + 1);
    const char *name = ab_fmt(c, "OVERLAY/%.*s", (int)ll, leaf);
    if (ab_extract_has(c, name)) {
        ab_view ov = ab_extract(c, name);
        if (ov.n < 0x18 || memcmp(ov.p, "MWo3", 4) || ab_rd_u32(ov.p + 8) != arena)
            ab_fail(c, "%s: not an MWo3 overlay for the arena 0x%x", name, arena);
        uint32_t bss = ab_rd_u32(ov.p + 0x14);
        if ((uint64_t)arena + ov.n + bss > (32u << 20))
            ab_fail(c, "%s: runs past EE RAM", name);
        memcpy(mem + arena, ov.p, ov.n);
        memset(mem + arena + ov.n, 0, bss);
    }
    return mem;
}
