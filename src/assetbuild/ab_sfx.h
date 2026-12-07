/* ab_sfx.h - the native SFX registry (the port's tools/export_sfx_registry.py) and the disc rule
 * behind every sound-bank binding (tools/sfx_disc_rule.py with tools/sfx_disc_facts.json).
 *
 * A scope (area, sub) binds bank groups to SShd container rows; the resolver walks each sound id
 * through the original trigger path (001FB9F0 record, 00119EA0 script, 001152D8 events, 00115850
 * tone, 00117918 pitch, 001179E0 volume words) and the writer emits EMSR v2 plus its JSON report,
 * byte for byte as the Python does. */
#ifndef AB_SFX_H
#define AB_SFX_H
#include "ab.h"
#include "ab_audio.h"

#define AB_SFX_GLOBAL_CONTAINER "extract/chunk00/f05_id05.bin"
#define AB_SFX_GROUPS 8
#define AB_SFX_SLOTS 16

/* a container the resolver reads: its registry name (Bank.name) and its bytes */
typedef struct {
    const char *name;
    ab_view data;
    ab_container parsed;
} ab_sfx_cont;

typedef struct {
    const ab_sfx_cont *cont;
    int row;
    uint32_t hd, body;
} ab_sfx_bank;

typedef struct {
    int area, sub;
    const char *binding;
    ab_sfx_bank groups[AB_SFX_GROUPS][AB_SFX_SLOTS];
    int ngroup[AB_SFX_GROUPS];
    int nrefused;
    int refused_g[8], refused_i[8], refused_handle[8];
    const char *refused_why[8];
} ab_sfx_scope;

/* upload section 0 of an area's descriptor (sfx_disc_rule.block / container): the nested block of
   `sub` when the top descriptor has nested blocks (+0x18), else the flat top one */
typedef struct {
    char chunk[32];
    int nested;
    uint32_t top0c, desc0c, resident, block_size;
    int nfiles;
    const char **files;      /* extract names "chunkNN.nS/fII_idXX.bin" */
    uint32_t *file_off;
    int64_t *file_span;
    int nsec;
    uint32_t *sec_off, *sec_size;
    ab_view data;            /* cut at the container's total */
    ab_container parsed;
} ab_sfx_block;
void ab_sfx_block_read(ab_ctx *c, int area, int sub, ab_sfx_block *b);
/* the same, returning why it fails (NULL on success) instead of failing the step */
const char *ab_sfx_block_try(ab_ctx *c, int area, int sub, ab_sfx_block *b);

/* a whole extracted file as a container (the global one, AREA11's, the attachments') */
ab_sfx_cont *ab_sfx_extract_cont(ab_ctx *c, const char *extract_name);
ab_sfx_cont *ab_sfx_cont_of(ab_ctx *c, const char *name, ab_view data);

/* the disc rule: group 1 = the global container's type-1 rows, groups 2 / 4 = the area
   container's type-2 / type-4 rows, in row order; refusals from the facts table */
void ab_sfx_rule_bind(ab_ctx *c, ab_sfx_scope *s, const ab_sfx_cont *global, const ab_sfx_cont *area);
/* the facts table's refusals for the scope (handles and wording, in the table's order) */
void ab_sfx_facts_refused(ab_ctx *c, ab_sfx_scope *s);
/* the facts table's entry for "area.sub" (fails if absent) */
ab_json *ab_sfx_facts_scope(ab_ctx *c, int area, int sub);

/* one scope's ids, in resolution order */
typedef struct {
    int area, sub;
    int *ids;
    int n;
} ab_sfx_scene;

/* the first-level census (export_sfx_registry.census_report); NULL for a per-area export, whose
   census is {scope, note} */
typedef struct {
    int area, sub;
    const int *ids;
    int n;
    const ab_sfx_scene *presets;     /* scene_ids(census=False) */
    int npresets;
} ab_sfx_census;

typedef struct {
    char *registry_sha256;
    int counts[4];                   /* by state 1..3 */
    int nreasons;
    const char *reason[16];          /* unsupported reasons, first-seen order */
    int reason_n[16];
    int nsamples;
} ab_sfx_result;

/* export_sfx_registry.export into dir ("<dir>/sfx_registry.emsr" and ".json"): every scene in
   the given order, then the AREA11 revisit id when (11, 0) is bound */
void ab_sfx_export(ab_ctx *c, const char *dir, const ab_sfx_scope *scopes, int nscopes,
                   const ab_sfx_scene *scenes, int nscenes, const ab_sfx_census *census,
                   const char *census_note, ab_sfx_result *res);

/* the sound part of a _split step's scratch tree ("area03x", "area13x", "area15", "area19x",
   "area19s1"), written to the memory folder mem:<tree>/assets/tree/... (steps/sfx.c) */
void ab_sfx_tree(ab_ctx *c, const char *tree);

#endif
