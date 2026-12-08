/* ab_model.h - model export: the VU1 block streams of the original's skinned and library models
 * decoded to welded triangle meshes, their textures from rebuilt GS memory, and the port's EMD3
 * file (the decomp's tools/export_native.py load_mesh_sections / build_texture_blob / write_emdl,
 * tools/export_props.py build_placed_mesh / build_office0_door_mesh, export_opening_actors'
 * clip key streams). Block layout: STCYCL 4,4 + UNPACK V4-32 to TOPS, 32 records of 4 qwords
 * (TEX0, ST, normal, position with the node slot and strip flags in the W word's bits). */
#ifndef AB_MODEL_H
#define AB_MODEL_H
#include "ab.h"

typedef struct { uint64_t key; int tbp, tbw, psm, tw, th, cbp; } ab_mtex;

typedef struct {
    ab_ctx *c;
    double *pos, *nrm, *uv;     /* 3, 3, 2 per vertex (float32 values) */
    uint32_t *bone, *tex;
    int nv, capv;
    uint32_t *tri;
    int ntri, captri;           /* index count */
    ab_mtex *texes;
    int ntex, captex;
    int max_slot;
    /* weld and texture-id maps */
    char **wkeys;
    int *wvals, nw;
    uint64_t *tkeys;
    uint32_t *tvals;
    int ntk, captk;
} ab_mesh;

/* export_native.load_mesh_sections (the raw-blob form: header word 0 < 0x1000 and the first
   UNPACK at +0x48) */
void ab_mesh_skinned(ab_ctx *c, ab_mesh *m, ab_view d);
/* the same with strip_order (load_mesh_sections(..., strip_order=True), export_native.py
   --strip-order): every triangle as the strip kicks it, the last three vertices oldest first, with
   no winding swap on odd strip positions (the shadow proxies: FINISH_LINE.md L15) */
void ab_mesh_skinned_order(ab_ctx *c, ab_mesh *m, ab_view d, int strip_order);
/* export_props.build_placed_mesh(d, {id: [IDENT34]}) over a library directory */
void ab_mesh_placed(ab_ctx *c, ab_mesh *m, ab_view lib, uint32_t id);
/* export_props.build_office0_door_mesh(d, offset): node-local, bone = the record's slot */
void ab_mesh_nodes(ab_ctx *c, ab_mesh *m, ab_view lib, size_t offset);
/* as ab_mesh_nodes with exact weld keys (position, attr, uv, the slot, the texture id): the
   per-record meshes of export_area11_props.exact_static_mesh, export_pickup_lights.owner_rest_mesh
   and export_door_original.mesh_sections (the callers check the slots they accept) */
void ab_mesh_nodes_exact(ab_ctx *c, ab_mesh *m, ab_view lib, size_t offset);

/* export_opening_actors.exact_mesh_sections: byte-exact weld keys (position, normal, uv bytes, the
   bone, the texture id), PSMT4 textures only, every texture kept in first-use order */
void ab_mesh_exact(ab_ctx *c, ab_mesh *m, ab_view d);

/* build_texture_blob over GS memory: per texture (w, h, offset) and the RGBA8 texels with alpha
   scaled 0..0x80 -> 0..255 (PSMT4 through a 16-entry CLUT; anything else read as PSMT8) */
typedef struct { uint32_t w, h, off; } ab_mtexel;
void ab_mesh_texels(ab_ctx *c, const ab_mesh *m, const uint8_t *lm, ab_mtexel *ent, ab_buf *blob);

/* the equipment merge of export_props.build_attached_player: ab_mesh_attach_begin starts its own
   weld map (the skinned vertices are never welded to) and texture index (the accepted textures
   only); each ab_mesh_attach adds library model `model` on skeleton node `node` */
void ab_mesh_attach_begin(ab_mesh *m);
void ab_mesh_attach(ab_ctx *c, ab_mesh *m, ab_view lib, uint32_t model, uint32_t node);

/* export_level.build_texture_blob over GS memory: as ab_mesh_texels, PSM 0 read as PSMCT32 */
void ab_mesh_texels_lvl(ab_ctx *c, const ab_mesh *m, const uint8_t *lm, ab_mtexel *ent, ab_buf *blob);

/* export_native.write_emdl: `bones` palette nodes (+ the identity slot), `nframes` frames of
   `bones` column-major matrices in `pal`, the clip table, the texture entries and texels */
typedef struct { uint32_t id, first, count; float fps; } ab_emdl_clip_t;
void ab_emdl_write(ab_ctx *c, ab_buf *out, const ab_mesh *m, const int32_t *parents, int nparents, int bones,
                   const float *pal, int nframes, float fps, const ab_emdl_clip_t *clips, int nclips,
                   const ab_mtexel *ent, const ab_buf *blob, uint32_t flags);

/* write_emdl with one identity frame of `bones` nodes, one clip, fps 30 */
void ab_emdl_static(ab_ctx *c, ab_buf *out, const ab_mesh *m, const int32_t *parents, int bones,
                    const uint8_t *lm, uint32_t flags);

/* 001C6150's node count and the bind records: parents[i], bind[i] (64 bytes) */
int ab_skeleton(ab_ctx *c, ab_view model, int32_t *parents, const uint8_t **bind, int cap);

/* one channel's keys of an id-0x74 clip (export_opening_actors.channel_keys): time, the values
   (4 x 20-bit or 3 x 26-bit truncated floats), hold; the terminal key repeats the last values */
typedef struct { uint16_t time; float v[4]; int hold; } ab_ckey;
int ab_channel_keys(ab_ctx *c, ab_view d, size_t table, int bone, int rot, ab_ckey **out);

/* the welded-mesh pieces for other builders: an empty mesh; weld(key) returns the vertex the key
   names, adding it (pos, the normal or colour slot, bone, uv, texture) when new; one triangle;
   the first-use texture index of a TEX0 qword (psm0: PSM 0 is accepted too; NO_TEX 0xFFFFFFFF for
   a rejected format); Python's round(x, nd) as a key component ("|"-terminated) */
void ab_mesh_begin(ab_ctx *c, ab_mesh *m);
int ab_mesh_weld(ab_mesh *m, const char *key, const double *p, const double *nrm, uint32_t bone, const double *uv,
                 uint32_t t);
void ab_mesh_tri(ab_mesh *m, int a, int b, int c3);
uint32_t ab_mesh_tex(ab_mesh *m, uint64_t q, int psm0);
int ab_mesh_key_round(char *b, size_t cap, double x, int nd, int *nan_serial);

#endif
