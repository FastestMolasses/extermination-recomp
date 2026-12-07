/* ab_assets.h - the static tables of the AREA13 lane's per-(target, sub) exporters, shared by the
 * area "assets" steps (tools/export_area00s2_assets.py, export_area01s1_assets.py,
 * export_area02s2_assets.py, export_area03_assets.py, export_area06s1_assets.py,
 * export_area08_assets.py, export_second_half_assets.py): a Target (export_area13_common.Target),
 * the reader over the pinned ELF and the target's overlay (export_area01_common.static_reader), the
 * roster walk and EMRO (export_area11_roster.walk_roster / encode_roster), the spawn rows and the
 * global spawn export (export_area13_tables.spawn_rows / export_spawn), the door rows
 * (export_area01_tables.export_doors, export_area13_tables.doors_used), the script chains
 * (export_area01_tables.walk_chain, export_area13_tables.chain_records / scripts_window) and the
 * overlay data window (export_area02_tables.overlay_data_window). The disc-only path: no capture
 * checks run. */
#ifndef AB_ASSETS_H
#define AB_ASSETS_H
#include "ab.h"

#define AB_A13_ARENA 0x823500u

typedef struct {
    const char *name;          /* "area14" */
    int area, sub;
    uint32_t ov_size, ov_id;
    const char *ov_sha256;     /* the overlay's pinned sha256 (a hash the Python carries) */
    int nested;                /* the INDEX.IDX descriptor has nested blocks */
} ab_a13_target;

/* A13.read_overlay: OVERLAY/AREAnn.BIN, its size, MWo3 id, arena and sha256 checked */
ab_view ab_a13_overlay(ab_ctx *c, const ab_a13_target *t);
/* static_reader: bytes over the ELF load segment's file part or the overlay at the arena */
const uint8_t *ab_a13_read(ab_ctx *c, ab_view ov, uint32_t addr, uint32_t n);
uint32_t ab_a13_u32(ab_ctx *c, ab_view ov, uint32_t addr);

/* walk_roster(read, area, sub) */
typedef struct {
    uint32_t gaddr[64], gcount[64];
    int ng;
    uint32_t paddr, np;
    const uint8_t *placements;     /* np x 0x28 */
} ab_a13_roster;
void ab_a13_walk_roster(ab_ctx *c, ab_view ov, int area, int sub, ab_a13_roster *r);
/* encode_roster: the EMRO v1 bytes */
void ab_a13_encode_roster(ab_ctx *c, ab_view ov, int area, int sub, const ab_a13_roster *r, ab_buf *out);
/* export_roster's report without captures: {sub, placement_table, placements, groups, captures,
   ambiguous_sources, sha256} */
ab_json *ab_a13_roster_json(ab_ctx *c, int sub, const ab_a13_roster *r, const ab_buf *emro);

/* spawn_rows(read): D_0024D650[area], its sub row, the record count */
void ab_a13_spawn_rows(ab_ctx *c, ab_view ov, int area, int sub, uint32_t *table, uint32_t *entries, uint32_t *count);
/* export_spawn(elf, read, []): the global spawn export bytes and the report (the target's rows
   must lie in one of its windows) */
ab_json *ab_a13_spawn(ab_ctx *c, ab_view ov, int area, int sub, ab_buf *out);

/* export_area01_tables.export_doors without captures: the row of D_0024E140[area], ending where the
   next address the table names begins (else after the highest door id a placement with one of
   the three boot door behaviours uses); out = the EMSP. The report's keys in the Python's order:
   row, bytes, records, used (export_doors' own rows), windows, sha256. */
ab_json *ab_a13_doors(ab_ctx *c, ab_view ov, int area, const ab_a13_roster *r, ab_buf *out, uint32_t *row,
                      uint32_t *bytes);
/* export_area13_tables.doors_used(placements, row) over the behaviours given */
ab_json *ab_a13_doors_used(ab_ctx *c, ab_view ov, const ab_a13_roster *r, uint32_t row, uint32_t bytes,
                           const uint32_t *behaviours, int nbehaviours);

/* overlay_data_window(ov) */
void ab_a13_data_window(ab_view ov, uint32_t *lo, uint32_t *hi);
/* walk_chain(data, base, entry): the records reached (fails as the Python raises); returns the count */
int ab_a13_walk_chain(ab_ctx *c, ab_view data, uint32_t base, uint32_t entry, uint32_t *out);
/* chain_records over the entries: a sorted unique set; returns the count */
int ab_a13_chain_records(ab_ctx *c, ab_view data, uint32_t base, const uint32_t *entries, int n, uint32_t **out);
/* the overlay bytes of [lo, hi) */
ab_view ab_a13_window(ab_ctx *c, ab_view ov, uint32_t lo, uint32_t hi);
/* export_area01_common.emsc: "EMSC", 1, base, entry = base, length, bytes */
void ab_a13_emsc(ab_buf *b, uint32_t base, ab_view data);

/* the INDEX.IDX descriptor of the area (sector area + 4): the top block's first 0x100 bytes and
   the count of nested blocks; ids of a block's relocation list (A13._files) */
ab_view ab_a13_descriptor(ab_ctx *c, int area, int *nested_count);
ab_view ab_a13_block(ab_ctx *c, ab_view desc, int nested, int sub);
int ab_a13_block_has_id(ab_ctx *c, ab_view block, int ident);

ab_json *ab_a13_hex(ab_ctx *c, uint64_t v);

#endif
