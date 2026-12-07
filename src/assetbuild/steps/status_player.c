/* player_model (tools/export_player_model.py) and player_model_variants
 * (tools/export_player_model_variants.py): the player's block models, kind 0x3B and the kinds
 * 0x3D..0x40, as EMOM v1 files at their D_0028A490[kind] addresses from the resource table
 * rebuilt from the disc (ab_restab). The exporters' RAM checks run only where recorded captures
 * exist; the native reports list none ("verified" / "snapshots" empty, docs/NATIVE_ASSETS.md). */
#include "../ab.h"
#include "../ab_restab.h"
#include "../ab_texsrc.h"
#include <string.h>

/* an EMOM v1 file: 'EMOM', 1, address, size, four zero words, the model */
static void emom(ab_ctx *c, const char *rel, uint32_t address, ab_view model)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMOM", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, address);
    ab_put_u32(&b, (uint32_t)model.n);
    ab_put_zero(&b, 16);
    ab_put(&b, model.p, model.n);
    ab_write_buf(c, rel, &b);
}

/* the block model at +0 of `file`, its bytes (export_world_models.model_record) */
static ab_view block_model(ab_ctx *c, const char *file, int kind, uint32_t *blocks, uint32_t *bones, uint32_t *radius)
{
    ab_view d = ab_extract(c, file);
    size_t size;
    uint32_t nb = ab_model_record(c, d, 0, kind, &size);
    if (size > d.n)
        ab_fail(c, "%s: the model needs %#zx bytes, the file has %#zx", file, size, d.n);
    if (blocks)
        *blocks = nb;
    if (bones)
        *bones = ab_u32(c, d, 8);
    if (radius)
        *radius = ab_u32(c, d, 0x20);
    return (ab_view){d.p, size};
}

static ab_json *hexs(ab_ctx *c, uint32_t v) { return ab_j_str(c, ab_fmt(c, "0x%x", v)); }

void step_player_model(ab_ctx *c)
{
    const int KIND = 0x3B;
    const uint32_t ADDRESS = 0x00D1C1C0;
    uint32_t blocks, bones, radius;
    ab_view model = block_model(c, "chunk28/f00_id3b.bin", KIND, &blocks, &bones, &radius);
    ab_restab t;
    ab_restab_build(c, &t, 11, 0, -1);
    if (t.words[KIND] != ADDRESS)
        ab_fail(c, "D_0028A490[0x3b] = %#x on this disc, not %#x", t.words[KIND], ADDRESS);
    emom(c, "scene_snow/player_model.emom", ADDRESS, model);
    ab_json *j = ab_j_obj(c);
    ab_j_set(j, "address", hexs(c, ADDRESS));
    ab_j_set(j, "kind", hexs(c, KIND));
    ab_j_set(j, "blocks", ab_j_int(c, blocks));
    ab_j_set(j, "bones", ab_j_int(c, bones));
    ab_j_set(j, "bytes", ab_j_int(c, (int64_t)model.n));
    ab_j_set(j, "radius_bits", hexs(c, radius));
    ab_j_set(j, "sha256", ab_j_str(c, ab_sha256_hex(c, model.p, model.n)));
    ab_j_set(j, "verified", ab_j_arr(c));
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, j, 1, 0);
    ab_put_u8(&b, '\n');
    ab_write_buf(c, "scene_snow/player_model.json", &b);
}

void step_player_model_variants(ab_ctx *c)
{
    static const struct { int kind; const char *file; } KINDS[] = {
        {0x3D, "chunk28/f02_id3d.bin"}, {0x3E, "chunk28/f03_id3e.bin"},
        {0x3F, "chunk28/f04_id3f.bin"}, {0x40, "chunk28/f05_id40.bin"}};
    ab_restab t;
    ab_restab_build(c, &t, 11, 0, -1);
    ab_json *rows = ab_j_obj(c);
    for (size_t k = 0; k < sizeof KINDS / sizeof *KINDS; k++) {
        ab_view model = block_model(c, KINDS[k].file, KINDS[k].kind, NULL, NULL, NULL);
        uint32_t address = t.words[KINDS[k].kind];
        emom(c, ab_fmt(c, "scene_snow/player_model_%02x.emom", KINDS[k].kind), address, model);
        ab_json *r = ab_j_obj(c);
        ab_j_set(r, "address", hexs(c, address));
        ab_j_set(r, "bytes", ab_j_int(c, (int64_t)model.n));
        ab_j_set(r, "sha256", ab_j_str(c, ab_sha256_hex(c, model.p, model.n)));
        ab_j_set(rows, ab_fmt(c, "0x%x", KINDS[k].kind), r);
    }
    ab_json *j = ab_j_obj(c);
    ab_j_set(j, "models", rows);
    ab_j_set(j, "snapshots", ab_j_arr(c));
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, j, 1, 0);
    ab_put_u8(&b, '\n');
    ab_write_buf(c, "scene_snow/player_model_variants.json", &b);
}
