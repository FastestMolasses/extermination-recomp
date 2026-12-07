/* AREA11's original prop models and their scene.txt lines:
 *   area11_props (tools/export_area11_props.py): the panel 04, elevator 0F, indicator 10, key item
 *     0B, fan 13 and canopy 11 of the per-area model table (chunk15 f05 + f06 at 0x5000) and the
 *     library's child 75, each with exact weld keys and the authored normals; the grate / elevator
 *     lines, the retired consoles' lines and the indicator block rewritten in place; and the panel's
 *     collision cell (export_panel_cell = step_area11_panel_collision).
 *   pickup_lights (tools/export_pickup_lights.py): the 00219550 owner's body (library model 72, its
 *     three rest nodes) and its child light (model 73, unlit, flags 1), and the light block.
 *   door_original (tools/export_door_original.py): the door model (table entry 0x14 across f05 / f06
 *     / f07), the four raw clips of bank 39 and the placement descriptor.
 * Texels come from the first level's GS memory rebuilt from the disc; every texture must read only
 * blocks a disc upload writes. The receipts under build/ (the GS freeze blob, the door's report)
 * are not written; the door's optional RAM check needs a capture. */
#include "../ab.h"
#include "../ab_anim.h"
#include "../ab_audio.h"
#include "../ab_gsworld.h"
#include "../ab_model.h"
#include "../ab_tex.h"
#include "../ab_text.h"
#include "scene_area11.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---- shared pieces ---- */

static ab_view area11_overlay(ab_ctx *c)
{
    ab_view o = ab_extract(c, "OVERLAY/AREA11.BIN");
    if (o.n != 0x7800 || memcmp(o.p, "MWo3", 4))
        ab_fail(c, "Expected original SCUS-97112 AREA11 overlay");
    if (ab_u32(c, o, 8) != SA_ARENA)
        ab_fail(c, "Unexpected original overlay arena");
    return o;
}

static ab_view concat(ab_ctx *c, const char *const *names, int n)
{
    size_t total = 0;
    for (int i = 0; i < n; i++)
        total += ab_extract(c, names[i]).n;
    uint8_t *p = ab_alloc(c, total + 1);
    size_t at = 0;
    for (int i = 0; i < n; i++) {
        ab_view v = ab_extract(c, names[i]);
        memcpy(p + at, v.p, v.n);
        at += v.n;
    }
    return (ab_view){p, total};
}

/* export_props.table_entry_offset (001C6120) */
static size_t table_entry_offset(ab_ctx *c, ab_view d, size_t table, uint32_t id)
{
    uint32_t count = ab_u32(c, d, table);
    if (!(count > 0 && count <= 0x100))
        ab_fail(c, "model table at %#zx: bad count %#x (wrong file/offset?)", table, count);
    if (id >= count)
        ab_fail(c, "model id %#x >= table count %#x", id, count);
    uint32_t rel = ab_u32(c, d, table + 4 + 4 * (size_t)id);
    if (rel == 0xFFFFFFFFu)
        ab_fail(c, "model id %#x is absent from the table", id);
    return table + (rel & ~3u);
}

/* export_disc_textures_gs.require_resident */
static void require_resident(ab_ctx *c, const ab_residency *res, const ab_mesh *m, const char *label)
{
    for (int i = 0; i < m->ntex; i++) {
        uint64_t key = m->texes[i].key;
        if (m->texes[i].psm != AB_PSMT8 && m->texes[i].psm != AB_PSMT4)
            ab_fail(c, "%s: TEX0 %#018llx is not PSMT8 / PSMT4", label, (unsigned long long)key);
        size_t n;
        ab_tex_resident(c, res, key, AB_TEXF_T4_ELSE, &n);
    }
}

/* write_emdl(path, sections, [], parents, [frame], fps, build_texture_blob(...), flags): one frame
   of `bones` column-major matrices, one clip covering it */
static void write_model(ab_ctx *c, const char *rel, const ab_mesh *m, const int32_t *parents, int bones,
                        const float *pal, float fps, const uint8_t *lm, uint32_t flags)
{
    ab_mtexel *ent = ab_alloc(c, sizeof(ab_mtexel) * ((size_t)m->ntex + 1));
    ab_buf blob;
    ab_buf_init(&blob, c);
    ab_mesh_texels_lvl(c, m, lm, ent, &blob);
    ab_emdl_clip_t clip = {0, 0, 1, fps};
    ab_buf out;
    ab_buf_init(&out, c);
    ab_emdl_write(c, &out, m, parents, bones, bones, pal, 1, fps, &clip, 1, ent, &blob, flags);
    ab_write_buf(c, rel, &out);
}

static void identity_pal(float *pal, int bones)
{
    memset(pal, 0, sizeof(float) * 16 * (size_t)bones);
    for (int b = 0; b < bones; b++)
        for (int k = 0; k < 4; k++)
            pal[b * 16 + 5 * k] = 1.0f;
}

/* `tok` in line.split() (ASCII whitespace) */
static int has_token(const char *s, const char *tok)
{
    size_t tl = strlen(tok);
    for (const char *q = s; *q;) {
        while (*q && strchr(" \t\n\r\v\f\x1c\x1d\x1e\x1f", *q))
            q++;
        const char *t = q;
        while (*q && !strchr(" \t\n\r\v\f\x1c\x1d\x1e\x1f", *q))
            q++;
        if ((size_t)(q - t) == tl && tl && !strncmp(t, tok, tl))
            return 1;
    }
    return 0;
}

/* line.split() */
static int split(ab_ctx *c, const char *s, char ***out)
{
    int n = 0, cap = 16;
    char **v = ab_alloc(c, sizeof(char *) * (size_t)cap);
    for (const char *q = s; *q;) {
        while (*q && strchr(" \t\n\r\v\f\x1c\x1d\x1e\x1f", *q))
            q++;
        const char *t = q;
        while (*q && !strchr(" \t\n\r\v\f\x1c\x1d\x1e\x1f", *q))
            q++;
        if (q == t)
            break;
        if (n == cap) {
            cap *= 2;
            v = ab_realloc(c, v, sizeof(char *) * (size_t)cap);
        }
        char *w = ab_alloc(c, (size_t)(q - t) + 1);
        memcpy(w, t, (size_t)(q - t));
        v[n++] = w;
    }
    *out = v;
    return n;
}

static long index_of(const ab_lines *L, const char *s)
{
    for (size_t i = 0; i < L->n; i++)
        if (!strcmp(L->l[i], s))
            return (long)i;
    return -1;
}

static int count_of(const ab_lines *L, const char *s)
{
    int k = 0;
    for (size_t i = 0; i < L->n; i++)
        k += !strcmp(L->l[i], s);
    return k;
}

/* lines[a:b] = rep */
static void splice(ab_lines *L, size_t a, size_t b, const char *const *rep, int nrep)
{
    ab_lines out;
    ab_lines_init(&out, L->c);
    for (size_t i = 0; i < a; i++)
        ab_lines_push(&out, L->l[i]);
    for (int i = 0; i < nrep; i++)
        ab_lines_push(&out, rep[i]);
    for (size_t i = b; i < L->n; i++)
        ab_lines_push(&out, L->l[i]);
    *L = out;
}

/* ---- area11_props ---- */

/* export_area11_props.original_placement */
static void original_placement(ab_ctx *c, ab_view ov, int index, uint32_t behavior, unsigned model, float pos[3],
                               float *yaw)
{
    size_t at = 0x82A3C0 - SA_ARENA + (size_t)index * 40;
    const uint8_t *r = ab_sub(c, ov, at, 40).p;
    float rot[3];
    for (int k = 0; k < 3; k++) {
        pos[k] = ab_rd_f32(r + 12 + 4 * k);
        rot[k] = ab_rd_f32(r + 24 + 4 * k);
    }
    if (ab_rd_u32(r + 36) != behavior || ab_rd_u16(r + 4) != model || rot[0] != 0 || rot[2] != 0)
        ab_fail(c, "Unexpected original prop placement");
    *yaw = rot[1];
}

typedef int (*line_pred)(const char *);
static int is_grate(const char *l) { return ab_starts(l, "grate "); }
static int is_internal(const char *l)
{
    return ab_starts(l, "pickup ") && has_token(l, "props/area_internal_terminal.emdl");
}
static int is_battery(const char *l)
{
    return ab_starts(l, "pickup ") && has_token(l, "props/area_battery_terminal.emdl");
}
static int is_battery_examine(const char *l) { return ab_starts(l, "examine ") && has_token(l, "battery_terminal"); }
static int is_elevator(const char *l) { return ab_starts(l, "elevator "); }

/* export_area11_props.replace_block */
static void replace_block(ab_ctx *c, ab_lines *L, const char *begin_prefix, line_pred directive,
                          const char *const *rep, int nrep)
{
    long end = -1;
    int ends = 0;
    for (size_t i = 0; i < L->n; i++)
        if (directive(L->l[i])) {
            if (!ends)
                end = (long)i;
            ends++;
        }
    if (!ends)
        return;
    if (ends != 1)
        ab_fail(c, "Ambiguous old prop binding");
    long start = end;
    for (long i = 0; i < end; i++)
        if (ab_starts(L->l[i], begin_prefix))
            start = i;
    for (;;) {
        if (start <= 0)
            break;
        int comment = 0;
        for (int k = 0; k < nrep; k++)
            if (rep[k][0] == '#' && !strcmp(L->l[start - 1], rep[k]))
                comment = 1;
        if (!comment)
            break;
        start--;
    }
    splice(L, (size_t)start, (size_t)end + 1, rep, nrep);
}

static void props_manifest(ab_ctx *c, const float ppos[3], float pyaw, const float epos[3], float eyaw)
{
    if (!ab_out_exists(c, SA_SCENE))
        return;   /* the Python prints a note: export_scene_manifest writes the lines */
    ab_lines L;
    ab_lines_read(&L, c, SA_SCENE);
    const char *grate[3] = {
        "# Original switch00159210, per-area model04, placement record18.",
        "# Legacy manifest verb: static panel, without a guessed gate hull/slide.",
        ab_fmt(c, "grate props/area_item_04.emdl %.9g %.9g %.9g %.9g", (double)ppos[0], (double)ppos[1],
               (double)ppos[2], (double)pyaw)};
    replace_block(c, &L, "# Record 18 is the GATED GRATE", is_grate, grate, 3);
    replace_block(c, &L, "# INTERNAL ELEVATOR-CONTROL", is_internal, NULL, 0);
    static const char *const battery[2] = {"# Record8 is the ordinary Roger actor8237E0 / resource47.",
                                           "# Its former static battery-console binding was a misidentification."};
    replace_block(c, &L, "# OUTSIDE BATTERY TERMINAL \xe2\x80\x94", is_battery, battery, 2);
    static const char *const roger[1] = {"# Roger's original dialogue/actor behavior is not a battery-insert console."};
    replace_block(c, &L, "# OUTSIDE BATTERY TERMINAL examine", is_battery_examine, roger, 1);
    const char *elevator[3] = {
        "# Elevator owner827B10: original per-area model0F, placement19.",
        "# Script helper828050 moves this actor and the player by +/-40 units.",
        ab_fmt(c, "elevator props/area_elevator.emdl %.9g %.9g %.9g %.9g", (double)epos[0], (double)epos[1],
               (double)epos[2], (double)eyaw)};
    replace_block(c, &L, "# --- elevator (AREA11 opening", is_elevator, elevator, 3);
    size_t at = L.n;
    long first = index_of(&L, SA_INDICATOR_BEGIN), last = index_of(&L, SA_INDICATOR_END);
    if (first >= 0 || last >= 0) {
        if (count_of(&L, SA_INDICATOR_BEGIN) != 1 || count_of(&L, SA_INDICATOR_END) != 1)
            ab_fail(c, "Invalid indicator block");
        if (first > last)
            ab_fail(c, "Reversed indicator block");
        splice(&L, (size_t)first, (size_t)last + 1, NULL, 0);
        at = (size_t)first;
    }
    splice(&L, at, at, sa_indicator_block, 4);
    ab_lines_write(&L, SA_SCENE);
}

void step_area11_panel_collision(ab_ctx *c);

void step_area11_props(ab_ctx *c)
{
    ab_view ov = area11_overlay(c);
    float ppos[3], pyaw, epos[3], eyaw, rpos[3], ryaw;
    original_placement(c, ov, 18, 0x159210, 4, ppos, &pyaw);
    original_placement(c, ov, 19, 0x827B10, 15, epos, &eyaw);
    original_placement(c, ov, 8, 0x8237E0, 0x47, rpos, &ryaw);   /* ordinary Roger */
    static const char *const pair[2] = {"chunk15/f05_id97.bin", "chunk15/f06_id98.bin"};
    ab_view area = concat(c, pair, 2);
    ab_view library = ab_extract(c, "chunk27/f01_id37.bin");
    ab_gsimg world = ab_fl_world(c, 11, 0, 0, 0);
    ab_residency res;
    ab_residency_init(c, &res, &world);
    static const struct { int lib; uint32_t table, model; const char *name; } models[7] = {
        {0, 0x5000, 4, "area_item_04.emdl"},   {0, 0x5000, 15, "area_elevator.emdl"},
        {0, 0x5000, 16, "area_indicator_10.emdl"}, {0, 0x5000, 0x0B, "area_item_0b.emdl"},
        {0, 0x5000, 0x13, "area_item_13.emdl"}, {0, 0x5000, 0x11, "area_parachute.emdl"},
        {1, 0, 0x75, "item_75.emdl"}};
    for (int i = 0; i < 7; i++) {
        ab_view d = models[i].lib ? library : area;
        size_t off = table_entry_offset(c, d, models[i].table, models[i].model);
        ab_mesh m;
        ab_mesh_nodes_exact(c, &m, d, off);
        for (int v = 0; v < m.nv; v++)
            if (m.bone[v])
                ab_fail(c, "Unexpected articulated prop geometry");
        if (!m.nv)
            ab_fail(c, "Original prop has no triangles");
        require_resident(c, &res, &m, models[i].name);
        static const int32_t parents[1] = {-1};
        float pal[16];
        identity_pal(pal, 1);
        write_model(c, ab_fmt(c, "scene_snow/props/%s", models[i].name), &m, parents, 1, pal, 30.0f, world.lm, 0);
    }
    props_manifest(c, ppos, pyaw, epos, eyaw);
    step_area11_panel_collision(c);
}

/* ---- pickup_lights ---- */

/* export_pickup_lights.write_bindings */
static void light_bindings(ab_ctx *c, const sa_light *rec, int n, const char *model, const double color[4])
{
    if (!ab_out_exists(c, SA_SCENE))
        return;   /* the Python prints a note: export_scene_manifest writes the block */
    ab_lines L;
    ab_lines_read(&L, c, SA_SCENE);
    long at = -1;
    if (index_of(&L, SA_LIGHT_BEGIN) >= 0 || index_of(&L, SA_LIGHT_END) >= 0) {
        if (count_of(&L, SA_LIGHT_BEGIN) != 1 || count_of(&L, SA_LIGHT_END) != 1)
            ab_fail(c, "Invalid generated light block");
        long start = index_of(&L, SA_LIGHT_BEGIN), end = index_of(&L, SA_LIGHT_END);
        if (end < start)
            ab_fail(c, "Reversed generated light block");
        splice(&L, (size_t)start, (size_t)end + 1, NULL, 0);
        at = start;
    }
    for (int r = 0; r < n; r++) {
        int matches = 0;
        char **match = NULL;
        for (size_t i = 0; i < L.n; i++) {
            if (!ab_starts(L.l[i], "pickup "))
                continue;
            char **tok;
            int nt = split(c, L.l[i], &tok);
            if (nt < 7)
                ab_fail(c, "pickup line without a uid field: %s", L.l[i]);
            const char *u = tok[6];
            const char *digits = (u[0] == '-' || u[0] == '+') ? u + 1 : u;
            if (digits[0] == '0' && digits[1] >= '0' && digits[1] <= '9')
                ab_fail(c, "invalid literal for int() with base 0: '%s'", u);
            char *endp;
            long v = strtol(u, &endp, 0);
            if (*endp || endp == u)
                ab_fail(c, "invalid literal for int() with base 0: '%s'", u);
            if (v == (long)rec[r].uid) {
                matches++;
                match = tok;
            }
        }
        if (matches != 1)
            ab_fail(c, "Missing native pickup owner %#x", rec[r].uid);
        double want[4] = {rec[r].pos[0], rec[r].pos[1], rec[r].pos[2], rec[r].yaw};
        for (int k = 0; k < 4; k++) {
            char *endp;
            double v = strtod(match[2 + k], &endp);
            if (*endp)
                ab_fail(c, "could not convert string to float: '%s'", match[2 + k]);
            if (fabs(v - want[k]) > 0.0001)
                ab_fail(c, "Native pickup transform differs from original record");
        }
    }
    ab_lines block;
    ab_lines_init(&block, c);
    sa_light_block(&block, rec, n, model, color);
    size_t i = at < 0 ? L.n : (size_t)at;
    splice(&L, i, i, (const char *const *)block.l, (int)block.n);
    ab_lines_write(&L, SA_SCENE);
}

void step_pickup_lights(ab_ctx *c)
{
    ab_view ov = area11_overlay(c);
    sa_light rec[64];
    int nrec = sa_pickup_light_records(c, ov, rec, 64);
    double color[4];
    int model_id = sa_pickup_light_binding(c, color);
    ab_view library = ab_extract(c, "chunk27/f01_id37.bin");
    ab_gsimg world = ab_fl_world(c, 11, 0, 0, 0);
    ab_residency res;
    ab_residency_init(c, &res, &world);

    /* owner_rest_mesh: model 72's node-local vertices and its rest palette */
    size_t off72 = table_entry_offset(c, library, 0, 0x72);
    uint32_t nodes = ab_u32(c, library, off72 + 8);
    size_t tbl = off72 + ab_u32(c, library, off72 + 0xC);
    if (nodes != 3)
        ab_fail(c, "Unverified pickup body skeleton");
    int32_t parents[3];
    double world34[3][3][4];
    for (uint32_t b = 0; b < 3; b++) {
        size_t e = tbl + 0x50 * (size_t)b;
        parents[b] = (int16_t)ab_u16(c, library, e + 4);
        double r[4][4];
        for (int row = 0; row < 4; row++)
            for (int col = 0; col < 4; col++)
                r[row][col] = ab_f32(c, library, e + 0x10 + 16 * (size_t)row + 4 * (size_t)col);
        double local[3][4];
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 4; j++)
                local[i][j] = r[j][i];
        if (b == 0 ? parents[b] != -1 : parents[b] != (int32_t)b - 1)
            ab_fail(c, "Unverified pickup body skeleton");
        if (parents[b] < 0) {
            memcpy(world34[b], local, sizeof local);
        } else {
            /* export_level.mat34_mul(worlds[parent], local) */
            const double (*a)[4] = world34[parents[b]];
            for (int i = 0; i < 3; i++)
                for (int j = 0; j < 4; j++)
                    world34[b][i][j] = a[i][0] * local[0][j] + a[i][1] * local[1][j] + a[i][2] * local[2][j] +
                                       (j == 3 ? a[i][3] : 0.0);
        }
    }
    float pal[3 * 16];
    for (int b = 0; b < 3; b++)
        for (int col = 0; col < 4; col++) {
            for (int row = 0; row < 3; row++)
                pal[b * 16 + col * 4 + row] = (float)world34[b][row][col];
            pal[b * 16 + col * 4 + 3] = col == 3 ? 1.0f : 0.0f;
        }
    ab_mesh body;
    ab_mesh_nodes_exact(c, &body, library, off72);
    for (int v = 0; v < body.nv; v++)
        if (body.bone[v] != 1 && body.bone[v] != 2)
            ab_fail(c, "Unverified pickup geometry node");
    if (!body.nv)
        ab_fail(c, "Pickup owner has no original geometry");
    require_resident(c, &res, &body, "pickup body 0x72");
    write_model(c, "scene_snow/props/item_72.emdl", &body, parents, 3, pal, 30.0f, world.lm, 0);

    /* the child light: build_blob_mesh over model 73 (every slot 0), normals (1, 1, 1) */
    size_t off = table_entry_offset(c, library, 0, (uint32_t)model_id);
    ab_mesh light;
    ab_mesh_nodes(c, &light, library, off);
    for (int v = 0; v < light.nv; v++)
        if (light.bone[v])
            ab_fail(c, "Unexpected articulated pickup light");
    for (int v = 0; v < light.nv; v++)
        light.nrm[3 * v] = light.nrm[3 * v + 1] = light.nrm[3 * v + 2] = 1.0;
    require_resident(c, &res, &light, "pickup light 0x73");
    if (light.ntex != 1 || light.texes[0].tw != 4 || light.texes[0].th != 4)
        ab_fail(c, "Original pickup light texture was not resolved");
    static const int32_t root[1] = {-1};
    float ident[16];
    identity_pal(ident, 1);
    char *relative = ab_fmt(c, "props/item_%02x.emdl", model_id);
    write_model(c, ab_fmt(c, "scene_snow/%s", relative), &light, root, 1, ident, 30.0f, world.lm, 1);
    light_bindings(c, rec, nrec, relative, color);
}

/* ---- door_original ---- */

void step_door_original(ab_ctx *c)
{
    ab_view ov = ab_extract(c, "OVERLAY/AREA11.BIN");
    ab_view bank = ab_extract(c, "chunk27/f02_id39.bin");
    static const char *const files[3] = {"chunk15/f05_id97.bin", "chunk15/f06_id98.bin", "chunk15/f07_id52.bin"};
    ab_view area = concat(c, files, 3);
    const uint8_t *record = ab_sub(c, ov, 0x82A3C0 - SA_ARENA, 40).p;
    if (ab_rd_u32(record + 36) != 0x1BC350)
        ab_fail(c, "the AREA11 door record's behaviour differs");
    unsigned flags = ab_rd_u16(record), subtype = record[2], selector = record[3];
    unsigned model_id = ab_rd_u16(record + 4), door_id = ab_rd_u16(record + 6), link = ab_rd_u16(record + 10);
    if (flags != 0x85 || subtype != 3 || selector != 0 || model_id != 0x14 || door_id != 0 || link != 0x400)
        ab_fail(c, "the AREA11 door record differs");
    size_t offset = table_entry_offset(c, area, 0x5000, model_id);
    uint32_t node_table = ab_u32(c, area, offset + 12);
    if (ab_u32(c, area, offset + 8) != 2)
        ab_fail(c, "the AREA11 door model is not two nodes");
    size_t size = (size_t)node_table + 2 * 0x50;
    if (offset + size > area.n)
        ab_fail(c, "the AREA11 door model runs past the table files");
    ab_mesh m;
    ab_mesh_nodes_exact(c, &m, area, offset);
    int seen[2] = {0, 0};
    for (int v = 0; v < m.nv; v++) {
        if (m.bone[v] > 1)
            ab_fail(c, "the AREA11 door model uses node %u", m.bone[v]);
        seen[m.bone[v]] = 1;
    }
    if (!seen[0] || !seen[1])
        ab_fail(c, "the AREA11 door model does not use both nodes");
    ab_gsimg world = ab_fl_world(c, 11, 0, 0, 0);
    ab_residency res;
    ab_residency_init(c, &res, &world);
    require_resident(c, &res, &m, "the AREA11 door");
    static const int32_t parents[2] = {-1, 0};
    float pal[32];
    identity_pal(pal, 2);
    write_model(c, "scene_snow/door_original/model.emdl", &m, parents, 2, pal, 60.0f, world.lm, 0);

    ab_buf p;
    ab_buf_init(&p, c);
    ab_put(&p, "EMPC", 4);
    ab_put_u32(&p, 1);
    ab_put_u32(&p, 2);
    ab_put_u32(&p, 4);
    ab_put_i32(&p, -1);
    ab_put_i32(&p, 0);
    static const int lengths[4] = {150, 200, 150, 200};
    for (int clip = 0; clip < 4; clip++) {
        size_t header = ab_u32(c, bank, 4 + 4 * (size_t)clip) & ~3u;
        if (ab_u16(c, bank, header) != 2 || ab_u16(c, bank, header + 2) != lengths[clip] ||
            (int16_t)ab_u16(c, bank, header + 4) != -2 || (int16_t)ab_u16(c, bank, header + 6) != 0)
            ab_fail(c, "door clip %d: unexpected header", clip);
        if (ab_u32(c, bank, header + 20) != 0)
            ab_fail(c, "door clip %d carries events", clip);
        ab_oclip o;
        ab_oclip_open(c, &o, bank, header);
        if (o.bones != 2 || o.parents[0] != -1 || o.parents[1] != 0)
            ab_fail(c, "door clip %d: hierarchy differs", clip);
        ab_put_u16(&p, (unsigned)clip);
        ab_put_u16(&p, (unsigned)lengths[clip]);
        ab_put_i16(&p, -2);
        ab_put_u16(&p, 0);
        ab_oclip_tracks(c, &p, &o, 0, (uint32_t)clip);
    }
    ab_write_buf(c, "scene_snow/door_original/channels.empc", &p);

    const uint8_t *descriptor = ab_elf_va(c, 0x2755F0, 8);
    if (ab_rd_f32(descriptor) != 10.0f || ab_rd_f32(descriptor + 4) != 8.0f)
        ab_fail(c, "the door descriptor D_002755F0 differs");
    uint32_t row = ab_elf_u32(c, 0x24E140 + 11 * 4) + (door_id & 0x7F) * 4;
    const uint8_t *destination = ab_elf_va(c, row, 4);
    const uint8_t *sounds = ab_elf_va(c, 0x24DB80 + ((link >> 8) & 255) * 4, 4);
    ab_buf md;
    ab_buf_init(&md, c);
    ab_put(&md, "EMDO", 4);
    ab_put_u32(&md, 1);
    ab_put_u32(&md, 0x82A3C0);
    ab_put_u32(&md, 0x1BC350);
    ab_put_u32(&md, model_id);
    ab_put_u32(&md, link);
    ab_put_u32(&md, door_id);
    ab_put_u32(&md, 0x39);
    ab_put(&md, record + 12, 24);
    ab_put(&md, descriptor, 8);
    ab_put(&md, destination, 4);
    ab_put(&md, sounds, 4);
    ab_write_buf(c, "scene_snow/door_original/source.emdo", &md);
}
