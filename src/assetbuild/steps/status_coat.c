/* status_coat (tools/export_status_coat.py): the status hub's menu player in the coat, resource
 * slot 0x3E (D_0028A588, extract chunk28/f03_id3e.bin), as status_models/menu_player_coat.emdl /
 * .emsk. Texels from the disc path: the first level's world with the costume-1 packet
 * (FirstLevel.world(11, 0, 0, 1)); every TEX0 must read only blocks a disc upload writes. The
 * exporter's fork-recording RAM check runs only where that recording exists. */
#include "../ab.h"
#include "../ab_gsworld.h"
#include "../ab_model.h"
#include "../ab_tex.h"

#define SLOT_WORD 0x0028A588u

void step_status_coat(ab_ctx *c)
{
    ab_view model = ab_extract(c, "chunk28/f03_id3e.bin");
    ab_gsimg world = ab_fl_world(c, 11, 0, 0, 1);
    ab_residency res;
    ab_residency_init(c, &res, &world);
    ab_mesh m;
    ab_mesh_skinned(c, &m, model);
    for (int i = 0; i < m.ntex; i++) {
        size_t n;
        ab_tex_resident(c, &res, m.texes[i].key, AB_TEXF_T4_ELSE, &n);
    }
    int32_t parents[64];
    const uint8_t *bind[64];
    int count = ab_skeleton(c, model, parents, bind, 64);
    if (count != 21 || m.max_slot >= count)
        ab_fail(c, "status_coat: %d nodes, vertex slots up to %d", count, m.max_slot);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_emdl_static(c, &b, &m, parents, count, world.lm, 0);
    ab_write_buf(c, "status_models/menu_player_coat.emdl", &b);
    ab_buf k;
    ab_buf_init(&k, c);
    ab_put(&k, "EMSK", 4);
    ab_put_u32(&k, 1);
    ab_put_u32(&k, 1);
    ab_put_u32(&k, SLOT_WORD);
    ab_put_u32(&k, (uint32_t)count);
    for (int i = 0; i < count; i++) {
        ab_put_i32(&k, parents[i]);
        ab_put(&k, bind[i], 64);
    }
    ab_write_buf(c, "status_models/menu_player_coat.emsk", &k);
}
