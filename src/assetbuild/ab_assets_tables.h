/* ab_assets_tables.h - the AREA13 lane's tables exporter over one target (the port's
 * tools/export_area13_tables.py export_target) and the sound and place steps the area "assets"
 * exporters run after it (export_area13_sfx.export_target, each exporter's place()). The
 * disc-only path: no capture checks (captures, run-time words, writer models, explicit models). */
#ifndef AB_ASSETS_TABLES_H
#define AB_ASSETS_TABLES_H
#include "ab.h"
#include "ab_assets.h"
#include "ab_level.h"

typedef struct {
    ab_a13_target t;
    const char *out;              /* the sub's folder ("area00/sub2"): roster, messages, world models */
    const char *side;             /* the side files' folder, or NULL: this step does not place them */
    const char *ram_source;       /* the disc capture's name ("disc_area00_sub2_0x133c1c0") */
    const uint32_t *entries;      /* SCRIPT_ENTRIES[target], in the Python's order */
    int nentries;
    const uint32_t *doors;        /* DOOR_BEHAVIOURS */
    int ndoors;
    uint32_t door_row;            /* DOOR_ROW[target] */
    int no_area_bank;             /* NO_AREA_BANK: no id 0x41, no area message bank */
    int global_only;              /* GLOBAL_ONLY_MESSAGES: the global records and bank only */
    const uint32_t (*writers)[3]; /* WRITERS[target]: (lo, hi, behaviour), reported only */
    int nwriters;
    /* the doors export: NULL = export_area01_tables.export_doors (ab_a13_doors) */
    ab_json *(*doors_export)(ab_ctx *c, ab_view ov, const ab_a13_roster *r, ab_buf *out, uint32_t *row,
                             uint32_t *bytes, void *ud);
    void *doors_ud;
} ab_a13_tables_spec;

/* export_target(name, out): writes the sub's files and (side) the side files; returns the report
   (tables.json), not written */
ab_json *ab_a13_tables(ab_ctx *c, const ab_a13_tables_spec *S, const ab_level *lv);

/* export_area13_sfx.export_target into dir (steps/sfx.c) */
void ab_sfx_a13_target(ab_ctx *c, const char *name, int area, int sub, const char *dir);
/* steps/message_data.c bank_extent */
ab_view ab_msg_bank_extent(ab_ctx *c, ab_view d, size_t base);

/* json.dumps(j, indent=1) + "\n" into rel */
void ab_a13_write_json(ab_ctx *c, const char *rel, ab_json *j);
/* place()'s record: {path relative to dir: sha256} of every file under the output's dir but those
   named `skip`, sorted as Path objects sort (part by part), written to dir/skip; `earlier` names
   files (relative to dir) an earlier step made there, listed too when they exist (in the output
   folder or, testing one step, the reference tree) */
void ab_a13_record(ab_ctx *c, const char *dir, const char *skip, const char *const *earlier, int nearlier);

#endif
