/* area00_runtime_tables (tools/export_area00_runtime_tables.py): assets/effect_tables.emet, the
 * pinned ELF's immutable effect windows (the base blocks of export_effect_tables.BLOCKS, AREA01's
 * water-effect windows, then each area's), in the exporter's order. Every window is the ELF's
 * bytes; the exporter's capture checks run only where recorded captures exist. Its disc checks
 * are kept: no two windows overlap, each 0022DCD0 light list runs exactly its records and ends
 * with the word -1, and an existing export would keep every window it holds.
 *
 * EMET v1: 'EMET', u32 1, u32 count, u32 0; count x (u32 address, u32 size, u32 file offset,
 * u32 0); the window bytes at their offsets, each padded to 16. */
#include "../ab.h"
#include "../ab_audio.h"
#include <stdlib.h>
#include <string.h>

/* (ELF address, size) per window, in the exporter's order */
static const uint32_t WINDOWS[][2] = {
    /* E.BLOCKS (export_effect_tables) */
    {0x00257C90, 0x2460}, {0x00255430, 0x158}, {0x0025A350, 0x34B0}, {0x0026EB20, 0x90}, {0x002565E0, 0x480},
    {0x002535F0, 0x110}, {0x00251260, 0x80}, {0x0024A220, 0x290}, {0x00248B98, 0x8}, {0x00248C78, 0x8},
    {0x0025DAE0, 0x20}, {0x00231770, 0xDD0}, {0x00233290, 0x570}, {0x00233800, 0xDE0}, {0x00255620, 0x90},
    {0x002560D0, 0x1B0}, {0x0026EA80, 0x64}, {0x00230800, 0xF70}, {0x00255590, 0x90}, {0x00232540, 0xD50},
    {0x0023C990, 0x2B0}, {0x00267310, 0x1830}, {0x002563A0, 0x120}, {0x002556B0, 0x120}, {0x00237450, 0x2D0},
    {0x00237720, 0x2570}, {0x00275458, 0x38}, {0x002755E8, 0x10}, {0x00275878, 0x10}, {0x002758A8, 0x18},
    {0x0024FD50, 0x9F4}, {0x00275638, 0x14}, {0x00253CA0, 0x550}, {0x0026E9B0, 0x10}, {0x0024A852, 0x2},
    {0x0024D824, 0x4}, {0x0024A854, 0x2}, {0x0024D828, 0x4}, {0x00248120, 0x28}, {0x00248184, 0x14},
    {0x002345E0, 0x510}, {0x00234B00, 0x4D0}, {0x00242F20, 0x400}, {0x00275668, 0x8}, {0x002557D0, 0x360},
    {0x0023D930, 0xF70}, {0x0023D4D0, 0x450}, {0x0023CC50, 0x460}, {0x0023D0C0, 0x400}, {0x0026E470, 0x50},
    {0x0026E4C0, 0x50}, {0x00251BD0, 0x10}, {0x00251BEC, 0x24}, {0x00251C10, 0x10}, {0x00251C2C, 0x24},
    {0x002531D0, 0x40}, {0x00253190, 0x40}, {0x0026E540, 0x10}, {0x00237180, 0x2C0}, {0x00239C90, 0x2560},
    {0x00234FE0, 0x4B0}, {0x002758C8, 0x5}, {0x0024D7C4, 0x4}, {0x002758D0, 0xC}, {0x0024D7C8, 0x4},
    {0x0024D6B0, 0x40},
    /* export_area01_water_effects.EXTRA */
    {0x00255E90, 0x120}, {0x00256EE0, 0x120}, {0x00257360, 0x1B0},
    /* AREA00_WINDOWS */
    {0x00248290, 0x28}, {0x0024A850, 0x2}, {0x0024D820, 0x4},
    /* LIGHT_WINDOWS */
    {0x00269400, 0x184}, {0x0026A900, 0x90},
    /* FIELD_WINDOWS */
    {0x0024815C, 0x28},
    /* CLASS2_WINDOWS */
    {0x00242EB0, 0x70}, {0x00242DD0, 0xE0},
    /* FOOTSTEP_WINDOWS */
    {0x00255FB0, 0x120},
    /* BOX_BREAK_WINDOWS */
    {0x00256280, 0x120},
    /* HAZARD_WINDOWS */
    {0x00253740, 0x360},
    /* HAZARD_EFFECT_WINDOWS */
    {0x00257510, 0x1B0}, {0x00257870, 0x2D0},
    /* CREATURE_EFFECT_WINDOWS */
    {0x002571B0, 0x1B0}, {0x0025D800, 0x90}, {0x0026E860, 0x10}, {0x0026E970, 0x10},
    /* REVISIT_EFFECT_WINDOWS */
    {0x00257090, 0x120},
    /* AREA21_EFFECT_WINDOWS */
    {0x00255B30, 0x360}, {0x002576C0, 0x1B0},
    /* AREA02_LIGHT_WINDOWS */
    {0x00269680, 0x184},
    /* AREA02_EFFECT_WINDOWS */
    {0x00256D30, 0x90}, {0x00256C10, 0x120}, {0x00253C50, 0x50}, {0x002541F0, 0xD40}, {0x00256A60, 0x1B0},
    /* MID_WINDOWS */
    {0x0024A85C, 0x2}, {0x0024A87C, 0x2}, {0x0024D838, 0x4}, {0x0024D878, 0x4}, {0x00275A84, 0x8},
    {0x0024F8F0, 0x460}, {0x00275660, 0x8}, {0x0026E980, 0x10}, {0x00275380, 0x8}, {0x0026E990, 0x10},
    {0x0026E870, 0x10}, {0x0025D890, 0x90}, {0x00266AE0, 0x18}, {0x00266B00, 0x18}, {0x0026E2E0, 0x10},
    {0x00269D40, 0x244}, {0x00248198, 0x14}, {0x002668A0, 0x90}, {0x0024D7F4, 0x4}, {0x002759B8, 0x1C},
    {0x0026A540, 0x44}, {0x00256DC0, 0x120}, {0x002564C0, 0x90}, {0x00256550, 0x90}, {0x00257B40, 0x150},
    {0x0024D7D8, 0x4}, {0x0024D818, 0x4}, {0x00275940, 0x10}, {0x00275928, 0x10}, {0x00243320, 0x1E20},
    {0x00275388, 0x14}, {0x0025DB00, 0x280}, {0x0025D920, 0x120}, {0x0025DA40, 0xA0}, {0x00275610, 0x18},
    {0x00266930, 0x120}, {0x00250750, 0x71C},
    /* AREA13_DATA_WINDOWS */
    {0x00254F30, 0x290}, {0x00255320, 0x90},
    /* AREA15_WINDOWS */
    {0x0024A86E, 0x2}, {0x0024D7FC, 0x4}, {0x0024D85C, 0x4}, {0x002759E8, 0x20}, {0x0024A856, 0x2},
    {0x0024D7CC, 0x4}, {0x0024D82C, 0x4},
    /* AREA19_WINDOWS */
    {0x0024D80C, 0x4}, {0x0024A89C, 0x4}, {0x0024D86C, 0x4}, {0x00275A40, 0x18}, {0x002481B0, 0x5C},
    {0x0026A640, 0x284},
    /* AREA08_WINDOWS */
    {0x0024A85E, 0x4}, {0x0024D7DC, 0x8}, {0x0024D83C, 0x8}, {0x00275950, 0x50}, {0x0024820C, 0x84},
    /* AREA04X_WINDOWS */
    {0x00248148, 0x14}, {0x00275630, 0x8}, {0x00246800, 0xB0}, {0x002458E0, 0x20}, {0x00245B20, 0x170},
    {0x002753C0, 0x48}, {0x0024D740, 0x80}, {0x0024D720, 0x20}, {0x002451E0, 0x700}, {0x00245900, 0x60},
    {0x0027564C, 0x14}, {0x00275628, 0x8},
};
#define NWINDOWS (sizeof WINDOWS / sizeof *WINDOWS)

/* the 0022DCD0 lists (AREA00, AREA02 sub 0, AREA06, AREA13, AREA19): base, records */
static const uint32_t LIGHTS[][2] = {
    {0x00269400, 6}, {0x00269680, 6}, {0x00269D40, 9}, {0x0026A540, 1}, {0x0026A640, 10}};

static int cmp_win(const void *x, const void *y)
{
    const uint32_t *a = x, *b = y;
    return a[0] != b[0] ? (a[0] < b[0] ? -1 : 1) : (a[1] < b[1] ? -1 : a[1] > b[1]);
}

/* the window at `address`, or -1 */
static int window_of(uint32_t address)
{
    for (size_t i = 0; i < NWINDOWS; i++)
        if (WINDOWS[i][0] == address)
            return (int)i;
    return -1;
}

void step_area00_runtime_tables(ab_ctx *c)
{
    uint32_t(*ord)[2] = ab_alloc(c, sizeof WINDOWS);
    memcpy(ord, WINDOWS, sizeof WINDOWS);
    qsort(ord, NWINDOWS, sizeof *ord, cmp_win);
    for (size_t i = 0; i + 1 < NWINDOWS; i++)
        if (ord[i][0] + ord[i][1] > ord[i + 1][0])
            ab_fail(c, "AREA00 window overlaps an existing effect export");
    const uint8_t *data[NWINDOWS];
    for (size_t i = 0; i < NWINDOWS; i++) {
        if (WINDOWS[i][0] < 0x100000u || (uint64_t)WINDOWS[i][0] + WINDOWS[i][1] > 0x100000u + 0x175B00u)
            ab_fail(c, "%#x: outside the loadable section", WINDOWS[i][0]);
        data[i] = ab_elf_va(c, WINDOWS[i][0], WINDOWS[i][1]);
    }
    for (size_t k = 0; k < sizeof LIGHTS / sizeof *LIGHTS; k++) {
        int w = window_of(LIGHTS[k][0]);
        if (w < 0 || WINDOWS[w][1] < LIGHTS[k][1] * 0x40 + 4)
            ab_fail(c, "0022DCD0 list %#x is not exported", LIGHTS[k][0]);
        for (uint32_t r = 0; r < LIGHTS[k][1]; r++)
            if ((int32_t)ab_rd_u32(data[w] + r * 0x40) == -1)
                ab_fail(c, "0022DCD0 list %#x ends early", LIGHTS[k][0]);
        if ((int32_t)ab_rd_u32(data[w] + LIGHTS[k][1] * 0x40) != -1)
            ab_fail(c, "0022DCD0 list %#x does not end where exported", LIGHTS[k][0]);
    }
    const char *rel = "effect_tables.emet";
    if (ab_out_exists(c, rel)) {
        /* verify_preserved: refuse to discard or change an installed window */
        ab_view old = ab_read_out(c, rel);
        if (old.n < 16)
            ab_fail(c, "Truncated existing effect export");
        uint32_t count = ab_rd_u32(old.p + 8);
        if (memcmp(old.p, "EMET", 4) || ab_rd_u32(old.p + 4) != 1 || !(count > 0 && count <= 192) ||
            16 + 16 * (uint64_t)count > old.n)
            ab_fail(c, "Invalid existing effect export");
        for (uint32_t i = 0; i < count; i++) {
            const uint8_t *e = old.p + 16 + 16 * i;
            uint32_t address = ab_rd_u32(e), size = ab_rd_u32(e + 4), offset = ab_rd_u32(e + 8);
            for (uint32_t k = 0; k < i; k++)
                if (ab_rd_u32(old.p + 16 + 16 * k) == address)
                    ab_fail(c, "Invalid existing effect window");
            if (offset < 16 + 16 * count || (uint64_t)offset + size > old.n)
                ab_fail(c, "Invalid existing effect window");
            int w = window_of(address);
            if (w < 0 || WINDOWS[w][1] != size || memcmp(old.p + offset, data[w], size))
                ab_fail(c, "Export would discard or change an existing effect window");
        }
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMET", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, (uint32_t)NWINDOWS);
    ab_put_u32(&b, 0);
    uint32_t at = 0x10 + 0x10 * (uint32_t)NWINDOWS;
    for (size_t i = 0; i < NWINDOWS; i++) {
        ab_put_u32(&b, WINDOWS[i][0]);
        ab_put_u32(&b, WINDOWS[i][1]);
        ab_put_u32(&b, at);
        ab_put_u32(&b, 0);
        at += (WINDOWS[i][1] + 15) & ~15u;
    }
    for (size_t i = 0; i < NWINDOWS; i++) {
        ab_put(&b, data[i], WINDOWS[i][1]);
        ab_put_zero(&b, (16 - WINDOWS[i][1] % 16) % 16);
    }
    ab_write_buf(c, rel, &b);
}
