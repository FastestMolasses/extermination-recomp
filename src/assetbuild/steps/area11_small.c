/* Small steps over the boot ELF and the AREA11 overlay (each names its Python exporter):
 * sdk_math_tables, elevator, area11_panel_collision, opening_scenery. */
#include "../ab.h"
#include "../ab_audio.h"

#include <math.h>

#define ARENA 0x823500u

static ab_view area11(ab_ctx *c)
{
    ab_view o = ab_extract(c, "OVERLAY/AREA11.BIN");
    if (o.n != 0x7800 || memcmp(o.p, "MWo3", 4))
        ab_fail(c, "Expected original SCUS-97112 AREA11 overlay");
    if (ab_u32(c, o, 8) != ARENA)
        ab_fail(c, "Unexpected overlay load base");
    return o;
}

/* tools/export_sdk_math_tables.py */
void step_sdk_math_tables(ab_ctx *c)
{
    const uint32_t BASE = 0x26C170, END = 0x26C658, D_ERRNO_PTR = 0x24295C;
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMSM", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, BASE);
    ab_put_u32(&b, END - BASE);
    ab_put(&b, ab_elf_va(c, BASE, END - BASE), END - BASE);
    ab_write_buf(c, "sdk_math_tables.emsm", &b);
    uint32_t pointer = ab_elf_u32(c, D_ERRNO_PTR), cell = ab_elf_u32(c, pointer);
    ab_buf s;
    ab_buf_init(&s, c);
    ab_put(&s, "EMSF", 4);
    ab_put_u32(&s, 1);
    ab_put_u32(&s, D_ERRNO_PTR);
    ab_put_u32(&s, pointer);
    ab_put_u32(&s, pointer);
    ab_put_u32(&s, cell);
    ab_write_buf(c, "sdk_soft_float.emsf", &s);
}

/* tools/export_elevator.py: the 15 elevator script records (its build/ report is not made) */
void step_elevator(ab_ctx *c)
{
    const uint32_t BASE = 0x82A750, END = 0x82AB10;
    ab_view o = area11(c);
    ab_view d = ab_sub(c, o, BASE - ARENA, END - BASE);
    static const uint32_t expected[15] = { 7, 1, 4, 0, 10, 10, 9, 0, 0x80000007, 7, 1, 4, 13, 12, 0x80000007 };
    for (int i = 0; i < 15; i++)
        if (ab_rd_u32(d.p + 64 * i) != expected[i])
            ab_fail(c, "Original elevator script shape differs");
    if (ab_rd_u32(d.p + (0x82A8D4 - BASE)) != 0x828050)
        ab_fail(c, "Unexpected elevator movement callback");
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMSC", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, BASE);
    ab_put_u32(&b, BASE);
    ab_put_u32(&b, (uint32_t)d.n);
    ab_put(&b, d.p, d.n);
    ab_write_buf(c, "scene_snow/elevator.emsc", &b);
}

/* tools/export_area11_panel_collision.py: placement record 18's collision cell */
void step_area11_panel_collision(ab_ctx *c)
{
    ab_view o = ab_extract(c, "OVERLAY/AREA11.BIN");
    size_t record = 0x82a3c0 - ARENA + 18 * 40;
    if (o.n < 4 || memcmp(o.p, "MWo3", 4) || ab_u32(c, o, record + 36) != 0x159210)
        ab_fail(c, "original panel owner differs");
    unsigned uid = o.p[record + 7], attr = o.p[record + 8];
    if (uid != 18 || attr != 0x46)
        ab_fail(c, "original panel cell identity differs");
    ab_view d = ab_extract(c, "chunk15/f12_id44.bin");
    const size_t base = 0x39800;
    if (ab_u32(c, d, base) != 27)
        ab_fail(c, "original cell directory differs");
    size_t cell = base + (ab_u32(c, d, base + 4 + uid * 4) & 0x3fffffff);
    int n = (int16_t)ab_u16(c, d, cell + 24);
    if (n != 5)
        ab_fail(c, "original panel face count differs");
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMCB", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, uid);
    ab_put_u32(&b, attr);
    ab_put_u32(&b, (uint32_t)n);
    ab_put(&b, ab_sub(c, d, cell, 24).p, 24);
    for (int i = 0; i < n; i++) {
        size_t at = cell + 28 + (size_t)i * 28;
        unsigned kind = ab_u16(c, d, at), face = d.p[at + 2];
        if (kind != 0x2000 || !(face == 1 || face == 2 || face == 4 || face == 5 || face == 6))
            ab_fail(c, "unexpected panel primitive");
        ab_put_u32(&b, face);
        ab_put(&b, ab_sub(c, d, at + 4, 24).p, 24);
    }
    ab_write_buf(c, "scene_snow/props/panel_cell18.emcb", &b);
}

/* tools/export_opening_scenery.py: the parachute canopy's line of scene_snow/scene.txt from its
   AREA11 placement record (owner 00823E80) */
void step_opening_scenery(ab_ctx *c)
{
    const uint32_t TABLE = 0x0082A3C0, BEHAVIOR = 0x00823E80;
    const char *MODEL = "props/area_parachute.emdl";
    ab_view o = area11(c);
    int found = 0, i;
    float xyz[3] = { 0 }, yaw = 0;
    for (i = 0; i < 256; i++) {
        size_t off = TABLE - ARENA + (size_t)i * 40;
        if (off + 40 > o.n)
            ab_fail(c, "Placement table ran outside overlay");
        const uint8_t *r = o.p + off;
        unsigned sc = ab_rd_u16(r), model = r[2], param = ab_rd_u16(r + 4);
        if (sc == 0xff)
            break;
        if (ab_rd_u32(r + 36) != BEHAVIOR)
            continue;
        float p[3] = { ab_rd_f32(r + 12), ab_rd_f32(r + 16), ab_rd_f32(r + 20) };
        float rot[3] = { ab_rd_f32(r + 24), ab_rd_f32(r + 28), ab_rd_f32(r + 32) };
        int finite = 1;
        for (int k = 0; k < 3; k++)
            finite &= isfinite(p[k]) && isfinite(rot[k]);
        if (sc != 4 || model != 0 || param != 0x11 || rot[0] != 0 || rot[2] != 0 || !finite)
            ab_fail(c, "Unsupported canopy model or transform");
        memcpy(xyz, p, sizeof xyz);
        yaw = rot[1];
        found++;
    }
    if (i == 256)
        ab_fail(c, "Unterminated placement table");
    if (found != 1)
        ab_fail(c, "Expected one original canopy owner");
    if (!ab_out_exists(c, "scene_snow/scene.txt"))
        return;   /* the Python prints a note: export_scene_manifest writes the line */
    ab_view m = ab_read_out(c, "scene_snow/scene.txt");
    /* split into lines (str.splitlines on a '\n' file) */
    size_t cap = 4096, n = 0;
    char **lines = ab_alloc(c, cap * sizeof *lines);
    size_t pos = 0;
    while (pos < m.n) {
        size_t e = pos;
        while (e < m.n && m.p[e] != '\n' && m.p[e] != '\r')
            e++;
        if (n == cap) {
            cap *= 2;
            lines = ab_realloc(c, lines, cap * sizeof *lines);
        }
        char *l = ab_alloc(c, e - pos + 1);
        memcpy(l, m.p + pos, e - pos);
        lines[n++] = l;
        if (e < m.n && m.p[e] == '\r' && e + 1 < m.n && m.p[e + 1] == '\n')
            e++;
        pos = e + 1;
    }
    long match = -1;
    int nmatch = 0;
    for (size_t k = 0; k < n; k++) {
        if (strncmp(lines[k], "pickup ", 7))
            continue;
        /* MODEL in line.split() */
        const char *s = lines[k];
        size_t ml = strlen(MODEL);
        int has = 0;
        for (const char *q = s; *q;) {
            while (*q == ' ' || *q == '\t') q++;
            const char *t = q;
            while (*q && *q != ' ' && *q != '\t') q++;
            if ((size_t)(q - t) == ml && !strncmp(t, MODEL, ml)) has = 1;
        }
        if (has) {
            match = (long)k;
            nmatch++;
        }
    }
    if (nmatch != 1)
        ab_fail(c, "Expected one generated canopy manifest entry");
    lines[match] = ab_fmt(c, "pickup 0x00 %.9g %.9g %.9g %.9g 0 %s prop", (double)xyz[0], (double)xyz[1],
                          (double)xyz[2], (double)yaw, MODEL);
    static const char *block[5] = {
        "# PARACHUTE CANOPY: original AREA11 placement record10, owner00823E80.",
        "# The owner binds per-area model11 and keeps drawing after its opening",
        "# script finishes. Position/yaw come from overlay record0082A550 and",
        "# match the cold-boot original actor matrix. Regenerate this line with",
        "# tools/export_opening_scenery.py; the prior forced-state pose was wrong.",
    };
    long begin = -1;
    for (long k = 0; k < match; k++)
        if (!strncmp(lines[k], "# PARACHUTE CANOPY", 18)) {
            begin = k;
            break;
        }
    ab_buf out;
    ab_buf_init(&out, c);
    for (size_t k = 0; k < n; k++) {
        if (begin >= 0 && (long)k == begin)
            for (int j = 0; j < 5; j++) {
                ab_puts(&out, block[j]);
                ab_put_u8(&out, '\n');
            }
        if (begin >= 0 && (long)k >= begin && (long)k < match)
            continue;
        ab_puts(&out, lines[k]);
        ab_put_u8(&out, '\n');
    }
    ab_write_buf(c, "scene_snow/scene.txt", &out);
}
