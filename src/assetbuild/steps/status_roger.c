/* roger_resources (tools/export_roger_resources.py): AREA11's Roger, into scene_snow/roger/:
 * channels.empc (the nine clips of the idle bank at chunk15/f12_id44.bin + 0x10E000, their raw
 * key streams), programs.emsc (the overlay's program block at 0x8283D0), trigger.empg (the
 * trigger polygon at 0x82AB80) and roger.emdl (model 0x47 at chunk15/f18_id94.bin + 0x35000 with
 * byte-exact weld keys, the initial pose of clip 8, texels from the first level's GS memory; every
 * texture must read only blocks a disc upload writes). The receipt under build/ is not written;
 * the optional RAM check needs a capture. */
#include "../ab.h"
#include "../ab_anim.h"
#include "../ab_gsworld.h"
#include "../ab_model.h"
#include "../ab_tex.h"
#include <string.h>

#define BANK 0x10E000u
#define MODEL_AT 0x35000u
#define OVERLAY_BASE 0x823500u

void step_roger_resources(ab_ctx *c)
{
    ab_view data = ab_extract(c, "chunk15/f12_id44.bin");
    ab_view model_source = ab_extract(c, "chunk15/f18_id94.bin");
    ab_view overlay = ab_extract(c, "OVERLAY/AREA11.BIN");
    if (ab_u32(c, data, BANK) != 9)
        ab_fail(c, "roger: the bank at 0x10E000 does not hold nine clips");
    uint32_t size = ab_u32(c, model_source, MODEL_AT + 12);
    ab_view raw = ab_sub(c, model_source, MODEL_AT, size);

    ab_buf clips;
    ab_buf_init(&clips, c);
    int32_t parents[21];
    ab_fmat initial[21];
    for (uint32_t cid = 0; cid < 9; cid++) {
        size_t header = BANK + ab_u32(c, data, BANK + 4 + 4 * (size_t)cid);
        ab_oclip o;
        ab_oclip_open(c, &o, data, header);
        int bones = ab_u16(c, data, header), length = ab_u16(c, data, header + 2);
        int next = (int16_t)ab_u16(c, data, header + 4), blend = (int16_t)ab_u16(c, data, header + 6);
        if (bones != 21 || next != -1 || blend != 0 || ab_u32(c, data, header + 20) != 0)
            ab_fail(c, "roger: clip %u is not a 21-node one-shot clip without events", cid);
        if (o.bones != 21)
            ab_fail(c, "roger: clip %u opens with %d nodes", cid, o.bones);
        if (cid == 0)
            memcpy(parents, o.parents, sizeof parents);
        else if (memcmp(parents, o.parents, sizeof parents))
            ab_fail(c, "roger: clip %u's hierarchy differs", cid);
        if (cid == 8)
            ab_oclip_palette(c, &o, initial);
        ab_put_u16(&clips, (unsigned)cid);
        ab_put_u16(&clips, (unsigned)length);
        ab_put_i16(&clips, next);
        ab_put_u16(&clips, (unsigned)blend);
        ab_oclip_tracks(c, &clips, &o, 0, cid);
    }
    ab_buf ch;
    ab_buf_init(&ch, c);
    ab_put(&ch, "EMPC", 4);
    ab_put_u32(&ch, 1);
    ab_put_u32(&ch, 21);
    ab_put_u32(&ch, 9);
    for (int i = 0; i < 21; i++)
        ab_put_i32(&ch, parents[i]);
    ab_put(&ch, clips.p, clips.n);
    ab_write_buf(c, "scene_snow/roger/channels.empc", &ch);

    const uint32_t base = 0x8283D0, length = 0x800;
    ab_buf sc;
    ab_buf_init(&sc, c);
    ab_put(&sc, "EMSC", 4);
    ab_put_u32(&sc, 1);
    ab_put_u32(&sc, base);
    ab_put_u32(&sc, base);
    ab_put_u32(&sc, length);
    ab_view prog = ab_sub(c, overlay, base - OVERLAY_BASE, length);
    ab_put(&sc, prog.p, prog.n);
    ab_write_buf(c, "scene_snow/roger/programs.emsc", &sc);

    ab_buf pg;
    ab_buf_init(&pg, c);
    ab_put(&pg, "EMPG", 4);
    ab_put_u32(&pg, 1);
    ab_put_u32(&pg, 0);
    ab_put_u32(&pg, 4);
    ab_view poly = ab_sub(c, overlay, 0x82AB80 - OVERLAY_BASE, 0x40);
    ab_put(&pg, poly.p, poly.n);
    ab_write_buf(c, "scene_snow/roger/trigger.empg", &pg);

    ab_mesh m;
    ab_mesh_exact(c, &m, raw);
    ab_gsimg world = ab_fl_world(c, 11, 0, 0, 0);
    ab_residency res;
    ab_residency_init(c, &res, &world);
    for (int i = 0; i < m.ntex; i++) {
        if (m.texes[i].psm != AB_PSMT8 && m.texes[i].psm != AB_PSMT4)
            ab_fail(c, "Roger model 0x47: TEX0 %#018llx is not PSMT8 / PSMT4", (unsigned long long)m.texes[i].key);
        size_t n;
        ab_tex_resident(c, &res, m.texes[i].key, AB_TEXF_T4_ELSE, &n);
    }
    ab_mtexel *ent = ab_alloc(c, sizeof(ab_mtexel) * ((size_t)m.ntex + 1));
    ab_buf blob;
    ab_buf_init(&blob, c);
    ab_mesh_texels(c, &m, world.lm, ent, &blob);
    float pal[21 * 16];
    for (int b = 0; b < 21; b++)
        for (int col = 0; col < 4; col++)
            for (int r = 0; r < 4; r++)
                pal[b * 16 + col * 4 + r] = initial[b].m[col][r];
    ab_emdl_clip_t clip = {8, 0, 1, 60.0f};
    ab_buf out;
    ab_buf_init(&out, c);
    ab_emdl_write(c, &out, &m, parents, 21, 21, pal, 1, 60.0f, &clip, 1, ent, &blob, 0);
    ab_write_buf(c, "scene_snow/roger/roger.emdl", &out);
}

/* roger_cinematic (tools/export_roger_cinematic.py): bank 0x96's encounter resources in
 * chunk15/f12_id44.bin + 0x41000: encounter_player.empc (clip 1's raw key streams),
 * encounter_camera.emcc / .json (export_opening_camera.export over the same bank) and
 * camera_projection.emcp (the 13 tangent-kernel words at 0x26C598 in the ELF). The optional RAM
 * check needs a capture; the receipt under build/ is not written. */
void step_roger_cinematic(ab_ctx *c)
{
    const char *src = "chunk15/f12_id44.bin";
    const uint32_t bank = 0x41000;
    ab_view data = ab_extract(c, src);
    if (ab_u32(c, data, bank) != 3)
        ab_fail(c, "roger_cinematic: bank 0x96 does not hold three entries");
    size_t header = bank + (ab_u32(c, data, bank + 8) & ~3u);
    int bones = ab_u16(c, data, header), duration = ab_u16(c, data, header + 2);
    int following = (int16_t)ab_u16(c, data, header + 4), blend = (int16_t)ab_u16(c, data, header + 6);
    if (bones != 21 || duration != 691 || following != -2 || blend != 0 || ab_u32(c, data, header + 20) != 0)
        ab_fail(c, "roger_cinematic: the encounter clip is not the expected 21-node, 691-frame clip");
    ab_oclip o;
    ab_oclip_open(c, &o, data, header);
    ab_buf p;
    ab_buf_init(&p, c);
    ab_put(&p, "EMPC", 4);
    ab_put_u32(&p, 1);
    ab_put_u32(&p, (uint32_t)bones);
    ab_put_u32(&p, 1);
    for (int i = 0; i < bones; i++)
        ab_put_i32(&p, o.parents[i]);
    ab_put_u16(&p, 1);
    ab_put_u16(&p, (unsigned)duration);
    ab_put_i16(&p, following);
    ab_put_u16(&p, (unsigned)blend);
    ab_oclip_tracks(c, &p, &o, 0, 1);
    ab_write_buf(c, "scene_snow/roger/encounter_player.empc", &p);

    /* export_opening_camera.export(source, bank) */
    uint32_t count = ab_u32(c, data, bank), first = ab_u32(c, data, bank + 4) & ~3u,
             second = ab_u32(c, data, bank + 8) & ~3u;
    if (count < 2 || first < 4 + count * 4 || second <= first + 16)
        ab_fail(c, "invalid camera/animation bank directory");
    size_t start = bank + first, end = bank + second;
    if (end > data.n || (end - start - 16) % 32)
        ab_fail(c, "invalid camera track extent");
    float dur = ab_rd_f32(data.p + start);
    size_t samples = (end - start - 16) / 32;
    if ((double)dur != (double)samples - 1)
        ab_fail(c, "camera track must include one lookahead sample");
    if ((double)dur != (double)duration)
        ab_fail(c, "roger_cinematic: the camera track runs %g frames, the clip %d", (double)dur, duration);
    ab_view payload = ab_sub(c, data, start + 16, end - start - 16);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMCC", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, (uint32_t)samples);
    ab_put_f32(&b, dur);
    ab_put(&b, payload.p, payload.n);
    ab_write_buf(c, "scene_snow/roger/encounter_camera.emcc", &b);
    ab_json *info = ab_j_obj(c);
    ab_j_set(info, "source", ab_j_str(c, ab_fmt(c, "../extermination-decomp/extract/%s", src)));
    ab_j_set(info, "source_sha256", ab_j_str(c, ab_sha256_hex(c, data.p, data.n)));
    ab_j_set(info, "bank_offset", ab_j_int(c, bank));
    ab_j_set(info, "camera_offset", ab_j_int(c, (int64_t)start));
    ab_j_set(info, "duration", ab_j_num(c, dur));
    ab_j_set(info, "samples", ab_j_int(c, (int64_t)samples));
    ab_j_set(info, "sample_sha256", ab_j_str(c, ab_sha256_hex(c, payload.p, payload.n)));
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, info, 2, 0);
    ab_put_u8(&j, '\n');
    ab_write_buf(c, "scene_snow/roger/encounter_camera.json", &j);

    ab_view elf = ab_elf(c);
    ab_view kernel = ab_sub(c, elf, 0x26C598 - 0x100000 + 0x300, 52);
    ab_buf cp;
    ab_buf_init(&cp, c);
    ab_put(&cp, "EMCP", 4);
    ab_put_u32(&cp, 1);
    ab_put_u32(&cp, 13);
    ab_put(&cp, kernel.p, kernel.n);
    ab_write_buf(c, "scene_snow/roger/camera_projection.emcp", &cp);
}
