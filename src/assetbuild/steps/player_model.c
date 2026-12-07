/* The player model chain (recipe steps player_native .. pickup_player_clips): player.emdl from the
 * skinned mesh, the held equipment and 54 baked clips, then the port's exporters' edits of it in
 * recipe order, and the two decoded clip banks beside it.
 *   player_native         the decomp's tools/export_native.py --attach --no-glow --clips ... --p2s
 *                         (the first level's rebuilt GS memory, as disc_textures builds it)
 *   player_clips          tools/export_player_clips.py (EMPX of the whole bank + the raw bank)
 *   player_pose_channels  tools/export_player_pose_channels.py (EMPC of 14 clips)
 *   player_stop_clips     tools/export_player_stop_clips.py (appends clips 4 and 5)
 *   elevator_clip, interaction_idle, panel_clip
 *                         tools/export_elevator_clip.py / export_interaction_idle.py /
 *                         export_panel_clip.py (OpeningClip's stateful cursors at rate 1)
 *   door_player_clips, pickup_player_clips
 *                         tools/export_door_player_clips.py / export_pickup_player_clips.py (the
 *                         EMPC clips played under the EE float model)
 * The exporters' capture proofs run only where the developer's captures exist; the bytes are the
 * same without them (docs/DISC_ONLY.md), and their build/ reports are not written. */
#include "../ab.h"
#include "../ab_anim.h"
#include "../ab_gsworld.h"
#include "../ab_model.h"
#include <math.h>
#include <string.h>

#define BANK_FILE "chunk28/f01_id3c.bin"
#define PLAYER_EMDL "player.emdl"
#define CHANNELS_EMPC "player_channels.empc"

/* the recipe's --clips list for player_native */
static const int NATIVE_CLIPS[] = {349, 2,   3,   69,  67,  75,  272, 273, 283, 51,  274, 275, 276, 277,
                                   278, 279, 280, 281, 282, 1,   267, 268, 269, 270, 271, 0,   450, 10,
                                   70,  68,  30,  31,  32,  33,  86,  87,  42,  92,  452, 455, 53,  54,
                                   94,  115, 375, 36,  44,  45,  46,  20,  71,  64,  65,  66};
/* export_props.ATTACHMENTS: (library model, skeleton node) */
static const uint32_t ATTACHMENTS[][2] = {{47, 4}, {48, 4}, {49, 4}, {50, 4}, {56, 4}, {64, 4}, {106, 14}};

static float pack_f32(ab_ctx *c, double x)
{
    float r = (float)x;
    if (isinf(r) && !isinf(x))
        ab_fail(c, "float too large to pack with f format");
    return r;
}

static void put_dmats(ab_ctx *c, ab_buf *b, const ab_dmat *m, int n)
{
    for (int i = 0; i < n; i++)
        for (int col = 0; col < 4; col++)
            for (int r = 0; r < 4; r++)
                ab_put_f32(b, pack_f32(c, m[i].m[col][r]));
}

static void put_identity(ab_buf *b)
{
    for (int k = 0; k < 16; k++)
        ab_put_f32(b, k % 5 == 0 ? 1.0f : 0.0f);
}

/* ---- player_native ---- */

void step_player_native(ab_ctx *c)
{
    ab_mesh m;
    ab_mesh_skinned(c, &m, ab_extract(c, "chunk28/f00_id3b.bin"));
    ab_mesh_attach_begin(&m);
    ab_view lib = ab_extract(c, "chunk27/f01_id37.bin");
    for (size_t i = 0; i < sizeof ATTACHMENTS / sizeof *ATTACHMENTS; i++)
        ab_mesh_attach(c, &m, lib, ATTACHMENTS[i][0], ATTACHMENTS[i][1]);
    ab_gsimg world = ab_fl_world(c, 11, 0, 0, 0);
    ab_mtexel *ent = ab_alloc(c, sizeof(ab_mtexel) * ((size_t)m.ntex + 1));
    ab_buf blob;
    ab_buf_init(&blob, c);
    ab_mesh_texels_lvl(c, &m, world.lm, ent, &blob);

    int nclips = (int)(sizeof NATIVE_CLIPS / sizeof *NATIVE_CLIPS);
    ab_bake bk;
    ab_bake_clips(c, ab_extract(c, BANK_FILE), NATIVE_CLIPS, nclips, &bk);
    float *pal = ab_alloc(c, sizeof(float) * 16 * (size_t)bk.nframes * (size_t)bk.nodes);
    for (size_t i = 0; i < (size_t)bk.nframes * (size_t)bk.nodes; i++)
        for (int col = 0; col < 4; col++)
            for (int r = 0; r < 4; r++)
                pal[i * 16 + (size_t)col * 4 + r] = pack_f32(c, bk.frames[i].m[col][r]);
    ab_emdl_clip_t *clips = ab_alloc(c, sizeof(ab_emdl_clip_t) * (size_t)nclips);
    for (int i = 0; i < nclips; i++)
        clips[i] = (ab_emdl_clip_t){bk.clips[i].id, bk.clips[i].first, bk.clips[i].count, (float)bk.clips[i].fps};
    ab_buf out;
    ab_buf_init(&out, c);
    ab_emdl_write(c, &out, &m, bk.parents, bk.nodes, bk.nodes, pal, bk.nframes, (float)bk.fps, clips, nclips, ent,
                  &blob, 0);
    ab_write_buf(c, PLAYER_EMDL, &out);
}

/* ---- the clip banks: EMPX (player_clips) and EMPC (player_pose_channels) ---- */

typedef struct {
    size_t header;
    int bones, frames, next, half6;
    uint32_t sections[3], events;
    int nevents;
    const uint8_t *event_pairs;
} facts_t;

/* export_player_clips.header_of: 001C6120's directory word, rounded down to a word */
static size_t header_of(ab_ctx *c, ab_view bank, uint32_t clip)
{
    int32_t w = (int32_t)ab_u32(c, bank, 4 + 4 * (size_t)(clip & 0x7FFF));
    int32_t at = (w >> 2) * 4;
    if (at < 0)
        ab_fail(c, "clip %#x: header at a negative offset", clip);
    return (size_t)at;
}

static facts_t clip_facts(ab_ctx *c, ab_view bank, uint32_t clip)
{
    facts_t f;
    memset(&f, 0, sizeof f);
    f.header = header_of(c, bank, clip);
    f.bones = ab_u16(c, bank, f.header);
    f.frames = ab_u16(c, bank, f.header + 2);
    f.next = (int16_t)ab_u16(c, bank, f.header + 4);
    f.half6 = (int16_t)ab_u16(c, bank, f.header + 6);
    for (int k = 0; k < 3; k++)
        f.sections[k] = ab_u32(c, bank, f.header + 8 + 4 * (size_t)k);
    f.events = ab_u32(c, bank, f.header + 0x14);
    if (f.events) {
        int count = (int16_t)ab_u16(c, bank, f.header + f.events);
        f.nevents = count > 0 ? count : 0;
        f.event_pairs = ab_sub(c, bank, f.header + f.events + 4, 4 * (size_t)f.nevents).p;
    }
    return f;
}

/* clip_extent: every key stream reaches its 0xFFFF record inside the bank */
static void clip_extent(ab_ctx *c, ab_view bank, uint32_t clip, const facts_t *f)
{
    if (f->header + 0x20 + 4 * (size_t)f->bones > bank.n)
        ab_fail(c, "clip %#x: extent outside the bank", clip);
    for (int s = 0; s < 3; s++) {
        size_t table = f->header + f->sections[s];
        if (table + 4 * (size_t)f->bones > bank.n)
            ab_fail(c, "clip %#x: extent outside the bank", clip);
        for (int b = 0; b < f->bones; b++) {
            size_t rec = table + ab_u32(c, bank, table + 4 * (size_t)b);
            for (;;) {
                if (rec + 12 > bank.n)
                    ab_fail(c, "clip %#x: key stream leaves the bank", clip);
                if (ab_rd_u16(bank.p + rec + 10) == 0xFFFF)
                    break;
                rec += 12;
            }
        }
    }
}

static const uint16_t ROUTE_CLIPS[] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x42, 0x45, 0x47, 0x15C, 0x5E,
                                       0x60, 0x61, 0x65, 0x69, 0x6B, 0x6E, 0x70, 0x73, 0x77, 0x78, 0x79,
                                       0x8C, 0xE3, 0xE6, 0xE8, 0xEA, 0xF0, 0x156, 0x164, 0x165, 0x166,
                                       /* EXIT */ 0x4B, 0x4D, 0x4E, /* CHAIN */ 0x5F, 0x72,
                                       /* PRIOR */ 0x40, 0x41, 0x43, 0x15D};

static int first_level(uint32_t clip)
{
    for (size_t i = 0; i < sizeof ROUTE_CLIPS / sizeof *ROUTE_CLIPS; i++)
        if (ROUTE_CLIPS[i] == clip)
            return 1;
    return 0;
}

void step_player_clips(ab_ctx *c)
{
    ab_view bank = ab_extract(c, BANK_FILE);
    uint32_t count = ab_u32(c, bank, 0);
    facts_t *facts = ab_alloc(c, sizeof(facts_t) * ((size_t)count + 1));
    for (uint32_t i = 0; i < count; i++) {
        facts[i] = clip_facts(c, bank, i);
        clip_extent(c, bank, i, &facts[i]);
        if (facts[i].next != -1 && facts[i].next != -2 && !(facts[i].next >= 0 && (uint32_t)facts[i].next < count))
            ab_fail(c, "clip %#x: follow-on %d outside the bank", i, facts[i].next);
    }
    /* the first-level list is closed under the bank's follow-on links */
    for (uint32_t i = 0; i < count; i++)
        if (first_level(i) && facts[i].next >= 0 && !first_level((uint32_t)facts[i].next))
            ab_fail(c, "first-level list not chain-closed: %#x", i);

    ab_buf body;
    ab_buf_init(&body, c);
    int32_t parents[21];
    size_t *tracks_at = ab_alloc(c, sizeof(size_t) * 2 * ((size_t)count + 1));
    for (uint32_t i = 0; i < count; i++) {
        const facts_t *f = &facts[i];
        if (f->bones != 21)
            ab_fail(c, "clip %#x: %d nodes", i, f->bones);
        ab_oclip o;
        ab_oclip_open(c, &o, bank, f->header);
        if (i == 0)
            memcpy(parents, o.parents, sizeof parents);
        else if (memcmp(parents, o.parents, sizeof parents))
            ab_fail(c, "clip %#x: hierarchy differs from the bank's first clip", i);
        ab_put_u16(&body, i);
        ab_put_u16(&body, (unsigned)f->frames);
        ab_put_i16(&body, f->next);
        ab_put_i16(&body, f->half6);
        ab_put_u32(&body, (uint32_t)f->nevents);
        ab_put(&body, f->event_pairs, 4 * (size_t)f->nevents);
        tracks_at[2 * i] = body.n;
        ab_oclip_tracks(c, &body, &o, 1, i);
        tracks_at[2 * i + 1] = body.n;
    }
    /* the clips shared with player_channels.empc decode identically (when it exists already) */
    if (ab_out_exists(c, CHANNELS_EMPC)) {
        ab_view e = ab_read_out(c, CHANNELS_EMPC);
        uint32_t bones = ab_u32(c, e, 8), n = ab_u32(c, e, 12);
        size_t at = 16 + 4 * (size_t)bones;
        for (uint32_t k = 0; k < n; k++) {
            uint32_t cid = ab_u16(c, e, at);
            size_t start = at + 8;
            at = start;
            for (uint32_t t = 0; t < bones * 3; t++)
                at += 4 + 20 * (size_t)ab_u32(c, e, at);
            if (cid < count && (at - start != tracks_at[2 * cid + 1] - tracks_at[2 * cid] ||
                                memcmp(e.p + start, body.p + tracks_at[2 * cid], at - start)))
                ab_fail(c, "clip %#x decodes differently from assets/player_channels.empc", cid);
        }
    }
    ab_buf out;
    ab_buf_init(&out, c);
    ab_put(&out, "EMPX", 4);
    ab_put_u32(&out, 1);
    ab_put_u32(&out, 21);
    ab_put_u32(&out, count);
    ab_put_u32(&out, count);
    for (int b = 0; b < 21; b++)
        ab_put_i32(&out, parents[b]);
    ab_put(&out, body.p, body.n);
    ab_write_buf(c, "player_clips_full.empx", &out);
    ab_write(c, "player_clips_full.bank", bank.p, bank.n);
}

static const uint16_t EMPC_CLIPS[] = {0, 1, 2, 3, 4, 5, 0x40, 0x41, 0x42, 0x43, 0x45, 0x47, 0x15C, 0x15D};

void step_player_pose_channels(ab_ctx *c)
{
    ab_buf out;
    ab_buf_init(&out, c);
    ab_empc_build(c, ab_extract(c, BANK_FILE), EMPC_CLIPS, sizeof EMPC_CLIPS / sizeof *EMPC_CLIPS, &out);
    ab_write_buf(c, CHANNELS_EMPC, &out);
}

/* ---- the edits of player.emdl ---- */

static ab_emdl_hdr player_hdr(ab_ctx *c, ab_view d)
{
    ab_emdl_hdr h = ab_emdl_parse(c, d);
    if (h.bones != 22 || h.flags != 0)
        ab_fail(c, "player.emdl: %u palette slots, flags %u", h.bones, h.flags);
    return h;
}

static int find_clip(ab_view d, const ab_emdl_hdr *h, uint32_t id, uint32_t *first, uint32_t *count, float *fps)
{
    int found = 0;
    for (uint32_t i = 0; i < h->nclips; i++) {
        uint32_t cid, f, n;
        float r;
        ab_emdl_clip(d, h, i, &cid, &f, &n, &r);
        if (cid == id) {
            found++;
            *first = f;
            *count = n;
            *fps = r;
        }
    }
    return found;
}

void step_player_stop_clips(ab_ctx *c)
{
    ab_view d = ab_read_out(c, PLAYER_EMDL);
    ab_emdl_hdr h = player_hdr(c, d);
    uint32_t id0, first0, count0;
    float fps0;
    ab_emdl_clip(d, &h, 0, &id0, &first0, &count0, &fps0);
    uint32_t f, n;
    float r;
    if (find_clip(d, &h, 4, &f, &n, &r) || find_clip(d, &h, 5, &f, &n, &r))
        ab_fail(c, "Stop clips already exist; refusing duplicate or partial append");
    int ids[3] = {(int)id0, 4, 5};
    ab_bake bk;
    ab_bake_clips(c, ab_extract(c, BANK_FILE), ids, 3, &bk);
    for (int b = 0; b < 22; b++) {
        int32_t want = b < 21 ? (bk.parents[b] >= 0 && bk.parents[b] < 21 ? bk.parents[b] : -1) : -1;
        if ((int32_t)ab_rd_u32(d.p + 36 + 4 * (size_t)b) != want)
            ab_fail(c, "Rig parent mismatch");
    }
    ab_buf baked;
    ab_buf_init(&baked, c);
    for (int fr = 0; fr < bk.nframes; fr++) {
        put_dmats(c, &baked, bk.frames + (size_t)fr * bk.nodes, bk.nodes);
        put_identity(&baked);
    }
    if (bk.clips[0].count != count0)
        ab_fail(c, "the first clip's frame count differs");
    size_t firstbytes = (size_t)bk.clips[0].count * h.bones * 64, orig = h.palette_at + (size_t)first0 * h.bones * 64;
    if (orig + firstbytes > d.n || memcmp(baked.p, d.p + orig, firstbytes))
        ab_fail(c, "Existing origin/pose bake differs; do not mix rigs or transforms");
    if (bk.clips[1].count != 20 || bk.clips[2].count != 10)
        ab_fail(c, "Original stop clip length mismatch");
    ab_buf out;
    ab_buf_init(&out, c);
    ab_put(&out, d.p, 36);
    ab_set_u32(&out, 16, h.frames + 30);
    ab_set_u32(&out, 32, h.nclips + 2);
    ab_put(&out, d.p + 36, h.mesh_at - 36);
    for (int i = 1; i < 3; i++) {
        ab_put_u32(&out, bk.clips[i].id);
        ab_put_u32(&out, h.frames + bk.clips[i].first - bk.clips[0].count);
        ab_put_u32(&out, bk.clips[i].count);
        ab_put_f32(&out, (float)bk.clips[i].fps);
    }
    ab_put(&out, d.p + h.mesh_at, h.texture_at - h.mesh_at);
    ab_put(&out, baked.p + firstbytes, baked.n - firstbytes);
    ab_put(&out, d.p + h.texture_at, d.n - h.texture_at);
    ab_write_buf(c, PLAYER_EMDL, &out);
}

/* OpeningClip baked at rate 1: `length` palettes (21 nodes + the identity) */
static ab_buf oclip_bake(ab_ctx *c, ab_oclip *o)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_fmat *pal = ab_alloc(c, sizeof(ab_fmat) * (size_t)o->bones);
    for (int frame = 0; frame < o->length; frame++) {
        for (int k = 0; k < 3; k++)
            if (o->trn[0].value[k] != 0)
                ab_fail(c, "Unexpected root motion");
        ab_oclip_palette(c, o, pal);
        for (int i = 0; i < o->bones; i++)
            for (int col = 0; col < 4; col++)
                for (int r = 0; r < 4; r++)
                    ab_put_f32(&b, pal[i].m[col][r]);
        put_identity(&b);
        ab_oclip_step(c, o, 1.0);
    }
    return b;
}

static void check_parents(ab_ctx *c, ab_view d, const ab_oclip *o)
{
    for (int b = 0; b < 22; b++)
        if ((int32_t)ab_rd_u32(d.p + 36 + 4 * (size_t)b) != (b < o->bones ? o->parents[b] : -1))
            ab_fail(c, "player.emdl's parents differ from the clip's");
}

/* export_elevator_clip / export_interaction_idle: replace clip `id`'s palettes in place */
static void replace_oclip(ab_ctx *c, uint32_t id, int length, int check_tail)
{
    ab_view bank = ab_extract(c, BANK_FILE);
    size_t header = ab_u32(c, bank, 4 + 4 * (size_t)id);
    ab_oclip o;
    ab_oclip_open(c, &o, bank, header);
    if (o.bones != 21 || o.length != length)
        ab_fail(c, "clip %#x: %d nodes, %d frames", id, o.bones, o.length);
    if (check_tail && ((int16_t)ab_u16(c, bank, header + 4) != -2 || ab_u32(c, bank, header + 0x14)))
        ab_fail(c, "clip %#x: follow-on or event table", id);
    ab_buf rep = oclip_bake(c, &o);
    ab_view d = ab_read_out(c, PLAYER_EMDL);
    ab_emdl_hdr h = player_hdr(c, d);
    check_parents(c, d, &o);
    uint32_t first, count;
    float fps;
    if (find_clip(d, &h, id, &first, &count, &fps) != 1 || count != (uint32_t)length || fps != 60.0f)
        ab_fail(c, "player.emdl: clip %#x entry", id);
    if (first + count > h.frames)
        ab_fail(c, "player.emdl: clip %#x past the palette", id);
    for (uint32_t i = 0; i < h.nclips; i++) {
        uint32_t cid, f, n;
        float r;
        ab_emdl_clip(d, &h, i, &cid, &f, &n, &r);
        if (cid != id && !(f + n <= first || f >= first + count))
            ab_fail(c, "Overlapping clip");
    }
    size_t start = h.palette_at + (size_t)first * h.bones * 64;
    if (rep.n != (size_t)count * h.bones * 64 || start + rep.n > h.texture_at)
        ab_fail(c, "clip %#x: replacement size", id);
    ab_buf out;
    ab_buf_init(&out, c);
    ab_put(&out, d.p, d.n);
    memcpy(out.p + start, rep.p, rep.n);
    ab_write_buf(c, PLAYER_EMDL, &out);
}

void step_elevator_clip(ab_ctx *c) { replace_oclip(c, 0x47, 200, 1); }
void step_interaction_idle(ab_ctx *c) { replace_oclip(c, 0, 80, 0); }

void step_panel_clip(ab_ctx *c)
{
    const uint32_t id = 348;
    ab_view bank = ab_extract(c, BANK_FILE);
    size_t header = ab_u32(c, bank, 4 + 4 * (size_t)id);
    ab_oclip o;
    ab_oclip_open(c, &o, bank, header);
    if (o.bones != 21 || o.length != 121 || (int16_t)ab_u16(c, bank, header + 4) != -2 ||
        ab_u32(c, bank, header + 0x14))
        ab_fail(c, "clip 0x15c: header");
    ab_buf added = oclip_bake(c, &o);
    ab_view d = ab_read_out(c, PLAYER_EMDL);
    ab_emdl_hdr h = player_hdr(c, d);
    check_parents(c, d, &o);
    uint32_t first, count;
    float fps;
    int have = find_clip(d, &h, id, &first, &count, &fps);
    if (have) {
        size_t at = h.palette_at + (size_t)first * h.bones * 64;
        if (have != 1 || count != 121 || fps != 60.0f || at + added.n > d.n || memcmp(d.p + at, added.p, added.n))
            ab_fail(c, "Existing15C differs; refusing overwrite");
        return;     /* already present and identical: the Python leaves the file as it is */
    }
    ab_buf out;
    ab_buf_init(&out, c);
    ab_put(&out, d.p, 36);
    ab_set_u32(&out, 16, h.frames + 121);
    ab_set_u32(&out, 32, h.nclips + 1);
    ab_put(&out, d.p + 36, h.mesh_at - 36);
    ab_put_u32(&out, id);
    ab_put_u32(&out, h.frames);
    ab_put_u32(&out, 121);
    ab_put_f32(&out, 60.0f);
    ab_put(&out, d.p + h.mesh_at, h.texture_at - h.mesh_at);
    ab_put(&out, added.p, added.n);
    ab_put(&out, d.p + h.texture_at, d.n - h.texture_at);
    ab_write_buf(c, PLAYER_EMDL, &out);
}

/* export_door_player_clips / export_pickup_player_clips: each clip's palettes from the EMPC bank */
static void replace_pclips(ab_ctx *c, const uint32_t (*clips)[2], int n, int frames)
{
    ab_view bank = ab_extract(c, BANK_FILE), elf = ab_elf(c);
    for (int i = 0; i < n; i++) {
        uint32_t clip = clips[i][0], address = clips[i][1];
        if (ab_u32(c, bank, 4 + 4 * (size_t)clip) != address || ab_u16(c, bank, address) != 21 ||
            ab_u16(c, bank, address + 2) != frames || (int16_t)ab_u16(c, bank, address + 4) != -2 ||
            ab_u16(c, bank, address + 6) != 0 || ab_u32(c, bank, address + 20) != 0)
            ab_fail(c, "clip %#x: the bank header is not the checked one", clip);
        size_t row = 0x248C90 + (size_t)clip * 12 - 0x100000 + 0x300;
        for (int k = 0; k < 4; k++)
            if (ab_u16(c, elf, row + 2 * (size_t)k))
                ab_fail(c, "clip %#x: release flags", clip);
        if (ab_f32(c, elf, row + 8) != 1.0f)
            ab_fail(c, "clip %#x: rate", clip);
    }
    ab_view d = ab_read_out(c, PLAYER_EMDL);
    ab_emdl_hdr h = player_hdr(c, d);
    ab_pbank pb;
    ab_pbank_parse(c, ab_read_out(c, CHANNELS_EMPC), &pb);
    for (int b = 0; b < 22; b++)
        if ((int32_t)ab_rd_u32(d.p + 36 + 4 * (size_t)b) != (b < 21 ? pb.parents[b] : -1))
            ab_fail(c, "player.emdl's parents differ from player_channels.empc's");
    ab_buf out;
    ab_buf_init(&out, c);
    ab_put(&out, d.p, d.n);
    for (int i = 0; i < n; i++) {
        uint32_t clip = clips[i][0], first, count;
        float fps;
        if (find_clip(d, &h, clip, &first, &count, &fps) != 1 || count != (uint32_t)frames || fps != 60.0f)
            ab_fail(c, "player.emdl: clip %#x entry", clip);
        if (first + count > h.frames)
            ab_fail(c, "player.emdl: clip %#x past the palette", clip);
        for (uint32_t k = 0; k < h.nclips; k++) {
            uint32_t cid, f, nn;
            float r;
            ab_emdl_clip(d, &h, k, &cid, &f, &nn, &r);
            if (cid != clip && !(f + nn <= first || f >= first + count))
                ab_fail(c, "Overlapping clip");
        }
        ab_pplay p;
        ab_pplay_begin(c, &p, &pb, clip);
        size_t at = h.palette_at + (size_t)first * h.bones * 64;
        for (uint32_t fr = 0; fr < count; fr++) {
            float pal[22][16];
            ab_pplay_palette(c, &p, pal);
            ab_pplay_advance(c, &p);
            memcpy(out.p + at, pal, sizeof pal);
            at += sizeof pal;
        }
        if (at > h.texture_at)
            ab_fail(c, "clip %#x: past the palette", clip);
    }
    ab_write_buf(c, PLAYER_EMDL, &out);
}

void step_door_player_clips(ab_ctx *c)
{
    static const uint32_t CLIPS[][2] = {{0x43, 0x57AF0}, {0x45, 0x5D320}};
    replace_pclips(c, CLIPS, 2, 150);
}

void step_pickup_player_clips(ab_ctx *c)
{
    static const uint32_t CLIPS[][2] = {{0x40, 0x543F0}, {0x41, 0x55530}, {0x42, 0x56810}};
    replace_pclips(c, CLIPS, 3, 45);
}
