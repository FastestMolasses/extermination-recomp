/* ab_assets_level.h - the AREA13 lane's level exporters over one target (the port's
 * tools/export_area13_level.py export_target and tools/export_area15_level.py export_dynamic):
 * the zone EMDLs and static bank (steps/area_level.c's level_zones), the dynamic list when the
 * load relocates id 0x45, the relocations, the cell directory, the grid section's EMCL, the
 * level background when the original builders arm it (export_disc_state.area_background on the EE
 * interpreter, then the decomp's export_level.export_background), cells.json and level.json. The
 * disc-only path: no capture checks (kicks, GS freezes, cell hulls, collision RAM, ctx block). */
#ifndef AB_ASSETS_LEVEL_H
#define AB_ASSETS_LEVEL_H
#include "ab.h"
#include "ab_area.h"

typedef struct {
    const char *name;        /* the Target's name: "<name>_cells.bin", "<name>.emcl" ("area00") */
    const char *profile;     /* the export profile of the disc-built load image ("00s2") */
    int sub;
    const char *out;         /* the sub's folder under the output folder ("area00/sub2") */
    int dynamic;             /* the nested (or flat) list relocates id 0x45: export_dynamic */
    const char *previous;    /* PREVIOUS[target]'s folder name (the report names it) */
    const char *scratch;     /* the Python's C.SCRATCH under the port root (the background log's path) */
} ab_a13_level_spec;

/* the level of one target; returns the load image (for the tables) */
const ab_level *ab_a13_level(ab_ctx *c, const ab_a13_level_spec *S);

/* relocation_problems' id -> address map (-1: not relocated), checked against D_0028A490 */
void ab_a13_relocated(ab_ctx *c, const ab_level *lv, int64_t where[256]);

/* export_disc_state.area_background: the EE RAM after the original builders ran one world frame's
   render channel 3 over the load image (ending: 001D2830(0x24, 1) first); returns the 32 MB image */
uint8_t *ab_a13_background_ram(ab_ctx *c, const ab_level *lv, int ending);
/* render ctx +0x174 bits 0 and 1 (check_background's `armed`) */
int ab_a13_background_armed(const uint8_t *ram);
/* export_level.export_background over an EE RAM image whose render flags arm the background
   (steps/disc_textures.c): the EMBG bytes, and what its closing log line prints */
typedef struct {
    uint64_t tex0, clamp, tex1, test, zbuf;
    uint32_t w, h, rgbaq, prim;
} ab_bg_info;
void ab_background_embg(ab_ctx *c, const uint8_t *ram, int area, int sub, ab_buf *out, ab_bg_info *info);

#endif
