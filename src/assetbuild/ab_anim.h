/* ab_anim.h - the player's clip bank (id-0x74 animation containers) baked to node palettes, three
 * ways, each the arithmetic of the tool it ports:
 *   - the decomp's tools/export_native.py bake_id74_palettes / bake_id74_clips (extract_models.
 *     parse_id74_prefix keys, anim_decoder.sample_bone's NLERP, host doubles), for player.emdl;
 *   - tools/export_opening_actors.py OpeningClip (the stateful 001C8710/001C87C0 cursors and
 *     001CA0A0's unnormalized blend, every operation rounded to a float as its f32/add/mul do),
 *     for the clips the port's exporters re-bake at rate 1;
 *   - the playback of an EMPC clip under the EE float model (ee/ee_float.c: the pre-trimmed
 *     truncating sum, truncated product, DAZ/FTZ, saturation), for the door and pickup clips.
 * Matrices are column-major, m[col][row]. Plus the EMD3 header walk the chain steps share. */
#ifndef AB_ANIM_H
#define AB_ANIM_H
#include "ab.h"
#include "ab_model.h"

typedef struct { double m[4][4]; } ab_dmat;     /* host doubles (export_native) */
typedef struct { float m[4][4]; } ab_fmat;      /* float32 values */

/* ---- export_native: bake_id74_clips over a clip library with a leading directory ---- */
typedef struct {
    int nodes;                  /* palette nodes per frame */
    int32_t *parents;
    int nframes;
    ab_dmat *frames;            /* nframes x nodes */
    int nclips;
    struct { uint32_t id, first, count; double fps; } *clips;
    double fps;
} ab_bake;
/* the clips' frames concatenated: the first clip's frame-0 root translation is the shared origin;
   a clip whose root travels more than 3 units plays in place (strip_root_motion) */
void ab_bake_clips(ab_ctx *c, ab_view lib, const int *ids, int n, ab_bake *out);

/* ---- export_opening_actors.OpeningClip ---- */
typedef struct {
    ab_ckey *keys;
    int nk, quat, nv, index;
    float remaining, reciprocal, blend;
    float left[4], right[4], value[4], velocity[4];
} ab_ochan;
typedef struct {
    int bones, length;
    int32_t *parents;
    ab_ochan *rot, *trn, *scl;
} ab_oclip;
void ab_oclip_open(ab_ctx *c, ab_oclip *o, ab_view bank, size_t header);
/* OpeningClip.palette(): node 0 the identity, the others R(q) T S composed parent-first */
void ab_oclip_palette(ab_ctx *c, const ab_oclip *o, ab_fmat *out);
/* one frame at `dt` (every channel's advance, the last scale transition's hold flag freezing the
   clip's motion as the exporters' loops do) */
void ab_oclip_step(ab_ctx *c, ab_oclip *o, double dt);

/* the clip's key payload: per node, per channel (rotation, translation, scale), u32 count then
   (u16 time, u16 hold, f32 x4) per key; `checked` refuses a stream that does not run 0 .. 0xFFFF
   (export_player_clips.decoded_payload) */
void ab_oclip_tracks(ab_ctx *c, ab_buf *b, const ab_oclip *o, int checked, uint32_t clip);
/* export_player_pose_channels: the EMPC v1 bank of `ids` (directory words, unrounded) */
void ab_empc_build(ab_ctx *c, ab_view bank, const uint16_t *ids, size_t n, ab_buf *out);

/* ---- EMPC (assets/player_channels.empc) playback under the EE float model ---- */
typedef struct { uint16_t time, hold; float v[4]; } ab_pkey;
typedef struct { uint16_t id, duration; int16_t next; uint16_t blend; ab_pkey *keys[21][3]; uint32_t nkeys[21][3]; } ab_pclip;
typedef struct { int bones, nclips; int32_t parents[21]; ab_pclip *clips; } ab_pbank;
void ab_pbank_parse(ab_ctx *c, ab_view empc, ab_pbank *b);
typedef struct {
    const ab_pbank *bank;
    const ab_pclip *clip;
    float remaining;
    struct { uint32_t index; float remaining, reciprocal, fraction, velocity[3], value[3]; } cur[21][3];
} ab_pplay;
void ab_pplay_begin(ab_ctx *c, ab_pplay *p, const ab_pbank *b, unsigned clip);
/* the 22-slot palette (21 nodes + identity) of the current channels; fails when node 0 carries a
   translation (the door/pickup exporters' bridge refuses root motion) */
void ab_pplay_palette(ab_ctx *c, const ab_pplay *p, float out[22][16]);
void ab_pplay_advance(ab_ctx *c, ab_pplay *p);   /* em_player_pose_advance(rate 1, no freeze) */

/* ---- the EMD3 layout ---- */
typedef struct {
    uint32_t bones, verts, indices, frames, textures, flags, nclips;
    float fps;
    size_t clips_at, mesh_at, palette_at, texture_at;
} ab_emdl_hdr;
ab_emdl_hdr ab_emdl_parse(ab_ctx *c, ab_view d);
/* clip table entry i: id, first frame, frame count, fps */
void ab_emdl_clip(ab_view d, const ab_emdl_hdr *h, uint32_t i, uint32_t *id, uint32_t *first, uint32_t *count,
                  float *fps);

#endif
