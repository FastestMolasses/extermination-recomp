/* ab_panel.c - see ab_panel.h. */
#include "ab_panel.h"
#include "ab_discstate.h"
#include "ee/ee_cpu.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define UI 0x900000u

static uint32_t elf_u32(ab_ctx *c, uint32_t address)
{
    if (address < 0x100000)
        ab_fail(c, "0x%x: below the ELF image", address);
    return ab_u32(c, ab_elf(c), address - 0x100000 + 0x300);
}

static uint64_t elf_u64(ab_ctx *c, uint32_t address)
{
    return ab_u64(c, ab_elf(c), address - 0x100000 + 0x300);
}

/* ---- export_ui.pack_shelf: tallest first per shelf, gutter 2, input order kept ---- */

typedef struct { uint64_t token; uint8_t *rgba; int w, h, u, v; } sheet_item;

static int pack_shelf(sheet_item *it, int n, int sheet_w)
{
    int *order = malloc(sizeof(int) * (size_t)(n + 1));
    for (int i = 0; i < n; i++)
        order[i] = i;
    for (int i = 1; i < n; i++) {   /* stable insertion sort by height, tallest first */
        int k = order[i], j = i - 1;
        while (j >= 0 && it[order[j]].h < it[k].h) {
            order[j + 1] = order[j];
            j--;
        }
        order[j + 1] = k;
    }
    int x = 0, y = 0, shelf = 0;
    for (int q = 0; q < n; q++) {
        sheet_item *s = &it[order[q]];
        if (x + s->w > sheet_w) {
            y += shelf + 2;
            x = shelf = 0;
        }
        s->u = x;
        s->v = y;
        x += s->w + 2;
        if (s->h > shelf)
            shelf = s->h;
    }
    free(order);
    return y + shelf;
}

/* the 1024-wide atlas of the items */
static uint8_t *atlas_of(ab_ctx *c, sheet_item *it, int n, int *height)
{
    *height = pack_shelf(it, n, 1024);
    uint8_t *atlas = ab_alloc(c, (size_t)1024 * (size_t)*height * 4 + 1);
    for (int i = 0; i < n; i++) {
        if (it[i].w > 1024)
            ab_fail(c, "token %#llx: %d texels wide", (unsigned long long)it[i].token, it[i].w);
        for (int r = 0; r < it[i].h; r++)
            memcpy(atlas + ((size_t)(it[i].v + r) * 1024 + (size_t)it[i].u) * 4, it[i].rgba + (size_t)r * it[i].w * 4,
                   (size_t)it[i].w * 4);
    }
    return atlas;
}

static void decode_item(ab_ctx *c, const ab_residency *res, sheet_item *s, uint64_t token)
{
    size_t n;
    ab_tex0f f = ab_tex0_fields(token);
    s->token = token;
    s->rgba = ab_tex_resident(c, res, token, AB_TEX_UI, &n);
    s->w = 1 << f.tw;
    s->h = 1 << f.th;
}

static void white_item(ab_ctx *c, sheet_item *s)
{
    s->token = 0;
    s->rgba = ab_alloc(c, 4);
    memset(s->rgba, 0xFF, 4);
    s->w = s->h = 1;
}

/* ---- text: export_ui.parse_outer and the coloured spans ---- */

typedef struct { const uint8_t *data; size_t n; } text_line;

static text_line outer_line(ab_ctx *c, ab_view d, size_t outer, uint32_t want, const char *label)
{
    uint32_t text_off = ab_u32(c, d, outer), count = ab_u32(c, d, outer + 4), rec = ab_u32(c, d, outer + 8);
    size_t text = outer + text_off + rec;
    uint32_t strbase = ab_u32(c, d, text), count2 = ab_u32(c, d, text + 4);
    if (count2 != count)
        ab_fail(c, "%s: outer/text line counts disagree (%u vs %u)", label, count, count2);
    size_t walk = text + strbase;
    text_line out = {0, 0};
    for (uint32_t i = 0; i < count; i++) {
        size_t e = text + 0x10 + 16 * (size_t)i;
        uint32_t off = ab_u32(c, d, e), off2 = ab_u32(c, d, e + 4), ln = ab_u32(c, d, e + 8),
                 ln_nul = ab_u32(c, d, e + 12);
        if (off != off2 || ln_nul != ln + 1)
            ab_fail(c, "%s line %u: unexpected line entry", label, i);
        ab_view s = ab_sub(c, d, text + strbase + off, ln);
        if (walk != text + strbase + off || ab_sub(c, d, walk + ln, 1).p[0] != 0)
            ab_fail(c, "%s line %u: line table disagrees with the NUL walk", label, i);
        walk += ln + 1;
        if (i == want) {
            out.data = s.p;
            out.n = s.n;
        }
    }
    if (want >= count)
        ab_fail(c, "%s: no line %u", label, want);
    return out;
}

/* one length-prefixed string with its spans: u32 length + 1, u32 spans, (u32 at, u32 rgb) each,
   the bytes and a NUL */
static void text_record(ab_ctx *c, ab_buf *b, ab_view d, size_t outer, uint32_t line, const char *label)
{
    text_line s = outer_line(c, d, outer, line, label);
    size_t e = outer + 16 + 16 * (size_t)line;
    uint32_t off = ab_u32(c, d, e), size = ab_u32(c, d, e + 12);
    size_t base = outer + ab_u32(c, d, outer) + off;
    ab_put_u32(b, (uint32_t)s.n + 1);
    ab_put_u32(b, size / 16);
    for (uint32_t i = 0; i < size / 16; i++) {
        uint32_t tag = ab_u32(c, d, base + 16 * i), color = ab_u32(c, d, base + 16 * i + 4),
                 at = ab_u32(c, d, base + 16 * i + 8);
        if (tag != 2)
            ab_fail(c, "%s line %u: unsupported original text markup", label, line);
        ab_put_u32(b, at);
        ab_put_u32(b, elf_u32(c, 0x26EC10 + color * 4));
    }
    ab_put(b, s.data, s.n);
    ab_put_u8(b, 0);
}

static size_t group_outer(ab_ctx *c, ab_view d, int group)
{
    return ab_u32(c, d, 0) + ab_u32(c, d, ab_u32(c, d, 12) + 16 * (size_t)group);
}

/* ---- BATTERY ---- */

void ab_battery_emba(ab_ctx *c, const ab_residency *res, ab_buf *out)
{
    sheet_item it[28];
    int n = 0;
    for (int i = 0; i < 16; i++)
        decode_item(c, res, &it[n++], elf_u64(c, 0x265C50 + 8 * (uint32_t)i));
    for (int i = 0; i < 9; i++)
        decode_item(c, res, &it[n++], elf_u64(c, 0x265CD0 + 8 * (uint32_t)i));
    decode_item(c, res, &it[n++], 0x20042D05A1322000ull);
    decode_item(c, res, &it[n++], 0x20043C859D422150ull);
    white_item(c, &it[n++]);
    int height;
    uint8_t *atlas = atlas_of(c, it, n, &height);
    ab_buf rec, text;
    ab_buf_init(&rec, c);
    ab_buf_init(&text, c);
    for (int i = 0; i < n; i++) {
        ab_put_u32(&rec, (uint32_t)i);
        ab_put_u32(&rec, (uint32_t)it[i].u);
        ab_put_u32(&rec, (uint32_t)it[i].v);
        ab_put_u32(&rec, (uint32_t)it[i].w);
        ab_put_u32(&rec, (uint32_t)it[i].h);
        ab_put_u32(&rec, 0);
        ab_put_u64(&rec, it[i].token);
    }
    ab_view msg = ab_extract(c, "chunk00/f02_id02.bin");
    static const int lines[6][2] = {{5, 0}, {5, 8}, {5, 9}, {3, 27}, {3, 28}, {3, 29}};
    int texts = 0;
    for (int k = 0; k < 6; k++, texts++)
        text_record(c, &text, msg, group_outer(c, msg, lines[k][0]), (uint32_t)lines[k][1],
                    ab_fmt(c, "group%d", lines[k][0]));
    text_record(c, &text, ab_extract(c, "chunk03/f14_id16.bin"), 0, 0x18, "global");
    texts++;
    text_record(c, &text, msg, group_outer(c, msg, 5), 0x19, "group5");
    texts++;
    for (uint32_t line = 0x1B; line <= 0x1D; line++, texts++)
        text_record(c, &text, msg, group_outer(c, msg, 4), line, "group4");
    ab_view background = ab_sub(c, ab_elf(c), 0x2655A0 - 0x100000 + 0x300, 3 * 32);
    size_t payload = rec.n + text.n + background.n + (size_t)1024 * height * 4;
    ab_put(out, "EMBA", 4);
    ab_put_u32(out, 2);
    ab_put_u32(out, 1024);
    ab_put_u32(out, (uint32_t)height);
    ab_put_u32(out, (uint32_t)n);
    ab_put_u32(out, (uint32_t)texts);
    ab_put_u32(out, (uint32_t)text.n);
    ab_put_u32(out, (uint32_t)payload);
    ab_put(out, rec.p, rec.n);
    ab_put(out, text.p, text.n);
    ab_put(out, background.p, background.n);
    ab_put(out, atlas, (size_t)1024 * height * 4);
}

/* ---- ITEM root: 0020F170 / 0020F2A0 for the six selections ---- */

enum { CMD_SPRITE, CMD_BACKGROUND, CMD_TRAIL };
typedef struct { int kind, mode; uint32_t x, y, w, h, rgba; uint64_t tex0; double fx, fy; } item_cmd;
typedef struct {
    ab_ctx *c;
    int selection, mode;
    item_cmd *cmd;
    int n, cap;
} item_run;

static item_cmd *push_cmd(item_run *r)
{
    if (r->n == r->cap) {
        r->cap = r->cap ? r->cap * 2 : 64;
        r->cmd = ab_realloc(r->c, r->cmd, sizeof(item_cmd) * (size_t)r->cap);
    }
    item_cmd *m = &r->cmd[r->n++];
    memset(m, 0, sizeof *m);
    return m;
}

static int hook_background(ee_cpu *e, void *ud)
{
    item_run *r = ud;
    item_cmd *m = push_cmd(r);
    m->kind = CMD_BACKGROUND;
    m->tex0 = e->r[4];
    r->mode = 0;
    return 0;
}

static int hook_mode(ee_cpu *e, void *ud)
{
    item_run *r = ud;
    if (e->r[4] != 1 || e->r[5] > 3)
        ab_fail(r->c, "ITEM root: 00207D00(%#llx, %#llx)", (unsigned long long)e->r[4],
                (unsigned long long)e->r[5]);
    r->mode = (int)e->r[5];
    return 0;
}

static int hook_sprite(ee_cpu *e, void *ud)
{
    item_run *r = ud;
    if (e->r[4] != 1)
        ab_fail(r->c, "ITEM root: 00207E40 slot %#llx", (unsigned long long)e->r[4]);
    item_cmd *m = push_cmd(r);
    m->kind = CMD_SPRITE;
    m->mode = r->mode;
    m->x = (uint32_t)e->r[5];
    m->y = (uint32_t)e->r[6];
    m->w = (uint32_t)e->r[7];
    m->h = (uint32_t)e->r[8];
    m->rgba = (uint32_t)e->r[9];
    m->tex0 = e->r[10];
    return 0;
}

static int hook_hover(ee_cpu *e, void *ud)
{
    item_run *r = ud;
    if (e->r[4] != UI || e->r[5] != 1)
        ab_fail(r->c, "ITEM root: 0020D930 arguments");
    ee_save(e, UI + 0x11, (uint64_t)r->selection, 1);
    return 0;
}

static int hook_trail(ee_cpu *e, void *ud)
{
    item_run *r = ud;
    if (e->r[5] != 0x700038A0u || e->r[6] != 0)
        ab_fail(r->c, "ITEM root: 0020AC70 arguments");
    item_cmd *m = push_cmd(r);
    m->kind = CMD_TRAIL;
    for (int k = 0; k < 2; k++) {
        union { uint32_t u; float f; } v = {(uint32_t)ee_load(e, 0x700038A0u + 4u * (uint32_t)k, 4)};
        double d = v.f;
        if (!isfinite(d) || d <= -1.0 || d >= 4294967296.0)
            ab_fail(r->c, "ITEM root: analog trail position %g", d);
        (k ? &m->y : &m->x)[0] = (uint32_t)(int64_t)d;
        (k ? &m->fy : &m->fx)[0] = d;
    }
    r->mode = 1;
    return 0;
}

static void item_layout(ab_ctx *c, item_run *r, uint8_t *image)
{
    uint8_t *mem = ab_alloc(c, EE_RAM);
    memcpy(mem, image, EE_RAM);
    ee_cpu *e = ab_alloc(c, sizeof *e);
    ab_ee_init(c, e, mem);
    /* the oracle's initial state (tools/test_player_reentry_reference.py, test_status_frame_reference,
       test_panel_message_reference): actor 0x600000, the task pointer, status phase 1, the panel
       message line */
    e->r[5] = 1;
    e->r[29] = 0x70001000;
    ee_save(e, 0x600000 + 0x40, 0x500000, 4);
    ee_save(e, 0x600000 + 0x1F0, 4, 1);
    ee_save(e, 0x600000 + 0x1F1, 3, 1);
    ee_save(e, 0x70003B6C, UI, 4);
    ee_save(e, UI + 0xB, 1, 1);
    ee_save(e, 0x2821B0, 2, 4);
    ee_save(e, 0x2821B4, 1, 4);
    ee_save(e, 0x2821B8, 0x80000018u, 4);
    ee_hook_set(e, 0x20A7A0, hook_background, r);
    ee_hook_set(e, 0x207D00, hook_mode, r);
    ee_hook_set(e, 0x207E40, hook_sprite, r);
    ee_hook_set(e, 0x20D930, hook_hover, r);
    ee_hook_set(e, 0x20AC70, hook_trail, r);
    e->code_lo = 0x20F170;
    e->code_hi = 0x20F950;
    e->limit = 100000;
    uint32_t ui = UI;
    if (ee_call(e, 0x20F170, &ui, 1) || ee_call(e, 0x20F2A0, &ui, 1))
        ab_fail(c, "ITEM root: a drawer stopped");
    ee_free(e);
}

void ab_item_root_emir(ab_ctx *c, const ab_residency *res, ab_buf *out)
{
    uint8_t *image = ab_alloc(c, EE_RAM);
    ab_view elf = ab_elf(c);
    memcpy(image + 0x100000, ab_sub(c, elf, 0x300, 0x175B00).p, 0x175B00);
    item_run runs[6];
    int counts[6], total = 0;
    uint64_t tokens[256];
    int ntok = 0;
    for (int s = 0; s < 6; s++) {
        memset(&runs[s], 0, sizeof runs[s]);
        runs[s].c = c;
        runs[s].selection = s;
        item_layout(c, &runs[s], image);
        counts[s] = runs[s].n;
        total += runs[s].n;
        for (int i = 0; i < runs[s].n; i++) {
            if (runs[s].cmd[i].kind == CMD_TRAIL)
                continue;
            int k = 0;
            while (k < ntok && tokens[k] != runs[s].cmd[i].tex0)
                k++;
            if (k == ntok) {
                if (ntok == 255)
                    ab_fail(c, "ITEM root: too many textures");
                tokens[ntok++] = runs[s].cmd[i].tex0;
            }
        }
    }
    sheet_item *it = ab_alloc(c, sizeof(sheet_item) * (size_t)(ntok + 1));
    for (int k = 0; k < ntok; k++)
        decode_item(c, res, &it[k], tokens[k]);
    white_item(c, &it[ntok]);
    int n = ntok + 1, height;
    uint8_t *atlas = atlas_of(c, it, n, &height);
    ab_buf p;
    ab_buf_init(&p, c);
    for (int i = 0; i < n; i++) {
        ab_put_u32(&p, (uint32_t)it[i].u);
        ab_put_u32(&p, (uint32_t)it[i].v);
        ab_put_u32(&p, (uint32_t)it[i].w);
        ab_put_u32(&p, (uint32_t)it[i].h);
        ab_put_u64(&p, it[i].token);
    }
    for (int s = 0; s < 6; s++)
        ab_put_u32(&p, (uint32_t)counts[s]);
    for (int s = 0; s < 6; s++)
        for (int i = 0; i < runs[s].n; i++) {
            const item_cmd *m = &runs[s].cmd[i];
            uint32_t v[8] = {0};
            int k = 0;
            if (m->kind != CMD_TRAIL)
                while (tokens[k] != m->tex0)
                    k++;
            if (m->kind == CMD_SPRITE) {
                uint32_t sv[8] = {0, (uint32_t)m->mode, (uint32_t)k, m->x, m->y, m->w, m->h, m->rgba};
                memcpy(v, sv, sizeof v);
            } else if (m->kind == CMD_BACKGROUND) {
                v[0] = 1;
                v[2] = (uint32_t)k;
            } else {
                v[0] = 2;
                v[1] = 1;
                v[3] = m->x;
                v[4] = m->y;
            }
            for (int j = 0; j < 8; j++)
                ab_put_u32(&p, v[j]);
        }
    size_t text_at = p.n;
    ab_view msg = ab_extract(c, "chunk00/f02_id02.bin");
    size_t outer = group_outer(c, msg, 1);
    for (uint32_t line = 0; line < 5; line++)
        text_record(c, &p, msg, outer, line, "ITEM help group1");
    size_t text_n = p.n - text_at;
    ab_put(&p, atlas, (size_t)1024 * height * 4);
    ab_put(out, "EMIR", 4);
    uint32_t head[11] = {2, 1024, (uint32_t)height, (uint32_t)n, (uint32_t)total, 6, (uint32_t)p.n, 5,
                         (uint32_t)text_n, (uint32_t)ntok, 0};
    for (int i = 0; i < 11; i++)
        ab_put_u32(out, head[i]);
    ab_put(out, p.p, p.n);
}

/* ---- the status hub atlas: the textures 00209DF0 draws (tools/export_status_hub.py) ---- */

#define HUB_UI 0x810130u

typedef struct {
    ab_ctx *c;
    uint64_t *tok;
    int n, cap;
} hub_run;

static void hub_token(hub_run *h, uint64_t t)
{
    for (int i = 0; i < h->n; i++)
        if (h->tok[i] == t)
            return;
    if (h->n == h->cap) {
        h->cap = h->cap ? h->cap * 2 : 64;
        h->tok = ab_realloc(h->c, h->tok, sizeof(uint64_t) * (size_t)h->cap);
    }
    h->tok[h->n++] = t;
}

static void hub_check(ee_cpu *e, hub_run *h, int ok, const char *what)
{
    (void)e;
    if (!ok)
        ab_fail(h->c, "status hub: %s arguments", what);
}

static uint32_t hub_strlen(ee_cpu *e, hub_run *h, uint64_t p)
{
    uint32_t n = 0;
    while (ee_load(e, (uint32_t)p + n, 1)) {
        if (++n >= 1024)
            ab_fail(h->c, "status hub: a string of 1024 bytes");
    }
    return n;
}

static int hub_blend(ee_cpu *e, void *ud) { hub_check(e, ud, e->r[4] == 1 && e->r[5] < 4, "00207D00"); return 0; }
static int hub_sprite(ee_cpu *e, void *ud)
{
    hub_check(e, ud, e->r[4] == 1, "00207E40");
    hub_token(ud, e->r[10]);
    return 0;
}
static int hub_rect(ee_cpu *e, void *ud) { hub_check(e, ud, e->r[4] == 1, "00207F80"); return 0; }
static int hub_arc(ee_cpu *e, void *ud) { hub_check(e, ud, e->r[4] == 1, "002082B0"); return 0; }
/* 00208750 draws the glow marker's line strips (no texture; the oracle runs it on its own
   interpreter instance, which leaves this one's state alone) */
static int hub_marker(ee_cpu *e, void *ud) { hub_check(e, ud, e->r[4] == 16, "00208750"); return 0; }
static int hub_trail(ee_cpu *e, void *ud) { hub_check(e, ud, e->r[4] == HUB_UI && e->r[6] == 0, "0020AC70"); return 0; }
static int hub_health(ee_cpu *e, void *ud)
{
    hub_check(e, ud, e->r[4] == HUB_UI && e->r[5] == 208 && e->r[6] == 196, "00208AD0");
    return 0;
}
static int hub_battery(ee_cpu *e, void *ud)
{
    hub_check(e, ud, e->r[4] == HUB_UI && e->r[5] == 16 && e->r[6] == 118, "00209280");
    hub_token(ud, e->r[7]);
    return 0;
}
static int hub_ammo(ee_cpu *e, void *ud)
{
    hub_check(e, ud, e->r[4] == HUB_UI && e->r[5] == 16 && e->r[6] == 190, "00209860");
    return 0;
}
static int hub_text(ee_cpu *e, void *ud)
{
    hub_check(e, ud, e->r[4] == 1, "text");
    hub_strlen(e, ud, e->r[9]);
    return 0;
}
static int hub_copy(ee_cpu *e, void *ud)
{
    uint32_t d = (uint32_t)e->r[4], s = (uint32_t)e->r[5], n = hub_strlen(e, ud, s);
    for (uint32_t i = 0; i < n; i++)
        ee_save(e, d + i, ee_load(e, s + i, 1), 1);
    ee_save(e, d + n, 0, 1);
    e->r[2] = e->r[4];
    return 0;
}
static int hub_append(ee_cpu *e, void *ud)
{
    uint32_t d = (uint32_t)e->r[4], s = (uint32_t)e->r[5], dn = hub_strlen(e, ud, d), n = hub_strlen(e, ud, s);
    uint8_t tmp[1024];
    for (uint32_t i = 0; i < n; i++)
        tmp[i] = (uint8_t)ee_load(e, s + i, 1);
    for (uint32_t i = 0; i < n; i++)
        ee_save(e, d + dn + i, tmp[i], 1);
    ee_save(e, d + dn + n, 0, 1);
    e->r[2] = e->r[4];
    return 0;
}
static int hub_length(ee_cpu *e, void *ud)
{
    e->r[2] = hub_strlen(e, ud, e->r[4]);
    return 0;
}

static void hub_layout(ab_ctx *c, hub_run *h, const uint8_t *image, int hover, uint32_t infection, int dynamic)
{
    uint8_t *mem = ab_alloc(c, EE_RAM);
    memcpy(mem, image, EE_RAM);
    ee_cpu *e = ab_alloc(c, sizeof *e);
    ab_ee_init(c, e, mem);
    e->r[29] = 0x700000;            /* the oracle's stack and context (test_point_light_reference) */
    ee_save(e, 0x275670, 0x600000, 4);
    ee_save(e, HUB_UI + 0x11, (uint64_t)hover, 1);
    ee_save(e, 0x81085C, infection, 4);
    static const struct { uint32_t pc; ee_hook_fn fn; } hooks[] = {
        {0x207D00, hub_blend}, {0x207E40, hub_sprite}, {0x207F80, hub_rect}, {0x2082B0, hub_arc},
        {0x208750, hub_marker}, {0x20AC70, hub_trail}, {0x208AD0, hub_health}, {0x209280, hub_battery},
        {0x209860, hub_ammo}, {0x1CBA50, hub_text}, {0x1CC1E0, hub_text}, {0x123168, hub_copy},
        {0x122EF0, hub_append}, {0x1232E0, hub_length},
    };
    for (size_t k = 0; k < sizeof hooks / sizeof hooks[0]; k++) {
        uint32_t pc = hooks[k].pc;
        if (dynamic && (pc == 0x208AD0 || pc == 0x209280 || pc == 0x209860))
            continue;   /* the fixture pass runs the health / battery / ammo drawers themselves */
        ee_hook_set(e, pc, hooks[k].fn, h);
    }
    e->limit = 4000000;
    uint32_t ui = HUB_UI;
    if (ee_call(e, 0x209DF0, &ui, 1))
        ab_fail(c, "status hub: 00209DF0 stopped");
    ee_free(e);
}

void ab_status_hub_emha(ab_ctx *c, const ab_residency *res, ab_buf *out)
{
    static const uint64_t SECONDARY[5] = {0x20045ee59d421e40ull, 0x20045385554221c2ull, 0x20045305554221a6ull,
                                          0x200451a5554221a2ull, 0x20045325554221b2ull};
    uint8_t *image = ab_alloc(c, EE_RAM);
    memcpy(image + 0x100000, ab_sub(c, ab_elf(c), 0x300, 0x175B00).p, 0x175B00);
    hub_run h = {c, NULL, 0, 0};
    for (int k = 0; k < 5; k++)
        hub_token(&h, SECONDARY[k]);
    for (int hover = 0; hover < 6; hover++) {
        hub_layout(c, &h, image, hover, 0, 0);
        hub_layout(c, &h, image, hover, 0x42C80000u, 0);    /* infection 100.0 */
    }
    /* the fixture: the image's own hover byte and infection word, the dynamic drawers executed */
    hub_layout(c, &h, image, image[HUB_UI + 0x11], ab_rd_u32(image + 0x81085C), 1);
    sheet_item *it = ab_alloc(c, sizeof(sheet_item) * (size_t)(h.n + 1));
    for (int k = 0; k < h.n; k++)
        decode_item(c, res, &it[k], h.tok[k]);
    white_item(c, &it[h.n]);
    int n = h.n + 1, height;
    uint8_t *atlas = atlas_of(c, it, n, &height);
    ab_put(out, "EMHA", 4);
    uint32_t head[6] = {1, 1024, (uint32_t)height, (uint32_t)n, (uint32_t)h.n, (uint32_t)(1024 * height * 4)};
    for (int i = 0; i < 6; i++)
        ab_put_u32(out, head[i]);
    for (int i = 0; i < n; i++) {
        ab_put_u64(out, it[i].token);
        ab_put_u32(out, (uint32_t)it[i].u);
        ab_put_u32(out, (uint32_t)it[i].v);
        ab_put_u32(out, (uint32_t)it[i].w);
        ab_put_u32(out, (uint32_t)it[i].h);
    }
    ab_put(out, atlas, (size_t)1024 * height * 4);
}

/* the analog-trail commands' float positions (x, y per command, in the order ab_item_root_emir
   writes the commands); returns the count (export_item_root.py's source report) */
int ab_item_root_trails(ab_ctx *c, double *xy, int cap)
{
    uint8_t *image = ab_alloc(c, EE_RAM);
    ab_view elf = ab_elf(c);
    memcpy(image + 0x100000, ab_sub(c, elf, 0x300, 0x175B00).p, 0x175B00);
    int n = 0;
    for (int s = 0; s < 6; s++) {
        item_run r;
        memset(&r, 0, sizeof r);
        r.c = c;
        r.selection = s;
        item_layout(c, &r, image);
        for (int i = 0; i < r.n; i++)
            if (r.cmd[i].kind == CMD_TRAIL) {
                if (n == cap)
                    ab_fail(c, "ITEM root: more than %d analog trails", cap);
                xy[2 * n] = r.cmd[i].fx;
                xy[2 * n + 1] = r.cmd[i].fy;
                n++;
            }
    }
    return n;
}
