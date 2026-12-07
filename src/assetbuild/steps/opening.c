/* The AREA11 opening: area11_opening (tools/export_area11_opening.py), opening_camera
 * (tools/export_opening_camera.py) and opening_media (tools/export_opening_media.py). */
#include "../ab.h"
#include "../ab_audio.h"

#define ARENA 0x823500u

static void emsc_image(ab_ctx *c, ab_view ov, uint32_t base, uint32_t entry, uint32_t end, ab_buf *b)
{
    if (ov.n != 0x7800 || memcmp(ov.p, "MWo3", 4))
        ab_fail(c, "Expected SCUS-97112 AREA11 overlay");
    if (ab_rd_u32(ov.p + 8) != ARENA)
        ab_fail(c, "Unexpected AREA11 arena");
    ab_view p = ab_sub(c, ov, base - ARENA, end - base);
    if (ab_rd_u32(p.p + (entry - base)) != 7 || ab_rd_u32(p.p + (end - base - 64)) != 0x80000007)
        ab_fail(c, "script 0x%x: bounds do not match the original program", entry);
    int term = 0;
    for (uint32_t at = 0; at < entry - base; at += 0x2C)
        if (ab_rd_u16(p.p + at) == 0xFFFF) {
            term = 1;
            break;
        }
    if (!term)
        ab_fail(c, "list 0x%x: no terminator before the script", base);
    ab_buf_init(b, c);
    ab_put(b, "EMSC", 4);
    ab_put_u32(b, 1);
    ab_put_u32(b, base);
    ab_put_u32(b, entry);
    ab_put_u32(b, (uint32_t)p.n);
    ab_put(b, p.p, p.n);
}

void step_area11_opening(ab_ctx *c)
{
    ab_view ov = ab_extract(c, "OVERLAY/AREA11.BIN");
    ab_buf opening, cable;
    /* export_opening and export_image agree by construction for the opening (same checks plus the
       list terminator); the Python checks the two are equal */
    emsc_image(c, ov, 0x00828F30, 0x00828FC0, 0x008292C0, &opening);
    emsc_image(c, ov, 0x00828BE0, 0x00828C70, 0x00828F30, &cable);
    ab_write_buf(c, "scene_snow/opening.emsc", &opening);
    ab_write_buf(c, "scene_snow/cable_scene.emsc", &cable);
}

void step_opening_camera(ab_ctx *c)
{
    const char *src = "chunk15/f12_id44.bin";
    const size_t bank_offset = 0xD0800;
    ab_view d = ab_extract(c, src);
    if (bank_offset + 12 > d.n)
        ab_fail(c, "bank is outside source");
    uint32_t count = ab_rd_u32(d.p + bank_offset), first = ab_rd_u32(d.p + bank_offset + 4) & ~3u;
    uint32_t second = ab_rd_u32(d.p + bank_offset + 8) & ~3u;
    if (count < 2 || first < 4 + count * 4 || second <= first + 16)
        ab_fail(c, "invalid camera/animation bank directory");
    size_t start = bank_offset + first, end = bank_offset + second;
    if (end > d.n || (end - start - 16) % 32)
        ab_fail(c, "invalid camera track extent");
    float duration = ab_rd_f32(d.p + start);
    size_t samples = (end - start - 16) / 32;
    if ((double)duration != (double)samples - 1)
        ab_fail(c, "camera track must include one lookahead sample");
    ab_view payload = ab_sub(c, d, start + 16, end - start - 16);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMCC", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, (uint32_t)samples);
    ab_put_f32(&b, duration);
    ab_put(&b, payload.p, payload.n);
    ab_write_buf(c, "scene_snow/opening_camera.emcc", &b);
    ab_json *info = ab_j_obj(c);
    ab_j_set(info, "source", ab_j_str(c, ab_fmt(c, "../extermination-decomp/extract/%s", src)));
    ab_j_set(info, "source_sha256", ab_j_str(c, ab_sha256_hex(c, d.p, d.n)));
    ab_j_set(info, "bank_offset", ab_j_int(c, (int64_t)bank_offset));
    ab_j_set(info, "camera_offset", ab_j_int(c, (int64_t)start));
    ab_j_set(info, "duration", ab_j_num(c, duration));
    ab_j_set(info, "samples", ab_j_int(c, (int64_t)samples));
    ab_j_set(info, "sample_sha256", ab_j_str(c, ab_sha256_hex(c, payload.p, payload.n)));
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, info, 2, 0);
    ab_put_u8(&j, '\n');
    ab_write_buf(c, "scene_snow/opening_camera.json", &j);
}

static void wav_out(ab_ctx *c, const char *rel, ab_view pcm)
{
    ab_buf w;
    ab_buf_init(&w, c);
    ab_wav(c, &w, pcm.p, pcm.n, 48000, 2);
    ab_write_buf(c, rel, &w);
}

void step_opening_media(ab_ctx *c)
{
    const int area = 11, message = 0x66;
    int cue = -1;
    for (int index = 0; index < 512; index++) {
        int32_t rec[4];
        for (int k = 0; k < 4; k++)
            rec[k] = (int32_t)ab_elf_u32(c, 0x26EC60 + 16 * (uint32_t)index + 4 * (uint32_t)k);
        if (rec[0] == -1)
            break;
        if (rec[0] == area && rec[2] == message) {
            cue = rec[3];
            break;
        }
    }
    if (cue < 0)
        ab_fail(c, "original opening stream lookup failed");
    uint32_t row[4];
    ab_music_cue_row(c, cue, row);
    if (row[3] || row[1] != row[0] * 2048 || row[2] % 2048)
        ab_fail(c, "unsupported opening stream boundaries");
    ab_stream st;
    ab_music_stream(c, cue, &st);
    wav_out(c, "scene_snow/opening.wav", st.pcm);
    const int resume_cue = 25;
    ab_music_cue_row(c, resume_cue, row);
    if (row[3] != 1 || row[1] != row[0] * 2048 || row[2] % 2048)
        ab_fail(c, "unsupported ambient resume stream boundaries");
    ab_stream rs;
    ab_music_stream(c, resume_cue, &rs);
    wav_out(c, "scene_snow/opening_resume.wav", rs.pcm);
    /* scene 34's fullscreen-fade track (0022EC30): floats up to the first 0.0 */
    float track[64];
    int n = 0;
    for (int index = 0; index < 64; index++) {
        track[n++] = ab_rd_f32(ab_elf_va(c, 0x26AE00 + 4 * (uint32_t)index, 4));
        if (track[n - 1] == 0.0f)
            break;
    }
    if (track[n - 1] != 0.0f)
        ab_fail(c, "unterminated opening fade track");
    ab_buf fx;
    ab_buf_init(&fx, c);
    ab_put(&fx, "EMFX", 4);
    ab_put_u32(&fx, 1);
    ab_put_u32(&fx, (uint32_t)n);
    for (int i = 0; i < n; i++)
        ab_put_f32(&fx, track[i]);
    ab_write_buf(c, "scene_snow/opening.emfx", &fx);
    ab_json *r = ab_j_obj(c);
    ab_j_set(r, "area", ab_j_int(c, area));
    ab_j_set(r, "message", ab_j_int(c, message));
    ab_j_set(r, "music_cue", ab_j_int(c, cue));
    ab_j_set(r, "source_start", ab_j_int(c, st.start));
    ab_j_set(r, "source_size", ab_j_int(c, st.size));
    ab_j_set(r, "rate", ab_j_int(c, 48000));
    ab_j_set(r, "channels", ab_j_int(c, 2));
    ab_j_set(r, "pcm_frames", ab_j_int(c, (int64_t)(st.pcm.n / 4)));
    ab_j_set(r, "pcm_seconds", ab_j_num(c, (double)st.pcm.n / 4 / 48000));
    ab_j_set(r, "source_sha256", ab_j_str(c, ab_sha256_hex(c, st.comp.p, st.comp.n)));
    ab_j_set(r, "pcm_sha256", ab_j_str(c, ab_sha256_hex(c, st.pcm.p, st.pcm.n)));
    ab_json *res = ab_j_obj(c);
    ab_j_set(res, "cue", ab_j_int(c, resume_cue));
    ab_j_set(res, "loop", ab_j_int(c, rs.loop));
    ab_j_set(res, "source_start", ab_j_int(c, rs.start));
    ab_j_set(res, "source_size", ab_j_int(c, rs.size));
    ab_j_set(res, "source_sha256", ab_j_str(c, ab_sha256_hex(c, rs.comp.p, rs.comp.n)));
    ab_j_set(res, "pcm_sha256", ab_j_str(c, ab_sha256_hex(c, rs.pcm.p, rs.pcm.n)));
    ab_j_set(r, "resume_music", res);
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, r, 2, 0);
    ab_put_u8(&j, '\n');
    ab_write_buf(c, "scene_snow/opening_media.json", &j);
}
