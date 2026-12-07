/* The SFX registry steps: sfx_registry / sfx_registry_final (tools/export_sfx_registry.py, the
 * port's one registry over every bound scope) and the per-area exporters
 * (tools/export_area{00,01,02,04,06,22,13}_sfx.py and the AREA13 lane's export_target behind
 * export_area{03x,13x,15,19,19x,19s1}_sfx.py), each on the disc path: the bank binding is the
 * disc rule (tools/sfx_disc_rule.py) with the refusals and provenance of
 * tools/sfx_disc_facts.json. Capture checks run in the Python only where recordings exist. */
#include "../ab.h"
#include "../ab_sfx.h"
#include <string.h>

/* ---- shared ---------------------------------------------------------------------------------------- */

typedef struct {
    int n;
    const char *name[64];
    ab_sfx_cont *cont[64];
} cont_cache;

/* the container named `name`, made once (two scopes naming one container must hold equal bytes:
   export_area00_sfx's sub-1 check) */
static ab_sfx_cont *cached(ab_ctx *c, cont_cache *cc, const char *name, ab_view data)
{
    for (int i = 0; i < cc->n; i++)
        if (!strcmp(cc->name[i], name)) {
            if (cc->cont[i]->data.n != data.n || memcmp(cc->cont[i]->data.p, data.p, data.n))
                ab_fail(c, "%s: two scopes name it with different bytes", name);
            return cc->cont[i];
        }
    if (cc->n == 64)
        ab_fail(c, "too many containers");
    cc->name[cc->n] = name;
    return cc->cont[cc->n++] = ab_sfx_cont_of(c, name, data);
}

static int *id_range(ab_ctx *c, int *n)
{
    int *ids = ab_alloc(c, sizeof(int) * 1000);
    *n = 0;
    for (int i = 0x3E8; i < 0x5DC; i++) ids[(*n)++] = i;
    for (int i = 0x7D0; i < 0x9C4; i++) ids[(*n)++] = i;
    return ids;
}

/* ---- the port registry (export_sfx_registry.export) -------------------------------------------------- */

static const int MID_SCOPES[][2] = {
    {0x16, 0}, {6, 0}, {0x0D, 0}, {0x0F, 0}, {0x0F, 1}, {3, 0}, {8, 0}, {8, 2}, {8, 3}, {7, 0}, {7, 2}, {7, 3},
    {3, 1}, {3, 2}, {4, 1}, {0, 2}, {0x0E, 0}, {0x11, 0}, {0x10, 0}, {0x10, 1}, {6, 1}, {1, 1}, {2, 2},
    {0x14, 0}, {0x15, 0}, {0x12, 0} };
#define NMID ((int)(sizeof MID_SCOPES / sizeof MID_SCOPES[0]))

typedef struct {
    int area, sub;
    int *ids;
    int n, cap;
} scene;

static scene *scene_get(ab_ctx *c, scene *v, int *n, int area, int sub)
{
    for (int i = 0; i < *n; i++)
        if (v[i].area == area && v[i].sub == sub)
            return &v[i];
    scene *s = &v[(*n)++];
    memset(s, 0, sizeof *s);
    s->area = area;
    s->sub = sub;
    s->cap = 64;
    s->ids = ab_alloc(c, sizeof(int) * (size_t)s->cap);
    return s;
}

static void scene_add(ab_ctx *c, scene *s, int id)
{
    for (int i = 0; i < s->n; i++)
        if (s->ids[i] == id)
            return;
    if (s->n == s->cap) {
        s->cap *= 2;
        s->ids = ab_realloc(c, s->ids, sizeof(int) * (size_t)s->cap);
    }
    s->ids[s->n++] = id;
}

/* gen_sfx_registry.office_door_pairs: the scene's placement table (placements.parse_table at the
   overlay arena 0x823500, 0x28-byte records, 0xFF ends it), its class-5 doors with a link, and
   each link's D_0024DB80 [front, back] pair (16 pairs) */
static void door_ids(ab_ctx *c, scene *s, const char *overlay, uint32_t table_vaddr)
{
    ab_view ov = ab_extract(c, ab_fmt(c, "OVERLAY/%s", overlay));
    const uint32_t ARENA = 0x823500, REC = 0x28;
    if (table_vaddr < ARENA || table_vaddr - ARENA >= ov.n)
        ab_fail(c, "placement table 0x%x outside %s", table_vaddr, overlay);
    int found = 0;
    for (uint32_t i = 0;; i++) {
        if (i == 512)
            ab_fail(c, "no sentinel within 512 records at 0x%x", table_vaddr);
        size_t o = table_vaddr - ARENA + (size_t)i * REC;
        if (o + REC > ov.n)
            ab_fail(c, "placement table at 0x%x ran off the end of %s", table_vaddr, overlay);
        unsigned sc = ab_rd_u16(ov.p + o), link = ab_rd_u16(ov.p + o + 10);
        if (sc == 0xFF)
            break;
        if ((sc & 0xFF) != 0x85 || link == 0xFFFF)
            continue;
        unsigned sel = (link >> 8) & 0xFF;
        if (sel >= 16)
            ab_fail(c, "door selector %u outside D_0024DB80", sel);
        int pair[2] = { ab_elf_u16(c, 0x24DB80 + 4 * sel), ab_elf_u16(c, 0x24DB80 + 4 * sel + 2) };
        for (int k = 0; k < 2; k++)
            if (pair[k]) {
                found = 1;
                scene_add(c, s, pair[k]);
            }
    }
    if (!found)
        ab_fail(c, "no door placements with links found in %s", overlay);
}

static int scope_rank(int area, int sub, int *mid)
{
    *mid = -1;
    if (area == 0x13 && (sub == 0 || sub == 1)) return 7;
    if (area >= 32 && area < 36 && sub == 0) return 6;
    for (int i = 0; i < NMID; i++)
        if (MID_SCOPES[i][0] == area && MID_SCOPES[i][1] == sub) { *mid = i; return 5; }
    if (area == 4 && sub == 0) return 4;
    if (area == 2 && (sub == 0 || sub == 1)) return 3;
    if (area == 0 && (sub == 0 || sub == 1)) return 2;
    if (area == 1 && sub == 0) return 1;
    return 0;
}

static int scene_cmp(const void *a, const void *b)
{
    const scene *x = a, *y = b;
    int mx, my, rx = scope_rank(x->area, x->sub, &mx), ry = scope_rank(y->area, y->sub, &my);
    if (rx != ry) return rx < ry ? -1 : 1;
    if (rx == 5) return (mx > my) - (mx < my);
    if (x->area != y->area) return x->area < y->area ? -1 : 1;
    return (x->sub > y->sub) - (x->sub < y->sub);
}

/* scene_ids(census): the presets (gen_sfx_registry.SCENES + their door ids), the arrival, AREA00 /
   AREA02 / AREA04 / MID / AREA19 coverage, the attachments, then the census */
static int scene_ids(ab_ctx *c, scene *v, int census)
{
    int n = 0, nr;
    int *range = id_range(c, &nr);
    ab_json *t = ab_data_json(c, "tools/sfx_registry_scenes.json");
    ab_json *sc = ab_j_get(t, "scenes");
    for (size_t i = 0; i < ab_j_len(sc); i++) {
        ab_json *s = ab_j_at(sc, i);
        int area, sub;
        if (sscanf(ab_j_as_str(ab_j_get(s, "area")), "%d.%d", &area, &sub) != 2)
            ab_fail(c, "bad scene area");
        scene *x = scene_get(c, v, &n, area, sub);
        x->n = 0;                                  /* scenes[(area, sub)] = ids */
        ab_json *ids = ab_j_get(s, "ids");
        for (size_t k = 0; k < ab_j_len(ids); k++) {
            if (x->n == x->cap) {
                x->cap *= 2;
                x->ids = ab_realloc(c, x->ids, sizeof(int) * (size_t)x->cap);
            }
            x->ids[x->n++] = (int)ab_j_as_int(ab_j_at(ids, k));
        }
        door_ids(c, x, ab_j_as_str(ab_j_get(s, "overlay")), (uint32_t)ab_j_as_int(ab_j_get(s, "table_vaddr")));
        if (area == 11 && sub == 0) {
            scene_add(c, x, 0x3EE);
            scene_add(c, x, 0x3EF);
        }
    }
    scene *a = scene_get(c, v, &n, 1, 0);
    scene_add(c, a, 0x44E);
    for (int i = 0; i < nr; i++) scene_add(c, a, range[i]);
    scene_add(c, a, 0x1AC);
    static const int COVER[][2] = { {0, 0}, {0, 1}, {2, 0}, {2, 1}, {4, 0} };
    for (int k = 0; k < 5; k++) {
        scene *x = scene_get(c, v, &n, COVER[k][0], COVER[k][1]);
        for (int i = 0; i < nr; i++) scene_add(c, x, range[i]);
    }
    for (int k = 0; k < NMID; k++) {
        scene *x = scene_get(c, v, &n, MID_SCOPES[k][0], MID_SCOPES[k][1]);
        for (int i = 0; i < nr; i++) scene_add(c, x, range[i]);
    }
    for (int sub = 0; sub < 2; sub++) {
        scene *x = scene_get(c, v, &n, 0x13, sub);
        for (int i = 0; i < nr; i++) scene_add(c, x, range[i]);
    }
    for (int k = 0; k < 4; k++) {
        scene *x = scene_get(c, v, &n, 32 + k, 0);
        x->n = 0;
        for (int id = 0x5DC; id < 0x5E2; id++) scene_add(c, x, id);
    }
    if (census) {
        int area, sub;
        sscanf(ab_j_as_str(ab_j_get(t, "first_level_area")), "%d.%d", &area, &sub);
        scene *x = scene_get(c, v, &n, area, sub);
        ab_json *ids = ab_j_get(t, "first_level_ids");
        for (size_t k = 0; k < ab_j_len(ids); k++)
            scene_add(c, x, (int)ab_j_as_int(ab_j_at(ids, k)));
    }
    return n;
}

/* a scope bound by the rule over the area's own container, named as the facts table names it */
static void rule_scope(ab_ctx *c, ab_sfx_scope *s, cont_cache *cc, const ab_sfx_cont *global, int area, int sub,
                       const char *name, const char *binding)
{
    ab_json *f = ab_sfx_facts_scope(c, area, sub);
    ab_sfx_block b;
    ab_sfx_block_read(c, area, sub, &b);
    if (!name)
        name = ab_j_as_str(ab_j_get(f, "container"));
    memset(s, 0, sizeof *s);
    s->area = area;
    s->sub = sub;
    s->binding = binding ? binding : ab_j_as_str(ab_j_get(f, "binding"));
    ab_sfx_rule_bind(c, s, global, cached(c, cc, name, b.data));
    ab_sfx_facts_refused(c, s);
}

static void registry(ab_ctx *c)
{
    cont_cache cc;
    memset(&cc, 0, sizeof cc);
    ab_sfx_cont *global = ab_sfx_extract_cont(c, AB_SFX_GLOBAL_CONTAINER);
    ab_sfx_cont *a11 = ab_sfx_extract_cont(c, "extract/chunk15/f00_id43.bin");
    ab_sfx_scope *S = ab_alloc(c, sizeof *S * 48);
    int ns = 0;
    /* (11, 0): both AREA11 captures' binding, the global type-1 rows and chunk15's type-2 rows */
    ab_sfx_scope *s = &S[ns++];
    s->area = 11;
    s->binding = "AREA11 captures (D_00281D50/D_0027C6C0)";
    for (int pass = 0; pass < 2; pass++) {
        const ab_sfx_cont *k = pass ? a11 : global;
        int want = pass ? 2 : 1;
        for (int row = 0; row < k->parsed.nbanks; row++)
            if ((int)k->parsed.banks[row].type == want) {
                ab_sfx_bank *bk = &s->groups[want][s->ngroup[want]++];
                bk->cont = k;
                bk->row = row;
                bk->hd = k->parsed.banks[row].hd;
                bk->body = k->parsed.banks[row].body_base;
            }
    }
    s->nrefused = 1;
    s->refused_g[0] = 3;
    s->refused_why[0] = "group 3 bank 0 = handle 3, header without SShd magic in AREA11";
    /* the arrival, the office slot (AREA02 sub 1's binding replaces the coverage match in place),
       AREA00, AREA02 sub 0, AREA04, the middle scopes, AREA19 */
    static const int ORDER[][2] = { {1, 0}, {2, 1}, {0, 0}, {0, 1}, {2, 0}, {4, 0} };
    for (int k = 0; k < 6; k++)
        rule_scope(c, &S[ns++], &cc, global, ORDER[k][0], ORDER[k][1], NULL, NULL);
    for (int k = 0; k < NMID; k++)
        rule_scope(c, &S[ns++], &cc, global, MID_SCOPES[k][0], MID_SCOPES[k][1], NULL, NULL);
    for (int sub = 0; sub < 2; sub++)
        rule_scope(c, &S[ns++], &cc, global, 0x13, sub, ab_fmt(c, "area19_sub%d_banks.bin", sub), NULL);
    /* the attachments: 001FEF70's modules 0x32..0x35, their one bank as group 3 */
    for (int i = 0; i < 4; i++) {
        const char *name = ab_fmt(c, "extract/chunk%d/f00_id86.bin", 50 + i);
        ab_sfx_cont *k = ab_sfx_extract_cont(c, name);
        if (k->parsed.nbanks != 1)
            ab_fail(c, "%s: not one bank", name);
        s = &S[ns++];
        memset(s, 0, sizeof *s);
        s->area = 32 + i;
        s->binding = ab_fmt(c, "module 0x%x, %s: 001FEF70", 0x32 + i, name);
        s->groups[3][0] = (ab_sfx_bank){ k, 0, k->parsed.banks[0].hd, k->parsed.banks[0].body_base };
        s->ngroup[3] = 1;
    }
    scene *v = ab_alloc(c, sizeof *v * 64), *p = ab_alloc(c, sizeof *p * 64);
    int nv = scene_ids(c, v, 1), np = scene_ids(c, p, 0);
    qsort(v, (size_t)nv, sizeof *v, scene_cmp);
    ab_sfx_scene *sc = ab_alloc(c, sizeof *sc * (size_t)nv), *pr = ab_alloc(c, sizeof *pr * (size_t)np);
    for (int i = 0; i < nv; i++) sc[i] = (ab_sfx_scene){ v[i].area, v[i].sub, v[i].ids, v[i].n };
    for (int i = 0; i < np; i++) pr[i] = (ab_sfx_scene){ p[i].area, p[i].sub, p[i].ids, p[i].n };
    ab_json *t = ab_data_json(c, "tools/sfx_registry_scenes.json");
    ab_json *cids = ab_j_get(t, "first_level_ids");
    int *census_ids = ab_alloc(c, sizeof(int) * (ab_j_len(cids) + 1));
    for (size_t k = 0; k < ab_j_len(cids); k++)
        census_ids[k] = (int)ab_j_as_int(ab_j_at(cids, k));
    ab_sfx_census cen = { 0, 0, census_ids, (int)ab_j_len(cids), pr, np };
    sscanf(ab_j_as_str(ab_j_get(t, "first_level_area")), "%d.%d", &cen.area, &cen.sub);
    ab_sfx_export(c, "sfx", S, ns, sc, nv, &cen, NULL, NULL);
}

void step_sfx_registry(ab_ctx *c) { registry(c); }

/* ---- the per-area exporters ------------------------------------------------------------------------- */

enum { F_A00, F_A01, F_A02, F_A04, F_A06, F_A22, F_A13 };

typedef struct {
    int fmt;
    int area, sub;
    const char *label;        /* AREA13 */
    const char *target;       /* export_target's name (area13) */
    const char *dir;          /* the registry folder */
} area_spec;

typedef struct {
    ab_sfx_block b;
    ab_sfx_cont *cont;
    ab_sfx_scope scope;
    ab_sfx_result res;
    int nids;
} area_run;

static void area_bind_export(ab_ctx *c, const area_spec *sp, ab_sfx_cont *global, const ab_sfx_cont *reuse,
                             area_run *r)
{
    ab_sfx_block_read(c, sp->area, sp->sub, &r->b);
    ab_sfx_block *b = &r->b;
    if (sp->fmt == F_A13) {
        /* export_area13_sfx.container_block / area_container */
        if (b->nested && b->top0c != 0)
            ab_fail(c, "%s: both the top and the nested descriptor carry a table entry 0", b->chunk);
        if (b->desc0c != 1)
            ab_fail(c, "%s +0x0C = %u: no IOP stream entry", b->chunk, b->desc0c);
        if (b->sec_size[0] > b->resident)
            ab_fail(c, "%s section 0: not before the resident region", b->chunk);
    } else if (sp->fmt == F_A22) {
        if (b->nested || b->sec_size[0] > b->resident)
            ab_fail(c, "%s: not the flat descriptor, or section 0 not before the resident region", b->chunk);
    } else if (sp->fmt == F_A02 || sp->fmt == F_A04 || sp->fmt == F_A06) {
        if (!b->nested)
            ab_fail(c, "%s: no nested descriptor", b->chunk);
    }
    const char *name;
    if (sp->fmt == F_A00 || sp->fmt == F_A01)
        name = ab_fmt(c, "extract/%s", b->files[0]);
    else
        name = ab_fmt(c, "%s_sub%d_banks.bin", sp->target ? sp->target : ab_fmt(c, "area%02d", sp->area), sp->sub);
    if (reuse) {
        if (reuse->data.n != b->data.n || memcmp(reuse->data.p, b->data.p, b->data.n))
            ab_fail(c, "sub %d: the area container differs from sub 0's", sp->sub);
        r->cont = (ab_sfx_cont *)reuse;
    } else
        r->cont = ab_sfx_cont_of(c, name, b->data);
    ab_sfx_scope *s = &r->scope;
    memset(s, 0, sizeof *s);
    s->area = sp->area;
    s->sub = sp->sub;
    if (sp->fmt == F_A00 || sp->fmt == F_A01 || sp->fmt == F_A22)
        s->binding = ab_fmt(c, "%s captures (D_00281D50/D_0027C6C0)", sp->label);
    else
        s->binding = ab_fmt(c, "%s sub %d captures (D_00281D50/D_0027C6C0)", sp->label, sp->sub);
    ab_sfx_rule_bind(c, s, global, r->cont);
    ab_sfx_facts_refused(c, s);
    int refused30 = 0;
    for (int i = 0; i < s->nrefused; i++)
        refused30 |= s->refused_g[i] == 3 && s->refused_i[i] == 0;
    if (!refused30)
        ab_fail(c, "group 3 slot 0 is not the refused header it is in the earlier areas");
    ab_sfx_scene scene = { sp->area, sp->sub, id_range(c, &r->nids), r->nids };
    ab_sfx_export(c, sp->dir, s, 1, &scene, 1, NULL, ab_fmt(c, "no first-level census for %s", sp->label), &r->res);
}

static ab_json *hexs(ab_ctx *c, uint32_t v) { return ab_j_str(c, ab_fmt(c, "0x%x", v)); }

static ab_json *banks_list(ab_ctx *c, const ab_container *p)
{
    ab_json *a = ab_j_arr(c);
    for (int r = 0; r < p->nbanks; r++) {
        ab_json *o = ab_j_obj(c);
        ab_j_set(o, "row", ab_j_int(c, r));
        ab_j_set(o, "hd", hexs(c, p->banks[r].hd));
        ab_j_set(o, "type", ab_j_int(c, p->banks[r].type));
        ab_j_set(o, "body", hexs(c, p->banks[r].body_base));
        ab_j_set(o, "body_bytes", ab_j_int(c, p->banks[r].body_size));
        ab_j_push(a, o);
    }
    return a;
}

/* {g.i: source#rowR} over the bound slots in (group, slot) order */
static ab_json *bindings_obj(ab_ctx *c, const ab_sfx_scope *s, int full)
{
    ab_json *o = ab_j_obj(c);
    for (int g = 0; g < AB_SFX_GROUPS; g++)
        for (int i = 0; i < s->ngroup[g]; i++) {
            const ab_sfx_bank *bk = &s->groups[g][i];
            const char *src = full ? bk->cont->name :
                              !strcmp(bk->cont->name, AB_SFX_GLOBAL_CONTAINER) ? "global" : "area";
            ab_j_set(o, ab_fmt(c, "%d.%d", g, i), ab_j_str(c, ab_fmt(c, "%s#row%d", src, bk->row)));
        }
    return o;
}

static ab_json *refused_obj(ab_ctx *c, const ab_sfx_scope *s)
{
    ab_json *o = ab_j_obj(c);
    for (int k = 0; k < s->nrefused; k++)
        ab_j_set(o, ab_fmt(c, "%d.%d", s->refused_g[k], s->refused_i[k]), ab_j_int(c, s->refused_handle[k]));
    return o;
}

static ab_json *refused_why_obj(ab_ctx *c, const ab_sfx_scope *s)
{
    int order[8];
    for (int k = 0; k < s->nrefused; k++) order[k] = k;
    for (int a = 1; a < s->nrefused; a++)           /* sorted(why.items()) */
        for (int b = a; b > 0; b--) {
            int x = order[b - 1], y = order[b];
            if (s->refused_g[x] > s->refused_g[y] || (s->refused_g[x] == s->refused_g[y] && s->refused_i[x] > s->refused_i[y])) {
                order[b - 1] = y;
                order[b] = x;
            }
        }
    ab_json *o = ab_j_obj(c);
    for (int k = 0; k < s->nrefused; k++) {
        int i = order[k];
        ab_j_set(o, ab_fmt(c, "%d.%d", s->refused_g[i], s->refused_i[i]), ab_j_str(c, s->refused_why[i]));
    }
    return o;
}

/* ids, states, unsupported_reasons, samples, registry_sha256 */
static void result_fields(ab_ctx *c, ab_json *o, const area_run *r)
{
    ab_j_set(o, "ids", ab_j_int(c, r->nids));
    ab_json *st = ab_j_obj(c);
    ab_j_set(st, "audible", ab_j_int(c, r->res.counts[1]));
    ab_j_set(st, "absent", ab_j_int(c, r->res.counts[2]));
    ab_j_set(st, "unsupported", ab_j_int(c, r->res.counts[3]));
    ab_j_set(o, "states", st);
    ab_json *re = ab_j_obj(c);
    for (int k = 0; k < r->res.nreasons; k++)
        ab_j_set(re, r->res.reason[k], ab_j_int(c, r->res.reason_n[k]));
    ab_j_set(o, "unsupported_reasons", re);
    ab_j_set(o, "samples", ab_j_int(c, r->res.nsamples));
    ab_j_set(o, "registry_sha256", ab_j_str(c, r->res.registry_sha256));
}

static void write_json(ab_ctx *c, const char *rel, const ab_json *v)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, v, 1, 0);
    ab_put_u8(&b, '\n');
    ab_write_buf(c, rel, &b);
}

/* the export_sub / export_target summary of one scope (formats A02 .. A13) */
static void export_one(ab_ctx *c, const area_spec *sp, ab_sfx_cont *global, const char *banks_file)
{
    area_run r;
    area_bind_export(c, sp, global, NULL, &r);
    ab_write(c, ab_fmt(c, "%s/%s", sp->dir, banks_file), r.b.data.p, r.b.data.n);
    ab_json *o = ab_j_obj(c);
    if (sp->fmt == F_A13)
        ab_j_set(o, "target", ab_j_str(c, sp->target));
    ab_j_set(o, "sub", ab_j_int(c, sp->sub));
    ab_j_set(o, "captures", ab_j_arr(c));
    ab_j_set(o, "container", ab_j_str(c, ab_fmt(c, "%s +0x0", r.b.chunk)));
    ab_json *names = ab_j_arr(c);
    for (int i = 0; i < r.b.nfiles; i++)
        if (r.b.file_off[i] < r.b.parsed.total) {
            const char *f = r.b.files[i];
            ab_j_push(names, ab_j_str(c, sp->fmt == F_A13 ? f : strchr(f, '/') + 1));
        }
    int sources = sp->fmt == F_A06 || sp->fmt == F_A22 || sp->fmt == F_A13;
    ab_j_set(o, sources ? "container_byte_sources" : "container_files", names);
    if (sp->fmt == F_A06 || sp->fmt == F_A13)
        ab_j_set(o, "container_byte_sources_note",
                 ab_j_str(c, "extracted files as byte sources; their names read the resident-relative "
                             "file list as block offsets and do not name what they hold"));
    ab_json *s0 = ab_j_arr(c);
    ab_j_push(s0, hexs(c, r.b.sec_off[0]));
    ab_j_push(s0, hexs(c, r.b.sec_size[0]));
    ab_j_set(o, "section0", s0);
    ab_j_set(o, "container_bytes", ab_j_int(c, (int64_t)r.b.data.n));
    ab_j_set(o, "container_sha256", ab_j_str(c, ab_sha256_hex(c, r.b.data.p, r.b.data.n)));
    ab_j_set(o, "banks", banks_list(c, &r.b.parsed));
    ab_j_set(o, "bindings", bindings_obj(c, &r.scope, 0));
    ab_j_set(o, "refused", refused_obj(c, &r.scope));
    if (sp->fmt != F_A02)
        ab_j_set(o, "refused_why", refused_why_obj(c, &r.scope));
    result_fields(c, o, &r);
    ab_j_set(o, "slots", ab_j_arr(c));
    ab_j_set(o, "not_verified", ab_j_str(c, sp->fmt == F_A13 ? "SPU residency of the samples (no SPU capture)" :
                                         ab_fmt(c, "SPU residency of the samples (no %s SPU capture)", sp->label)));
    write_json(c, ab_fmt(c, "%s/banks.json", sp->dir), o);
}

void step_area00_sfx(ab_ctx *c)
{
    ab_sfx_cont *global = ab_sfx_extract_cont(c, AB_SFX_GLOBAL_CONTAINER);
    ab_json *summary = ab_j_obj(c), *subs = ab_j_obj(c);
    ab_j_set(summary, "subs", subs);
    area_run r[2];
    for (int sub = 0; sub < 2; sub++) {
        area_spec sp = { F_A00, 0, sub, "AREA00", NULL, ab_fmt(c, "area00/sub%d/sfx", sub) };
        area_bind_export(c, &sp, global, sub ? r[0].cont : NULL, &r[sub]);
        ab_json *o = ab_j_obj(c);
        ab_j_set(o, "captures", ab_j_arr(c));
        ab_j_set(o, "bindings", bindings_obj(c, &r[sub].scope, 1));
        ab_j_set(o, "refused", refused_obj(c, &r[sub].scope));
        result_fields(c, o, &r[sub]);
        ab_j_set(o, "slots", ab_j_arr(c));
        ab_j_set(subs, ab_fmt(c, "%d", sub), o);
    }
    ab_write(c, "area00/sfx/area00_banks.bin", r[0].cont->data.p, r[0].cont->data.n);
    ab_j_set(summary, "container", ab_j_str(c, r[0].cont->name));
    ab_j_set(summary, "container_bytes", ab_j_int(c, (int64_t)r[0].cont->data.n));
    ab_j_set(summary, "container_sha256", ab_j_str(c, ab_sha256_hex(c, r[0].cont->data.p, r[0].cont->data.n)));
    ab_j_set(summary, "banks", banks_list(c, &r[0].cont->parsed));
    ab_j_set(summary, "not_verified", ab_j_str(c, "SPU residency of the samples (no AREA00 SPU capture)"));
    write_json(c, "area00/sfx/banks.json", summary);
}

void step_area01_sfx(ab_ctx *c)
{
    ab_sfx_cont *global = ab_sfx_extract_cont(c, AB_SFX_GLOBAL_CONTAINER);
    area_spec sp = { F_A01, 1, 0, "AREA01", NULL, "area01/sfx" };
    area_run r;
    area_bind_export(c, &sp, global, NULL, &r);
    ab_write(c, "area01/sfx/area01_banks.bin", r.cont->data.p, r.cont->data.n);
    ab_json *o = ab_j_obj(c);
    ab_j_set(o, "container", ab_j_str(c, r.cont->name));
    ab_j_set(o, "container_bytes", ab_j_int(c, (int64_t)r.cont->data.n));
    ab_j_set(o, "container_sha256", ab_j_str(c, ab_sha256_hex(c, r.cont->data.p, r.cont->data.n)));
    ab_j_set(o, "banks", banks_list(c, &r.cont->parsed));
    ab_j_set(o, "bindings", bindings_obj(c, &r.scope, 1));
    ab_j_set(o, "refused", refused_obj(c, &r.scope));
    result_fields(c, o, &r);
    ab_j_set(o, "captures", ab_j_arr(c));
    ab_j_set(o, "not_verified", ab_j_str(c, "SPU residency of the samples (no AREA01 SPU capture)"));
    write_json(c, "area01/sfx/banks.json", o);
}

static void nested_subs(ab_ctx *c, int fmt, int area, int nsub)
{
    ab_sfx_cont *global = ab_sfx_extract_cont(c, AB_SFX_GLOBAL_CONTAINER);
    for (int sub = 0; sub < nsub; sub++) {
        area_spec sp = { fmt, area, sub, ab_fmt(c, "AREA%02d", area), NULL, ab_fmt(c, "area%02d/sub%d/sfx", area, sub) };
        export_one(c, &sp, global, ab_fmt(c, "area%02d_banks.bin", area));
    }
}

void step_area02_sfx(ab_ctx *c) { nested_subs(c, F_A02, 2, 2); }
void step_area04_sfx(ab_ctx *c) { nested_subs(c, F_A04, 4, 1); }
void step_area06_sfx(ab_ctx *c) { nested_subs(c, F_A06, 6, 1); }

void step_area22_sfx(ab_ctx *c)
{
    area_spec sp = { F_A22, 0x16, 0, "AREA22", NULL, "area22/sub0/sfx" };
    export_one(c, &sp, ab_sfx_extract_cont(c, AB_SFX_GLOBAL_CONTAINER), "area22_banks.bin");
}

/* export_area13_sfx.export_target(name, out): the target's scope, its registry and banks.json
   under dir, the container as <name>_banks.bin */
static void target(ab_ctx *c, const char *name, int area, int sub, const char *dir)
{
    area_spec sp = { F_A13, area, sub, ab_fmt(c, "AREA%02d", area), name, dir };
    export_one(c, &sp, ab_sfx_extract_cont(c, AB_SFX_GLOBAL_CONTAINER), ab_fmt(c, "%s_banks.bin", name));
}

/* export_area13_sfx.export_target for the area "assets" steps (src/assetbuild/ab_assets_tables.c) */
void ab_sfx_a13_target(ab_ctx *c, const char *name, int area, int sub, const char *dir)
{
    target(c, name, area, sub, dir);
}

void step_area13_sfx(ab_ctx *c)
{
    target(c, "area13", 13, 0, "area13/sub0/sfx");
    target(c, "area19", 19, 0, "area13/area19/sub0/sfx");
}

void step_area19_sfx(ab_ctx *c) { target(c, "area19", 19, 0, "area19/sub0/sfx"); }

/* The scratch-tree exporters (export_area03x_sfx / 13x / 15 / 19x / 19s1): the Python writes the
   sound files under the port's build/<tree>/assets/tree/ for the matching _split step, which places
   or compares them. Natively the _split step runs them into its memory folder (ab_sfx_tree; "mem:X"
   stands for build/X) and the _sfx steps write nothing. */
void ab_sfx_tree(ab_ctx *c, const char *tree)
{
    if (!strcmp(tree, "area03x")) {
        target(c, "area03", 3, 1, "mem:area03x/assets/tree/03_1/sub1/sfx");
        target(c, "area03", 3, 2, "mem:area03x/assets/tree/03_2/sub2/sfx");
        target(c, "area04", 4, 1, "mem:area03x/assets/tree/04_1/sub1/sfx");
    } else if (!strcmp(tree, "area13x"))
        target(c, "area13", 13, 0, "mem:area13x/assets/tree/sub0/sfx");
    else if (!strcmp(tree, "area15")) {
        target(c, "area15", 15, 0, "mem:area15/assets/tree/part0/sub0/sfx");
        target(c, "area15", 15, 1, "mem:area15/assets/tree/part1/sub1/sfx");
    } else if (!strcmp(tree, "area19x"))
        target(c, "area19", 19, 0, "mem:area19x/assets/tree/sub0/sfx");
    else if (!strcmp(tree, "area19s1"))
        target(c, "area19", 19, 1, "mem:area19s1/assets/tree/sub1/sfx");
    else
        ab_fail(c, "no sound tree %s", tree);
}

void step_area03x_sfx(ab_ctx *c) { (void)c; }
void step_area13x_sfx(ab_ctx *c) { (void)c; }
void step_area15_sfx(ab_ctx *c) { (void)c; }
void step_area19x_sfx(ab_ctx *c) { (void)c; }
void step_area19s1_sfx(ab_ctx *c) { (void)c; }
