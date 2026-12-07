/* ab_tables.h - the per-area table exporters (tools/export_area*_tables.py): roster, spawn table,
 * door destinations, overlay scripts and data, message file and world model bank of an area/sub,
 * over the pinned ELF, the pinned area overlay and the disc-built load image (ab_level.h).
 *
 * The steps live in steps/tables_areas.c. Five steps write only a scratch tree under the port's
 * build/ that a later `_split` step reads (area03x_tables, area13x_tables, area15_tables,
 * area19x_tables, area19s1_tables): the native builder writes nothing outside its output folder,
 * so those steps compute the tree in the step's memory folder and keep nothing, and ab_tables_tree()
 * builds the same files there for a native `_split` step. */
#ifndef AB_TABLES_H
#define AB_TABLES_H
#include "ab.h"

/* The scratch tree a table step writes, as the Python writes it (step = "area03x_tables",
   "area13x_tables", "area15_tables", "area19x_tables" or "area19s1_tables"), into the memory
   folder: mem:area03x/assets/tree, mem:area13x/assets/tree, ... (the Python's build/area03x/assets/
   tree, ...). Returns that root with a trailing "/". */
const char *ab_tables_tree(ab_ctx *c, const char *step);

#endif
