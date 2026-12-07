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
