/* ab_level.h - one area export profile over the disc-built load image: the port's
 * tools/level_asset_profiles.py (profiles, subs, output folders), tools/disc_capture.DiscCapture
 * (the EE RAM after the load at the profile's pinned D_0028A73C) and the load maps the profiles
 * install as export_area01_common.build_load_map (export_area01_common.build_load_map and
 * LoadedImage, export_area06_common.build_load_map_ids, export_area13_common.build_load_map_both,
 * export_area22_common.build_load_map_flat). The image is read from the RAM, which holds the
 * mapped files' bytes (checked by check:level); a read outside the map fails as LoadedImage's. */
#ifndef AB_LEVEL_H
#define AB_LEVEL_H
#include "ab.h"
#include "ab_restab.h"

typedef struct {
    uint32_t addr, size, foff;
    const char *file;           /* the extract name the bytes come from ("chunk04/f01_id96.bin") */
    const char *label;          /* the map's label ("chunk04/f01_id96.bin" or "chunk17/id44") */
} ab_lrow;

typedef struct {
    const char *profile;
    int area, sub;
    uint32_t cursor;
    ab_restab t;
    uint8_t *ram;               /* 32 MB */
    ab_lrow *rows;              /* sorted by address */
    int nrows;
    const char *builder;        /* "block", "ids", "both", "flat" */
} ab_level;

/* the profile's subs (level_asset_profiles.SUBS); 0 for an unknown profile */
int ab_level_subs(const char *profile, const int **subs);
/* P.output(profile, sub) relative to assets/ ("levels/00/sub0"); for 03x / 04x the
   Python's scratch tree, kept in the memory folder: "mem:area03x/assets/tree/03_1/sub1" */
const char *ab_level_outdir(ab_ctx *c, const char *profile, int sub);
void ab_level_open(ab_ctx *c, ab_level *lv, const char *profile, int sub);
const ab_lrow *ab_level_locate(const ab_level *lv, uint32_t addr);
ab_view ab_level_read(ab_ctx *c, const ab_level *lv, uint32_t addr, size_t n);
uint32_t ab_level_u32(const ab_level *lv, uint32_t addr);   /* RAM word */

#endif
