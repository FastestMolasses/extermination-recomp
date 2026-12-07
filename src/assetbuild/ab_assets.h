/* ab_assets.h - the static tables of the per-area table exporters over the pinned ELF and an area
 * overlay, shared by the area table steps (steps/tables_areas.c: tools/export_area00/01/02/04/06/
 * 13/22_tables.py and the scratch-tree steps) and the area "assets" steps (steps/assets_areas.c,
 * steps/assets_second_half.c): a Target (export_area13_common.Target), the reader over the pinned
 * ELF and the target's overlay (export_area01_common.static_reader), the roster walk and EMRO
 * (export_area11_roster.walk_roster / encode_roster), the spawn export and rows
 * (export_spawn_table.build_spawn_table, export_area13_tables.spawn_rows / export_spawn), the door
 * rows (export_area01_tables.export_doors, export_area13_tables.doors_used), the script chains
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
    const char *ov_sha256;     /* the overlay's pinned sha256 (a hash the Python carries), or NULL */
    int nested;                /* the INDEX.IDX descriptor has nested blocks */
} ab_a13_target;

/* read_overlay: OVERLAY/AREAnn.BIN, its size, MWo3 id, arena and (when pinned) sha256 checked */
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
/* export_roster's report without captures: {sub (sub >= 0 only), placement_table, placements,
   groups, captures, ambiguous_sources, sha256} */
ab_json *ab_a13_roster_json(ab_ctx *c, int sub, const ab_a13_roster *r, const ab_buf *emro);
/* the exporters' pinned placement table and (groups != NULL) deferred groups */
void ab_a13_roster_pins(ab_ctx *c, const ab_a13_roster *r, const char *what, uint32_t paddr,
                        const uint32_t (*groups)[2], int ng);

/* build_spawn_table: the global spawn export (EMSP) */
void ab_a13_spawn_blob(ab_ctx *c, ab_buf *out);
/* the export's windows must carry the rows [entries, entries + n) (blob = their bytes) */
void ab_a13_spawn_carries(ab_ctx *c, const ab_buf *data, const uint8_t *blob, uint32_t entries, uint32_t n,
                          const char *what);
/* the export equals the spawn step's spawn/spawn_table.emsp */
int ab_a13_equals_assets_spawn(ab_ctx *c, const ab_buf *data);
/* the records' words at +0x1C, as hex strings */
ab_json *ab_a13_record_words(ab_ctx *c, const uint8_t *blob, uint32_t n);
/* spawn_rows(read): D_0024D650[area], its sub row, the record count (to the next address any table,
   room array or record list starts at, or D_0024D650; 0x30 bytes each) */
void ab_a13_spawn_rows(ab_ctx *c, ab_view ov, int area, int sub, uint32_t *table, uint32_t *entries, uint32_t *count);
/* export_spawn(elf, read, []): the global spawn export bytes and the report {table, entries,
   records, record_words_1c, captures, equals_assets_spawn, sha256} (the target's rows must lie in
   one of its windows) */
ab_json *ab_a13_spawn(ab_ctx *c, ab_view ov, int area, int sub, ab_buf *out);

/* export_area01_tables.export_doors without captures: the row of D_0024E140[area], ending where the
   next address the table names begins (else after the highest door id a placement with one of the
   three boot door behaviours uses); the windows: the row and D_0024E140 (an exporter may add more) */
typedef struct {
    uint32_t row, bytes, nwin;
    const uint8_t *data;           /* the row's bytes */
    uint32_t waddr[4], wlen[4];
    const uint8_t *wdata[4];
    ab_json *used;                 /* export_doors' own `used` rows (the three boot behaviours) */
} ab_a13_doors_t;
void ab_a13_doors(ab_ctx *c, ab_view ov, int area, const ab_a13_roster *r, ab_a13_doors_t *d);
void ab_a13_doors_window(ab_a13_doors_t *d, uint32_t addr, uint32_t n, const uint8_t *p);
/* the EMSP of the windows, sorted by address */
void ab_a13_doors_emsp(ab_ctx *c, ab_a13_doors_t *d, ab_buf *out);
/* the report: row, bytes, records, used, windows, sha256 */
ab_json *ab_a13_doors_json(ab_ctx *c, const ab_a13_doors_t *d, ab_json *used);
/* doors_used(placements, row): the doors whose behaviour is in the list, with their record */
ab_json *ab_a13_doors_used(ab_ctx *c, const ab_a13_roster *r, const ab_a13_doors_t *d, const uint32_t *behaviours,
                           int nbehaviours);

/* overlay_data_window(ov) */
void ab_a13_data_window(ab_view ov, uint32_t *lo, uint32_t *hi);
/* the overlay bytes of [lo, hi) */
ab_view ab_a13_window(ab_ctx *c, ab_view ov, uint32_t lo, uint32_t hi);
/* walk_chain(data, base, entry): the records reached (fails as the Python raises); returns the count */
int ab_a13_walk_chain(ab_ctx *c, ab_view data, uint32_t base, uint32_t entry, uint32_t *out);
/* chain_records over the entries: a sorted unique set; returns the count */
int ab_a13_chain_records(ab_ctx *c, ab_view data, uint32_t base, const uint32_t *entries, int n, uint32_t **out);
/* scripts_window: the lowest entry up to the end of the last record the chains reach (over the
   data window); returns the distinct record count */
int ab_a13_scripts_window(ab_ctx *c, ab_view ov, const uint32_t *entries, int n, uint32_t *lo, uint32_t *hi);
/* the scripts export of [lo, hi): {window, chains, records, distinct_records (distinct >= 0 only),
   run_time_words, sha256}; the EMSC into emsc */
ab_json *ab_a13_scripts(ab_ctx *c, ab_view ov, uint32_t lo, uint32_t hi, const uint32_t *entries, int n,
                        int distinct, ab_buf *emsc);
/* the overlay data export of [lo, hi): {window, run_time_words}, its sha256, the EMSC into emsc */
ab_json *ab_a13_overlay_data(ab_ctx *c, ab_view ov, uint32_t lo, uint32_t hi, ab_buf *emsc, const char **sha);

/* the INDEX.IDX descriptor of the area (sector area + 4): the top block's first 0x100 bytes and
   the count of nested blocks; ids of a block's relocation list (A13._files) */
ab_view ab_a13_descriptor(ab_ctx *c, int area, int *nested_count);
ab_view ab_a13_block(ab_ctx *c, ab_view desc, int nested, int sub);
int ab_a13_block_has_id(ab_ctx *c, ab_view block, int ident);

ab_json *ab_a13_hex(ab_ctx *c, uint64_t v);

#endif
