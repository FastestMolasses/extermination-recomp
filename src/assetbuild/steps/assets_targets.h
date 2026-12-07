/* assets_targets.h - the second half's targets (tools/export_second_half_common.py _ROWS, SUBS'
 * `dynamic`, SCRIPT_ENTRIES, SCRIPT_WINDOWS, DOORS, DOOR_ROW): addresses, sizes and the overlays'
 * pinned sha256 hashes, as the Python carries them. */
#ifndef AB_ASSETS_TARGETS_H
#define AB_ASSETS_TARGETS_H
#include "../ab_assets.h"

typedef struct {
    ab_a13_target t;
    int nsubs, subs[2], dynamic[2];
    int nentries;
    uint32_t entries[12];
    uint32_t window_lo, window_hi;     /* 0, 0: no scripts window */
    int ndoors;
    uint32_t doors[6];
    uint32_t door_row;                 /* D_0024E140[area] */
} ab_sh_target;

#define AB_SH_BOOT_DOORS 0x1BC350, 0x1BB860, 0x1BD9F0, 0x1BD560

/* overlay sha256 values: export_second_half_common.AREA14_SHA256 .. AREA21_SHA256 */
static const ab_sh_target AB_SH_TARGETS[] = {
    {{"area14", 0x0E, 0, 0x4F80, 0x0B, "43f7e9bbb9fb18bf398f197689231ec1b91ff5ece7e6eb05abbbba98d86690f7", 0},  /* overlay sha256 */
     1, {0}, {0}, 7, {0x826800, 0x826C10, 0x826FC0, 0x827340, 0x827490, 0x827590, 0x828120},
     0x826800, 0x8283A0, 4, {AB_SH_BOOT_DOORS}, 0x275600},
    {{"area16", 0x10, 0, 0x9000, 0x0D, "2761ebfc195bae2b3dbb531fccdb525644936366862d38fdcf8c3a7baccd4a6f", 1},  /* overlay sha256 */
     2, {0, 1}, {1, 1}, 10, {0x829340, 0x829970, 0x82A1C0, 0x82A3C0, 0x82A6C0, 0x82A840, 0x82AA80, 0x82BC40,
                             0x82BE40, 0x82C040},
     0x829340, 0x82C240, 4, {AB_SH_BOOT_DOORS}, 0x24E0D0},
    {{"area17", 0x11, 0, 0x5980, 0x0E, "2e068fc86d8edc21dada721fb14061e75a174913282b8fe04651174a0ee98d27", 0},  /* overlay sha256 */
     1, {0}, {1}, 7, {0x826A20, 0x8270A0, 0x8275E0, 0x827A40, 0x827E00, 0x828050, 0x8284F0},
     0x826A20, 0x828730, 4, {AB_SH_BOOT_DOORS}, 0x275604},
    {{"area18", 0x12, 0, 0x0880, 0x0F, "feee323a6044d4ede3dcd2a77a32ce473c899f3fb7e5b4244ed0bd9708e5368f", 0},  /* overlay sha256 */
     1, {0}, {0}, 0, {0}, 0, 0, 4, {AB_SH_BOOT_DOORS}, 0x275608},
    {{"area20", 0x14, 0, 0x4A00, 0x11, "d13317fb5f21eae507ed12832e3b3897735ee8d8adfd25a1e3ab70870bfaa352", 0},  /* overlay sha256 */
     1, {0}, {0}, 2, {0x826830, 0x8270B0}, 0x826830, 0x8273B0, 4, {AB_SH_BOOT_DOORS}, 0x27560C},
    {{"area21", 0x15, 0, 0xA780, 0x12, "c0f8677f17b2be81fa8237d78ee6b51cd842dac3be7d9e6a0a16bd8b6c4965e8", 0},  /* overlay sha256 */
     1, {0}, {1}, 7, {0x82B240, 0x82B5E0, 0x82B8A0, 0x82BEC0, 0x82C5C0, 0x82CB00, 0x82CBD0},
     0x82B240, 0x82D110, 6, {AB_SH_BOOT_DOORS, 0x826BB0, 0x826E60}, 0x24E118},
};
#define AB_SH_NTARGETS ((int)(sizeof AB_SH_TARGETS / sizeof AB_SH_TARGETS[0]))

#endif
