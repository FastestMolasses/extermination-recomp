/* scene_manifest (tools/export_scene_manifest.py): AREA11's scene manifest scene_snow/scene.txt
 * written whole from the boot ELF and the AREA11 overlay: the spawn table entry, the deferred-spawn
 * registry D_0024D820[11] (pickups, the gun / cable pair), the placement table 0x82A3C0 (fans,
 * canopy, panel, decor, terminal, door, truck, crates, eggs), the pickup-light and indicator
 * blocks (export_pickup_lights.light_block / export_area11_props.indicator_block), the light rig
 * D_00251C50 and the room's weather bits. Numbers are formatted as the Python's f-strings format
 * them ('g' is printf's %g; '#04x' is "0x%02x"). The manifest's later editors rewrite their own
 * lines in place. */
#include "../ab.h"
#include "../ab_audio.h"
#include "../ab_scene.h"
#include "../ab_text.h"
#include "scene_area11.h"

#include <math.h>
#include <string.h>

#define AREA 11
#define SUB 0
#define PLACEMENTS 0x0082A3C0u
#define FN_DOOR 0x001BC350u
#define FN_FAN 0x00827630u
#define FN_CRATE 0x001551B0u
#define FN_EGG 0x00156620u
#define FN_TRUCK 0x00823FF0u
#define FN_PANEL 0x00159210u
#define FN_TERMINAL 0x00827B10u
#define FN_DECOR 0x001C4820u
#define FN_GUN 0x00825940u
#define FN_CABLE 0x00827490u
#define DOOR_PAIRS 0x0024DB80u
#define ROOM_TABLE 0x0024D650u
#define WEATHER_MASK 0x0E000070u
#define USE_ANCHOR 0x0082AB10u
#define REFUSAL_LINE 0x0082AA90u
#define REFUSAL_FACE 0x0082AA34u
#define SPAWN_YAW "0.610864"
#define OPENCAM "268.18 248.92 258.47 182.78 250.80 242.28 209.00"

/* ---- export_level.AreaMem / defer_records / area_spawn_tables, placements.parse_table ---- */

const uint8_t *sa_read(ab_ctx *c, ab_view ov, uint32_t va, size_t n)
{
    if (va >= SA_ARENA) {
        if (va - SA_ARENA + n > ov.n)
            ab_fail(c, "vaddr 0x%x beyond overlay", va);
        return ov.p + (va - SA_ARENA);
    }
    return ab_elf_va(c, va, n);
}

static uint32_t mu32(ab_ctx *c, ab_view ov, uint32_t va) { return ab_rd_u32(sa_read(c, ov, va, 4)); }

int sa_defer_records(ab_ctx *c, ab_view ov, int area, int sub, sa_defer *out, int cap)
{
    uint32_t reg = ab_elf_u32(c, 0x24D820 + 4 * (uint32_t)area);
    if (!reg)
        return 0;
    uint32_t li = mu32(c, ov, reg + 4 * (uint32_t)sub);
    if (!li)
        return 0;
    int n = 0;
    for (;;) {
        uint32_t grp = mu32(c, ov, li);
        li += 4;
        if (!grp)
            break;
        for (uint32_t r = grp;; r += 0x2C) {
            if ((int16_t)ab_rd_u16(sa_read(c, ov, r, 2)) == -1)
                break;
            const uint8_t *raw = sa_read(c, ov, r, 0x2C);
            if (n == cap)
                ab_fail(c, "too many deferred-spawn records");
            sa_defer *d = &out[n++];
            d->vaddr = r;
            d->cond = (int16_t)ab_rd_u16(raw);
            d->puid = raw[2];
            d->model = raw[6];
            d->type = raw[7];
            d->param = ab_rd_u16(raw + 8);
            for (int k = 0; k < 3; k++) {
                d->pos[k] = ab_rd_f32(raw + 0x10 + 4 * k);
                d->rot[k] = ab_rd_f32(raw + 0x1C + 4 * k);
            }
            d->fn = ab_rd_u32(raw + 0x28);
        }
    }
    return n;
}

int sa_parse_table(ab_ctx *c, ab_view ov, uint32_t vaddr, sa_place *out, int cap)
{
    if (vaddr < SA_ARENA || vaddr - SA_ARENA >= ov.n)
        ab_fail(c, "vaddr %#x outside overlay", vaddr);
    size_t off = vaddr - SA_ARENA;
    for (int i = 0; i < 512; i++) {
        size_t o = off + (size_t)i * 0x28;
        if (o + 0x28 > ov.n)
            ab_fail(c, "table at %#x ran off end of file without 0xFF sentinel", vaddr);
        const uint8_t *r = ov.p + o;
        if (ab_rd_u16(r) == 0xFF)
            return i;
        if (i == cap)
            ab_fail(c, "placement table too long");
        sa_place *e = &out[i];
        e->index = i;
        e->model = r[2];
        e->flags2 = r[3];
        e->param = ab_rd_u16(r + 4);
        e->kind = ab_rd_u16(r + 8);
        e->link = ab_rd_u16(r + 10);
        for (int k = 0; k < 3; k++) {
            e->pos[k] = ab_rd_f32(r + 0x0C + 4 * k);
            e->rot[k] = ab_rd_f32(r + 0x18 + 4 * k);
        }
        e->behavior = ab_rd_u32(r + 0x24);
    }
    ab_fail(c, "no sentinel within 512 records at %#x", vaddr);
}

/* export_opening_scenery.canopy_placement */
void sa_canopy(ab_ctx *c, ab_view ov, float pos[3], float *yaw)
{
    if (ov.n != 0x7800 || memcmp(ov.p, "MWo3", 4))
        ab_fail(c, "Expected original SCUS-97112 AREA11 overlay");
    if (ab_u32(c, ov, 8) != SA_ARENA)
        ab_fail(c, "Unexpected AREA11 arena");
    int found = 0, i;
    for (i = 0; i < 256; i++) {
        size_t off = PLACEMENTS - SA_ARENA + (size_t)i * 40;
        if (off + 40 > ov.n)
            ab_fail(c, "Placement table ran outside overlay");
        const uint8_t *r = ov.p + off;
        unsigned sc = ab_rd_u16(r), model = r[2], param = ab_rd_u16(r + 4);
        if (sc == 0xff)
            break;
        if (ab_rd_u32(r + 36) != 0x823E80)
            continue;
        float p[3], rot[3];
        int finite = 1;
        for (int k = 0; k < 3; k++) {
            p[k] = ab_rd_f32(r + 12 + 4 * k);
            rot[k] = ab_rd_f32(r + 24 + 4 * k);
            finite &= isfinite(p[k]) && isfinite(rot[k]);
        }
        if (sc != 4 || model != 0 || param != 0x11 || rot[0] != 0 || rot[2] != 0 || !finite)
            ab_fail(c, "Unsupported canopy model or transform");
        memcpy(pos, p, sizeof p);
        *yaw = rot[1];
        found++;
    }
    if (i == 256)
        ab_fail(c, "Unterminated placement table");
    if (found != 1)
        ab_fail(c, "Expected one original canopy owner");
}

/* ---- export_pickup_lights.original_bindings / light_block, export_area11_props.indicator_block ---- */

int sa_pickup_light_records(ab_ctx *c, ab_view ov, sa_light *out, int cap)
{
    uint32_t sub_table = mu32(c, ov, 0x24D820 + 11 * 4);
    uint32_t groups = mu32(c, ov, sub_table);
    int n = 0, group;
    for (group = 0; group < 64; group++) {
        uint32_t address = mu32(c, ov, groups + 4 * (uint32_t)group);
        if (!address)
            break;
        int index;
        for (index = 0; index < 256; index++) {
            uint32_t at = address + (uint32_t)index * 44;
            const uint8_t *row = sa_read(c, ov, at, 44);
            int condition = (int16_t)ab_rd_u16(row);
            if (condition == -1)
                break;
            if (ab_rd_u32(row + 40) != 0x219550)
                continue;
            if (condition != 1 || row[4] != 0x84 || row[8] != 0x72)
                ab_fail(c, "Unsupported original pickup condition or model");
            float p[3], r[3];
            int finite = 1;
            for (int k = 0; k < 3; k++) {
                p[k] = ab_rd_f32(row + 16 + 4 * k);
                r[k] = ab_rd_f32(row + 28 + 4 * k);
                finite &= isfinite(p[k]) && isfinite(r[k]);
            }
            if (!row[2] || r[0] != 0 || r[2] != 0 || !finite)
                ab_fail(c, "Unsupported original pickup transform or UID");
            if (n == cap)
                ab_fail(c, "too many pickup owners");
            out[n].uid = (11u << 8) | row[2];
            for (int k = 0; k < 3; k++)
                out[n].pos[k] = p[k];
            out[n].yaw = r[1];
            n++;
        }
        if (index == 256)
            ab_fail(c, "Unterminated pickup records");
    }
    if (group == 64)
        ab_fail(c, "Unterminated pickup groups");
    for (int i = 0; i < n; i++)
        for (int j = 0; j < i; j++)
            if (out[i].uid == out[j].uid)
                n = 0;
    if (!n)
        ab_fail(c, "Missing or duplicate original pickup owners");
    return n;
}

/* the child's model and colour from the owner initializer's immediates (the upper-half load of
   each nonzero colour float at 0x219678 / 0x21968C, the model id's add-immediate at 0x2196A0) */
static double lui_float(ab_ctx *c, uint32_t at)
{
    uint32_t w = ab_elf_u32(c, at);
    if (w >> 26 != 15)
        ab_fail(c, "Unexpected color initialization instruction");
    uint32_t bits = (w & 0xFFFF) << 16;
    float f;
    memcpy(&f, &bits, 4);
    return f;
}

int sa_pickup_light_binding(ab_ctx *c, double color[4])
{
    color[0] = 0.0;
    color[1] = lui_float(c, 0x219678);
    color[2] = 0.0;
    color[3] = lui_float(c, 0x21968C);
    uint32_t w = ab_elf_u32(c, 0x2196A0);
    if (w >> 26 != 9 || (w >> 21) & 31)
        ab_fail(c, "Unexpected child model initialization");
    int model = (int)(w & 0xFFFF);
    if (model != 0x73 || color[0] != 0 || color[1] != 1 || color[2] != 0 || color[3] != 0.25)
        ab_fail(c, "Unverified pickup child variant");
    return model;
}

void sa_light_block(ab_lines *L, const sa_light *r, int n, const char *model, const double color[4])
{
    ab_ctx *c = L->c;
    char *fields = ab_fmt(c, "%.9g %.9g %.9g %.9g", color[0], color[1], color[2], color[3]);
    ab_lines_push(L, SA_LIGHT_BEGIN);
    ab_lines_push(L, "# 00219550 child: model73 / 001C5680 / GS additive RGB.");
    for (int i = 0; i < n; i++)
        ab_lines_push(L, ab_fmt(c, "pickup_light 0x%04x %s %s", r[i].uid, model, fields));
    ab_lines_push(L, SA_LIGHT_END);
}

const char *const sa_indicator_block[4] = {
    SA_INDICATOR_BEGIN,
    "prop_indicator panel props/item_75.emdl",
    "prop_indicator elevator props/area_indicator_10.emdl",
    SA_INDICATOR_END,
};

/* ---- the manifest ---- */

static const sa_place *one(ab_ctx *c, const sa_place *t, int n, uint32_t fn)
{
    const sa_place *r = NULL;
    int k = 0;
    for (int i = 0; i < n; i++)
        if (t[i].behavior == fn) {
            r = &t[i];
            k++;
        }
    if (k != 1)
        ab_fail(c, "%#x: %d records", fn, k);
    return r;
}

static char *pose9(ab_ctx *c, const sa_place *e)
{
    return ab_fmt(c, "%.9g %.9g %.9g %.9g", (double)e->pos[0], (double)e->pos[1], (double)e->pos[2],
                  (double)e->rot[1]);
}

static char *prop_line(ab_ctx *c, const sa_place *e)
{
    char *yaw = ab_fmt(c, "%g", (double)e->rot[1]);
    return ab_fmt(c, "pickup 0x%02x %.1f %.1f %.1f %-8s 0 props/area_item_%02x.emdl prop", e->param, (double)e->pos[0],
                  (double)e->pos[1], (double)e->pos[2], yaw, e->param);
}

void step_scene_manifest(ab_ctx *c)
{
    ab_view ov = ab_extract(c, "OVERLAY/AREA11.BIN");
    if (mu32(c, ov, ab_elf_u32(c, 0x0024D7C0 + 4 * AREA) + 4 * SUB) != PLACEMENTS)
        ab_fail(c, "AREA11 sub 0 placement table moved");
    sa_place table[512];
    int nt = sa_parse_table(c, ov, PLACEMENTS, table, 512);
    sa_defer deferred[256];
    int nd = sa_defer_records(c, ov, AREA, SUB, deferred, 256);

    ab_lines L;
    ab_lines_init(&L, c);
    ab_lines_push(&L, "# AREA11 scene manifest, written by tools/export_scene_manifest.py from the");
    ab_lines_push(&L, "# boot ELF and the AREA11 overlay (docs/DISC_ONLY.md \"disc-scene\").");

    /* spawn: export_level.area_spawn_tables(elf, 11)[0][0] */
    uint32_t desc = ab_elf_u32(c, ROOM_TABLE + 4 * AREA);
    uint32_t ptrs[4];
    for (int s = 0; s < 4; s++)
        ptrs[s] = ab_elf_u32(c, desc + 4 * (uint32_t)s);
    if (!ptrs[SUB])
        ab_fail(c, "AREA11 has no sub-0 spawn table");
    uint32_t tbl = ptrs[SUB], end = tbl + 7 * 0x30;
    for (int s = 0; s < 4; s++)
        if (ptrs[s] > tbl && ptrs[s] < end)
            end = ptrs[s];
    if ((end - tbl) / 0x30 < 1)
        ab_fail(c, "AREA11 sub-0 spawn table is empty");
    const uint8_t *sp = ab_elf_va(c, tbl, 16);
    double sx = ab_rd_f32(sp), sy = ab_rd_f32(sp + 4), sz = ab_rd_f32(sp + 8), syaw = ab_rd_f32(sp + 12);
    if (fabs(syaw - 0.610864) > 2e-6)
        ab_fail(c, "AREA11 entry 0 yaw is not the legacy token");
    ab_lines_push(&L, "# spawn: spawn table AREA11 sub 0 entry 0 (legacy; 001B07C0 places the player).");
    ab_lines_push(&L, ab_fmt(c, "spawn %.1f %.1f %.1f %s", sx, sy, sz, SPAWN_YAW));
    ab_lines_push(&L, "# areatitle / bgm: legacy, not read (001C5930 is the card; music is a stream cue).");
    ab_lines_push(&L, ab_fmt(c, "areatitle %d", AREA));
    ab_lines_push(&L, "bgm snow_bgm.wav");
    ab_lines_push(&L, "# opencam: the measured opening pose (port constant, legacy camera state).");
    ab_lines_push(&L, "opencam " OPENCAM);

    /* collectible pickups */
    ab_lines_push(&L, "# --- pickups (export_level.py --pickups, deferred-spawn registry D_0024D820) ---");
    ab_lines_push(&L, "# pickup <type> <x> <y> <z> <yaw> <uid> [<model.emdl>] [prop]; uid = (area<<8)|puid (D_00810860).");
    for (int i = 0; i < nd; i++) {
        const sa_defer *r = &deferred[i];
        if (!(r->fn == 0x15AFA0 || r->fn == 0x15B030 || r->fn == 0x219550))
            continue;
        if (r->cond != 0 && r->cond != 1 && r->cond != 2)
            ab_fail(c, "story-gated AREA11 pickup: unexpected");
        unsigned uid = r->puid ? (unsigned)(AREA << 8 | r->puid) : 0;
        char *model = (r->model & 0xF) == 1 ? ab_fmt(c, "props/area_item_%02x.emdl", r->param)
                                             : ab_fmt(c, "props/item_%02x.emdl", r->param);
        ab_lines_push(&L, ab_fmt(c, "pickup 0x%02x %.6g %.6g %.6g %.6g 0x%04x %s", r->type, (double)r->pos[0],
                                 (double)r->pos[1], (double)r->pos[2], (double)r->rot[1], uid, model));
    }
    ab_lines_push(&L, "# --- end pickups ---");

    /* scenery props */
    {
        ab_buf b;
        ab_buf_init(&b, c);
        ab_puts(&b, "# AREA11 fan pair: placement records ");
        int first = 1;
        for (int i = 0; i < nt; i++)
            if (table[i].behavior == FN_FAN) {
                ab_printf(&b, "%s[%d]", first ? "" : "/", table[i].index);
                first = 0;
            }
        ab_printf(&b, ", behaviour 0x%x, flags2 = record byte +3.", FN_FAN);
        ab_put_u8(&b, 0);
        ab_lines_push(&L, (const char *)b.p);
    }
    for (int i = 0; i < nt; i++)
        if (table[i].behavior == FN_FAN)
            ab_lines_push(&L, ab_fmt(c, "%s owner 0x%x %u", prop_line(c, &table[i]), FN_FAN, table[i].flags2));
    float cpos[3], cyaw;
    sa_canopy(c, ov, cpos, &cyaw);
    ab_lines_push(&L, "# PARACHUTE CANOPY: original AREA11 placement record10, owner00823E80.");
    ab_lines_push(&L, "# The owner binds per-area model11 and keeps drawing after its opening");
    ab_lines_push(&L, "# script finishes. Position/yaw come from overlay record0082A550 and");
    ab_lines_push(&L, "# match the cold-boot original actor matrix. Regenerate this line with");
    ab_lines_push(&L, "# tools/export_opening_scenery.py; the prior forced-state pose was wrong.");
    ab_lines_push(&L, ab_fmt(c, "pickup 0x00 %.9g %.9g %.9g %.9g 0 props/area_parachute.emdl prop", (double)cpos[0],
                             (double)cpos[1], (double)cpos[2], (double)cyaw));
    const sa_place *panel = one(c, table, nt, FN_PANEL);
    const sa_place *decor = one(c, table, nt, FN_DECOR);
    ab_lines_push(&L, "# Original switch00159210, per-area model04, placement record18.");
    ab_lines_push(&L, "# Legacy manifest verb: static panel, without a guessed gate hull/slide.");
    ab_lines_push(&L, ab_fmt(c, "grate props/area_item_%02x.emdl %s", panel->param, pose9(c, panel)));
    ab_lines_push(&L, ab_fmt(c, "# Record %d: static decor prop (behaviour 0x%x).", decor->index, FN_DECOR));
    ab_lines_push(&L, prop_line(c, decor));

    /* the terminal's refusal */
    const sa_place *term = one(c, table, nt, FN_TERMINAL);
    const uint8_t *anchor = sa_read(c, ov, USE_ANCHOR, 20);
    double dist = ab_rd_f32(anchor + 12), dy = ab_rd_f32(anchor + 16);
    uint32_t word = mu32(c, ov, REFUSAL_LINE + 0x14);
    if (!(word >> 31))
        ab_fail(c, "refusal line is not a GLOBAL line word");
    double face = ab_rd_f32(sa_read(c, ov, REFUSAL_FACE, 4));
    ab_lines_push(&L, "# examine: the terminal 00827B10 (record 19) refusal script 0x82A990; legacy, skipped (`terminal`).");
    ab_lines_push(&L, ab_fmt(c, "examine %g %g %g %g %.6g %.6g gline 0x%x terminal face %.4f", (double)term->pos[0],
                             (double)term->pos[1], (double)term->pos[2], (double)term->rot[1], dist, dy,
                             word & 0x7FFFFFFF, trunc(face * 1e4) / 1e4));

    /* the fence door */
    const sa_place *door = one(c, table, nt, FN_DOOR);
    const uint8_t *pair = ab_elf_va(c, DOOR_PAIRS + 4 * (uint32_t)(door->link >> 8), 4);
    ab_lines_push(&L, "# door: placement record 0 (legacy line; the original owner runs, em_area11_door).");
    ab_lines_push(&L, ab_fmt(c, "door doors/door_m%02x.emdl %g %g %g %.3f 10", door->model, (double)door->pos[0],
                             (double)door->pos[1], (double)door->pos[2], (double)door->rot[1]));
    ab_lines_push(&L, ab_fmt(c, "doorsfx 0x%x 0x%x", ab_rd_u16(pair), ab_rd_u16(pair + 2)));
    ab_lines_push(&L, "# Elevator owner827B10: original per-area model0F, placement19.");
    ab_lines_push(&L, "# Script helper828050 moves this actor and the player by +/-40 units.");
    ab_lines_push(&L, ab_fmt(c, "elevator props/area_elevator.emdl %s", pose9(c, term)));
    const sa_place *truck = one(c, table, nt, FN_TRUCK);
    ab_lines_push(&L, "# truck: placement record 16 (legacy line; the owner 00823FF0 draws it).");
    ab_lines_push(&L, ab_fmt(c, "truck props/area_truck.emdl %.1f %.1f %.1f %.3f %.4f", (double)truck->pos[0],
                             (double)truck->pos[1], (double)truck->pos[2], (double)truck->rot[0], (double)truck->rot[1]));

    /* enemies */
    ab_lines_push(&L, "# enemies: legacy lines (the roster nodes run the original owners).");
    for (int i = 0; i < nt; i++)
        if (table[i].behavior == FN_CRATE)
            ab_lines_push(&L, ab_fmt(c, "enemy crate %g %g %g %g bugs 0 variant %u", (double)table[i].pos[0],
                                     (double)table[i].pos[1], (double)table[i].pos[2], (double)table[i].rot[1],
                                     table[i].model));
    for (int i = 0; i < nt; i++)
        if (table[i].behavior == FN_EGG) {
            const sa_place *e = &table[i];
            char *body = ab_fmt(c, "enemy egg %g %g %g %g", (double)e->pos[0], (double)e->pos[1], (double)e->pos[2],
                                (double)e->rot[1]);
            ab_lines_push(&L, ab_fmt(c, "%-29s  # fn 0x%08x model 0x%02x kind 0x%02x", body, e->behavior, e->model,
                                     e->kind));
        }
    static const struct { uint32_t fn; const char *name, *note; } pairs[2] = {
        {FN_GUN, "husk_creature", "scripted"}, {FN_CABLE, "husk_partner", "HP-1 shootable"}};
    for (int k = 0; k < 2; k++) {
        const sa_defer *r = NULL;
        int rows = 0;
        for (int i = 0; i < nd; i++)
            if (deferred[i].fn == pairs[k].fn) {
                r = &deferred[i];
                rows++;
            }
        if (rows != 1)
            ab_fail(c, "%#x: %d deferred records", pairs[k].fn, rows);
        ab_lines_push(&L, ab_fmt(c, "enemy %-13s %.1f %.1f %.1f 0  # ov 0x%08x model 0x%02X (%s)", pairs[k].name,
                                 (double)r->pos[0], (double)r->pos[1], (double)r->pos[2], pairs[k].fn, r->model,
                                 pairs[k].note));
    }

    /* pickup lights and indicators */
    sa_light lights[64];
    int nl = sa_pickup_light_records(c, ov, lights, 64);
    double color[4];
    int model_id = sa_pickup_light_binding(c, color);
    sa_light_block(&L, lights, nl, ab_fmt(c, "props/item_%02x.emdl", model_id), color);
    for (int i = 0; i < 4; i++)
        ab_lines_push(&L, sa_indicator_block[i]);
    ab_lines_push(&L, "# pointlights: retired (001D7BB0 registers the room lists).");
    ab_lines_push(&L, "pointlights point_lights.emlp");

    /* the character light rig and fog: D_00251C50 key 0x0B00 */
    ab_lightrig rig;
    ab_scene_lightrig(c, AREA, SUB, &rig);
    static const uint32_t lamp_lists[] = {0x0000, 0x0001, 0x0002, 0x0100, 0x0200, 0x0E00, 0x1100, 0x1301};
    int lamps = 0;
    for (size_t i = 0; i < sizeof lamp_lists / sizeof lamp_lists[0]; i++)
        lamps |= lamp_lists[i] == (uint32_t)(AREA << 8 | SUB);
    if (!rig.matched || lamps)
        ab_fail(c, "unexpected AREA11 light rig");
    ab_lines_push(&L, "# --- character light rig (export_level.py --lightrig, D_00251C50 decode) ---");
    ab_lines_push(&L, ab_fmt(c, "# D_00251C50[%d] key 0x%04X (func_001D89D0, 001D8FD0); no placed lamps.", rig.index,
                             rig.key));
    ab_lines_push(&L, ab_fmt(c, "lightamb %.9g %.9g %.9g", rig.amb[0], rig.amb[1], rig.amb[2]));
    ab_lines_push(&L, ab_fmt(c, "fog %.9g %.9g %d %d %d", rig.fog[0], rig.fog[1], rig.fogcol[0], rig.fogcol[1],
                             rig.fogcol[2]));
    ab_lines_push(&L, ab_fmt(c, "lightcam %.9g %.9g %.9g %.9g %.9g %.9g %.9g", rig.dir[0][0], rig.dir[0][1],
                             rig.dir[0][2], rig.col[0][0], rig.col[0][1], rig.col[0][2], rig.col[0][3]));
    for (int li = 1; li <= 2; li++)
        ab_lines_push(&L, ab_fmt(c, "lightdir %.9g %.9g %.9g %.9g %.9g %.9g", rig.dir[li][0], rig.dir[li][1],
                                 rig.dir[li][2], rig.col[li][0], rig.col[li][1], rig.col[li][2]));
    ab_lines_push(&L, "# --- end character light rig ---");

    uint32_t room = ab_elf_u32(c, ab_elf_u32(c, ROOM_TABLE + 4 * AREA));
    uint32_t weather = ab_elf_u32(c, room + 0x1C) & WEATHER_MASK;
    ab_lines_push(&L, "background background.embg");
    ab_lines_push(&L, "collision snow.emcl");
    ab_lines_push(&L, ab_fmt(c, "weather 0x%x snow.emsn", weather));
    ab_lines_push(&L, "# Original AREA11 runtime owner008235F0, placement record7.");
    ab_lines_push(&L, "area11effect area11_effect.emef");
    ab_lines_write(&L, SA_SCENE);
}
