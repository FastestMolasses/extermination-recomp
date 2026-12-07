/* ab_gsworld.c - GS local memory from the disc's uploads (ab_gsworld.h). The section rules are the
 * port's docs/DISC_TEXTURES.md section 2: 001FF1E0 / 001FF830 upload a module's A entries
 * 0 .. hdr[0x0E] - 1 and then its B sections consecutively from the resident region; 001FFCD0
 * uploads an area's entries hdr[0x0C] .. and its B sections, and after the top block 00200890's
 * player texture packet. The Python also checks each section against the decomp's extract/ files;
 * here the extract names are views of the same DATA.DAT bytes, so that check has nothing to add. */
#include "ab_gsworld.h"
#include "ab_gs.h"
#include "ab_restab.h"

ab_gsimg ab_gs_new(ab_ctx *c)
{
    ab_gsimg g = { ab_alloc(c, AB_GS_LOCALMEM), ab_alloc(c, AB_GS_BLOCKS) };
    memset(g.lm, 0, AB_GS_LOCALMEM);
    memset(g.covered, 0, AB_GS_BLOCKS);
    return g;
}

ab_gsimg ab_gs_copy(ab_ctx *c, const ab_gsimg *g)
{
    ab_gsimg o = { ab_alloc(c, AB_GS_LOCALMEM), ab_alloc(c, AB_GS_BLOCKS) };
    memcpy(o.lm, g->lm, AB_GS_LOCALMEM);
    memcpy(o.covered, g->covered, AB_GS_BLOCKS);
    return o;
}

/* _bg_section_chain: CNT tags continue, RET (empty stack) and END stop; the DMA data concatenated */
static ab_view section_chain(ab_ctx *c, ab_view buf)
{
    ab_buf out;
    ab_buf_init(&out, c);
    size_t a = 0;
    for (;;) {
        if (a + 16 > buf.n)
            ab_fail(c, "background: chain runs past its section at 0x%zx", a);
        uint32_t w0 = ab_rd_u32(buf.p + a);
        unsigned tid = (w0 >> 28) & 7, qwc = w0 & 0xFFFF;
        if (tid != 1 && tid != 6 && tid != 7)
            ab_fail(c, "background: DMA tag id %u at section offset 0x%zx is not modelled", tid, a);
        if (a + 16 + 16 * (size_t)qwc > buf.n)
            ab_fail(c, "background: DMA data runs past its section");
        ab_put(&out, buf.p + a + 16, 16 * (size_t)qwc);
        if (tid != 1)
            return (ab_view){ out.p, out.n };
        a += 16 * ((size_t)qwc + 1);
    }
}

/* _bg_gs_upload: A+D writes to BITBLTBUF/TRXPOS/TRXREG/TRXDIR (and TEXFLUSH), PSMCT32 host-to-local
 * IMAGE data (Sony GS User's Manual: GIFtag PACKED A+D and IMAGE modes, the transmission registers).
 * Appends (dbp, dbw, dx, dy, w, h) of each transfer to log (6 words each). */
static void gs_upload(ab_ctx *c, ab_view s, uint8_t *lm, uint32_t **log, size_t *nlog)
{
    uint64_t regs[256];
    uint8_t have[256] = { 0 };
    int xfer = 0;
    uint32_t dbp = 0, dbw = 0, dx = 0, dy = 0, w = 0, h = 0, k = 0;
    size_t i = 0;
    size_t cap = 0;
    while (i + 4 <= s.n) {
        uint32_t code = ab_rd_u32(s.p + i);
        i += 4;
        unsigned cmd = (code >> 24) & 0x7F, imm = code & 0xFFFF;
        if (cmd == 0x00 || cmd == 0x10 || cmd == 0x11 || cmd == 0x13)
            continue;
        if (cmd != 0x50 && cmd != 0x51)
            ab_fail(c, "background: VIF code 0x%08x in the level upload is not modelled", code);
        size_t end = i + 16 * (size_t)(imm ? imm : 65536);
        if (end > s.n)
            ab_fail(c, "background: DIRECT runs past the chain data");
        while (i < end) {
            if (i + 16 > s.n)
                ab_fail(c, "background: GIF tag runs past the chain data");
            uint64_t lo = ab_rd_u64(s.p + i), hi = ab_rd_u64(s.p + i + 8);
            i += 16;
            unsigned nloop = (unsigned)(lo & 0x7FFF), flg = (unsigned)((lo >> 58) & 3);
            unsigned nreg = (unsigned)(lo >> 60);
            if (!nreg)
                nreg = 16;
            if (flg == 0) {
                if ((lo >> 46) & 1)
                    ab_fail(c, "background: PACKED data other than A+D in the level upload");
                for (unsigned r = 0; r < nreg; r++)
                    if (((hi >> (4 * r)) & 15) != 0xE)
                        ab_fail(c, "background: PACKED data other than A+D in the level upload");
                for (unsigned n = 0; n < nloop * nreg; n++) {
                    if (i + 16 > s.n)
                        ab_fail(c, "background: A+D data runs past the chain data");
                    uint64_t d0 = ab_rd_u64(s.p + i), d1 = ab_rd_u64(s.p + i + 8);
                    i += 16;
                    unsigned reg = (unsigned)(d1 & 0xFF);
                    if (reg != 0x3F && reg != 0x50 && reg != 0x51 && reg != 0x52 && reg != 0x53)
                        ab_fail(c, "background: GS register 0x%x in the level upload", reg);
                    regs[reg] = d0;
                    have[reg] = 1;
                    if (reg == 0x53) {
                        if (d0 & 3)
                            ab_fail(c, "background: non host-to-local transfer");
                        if (!have[0x50] || !have[0x51] || !have[0x52])
                            ab_fail(c, "background: TRXDIR before the transfer registers");
                        uint64_t bb = regs[0x50], pos = regs[0x51], rg = regs[0x52];
                        if ((bb >> 56) & 0x3F)
                            ab_fail(c, "background: non-PSMCT32 transfer");
                        if ((pos >> 59) & 3)
                            ab_fail(c, "background: TRXPOS DIR != 0");
                        dbp = (uint32_t)((bb >> 32) & 0x3FFF);
                        dbw = (uint32_t)((bb >> 48) & 0x3F);
                        dx = (uint32_t)((pos >> 32) & 0x7FF);
                        dy = (uint32_t)((pos >> 48) & 0x7FF);
                        w = (uint32_t)(rg & 0xFFF);
                        h = (uint32_t)((rg >> 32) & 0xFFF);
                        k = 0;
                        xfer = 1;
                        if (log) {
                            if (*nlog + 6 > cap) {
                                cap = cap ? cap * 2 : 96;
                                *log = ab_realloc(c, *log, cap * sizeof **log);
                            }
                            uint32_t row[6] = { dbp, dbw, dx, dy, w, h };
                            memcpy(*log + *nlog, row, sizeof row);
                            *nlog += 6;
                        }
                    }
                }
            } else if (flg == 2) {
                if (!xfer)
                    ab_fail(c, "background: IMAGE data without a transfer");
                if (i + 16 * (size_t)nloop > s.n)
                    ab_fail(c, "background: IMAGE data runs past the chain data");
                for (unsigned n = 0; n < nloop * 4; n++) {
                    if ((uint64_t)k >= (uint64_t)w * h)
                        ab_fail(c, "background: IMAGE data past the transfer");
                    uint32_t x = dx + k % w, y = dy + k / w;
                    uint32_t a = (dbp * 256 + ab_gs_psmct32_word((int)x, (int)y, (int)dbw) * 4) & 0x3FFFFF;
                    memcpy(lm + a, s.p + i + 4 * (size_t)n, 4);
                    k++;
                }
                i += 16 * (size_t)nloop;
            } else
                ab_fail(c, "background: REGLIST GIF data in the level upload");
        }
        i = end;
    }
}

void ab_gs_upload(ab_ctx *c, ab_gsimg *g, ab_view buf)
{
    uint32_t *log = NULL;
    size_t nlog = 0;
    gs_upload(c, section_chain(c, buf), g->lm, &log, &nlog);
    for (size_t t = 0; t < nlog; t += 6) {
        uint32_t dbp = log[t], dbw = log[t + 1], dx = log[t + 2], dy = log[t + 3], w = log[t + 4], h = log[t + 5];
        if (dx || dy || w % 64 || h % 32 || dbw != w / 64)
            ab_fail(c, "transfer 0x%x %ux%u+%u+%u dbw %u: not a whole-page sheet (coverage is not modelled)",
                    dbp, w, h, dx, dy, dbw);
        uint32_t n = (w / 64) * (h / 32) * 32;
        if (dbp + n > AB_GS_BLOCKS)
            ab_fail(c, "transfer 0x%x covers blocks past GS memory", dbp);
        memset(g->covered + dbp, 1, n);
    }
}

void ab_gs_upload_raw(ab_ctx *c, uint8_t *lm, ab_view buf)
{
    gs_upload(c, section_chain(c, buf), lm, NULL, NULL);
}

/* export_level.background_disc_localmem: an area's level-load uploads alone (001FFCD0 states
   2/4/7 and, for a nested block, 8/11) into empty GS memory, no coverage model */
static uint8_t *area_localmem(ab_ctx *c, int area, int sub, uint32_t **xlog, size_t *nx, uint32_t **slog, size_t *ns)
{
    uint8_t *lm = ab_alloc(c, AB_GS_LOCALMEM);
    memset(lm, 0, AB_GS_LOCALMEM);
    ab_view top = ab_index_descriptor(c, area + 4);
    for (int pass = 0; pass < 2; pass++) {
        const uint8_t *d;
        size_t room;
        if (pass == 0) {
            d = top.p;
            room = 0x800;
        } else {
            if (!ab_rd_u32(top.p + 0x18))
                break;
            if (0x100 + 0x70 * (size_t)(sub + 1) > 0x800 || sub < 0)
                ab_fail(c, "nested block %d is outside the descriptor", sub);
            d = top.p + 0x100 + 0x70 * sub;
            room = 0x70;
        }
        uint32_t off = ab_rd_u32(d + 4), first = ab_rd_u16(d + 0x0C), count = ab_rd_u16(d + 0x0E);
        uint32_t nb = ab_rd_u32(d + 0x10), pos = ab_rd_u32(d + 0x14);
        for (uint32_t k = first; k < first + count + nb; k++) {
            if (0x20 + 8 * (size_t)k + 8 > room)
                ab_fail(c, "descriptor entry %u is outside the block", k);
            uint32_t size = ab_rd_u32(d + 0x24 + 8 * k);
            uint32_t at = k < first + count ? ab_rd_u32(d + 0x20 + 8 * k) : pos;
            if (!xlog) {
                ab_gs_upload_raw(c, lm, ab_data_read(c, (uint64_t)off + at, size));
            } else {
                uint32_t *one = NULL;
                size_t n1 = 0;
                gs_upload(c, section_chain(c, ab_data_read(c, (uint64_t)off + at, size)), lm, &one, &n1);
                *xlog = ab_realloc(c, *xlog, (*nx + n1 + 1) * sizeof **xlog);
                if (n1)
                    memcpy(*xlog + *nx, one, n1 * sizeof *one);
                *nx += n1;
                *slog = ab_realloc(c, *slog, (*ns + 2) * sizeof **slog);
                (*slog)[(*ns)++] = at;
                (*slog)[(*ns)++] = size;
            }
            if (k >= first + count)
                pos += size;
        }
    }
    return lm;
}

uint8_t *ab_gs_area_localmem(ab_ctx *c, int area, int sub)
{
    return area_localmem(c, area, sub, NULL, NULL, NULL, NULL);
}

uint8_t *ab_gs_area_localmem_log(ab_ctx *c, int area, int sub, uint32_t **transfers, size_t *ntransfers,
                                 uint32_t **sections, size_t *nsections)
{
    *transfers = *sections = NULL;
    *ntransfers = *nsections = 0;
    return area_localmem(c, area, sub, transfers, ntransfers, sections, nsections);
}

/* the sections of a block (module_sections / area_sections) uploaded in order */
static void upload_block(ab_ctx *c, ab_gsimg *g, const ab_block *b, int area)
{
    uint32_t first = area ? b->first : 0;
    for (uint32_t k = first; k < first + b->count; k++) {
        if (0x20 + 8 * k + 8 > b->room)
            ab_fail(c, "descriptor entry %u is outside the block", k);
        ab_gs_upload(c, g, ab_data_read(c, (uint64_t)b->offset + ab_rd_u32(b->raw + 0x20 + 8 * k),
                                        ab_rd_u32(b->raw + 0x24 + 8 * k)));
    }
    uint32_t pos = b->resident;
    for (uint32_t i = 0; i < b->b_count; i++) {
        uint32_t e = first + b->count + i;
        if (0x20 + 8 * e + 8 > b->room)
            ab_fail(c, "descriptor entry %u is outside the block", e);
        uint32_t size = ab_rd_u32(b->raw + 0x24 + 8 * e);
        ab_gs_upload(c, g, ab_data_read(c, (uint64_t)b->offset + pos, size));
        pos += size;
    }
}

/* module_slot: the resource's bytes run to the next greater entry offset or the region's end */
static void upload_module_slot(ab_ctx *c, ab_gsimg *g, int module, uint32_t slot)
{
    ab_block b = ab_top_block(c, module);
    uint32_t ti = b.count + b.b_count;
    for (uint32_t i = 0; i < b.files; i++) {
        size_t at = 0x20 + 8 * (size_t)ti + 4 * i;
        if (at + 4 > b.room)
            ab_fail(c, "pointer table runs past the block");
        uint32_t w = ab_rd_u32(b.raw + at);
        if (w >> 24 != slot)
            continue;
        uint32_t off = w & 0xFFFFFF, end = 0;
        int found = 0;
        for (uint32_t j = 0; j < b.files; j++) {
            uint32_t o = ab_rd_u32(b.raw + 0x20 + 8 * (size_t)ti + 4 * j) & 0xFFFFFF;
            if (o > off && (!found || o < end)) {
                end = o;
                found = 1;
            }
        }
        if (!found)
            end = b.size - b.resident;
        ab_gs_upload(c, g, ab_data_read(c, (uint64_t)b.offset + b.resident + off, end - off));
        return;
    }
    ab_fail(c, "sector %d: no resource slot 0x%x", module, slot);
}

void ab_fl_library(ab_ctx *c, ab_gsimg *g)
{
    ab_block b = ab_top_block(c, 0x1B);
    upload_block(c, g, &b, 0);
}

void ab_fl_library_slot(ab_ctx *c, ab_gsimg *g) { upload_module_slot(c, g, 0x1B, 0x35); }

void ab_fl_player_texture(ab_ctx *c, ab_gsimg *g, int mode, int costume)
{
    mode &= 0xFF;
    costume &= 0xFF;
    uint32_t slot;
    if (mode == 0)
        slot = costume == 2 ? 0x0A : costume == 1 ? 0x0B : 0x08;
    else if (mode == 1)
        slot = costume == 2 ? 0x0A : costume == 1 ? 0x0B : 0x0C;
    else
        slot = 0x09;
    upload_module_slot(c, g, 3, slot);
}

void ab_fl_area(ab_ctx *c, ab_gsimg *g, int area, int sub, int mode, int costume)
{
    int sector = area + 4;
    ab_block top = ab_top_block(c, sector);
    upload_block(c, g, &top, 1);
    ab_fl_player_texture(c, g, mode, costume);
    if (ab_rd_u32(ab_index_descriptor(c, sector).p + 0x18)) {
        ab_block n = ab_nested_block(c, sector, sub);
        upload_block(c, g, &n, 1);
    }
}

ab_gsimg ab_fl_world(ab_ctx *c, int area, int sub, int mode, int costume)
{
    ab_gsimg g = ab_gs_new(c);
    ab_fl_library(c, &g);
    ab_fl_library_slot(c, &g);
    ab_fl_area(c, &g, area, sub, mode, costume);
    return g;
}

ab_gsimg ab_fl_page(ab_ctx *c, const ab_gsimg *g, int module)
{
    ab_gsimg o = ab_gs_copy(c, g);
    ab_block b = ab_top_block(c, module);
    upload_block(c, &o, &b, 0);
    return o;
}

ab_gsimg ab_fl_page_close(ab_ctx *c, const ab_gsimg *g, int mode, int costume)
{
    ab_gsimg o = ab_gs_copy(c, g);
    ab_fl_library_slot(c, &o);
    ab_fl_player_texture(c, &o, mode, costume);
    return o;
}

void ab_gs_freeze(ab_ctx *c, const ab_gsimg *g, ab_buf *out)
{
    ab_buf_init(out, c);
    ab_put_zero(out, 425);
    ab_put(out, g->lm, AB_GS_LOCALMEM);
    ab_put_zero(out, 84);
}
