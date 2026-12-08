/* Model banks:
 *   world_models     tools/export_world_models.py: the AREA11 world model bank (*D_0028A59C) as EMWM
 *                    and its index (the disc path: no captured RAM to verify, so `verified` and the
 *                    captured behaviours are empty and the placed behaviours are the REQUIRED ones)
 *   roger_banks      tools/export_roger_banks.py: the resource table and the regions Roger's owner
 *                    reads, as EMRS (its build/roger_banks receipt is not written)
 *   player_shadow, roger_shadow, npcNN_shadow
 *                    the decomp's tools/export_shadow_proxy.py --kind K: chunk03's file id K through
 *                    export_native.py with player.emdl's clip list, untextured */
#include "../ab.h"
#include "../ab_anim.h"
#include "../ab_model.h"
#include "../ab_restab.h"
#include "../ab_texsrc.h"
#include <stdlib.h>
#include <string.h>

/* ---- world_models ---- */

#define WM_TABLE_OFFSET 0x123000u
#define WM_TABLE_ADDRESS 0x01335F40u
#define PLACEMENT 0x0082A3C0u
#define OVERLAY_ARENA 0x00823500u
#define RECORD 40u

static const uint32_t REQUIRED[] = {0x001551B0, 0x00156620, 0x00827630, 0x00823FF0, 0x00827B10, 0x00825940, 0x00827490};

typedef struct { uint32_t id, offset, blocks, bones, radius; size_t bytes; } wmodel;

static int cmp_str(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }
static int cmp_off(const void *a, const void *b)
{
    const wmodel *x = a, *y = b;
    return x->offset < y->offset ? -1 : x->offset > y->offset;
}

void step_world_models(ab_ctx *c)
{
    ab_view cat = ab_chunk15(c);
    uint32_t count = ab_u32(c, cat, WM_TABLE_OFFSET);
    if (count == 0 || count >= 64)
        ab_fail(c, "table word 0 = %u: not the AREA11 model table", count);
    wmodel *m = ab_alloc(c, sizeof(wmodel) * count);
    size_t span = 0;
    for (uint32_t id = 0; id < count; id++) {
        int32_t w = (int32_t)ab_u32(c, cat, WM_TABLE_OFFSET + 4 + 4 * (size_t)id);
        int32_t off = (w >> 2) * 4;
        if (off < (int32_t)(4 + 4 * count))
            ab_fail(c, "model %#04x: offset %#x inside the table", id, off);
        m[id].id = id;
        m[id].offset = (uint32_t)off;
        m[id].blocks = ab_model_record(c, cat, WM_TABLE_OFFSET + (size_t)off, (int)id, &m[id].bytes);
        m[id].bones = ab_u32(c, cat, WM_TABLE_OFFSET + (size_t)off + 8);
        m[id].radius = ab_u32(c, cat, WM_TABLE_OFFSET + (size_t)off + 0x20);
        if (m[id].offset + m[id].bytes > span)
            span = m[id].offset + m[id].bytes;
    }
    wmodel *ord = ab_alloc(c, sizeof(wmodel) * count);
    memcpy(ord, m, sizeof(wmodel) * count);
    qsort(ord, count, sizeof *ord, cmp_off);   /* the offsets are distinct (no overlap below) */
    for (uint32_t i = 0; i + 1 < count; i++)
        if (ord[i].offset + ord[i].bytes > ord[i + 1].offset)
            ab_fail(c, "models %#04x and %#04x overlap", ord[i].id, ord[i + 1].id);
    ab_view bytes = ab_sub(c, cat, WM_TABLE_OFFSET, span);

    ab_restab t;
    ab_restab_build(c, &t, 11, 0, -1);
    if (t.words[0x43] != WM_TABLE_ADDRESS)
        ab_fail(c, "D_0028A490[0x43] from the disc is %#x, not %#x", t.words[0x43], WM_TABLE_ADDRESS);

    ab_buf out;
    ab_buf_init(&out, c);
    ab_put(&out, "EMWM", 4);
    ab_put_u32(&out, 1);
    ab_put_u32(&out, WM_TABLE_ADDRESS);
    ab_put_u32(&out, (uint32_t)span);
    ab_put_u32(&out, count);
    ab_put_zero(&out, 12);
    ab_put(&out, bytes.p, bytes.n);
    ab_write_buf(c, "scene_snow/world_models.emwm", &out);

    /* the placement table: (behaviour, model id) per record until the 0xFF terminator */
    ab_view ov = ab_extract(c, "OVERLAY/AREA11.BIN");
    uint32_t pb[256], pid[256];
    int np = 0;
    for (uint32_t i = 0; i < 256; i++) {
        size_t rec = PLACEMENT - OVERLAY_ARENA + RECORD * i;
        if (rec + RECORD > ov.n || ov.p[rec] == 0xFF)
            break;
        pb[np] = ab_rd_u32(ov.p + rec + 36);
        pid[np++] = ab_rd_u16(ov.p + rec + 4);
    }
    ab_json *j = ab_j_obj(c);
    ab_j_set(j, "table_address", ab_j_str(c, ab_fmt(c, "0x%x", WM_TABLE_ADDRESS)));
    ab_j_set(j, "count", ab_j_int(c, count));
    ab_j_set(j, "span_bytes", ab_j_int(c, (int64_t)span));
    ab_j_set(j, "span_sha256", ab_j_str(c, ab_sha256_hex(c, bytes.p, bytes.n)));
    ab_json *models = ab_j_arr(c);
    for (uint32_t id = 0; id < count; id++) {
        ab_json *e = ab_j_obj(c);
        ab_j_set(e, "id", ab_j_str(c, ab_fmt(c, "0x%x", id)));
        ab_j_set(e, "offset", ab_j_str(c, ab_fmt(c, "0x%x", m[id].offset)));
        ab_j_set(e, "address", ab_j_str(c, ab_fmt(c, "0x%x", WM_TABLE_ADDRESS + m[id].offset)));
        ab_j_set(e, "blocks", ab_j_int(c, m[id].blocks));
        ab_j_set(e, "bones", ab_j_int(c, m[id].bones));
        ab_j_set(e, "bytes", ab_j_int(c, (int64_t)m[id].bytes));
        ab_j_set(e, "radius_bits", ab_j_str(c, ab_fmt(c, "0x%x", m[id].radius)));
        const char *names[sizeof REQUIRED / sizeof *REQUIRED];
        int nn = 0;
        for (size_t r = 0; r < sizeof REQUIRED / sizeof *REQUIRED; r++) {
            int placed = 0;
            for (int k = 0; k < np; k++)
                if (pb[k] == REQUIRED[r] && pid[k] == id)
                    placed = 1;
            if (placed)
                names[nn++] = ab_fmt(c, "0x%x", REQUIRED[r]);
        }
        qsort(names, (size_t)nn, sizeof *names, cmp_str);
        ab_json *pl = ab_j_arr(c);
        for (int k = 0; k < nn; k++)
            ab_j_push(pl, ab_j_str(c, names[k]));
        ab_j_set(e, "placed_behaviours", pl);
        ab_j_set(e, "captured_behaviours", ab_j_arr(c));
        ab_j_push(models, e);
    }
    ab_j_set(j, "models", models);
    ab_j_set(j, "verified", ab_j_arr(c));
    ab_buf jb;
    ab_buf_init(&jb, c);
    ab_json_dump(&jb, j, 1, 0);
    ab_puts(&jb, "\n");
    ab_write_buf(c, "scene_snow/world_models.json", &jb);
}

/* ---- roger_banks ---- */

#define RB_TABLE 0x0028A490u
#define BANK_4A_AT 0x10E000u
#define BANK_96_AT 0x41000u
#define MODEL_AT 0x35000u
#define FACE_AT 0x86000u
#define FADE_MODEL 0x16u

static const uint32_t SPANS[][3] = {
    /* first, last, library (shot, break and AREA01 pickup spans: no pose host maps them) */
    {0x06, 0x11, 1}, {0x19, 0x19, 1}, {0x2F, 0x3D, 0}, {0x40, 0x40, 0}, {0x67, 0x7A, 0},   /* EQUIPMENT */
    {0x1C, 0x1C, 1}, {0x1E, 0x1E, 1}, {0x1F, 0x22, 1},                                     /* BREAK */
    {0x4D, 0x4D, 1}, {0x58, 0x58, 1},                                                      /* AREA01 pickups */
};

typedef struct { uint32_t address; ab_view data; uint32_t writable, library; } region;

static size_t block_model_size(ab_ctx *c, ab_view d, size_t off)
{
    uint32_t blocks = ab_u32(c, d, off), qwc = ab_u32(c, d, off + 4), bones = ab_u32(c, d, off + 8),
             skel = ab_u32(c, d, off + 12);
    if (blocks < 1 || qwc != blocks * 0x82 || bones > 0xFF || skel != 0x40 + 16 * qwc)
        ab_fail(c, "the library model at +%#zx is not a block model", off);
    return skel + 0x50 * (size_t)bones;
}

static int cmp_region(const void *a, const void *b)
{
    const region *x = a, *y = b;
    return x->address < y->address ? -1 : x->address > y->address;
}

void step_roger_banks(ab_ctx *c)
{
    ab_restab t;
    ab_restab_build(c, &t, 11, 0, -1);
    const uint32_t *table = t.words;
    ab_view f12 = ab_extract(c, "chunk15/f12_id44.bin"), f18 = ab_extract(c, "chunk15/f18_id94.bin");
    ab_view f37 = ab_extract(c, "chunk27/f01_id37.bin"), f16 = ab_extract(c, "chunk03/f16_id18.bin");
    ab_view door = ab_extract(c, "chunk27/f02_id39.bin");
    uint32_t base12 = table[0x4A] - BANK_4A_AT;
    if (table[0x96] != base12 + BANK_96_AT)
        ab_fail(c, "D_0028A490[0x96] is not bank 0x96 of the file that holds bank 0x4A");
    if ((uint32_t)(table[0x4D] - base12) >= f12.n || table[0x4D] < base12 + BANK_96_AT)
        ab_fail(c, "D_0028A490[0x4D] lies outside the exported bank region");
    uint32_t base18 = table[0x47] - MODEL_AT;
    if (table[0x88] != base18 + FACE_AT)
        ab_fail(c, "D_0028A490[0x88] is not the face resource of Roger's model file");
    uint32_t global = table[0x37], count = ab_u32(c, f37, 0);
    size_t nspans = sizeof SPANS / sizeof *SPANS;
    uint32_t maxlast = 0;
    for (size_t i = 0; i < nspans; i++)
        if (SPANS[i][1] > maxlast)
            maxlast = SPANS[i][1];
    if (count == 0 || count >= 0x400 || maxlast >= count)
        ab_fail(c, "chunk27/f01_id37.bin: table word 0 = %u", count);
    region r[32];
    int n = 0;
    if (BANK_96_AT > f12.n)
        ab_fail(c, "chunk15/f12_id44.bin is shorter than bank 0x96's offset");
    r[n++] = (region){base12 + BANK_96_AT, ab_sub(c, f12, BANK_96_AT, f12.n - BANK_96_AT), 0, 0};
    r[n++] = (region){base18, f18, 0, 0};
    r[n++] = (region){global, ab_sub(c, f37, 0, 4 + 4 * (size_t)count), 0, 0};
    r[n++] = (region){table[0x18], f16, 0, 0};
    r[n++] = (region){table[0x39], door, 0, 1};     /* the door bank: borrowed explicitly */
    for (size_t i = 0; i < nspans; i++) {
        uint32_t first = SPANS[i][0], last = SPANS[i][1];
        size_t offs[64];
        int no = 0;
        for (uint32_t k = first; k <= last; k++) {
            int32_t w = (int32_t)ab_u32(c, f37, 4 + 4 * (size_t)k);
            offs[no] = (size_t)((w >> 2) * 4);
            if (no && offs[no] < offs[no - 1])
                ab_fail(c, "the equipment models %#x..%#x are not in file order", first, last);
            no++;
        }
        size_t start = offs[0], end = offs[no - 1] + block_model_size(c, f37, offs[no - 1]);
        for (int k = 0; k < no; k++)
            if (offs[k] + block_model_size(c, f37, offs[k]) > end)
                ab_fail(c, "the equipment model at +%#zx leaves its span", offs[k]);
        r[n++] = (region){global + (uint32_t)start, ab_sub(c, f37, start, end - start), 0, SPANS[i][2]};
    }
    int32_t fw = (int32_t)ab_u32(c, f37, 4 + 4 * FADE_MODEL);
    size_t fade_off = (size_t)((fw >> 2) * 4);
    ab_view fade = ab_sub(c, f37, fade_off, block_model_size(c, f37, fade_off));
    r[n++] = (region){global + (uint32_t)fade_off, fade, 1, 1};
    uint32_t fade_blocks = ab_u32(c, fade, 0);
    if (fade_blocks && 0x40 + 0x820 * (size_t)(fade_blocks - 1) + 0x10 + 0x40 * 31 + 0x20 + 15 >= fade.n)
        ab_fail(c, "the model 0x16 weight entries leave the model");
    /* a region address shared with the door bank or an earlier span takes its library flag too
       (the Python keys the flag by address) */
    for (int i = 0; i < n; i++)
        for (int k = 0; k < n; k++)
            if (r[k].library && r[k].address == r[i].address)
                r[i].library = 1;
    region *ord = ab_alloc(c, sizeof(region) * (size_t)n);
    memcpy(ord, r, sizeof(region) * (size_t)n);
    qsort(ord, (size_t)n, sizeof *ord, cmp_region);
    for (int i = 0; i + 1 < n; i++)
        if (ord[i].address + ord[i].data.n > ord[i + 1].address)
            ab_fail(c, "regions %#x and %#x overlap", ord[i].address, ord[i + 1].address);
    ab_buf out;
    ab_buf_init(&out, c);
    ab_put(&out, "EMRS", 4);
    ab_put_u32(&out, 2);
    ab_put_u32(&out, RB_TABLE);
    ab_put_u32(&out, AB_RT_WORDS);
    ab_put_u32(&out, (uint32_t)n);
    ab_put_zero(&out, 12);
    for (int i = 0; i < AB_RT_WORDS; i++)
        ab_put_u32(&out, table[i]);
    for (int i = 0; i < n; i++) {
        ab_put_u32(&out, r[i].address);
        ab_put_u32(&out, (uint32_t)r[i].data.n);
        ab_put_u32(&out, r[i].writable);
        ab_put_u32(&out, r[i].library || r[i].writable);
        ab_put(&out, r[i].data.p, r[i].data.n);
    }
    ab_write_buf(c, "scene_snow/roger/resources.emrs", &out);
}

/* ---- the shadow proxies ---- */

void step_shadow_proxy(ab_ctx *c)
{
    const char *name = ab_step_name(c);
    unsigned kind;
    if (!strcmp(name, "player_shadow"))
        kind = 0x28;
    else if (!strcmp(name, "roger_shadow"))
        kind = 0x29;
    else if (!strncmp(name, "npc", 3) && sscanf(name + 3, "%2x", &kind) == 1)
        ;
    else
        ab_fail(c, "step %s names no shadow kind", name);
    ab_mesh m;
    /* the strip's own triangle order (export_shadow_proxy.py --strip-order): the port's GS list
       then equals the original's kicked strip vertex for vertex (FINISH_LINE.md L15) */
    ab_mesh_skinned_order(c, &m, ab_extract(c, ab_fmt(c, "chunk03/f%02u_id%02x.bin", kind - 8, kind)), 1);
    if (m.ntex)
        ab_fail(c, "the proxy mesh is drawn untextured; got textures");
    ab_view player = ab_read_out(c, "player.emdl");
    ab_emdl_hdr ph = ab_emdl_parse(c, player);
    if (!ph.nclips)
        ab_fail(c, "player.emdl has no clip table");
    int *ids = ab_alloc(c, sizeof(int) * ph.nclips);
    for (uint32_t i = 0; i < ph.nclips; i++) {
        uint32_t id, first, count;
        float fps;
        ab_emdl_clip(player, &ph, i, &id, &first, &count, &fps);
        ids[i] = (int)id;
    }
    ab_bake bk;
    ab_bake_clips(c, ab_extract(c, "chunk28/f01_id3c.bin"), ids, (int)ph.nclips, &bk);
    float *pal = ab_alloc(c, sizeof(float) * 16 * (size_t)bk.nframes * (size_t)bk.nodes);
    for (size_t i = 0; i < (size_t)bk.nframes * (size_t)bk.nodes; i++)
        for (int col = 0; col < 4; col++)
            for (int r = 0; r < 4; r++)
                pal[i * 16 + (size_t)col * 4 + r] = (float)bk.frames[i].m[col][r];
    ab_emdl_clip_t *clips = ab_alloc(c, sizeof(ab_emdl_clip_t) * ph.nclips);
    for (uint32_t i = 0; i < ph.nclips; i++)
        clips[i] = (ab_emdl_clip_t){bk.clips[i].id, bk.clips[i].first, bk.clips[i].count, (float)bk.clips[i].fps};
    /* the layout check against player.emdl (palette slots, frames, every clip's id/first/count) */
    if ((uint32_t)bk.nodes + 1 != ph.bones || (uint32_t)bk.nframes != ph.frames)
        ab_fail(c, "clip/palette layout differs from player.emdl");
    for (uint32_t i = 0; i < ph.nclips; i++) {
        uint32_t id, first, count;
        float fps;
        ab_emdl_clip(player, &ph, i, &id, &first, &count, &fps);
        if (clips[i].id != id || clips[i].first != first || clips[i].count != count)
            ab_fail(c, "clip/palette layout differs from player.emdl");
    }
    ab_buf blob, out;
    ab_buf_init(&blob, c);
    ab_buf_init(&out, c);
    ab_emdl_write(c, &out, &m, bk.parents, bk.nodes, bk.nodes, pal, bk.nframes, (float)bk.fps, clips, (int)ph.nclips,
                  NULL, &blob, 0);
    ab_write_buf(c, ab_fmt(c, "%s.emdl", name), &out);
}
