/* status_pages (tools/export_status_pages.py): what the status pages read at run time, in
 * status_pages/status_pages.emsp (docs/STATUS_PAGES.md): the original .data windows the page
 * translations read by address plus the boot bank's record / help / icon containers; the first
 * level's GS memory after a New Game with its covered-block bitmap; for each page module and for
 * 0020CDC0's 00200970(1) restore, the GS blocks that step writes and their bytes; the page
 * modules' resource-slot relocations. The GS memory is ab_gsworld's FirstLevel replay; the report's
 * buffer list walks the same sections in the same order. */
#include "../ab.h"
#include "../ab_gsworld.h"
#include "../ab_restab.h"
#include "../ab_status.h"
#include <string.h>

#define ELF_BASE 0x00100000u
#define ELF_OFFSET 0x300u
#define BOOT_BASE 0x00B00000u
#define RESTORE 0xFFu
#define DESTINATION 0x019A3F40u   /* 001FF830 state 0's default destination D_0028A748 (AREA11) */

static const uint32_t DATA_WINDOWS[][2] = {
    {0x00248A00, 0x00248A10}, {0x002754C0, 0x002754E0}, {0x00265500, 0x002655A0},
    {0x00265600, 0x00266700}, {0x0026A980, 0x0026AA00}, {0x00275858, 0x00275880},
    {0x00264FE0, 0x00265160}, {0x00273508, 0x00273528},
    /* the options screen and its card screen */
    {0x00264CB0, 0x00264CC8}, {0x00264D30, 0x00264DB0}, {0x00264EA0, 0x00264EE0},
    {0x00264EE0, 0x00264FA4}, {0x002672C0, 0x00267308}, {0x0026C658, 0x0026C760},
    {0x0026EC50, 0x0026EC60}, {0x00273320, 0x00273330}, {0x00275828, 0x00275830},
    /* the card screen past the slot choice and the save / load code */
    {0x00266B30, 0x00266EF4}, {0x00266F00, 0x002671B8}, {0x002738E0, 0x002739D0},
    {0x00275890, 0x002758A0},
};
#define NWIN (sizeof DATA_WINDOWS / sizeof *DATA_WINDOWS)
static const int MODULES[] = {0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26,
                              0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x2A, 0x2B};
#define NMOD (sizeof MODULES / sizeof *MODULES)
/* the boot's screen module, loaded before 001AB9D0 state 3 (the card check's no-card and cards-full
   screens draw its window and font): its GS step only, after the page modules, no relocations */
#define BOOT_SCREEN 0x28
#define NSTEP (NMOD + 2)

/* FirstLevel.sources: (caller, label, DATA.DAT offset, size) per uploaded buffer */
typedef struct {
    const char *caller, *label;
    uint64_t offset;
    uint32_t size;
} source;
typedef struct {
    source *v;
    size_t n, cap;
} sources;

static void add(ab_ctx *c, sources *s, const char *caller, const char *label, uint64_t offset, uint32_t size)
{
    if (s->n == s->cap) {
        size_t cap = s->cap ? s->cap * 2 : 32;
        source *v = ab_alloc(c, cap * sizeof *v);
        if (s->n)
            memcpy(v, s->v, s->n * sizeof *v);
        s->v = v;
        s->cap = cap;
    }
    s->v[s->n++] = (source){caller, label, offset, size};
}

static uint32_t entry_word(ab_ctx *c, const ab_block *b, uint32_t k, int second)
{
    if (0x20 + 8 * (size_t)k + 8 > b->room)
        ab_fail(c, "descriptor entry %u is outside the block", k);
    return ab_rd_u32(b->raw + 0x20 + 8 * k + 4 * second);
}

/* module_sections (area 0) / area_sections (area 1); caller_a / caller_b name the A / B steps */
static void sections(ab_ctx *c, sources *s, const ab_block *b, const char *label, int area,
                     const char *caller_a, const char *caller_b)
{
    uint32_t first = area ? b->first : 0;
    for (uint32_t k = first; k < first + b->count; k++)
        add(c, s, caller_a, ab_fmt(c, "%s A%u", label, k), (uint64_t)b->offset + entry_word(c, b, k, 0),
            entry_word(c, b, k, 1));
    uint32_t pos = b->resident;
    for (uint32_t i = 0; i < b->b_count; i++) {
        uint32_t size = entry_word(c, b, first + b->count + i, 1);
        add(c, s, caller_b, ab_fmt(c, "%s B%u", label, i), (uint64_t)b->offset + pos, size);
        pos += size;
    }
}

static void slot_source(ab_ctx *c, sources *s, const char *caller, int sector, uint32_t slot)
{
    ab_block b = ab_top_block(c, sector);
    uint32_t region, size;
    ab_status_module_slot(c, &b, slot, &region, &size);
    add(c, s, caller, ab_fmt(c, "sector %d slot 0x%x", sector, slot), (uint64_t)b.offset + region, size);
}

/* a step's GS blocks and their bytes: the page replayed over the world with no blocks marked, so
   the covered map afterwards is exactly the step's (GSImage.steps' transfer logs) */
static uint32_t step_patch(const ab_gsimg *after, ab_buf *out)
{
    uint32_t nblocks = 0, nruns = 0;
    size_t count_at = out->n;
    ab_put_u32(out, 0);
    for (uint32_t b = 0; b < AB_GS_BLOCKS;) {
        if (!after->covered[b]) {
            b++;
            continue;
        }
        uint32_t first = b;
        while (b < AB_GS_BLOCKS && after->covered[b])
            b++;
        ab_put_u32(out, first);
        ab_put_u32(out, b - first);
        ab_put(out, after->lm + (size_t)first * 256, (size_t)(b - first) * 256);
        nblocks += b - first;
        nruns++;
    }
    for (int k = 0; k < 4; k++)
        out->p[count_at + k] = (uint8_t)(nruns >> (8 * k));
    return nblocks;
}

static ab_json *hexs(ab_ctx *c, uint64_t v) { return ab_j_str(c, ab_fmt(c, "0x%llx", (unsigned long long)v)); }

void step_status_pages(ab_ctx *c)
{
    ab_view elf = ab_elf(c);
    sources src = {0};
    ab_gsimg world = ab_fl_world(c, 11, 0, 0, 0);
    {
        ab_block lib = ab_top_block(c, 0x1B);
        sections(c, &src, &lib, "sector 27", 0, "001AB7E0 step 3: 001FF1E0(0x1B)", "001AB7E0 step 3: 001FF1E0(0x1B)");
        slot_source(c, &src, "001AD1A0: 00200830(D_0028A564)", 0x1B, 0x35);
        ab_block top = ab_top_block(c, 15);
        sections(c, &src, &top, "sector 15", 1, "001FFCD0 state 4: 001FF590(tag, 1)", "001FFCD0 state 7/11");
        slot_source(c, &src, "001FFCD0 state 7: 00200890", 3, 0x08);
        if (ab_rd_u32(ab_index_descriptor(c, 15).p + 0x18)) {
            ab_block n = ab_nested_block(c, 15, 0);
            sections(c, &src, &n, "sector 15 nested 0", 1, "001FFCD0 state 4: 001FF590(tag, 1)",
                     "001FFCD0 state 7/11");
        }
    }

    /* the windows */
    uint32_t wstart[NWIN + 6];
    ab_view wdata[NWIN + 6];
    size_t nw = 0;
    for (size_t i = 0; i < NWIN; i++) {
        uint32_t s = DATA_WINDOWS[i][0], e = DATA_WINDOWS[i][1];
        if (e - ELF_BASE + ELF_OFFSET > elf.n)
            ab_fail(c, "data window 0x%x is past the ELF", s);
        wstart[nw] = s;
        wdata[nw++] = (ab_view){elf.p + (s - ELF_BASE + ELF_OFFSET), e - s};
    }
    ab_block boot = ab_top_block(c, 0);
    static const struct { uint32_t pointer, slot; } CONTAINERS[] = {{0x0028A49C, 3}, {0x0028A498, 2}, {0x0028A4A0, 4}};
    for (size_t i = 0; i < 3; i++) {
        uint32_t region, size;
        ab_status_module_slot(c, &boot, CONTAINERS[i].slot, &region, &size);
        uint32_t container = BOOT_BASE + ab_status_slot_offset(c, &boot, CONTAINERS[i].slot);
        uint8_t *word = ab_alloc(c, 4);
        for (int k = 0; k < 4; k++)
            word[k] = (uint8_t)(container >> (8 * k));
        wstart[nw] = CONTAINERS[i].pointer;
        wdata[nw++] = (ab_view){word, 4};
        wstart[nw] = container;
        wdata[nw++] = ab_data_read(c, (uint64_t)boot.offset + region, size);
    }

    ab_buf body;
    ab_buf_init(&body, c);
    ab_put_u32(&body, (uint32_t)nw);
    for (size_t i = 0; i < nw; i++) {
        ab_put_u32(&body, wstart[i]);
        ab_put_u32(&body, (uint32_t)wdata[i].n);
        ab_put(&body, wdata[i].p, wdata[i].n);
    }
    uint8_t covered[AB_GS_BLOCKS / 8];
    memset(covered, 0, sizeof covered);
    uint32_t world_blocks = 0;
    for (uint32_t b = 0; b < AB_GS_BLOCKS; b++)
        if (world.covered[b]) {
            covered[b >> 3] |= (uint8_t)(1u << (b & 7));
            world_blocks++;
        }
    ab_put(&body, world.lm, AB_GS_LOCALMEM);
    ab_put(&body, covered, sizeof covered);

    /* the steps, each over the world with its covered map cleared */
    ab_gsimg bare = ab_gs_copy(c, &world);
    memset(bare.covered, 0, AB_GS_BLOCKS);
    ab_buf steps;
    ab_buf_init(&steps, c);
    uint32_t counts[NSTEP];
    for (size_t m = 0; m < NSTEP; m++) {
        ab_gsimg after;
        uint32_t ident;
        if (m <= NMOD) {
            int module = m < NMOD ? MODULES[m] : BOOT_SCREEN;
            ident = (uint32_t)module;
            after = ab_fl_page(c, &bare, module);
            ab_block b = ab_top_block(c, module);
            const char *a = ab_fmt(c, "001FF830(0x%x) 001FF3F0", module);
            const char *s7 = ab_fmt(c, "001FF830(0x%x) state 7", module);
            sections(c, &src, &b, ab_fmt(c, "sector %d", module), 0, a, s7);
        } else {
            ident = RESTORE;
            after = ab_fl_page_close(c, &bare, 0, 0);
            slot_source(c, &src, "00200970(1): 00200830(D_0028A564)", 0x1B, 0x35);
            slot_source(c, &src, "00200970(1): 00200890", 3, 0x08);
        }
        ab_buf patch;
        ab_buf_init(&patch, c);
        counts[m] = step_patch(&after, &patch);
        ab_put_u32(&steps, ident);
        ab_put_u32(&steps, (uint32_t)patch.n);
        ab_put(&steps, patch.p, patch.n);
    }
    ab_put_u32(&body, NSTEP);
    ab_put(&body, steps.p, steps.n);

    /* the relocations: D_0028A490[slot] = the destination + the entry's offset */
    ab_restab t;
    ab_restab_build(c, &t, 11, 0, -1);
    if (t.c748 != DESTINATION)
        ab_fail(c, "D_0028A748 = 0x%x on this disc, not 0x%x", t.c748, DESTINATION);
    ab_json *relocs = ab_j_arr(c);
    ab_buf rel;
    ab_buf_init(&rel, c);
    uint32_t nrel = 0;
    for (size_t m = 0; m < NMOD; m++) {
        ab_block b = ab_top_block(c, MODULES[m]);
        uint32_t ti = b.count + b.b_count;
        for (uint32_t i = 0; i < b.files; i++) {
            size_t at = 0x20 + 8 * (size_t)ti + 4 * i;
            if (at + 4 > b.room)
                ab_fail(c, "pointer table runs past the block");
            uint32_t w = ab_rd_u32(b.raw + at);
            uint32_t address = AB_RT_TABLE + 4 * (w >> 24), value = DESTINATION + (w & 0xFFFFFF);
            ab_put_u32(&rel, (uint32_t)MODULES[m]);
            ab_put_u32(&rel, address);
            ab_put_u32(&rel, value);
            nrel++;
            ab_json *r = ab_j_arr(c);
            ab_j_push(r, hexs(c, (uint32_t)MODULES[m]));
            ab_j_push(r, hexs(c, address));
            ab_j_push(r, hexs(c, value));
            ab_j_push(relocs, r);
        }
    }
    ab_put_u32(&body, nrel);
    ab_put(&body, rel.p, rel.n);

    ab_buf out;
    ab_buf_init(&out, c);
    ab_put(&out, "EMSP", 4);
    ab_put_u32(&out, 2);
    ab_put_u32(&out, (uint32_t)body.n);
    ab_put(&out, body.p, body.n);
    ab_write_buf(c, "status_pages/status_pages.emsp", &out);

    ab_json *j = ab_j_obj(c);
    ab_j_set(j, "elf_sha256", ab_j_str(c, ab_sha256_hex(c, elf.p, elf.n)));
    ab_json *wins = ab_j_arr(c);
    for (size_t i = 0; i < nw; i++) {
        ab_json *w = ab_j_arr(c);
        ab_j_push(w, hexs(c, wstart[i]));
        ab_j_push(w, hexs(c, (uint64_t)wstart[i] + wdata[i].n));
        ab_j_push(wins, w);
    }
    ab_j_set(j, "data_windows", wins);
    ab_j_set(j, "world_blocks", ab_j_int(c, world_blocks));
    ab_json *st = ab_j_obj(c);
    for (size_t m = 0; m < NSTEP; m++)
        ab_j_set(st, m < NMOD ? ab_fmt(c, "0x%x", MODULES[m]) : m == NMOD ? ab_fmt(c, "0x%x", BOOT_SCREEN)
                                                                          : "restore 00200970(1)",
                 ab_j_int(c, counts[m]));
    ab_j_set(j, "steps", st);
    ab_j_set(j, "relocations", relocs);
    ab_json *bufs = ab_j_arr(c);
    for (size_t i = 0; i < src.n; i++) {
        ab_json *r = ab_j_obj(c);
        ab_j_set(r, "caller", ab_j_str(c, src.v[i].caller));
        ab_j_set(r, "source", ab_j_str(c, src.v[i].label));
        ab_j_set(r, "data_dat_offset", hexs(c, src.v[i].offset));
        ab_j_set(r, "size", hexs(c, src.v[i].size));
        ab_j_push(bufs, r);
    }
    ab_j_set(j, "buffers", bufs);
    /* the Python writes str(path) of its own output; the native report names it repo-relative */
    ab_j_set(j, "output", ab_j_str(c, "assets/status_pages/status_pages.emsp"));
    ab_j_set(j, "sha256", ab_j_str(c, ab_sha256_hex(c, out.p, out.n)));
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, j, 1, 0);
    ab_put_u8(&b, '\n');
    ab_write_buf(c, "status_pages/status_pages_source.json", &b);
}
