/* ab_area.h - the per-area level writer shared by the area steps: the port's
 * tools/export_area01_level.py family (export_area01_common.build_load_map / LoadedImage / emsc,
 * the zone EMDLs with their GS material codes, the cell directory, the collision bake, level.json)
 * over the decomp's export_level.py pieces (walk_records, MeshBuilder.add_stream,
 * level_texture_alphas, level_template_prim, gs_material_code, build_texture_blob). The load image is
 * ab_level's (DiscCapture RAM plus the profile's load map); no capture checks run (the disc-only
 * path, as EM_DISC_ONLY=1 or a machine without captures). */
#ifndef AB_AREA_H
#define AB_AREA_H
#include "ab.h"
#include "ab_level.h"
#include "ab_model.h"
#include "ab_text.h"

/* the GS state class 0 the level kernel draws with (export_level.GS_CLASS0_*) */
#define AB_GS_CLASS0_TEST 0x5000Dull
#define AB_GS_CLASS0_ALPHA 0x80000000A8ull
#define AB_GS_CLASS0_TEX1 0x60ull
#define AB_GS_CLASS0_CLAMP 0x0ull
#define AB_EMDL_FLAG_GSMAT 8u

/* export_level.level_template_prim: the PRIM of the GIF tag channel 0 uploads to VU1 dmem 0x3FC */
uint32_t ab_level_template_prim(ab_ctx *c);
/* export_level.gs_material_code */
uint32_t ab_gs_material_code(ab_ctx *c, uint64_t test, uint32_t prim, uint64_t alpha, uint64_t tex0, uint64_t tex1,
                             uint64_t clamp);

/* the alphas each TEX0 key's triangles carry (level_texture_alphas): a 256-bit set per key */
typedef struct { uint64_t key; uint64_t bits[4]; } ab_alpha_row;
typedef struct { ab_ctx *c; ab_alpha_row *r; int n, cap; } ab_alphas;
void ab_alphas_init(ab_alphas *a, ab_ctx *c);
/* the sorted alpha list of a key; returns the count (out has room for 256) */
int ab_alphas_of(const ab_alphas *a, uint64_t key, int *out);

/* one zone: export_level.MeshBuilder (vertex colours in the normal slot, per-triangle texture) */
typedef struct {
    ab_mesh m;
    const char *label;
    int first_id, last_id, nids;
    long records, bad;
    int nan_serial;
} ab_zone;
void ab_zone_init(ab_zone *z, ab_ctx *c, const char *label);
/* walk_records over one object's units + add_stream(stream, None); alphas (may be NULL) gather
   level_texture_alphas over the same records */
void ab_zone_add(ab_ctx *c, ab_zone *z, const uint8_t *d, size_t n, ab_alphas *alphas);
/* the zone EMDL (write_emdl, flags 1 | GSMAT, each texture entry's GS material code) and its
   .gsmat.json; returns the EMDL's SHA-256 */
const char *ab_zone_write(ab_ctx *c, const ab_zone *z, const char *rel_emdl, const uint8_t *lm, uint32_t prim,
                          const ab_alphas *alphas);
int ab_zone_untextured(const ab_zone *z);

/* the static bank's objects (bank_objects): index, address, units */
typedef struct { int ident; uint32_t obj, units; } ab_bank_obj;
int ab_bank_objects(ab_ctx *c, const ab_level *lv, uint32_t bank, ab_bank_obj **out);

/* export_area01_common.emsc: "EMSC", 1, base, entry = base, length, the bytes (into b / written) */
void ab_emsc(ab_ctx *c, ab_buf *b, uint32_t base, ab_view data);
void ab_emsc_write(ab_ctx *c, const char *rel, uint32_t base, ab_view data);

/* the cell directory (cell_directory): count, size and, per non-empty uid, its span and flag bits */
typedef struct { uint32_t count, size; uint32_t *start, *end, *flags; uint8_t *present; } ab_cells;
void ab_cell_directory(ab_ctx *c, const uint8_t *d, size_t n, ab_cells *out);

/* the load map as the report lists it: [{address, file, file_offset, bytes}] in map order */
ab_json *ab_area_load_map_json(ab_ctx *c, const ab_level *lv);
/* build_load_map's info for the "block" builder (export_area01_common): rambuf, chunk, nested,
   resident, the two cursors, the nested block's sections */
ab_json *ab_area_block_info_json(ab_ctx *c, const ab_level *lv);
/* the DiscCapture's name: disc_areaNN_subS_0x<top cursor> */
const char *ab_area_capture_name(ab_ctx *c, const ab_level *lv);
/* the label (map row label) holding an address; fails outside the map */
const char *ab_area_label_of(ab_ctx *c, const ab_level *lv, uint32_t addr);
/* the label's index in the map (file_of_order) */
int ab_area_label_order(const ab_level *lv, const char *label);

/* run_collision: the grid header at u32 RAM D_0028A598, the map rows (file offset 0) it spans, the
   EMCL baked to rel_emcl (export_collision.py --node-class) and its scene.txt line; the report's
   {files, grid_header, log, sha256} */
ab_json *ab_area_collision(ab_ctx *c, const ab_level *lv, const char *rel_emcl);
/* export_area02_level.run_collision: the grid section alone ([grid, grid_extent) read from the
   image, the map rows holding it contiguous); files = their labels, grid_header in hex */
ab_json *ab_area_collision_section(ab_ctx *c, const ab_level *lv, const char *rel_emcl);
/* export_area13_level.run_collision: the same with its relaxed grid header scan */
ab_json *ab_area_collision_section_relaxed(ab_ctx *c, const ab_level *lv, const char *rel_emcl);

/* export_level.update_manifest(dir, key, value): `dir` relative to the output folder; the printed
   line goes to log when set */
void ab_area_manifest(ab_ctx *c, const char *dir, const char *key, const char *value, ab_lines *log);
/* the absolute path Python's Path.resolve() gives an output file (the exporters print it) */
const char *ab_area_abs(ab_ctx *c, const char *rel);

/* one sub's level as steps/area_level.c exports it: the zones written under `level` with their GS
   materials, the static bank window (and the dynamic list's place when `dynamic`), the report rows */
typedef struct {
    ab_level lv;
    uint32_t bank, dyn_base, ndyn, hi, prim;
    int nobj;
    ab_view bank_bytes;
    ab_json *zones, *textures;
} ab_area_lvl;
void ab_area_level_zones(ab_ctx *c, ab_area_lvl *L, const char *profile, int sub, const char *level, int dynamic);
ab_json *ab_area_static_bank_json(ab_ctx *c, const ab_area_lvl *L);
ab_json *ab_area_level_state_json(ab_ctx *c, uint32_t prim);
/* json.dumps(indent=1) + newline */
void ab_area_write_json(ab_ctx *c, const char *rel, ab_json *j);

#endif
