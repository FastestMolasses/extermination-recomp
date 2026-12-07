/* The per-area table steps (tools/export_area*_tables.py; ab_tables.h), over the shared table
 * machinery (ab_assets.h, ab_assets_tables.h):
 *   area01_tables                 export_area01_tables.py (the machinery the others reuse)
 *   area00_tables, area02_tables, area04_tables, area06_tables, area22_tables
 *                                 their own exporters over that machinery
 *   area13_tables, area19_tables  export_area13_tables.export_target (AREA13 and AREA19 sub 0;
 *                                 ab_a13_tables, which the area "assets" steps call too)
 *   area03x_tables, area13x_tables, area15_tables, area19x_tables, area19s1_tables
 *                                 export_target with the pins their export_area*_common.install()
 *                                 sets; scratch trees only (ab_tables_tree)
 *
 * The disc path only: the Python compares every table with the recorded captures where they exist;
 * a player's machine has none, so the RAM checks are skipped and the reports list no captures, as
 * the disc-only Python writes them (EM_DISC_ONLY=1). The load image is the DiscCapture of the
 * target's profile (ab_level.h). The chains each overlay's committed C starts (the Python re-reads
 * the C's func_001BA1A0 arguments and stops when they differ) are pinned here as the Python pins
 * them: the decomp's sources are not on a player's machine. */
#include "../ab.h"
#include "../ab_area.h"
#include "../ab_assets.h"
#include "../ab_assets_tables.h"
#include "../ab_level.h"
#include "../ab_levels.h"
#include "../ab_restab.h"
#include "../ab_tables.h"
#include "../ab_texsrc.h"
#include "spawn.h"
#include <string.h>

#define D_0024D7C0 0x24D7C0u
#define D_0024D820 0x24D820u

static ab_json *hx(ab_ctx *c, uint32_t v) { return ab_a13_hex(c, v); }
static char *sha(ab_ctx *c, const void *p, size_t n) { return ab_sha256_hex(c, p, n); }
static const char *subkey(ab_ctx *c, int sub) { return ab_fmt(c, "%d", sub); }

/* the roster of (area, sub): its EMRO written to rel */
static void roster(ab_ctx *c, ab_view ov, int area, int sub, ab_a13_roster *r, ab_buf *emro, const char *rel)
{
    ab_a13_walk_roster(c, ov, area, sub, r);
    ab_a13_encode_roster(c, ov, area, sub, r, emro);
    ab_write_buf(c, rel, emro);
}

/* the scripts export of [lo, hi) and its EMSC at rel */
static ab_json *scripts_export(ab_ctx *c, ab_view ov, uint32_t lo, uint32_t hi, const uint32_t *entries, int n,
                               int distinct, const char *rel)
{
    ab_buf b;
    ab_json *j = ab_a13_scripts(c, ov, lo, hi, entries, n, distinct, &b);
    ab_write_buf(c, rel, &b);
    return j;
}

/* the overlay data export of [lo, hi) (0, 0: the module's data window): window, run_time_words, sha256;
   its EMSC at rel */
static ab_json *overlay_data_export(ab_ctx *c, ab_view ov, uint32_t lo, uint32_t hi, const char *rel)
{
    if (!lo)
        ab_a13_data_window(ov, &lo, &hi);
    ab_buf b;
    const char *osha;
    ab_json *j = ab_a13_overlay_data(c, ov, lo, hi, &b, &osha);
    ab_write_buf(c, rel, &b);
    ab_j_set(j, "sha256", ab_j_str(c, osha));
    return j;
}

/* the door rows' EMSP at rel */
static void doors_write(ab_ctx *c, ab_a13_doors_t *d, const char *rel)
{
    ab_buf b;
    ab_a13_doors_emsp(c, d, &b);
    ab_write_buf(c, rel, &b);
}

static ab_json *ram_source(ab_ctx *c, const ab_level *lv)
{
    return ab_j_str(c, ab_fmt(c, "disc (%s): the RAM checks were skipped", ab_area_capture_name(c, lv)));
}

/* ---- the overlay pins (`nested` is not read by these exporters) ------------------------------- */

static const ab_a13_target AREA00 = {"area00", 0, 0, 0x9F80, 1,
                                     "86fb5d594ca8963d13404933cfd7bd2fbe2268b2468a83aa399fd2c1558b8784", 0};  /* sha256 */
static const ab_a13_target AREA01 = {"area01", 1, 0, 0x9800, 2, NULL, 0};
static const ab_a13_target AREA02 = {"area02", 2, 0, 0x5D80, 3,
                                     "10740d88df2a328c7e966a94525e9ddc1dbbb35f4d6b08aa46e629dbf6587f93", 0};  /* sha256 */
static const ab_a13_target AREA03 = {"area03", 3, 0, 0x5C00, 4,
                                     "ea5cba26e5ea53bd0809177fb04d0ea549fa02c2bb01d86108a1ab1ce02ca361", 0};  /* sha256 */
static const ab_a13_target AREA04 = {"area04", 4, 0, 0x9400, 5,
                                     "49cd7be912804c00bf11241ee3cf020690677fac2451d990fb30687b5d15f771", 0};  /* sha256 */
static const ab_a13_target AREA06 = {"area06", 6, 0, 0x5A00, 6,
                                     "eb5bd82c38ad27084dd67bd8ed5b9f42830b6f13d57c1d1fe04f73097dadc997", 0};  /* sha256 */
static const ab_a13_target AREA13 = {"area13", 0x0D, 0, 0xAD80, 10,
                                     "c2b7e7ecdf8764db8cb2aec01a2846791e1466c99acf5be6bc0095ec9db197e9", 0};  /* sha256 */
static const ab_a13_target AREA15 = {"area15", 0x0F, 0, 0x6A00, 0x0C,
                                     "99426fad965d75fd542d3d2266759f6479cba87eedc3f96e6c433453bd00e83b", 0};  /* sha256 */
static const ab_a13_target AREA19 = {"area19", 0x13, 0, 0xC380, 0x10,
                                     "75a2a056049a853a2ba675f9922b36d80f0bbb6de03a6d7c47b1958c20c175e9", 0};  /* sha256 */
static const ab_a13_target AREA22 = {"area22", 0x16, 0, 0x900, 0x13,
                                     "d78f9681364dac52408795feb67db6f13ee160ad5a31def04b938fbacf273038", 0};  /* sha256 */

#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* ---- area01_tables ---------------------------------------------------------------------------- */

static const uint32_t A01_SCRIPTS[] = {0x829860, 0x8298E0, 0x829E60, 0x829FA0, 0x82A660, 0x82A7B0, 0x82AA90,
                                       0x82AC10, 0x82AD10, 0x82AD90, 0x82B0D0, 0x82B4D0, 0x82B590, 0x82BAD0};

void step_area01_tables(ab_ctx *c)
{
    const int AREA = 1, SUB = 0;
    ab_view ov = ab_a13_overlay(c, &AREA01);
    ab_level lv;
    ab_level_open(c, &lv, "01", SUB);
    ab_json *rep = ab_j_obj(c);

    ab_a13_roster r;
    ab_buf ro;
    roster(c, ov, AREA, SUB, &r, &ro, "area01/roster.emro");
    if (r.paddr != 0x82BD50)
        ab_fail(c, "placement table %#x, not 0x82bd50", r.paddr);
    ab_j_set(rep, "roster", ab_a13_roster_json(c, -1, &r, &ro));

    ab_buf sp;
    ab_a13_spawn_blob(c, &sp);
    uint32_t table = ab_a13_u32(c, ov, D_0024D650 + 4 * (uint32_t)AREA);
    uint32_t entries = ab_a13_u32(c, ov, table + 4 * (uint32_t)SUB);
    if (entries != 0x24B1A0)
        ab_fail(c, "area 1 sub 0 spawn entries at %#x, not 0x24b1a0", entries);
    uint32_t nxt = ab_a13_u32(c, ov, table + 4 * (uint32_t)(SUB + 1));
    uint32_t count = nxt > entries ? (nxt - entries) / 0x30 : 10;
    ab_a13_spawn_carries(c, &sp, ab_a13_read(c, ov, entries, 0x30 * count), entries, 0x30 * count, "area 1 sub 0");
    ab_write_buf(c, "area01/spawn_table.emsp", &sp);
    ab_json *spj = ab_j_obj(c);
    ab_j_set(spj, "table", hx(c, table));
    ab_j_set(spj, "entries", hx(c, entries));
    ab_j_set(spj, "records", ab_j_int(c, count));
    ab_j_set(spj, "captures", ab_j_arr(c));
    ab_j_set(spj, "equals_assets_spawn", ab_j_bool(c, ab_a13_equals_assets_spawn(c, &sp)));
    ab_j_set(spj, "sha256", ab_j_str(c, sha(c, sp.p, sp.n)));
    ab_j_set(rep, "spawn", spj);

    ab_a13_doors_t d;
    ab_a13_doors(c, ov, AREA, &r, &d);
    doors_write(c, &d, "area01/door_destinations.emsp");
    ab_j_set(rep, "doors", ab_a13_doors_json(c, &d, d.used));

    ab_j_set(rep, "scripts", scripts_export(c, ov, 0x829860, 0x82BD50, A01_SCRIPTS, N(A01_SCRIPTS), -1,
                                            "area01/area01_scripts/scripts.emsc"));
    ab_j_set(rep, "overlay_data", overlay_data_export(c, ov, 0x828A00, 0x82CD00, "area01/overlay_data.emsc"));

    ab_view abank = ab_message_bank_extent(c, ab_extract(c, "chunk05/f00_id41.bin"), 0);
    ab_j_set(rep, "messages", ab_a13_messages(c, AREA, abank, "extract/chunk05/f00_id41.bin",
                                              "area01/message_data.emmd", NULL));
    ab_a13_wm w;
    ab_a13_world_models(c, &lv, 0, 0, "area01", &w);
    ab_j_set(rep, "world_models", ab_a13_wm_report(c, &w, 0));
    ab_j_set(rep, "captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ram_source(c, &lv));
    ab_area_write_json(c, "area01/tables.json", rep);
}

/* ---- area00_tables ---------------------------------------------------------------------------- */

static const uint32_t A00_SCRIPTS[] = {0x8284E0, 0x8286E0, 0x828D60, 0x8294E0, 0x8299A0, 0x8299E0, 0x829BE0,
                                       0x82A0E0, 0x82A540, 0x82A720, 0x82ABC0, 0x82B080, 0x82B790, 0x82B990};
static const uint32_t A00_DOORS[] = {0x1BC350, 0x1BB860, 0x823580, 0x825170};

void step_area00_tables(ab_ctx *c)
{
    const int AREA = 0;
    const uint32_t PLACEMENTS = 0x82BB50;
    ab_view ov = ab_a13_overlay(c, &AREA00);
    ab_json *rep = ab_j_obj(c), *ro = ab_j_obj(c);
    ab_a13_roster r[2];
    for (int sub = 0; sub < 2; sub++) {
        ab_buf emro;
        roster(c, ov, AREA, sub, &r[sub], &emro, ab_fmt(c, "area00/sub%d/roster.emro", sub));
        ab_a13_roster_pins(c, &r[sub], ab_fmt(c, "sub %d", sub), PLACEMENTS, NULL, 0);
        ab_j_set(ro, subkey(c, sub), ab_a13_roster_json(c, sub, &r[sub], &emro));
    }
    ab_j_set(rep, "roster", ro);

    ab_buf sp;
    ab_a13_spawn_blob(c, &sp);
    uint32_t table = ab_a13_u32(c, ov, D_0024D650 + 4 * (uint32_t)AREA);
    ab_json *subs = ab_j_obj(c);
    for (int sub = 0; sub < 2; sub++) {
        uint32_t entries = ab_a13_u32(c, ov, table + 4 * (uint32_t)sub);
        uint32_t nxt = ab_a13_u32(c, ov, table + 4 * (uint32_t)(sub + 1));
        if (nxt < entries)
            ab_fail(c, "area 0 sub %d spawn rows run backwards", sub);
        uint32_t count = (nxt - entries) / 0x30;
        ab_a13_spawn_carries(c, &sp, ab_a13_read(c, ov, entries, 0x30 * count), entries, 0x30 * count,
                             ab_fmt(c, "area 0 sub %d", sub));
        ab_j_set(subs, subkey(c, sub), ab_j_set(ab_j_set(ab_j_obj(c), "entries", hx(c, entries)), "records",
                                                ab_j_int(c, count)));
    }
    ab_write_buf(c, "area00/spawn_table.emsp", &sp);
    ab_json *spj = ab_j_obj(c);
    ab_j_set(spj, "table", hx(c, table));
    ab_j_set(spj, "subs", subs);
    ab_j_set(spj, "captures", ab_j_arr(c));
    ab_j_set(spj, "equals_assets_spawn", ab_j_bool(c, ab_a13_equals_assets_spawn(c, &sp)));
    ab_j_set(spj, "sha256", ab_j_str(c, sha(c, sp.p, sp.n)));
    ab_j_set(rep, "spawn", spj);

    /* export_area00_tables.export_doors: the windows plus 0019C6F0's boot root word D_0024D7C0[0] */
    ab_a13_doors_t d;
    ab_a13_doors(c, ov, AREA, &r[0], &d);
    uint32_t olo, ohi;
    ab_a13_data_window(ov, &olo, &ohi);
    const uint8_t *pointer = ab_a13_read(c, ov, D_0024D7C0, 4);
    uint32_t lookup = ab_rd_u32(pointer), table_size = 4 * 2;
    if (!(olo <= lookup && lookup <= ohi - table_size))
        ab_fail(c, "AREA00 placement lookup %#x is outside loader data", lookup);
    for (uint32_t sub = 0; sub < 2; sub++)
        if (ab_a13_u32(c, ov, lookup + 4 * sub) != PLACEMENTS)
            ab_fail(c, "sub %u: placement lookup does not name %#x", sub, PLACEMENTS);
    ab_a13_doors_window(&d, D_0024D7C0, 4, pointer);
    doors_write(c, &d, "area00/door_destinations.emsp");
    ab_json *dj = ab_a13_doors_json(c, &d, ab_a13_doors_used(c, &r[0], &d, A00_DOORS, N(A00_DOORS)));
    ab_json *pl = ab_j_obj(c);
    ab_j_set(pl, "root", hx(c, D_0024D7C0));
    ab_j_set(pl, "root_bytes", ab_j_int(c, 4));
    ab_j_set(pl, "table", hx(c, lookup));
    ab_j_set(pl, "checked_loader_bytes", ab_j_int(c, table_size));
    ab_j_set(pl, "subs", ab_j_push(ab_j_push(ab_j_arr(c), ab_j_int(c, 0)), ab_j_int(c, 1)));
    ab_j_set(pl, "source", ab_j_str(c, "boot root; pointed table remains in loader overlay data"));
    ab_j_set(dj, "placement_lookup", pl);
    ab_j_set(rep, "doors", dj);

    /* the scripts window: the lowest chain entry up to the placement table D_0024D7C0[0][0] */
    uint32_t slo = 0xFFFFFFFFu;
    for (int i = 0; i < N(A00_SCRIPTS); i++)
        if (A00_SCRIPTS[i] < slo)
            slo = A00_SCRIPTS[i];
    uint32_t shi = ab_a13_u32(c, ov, ab_a13_u32(c, ov, D_0024D7C0 + 4 * (uint32_t)AREA));
    ab_j_set(rep, "scripts", scripts_export(c, ov, slo, shi, A00_SCRIPTS, N(A00_SCRIPTS), -1,
                                            "area00/area00_scripts/scripts.emsc"));
    ab_j_set(rep, "overlay_data", overlay_data_export(c, ov, 0, 0, "area00/overlay_data.emsc"));

    ab_view abank = ab_message_bank_extent(c, ab_extract(c, "chunk04/f00_id41.bin"), 0);
    ab_j_set(rep, "messages", ab_a13_messages(c, AREA, abank, "extract/chunk04/f00_id41.bin",
                                              "area00/message_data.emmd", NULL));
    ab_level lv;
    ab_level_open(c, &lv, "00", 0);
    ab_a13_wm w;
    ab_a13_world_models(c, &lv, 0, 0, "area00", &w);
    ab_j_set(rep, "world_models", ab_a13_wm_report(c, &w, 0));
    ab_j_set(rep, "captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ram_source(c, &lv));
    ab_area_write_json(c, "area00/tables.json", rep);
}

/* ---- area02_tables ---------------------------------------------------------------------------- */

static const uint32_t A02_SCRIPTS[] = {0x826780, 0x826980, 0x8269C0, 0x826A00, 0x826A40, 0x826A80, 0x826AC0,
                                       0x826B40, 0x826F40, 0x827670, 0x828C50, 0x828E10};
static const uint32_t A02_DOORS[] = {0x1BC350, 0x1BB860};

void step_area02_tables(ab_ctx *c)
{
    const int AREA = 2;
    static const uint32_t PLACEMENTS[2] = {0x827830, 0x828170};
    ab_view ov = ab_a13_overlay(c, &AREA02);
    ab_json *rep = ab_j_obj(c), *ro = ab_j_obj(c), *msg = ab_j_obj(c), *wmj = ab_j_obj(c);
    ab_j_set(rep, "roster", ro);
    ab_j_set(rep, "messages", msg);
    ab_j_set(rep, "world_models", wmj);
    ab_a13_roster r[2];
    ab_level lv;
    for (int sub = 0; sub < 2; sub++) {
        ab_buf emro;
        roster(c, ov, AREA, sub, &r[sub], &emro, ab_fmt(c, "area02/sub%d/roster.emro", sub));
        ab_a13_roster_pins(c, &r[sub], ab_fmt(c, "sub %d", sub), PLACEMENTS[sub], NULL, 0);
        ab_j_set(ro, subkey(c, sub), ab_a13_roster_json(c, sub, &r[sub], &emro));
        ab_level_open(c, &lv, "02", sub);
        if (ab_level_u32(&lv, 0x28A594u) == 0) {
            /* the disc load sets no area message bank for this sub (D_0028A594 = 0): no message file */
            ab_j_set(msg, subkey(c, sub), ab_j_set(ab_j_obj(c), "area_bank", ab_j_set(ab_j_obj(c), "refused",
                     ab_j_str(c, "the disc load leaves D_0028A594 = 0: no area message bank in this sub"))));
        } else {
            ab_j_set(msg, subkey(c, sub),
                     ab_a13_messages_resident(c, &lv, AREA, ab_fmt(c, "area02/sub%d/message_data.emmd", sub), NULL));
        }
        ab_a13_wm w;
        ab_a13_world_models(c, &lv, 0, 0, ab_fmt(c, "area02/sub%d", sub), &w);
        ab_j_set(wmj, subkey(c, sub), ab_a13_wm_report(c, &w, 1));
    }

    ab_buf sp;
    ab_a13_spawn_blob(c, &sp);
    uint32_t table = ab_a13_u32(c, ov, D_0024D650 + 4 * (uint32_t)AREA);
    ab_json *subs = ab_j_obj(c);
    for (int sub = 0; sub < 2; sub++) {
        uint32_t entries = ab_a13_u32(c, ov, table + 4 * (uint32_t)sub);
        uint32_t nxt = ab_a13_u32(c, ov, table + 4 * (uint32_t)(sub + 1));
        if (nxt < entries)
            ab_fail(c, "area 2 sub %d spawn rows run backwards", sub);
        uint32_t count = (nxt - entries) / 0x30;
        ab_a13_spawn_carries(c, &sp, ab_a13_read(c, ov, entries, 0x30 * count), entries, 0x30 * count,
                             ab_fmt(c, "area 2 sub %d", sub));
        ab_j_set(subs, subkey(c, sub), ab_j_set(ab_j_set(ab_j_obj(c), "entries", hx(c, entries)), "records",
                                                ab_j_int(c, count)));
    }
    ab_write_buf(c, "area02/spawn_table.emsp", &sp);
    ab_json *spj = ab_j_obj(c);
    ab_j_set(spj, "table", hx(c, table));
    ab_j_set(spj, "subs", subs);
    ab_j_set(spj, "captures", ab_j_arr(c));
    ab_j_set(spj, "equals_assets_spawn", ab_j_bool(c, ab_a13_equals_assets_spawn(c, &sp)));
    ab_j_set(spj, "sha256", ab_j_str(c, sha(c, sp.p, sp.n)));
    ab_j_set(rep, "spawn", spj);

    ab_a13_doors_t d;
    ab_a13_doors(c, ov, AREA, &r[0], &d);
    ab_json *used = ab_j_obj(c);
    for (int sub = 0; sub < 2; sub++)
        ab_j_set(used, subkey(c, sub), ab_a13_doors_used(c, &r[sub], &d, A02_DOORS, N(A02_DOORS)));
    doors_write(c, &d, "area02/door_destinations.emsp");
    ab_j_set(rep, "doors", ab_a13_doors_json(c, &d, used));

    uint32_t slo, shi;
    ab_a13_scripts_window(c, ov, A02_SCRIPTS, N(A02_SCRIPTS), &slo, &shi);
    ab_j_set(rep, "scripts", scripts_export(c, ov, slo, shi, A02_SCRIPTS, N(A02_SCRIPTS), -1,
                                            "area02/area02_scripts/scripts.emsc"));
    ab_json *od = overlay_data_export(c, ov, 0, 0, "area02/overlay_data.emsc");
    ab_j_set(od, "car_x", ab_j_obj(c));
    ab_j_set(rep, "overlay_data", od);
    ab_j_set(rep, "captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ram_source(c, &lv));   /* the last sub's image, as the Python's loop leaves it */
    ab_area_write_json(c, "area02/tables.json", rep);
}

/* ---- area04_tables and area06_tables ---------------------------------------------------------- */

typedef struct {
    int area;
    const char *profile, *dir;
    const ab_a13_target *pin;
    uint32_t placements;
    const uint32_t (*groups)[2];
    int ngroups;
    const uint32_t *scripts;
    int nscripts;
    uint32_t spawn_entries, spawn_count, door_row;
    const uint32_t *doors;
    int ndoors;
    int relocation_checks, record_words_1c;
} tsingle;

/* export_area04_tables / export_area06_tables: one sub (0), per-sub files under sub0/ */
static void single_sub(ab_ctx *c, const tsingle *t)
{
    const int sub = 0;
    ab_view ov = ab_a13_overlay(c, t->pin);
    ab_json *rep = ab_j_obj(c), *ro = ab_j_obj(c), *msg = ab_j_obj(c), *wmj = ab_j_obj(c);
    ab_j_set(rep, "roster", ro);
    ab_j_set(rep, "messages", msg);
    ab_j_set(rep, "world_models", wmj);
    ab_a13_roster r;
    ab_buf emro;
    roster(c, ov, t->area, sub, &r, &emro, ab_fmt(c, "%s/sub0/roster.emro", t->dir));
    ab_a13_roster_pins(c, &r, "sub 0", t->placements, t->groups, t->ngroups);
    ab_j_set(ro, "0", ab_a13_roster_json(c, sub, &r, &emro));
    ab_level lv;
    ab_level_open(c, &lv, t->profile, sub);
    uint32_t bank, where[256];
    int has[256];
    ab_json *m = ab_a13_messages_resident(c, &lv, t->area, ab_fmt(c, "%s/sub0/message_data.emmd", t->dir), &bank);
    if (t->relocation_checks) {
        ab_lv_relocations_json(c, &lv, strcmp(lv.builder, "flat") != 0, where, has);
        if (!has[0x41] || where[0x41] != bank)
            ab_fail(c, "*D_0028A594 = %#x is not the relocated id 0x41", bank);
    }
    ab_j_set(msg, "0", m);
    ab_a13_wm w;
    ab_a13_world_models(c, &lv, 0, 0, ab_fmt(c, "%s/sub0", t->dir), &w);
    if (t->relocation_checks && (!has[0x43] || where[0x43] != w.table))
        ab_fail(c, "*D_0028A59C = %#x is not the relocated id 0x43", w.table);
    ab_j_set(wmj, "0", ab_a13_wm_report(c, &w, 1));

    ab_buf sp;
    ab_a13_spawn_blob(c, &sp);
    uint32_t table = ab_a13_u32(c, ov, D_0024D650 + 4 * (uint32_t)t->area);
    uint32_t entries = ab_a13_u32(c, ov, table), nxt = ab_a13_u32(c, ov, table + 4);
    uint32_t count = nxt > entries ? (nxt - entries) / 0x30 : 0;
    if (entries != t->spawn_entries || count != t->spawn_count)
        ab_fail(c, "area %d sub-0 spawn rows %#x x%u, not the pinned ones", t->area, entries, count);
    const uint8_t *blob = ab_a13_read(c, ov, entries, 0x30 * count);
    ab_a13_spawn_carries(c, &sp, blob, entries, 0x30 * count, ab_fmt(c, "area %d sub 0", t->area));
    ab_write_buf(c, ab_fmt(c, "%s/spawn_table.emsp", t->dir), &sp);
    ab_json *spj = ab_j_obj(c);
    ab_j_set(spj, "table", hx(c, table));
    ab_j_set(spj, "sub0", ab_j_set(ab_j_set(ab_j_obj(c), "entries", hx(c, entries)), "records", ab_j_int(c, count)));
    ab_j_set(spj, "sub1_entries", hx(c, nxt));
    if (t->record_words_1c)
        ab_j_set(spj, "record_words_1c", ab_a13_record_words(c, blob, count));
    ab_j_set(spj, "captures", ab_j_arr(c));
    ab_j_set(spj, "equals_assets_spawn", ab_j_bool(c, ab_a13_equals_assets_spawn(c, &sp)));
    ab_j_set(spj, "sha256", ab_j_str(c, sha(c, sp.p, sp.n)));
    ab_j_set(rep, "spawn", spj);

    ab_a13_doors_t d;
    ab_a13_doors(c, ov, t->area, &r, &d);
    if (d.row != t->door_row)
        ab_fail(c, "door row %#x, not %#x", d.row, t->door_row);
    doors_write(c, &d, ab_fmt(c, "%s/door_destinations.emsp", t->dir));
    ab_j_set(rep, "doors", ab_a13_doors_json(c, &d, ab_j_set(ab_j_obj(c), "0", ab_a13_doors_used(c, &r, &d, t->doors,
                                                                                                  t->ndoors))));

    uint32_t slo, shi;
    int distinct = ab_a13_scripts_window(c, ov, t->scripts, t->nscripts, &slo, &shi);
    ab_j_set(rep, "scripts", scripts_export(c, ov, slo, shi, t->scripts, t->nscripts, distinct,
                                            ab_fmt(c, "%s/%s_scripts/scripts.emsc", t->dir, t->dir)));
    ab_j_set(rep, "overlay_data", overlay_data_export(c, ov, 0, 0, ab_fmt(c, "%s/overlay_data.emsc", t->dir)));
    ab_j_set(rep, "captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ram_source(c, &lv));
    ab_area_write_json(c, ab_fmt(c, "%s/tables.json", t->dir), rep);
}

static const uint32_t A04_GROUPS[][2] = {{0x826930, 26}, {0x8268D0, 1}, {0x826600, 8}};
static const uint32_t A04_SCRIPTS[] = {0x8272A0, 0x8275A0, 0x8278D0, 0x827D10, 0x827D90, 0x8280D0, 0x828450,
                                       0x8286D0, 0x828BE0, 0x829020, 0x8293A0, 0x829570, 0x829930, 0x829CF0,
                                       0x82BD60, 0x82C060, 0x82C120, 0x82C1F0, 0x82C3B0, 0x82C650};
static const uint32_t A04_DOORS[] = {0x1BC350, 0x1BB860, 0x823700};

void step_area04_tables(ab_ctx *c)
{
    const tsingle t = {4, "04", "area04", &AREA04, 0x82A130, A04_GROUPS, N(A04_GROUPS), A04_SCRIPTS, N(A04_SCRIPTS),
                       0x24BBF0, 13, 0x24E000, A04_DOORS, N(A04_DOORS), 0, 0};
    single_sub(c, &t);
}

static const uint32_t A06_GROUPS[][2] = {{0x826000, 33}};
static const uint32_t A06_SCRIPTS[] = {0x826D40, 0x827040, 0x827180, 0x8276C0};
static const uint32_t A06_DOORS[] = {0x1BC350, 0x1BB860};

void step_area06_tables(ab_ctx *c)
{
    const tsingle t = {6, "06", "area06", &AREA06, 0x827AC0, A06_GROUPS, N(A06_GROUPS), A06_SCRIPTS, N(A06_SCRIPTS),
                       0x24C0D0, 4, 0x24E028, A06_DOORS, N(A06_DOORS), 1, 1};
    single_sub(c, &t);
}

/* ---- area22_tables ---------------------------------------------------------------------------- */

void step_area22_tables(ab_ctx *c)
{
    const int AREA = 0x16;
    static const uint32_t GROUPS[][2] = {{0x8236B0, 19}};
    ab_view ov = ab_a13_overlay(c, &AREA22);
    ab_json *rep = ab_j_obj(c);
    ab_a13_roster r;
    ab_buf emro;
    roster(c, ov, AREA, 0, &r, &emro, "area22/sub0/roster.emro");
    ab_a13_roster_pins(c, &r, "AREA22", 0x823A20, GROUPS, N(GROUPS));
    ab_json *ro = ab_a13_roster_json(c, -1, &r, &emro);
    /* the nest group D_0024D820[0x16][nest base] (s16 D_0024A850[0x16], 0 read as 1), not in the EMRO */
    int base = (int16_t)ab_rd_u16(ab_a13_read(c, ov, 0x24A850 + 2 * (uint32_t)AREA, 2));
    if (!base)
        base = 1;
    uint32_t g = ab_a13_u32(c, ov, ab_a13_u32(c, ov, D_0024D820 + 4 * (uint32_t)AREA) + 4 * (uint32_t)base), n = 0;
    while ((int16_t)ab_rd_u16(ab_a13_read(c, ov, g + 0x2C * n, 2)) != -1)
        if (++n > 0x10000)
            ab_fail(c, "unterminated nest group");
    if (g != 0x823600 || n != 3)
        ab_fail(c, "nest group %#x x%u, not (0x823600, 3)", g, n);
    ab_json *ng = ab_j_obj(c);
    ab_j_set(ng, "address", hx(c, g));
    ab_j_set(ng, "records", ab_j_int(c, n));
    ab_j_set(ng, "nest_base", ab_j_int(c, base));
    ab_j_set(ng, "in_emro", ab_j_bool(c, 0));
    ab_j_set(ng, "note", ab_j_str(c, "not on 001B6910's list; its bytes are in overlay_data.emsc"));
    ab_j_set(ro, "nest_group", ng);
    ab_j_set(rep, "roster", ro);

    ab_level lv;
    ab_level_open(c, &lv, "22", 0);
    /* export_area22_tables.message_blob: no area table (D_00264DD0[0x17] = 0) */
    ab_j_set(rep, "messages", ab_a13_messages_global(c, AREA, "area22/sub0/message_data.emmd", ab_j_obj(c)));
    ab_a13_wm w;
    ab_a13_world_models(c, &lv, 0, 0, "area22/sub0", &w);
    ab_j_set(rep, "world_models", ab_a13_wm_report(c, &w, 1));

    ab_buf sp;
    ab_a13_spawn_blob(c, &sp);
    uint32_t table, entries, count;
    ab_a13_spawn_rows(c, ov, AREA, 0, &table, &entries, &count);
    if (ab_a13_u32(c, ov, table + 4))
        ab_fail(c, "area 0x16 names a second room pointer");
    if (entries != 0x24D4E0 || count != 6)
        ab_fail(c, "area 0x16 spawn rows %#x x%u, not (0x24d4e0, 6)", entries, count);
    const uint8_t *blob = ab_a13_read(c, ov, entries, 0x30 * count);
    ab_a13_spawn_carries(c, &sp, blob, entries, 0x30 * count, "area 0x16");
    ab_write_buf(c, "area22/spawn_table.emsp", &sp);
    ab_json *spj = ab_j_obj(c);
    ab_j_set(spj, "table", hx(c, table));
    ab_j_set(spj, "entries", hx(c, entries));
    ab_j_set(spj, "records", ab_j_int(c, count));
    ab_j_set(spj, "captures", ab_j_arr(c));
    ab_j_set(spj, "record_1c_words", ab_a13_record_words(c, blob, count));
    ab_j_set(spj, "equals_assets_spawn", ab_j_bool(c, ab_a13_equals_assets_spawn(c, &sp)));
    ab_j_set(spj, "sha256", ab_j_str(c, sha(c, sp.p, sp.n)));
    ab_j_set(rep, "spawn", spj);

    ab_a13_doors_t d;
    ab_a13_doors(c, ov, AREA, &r, &d);
    if (d.row != 0x24E130)
        ab_fail(c, "door row %#x, not 0x24e130", d.row);
    doors_write(c, &d, "area22/door_destinations.emsp");
    ab_j_set(rep, "doors", ab_a13_doors_json(c, &d, ab_a13_doors_used(c, &r, &d, A02_DOORS, N(A02_DOORS))));
    ab_j_set(rep, "scripts", ab_j_set(ab_j_set(ab_j_obj(c), "chains", ab_j_obj(c)), "note", ab_j_str(c,
             "the committed AREA22 overlay C calls func_001BA1A0 nowhere; no scripts window")));
    ab_j_set(rep, "overlay_data", overlay_data_export(c, ov, 0, 0, "area22/overlay_data.emsc"));
    ab_j_set(rep, "captures", ab_j_arr(c));
    ab_j_set(rep, "ram_source", ram_source(c, &lv));
    /* the capture folders that end in another area: a player's machine has none */
    ab_j_set(rep, "excluded_captures", ab_j_arr(c));
    ab_area_write_json(c, "area22/tables.json", rep);
}

/* ---- export_area13_tables.export_target (ab_a13_tables) with export_area13_tables' pins -------- */

typedef struct {
    ab_a13_target t;            /* name, area, sub and overlay */
    const char *profile;        /* the DiscCapture's pinned cursor */
    uint32_t placements;
    const uint32_t (*groups)[2];
    int ngroups;
    const uint32_t *scripts;
    int nscripts;
    uint32_t spawn_entries, spawn_count, door_row;
    const uint32_t (*writers)[3];
    int nwriters;
    const uint32_t *doors;
    int ndoors;
} ttarget;

static const uint32_t DOORS13[] = {0x1BC350, 0x1BB860, 0x1BD9F0, 0x1BD560, 0x823580};
static const uint32_t DOORS15[] = {0x1BC350, 0x1BB860, 0x1BD9F0, 0x1BD560};

/* side: the folder of the side files and tables.json; sub: the sub's files */
static void export_target(ab_ctx *c, const ttarget *t, const char *side, const char *sub, ab_level *lv)
{
    ab_level_open(c, lv, t->profile, t->t.sub);
    const ab_a13_tables_spec S = {t->t, sub, side, t->scripts, t->nscripts, t->doors, t->ndoors, t->door_row, 0, 0,
                                  t->writers, t->nwriters, t->placements, t->groups, t->ngroups, t->spawn_entries,
                                  t->spawn_count};
    ab_area_write_json(c, ab_fmt(c, "%s/tables.json", side), ab_a13_tables(c, &S, lv));
}

/* export_area13_tables' pins */
static const uint32_t A13_GROUPS[][2] = {{0x829D00, 29}, {0x82A230, 2}};
static const uint32_t A13_SCRIPTS[] = {0x82A360, 0x82A620, 0x82A770, 0x82AB70, 0x82ADF0, 0x82B090, 0x82B2D0,
                                       0x82B3D0, 0x82B810, 0x82BC90, 0x82BD10, 0x82BDD0, 0x82BE90, 0x82C110,
                                       0x82C510, 0x82CA50, 0x82CE10, 0x82CFD0};
static const uint32_t A13_WRITERS[][3] = {{0x82CA00, 0x82CA18, 0x826850}, {0x82CAB0, 0x82CB0C, 0x826850}};
static const uint32_t A19_GROUPS[][2] = {{0x829E00, 43}, {0x82A590, 1}};
static const uint32_t A19_SCRIPTS[] = {0x82AD50, 0x82B6E0, 0x82BA00, 0x82BD90, 0x82C410, 0x82C4D0, 0x82C690,
                                       0x82C6E0, 0x82CA20, 0x82CC70, 0x82CFF0, 0x82D290, 0x82D590, 0x82D990,
                                       0x82DA10, 0x82DD10, 0x82E090, 0x82F690};
static const uint32_t A19_WRITERS[][3] = {{0x82B234, 0x82B238, 0x824690}};

static ttarget target13(const char *profile)
{
    return (ttarget){AREA13, profile, 0x82D570, A13_GROUPS, N(A13_GROUPS), A13_SCRIPTS, N(A13_SCRIPTS), 0x24C910, 11,
                     0x24E0A0, A13_WRITERS, N(A13_WRITERS), DOORS13, N(DOORS13)};
}

static ttarget target19(const char *profile)
{
    return (ttarget){AREA19, profile, 0x82E3D0, A19_GROUPS, N(A19_GROUPS), A19_SCRIPTS, N(A19_SCRIPTS), 0x24CF10, 14,
                     0x24E0F0, A19_WRITERS, N(A19_WRITERS), DOORS13, N(DOORS13)};
}

void step_area13_tables(ab_ctx *c)
{
    ab_level lv;
    ttarget a = target13("13"), b = target19("19");
    export_target(c, &a, "area13", "area13/sub0", &lv);
    export_target(c, &b, "area13/area19", "area13/area19/sub0", &lv);
}

void step_area19_tables(ab_ctx *c)
{
    ab_level lv;
    ttarget t = target19("19");
    export_target(c, &t, "area19", "area19/sub0", &lv);
}

/* ---- the scratch-tree steps: their trees in the memory folder (root = mem:<tree>/assets/tree) -- */

/* export_area03x_common.KEYS */
static const uint32_t A03_SCRIPTS[] = {0x827170, 0x827630, 0x8282D0, 0x828BD0, 0x828CD0};
static const uint32_t K031_GROUPS[][2] = {{0x826BC0, 23}};
static const uint32_t K032_GROUPS[][2] = {{0x8270F0, 1}};
static const uint32_t K041_GROUPS[][2] = {{0x826DE0, 24}};

static void tree_03x(ab_ctx *c, const char *root)
{
    ttarget k[3] = {
        {AREA03, "03x", 0x827B60, K031_GROUPS, 1, A03_SCRIPTS, N(A03_SCRIPTS), 0x24BA10, 8, 0x24DFD0, NULL, 0,
         DOORS15, N(DOORS15)},
        {AREA03, "03x", 0x828090, K032_GROUPS, 1, A03_SCRIPTS, N(A03_SCRIPTS), 0x24BB90, 2, 0x24DFD0, NULL, 0,
         DOORS15, N(DOORS15)},
        {AREA04, "04x", 0x82AF70, K041_GROUPS, 1, A04_SCRIPTS, N(A04_SCRIPTS), 0x24BE60, 13, 0x24E000, NULL, 0,
         DOORS15, N(DOORS15)},
    };
    static const int sub[3] = {1, 2, 1};
    static const char *const key[3] = {"03_1", "03_2", "04_1"};
    for (int i = 0; i < 3; i++) {
        ab_level lv;
        k[i].t.sub = sub[i];
        export_target(c, &k[i], ab_fmt(c, "%s/%s", root, key[i]), ab_fmt(c, "%s/%s/sub%d", root, key[i], sub[i]), &lv);
    }
}

static void tree_13x(ab_ctx *c, const char *root)
{
    ab_level lv;
    ttarget t = target13("13x");
    export_target(c, &t, root, ab_fmt(c, "%s/sub0", root), &lv);
}

/* export_area15_common.SUBS */
static const uint32_t A15_SCRIPTS[] = {0x826E70, 0x827130, 0x827400, 0x8277C0, 0x827D70, 0x8281F0, 0x828670,
                                       0x8287B0, 0x828900, 0x828A40, 0x828CA0, 0x828FA0, 0x8290E0, 0x829330,
                                       0x8296F0};
static const uint32_t A15S0_GROUPS[][2] = {{0x826980, 6}};
static const uint32_t A15S1_GROUPS[][2] = {{0x826AC0, 11}};

static void tree_15(ab_ctx *c, const char *root)
{
    ttarget k[2] = {
        {AREA15, "15", 0x829800, A15S0_GROUPS, 1, A15_SCRIPTS, N(A15_SCRIPTS), 0x24CB80, 3, 0x24E0B8, NULL, 0,
         DOORS15, N(DOORS15)},
        {AREA15, "15", 0x829C90, A15S1_GROUPS, 1, A15_SCRIPTS, N(A15_SCRIPTS), 0x24CC10, 1, 0x24E0B8, NULL, 0,
         DOORS15, N(DOORS15)},
    };
    for (int i = 0; i < 2; i++) {
        ab_level lv;
        k[i].t.sub = i;
        export_target(c, &k[i], ab_fmt(c, "%s/part%d", root, i), ab_fmt(c, "%s/part%d/sub%d", root, i, i), &lv);
    }
}

/* export_area19x_tables.export_creature: the resident bytes of ids 0x70 / 0x71 (001B10B0's model and
   second word for 0012E3A0), from the load map's top list */
static void creature(ab_ctx *c, const char *root, const ab_level *lv)
{
    const uint8_t *top = ab_lv_top(c, lv);
    ab_lv_reloc *e;
    int n = ab_lv_relocs(c, top, 0x100, &e);
    uint32_t length = ab_rd_u32(top + 8) - ab_rd_u32(top + 0x14), base = ab_level_u32(lv, 0x28A73Cu);
    ab_json *rep = ab_j_obj(c), *ids = ab_j_obj(c);
    ab_j_set(rep, "behaviour", hx(c, 0x12E3A0));
    ab_j_set(rep, "binding", ab_j_str(c, "001B10B0(self, 0x70, 0x71) from 0012E560 (+0x0D bits 0x81)"));
    ab_j_set(rep, "ids", ids);
    ab_j_set(rep, "captures", ab_j_arr(c));
    ab_j_set(rep, "nodes", ab_j_obj(c));
    for (uint32_t ident = 0x70; ident <= 0x71; ident++) {
        int k = -1;
        for (int i = 0; i < n; i++)
            if (e[i].id == ident)
                k = i;
        if (k < 0)
            ab_fail(c, "the top list names no id %#x", ident);
        uint32_t address = base + e[k].off, size = (k + 1 < n ? e[k + 1].off : length) - e[k].off;
        ab_view data = ab_level_read(c, lv, address, size);
        ab_json *row = ab_j_obj(c);
        ab_j_set(row, "address", hx(c, address));
        ab_j_set(row, "bytes", ab_j_int(c, size));
        ab_j_set(row, "sha256", ab_j_str(c, sha(c, data.p, data.n)));
        ab_j_set(row, "source", ab_j_str(c, ab_area_label_of(c, lv, address)));
        if (ident == 0x70) {
            size_t nbytes;
            uint32_t blocks = ab_model_record(c, data, 0, (int)ident, &nbytes);
            if (nbytes > size)
                ab_fail(c, "id %#x: the model (%zu bytes) overruns the id (%u)", ident, nbytes, size);
            ab_json *md = ab_j_obj(c);
            ab_j_set(md, "blocks", ab_j_int(c, blocks));
            ab_j_set(md, "qwc", ab_j_int(c, ab_u32(c, data, 4)));
            ab_j_set(md, "bones", ab_j_int(c, ab_u32(c, data, 8)));
            ab_j_set(md, "skeleton", hx(c, ab_u32(c, data, 12)));
            ab_j_set(md, "bytes", ab_j_int(c, (int64_t)nbytes));
            ab_j_set(md, "radius_bits", hx(c, ab_u32(c, data, 0x20)));
            ab_j_set(row, "model", md);
        }
        ab_emsc_write(c, ab_fmt(c, "%s/sub0/creature/id%02x.emsc", root, ident), address, data);
        ab_j_set(ids, ab_fmt(c, "0x%02x", ident), row);
    }
    ab_area_write_json(c, ab_fmt(c, "%s/sub0/creature/creature.json", root), rep);
}

static void tree_19x(ab_ctx *c, const char *root)
{
    ab_level lv;
    ttarget t = target19("19x");
    export_target(c, &t, root, ab_fmt(c, "%s/sub0", root), &lv);
    creature(c, root, &lv);
}

/* export_area19s1_common: AREA19 sub 1 and the fire [39]'s writer window */
static const uint32_t A19S1_GROUPS[][2] = {{0x82A5F0, 21}};
static const uint32_t A19S1_WRITERS[][3] = {{0x82B000, 0x82B0F0, 0x823D10}};

static void tree_19s1(ab_ctx *c, const char *root)
{
    ab_level lv;
    ttarget t = target19("19s1");
    t.t.sub = 1;
    t.placements = 0x82ED60;
    t.groups = A19S1_GROUPS;
    t.ngroups = N(A19S1_GROUPS);
    t.spawn_entries = 0x24D1B0;
    t.spawn_count = 9;
    t.writers = A19S1_WRITERS;
    t.nwriters = N(A19S1_WRITERS);
    export_target(c, &t, root, ab_fmt(c, "%s/sub1", root), &lv);
}

static const struct { const char *step, *tree; void (*fn)(ab_ctx *, const char *); } TREES[] = {
    {"area03x_tables", "area03x", tree_03x}, {"area13x_tables", "area13x", tree_13x},
    {"area15_tables", "area15", tree_15}, {"area19x_tables", "area19x", tree_19x},
    {"area19s1_tables", "area19s1", tree_19s1},
};

const char *ab_tables_tree(ab_ctx *c, const char *step)
{
    for (int i = 0; i < N(TREES); i++)
        if (!strcmp(TREES[i].step, step)) {
            const char *root = ab_fmt(c, AB_MEM "%s/assets/tree", TREES[i].tree);
            TREES[i].fn(c, root);
            return ab_fmt(c, "%s/", root);
        }
    ab_fail(c, "no table tree for step %s", step);
}

/* The scratch-tree steps compute their tree (every check the Python makes on the disc path) and keep
   nothing: the files live under the port's build/, outside the output folder (ab_tables.h). */
void step_tables_tree(ab_ctx *c)
{
    ab_tables_tree(c, ab_step_name(c));
}

/* check:tables - checks/tables.json: {"<step>/<tree path>": SHA-256} of every scratch tree, compared
   by tools/assetbuild/check_foundations.py with the Python exporters' trees */
void check_tables(ab_ctx *c)
{
    ab_json *j = ab_j_obj(c);
    for (int i = 0; i < N(TREES); i++) {
        const char *prefix = ab_tables_tree(c, TREES[i].step), **names;
        int n = ab_mem_list(c, prefix, &names);
        for (int k = 0; k < n; k++) {
            ab_view v = ab_read_out(c, names[k]);
            ab_j_set(j, ab_fmt(c, "%s/%s", TREES[i].step, names[k] + strlen(prefix)),
                     ab_j_str(c, sha(c, v.p, v.n)));
        }
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, j, 1, 1);
    ab_puts(&b, "\n");
    ab_write_buf(c, "checks/tables.json", &b);
}
