/* ab_assets_tables.h - export_area13_tables.export_target over one target (its one port: the
 * area13/area19 table steps and scratch trees in steps/tables_areas.c and the area "assets" steps
 * in steps/assets_areas.c call it), the message and world model exports the area table exporters
 * share (export_area01_tables.export_messages / export_world_models, export_area02_tables.area_bank,
 * export_area22_tables.message_blob), the sound step the "assets" exporters run after it
 * (export_area13_sfx.export_target) and place()'s record. The disc-only path: no capture checks
 * (captures, run-time words, writer models, explicit models). */
#ifndef AB_ASSETS_TABLES_H
#define AB_ASSETS_TABLES_H
#include "ab.h"
#include "ab_assets.h"
#include "ab_level.h"

typedef struct {
    ab_a13_target t;
    const char *out;              /* the sub's folder ("area00/sub2"): roster, messages, world models */
    const char *side;             /* the side files' folder, or NULL: this step does not place them */
    const uint32_t *entries;      /* SCRIPT_ENTRIES[target], in the Python's order */
    int nentries;
    const uint32_t *doors;        /* DOOR_BEHAVIOURS */
    int ndoors;
    uint32_t door_row;            /* DOOR_ROW[target] */
    int no_area_bank;             /* NO_AREA_BANK: no id 0x41, no area message bank */
    int global_only;              /* GLOBAL_ONLY_MESSAGES: the global records and bank only */
    const uint32_t (*writers)[3]; /* WRITERS[target]: (lo, hi, behaviour), reported only */
    int nwriters;
    /* export_area13_tables' own pins (0 / NULL: not pinned): the placement table, the deferred
       groups, the spawn rows */
    uint32_t placements;
    const uint32_t (*groups)[2];
    int ngroups;
    uint32_t spawn_entries, spawn_count;
} ab_a13_tables_spec;

/* export_target(name, out) over the disc-built load image lv: writes the sub's files and (side) the
   side files; returns the report (tables.json), not written */
ab_json *ab_a13_tables(ab_ctx *c, const ab_a13_tables_spec *S, const ab_level *lv);

/* export_messages' EMMD from an area bank (already bounded) into rel; the report {area_table,
   area_records, global_records, area_bank {source, bytes}, global_bank_bytes, stream_rows,
   captures_equal, sha256}; *bank_obj = its area_bank object */
ab_json *ab_a13_messages(ab_ctx *c, int area, ab_view abank, const char *source, const char *rel,
                         ab_json **bank_obj);
/* area_bank + bank_source: the messages from the resident bank at *D_0028A594 (to the end of the
   run of contiguous mapped rows that holds it), area_bank gaining address and resident_files */
ab_json *ab_a13_messages_resident(ab_ctx *c, const ab_level *lv, int area, const char *rel, uint32_t *bank);
/* export_area22_tables.message_blob (no area table: the global records and bank only) into rel; the
   report's keys from global_table on, set into m */
ab_json *ab_a13_messages_global(ab_ctx *c, int area, const char *rel, ab_json *m);

/* export_world_models over the image: the table at *D_0028A59C read to the end of the contiguous
   run that holds it (run_only: export_area13_tables.RunImage) or to the end of the load map
   (LoadedImage); writes <dir>/world_models.emwm and .json (explicit_models: with that key) */
typedef struct { uint32_t table, count, span; const char *source; } ab_a13_wm;
void ab_a13_world_models(ab_ctx *c, const ab_level *lv, int run_only, int explicit_models, const char *dir,
                         ab_a13_wm *w);
/* table, count, span[, source], verified */
ab_json *ab_a13_wm_report(ab_ctx *c, const ab_a13_wm *w, int with_source);

/* export_area13_sfx.export_target into dir (steps/sfx.c) */
void ab_sfx_a13_target(ab_ctx *c, const char *name, int area, int sub, const char *dir);
#include "steps/message.h"

/* place()'s record: {path relative to dir: sha256} of every file under the output's dir but those
   named `skip`, sorted as Path objects sort (part by part), written to dir/skip; `earlier` names
   files (relative to dir) an earlier step made there, listed too when they exist (in the output
   folder or, testing one step, the reference tree) */
void ab_a13_record(ab_ctx *c, const char *dir, const char *skip, const char *const *earlier, int nearlier);

#endif
