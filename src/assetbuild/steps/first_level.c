/* Small first-level exporters: snow (tools/export_snow.py) and area11_effect
 * (tools/export_area11_effect.py). Their receipts under build/ are not written; the optional
 * capture checks (an EE or VU dump given on the command line) never run in the recipe. */
#include "../ab.h"
#include "../ab_audio.h"
#include "../ab_text.h"
#include <string.h>

#define SCENE "scene_snow/scene.txt"

/* export_level.lightrig_read's record: the D_00251C50 row keyed (area << 8) | sub, else row 0 */
static const uint8_t *lightrig(ab_ctx *c, int area, int sub, int *matched)
{
    const uint32_t BASE = 0x251C50, COUNT = 45, SIZE = 0x78;
    uint32_t want = (uint32_t)(area << 8 | sub);
    *matched = 0;
    for (uint32_t i = 0; i < COUNT; i++) {
        const uint8_t *r = ab_elf_va(c, BASE + i * SIZE, SIZE);
        if (ab_rd_u32(r) == want) {
            *matched = 1;
            return r;
        }
    }
    return ab_elf_va(c, BASE, SIZE);
}

void step_snow(ab_ctx *c)
{
    const uint32_t ROOM_TABLE = 0x24D650, WEATHER_MASK = 0x0E000070;
    const int AREA = 11, ROOM = 0, ENTRY = 0;
    /* 001B0250: D_0024D650[area][room] + entry * 0x30, its +0x1C word */
    uint32_t room = ab_elf_u32(c, ab_elf_u32(c, ROOM_TABLE + AREA * 4) + ROOM * 4);
    uint32_t record_word = ab_elf_u32(c, room + ENTRY * 0x30 + 0x1C);
    uint32_t weather = record_word & WEATHER_MASK;
    if (weather != 0x10)
        ab_fail(c, "Unverified AREA11 weather branch");
    uint8_t descriptor[9 * 16];
    memcpy(descriptor, ab_elf_va(c, 0x255170, sizeof descriptor), sizeof descriptor);
    const uint8_t *lookup = ab_elf_va(c, 0x2342BC, 80 * 4), *rows = ab_elf_va(c, 0x255200, 6 * 48);
    if (ab_rd_u32(descriptor + 128) != 0 || ab_rd_u32(descriptor + 136) != 30 || ab_rd_u32(descriptor + 140) != 2)
        ab_fail(c, "Unexpected original snowfall descriptor");
    /* 001E67C0's default particle count: the code words in 0x1E67C0..0x1E6824 whose high half is
       0x2403 carry it in their low half; exactly one, 20 */
    int n = 0;
    uint32_t count = 0;
    for (uint32_t at = 0x1E67C0; at < 0x1E6824; at += 4) {
        uint32_t w = ab_elf_u32(c, at);
        if (w >> 16 == 0x2403) {
            count = w & 0xFFFF;
            n++;
        }
    }
    if (n != 1 || count != 20)
        ab_fail(c, "Unexpected original AREA11 particle count assignment");
    descriptor[128] = (uint8_t)count;
    uint64_t key = ab_rd_u64(descriptor + 112) & ~(7ull << 61);
    unsigned psm = (unsigned)(key >> 20) & 0x3F;
    if (psm != 0x13 && psm != 0x14)
        ab_fail(c, "Unsupported original snow texture format");
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMSN", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, 9);
    ab_put_u32(&b, 80);
    ab_put_u32(&b, 6);
    ab_put(&b, descriptor, sizeof descriptor);
    ab_put(&b, lookup, 80 * 4);
    ab_put(&b, rows, 6 * 48);
    ab_write_buf(c, "scene_snow/snow.emsn", &b);
    if (ab_out_exists(c, SCENE)) {
        ab_lines L;
        ab_lines_read(&L, c, SCENE);
        static const char *const P[] = {"weather "};
        long at = ab_lines_find_prefix(&L, P, 1);
        ab_lines_drop_prefix(&L, P, 1);
        ab_lines_insert(&L, at < 0 ? L.n : (size_t)at, ab_fmt(c, "weather 0x%x snow.emsn", weather));
        ab_lines_write(&L, SCENE);
    }
}

void step_area11_effect(ab_ctx *c)
{
    ab_view ov = ab_extract(c, "OVERLAY/AREA11.BIN");
    ab_view descriptor = ab_sub(c, ov, 0x4E40, 0x90);
    if (ab_rd_u32(descriptor.p + 128) != 80 || ab_rd_u32(descriptor.p + 136) != 9 || ab_rd_u32(descriptor.p + 140) != 2)
        ab_fail(c, "unexpected AREA11 particle descriptor");
    ab_view record = ab_sub(c, ov, 0x6FD4, 0x28);
    if (ab_rd_u32(record.p) != 0x1551B0 || ab_rd_u32(record.p + 4) != 0x1000D)
        ab_fail(c, "unexpected AREA11 effect placement record");
    static const uint8_t zero[12];
    if (memcmp(record.p + 28, zero, 12))
        ab_fail(c, "unrecovered nonzero placement rotation");
    int matched;
    const uint8_t *rig = lightrig(c, 11, 0, &matched);
    if (!matched)
        ab_fail(c, "no AREA11 light rig record");
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMEF", 4);
    ab_put_u32(&b, 1);
    ab_put_u32(&b, 0x0B00);
    ab_put_u32(&b, 80);
    ab_put(&b, record.p + 16, 12);
    ab_put(&b, descriptor.p, descriptor.n);
    ab_put(&b, ab_elf_va(c, 0x2342BC, 320), 320);
    ab_put(&b, rig + 4, 8);   /* the fog near / far floats */
    ab_write_buf(c, "scene_snow/area11_effect.emef", &b);
    if (ab_out_exists(c, SCENE)) {
        ab_lines L;
        ab_lines_read(&L, c, SCENE);
        static const char *const P[] = {"steam ", "area11effect ", "# Legacy steam audio/FX",
                                        "# Original AREA11 runtime owner008235F0, placement record7."};
        long at = ab_lines_find_prefix(&L, P, 4);
        ab_lines_drop_prefix(&L, P, 4);
        size_t i = at < 0 ? L.n : (size_t)at;
        ab_lines_insert(&L, i, "# Original AREA11 runtime owner008235F0, placement record7.");
        ab_lines_insert(&L, i + 1, "area11effect area11_effect.emef");
        ab_lines_write(&L, SCENE);
    }
}
