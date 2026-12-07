/* disc_textures (tools/export_disc_textures.py): the first level's files that need the GS memory
 * the disc uploads leave or the EE state of AREA11's first world frame. Parts ported so far:
 *  - interaction: scene_snow/interaction.emis (tools/export_interaction_scan.py over the first
 *    frame: each use-owner's status, selector and descriptor, checked against the ELF/overlay
 *    records it was spawned from);
 *  - background: scene_snow/background.embg (the decomp's export_level.export_background over the
 *    first frame: render channel 3's GS state and the area's PSMT8 background from the disc
 *    uploads) and its scene.txt line. */
#include "../ab.h"
#include "../ab_audio.h"
#include "../ab_discstate.h"
#include "../ab_gs.h"
#include "../ab_gsworld.h"
#include "../ab_restab.h"
#include "../ab_model.h"
#include "../ab_panel.h"
#include "../ab_tex.h"
#include <stdio.h>
#include <string.h>

#define OVERLAY_VADDR 0x823500u

static uint32_t ru32(const uint8_t *m, uint32_t a) { return ab_rd_u32(m + a); }

/* ---- AreaMem: the boot ELF below the overlay arena, AREA11.BIN from it ---- */
typedef struct { ab_ctx *c; ab_view ov; } areamem;

static const uint8_t *am_read(areamem *m, uint32_t va, size_t n)
{
    if (va >= OVERLAY_VADDR) {
        if (va - OVERLAY_VADDR + n > m->ov.n)
            ab_fail(m->c, "vaddr 0x%x beyond overlay", va);
        return m->ov.p + (va - OVERLAY_VADDR);
    }
    return ab_elf_va(m->c, va, n);
}

typedef struct { uint32_t vaddr, fn; uint8_t puid; } defer_rec;

/* export_level.defer_records: D_0024D820[area] -> per-sub pointer -> 0-terminated group list ->
   0x2C-byte records up to cond == -1 */
static int defer_records(areamem *m, int area, int sub, defer_rec *out, int cap)
{
    uint32_t reg = ab_elf_u32(m->c, 0x24D820 + 4 * (uint32_t)area);
    if (!reg)
        return 0;
    uint32_t li = ab_rd_u32(am_read(m, reg + 4 * (uint32_t)sub, 4));
    if (!li)
        return 0;
    int n = 0;
    for (;;) {
        uint32_t grp = ab_rd_u32(am_read(m, li, 4));
        li += 4;
        if (!grp)
            break;
        for (uint32_t r = grp;; r += 0x2C) {
            if ((int16_t)ab_rd_u16(am_read(m, r, 2)) == -1)
                break;
            const uint8_t *raw = am_read(m, r, 0x2C);
            if (n == cap)
                ab_fail(m->c, "too many deferred-spawn records");
            defer_rec *d = &out[n++];
            d->vaddr = r;
            d->puid = raw[2];
            d->fn = ab_rd_u32(raw + 0x28);
        }
    }
    return n;
}

static int is_pickup(uint32_t fn) { return fn == 0x15AFA0 || fn == 0x15B030 || fn == 0x219550; }

static void part_interaction(ab_ctx *c, const ab_discstate *s, ab_view ov)
{
    const uint8_t *ram = s->mem;
    areamem m = { c, ov };
    if (ram[0x810700] != 0x0B || ram[0x810701] != 0)
        ab_fail(c, "interaction: the first frame is not AREA11 sub 0");
    if (memcmp(ram + 0x827B10, ov.p + 0x4610, 0x4B50 - 0x4610))
        ab_fail(c, "interaction: overlay 0x827B10.. differs in RAM");
    defer_rec all[256], pick[64];
    int n = defer_records(&m, 11, 0, all, 256), np = 0;
    for (int i = 0; i < n; i++)
        if (is_pickup(all[i].fn))
            pick[np++] = all[i];
    static const uint8_t want_puid[7] = { 1, 4, 5, 6, 7, 8, 9 };
    if (np != 7)
        ab_fail(c, "interaction: %d pickup records, expected 7", np);
    for (int i = 0; i < 7; i++)
        if (pick[i].puid != want_puid[i])
            ab_fail(c, "interaction: pickup puids differ");
    ab_buf rec;
    ab_buf_init(&rec, c);
    int owners = 0, rank = 0;
    int roles[16];
    for (uint32_t ptr = ru32(ram, 0x275BC0); ptr; ptr = ru32(ram, ptr + 0x1C), rank++) {
        uint32_t cb = ru32(ram, ptr + 16);
        int role = is_pickup(cb) ? 0 : cb == 0x159210 ? 1 : cb == 0x827B10 ? 2 : cb == 0x1BC350 ? 3 : cb == 0x8237E0 ? 4 : -1;
        if (role < 0)
            continue;
        uint32_t source_id, desc_addr, size;
        if (role == 0) {
            const defer_rec *src = NULL;
            for (int i = 0; i < 7; i++)
                if (pick[i].puid == ram[ptr + 0x9A]) {
                    src = &pick[i];
                    break;
                }
            if (!src)
                ab_fail(c, "interaction: no pickup record for puid %u", ram[ptr + 0x9A]);
            source_id = src->vaddr;
            const uint8_t *raw = am_read(&m, src->vaddr, 0x2C);
            if (cb != src->fn || ram[ptr + 2] != ab_rd_u16(raw + 4) || ram[ptr + 3] != raw[6] ||
                memcmp(ram + ptr + 0xB0, raw + 0x10, 12) || memcmp(ram + ptr + 0xC0, raw + 0x1C, 12))
                ab_fail(c, "interaction: pickup owner 0x%x differs from its record", ptr);
            desc_addr = cb == 0x219550 ? 0x275878 : 0x275488;
            size = 2;
        } else {
            static const uint32_t src_of[5] = { 0, 0x82A690, 0x82A6B8, 0x82A3C0, 0x82A500 };
            static const uint32_t desc_of[5] = { 0, 0x275480, 0x82AB10, 0x2755F0, 0x828BD0 };
            source_id = src_of[role];
            const uint8_t *record = am_read(&m, source_id, 40);
            if (ab_rd_u32(record + 36) != cb || record[0] != ram[ptr + 2] || record[2] != ram[ptr + 3] ||
                memcmp(record + 12, ram + ptr + 0xB0, 12) || memcmp(record + 24, ram + ptr + 0xC0, 12))
                ab_fail(c, "interaction: owner 0x%x differs from its record", ptr);
            desc_addr = desc_of[role];
            size = role == 2 ? 6 : (role == 1 || role == 4) ? 3 : 2;
        }
        if (ru32(ram, ptr + 0x30) != desc_addr)
            ab_fail(c, "interaction: owner 0x%x descriptor pointer differs", ptr);
        uint8_t desc[24] = { 0 };
        memcpy(desc, am_read(&m, desc_addr, size * 4), size * 4);
        if (role == 2) {
            float y = ram[0x81083A] ? 190.0f : 230.0f;
            memcpy(desc + 4, &y, 4);
        }
        if (memcmp(desc, ram + desc_addr, size * 4))
            ab_fail(c, "interaction: descriptor 0x%x differs in RAM", desc_addr);
        if (owners == 16)
            ab_fail(c, "interaction: too many owners");
        roles[owners++] = role;
        ab_put_u32(&rec, source_id);
        ab_put_u32(&rec, (uint32_t)role);
        ab_put_u32(&rec, (uint32_t)rank);
        ab_put_u32(&rec, cb);
        ab_put_u32(&rec, ab_rd_u16(ram + ptr + 0x2E));
        ab_put_u16(&rec, (11u << 8) | ram[ptr + 0x9A]);
        ab_put_u8(&rec, ram[ptr]);
        ab_put_u8(&rec, ram[ptr + 2]);
        ab_put_u8(&rec, ram[ptr + 3]);
        ab_put_u8(&rec, ram[ptr + 8]);
        ab_put_u16(&rec, 0);
        ab_put_u32(&rec, 0);
        ab_put(&rec, desc, 24);
        ab_put(&rec, ram + ptr + 0xB0, 12);
        ab_put(&rec, ram + ptr + 0xC0, 12);
    }
    static const int want_roles[11] = { 0, 0, 0, 0, 0, 0, 0, 3, 4, 1, 2 };
    if (owners != 11 || memcmp(roles, want_roles, sizeof want_roles))
        ab_fail(c, "interaction: expected the eleven use-owners in their order");
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMIS", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, 0xB00);
    ab_put_u32(&b, (uint32_t)owners);
    ab_put_u32(&b, 80);
    ab_put(&b, ab_elf_va(c, 0x26C5D8, 76), 76);
    ab_put(&b, rec.p, rec.n);
    ab_write_buf(c, "scene_snow/interaction.emis", &b);
}

/* ---- background: export_level.background_list_state over render channel 3's list ---- */

typedef struct {
    uint64_t regs[256];
    uint8_t has[256];
    uint8_t dmem[1024][16];
    uint8_t dlen[1024];    /* bytes held (0: absent; a slice at the stream end may be short) */
} bg_gs;

typedef struct {
    bg_gs cur, first;
    int kicks;
    uint32_t calls[8];
    int ncalls;
    uint32_t mscal[8];
    int nmscal;
} bg_state;

static const uint8_t *ram_at(ab_ctx *c, const uint8_t *ram, uint64_t a, size_t n)
{
    if (a + n > EE_RAM)
        ab_fail(c, "background: list data 0x%llx is outside EE RAM", (unsigned long long)a);
    return ram + a;
}

static void list_state(ab_ctx *c, const uint8_t *ram, uint32_t node, bg_state *st)
{
    ab_buf stream;
    ab_buf_init(&stream, c);
    uint32_t a = node, stack[64];
    int sp = 0, done = 0;
    for (int it = 0; it < 4096 && !done; it++) {
        const uint8_t *t = ram_at(c, ram, a, 16);
        uint32_t w0 = ab_rd_u32(t), addr = ab_rd_u32(t + 4);
        unsigned tid = (w0 >> 28) & 7, qwc = w0 & 0xFFFF;
        uint32_t data;
        if (tid == 1) { data = a + 16; a += 16 * (qwc + 1); }
        else if (tid == 2) { data = a + 16; a = addr; }
        else if (tid == 3 || tid == 4) { data = addr; a += 16; }
        else if (tid == 5) {
            data = a + 16;
            if (sp == 64)
                ab_fail(c, "background: DMA call stack overflow");
            stack[sp++] = a + 16 * (qwc + 1);
            a = addr;
            if (st->ncalls < 8)
                st->calls[st->ncalls] = addr;
            st->ncalls++;
        } else if (tid == 6) {
            data = a + 16;
            if (!sp)
                done = 1;
            else
                a = stack[--sp];
        } else {
            data = a + 16;
            done = 1;
        }
        if (qwc)
            ab_put(&stream, ram_at(c, ram, data, 16 * (size_t)qwc), 16 * (size_t)qwc);
        if (done)
            break;
        if (it == 4095)
            ab_fail(c, "background: DMA chain at 0x%x does not end", node);
    }
    const uint8_t *s = stream.p;
    size_t n = stream.n, i = 0;
    unsigned cl = 4, wl = 4;
    bg_gs *g = &st->cur;
    while (i + 4 <= n) {
        uint32_t code = ab_rd_u32(s + i);
        i += 4;
        unsigned cmd = (code >> 24) & 0x7F, num = (code >> 16) & 0xFF, imm = code & 0xFFFF;
        if (cmd == 0x01) {
            cl = imm & 0xFF;
            wl = imm >> 8;
        } else if (cmd == 0x14 || cmd == 0x15 || cmd == 0x17) {
            if (st->nmscal < 8)
                st->mscal[st->nmscal] = imm;
            st->nmscal++;
            if (!st->kicks++)
                st->first = *g;
        } else if (cmd == 0x20)
            i += 4;
        else if (cmd == 0x30 || cmd == 0x31)
            i += 16;
        else if (cmd == 0x4A)
            i += 8 * (size_t)(num ? num : 256);
        else if (cmd == 0x50 || cmd == 0x51) {
            size_t end = i + 16 * (size_t)(imm ? imm : 65536), pos = i;
            while (pos + 16 <= end) {
                if (pos + 16 > n)
                    ab_fail(c, "background: GIF tag past the list");
                uint64_t lo = ab_rd_u64(s + pos), hi = ab_rd_u64(s + pos + 8);
                pos += 16;
                unsigned nloop = (unsigned)(lo & 0x7FFF), flg = (unsigned)((lo >> 58) & 3);
                unsigned nreg = (unsigned)(lo >> 60);
                if (!nreg)
                    nreg = 16;
                if ((lo >> 46) & 1) {
                    g->regs[0] = (lo >> 47) & 0x7FF;
                    g->has[0] = 1;
                }
                if (flg)
                    ab_fail(c, "background: non-PACKED GIF in the channel list");
                for (unsigned l = 0; l < nloop; l++)
                    for (unsigned k = 0; k < nreg; k++) {
                        unsigned r = (unsigned)((hi >> (4 * k)) & 15);
                        if (pos + 16 > n)
                            ab_fail(c, "background: GIF data past the list");
                        uint64_t d0 = ab_rd_u64(s + pos), d1 = ab_rd_u64(s + pos + 8);
                        pos += 16;
                        unsigned reg = r == 0xE ? (unsigned)(d1 & 0xFF) : r;
                        g->regs[reg] = r == 0 ? (d0 & 0x7FF) : d0;
                        g->has[reg] = 1;
                    }
            }
            i = end;
        } else if (cmd >= 0x60) {
            unsigned vn = (cmd >> 2) & 3, vl = cmd & 3, cnt = num ? num : 256;
            size_t size = ((size_t)(32 >> vl) * (vn + 1) * cnt + 31) / 32 * 4;
            if (vn == 3 && vl == 0 && !((imm >> 15) & 1) && wl <= cl) {
                for (unsigned k = 0; k < cnt; k++) {
                    unsigned dst = ((imm & 0x3FF) + (k / wl) * cl + k % wl) & 0x3FF;
                    size_t from = i + 16 * (size_t)k, len = from >= n ? 0 : (n - from < 16 ? n - from : 16);
                    memcpy(g->dmem[dst], s + from, len);
                    g->dlen[dst] = (uint8_t)(len ? len : 0);
                    if (!len)
                        g->dlen[dst] = 0xFF;   /* present but empty */
                }
            } else
                ab_fail(c, "background: unsupported UNPACK 0x%x", code);
            i += size;
        } else if (!(cmd <= 0x07 || cmd == 0x10 || cmd == 0x11 || cmd == 0x13))
            ab_fail(c, "background: unknown VIF code 0x%08x", code);
    }
}

static int dmem_is(const bg_gs *g, int at, const uint8_t *want, size_t n)
{
    return g->dlen[at] == n && !memcmp(g->dmem[at], want, n);
}

static void part_background(ab_ctx *c, const ab_discstate *s)
{
    const uint8_t *ram = s->mem;
    const int area = 11, sub = 0;
    if (ram[0x810700] != area || ram[0x810701] != sub)
        ab_fail(c, "background: the first frame is area 0x%x/%u", ram[0x810700], ram[0x810701]);
    uint32_t ctx = ru32(ram, 0x275670) & 0x1FFFFFF;
    if ((ru32(ram, ctx + 0x174) & 3) != 3)
        ab_fail(c, "background: render flags 0x20/0x21 are not armed");
    uint64_t tex0 = ab_rd_u64(ram + ctx + 0x1D0);
    uint32_t node = ru32(ram, ctx + 0x1D8);
    bg_state *st = ab_alloc(c, sizeof *st);
    memset(st, 0, sizeof *st);
    list_state(c, ram, node, st);
    if (st->ncalls != 1 || st->calls[0] != 0x23C990 || st->nmscal != 1 || st->mscal[0] != 0)
        ab_fail(c, "background: the channel list does not call the kernel once with MSCAL 0");
    const bg_gs *g = &st->first;
    if (!g->has[0x06] || g->regs[0x06] != tex0)
        ab_fail(c, "background: list TEX0 differs from ctx+0x1D0");
    uint32_t rgbaq = 0;
    for (int lane = 0; lane < 4; lane++) {
        float v;
        memcpy(&v, ram + ctx + 0x1C0 + 4 * lane, 4);
        double x = 128.0 * (double)v;
        if (!(x > -9.2e18 && x < 9.2e18))
            ab_fail(c, "background: colour lane is not finite");
        rgbaq |= ((uint32_t)(int64_t)x & 0xFF) << (8 * lane);
    }
    if ((uint32_t)(g->has[0x01] ? g->regs[0x01] : 0) != rgbaq)
        ab_fail(c, "background: list RGBAQ differs from ctx+0x1C0");
    const uint8_t *tmpl = ab_elf_va(c, 0x253560, 16);
    static const int bases[3] = { 0x000, 0x081, 0x102 };
    for (int k = 0; k < 3; k++)
        if (!dmem_is(g, bases[k], tmpl, 16))
            ab_fail(c, "background: dmem 0x%x is not D_00253560", bases[k]);
    uint64_t tag = ab_rd_u64(tmpl);
    if (!((tag >> 46) & 1))
        ab_fail(c, "background: D_00253560 has no PRIM (PRE 0)");
    uint32_t prim = (uint32_t)((tag >> 47) & 0x7FF);
    const uint8_t *consts = ab_elf_va(c, 0x2535B0, 0x40);
    uint8_t upload[64];
    size_t ulen = 0;
    for (int k = 0; k < 4; k++) {
        uint8_t l = g->dlen[0x204 + k];
        size_t len = l == 0xFF ? 0 : l;
        memcpy(upload + ulen, g->dmem[0x204 + k], len);
        ulen += len;
    }
    if (ulen != 64 || memcmp(upload, consts, 8) || memcmp(upload + 12, consts + 12, 52))
        ab_fail(c, "background: uploaded grid constants differ from D_002535B0..EF");
    if (!g->has[0x47] || !g->has[0x4E])
        ab_fail(c, "background: channel list sets no TEST_1/ZBUF_1");
    uint64_t test = g->regs[0x47], zbuf = g->regs[0x4E];
    if (((test >> 16) & 1) != 1 || ((test >> 17) & 3) != 1 || ((test & 1) && ((test >> 1) & 7) != 1) ||
        ((test >> 14) & 1) || ((zbuf >> 32) & 1) != 1)
        ab_fail(c, "background: channel 3's TEST_1/ZBUF_1 state is refused");
    if (!g->has[0x08] || !g->has[0x14])
        ab_fail(c, "background: channel list sets no CLAMP_1/TEX1_1");
    uint8_t *lm = ab_gs_area_localmem(c, area, sub);
    uint32_t tbp = (uint32_t)(tex0 & 0x3FFF), tbw = (uint32_t)((tex0 >> 14) & 0x3F);
    unsigned psm = (unsigned)((tex0 >> 20) & 0x3F), tw = (unsigned)((tex0 >> 26) & 0xF), th = (unsigned)((tex0 >> 30) & 0xF);
    uint32_t cbp = (uint32_t)((tex0 >> 37) & 0x3FFF);
    if (psm != 0x13 || ((tex0 >> 51) & 0xF) || ((tex0 >> 55) & 1) || ((tex0 >> 56) & 0x1F) || tbw % 2)
        ab_fail(c, "background: TEX0 is not PSMT8 with a PSMCT32 CSM1 CLUT at CSA 0");
    if ((size_t)cbp * 256 + 1024 > AB_GS_LOCALMEM)
        ab_fail(c, "background: the CLUT is outside GS memory");
    uint8_t clut[1024];
    ab_gs_clut256(lm, cbp, clut);
    uint32_t w = 1u << tw, h = 1u << th;
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMBG", 4);
    ab_put_u32(&b, 2);
    ab_put_u32(&b, w);
    ab_put_u32(&b, h);
    ab_put_u64(&b, tex0);
    ab_put_u64(&b, g->regs[0x08]);
    ab_put_u64(&b, g->regs[0x14]);
    ab_put_u32(&b, rgbaq);
    ab_put_u32(&b, prim);
    static const int fk[9] = { 0, 1, 4, 5, 8, 9, 10, 12, 13 };
    for (int k = 0; k < 9; k++)
        ab_put(&b, consts + 4 * fk[k], 4);
    ab_put_u32(&b, 1);
    ab_put_u64(&b, test);
    ab_put_u64(&b, zbuf);
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            size_t at = (size_t)tbp * 256 + ab_gs_psmt8_byte((int)x, (int)y, (int)(tbw / 2));
            if (at >= AB_GS_LOCALMEM)
                ab_fail(c, "background: texel outside GS memory");
            const uint8_t *e = clut + lm[at] * 4;
            ab_put_u8(&b, e[0]);
            ab_put_u8(&b, e[1]);
            ab_put_u8(&b, e[2]);
            ab_put_u8(&b, e[3] * 2 > 255 ? 255 : (uint8_t)(e[3] * 2));
        }
    ab_write_buf(c, "scene_snow/background.embg", &b);
    /* the manifest line, added (update_manifest) only when scene.txt lacks it */
    const char *line = "background background.embg";
    ab_buf m;
    ab_buf_init(&m, c);
    int have = 0;
    if (ab_out_exists(c, "scene_snow/scene.txt")) {
        ab_view t = ab_read_out(c, "scene_snow/scene.txt");
        size_t ls = 0;
        for (size_t k = 0; k <= t.n; k++)
            if (k == t.n || t.p[k] == '\n') {
                size_t len = k - ls;
                const char *l0 = (const char *)t.p + ls;
                /* Python splitlines also splits at \r; the manifests use \n only */
                if (len == strlen(line) && !memcmp(l0, line, len))
                    have = 1;
                if (!(len >= 11 && !memcmp(l0, "background ", 11)) && !(k == t.n && len == 0)) {
                    ab_put(&m, l0, len);
                    ab_put_u8(&m, '\n');
                }
                ls = k + 1;
            }
    }
    if (!have) {
        ab_puts(&m, line);
        ab_put_u8(&m, '\n');
        ab_write_buf(c, "scene_snow/scene.txt", &m);
    }
}

/* ---- font: assets/font.emfn (export_font.py's layout) from module 0's resource slots 0 (tall)
   and 1 (small), which the boot loads with 001FF1E0(0) ---- */

static int tall_advance(int code)   /* func_001CBE10, by raw character code */
{
    static const unsigned char adv[][2] = {
        { 0x20, 5 }, { 0x21, 4 }, { 0x27, 4 }, { 0x28, 8 }, { 0x29, 8 }, { 0x2C, 6 }, { 0x2E, 5 },
        { 0x2F, 8 }, { 0x3A, 7 }, { 0x3B, 8 }, { 0x49, 4 }, { 0x4A, 7 }, { 0x4D, 12 }, { 0x57, 12 },
        { 0x5B, 8 }, { 0x5C, 8 }, { 0x5D, 8 }, { 0x60, 5 }, { 0x66, 8 }, { 0x69, 4 }, { 0x6A, 6 },
        { 0x6C, 4 }, { 0x6D, 12 }, { 0x72, 9 }, { 0x77, 12 }, { 0x82, 6 }, { 0x84, 8 }, { 0x8B, 9 },
        { 0x91, 6 }, { 0x92, 6 }, { 0x93, 8 }, { 0x94, 8 }, { 0x9B, 9 }, { 0xA1, 4 }, { 0xA6, 6 },
    };
    for (size_t i = 0; i < sizeof adv / sizeof adv[0]; i++)
        if (adv[i][0] == code)
            return adv[i][1];
    return 9;
}

static void part_font(ab_ctx *c)
{
    enum { SHEET_W = 512, TALL_W = 12, TALL_H = 20, TALL_BYTES = 30, SMALL_W = 16, SMALL_H = 16, SMALL_BYTES = 32 };
    ab_block b = ab_top_block(c, 0);
    uint32_t ti = b.count + b.b_count, t[3] = { 0, 0, 0 };
    int seen[3] = { 0, 0, 0 };
    for (uint32_t i = 0; i < b.files; i++) {
        size_t at = 0x20 + 8 * (size_t)ti + 4 * i;
        if (at + 4 > b.room)
            ab_fail(c, "module 0: pointer table runs past the block");
        uint32_t w = ab_rd_u32(b.raw + at);
        if (w >> 24 < 3) {
            t[w >> 24] = w & 0xFFFFFF;
            seen[w >> 24] = 1;
        }
    }
    if (!seen[0] || !seen[1] || !seen[2] || !(t[0] < t[1] && t[1] < t[2]))
        ab_fail(c, "module 0: font slots out of order");
    ab_view region = ab_data_read(c, (uint64_t)b.offset + b.resident + t[0], t[2] - t[0]);
    const uint8_t *tall = region.p, *small = region.p + (t[1] - t[0]);
    int tall_count = (int)((t[1] - t[0]) / TALL_BYTES), small_count = (int)((t[2] - t[1]) / SMALL_BYTES);
    int prt = SHEET_W / TALL_W, prs = SHEET_W / SMALL_W;
    int small_y0 = (tall_count + prt - 1) / prt * TALL_H;
    int sheet_h = small_y0 + (small_count + prs - 1) / prs * SMALL_H;
    uint8_t *sheet = ab_alloc(c, (size_t)SHEET_W * sheet_h * 4);
    memset(sheet, 0, (size_t)SHEET_W * sheet_h * 4);
    ab_buf g;
    ab_buf_init(&g, c);
    for (int i = 0; i < tall_count; i++) {
        int u = (i % prt) * TALL_W, v = (i / prt) * TALL_H;
        const uint8_t *raw = tall + (size_t)i * TALL_BYTES;
        for (int r = 0; r < 20; r++) {
            const uint8_t *q = raw + (r / 2) * 3;
            uint32_t bits = r % 2 == 0 ? (uint32_t)q[0] | (uint32_t)(q[1] & 0xF) << 8 : (uint32_t)(q[1] >> 4) | (uint32_t)q[2] << 4;
            for (int x = 0; x < TALL_W; x++) {
                uint8_t *o = sheet + (((size_t)(v + r) * SHEET_W + u + x) * 4);
                o[0] = o[1] = o[2] = 0xFF;
                o[3] = (bits >> x) & 1 ? 0xFF : 0;
            }
        }
        ab_put_u16(&g, (unsigned)u);
        ab_put_u16(&g, (unsigned)v);
        ab_put_u8(&g, TALL_W);
        ab_put_u8(&g, TALL_H);
        ab_put_u8(&g, (uint8_t)tall_advance(i + 0x20));
        ab_put_u8(&g, 0);
    }
    for (int i = 0; i < small_count; i++) {
        int u = (i % prs) * SMALL_W, v = small_y0 + (i / prs) * SMALL_H;
        const uint8_t *raw = small + (size_t)i * SMALL_BYTES;
        for (int r = 0; r < 16; r++) {
            uint32_t bits = (uint32_t)raw[r * 2] | (uint32_t)raw[r * 2 + 1] << 8;
            for (int x = 0; x < SMALL_W; x++) {
                uint8_t *o = sheet + (((size_t)(v + r) * SHEET_W + u + x) * 4);
                o[0] = o[1] = o[2] = 0xFF;
                o[3] = (bits >> x) & 1 ? 0xFF : 0;
            }
        }
        ab_put_u16(&g, (unsigned)u);
        ab_put_u16(&g, (unsigned)v);
        ab_put_u8(&g, SMALL_W);
        ab_put_u8(&g, SMALL_H);
        ab_put_u8(&g, SMALL_W);
        ab_put_u8(&g, 0);
    }
    ab_buf o;
    ab_buf_init(&o, c);
    ab_put(&o, "EMFN", 4);
    uint32_t hdr[13] = { 1, SHEET_W, (uint32_t)sheet_h, 2, (uint32_t)(tall_count + small_count),
                         0, (uint32_t)tall_count, TALL_W, TALL_H, (uint32_t)tall_count, (uint32_t)small_count, SMALL_W, SMALL_H };
    for (int i = 0; i < 13; i++)
        ab_put_u32(&o, hdr[i]);
    ab_put(&o, g.p, g.n);
    ab_put(&o, sheet, (size_t)SHEET_W * sheet_h * 4);
    ab_write_buf(c, "font.emfn", &o);
}

/* ---- objects: scene_snow/object_textures.emot / .json (tools/export_object_textures.py) ---- */

#define BLOCK_QWORDS 0x82u
#define FACE_BLOCK_QWORDS 0x163u
#define MODEL_TABLE 0x123000u           /* the AREA11 model table in the chunk15 concatenation */
#define STATIC_BANK 0x304000u           /* the static-object bank in the same concatenation */
#define STATIC_BLOCK_BYTES 0x820u

static uint32_t vu32(ab_ctx *c, ab_view v, size_t at) { return ab_u32(c, v, at); }

/* export_world_models.model_record: the block count; *bytes = skeleton + 0x50 bones */
static uint32_t model_record(ab_ctx *c, ab_view d, size_t off, int ident, size_t *bytes)
{
    uint32_t blocks = vu32(c, d, off), qwc = vu32(c, d, off + 4), bones = vu32(c, d, off + 8),
             skel = vu32(c, d, off + 12);
    if (blocks < 1 || qwc != blocks * BLOCK_QWORDS || bones > 0xFF || skel != 0x40 + 16 * qwc)
        ab_fail(c, "model %#04x: header %u/%#x/%u/%#x is not a block model", ident, blocks, qwc, bones, skel);
    for (uint32_t b = 0; b < blocks; b++) {
        size_t blk = off + 0x40 + 16 * BLOCK_QWORDS * b, tl = blk + 16 * (BLOCK_QWORDS - 1);
        if (vu32(c, d, blk) || vu32(c, d, blk + 4) || vu32(c, d, blk + 8) != 0x01000404 ||
            vu32(c, d, blk + 12) != 0x6C808000 || vu32(c, d, tl) != (b ? 0x17000000u : 0x14000000u) ||
            vu32(c, d, tl + 4) || vu32(c, d, tl + 8) || vu32(c, d, tl + 12))
            ab_fail(c, "model %#04x block %u: VIF codes are not STCYCL + UNPACK 128 + MSCAL/MSCNT", ident, b);
    }
    if (bytes)
        *bytes = skel + 0x50u * bones;
    return blocks;
}

static void block_tex0(ab_ctx *c, ab_texset *s, ab_view d, size_t off, uint32_t blocks, const char *label)
{
    int l = ab_texset_label(s, label);
    for (uint32_t b = 0; b < blocks; b++) {
        size_t blk = off + 0x40 + 16 * BLOCK_QWORDS * b;
        for (int i = 0; i < 32; i++)
            ab_texset_add(s, ab_u64(c, d, blk + 16 + 64 * (size_t)i) & AB_CLD_MASK, l);
    }
}

static void face_tex0(ab_ctx *c, ab_texset *s, ab_view d, size_t off, const char *label)
{
    uint32_t blocks = vu32(c, d, off), w04 = vu32(c, d, off + 4);
    if (!(blocks > 0 && blocks < 0x100) || (w04 & 0xFFFF) != blocks * FACE_BLOCK_QWORDS)
        ab_fail(c, "%s: not a face resource (%u blocks, +0x04 %#x)", label, blocks, w04);
    int l = ab_texset_label(s, label);
    for (uint32_t b = 0; b < blocks; b++) {
        size_t blk = off + 0x40 + 16 * FACE_BLOCK_QWORDS * b;
        if (vu32(c, d, blk + 8) != 0x01000404 || vu32(c, d, blk + 12) != 0x6C008000 ||
            vu32(c, d, blk + 16 * 257 + 8) != 0x01000404 || vu32(c, d, blk + 16 * 257 + 12) != 0x6C608100)
            ab_fail(c, "%s: block %u is not UNPACK 256 + UNPACK 96", label, b);
        for (int i = 0; i < 32; i++) {
            size_t q = 11 * (size_t)i;
            ab_texset_add(s, ab_u64(c, d, blk + 16 * (q + (q < 256 ? 1 : 2))) & AB_CLD_MASK, l);
        }
    }
}

/* the chunk15 files f00..fNN concatenated (export_world_models / export_static_world) */
static ab_view chunk15(ab_ctx *c)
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

static const int EQUIPMENT_IDS[] = {0x2F, 0x30, 0x40, 0x6D, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38,
                                    0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x6A};
static const int ITEM_IDS[] = {0x72};
static const int ROGER_EQUIPMENT_IDS[] = {0x6B};
static const int SHOT_IDS[] = {0x07, 0x08, 0x0B, 0x0D, 0x0E, 0x0F, 0x19};
static const int BREAK_IDS[] = {0x1C, 0x1E, 0x22};

static void object_tex0(ab_ctx *c, ab_texset *s, int *static_label)
{
    ab_view cat = chunk15(c);
    /* export_world_models.build: the AREA11 model bank */
    uint32_t count = vu32(c, cat, MODEL_TABLE);
    if (!(count > 0 && count < 64))
        ab_fail(c, "table word 0 = %u: not the AREA11 model table", count);
    size_t offs[64], ends[64], span = 0;
    uint32_t nblocks[64];
    for (uint32_t id = 0; id < count; id++) {
        int32_t o = (int32_t)vu32(c, cat, MODEL_TABLE + 4 + 4 * id) >> 2 << 2;
        if (o < (int32_t)(4 + 4 * count))
            ab_fail(c, "model %#04x: offset %#x inside the table", id, o);
        size_t bytes;
        nblocks[id] = model_record(c, cat, MODEL_TABLE + (size_t)o, (int)id, &bytes);
        offs[id] = (size_t)o;
        ends[id] = (size_t)o + bytes;
        if (ends[id] > span)
            span = ends[id];
    }
    for (uint32_t a = 0; a < count; a++)
        for (uint32_t b = 0; b < count; b++)
            if (a != b && (offs[a] < offs[b] || (offs[a] == offs[b] && a < b)) && ends[a] > offs[b])
                ab_fail(c, "models %#04x and %#04x overlap", a, b);
    ab_view bank = ab_sub(c, cat, MODEL_TABLE, span);
    for (uint32_t id = 0; id < count; id++)
        block_tex0(c, s, bank, offs[id], nblocks[id], ab_fmt(c, "0x%x", id));

    /* player_tex0 */
    ab_view player = ab_extract(c, "chunk28/f00_id3b.bin");
    size_t pbytes;
    uint32_t pblocks = model_record(c, player, 0, 0x3B, &pbytes);
    if (pbytes > player.n)
        ab_fail(c, "chunk28/f00_id3b.bin: the model needs %#zx bytes, the file has %#zx", pbytes, player.n);
    block_tex0(c, s, ab_sub(c, player, 0, pbytes), 0, pblocks, "player 0x3b");
    ab_view lib = ab_extract(c, "chunk27/f01_id37.bin");
    uint32_t lcount = vu32(c, lib, 0);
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
            int32_t o = (int32_t)vu32(c, lib, 4 + 4 * (size_t)id) >> 2 << 2;
            if (o < 0)
                ab_fail(c, "chunk27/f01_id37.bin: %s id %#x at a negative offset", kinds[k].kind, id);
            uint32_t blocks = model_record(c, lib, (size_t)o, id, NULL);
            block_tex0(c, s, lib, (size_t)o, blocks, ab_fmt(c, "%s 0x%x", kinds[k].kind, id));
        }
    ab_view roger = ab_extract(c, "chunk15/f18_id94.bin");
    block_tex0(c, s, roger, 0x35000, model_record(c, roger, 0x35000, 0x47, NULL), "roger 0x47");
    face_tex0(c, s, roger, 0x86000, "roger face 0x88");
    face_tex0(c, s, ab_extract(c, "chunk03/f16_id18.bin"), 0, "dennis face 0x18");

    /* static_tex0: export_static_world.bank_extent's entries 1..n-1 */
    int sl = ab_texset_label(s, "static bank");
    *static_label = sl;
    uint32_t n = vu32(c, cat, STATIC_BANK);
    if (!(n > 1 && n < 0x10000))
        ab_fail(c, "bank entry count %#x: not a bank", n);
    size_t *eoff = ab_alloc(c, sizeof(size_t) * n), send = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t off = vu32(c, cat, STATIC_BANK + 4 + 4 * (size_t)i) >> 2 << 2;
        if ((off & 0x80000000u) || STATIC_BANK + (size_t)off + 0x40 > cat.n)
            ab_fail(c, "bank entry %u: offset %#x outside the files", i, off);
        size_t o = STATIC_BANK + off, end;
        if (i == 0) {
            end = off + 0x20 + (size_t)vu32(c, cat, o) * vu32(c, cat, o + 4) * 16;
        } else {
            uint32_t cnt = vu32(c, cat, o);
            if ((cnt & 0x80000000u) || cnt > 0x10000)
                ab_fail(c, "bank entry %u: block count %#x", i, cnt);
            end = off + 0x40 + (size_t)cnt * STATIC_BLOCK_BYTES;
        }
        eoff[i] = off;
        if (end > send)
            send = end;
    }
    send = (send + 15) & ~(size_t)15;
    if (STATIC_BANK + send > cat.n)
        ab_fail(c, "bank span %#zx runs past the files", send);
    ab_view sbank = ab_sub(c, cat, STATIC_BANK, send);
    for (uint32_t i = 1; i < n; i++) {
        uint32_t cnt = vu32(c, sbank, eoff[i]);
        for (uint32_t b = 0; b < cnt; b++) {
            size_t blk = eoff[i] + 0x40 + STATIC_BLOCK_BYTES * b;
            uint8_t tail = ab_sub(c, sbank, blk + 0x813, 1).p[0];
            if (vu32(c, sbank, blk + 8) != 0x01000404 || vu32(c, sbank, blk + 12) != 0x6C808000 ||
                (tail != 0x14 && tail != 0x17))
                ab_fail(c, "static bank object %u block %u: not STCYCL 4,4 + UNPACK 128 + MSCAL / MSCNT", i, b);
            for (int v = 0; v < 32; v++)
                ab_texset_add(s, ab_u64(c, sbank, blk + 16 + 64 * (size_t)v) & AB_CLD_MASK, sl);
        }
    }
}

static int forms_ok(ab_tex0f f, int tfx_ok)
{
    return (f.psm == AB_PSMT8 || f.psm == AB_PSMT4) && !f.cpsm && !f.csm && !f.csa && f.tcc == 1 && tfx_ok &&
           f.tw > 0 && f.tw <= 10 && f.th > 0 && f.th <= 10;
}

/* the texels of every entry, the EMOT and its JSON index ("models" or "users" lists) */
static void write_emot(ab_ctx *c, ab_texset *s, const ab_residency *res, const char *rel, const char *users_key,
                       int with_tfx, ab_json *not_exported)
{
    ab_texent **e;
    int n = ab_texset_sorted(s, &e);
    uint8_t **tx = ab_alloc(c, sizeof(*tx) * (size_t)(n + 1));
    size_t *sz = ab_alloc(c, sizeof(*sz) * (size_t)(n + 1));
    for (int i = 0; i < n; i++)
        tx[i] = ab_tex_resident(c, res, e[i]->tex0, 0, &sz[i]);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_emot(&b, e, tx, sz, n);
    ab_write_buf(c, rel, &b);
    ab_json *index = ab_j_arr(c);
    for (int i = 0; i < n; i++) {
        ab_tex0f f = ab_tex0_fields(e[i]->tex0);
        ab_json *o = ab_j_obj(c);
        ab_j_set(o, "tex0", ab_j_str(c, ab_fmt(c, "0x%llx", (unsigned long long)e[i]->tex0)));
        ab_j_set(o, "width", ab_j_int(c, 1 << f.tw));
        ab_j_set(o, "height", ab_j_int(c, 1 << f.th));
        ab_j_set(o, "psm", ab_j_str(c, ab_fmt(c, "0x%x", f.psm)));
        if (with_tfx)
            ab_j_set(o, "tfx", ab_j_int(c, f.tfx));
        ab_j_set(o, users_key, ab_texset_users(s, e[i]));
        char *h = ab_sha256_hex(c, tx[i], sz[i]);
        h[16] = 0;
        ab_j_set(o, "sha256", ab_j_str(c, h));
        ab_j_push(index, o);
    }
    ab_json *r = ab_j_obj(c);
    ab_j_set(r, "count", ab_j_int(c, n));
    ab_j_set(r, "bytes", ab_j_int(c, (int64_t)b.n));
    ab_j_set(r, "source", ab_j_str(c, "disc (FirstLevel.world(), docs/DISC_TEXTURES.md)"));
    ab_j_set(r, "cross_checked_captures", ab_j_arr(c));
    ab_j_set(r, "textures", index);
    ab_j_set(r, "not_exported", not_exported ? not_exported : ab_j_arr(c));
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, r, 1, 0);
    ab_put(&j, "\n", 1);
    size_t L = strlen(rel);
    ab_write_buf(c, ab_fmt(c, "%.*s.json", (int)(L - 5), rel), &j);
}

static void part_objects(ab_ctx *c, const ab_residency *res)
{
    ab_texset s;
    int sl;
    ab_texset_init(&s, c);
    object_tex0(c, &s, &sl);
    ab_json *left = ab_j_arr(c);
    ab_texent **e;
    int n = ab_texset_sorted(&s, &e);
    for (int i = 0; i < n; i++) {
        ab_tex0f f = ab_tex0_fields(e[i]->tex0);
        int tfx_ok = f.tfx == 2 || (f.tfx == 0 && ab_texset_only(&s, e[i], sl));
        if (forms_ok(f, tfx_ok))
            continue;
        if (ab_texset_any_not_prefixed(&s, e[i], "equipment "))
            ab_fail(c, "TEX0 %#018llx: not the PSMT8/PSMT4 CSM1 HIGHLIGHT form", (unsigned long long)e[i]->tex0);
        ab_json *o = ab_j_obj(c);
        ab_j_set(o, "tex0", ab_j_str(c, ab_fmt(c, "0x%llx", (unsigned long long)e[i]->tex0)));
        ab_j_set(o, "models", ab_texset_users(&s, e[i]));
        ab_j_push(left, o);
        e[i]->alive = 0;
    }
    write_emot(c, &s, res, "scene_snow/object_textures.emot", "models", 0, left);
}

/* ---- page: scene_snow/page_textures.emot / .json (tools/export_page_textures.py) ---- */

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

static void part_page(ab_ctx *c, const ab_residency *res, ab_view ov)
{
    static const uint64_t RING[3] = {0x20040F8555322078ull, 0x200418851532218Cull, 0x2004108555322080ull};
    static const uint64_t FLARE[2] = {0x20045D05554221F6ull, 0x20048D0599422050ull};
    static const uint32_t EXTRA_BLOCKS[] = {0x002560D0, 0x00256160, 0x00255620, 0x002561F0, 0x00255590,
                                            0x00268480, 0x00268510, 0x00255320};
    ab_view elf = ab_elf(c);
    if (ov.n < 12 || memcmp(ov.p, "MWo3", 4) || ab_u32(c, ov, 8) != OVERLAY_VADDR)
        ab_fail(c, "extract/OVERLAY/AREA11.BIN: not the AREA11 overlay at 0x823500");
    ab_texset s;
    ab_texset_init(&s, c);
    uint32_t blocks[1 + 8 + 8];
    int nb = 0;
    blocks[nb++] = 0x00253670;
    for (int k = 0; k < 8; k++)
        blocks[nb++] = 0x002565E0 + 0x90 * (uint32_t)k;
    for (size_t k = 0; k < sizeof EXTRA_BLOCKS / sizeof EXTRA_BLOCKS[0]; k++)
        blocks[nb++] = EXTRA_BLOCKS[k];
    for (int k = 0; k < nb; k++)
        page_add(&s, ab_u64(c, elf, blocks[k] + 0x70 - 0x100000 + 0x300),
                 ab_fmt(c, "001CFBE0 source 0x%08x", blocks[k]));
    page_add(&s, ab_u64(c, elf, WEATHER_DESCRIPTOR + 0x70 - 0x100000 + 0x300),
             ab_fmt(c, "001CFFE0 weather descriptor 0x%08x", WEATHER_DESCRIPTOR));
    page_add(&s, ab_u64(c, ov, FLAME_FILE_OFFSET + 0x70), "001D04B0 flame descriptor 0x00828340");
    page_add(&s, DECAL_TEX0, "001F8D30 decal");
    page_add(&s, MARKER_TEX0, "001F4D40 / 001F4BF0 glow marker");
    page_add(&s, DOT_TEX0, "001854E0 / 00185760 laser dot");
    for (int k = 0; k < 3; k++)
        page_add(&s, RING[k], "001F0460 ring decal");
    for (int k = 0; k < 2; k++)
        page_add(&s, FLARE[k], "00187780 / 00187690 lamp flare");
    page_add(&s, CABLE_SPRITE_TEX0, "001EAB50 cable-hit sprite");
    page_add(&s, CABLE_STRIP_TEX0, "0021A500 cable strand strip");
    ab_texent **e;
    int n = ab_texset_sorted(&s, &e);
    for (int i = 0; i < n; i++) {
        ab_tex0f f = ab_tex0_fields(e[i]->tex0);
        if (!forms_ok(f, 1))
            ab_fail(c, "TEX0 %#018llx: not a CT32-CLUT PSMT8/PSMT4 TCC 1 texture", (unsigned long long)e[i]->tex0);
    }
    write_emot(c, &s, res, "scene_snow/page_textures.emot", "users", 1, NULL);
}

/* ---- status_models: assets/status_models (tools/export_status_models.py write) ---- */

#define SM_NODES 21
static const int SM_CLIPS[] = {0x1C2, 0x0A};
static const int SM_GLYPHS[] = {0x2F, 0x40, 0x30, 0x31, 0x32, 0x38, 0x33, 0x34, 0x35,
                                0x36, 0x37, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x6D};
static const struct { uint32_t token; const char *file, *name; int mode, costume; } SM_VARIANTS[] = {
    {0x0028A584, "chunk28/f02_id3d.bin", "menu_player_3d", 2, 0},
    {0x0028A58C, "chunk28/f04_id3f.bin", "menu_player_3f", 0, 2},
    {0x0028A590, "chunk28/f05_id40.bin", "menu_player_40", 1, 0},
};

static void sm_check_resident(ab_ctx *c, const ab_residency *r, const ab_mesh *m)
{
    for (int i = 0; i < m->ntex; i++) {
        size_t n;
        ab_tex_resident(c, r, m->texes[i].key, AB_TEXF_T4_ELSE, &n);
    }
}

/* an EMSK entry: the token, the node count, each node's parent and 64-byte bind */
static void sm_emsk(ab_buf *b, uint32_t token, int count, const int32_t *parents, const uint8_t **bind)
{
    ab_put_u32(b, token);
    ab_put_u32(b, (uint32_t)count);
    for (int i = 0; i < count; i++) {
        ab_put_i32(b, parents[i]);
        ab_put(b, bind[i], 64);
    }
}

/* menu_player.empc: the player bank's clips 0x1C2 / 0x0A (OpeningClip's channels) */
static void sm_empc(ab_ctx *c, ab_view bank, const int32_t *parents, ab_buf *out)
{
    int nclips = (int)(sizeof SM_CLIPS / sizeof SM_CLIPS[0]);
    ab_put(out, "EMPC", 4);
    ab_put_u32(out, 1);
    ab_put_u32(out, SM_NODES);
    ab_put_u32(out, (uint32_t)nclips);
    for (int i = 0; i < SM_NODES; i++)
        ab_put_i32(out, parents[i]);
    for (int k = 0; k < nclips; k++) {
        int cid = SM_CLIPS[k];
        uint32_t at = ab_u32(c, bank, 4 + 4 * (size_t)cid);
        int bones = ab_u16(c, bank, at), length = ab_u16(c, bank, at + 2);
        int next = (int16_t)ab_u16(c, bank, at + 4), blend = (int16_t)ab_u16(c, bank, at + 6);
        if (bones != SM_NODES || (next != -1 && next != -2) || blend != 0)
            ab_fail(c, "status_models: clip 0x%x is %d nodes, next %d, blend %d", cid, bones, next, blend);
        if (ab_u32(c, bank, at + 20) != 0)
            ab_fail(c, "status_models: clip 0x%x carries events", cid);
        for (int i = 0; i < bones; i++) {
            int32_t p = (int32_t)ab_u32(c, bank, at + 0x20 + 4 * (size_t)i);
            if (p >= i)
                ab_fail(c, "status_models: clip 0x%x hierarchy is not parent-first", cid);
            if (p != parents[i])
                ab_fail(c, "status_models: clip 0x%x hierarchy differs from the model", cid);
        }
        size_t table[3];
        for (int t = 0; t < 3; t++)
            table[t] = at + ab_u32(c, bank, at + 8 + 4 * (size_t)t);
        ab_put_u16(out, (unsigned)cid);
        ab_put_u16(out, (unsigned)length);
        ab_put_i16(out, next);
        ab_put_u16(out, (unsigned)blend);
        for (int i = 0; i < bones; i++)
            for (int t = 0; t < 3; t++) {
                ab_ckey *keys;
                int n = ab_channel_keys(c, bank, table[t], i, t == 0, &keys);
                if (keys[0].time != 0 || n < 2 || keys[1].time == 0)
                    ab_fail(c, "status_models: clip 0x%x node %d channel %d does not start at zero", cid, i, t);
                ab_put_u32(out, (uint32_t)n);
                for (int j = 0; j < n; j++) {
                    ab_put_u16(out, keys[j].time);
                    ab_put_u16(out, (unsigned)keys[j].hold);
                    for (int v = 0; v < 4; v++)
                        ab_put_f32(out, keys[j].v[v]);
                }
            }
    }
}

static void part_status_models(ab_ctx *c, const ab_residency *res)
{
    ab_view player = ab_extract(c, "chunk28/f00_id3b.bin");
    ab_view bank = ab_extract(c, "chunk28/f01_id3c.bin");
    ab_view lib = ab_extract(c, "chunk27/f01_id37.bin");
    int nglyph = (int)(sizeof SM_GLYPHS / sizeof SM_GLYPHS[0]);
    ab_mesh pm;
    ab_mesh_skinned(c, &pm, player);
    /* the residency check over the world: the player's keys and every glyph's placed-mesh keys */
    sm_check_resident(c, res, &pm);
    for (int g = 0; g < nglyph; g++) {
        ab_mesh gm;
        ab_mesh_placed(c, &gm, lib, (uint32_t)SM_GLYPHS[g]);
        sm_check_resident(c, res, &gm);
    }
    ab_buf emsk, b;
    ab_buf_init(&emsk, c);
    int nemsk = 0;
    int32_t parents[64], vparents[64];
    const uint8_t *bind[64];
    int count = ab_skeleton(c, player, parents, bind, 64);
    if (count != SM_NODES || pm.max_slot >= count)
        ab_fail(c, "status_models: menu player has %d nodes, max slot %d", count, pm.max_slot);
    ab_buf_init(&b, c);
    ab_emdl_static(c, &b, &pm, parents, count, res->lm, 0);
    ab_write_buf(c, "status_models/menu_player.emdl", &b);
    sm_emsk(&emsk, 0x0028A57C, count, parents, bind);
    nemsk++;
    ab_buf_init(&b, c);
    sm_empc(c, bank, parents, &b);
    ab_write_buf(c, "status_models/menu_player.empc", &b);
    /* the glyph models */
    uint32_t ndir = ab_u32(c, lib, 0);
    for (int g = 0; g < nglyph; g++) {
        if ((uint32_t)SM_GLYPHS[g] >= ndir)
            ab_fail(c, "status_models: glyph 0x%x beyond the library directory", SM_GLYPHS[g]);
        uint32_t off = ab_u32(c, lib, 4 + 4 * (size_t)SM_GLYPHS[g]);
        if (off >= lib.n)
            ab_fail(c, "status_models: glyph 0x%x offset beyond the library", SM_GLYPHS[g]);
        ab_view model = {lib.p + off, lib.n - off};
        int32_t gp[64];
        const uint8_t *gb[64];
        int gc = ab_skeleton(c, model, gp, gb, 64);
        ab_mesh gm;
        if (gc == 1) {
            ab_mesh_placed(c, &gm, lib, (uint32_t)SM_GLYPHS[g]);
        } else {
            ab_mesh_nodes(c, &gm, lib, off);
            uint32_t mx = 0;
            for (int v = 0; v < gm.nv; v++)
                if (gm.bone[v] > mx)
                    mx = gm.bone[v];
            if (!gm.nv || mx >= (uint32_t)gc)
                ab_fail(c, "status_models: model at 0x%x: vertex slots outside its %d nodes", off, gc);
        }
        ab_buf_init(&b, c);
        ab_emdl_static(c, &b, &gm, gp, gc, res->lm, 0);
        ab_write_buf(c, ab_fmt(c, "status_models/letter_%02x.emdl", SM_GLYPHS[g]), &b);
        sm_emsk(&emsk, (uint32_t)SM_GLYPHS[g], gc, gp, gb);
        nemsk++;
    }
    /* the menu player's other models, each with its own player texture packet */
    for (size_t k = 0; k < sizeof SM_VARIANTS / sizeof SM_VARIANTS[0]; k++) {
        ab_view src = ab_extract(c, SM_VARIANTS[k].file);
        ab_gsimg world = ab_fl_world(c, 11, 0, SM_VARIANTS[k].mode, SM_VARIANTS[k].costume);
        ab_residency vr;
        ab_residency_init(c, &vr, &world);
        ab_mesh vm;
        ab_mesh_skinned(c, &vm, src);
        sm_check_resident(c, &vr, &vm);
        const uint8_t *vb[64];
        int vc = ab_skeleton(c, src, vparents, vb, 64);
        if (vc != SM_NODES || vm.max_slot >= vc || memcmp(vparents, parents, sizeof(int32_t) * SM_NODES))
            ab_fail(c, "status_models: %s differs from the menu player's skeleton", SM_VARIANTS[k].name);
        ab_buf_init(&b, c);
        ab_emdl_static(c, &b, &vm, parents, vc, vr.lm, 0);
        ab_write_buf(c, ab_fmt(c, "status_models/%s.emdl", SM_VARIANTS[k].name), &b);
        sm_emsk(&emsk, SM_VARIANTS[k].token, vc, vparents, vb);
        nemsk++;
    }
    ab_buf_init(&b, c);
    ab_put(&b, "EMSK", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, (uint32_t)nemsk);
    ab_put(&b, emsk.p, emsk.n);
    ab_write_buf(c, "status_models/models.emsk", &b);
}

void step_disc_textures(ab_ctx *c)
{
    ab_view ov = ab_extract(c, "OVERLAY/AREA11.BIN");
    ab_discstate s;
    ab_gsimg world = ab_fl_world(c, 11, 0, 0, 0);
    ab_residency res;
    ab_residency_init(c, &res, &world);
    part_objects(c, &res);
    part_page(c, &res, ov);
    part_status_models(c, &res);
    {
        ab_buf hub;
        ab_buf_init(&hub, c);
        ab_status_hub_emha(c, &res, &hub);
        ab_write_buf(c, "scene_snow/panel/status_hub_atlas.emha", &hub);
    }
    {
        ab_gsimg page = ab_fl_page(c, &world, 0x1F);   /* ITEM root page module */
        ab_residency pres;
        ab_buf b;
        ab_residency_init(c, &pres, &page);
        ab_buf_init(&b, c);
        ab_item_root_emir(c, &pres, &b);
        ab_write_buf(c, "scene_snow/panel/item_root.emir", &b);
        page = ab_fl_page(c, &world, 0x21);             /* BATTERY page module */
        ab_residency_init(c, &pres, &page);
        ab_buf_init(&b, c);
        ab_battery_emba(c, &pres, &b);
        ab_write_buf(c, "scene_snow/panel/battery.emba", &b);
    }
    ab_first_frame(c, &s);
    part_font(c);
    part_interaction(c, &s, ov);
    part_background(c, &s);
}

/* disc_textures_bg (export_disc_textures.py --only background): the background part alone */
void step_disc_textures_bg(ab_ctx *c)
{
    ab_discstate s;
    ab_first_frame(c, &s);
    part_background(c, &s);
}
