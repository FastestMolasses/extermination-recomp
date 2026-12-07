/* The first level's small single-file steps (native-assets lane MISC):
 *  - panel (tools/export_panel.py, the disc path): the panel's type24 scripts (ELF 0x246F20 ..
 *    0x247E20), the BATTERY page (ab_battery_emba over the first level's world plus the BATTERY
 *    module's upload, 001FF830(0x21)), the player clip 0x15C of chunk28/f01_id3c.bin and the
 *    report beside them;
 *  - shadow_receivers (the decomp's tools/export_shadow_receivers.py): AREA11's static bank
 *    (resource 0x44, 0x123000 bytes into chunk15's f12..f17 read as one run) serialized as EMSR
 *    by ab_shadow_emsr_bank (steps/level_shadows.c);
 *  - actor_collision_export (tools/test_actor_collision_reference.py --export): AREA11's cell
 *    directory, 0x39800 bytes into chunk15/f12_id44.bin, up to its last hull's last prim
 *    (ab_cell_directory). */
#include "../ab.h"
#include "../ab_area.h"
#include "../ab_audio.h"
#include "../ab_gsworld.h"
#include "../ab_panel.h"
#include "../ab_tex.h"
#include <string.h>

void ab_shadow_emsr_bank(ab_ctx *c, ab_view bank, int area, ab_buf *out, uint32_t *nobj_out, uint32_t *blocks_out,
                         size_t *words_out);

/* ---- panel ---- */

#define SCRIPT_BASE 0x246F20u
#define SCRIPT_END 0x247E20u
#define BATTERY_MODULE 0x21

void step_panel(ab_ctx *c)
{
    static const uint32_t entries[5] = {0x246F20, 0x2477A0, 0x247BA0, 0x247BE0, 0x247DA0};
    ab_gsimg world = ab_fl_world(c, 11, 0, 0, 0);
    ab_gsimg page = ab_fl_page(c, &world, BATTERY_MODULE);
    ab_residency res;
    ab_residency_init(c, &res, &page);
    ab_buf emba;
    ab_buf_init(&emba, c);
    ab_battery_emba(c, &res, &emba);

    ab_view program = {ab_elf_va(c, SCRIPT_BASE, SCRIPT_END - SCRIPT_BASE), SCRIPT_END - SCRIPT_BASE};
    if (ab_rd_u32(program.p) != 7 || ab_rd_u32(program.p + (0x247DE0 - SCRIPT_BASE)) != 0x80000007u)
        ab_fail(c, "panel: the type24 scripts are not at 0x246F20");
    ab_emsc_write(c, "scene_snow/panel/scripts.emsc", SCRIPT_BASE, program);
    ab_write_buf(c, "scene_snow/panel/battery.emba", &emba);

    ab_view bank = ab_extract(c, "chunk28/f01_id3c.bin");
    uint32_t count = ab_u32(c, bank, 0);
    if (count < 0x15E)
        ab_fail(c, "panel: the clip bank holds %u clips", count);
    uint32_t start = ab_u32(c, bank, 4 + 4 * 0x15C), end = ab_u32(c, bank, 4 + 4 * 0x15D);
    if (start != 0x1C2E50 || end <= start)
        ab_fail(c, "panel: clip 0x15C at 0x%x..0x%x", start, end);
    ab_view clip = ab_sub(c, bank, start, end - start);
    unsigned bones = ab_u16(c, clip, 0), frames = ab_u16(c, clip, 2);
    if (bones != 21 || frames != 121)
        ab_fail(c, "panel: clip 0x15C has %u bones, %u frames", bones, frames);
    ab_write(c, "scene_snow/panel/player_15c.bin", clip.p, clip.n);

    ab_json *r = ab_j_obj(c);
    ab_j_set(r, "elf_sha256", ab_j_str(c, "ee052236783e7d3e865754d3ff9fee71290addeb7d146c86caa7ff2724d1e17a"));
    ab_j_set(r, "texels", ab_j_str(c, "disc (FirstLevel.world() + page 0x21)"));
    ab_j_set(r, "capture_sha256", ab_j_null(c));
    ab_json *e = ab_j_arr(c);
    for (int i = 0; i < 5; i++)
        ab_j_push(e, ab_j_str(c, ab_fmt(c, "0x%x", entries[i])));
    ab_j_set(r, "script_entries", e);
    ab_j_set(r, "script_sha256", ab_j_str(c, ab_sha256_hex(c, program.p, program.n)));
    ab_json *cam = ab_j_obj(c);
    ab_j_set(cam, "callback", ab_j_str(c, "0018CBD0"));
    ab_j_set(cam, "distance", ab_j_str(c, "current camera+0C"));
    ab_j_set(cam, "solve_modes", ab_j_push(ab_j_push(ab_j_arr(c), ab_j_int(c, 5)), ab_j_int(c, 1)));
    ab_j_set(cam, "camera_A0", ab_j_int(c, 120));
    ab_j_set(r, "camera_command", cam);
    ab_json *an = ab_j_obj(c);
    ab_j_set(an, "bank", ab_j_str(c, "chunk28/f01_id3c.bin"));
    ab_j_set(an, "id", ab_j_int(c, 348));
    ab_j_set(an, "offset", ab_j_int(c, start));
    ab_j_set(an, "size", ab_j_int(c, (int64_t)clip.n));
    ab_j_set(an, "bones", ab_j_int(c, bones));
    ab_j_set(an, "frames", ab_j_int(c, frames));
    ab_j_set(an, "rate", ab_j_num(c, 1.0));
    ab_j_set(an, "sha256", ab_j_str(c, ab_sha256_hex(c, clip.p, clip.n)));
    ab_j_set(an, "root_motion", ab_j_str(c, "original bytes, no guessed conversion"));
    ab_j_set(r, "animation", an);
    /* the atlas from battery.emba's 32-byte records: index, u, v, w, h, 0, TEX0 */
    ab_view ev = {emba.p, emba.n};
    uint32_t ntok = ab_u32(c, ev, 16);
    ab_json *atlas = ab_j_arr(c);
    for (uint32_t i = 0; i < ntok; i++) {
        size_t at = 32 + 32 * (size_t)i;
        ab_json *o = ab_j_obj(c);
        ab_j_set(o, "id", ab_j_int(c, i));
        ab_j_set(o, "tex0", ab_j_str(c, ab_fmt(c, "%016llx", (unsigned long long)ab_u64(c, ev, at + 24))));
        ab_j_set(o, "x", ab_j_int(c, ab_u32(c, ev, at + 4)));
        ab_j_set(o, "y", ab_j_int(c, ab_u32(c, ev, at + 8)));
        ab_j_set(o, "w", ab_j_int(c, ab_u32(c, ev, at + 12)));
        ab_j_set(o, "h", ab_j_int(c, ab_u32(c, ev, at + 16)));
        ab_j_push(atlas, o);
    }
    ab_j_set(r, "atlas", atlas);
    static const char *const sources[] = {"5:0", "5:8", "5:9", "3:27", "3:28", "3:29", "global:18", "5:25",
                                          "4:27", "4:28", "4:29"};
    ab_json *ts = ab_j_arr(c);
    for (size_t i = 0; i < sizeof sources / sizeof sources[0]; i++)
        ab_j_push(ts, ab_j_str(c, sources[i]));
    ab_j_set(r, "text_sources", ts);
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, r, 2, 0);
    ab_puts(&j, "\n");
    ab_write_buf(c, "scene_snow/panel/source.json", &j);
}

/* ---- shadow_receivers ---- */

void step_shadow_receivers(ab_ctx *c)
{
    static const char *const files[] = {"f12_id44.bin", "f13_id50.bin", "f14_id5a.bin", "f15_id47.bin",
                                        "f16_id88.bin", "f17_id93.bin"};
    ab_buf run;
    ab_buf_init(&run, c);
    for (size_t i = 0; i < sizeof files / sizeof files[0]; i++) {
        ab_view f = ab_extract(c, ab_fmt(c, "chunk15/%s", files[i]));
        ab_put(&run, f.p, f.n);
    }
    ab_view all = {run.p, run.n};
    ab_view bank = ab_sub(c, all, 0x123000, run.n - 0x123000);   /* resource 0x44 inside f12_id44 */
    ab_buf b;
    uint32_t nobj, blocks;
    size_t words;
    ab_shadow_emsr_bank(c, bank, 11, &b, &nobj, &blocks, &words);
    ab_write_buf(c, "scene_snow/shadow_receivers.emsr", &b);
}

/* ---- actor_collision_export ---- */

void step_actor_collision_export(ab_ctx *c)
{
    ab_view f = ab_extract(c, "chunk15/f12_id44.bin");
    ab_view d = ab_sub(c, f, 0x39800, f.n - 0x39800);
    ab_cells cells;
    ab_cell_directory(c, d.p, d.n, &cells);
    if (cells.count != 27)
        ab_fail(c, "AREA11 cell directory count %u, expected 27", cells.count);
    /* directory_extent masks the offset word with 0x3FFFFFFF: a set bit 29 would move the hull */
    for (uint32_t uid = 0; uid < cells.count; uid++)
        if (cells.present[uid] && (cells.flags[uid] & 1))
            ab_fail(c, "AREA11 cell %u: offset word bit 29 set", uid);
    ab_write(c, "scene_snow/area11_cells.bin", d.p, cells.size);
}
