/* ab_tables.h - the per-area table exporters (tools/export_area*_tables.py): roster, spawn table,
 * door destinations, overlay scripts and data, message file and world model bank of an area/sub,
 * over the pinned ELF, the pinned area overlay and the disc-built load image (ab_level.h).
 *
 * The steps live in steps/tables_areas.c. Five steps write only a scratch tree under the port's
 * build/ that a later `_split` step reads (area03x_tables, area13x_tables, area15_tables,
 * area19x_tables, area19s1_tables): the native builder writes nothing outside its output folder,
 * so those steps compute the tree and keep nothing, and ab_tables_tree() hands the same files to
 * a native `_split` step in memory. */
#ifndef AB_TABLES_H
#define AB_TABLES_H
#include "ab.h"

typedef struct {
    const char *rel;            /* relative to the Python's tree root: "03_1/sub1/roster.emro" */
    ab_view data;               /* step-arena memory */
} ab_tfile;

/* The scratch tree a table step writes, as the Python writes it (step = "area03x_tables",
   "area13x_tables", "area15_tables", "area19x_tables" or "area19s1_tables"): the tree roots are
   build/area03x/assets/tree, build/area13x/assets/tree, build/area15/assets/tree,
   build/area19x/assets/tree and build/area19s1/assets/tree. Returns the file count. */
int ab_tables_tree(ab_ctx *c, const char *step, ab_tfile **files);

#endif
