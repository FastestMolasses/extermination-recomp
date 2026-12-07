/* status_hub (tools/export_status_hub.py): the normal status screen's original draw calls, from
 * the disc and the ELF alone, into scene_snow/panel/:
 *   - status_hub_atlas.emha: the textures 00209DF0 draws (ab_panel's ab_status_hub_emha over the
 *     first level's GS memory);
 *   - status_hub_commands.json: 00209DF0 executed for every hover (UI+0x11 0..5) and infection (0,
 *     100) with its draw workers recorded (health / battery / ammo / trail kept as dynamic workers),
 *     the fixture pass (the image's own hover and infection, the dynamic workers executed), the
 *     atlas's sprite list, and the help lines 001FCB90 draws for group 0 after the message reset
 *     001FC9B0;
 *   - status_hub.emhs: the typed runtime records of the same calls (every 00207D00 kept).
 * The memory is the exporter's: 00209DF0 runs over the ELF image with the oracle's copies of the
 * hub's state from the first level's EE memory (the ELF image plus the loads of the resource
 * table, ab_first_level_memory); the help presenter runs over that whole memory. The optional
 * --capture cross-check never runs in the recipe (no "capture_check"). */
#include "../ab.h"
#include "../ab_discstate.h"
#include "../ab_gsworld.h"
#include "../ab_panel.h"
#include "../ab_restab.h"
#include "../ab_tex.h"
#include "../ee/ee_cpu.h"
#include <string.h>

#define UI 0x810130u
#define CONTEXT 0x600000u
#define STACK 0x700000u
#define INFECTION_TEXT 0x2862C0u

enum { K_SPRITE = 1, K_RECT, K_ARC, K_STRIPS, K_TRAIL, K_HEALTH, K_BATTERY, K_AMMO, K_TEXT, K_BLEND };

typedef struct {
    ab_ctx *c;
    int mode, record_blend;
    ab_json *cmds;          /* the JSON commands (no 00207D00 entries) */
    ab_buf rec;             /* the runtime records */
    uint32_t nrec;
    uint8_t *elf_image;     /* the marker oracle's memory: the ELF image alone */
    uint8_t *marker_mem;
} hub;

static void hub_fail(hub *h, int ok, const char *what)
{
    if (!ok)
        ab_fail(h->c, "status hub: %s arguments", what);
}

static ab_json *cmd(hub *h, const char *kind)
{
    ab_json *o = ab_j_obj(h->c);
    ab_j_set(o, "kind", ab_j_str(h->c, kind));
    ab_j_set(o, "mode", ab_j_int(h->c, h->mode));
    ab_j_push(h->cmds, o);
    return o;
}

static void rec(hub *h, int kind, const ab_buf *body)
{
    ab_put_u32(&h->rec, (uint32_t)kind);
    ab_put_u32(&h->rec, (uint32_t)h->mode);
    ab_put_u32(&h->rec, body ? (uint32_t)body->n : 0);
    ab_put_u32(&h->rec, 0);
    if (body)
        ab_put(&h->rec, body->p, body->n);
    h->nrec++;
}

static ab_json *u32s(hub *h, ee_cpu *e, int first, int n)
{
    ab_json *a = ab_j_arr(h->c);
    for (int i = 0; i < n; i++)
        ab_j_push(a, ab_j_int(h->c, (uint32_t)e->r[first + i]));
    return a;
}

static ab_json *raws(hub *h, ee_cpu *e, int first, int n)
{
    ab_json *a = ab_j_arr(h->c);
    for (int i = 0; i < n; i++)
        ab_j_push(a, ab_j_uint(h->c, e->r[first + i]));
    return a;
}

static uint32_t str_len(hub *h, ee_cpu *e, uint64_t p)
{
    uint32_t n = 0;
    while (ee_load(e, (uint32_t)p + n, 1))
        if (++n >= 1024)
            ab_fail(h->c, "status hub: a string of 1024 bytes");
    return n;
}

static int on_blend(ee_cpu *e, void *ud)
{
    hub *h = ud;
    hub_fail(h, e->r[4] == 1 && e->r[5] < 4, "00207D00");
    h->mode = (int)e->r[5];
    if (h->record_blend)
        rec(h, K_BLEND, NULL);
    return 0;
}

static int on_sprite(ee_cpu *e, void *ud)
{
    hub *h = ud;
    hub_fail(h, e->r[4] == 1, "00207E40");
    ab_json *o = cmd(h, "sprite");
    ab_j_set(o, "xywh", u32s(h, e, 5, 4));
    ab_j_set(o, "rgba", ab_j_int(h->c, (uint32_t)e->r[9]));
    ab_j_set(o, "tex0", ab_j_uint(h->c, e->r[10]));
    ab_buf b;
    ab_buf_init(&b, h->c);
    for (int i = 5; i < 10; i++)
        ab_put_u32(&b, (uint32_t)e->r[i]);
    ab_put_u64(&b, e->r[10]);
    rec(h, K_SPRITE, &b);
    return 0;
}

static int on_rect(ee_cpu *e, void *ud)
{
    hub *h = ud;
    hub_fail(h, e->r[4] == 1, "00207F80");
    ab_json *o = cmd(h, "rectangle");
    ab_j_set(o, "xyxy", u32s(h, e, 5, 4));
    ab_j_set(o, "rgba", ab_j_int(h->c, (uint32_t)e->r[9]));
    ab_buf b;
    ab_buf_init(&b, h->c);
    for (int i = 5; i < 10; i++)
        ab_put_u32(&b, (uint32_t)e->r[i]);
    rec(h, K_RECT, &b);
    return 0;
}

static int on_arc(ee_cpu *e, void *ud)
{
    hub *h = ud;
    hub_fail(h, e->r[4] == 1, "002082B0");
    ab_json *o = cmd(h, "arc");
    ab_j_set(o, "source", ab_j_uint(h->c, e->r[5]));
    ab_json *d = ab_j_arr(h->c);
    ab_buf b;
    ab_buf_init(&b, h->c);
    for (uint32_t i = 0; i < 24; i++) {
        uint32_t w = (uint32_t)ee_load(e, (uint32_t)e->r[5] + 4 * i, 4);
        union { uint32_t u; float f; } v = {w};
        ab_j_push(d, ab_j_num(h->c, v.f));
        ab_put_u32(&b, w);
    }
    ab_j_set(o, "descriptor", d);
    rec(h, K_ARC, &b);
    return 0;
}

/* 00208750 on its own oracle instance (the ELF image, the two 48-byte blocks at 0x980000 /
   0x981000, the context 0x990000 and its packet pointer 0xA00000): its nine 16-vertex strips */
static int on_marker(ee_cpu *e, void *ud)
{
    hub *h = ud;
    hub_fail(h, e->r[4] == 16, "00208750");
    uint8_t *m = h->marker_mem;
    memcpy(m, h->elf_image, EE_RAM);
    for (uint32_t i = 0; i < 48; i++) {
        m[0x980000 + i] = (uint8_t)ee_load(e, (uint32_t)e->r[5] + i, 1);
        m[0x981000 + i] = (uint8_t)ee_load(e, (uint32_t)e->r[6] + i, 1);
    }
    ee_cpu *k = ab_alloc(h->c, sizeof *k);
    ab_ee_init(h->c, k, m);
    k->r[29] = STACK;
    ee_save(k, 0x275670, 0x990000, 4);
    ee_save(k, 0x990014, 0xA00000, 4);
    k->limit = 400000;
    uint32_t args[3] = {16, 0x980000, 0x981000};
    if (ee_call(k, 0x208750, args, 3))
        ab_fail(h->c, "status hub: 00208750 stopped");
    if (ee_u32(k, 0x990014) != 0xA00000 + 9 * 560)
        ab_fail(h->c, "status hub: 00208750 did not write nine strips");
    ab_json *o = cmd(h, "line_strips");
    ab_json *strips = ab_j_arr(h->c);
    ab_buf b;
    ab_buf_init(&b, h->c);
    for (uint32_t s = 0; s < 9; s++) {
        uint32_t base = 0xA00000 + s * 560;
        uint64_t tag = ee_load(k, base + 0x20, 8);
        if ((tag & 0x7FFF) != 16 || (tag >> 47 & 0x7FF) != 0x4A)
            ab_fail(h->c, "status hub: marker strip %u tag %#llx", s, (unsigned long long)tag);
        ab_json *strip = ab_j_arr(h->c);
        for (uint32_t v = 0; v < 16; v++) {
            uint32_t at = base + 0x30 + v * 32;
            ab_json *vx = ab_j_arr(h->c);
            for (uint32_t w = 0; w < 6; w++) {
                uint32_t x = ee_u32(k, at + (w < 4 ? 4 * w : 16 + 4 * (w - 4)));
                ab_j_push(vx, ab_j_int(h->c, x));
                ab_put_u32(&b, x);
            }
            ab_j_push(strip, vx);
        }
        ab_j_push(strips, strip);
    }
    ee_free(k);
    ab_j_set(o, "strips", strips);
    rec(h, K_STRIPS, &b);
    return 0;
}

static int on_trail(ee_cpu *e, void *ud)
{
    hub *h = ud;
    hub_fail(h, e->r[4] == UI && e->r[6] == 0, "0020AC70");
    ab_json *o = cmd(h, "analog_trail");
    ab_json *xy = ab_j_arr(h->c);
    ab_buf b;
    ab_buf_init(&b, h->c);
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t w = (uint32_t)ee_load(e, (uint32_t)e->r[5] + 4 * i, 4);
        union { uint32_t u; float f; } v = {w};
        ab_j_push(xy, ab_j_num(h->c, v.f));
        ab_put_u32(&b, w);
    }
    ab_j_set(o, "xy", xy);
    rec(h, K_TRAIL, &b);
    h->mode = 1;
    return 0;
}

static int on_health(ee_cpu *e, void *ud)
{
    hub *h = ud;
    hub_fail(h, e->r[4] == UI && e->r[5] == 208 && e->r[6] == 196, "00208AD0");
    ab_json *o = cmd(h, "health");
    ab_j_set(o, "xy", raws(h, e, 5, 2));
    ab_buf b;
    ab_buf_init(&b, h->c);
    ab_put_u32(&b, (uint32_t)e->r[5]);
    ab_put_u32(&b, (uint32_t)e->r[6]);
    rec(h, K_HEALTH, &b);
    h->mode = 0;
    return 0;
}

static int on_battery(ee_cpu *e, void *ud)
{
    hub *h = ud;
    hub_fail(h, e->r[4] == UI && e->r[5] == 16 && e->r[6] == 118, "00209280");
    ab_json *o = cmd(h, "battery");
    ab_j_set(o, "xy", raws(h, e, 5, 2));
    ab_j_set(o, "tex0", ab_j_uint(h->c, e->r[7]));
    ab_j_set(o, "compact", ab_j_uint(h->c, e->r[8]));
    ab_buf b;
    ab_buf_init(&b, h->c);
    ab_put_u32(&b, (uint32_t)e->r[5]);
    ab_put_u32(&b, (uint32_t)e->r[6]);
    ab_put_u64(&b, e->r[7]);
    ab_put_u32(&b, (uint32_t)e->r[8]);
    rec(h, K_BATTERY, &b);
    h->mode = 3;
    return 0;
}

static int on_ammo(ee_cpu *e, void *ud)
{
    hub *h = ud;
    hub_fail(h, e->r[4] == UI && e->r[5] == 16 && e->r[6] == 190, "00209860");
    ab_json *o = cmd(h, "ammo");
    ab_j_set(o, "xy", raws(h, e, 5, 2));
    ab_buf b;
    ab_buf_init(&b, h->c);
    ab_put_u32(&b, (uint32_t)e->r[5]);
    ab_put_u32(&b, (uint32_t)e->r[6]);
    rec(h, K_AMMO, &b);
    h->mode = 3;
    return 0;
}

static void text(hub *h, ee_cpu *e, int proportional)
{
    hub_fail(h, e->r[4] == 1, "text");
    uint32_t p = (uint32_t)e->r[9], n = str_len(h, e, p);
    char *value = ab_alloc(h->c, n + 1);
    for (uint32_t i = 0; i < n; i++) {
        value[i] = (char)ee_load(e, p + i, 1);
        if ((uint8_t)value[i] >= 0x80)
            ab_fail(h->c, "status hub: a non-ASCII text");
    }
    uint32_t style[2] = {0, 0};
    if (e->r[10]) {
        style[0] = (uint32_t)ee_load(e, (uint32_t)e->r[10], 4);
        style[1] = (uint32_t)ee_load(e, (uint32_t)e->r[10] + 4, 4);
    }
    int dynamic = p == INFECTION_TEXT, null_style = !e->r[10];
    ab_json *o = cmd(h, "text");
    ab_j_set(o, "proportional", ab_j_bool(h->c, proportional));
    ab_j_set(o, "xywh", u32s(h, e, 5, 4));
    ab_j_set(o, "value", ab_j_str(h->c, value));
    ab_json *st = ab_j_arr(h->c);
    ab_j_push(st, ab_j_int(h->c, style[0]));
    ab_j_push(st, ab_j_int(h->c, style[1]));
    ab_j_set(o, "style", st);
    ab_j_set(o, "null_style", ab_j_bool(h->c, null_style));
    ab_j_set(o, "dynamic", dynamic ? ab_j_str(h->c, "infection") : ab_j_null(h->c));
    ab_buf b;
    ab_buf_init(&b, h->c);
    ab_put_u32(&b, (uint32_t)proportional);
    for (int i = 5; i < 9; i++)
        ab_put_u32(&b, (uint32_t)e->r[i]);
    ab_put_u32(&b, (uint32_t)(dynamic | null_style << 1));
    ab_put_u32(&b, style[0]);
    ab_put_u32(&b, style[1]);
    if (dynamic)
        n = 0;
    ab_put_u32(&b, n + 1);
    ab_put(&b, value, n);
    ab_put_u8(&b, 0);
    rec(h, K_TEXT, &b);
}

static int on_text_fixed(ee_cpu *e, void *ud) { text(ud, e, 0); return 0; }
static int on_text_proportional(ee_cpu *e, void *ud) { text(ud, e, 1); return 0; }

static int on_copy(ee_cpu *e, void *ud)
{
    uint32_t d = (uint32_t)e->r[4], s = (uint32_t)e->r[5], n = str_len(ud, e, s);
    for (uint32_t i = 0; i < n; i++)
        ee_save(e, d + i, ee_load(e, s + i, 1), 1);
    ee_save(e, d + n, 0, 1);
    e->r[2] = e->r[4];
    return 0;
}

static int on_append(ee_cpu *e, void *ud)
{
    uint32_t d = (uint32_t)e->r[4], s = (uint32_t)e->r[5], dn = str_len(ud, e, d), n = str_len(ud, e, s);
    uint8_t tmp[1024];
    for (uint32_t i = 0; i < n; i++)
        tmp[i] = (uint8_t)ee_load(e, s + i, 1);
    for (uint32_t i = 0; i < n; i++)
        ee_save(e, d + dn + i, tmp[i], 1);
    ee_save(e, d + dn + n, 0, 1);
    e->r[2] = e->r[4];
    return 0;
}

static int on_length(ee_cpu *e, void *ud)
{
    e->r[2] = str_len(ud, e, e->r[4]);
    return 0;
}

/* the presenter's host memset (001FCB90's group-0 path) */
static int on_memset(ee_cpu *e, void *ud)
{
    (void)ud;
    uint32_t d = (uint32_t)e->r[4], n = (uint32_t)e->r[6];
    for (uint32_t i = 0; i < n; i++)
        ee_save(e, d + i, e->r[5] & 0xFF, 1);
    return 0;
}

/* the oracle Original(elf, ram, hover, infection): its memory and hooks */
static void hub_cpu(ab_ctx *c, hub *h, ee_cpu *e, uint8_t *mem, int dynamic)
{
    ab_ee_init(c, e, mem);
    e->r[29] = STACK;
    e->limit = 4000000;
    static const struct { uint32_t pc; ee_hook_fn fn; } hooks[] = {
        {0x207D00, on_blend}, {0x207E40, on_sprite}, {0x207F80, on_rect}, {0x2082B0, on_arc},
        {0x208750, on_marker}, {0x20AC70, on_trail}, {0x208AD0, on_health}, {0x209280, on_battery},
        {0x209860, on_ammo}, {0x1CBA50, on_text_fixed}, {0x1CC1E0, on_text_proportional},
        {0x123168, on_copy}, {0x122EF0, on_append}, {0x1232E0, on_length},
    };
    for (size_t k = 0; k < sizeof hooks / sizeof hooks[0]; k++) {
        uint32_t pc = hooks[k].pc;
        if (dynamic && (pc == 0x208AD0 || pc == 0x209280 || pc == 0x209860))
            continue;
        ee_hook_set(e, pc, hooks[k].fn, h);
    }
}

static void hub_reset(ab_ctx *c, hub *h, int record_blend)
{
    h->mode = 0;
    h->record_blend = record_blend;
    h->cmds = ab_j_arr(c);
    ab_buf_init(&h->rec, c);
    h->nrec = 0;
}

/* Original's memory: the ELF image with the hub state copied from the first level's memory */
static void original_memory(uint8_t *o, const uint8_t *elf_image, const uint8_t *ram)
{
    memcpy(o, elf_image, EE_RAM);
    memcpy(o + 0x2651B0, ram + 0x2651B0, 0x2655A0 - 0x2651B0);
    memcpy(o + 0x267290, ram + 0x267290, 0x24);
    for (int i = 0; i < 9; i++) {
        uint32_t p = ab_rd_u32(ram + 0x267290 + 4 * i);
        if (!p)
            continue;
        size_t end = p;
        while (end < EE_RAM && ram[end])
            end++;
        memcpy(o + p, ram + p, end - p + 1);
    }
    memcpy(o + UI, ram + UI, 0xA0);
    o[0x8104E4] = ram[0x8104E4];
    memcpy(o + 0x810858, ram + 0x810858, 8);
    memcpy(o + 0x810C60, ram + 0x810C60, 0x64);
    for (int k = 0; k < 4; k++)
        o[0x275670 + k] = (uint8_t)(CONTEXT >> (8 * k));
}

static void set_state(uint8_t *m, int hover, uint32_t infection)
{
    m[UI + 0x11] = (uint8_t)hover;
    for (int k = 0; k < 4; k++)
        m[0x81085C + k] = (uint8_t)(infection >> (8 * k));
}

static void put_string(ab_buf *b, ee_cpu *e, hub *h, uint32_t at)
{
    uint32_t n = str_len(h, e, at);
    ab_put_u32(b, n + 1);
    for (uint32_t i = 0; i < n; i++)
        ab_put_u8(b, (uint8_t)ee_load(e, at + i, 1));
    ab_put_u8(b, 0);
}

void step_status_hub(ab_ctx *c)
{
    ab_view elf = ab_elf(c);
    ab_restab t;
    ab_restab_build(c, &t, 11, 0, -1);
    uint8_t *ram = ab_first_level_memory(c, &t);
    hub h;
    memset(&h, 0, sizeof h);
    h.c = c;
    h.elf_image = ab_alloc(c, EE_RAM);
    memcpy(h.elf_image + 0x100000, ab_sub(c, elf, 0x300, 0x175B00).p, 0x175B00);
    h.marker_mem = ab_alloc(c, EE_RAM);
    uint8_t *base = ab_alloc(c, EE_RAM), *work = ab_alloc(c, EE_RAM);
    original_memory(base, h.elf_image, ram);

    /* the twelve layouts: JSON commands without the 00207D00 entries, records with them */
    ab_json *layouts = ab_j_arr(c);
    ab_buf bundle_layouts;
    ab_buf_init(&bundle_layouts, c);
    for (int hover = 0; hover < 6; hover++)
        for (int terminal = 0; terminal < 2; terminal++) {
            memcpy(work, base, EE_RAM);
            set_state(work, hover, terminal ? 0x42C80000u : 0);   /* infection 100.0 / 0.0 */
            ee_cpu *e = ab_alloc(c, sizeof *e);
            hub_reset(c, &h, 1);
            hub_cpu(c, &h, e, work, 0);
            uint32_t ui = UI;
            if (ee_call(e, 0x209DF0, &ui, 1))
                ab_fail(c, "status hub: 00209DF0 stopped");
            ee_free(e);
            ab_json *l = ab_j_obj(c);
            ab_j_set(l, "hover", ab_j_int(c, hover));
            ab_j_set(l, "infection_terminal", ab_j_bool(c, terminal));
            ab_j_set(l, "commands", h.cmds);
            ab_j_push(layouts, l);
            ab_put_u32(&bundle_layouts, (uint32_t)(hover * 2 + terminal));
            ab_put_u32(&bundle_layouts, h.nrec);
            ab_put(&bundle_layouts, h.rec.p, h.rec.n);
        }
    /* the fixture: the image's own hover and infection, the dynamic workers executed */
    ab_json *fixture;
    {
        memcpy(work, base, EE_RAM);
        set_state(work, ram[UI + 0x11], ab_rd_u32(ram + 0x81085C));
        ee_cpu *e = ab_alloc(c, sizeof *e);
        hub_reset(c, &h, 0);
        hub_cpu(c, &h, e, work, 1);
        uint32_t ui = UI;
        if (ee_call(e, 0x209DF0, &ui, 1))
            ab_fail(c, "status hub: the fixture's 00209DF0 stopped");
        ee_free(e);
        fixture = h.cmds;
    }
    /* the atlas */
    ab_gsimg world = ab_fl_world(c, 11, 0, 0, 0);
    ab_residency res;
    ab_residency_init(c, &res, &world);
    ab_buf emha;
    ab_buf_init(&emha, c);
    ab_status_hub_emha(c, &res, &emha);
    ab_write_buf(c, "scene_snow/panel/status_hub_atlas.emha", &emha);
    ab_view a = {emha.p, emha.n};
    uint32_t height = ab_u32(c, a, 12), nsprites = ab_u32(c, a, 16), white = ab_u32(c, a, 20);
    ab_json *sprites = ab_j_arr(c);
    for (uint32_t i = 0; i < nsprites; i++) {
        size_t r = 28 + 24 * (size_t)i;
        ab_json *s = ab_j_obj(c);
        ab_j_set(s, "tex0", ab_j_uint(c, ab_u64(c, a, r)));
        ab_json *xywh = ab_j_arr(c);
        for (int k = 0; k < 4; k++)
            ab_j_push(xywh, ab_j_int(c, ab_u32(c, a, r + 8 + 4 * (size_t)k)));
        ab_j_set(s, "xywh", xywh);
        ab_j_push(sprites, s);
    }
    /* the help presenter over the whole first-level memory: 001FC9B0, then 001FCB90 per line */
    ab_json *helps = ab_j_arr(c);
    ab_buf help_records;
    ab_buf_init(&help_records, c);
    {
        memcpy(work, ram, EE_RAM);
        for (int k = 0; k < 4; k++)
            work[0x275670 + k] = (uint8_t)(CONTEXT >> (8 * k));
        set_state(work, 0, 0);
        ee_cpu *e = ab_alloc(c, sizeof *e);
        hub_reset(c, &h, 0);
        hub_cpu(c, &h, e, work, 0);
        ee_hook_set(e, 0x121A28, on_memset, &h);
        if (ee_call(e, 0x1FC9B0, NULL, 0))
            ab_fail(c, "status hub: 001FC9B0 stopped");
        for (uint32_t line = 0; line < 10; line++) {
            h.cmds = ab_j_arr(c);
            ab_buf_init(&h.rec, c);
            h.nrec = 0;
            uint32_t args[4] = {0x8A, 0xA8, 0, line};
            if (ee_call(e, 0x1FCB90, args, 4))
                ab_fail(c, "status hub: 001FCB90 stopped");
            if (!ab_j_len(h.cmds))
                ab_fail(c, "status hub: help line %u drew nothing", line);
            for (size_t i = 0; i < ab_j_len(h.cmds); i++)
                if (strcmp(ab_j_as_str(ab_j_get(ab_j_at(h.cmds, i), "kind")), "text"))
                    ab_fail(c, "status hub: help line %u drew more than text", line);
            ab_json *o = ab_j_obj(c);
            ab_j_set(o, "group", ab_j_int(c, 0));
            ab_j_set(o, "line", ab_j_int(c, line));
            ab_j_set(o, "commands", h.cmds);
            ab_j_push(helps, o);
            ab_put_u32(&help_records, h.nrec);
            ab_put(&help_records, h.rec.p, h.rec.n);
        }
        ee_free(e);
    }
    /* status_hub.emhs */
    ab_buf payload;
    ab_buf_init(&payload, c);
    {
        memcpy(work, base, EE_RAM);
        set_state(work, 0, 0);
        ee_cpu *e = ab_alloc(c, sizeof *e);
        hub_reset(c, &h, 0);
        hub_cpu(c, &h, e, work, 0);
        ab_put(&payload, work + 0x265390, 4 * 96);
        ab_put(&payload, work + 0x265510, 8);
        ab_put(&payload, work + 0x265528, 8);
        uint32_t label = ab_rd_u32(work + 0x267298);
        if (ee_call(e, 0x1CC170, &label, 1))
            ab_fail(c, "status hub: 001CC170 stopped");
        ab_put_u32(&payload, (uint32_t)e->r[2]);
        const uint32_t at[7] = {label, 0x273558, 0x273560, 0x273568, ab_rd_u32(work + 0x26729C),
                                ab_rd_u32(work + 0x2672A0), 0x273570};
        for (int i = 0; i < 7; i++)
            put_string(&payload, e, &h, at[i]);
        ee_free(e);
    }
    ab_put(&payload, help_records.p, help_records.n);
    ab_put(&payload, bundle_layouts.p, bundle_layouts.n);
    ab_buf emhs;
    ab_buf_init(&emhs, c);
    ab_put(&emhs, "EMHS", 4);
    ab_put_u32(&emhs, 2);
    ab_put_u32(&emhs, (uint32_t)payload.n);
    ab_put_u32(&emhs, 12);
    ab_put_u32(&emhs, 10);
    ab_put_u32(&emhs, 0);
    ab_put(&emhs, payload.p, payload.n);
    ab_write_buf(c, "scene_snow/panel/status_hub.emhs", &emhs);

    ab_json *j = ab_j_obj(c);
    ab_j_set(j, "elf_sha256", ab_j_str(c, ab_sha256_hex(c, elf.p, elf.n)));
    ab_j_set(j, "callback", ab_j_str(c, "00209DF0"));
    ab_j_set(j, "layouts", layouts);
    ab_j_set(j, "fixture", fixture);
    ab_j_set(j, "sprites", sprites);
    ab_j_set(j, "help", helps);
    ab_json *at = ab_j_obj(c);
    ab_j_set(at, "width", ab_j_int(c, 1024));
    ab_j_set(at, "height", ab_j_int(c, height));
    ab_j_set(at, "white_index", ab_j_int(c, white));
    ab_j_set(j, "atlas", at);
    static const char *const WORKERS[] = {"00208AD0 health", "00209280 battery", "00209860 ammo", "0020AC70 trail"};
    static const char *const BOUNDS[] = {"dynamic worker bodies", "original font packet helpers",
                                         "standard byte string copy/append/memset workers", "final GS/Metal rasterization"};
    ab_json *w = ab_j_arr(c), *bd = ab_j_arr(c);
    for (int i = 0; i < 4; i++) {
        ab_j_push(w, ab_j_str(c, WORKERS[i]));
        ab_j_push(bd, ab_j_str(c, BOUNDS[i]));
    }
    ab_j_set(j, "dynamic_workers", w);
    ab_j_set(j, "help_source", ab_j_str(c, "executed original 001FCB90 group0"));
    ab_j_set(j, "boundaries", bd);
    ab_j_set(j, "memory", ab_j_str(c, "disc (the ELF image + the loads of ResourceTable, then 001FC9B0)"));
    ab_buf out;
    ab_buf_init(&out, c);
    ab_json_dump(&out, j, 2, 0);
    ab_put_u8(&out, '\n');
    ab_write_buf(c, "scene_snow/panel/status_hub_commands.json", &out);
}
