/* scene_area11.h - the AREA11 readers the scene steps share (steps/scene_manifest.c,
 * steps/scene_props.c): the overlay + boot ELF address space (export_level.AreaMem), the
 * deferred-spawn registry (export_level.defer_records), the placement table (placements.parse_table),
 * the canopy record (export_opening_scenery.canopy_placement), the pickup-light owners
 * (export_pickup_lights.original_bindings / light_block) and the indicator block
 * (export_area11_props.indicator_block). */
#ifndef SCENE_AREA11_H
#define SCENE_AREA11_H
#include "../ab.h"
#include "../ab_text.h"

#define SA_ARENA 0x823500u
#define SA_SCENE "scene_snow/scene.txt"
#define SA_LIGHT_BEGIN "# BEGIN ORIGINAL PICKUP LIGHTS"
#define SA_LIGHT_END "# END ORIGINAL PICKUP LIGHTS"
#define SA_INDICATOR_BEGIN "# BEGIN ORIGINAL PROP INDICATORS"
#define SA_INDICATOR_END "# END ORIGINAL PROP INDICATORS"

/* vaddr >= the overlay arena: the overlay (failing past its end); else the boot ELF */
const uint8_t *sa_read(ab_ctx *c, ab_view ov, uint32_t va, size_t n);

typedef struct {
    uint32_t vaddr, fn;
    int cond;
    unsigned puid, model, type, param;
    float pos[3], rot[3];
} sa_defer;
int sa_defer_records(ab_ctx *c, ab_view ov, int area, int sub, sa_defer *out, int cap);

typedef struct {
    int index;
    unsigned model, flags2, param, kind, link;
    float pos[3], rot[3];
    uint32_t behavior;
} sa_place;
int sa_parse_table(ab_ctx *c, ab_view ov, uint32_t vaddr, sa_place *out, int cap);

/* the canopy owner 00823E80's placement (position, yaw) */
void sa_canopy(ab_ctx *c, ab_view ov, float pos[3], float *yaw);

typedef struct { unsigned uid; float pos[3], yaw; } sa_light;
int sa_pickup_light_records(ab_ctx *c, ab_view ov, sa_light *out, int cap);
/* the child model id (0x73) and its colour (0, 1, 0, 0.25), checked */
int sa_pickup_light_binding(ab_ctx *c, double color[4]);
/* light_block appended to L */
void sa_light_block(ab_lines *L, const sa_light *r, int n, const char *model, const double color[4]);
extern const char *const sa_indicator_block[4];

#endif
