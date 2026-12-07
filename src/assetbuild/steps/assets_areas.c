/* The area "assets" steps of the AREA13 lane's per-(target, sub) exporters, imported unchanged by
 * tools/export_area00s2_assets.py, export_area01s1_assets.py, export_area02s2_assets.py,
 * export_area03_assets.py, export_area06s1_assets.py and export_area08_assets.py: per target the
 * level (export_area13_level.export_target, or export_area15_level.export_dynamic when the list
 * relocates id 0x45), the tables (export_area13_tables.export_target), the sound
 * (export_area13_sfx.export_target), then place(): the sub's files and tables.json into assets/,
 * and a record of sha256 per file. The side files (spawn, doors, scripts, overlay data) of the
 * single-sub steps stay in the Python's scratch tree under build/, which the native build does
 * not write. */
#include "../ab.h"
#include "../ab_assets_level.h"
#include "../ab_assets_tables.h"

#define BOOT_DOORS 0x1BC350, 0x1BB860

typedef struct {
    ab_a13_target t;
    const char *profile;
    const char *previous;          /* LV.PREVIOUS[target]'s folder name */
    const char *scratch;           /* A13.SCRATCH (C.SCRATCH = it / the target's name) */
    const uint32_t *entries;
    int nentries;
    const uint32_t *doors;
    int ndoors;
    uint32_t door_row;
    int no_area_bank;
} one_sub;

/* level + tables + sfx of one (target, sub) into dir (the sub's folder); side: the side files'
   folder or NULL; returns the tables report */
static ab_json *export_sub(ab_ctx *c, const one_sub *o, const char *dir, const char *side)
{
    int nested;
    ab_view d = ab_a13_descriptor(c, o->t.area, &nested);
    int dyn = ab_a13_block_has_id(c, ab_a13_block(c, d, nested, o->t.sub), 0x45);
    ab_a13_level_spec L = {o->t.name, o->profile, o->t.sub, dir, dyn, o->previous,
                             ab_fmt(c, "%s/%s", o->scratch, o->t.name)};
    const ab_level *lv = ab_a13_level(c, &L);
    ab_a13_tables_spec T = {o->t, dir, side, ab_fmt(c, "disc_area%02d_sub%d_0x%x", lv->area, lv->sub, lv->cursor),
                            o->entries, o->nentries, o->doors, o->ndoors, o->door_row, o->no_area_bank, 0,
                            NULL, 0, NULL, NULL};
    ab_json *rep = ab_a13_tables(c, &T, lv);
    ab_sfx_a13_target(c, o->t.name, o->t.area, o->t.sub, ab_fmt(c, "%s/sfx", dir));
    return rep;
}

/* the single-sub place(): tables.json into the sub's folder, then sub<s>.json */
static void single(ab_ctx *c, const one_sub *o)
{
    const char *dir = ab_fmt(c, "%s/sub%d", o->t.name, o->t.sub);
    ab_a13_write_json(c, ab_fmt(c, "%s/tables.json", dir), export_sub(c, o, dir, NULL));
    ab_a13_record(c, dir, ab_fmt(c, "sub%d.json", o->t.sub));
}

/* export_area00s2_assets: AREA00 sub 2 (OVERLAY/AREA00.BIN = MWo3 id 1, chunk04, nested); its
   chains: every func_001BA1A0 argument of the committed AREA00 overlay C (the pinned decomp's) */
void step_area00s2_assets(ab_ctx *c)
{
    static const uint32_t E[] = {0x8284E0, 0x8286E0, 0x828D60, 0x8294E0, 0x8299A0, 0x8299E0, 0x829BE0, 0x82A0E0,
                                 0x82A540, 0x82A720, 0x82ABC0, 0x82B080, 0x82B790, 0x82B990, 0x82D070};
    static const uint32_t D[] = {BOOT_DOORS, 0x1BD9F0, 0x1BD560};
    /* export_area00_common.OVERLAY_SHA256 */
    static const one_sub O = {{"area00", 0, 2, 0x9F80, 1,
                               "86fb5d594ca8963d13404933cfd7bd2fbe2268b2468a83aa399fd2c1558b8784", 1},  /* overlay sha256 */
                              "00s2", "a02c_01_door22", "build/area00s2/assets/scratch",
                              E, 15, D, 4, 0x24DF80, 0};
    single(c, &O);
}

/* export_area01s1_assets: AREA01 sub 1 (MWo3 id 2, chunk05, nested); the chains:
   export_area01_tables.SCRIPT_ENTRIES; the door row D_0024E140[1] */
void step_area01s1_assets(ab_ctx *c)
{
    static const uint32_t E[] = {0x829860, 0x8298E0, 0x829E60, 0x829FA0, 0x82A660, 0x82A7B0, 0x82AA90,
                                 0x82AC10, 0x82AD10, 0x82AD90, 0x82B0D0, 0x82B4D0, 0x82B590, 0x82BAD0};
    static const uint32_t D[] = {BOOT_DOORS};
    /* export_area01_common's AREA01.BIN */
    static const one_sub O = {{"area01", 1, 1, 0x9800, 2,
                               "91269b993bba3a98c6608bc9013a2e2a177d92c2202869489f0de6fd1776f63a", 1},  /* overlay sha256 */
                              "01s1", "g57_area19_area04", "build/area01s1/assets/scratch",
                              E, 14, D, 2, 0x24DFA0, 0};
    single(c, &O);
}

/* export_area02s2_assets: AREA02 sub 2 (MWo3 id 3, chunk06, nested); no id 0x41 in its list, so
   no area message bank (NO_AREA_BANK) */
void step_area02s2_assets(ab_ctx *c)
{
    static const uint32_t E[] = {0x826780, 0x826980, 0x8269C0, 0x826A00, 0x826A40, 0x826A80,
                                 0x826AC0, 0x826B40, 0x826F40, 0x827670, 0x828C50, 0x828E10};
    static const uint32_t D[] = {BOOT_DOORS};
    static const one_sub O = {{"area02", 2, 2, 0x5D80, 3,
                               "10740d88df2a328c7e966a94525e9ddc1dbbb35f4d6b08aa46e629dbf6587f93", 1},  /* overlay sha256 */
                              "02s2", "a04e_00_hall", "build/area02s2/assets/scratch",
                              E, 12, D, 2, 0x24DFC0, 1};
    single(c, &O);
}

/* export_area06s1_assets: AREA06 sub 1 (MWo3 id 6, chunk10, nested) */
void step_area06s1_assets(ab_ctx *c)
{
    static const uint32_t E[] = {0x826D40, 0x827040, 0x827180, 0x8276C0};
    static const uint32_t D[] = {BOOT_DOORS};
    static const one_sub O = {{"area06", 6, 1, 0x5A00, 6,
                               "eb5bd82c38ad27084dd67bd8ed5b9f42830b6f13d57c1d1fe04f73097dadc997", 1},  /* overlay sha256 */
                              "06s1", "g58_area04_area01", "build/area06s1/assets/scratch",
                              E, 4, D, 2, 0x24E028, 0};
    single(c, &O);
}

/* export_area03_assets: AREA03 sub 0 (MWo3 id 4, chunk07, nested) into levels/03: the sub's files
   in sub0/, the side files and tables.json beside it (no place step, no record) */
void step_area03_assets(ab_ctx *c)
{
    static const uint32_t E[] = {0x827170, 0x827630, 0x8282D0, 0x828BD0, 0x828CD0};
    static const uint32_t D[] = {BOOT_DOORS, 0x1BD9F0, 0x1BD560};
    static const one_sub O = {{"area03", 3, 0, 0x5C00, 4,
                               "ea5cba26e5ea53bd0809177fb04d0ea549fa02c2bb01d86108a1ab1ce02ca361", 1},  /* overlay sha256 */
                              "03", "a19e_06_panel24", "build/levels/area03-assets",
                              E, 5, D, 4, 0x24DFD0, 0};
    ab_a13_write_json(c, "levels/03/tables.json", export_sub(c, &O, "levels/03/sub0", "levels/03"));
}
