/* status_map (tools/export_status_map.py): the MAP page's models (docs/STATUS_PAGES.md section 7).
 * D_0028A570 = D_0028A490[0x38], resource slot 0x38 of module 0x1E (its resident region: the map
 * model bank), read from the disc. Each of the bank's 22 single-node models becomes
 * status_map/map_XX.emdl with its texels from the GS memory the original holds while the page is
 * open (the first level's world with module 0x1E's upload); every TEX0 must read only blocks an
 * upload wrote. map_models.emmp lists each model's code, directory offset, node count, radius and
 * skeleton records. The Python's receipt under build/ is not written. */
#include "../ab.h"
#include "../ab_audio.h"
#include "../ab_gsworld.h"
#include "../ab_model.h"
#include "../ab_status.h"
#include "../ab_tex.h"

#define MODULE 0x1E
#define SLOT 0x38
#define TABLE 0x002658C0u   /* 002101C0's code table: 11 maps x 2 words */
#define MAPS 11

void step_status_map(ab_ctx *c)
{
    ab_view bank = ab_status_slot_bytes(c, MODULE, SLOT, NULL);
    uint32_t count = ab_u32(c, bank, 0);
    if (count != 2 * MAPS)
        ab_fail(c, "status_map: the bank directory holds %u models", count);
    for (int i = 0; i < 2 * MAPS; i++) {
        uint32_t code = ab_elf_u32(c, TABLE + 4 * (uint32_t)i);
        if ((code & 0x7FFF) >= count)
            ab_fail(c, "status_map: table code 0x%x is outside the directory", code);
    }
    ab_gsimg world = ab_fl_world(c, 11, 0, 0, 0);
    ab_gsimg page = ab_fl_page(c, &world, MODULE);
    ab_residency res;
    ab_residency_init(c, &res, &page);

    ab_buf emmp;
    ab_buf_init(&emmp, c);
    ab_put(&emmp, "EMMP", 4);
    ab_put_u32(&emmp, 1);
    ab_put_u32(&emmp, count);
    for (uint32_t code = 0; code < count; code++) {
        uint32_t offset = ab_u32(c, bank, 4 + 4 * (size_t)code);
        if (offset + 0x24 > bank.n)
            ab_fail(c, "status_map: model 0x%x is outside the bank", code);
        const uint8_t *model = bank.p + offset;
        uint32_t nodes = model[8], skeleton = ab_rd_u32(model + 0xC), radius = ab_rd_u32(model + 0x20);
        if (nodes != 1)
            ab_fail(c, "status_map: map model 0x%x has %u nodes", code, nodes);
        if ((size_t)offset + skeleton + 0x50 > bank.n)
            ab_fail(c, "status_map: model 0x%x's skeleton is outside the bank", code);
        ab_mesh m;
        ab_mesh_placed(c, &m, bank, code);
        if (!m.ntex)
            ab_fail(c, "status_map: map model 0x%x has no texture", code);
        for (int t = 0; t < m.ntex; t++) {
            size_t n;
            ab_tex_resident(c, &res, m.texes[t].key, AB_TEXF_T4_ELSE, &n);
        }
        int32_t parents[1] = {-1};
        ab_buf b;
        ab_buf_init(&b, c);
        ab_emdl_static(c, &b, &m, parents, 1, page.lm, 0);
        ab_write_buf(c, ab_fmt(c, "status_map/map_%02x.emdl", code), &b);
        ab_put_u32(&emmp, code);
        ab_put_u32(&emmp, offset);
        ab_put_u32(&emmp, nodes);
        ab_put_u32(&emmp, radius);
        const uint8_t *rec = model + skeleton;
        ab_put_i32(&emmp, (int16_t)ab_rd_u16(rec + 4));
        ab_put(&emmp, rec + 0x10, 0x40);
    }
    ab_write_buf(c, "status_map/map_models.emmp", &emmp);
}
