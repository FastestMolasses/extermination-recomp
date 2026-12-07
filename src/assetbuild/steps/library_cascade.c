/* The retained-resource cascade: the steps after roger_banks that rewrite
 * scene_snow/roger/resources.emrs in place, each adding the library bytes a later area's owners
 * bind (tools/export_coat_face.py, export_cable_scene.py, export_area00_library.py,
 * export_area02_library.py, export_area04_library.py, export_mid_library.py,
 * export_boss_library.py, export_later_library.py), plus the cable scene's camera and event
 * window. The model library is chunk27/f01_id37.bin (D_0028A56C), at the table word 0x37.
 *
 * Each step keeps its exporter's disc checks: the pickup-model census of the area's static
 * roster (walked as 001B6990 / 001B6910 walk it, over the pinned ELF and the area overlay), the
 * file-order and span checks, and that every model the area binds is delivered exactly. The
 * exporters' capture checks run only where recorded captures exist (docs/NATIVE_ASSETS.md); the
 * receipts under build/ are not written. */
#include "../ab.h"
#include "../ab_audio.h"
#include "../ab_restab.h"
#include <string.h>

#define EMRS "scene_snow/roger/resources.emrs"
#define TABLE 0x0028A490u
#define WORDS 0xAFu
#define GLOBAL 0x37u
#define DOOR_BANK 0x39u
#define HEAD (32 + 4 * WORDS)

typedef struct { uint32_t a, w, f; const uint8_t *p; size_t n; } rgn;
typedef struct { const uint8_t *head; rgn r[16]; int n; } emrs;

/* export_area00_library.parse */
static void emrs_parse(ab_ctx *c, ab_view d, emrs *e)
{
    if (d.n < HEAD)
        ab_fail(c, "Truncated retained library export");
    uint32_t count = ab_rd_u32(d.p + 16);
    if (memcmp(d.p, "EMRS", 4) || ab_rd_u32(d.p + 4) != 2 || ab_rd_u32(d.p + 8) != TABLE || ab_rd_u32(d.p + 12) != WORDS ||
        !(count > 0 && count <= 16) || ab_rd_u32(d.p + 20) || ab_rd_u32(d.p + 24) || ab_rd_u32(d.p + 28))
        ab_fail(c, "Invalid retained library header");
    e->head = d.p;
    e->n = (int)count;
    size_t at = HEAD;
    for (uint32_t i = 0; i < count; i++) {
        if (at + 16 > d.n)
            ab_fail(c, "Truncated retained library region");
        rgn *r = &e->r[i];
        r->a = ab_rd_u32(d.p + at);
        r->n = ab_rd_u32(d.p + at + 4);
        r->w = ab_rd_u32(d.p + at + 8);
        r->f = ab_rd_u32(d.p + at + 12);
        at += 16;
        if (!r->n || at + r->n > d.n || r->w > 1 || r->f > 1 || r->w > r->f)
            ab_fail(c, "Invalid retained library region");
        r->p = d.p + at;
        at += r->n;
    }
    if (at != d.n)
        ab_fail(c, "Trailing retained library bytes");
    for (int i = 0; i < e->n; i++)
        for (int k = 0; k < e->n; k++)
            if (i != k && e->r[i].a <= e->r[k].a && (uint64_t)e->r[i].a + e->r[i].n > e->r[k].a)
                ab_fail(c, "Overlapping retained library regions");
}

static uint32_t emrs_word(const emrs *e, uint32_t i) { return ab_rd_u32(e->head + 32 + 4 * i); }

/* export_area02_library.rebuild (the count word set to the region count) */
static ab_view emrs_build(ab_ctx *c, const emrs *e)
{
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, e->head, 16);
    ab_put_u32(&b, (uint32_t)e->n);
    ab_put(&b, e->head + 20, HEAD - 20);
    for (int i = 0; i < e->n; i++) {
        ab_put_u32(&b, e->r[i].a);
        ab_put_u32(&b, (uint32_t)e->r[i].n);
        ab_put_u32(&b, e->r[i].w);
        ab_put_u32(&b, e->r[i].f);
        ab_put(&b, e->r[i].p, e->r[i].n);
    }
    ab_view v = {b.p, b.n};
    emrs check;
    emrs_parse(c, v, &check);
    return v;
}

static ab_view library(ab_ctx *c) { return ab_extract(c, "chunk27/f01_id37.bin"); }

/* export_roger_banks.block_model_size */
static size_t model_size(ab_ctx *c, ab_view d, size_t off)
{
    uint32_t blocks = ab_u32(c, d, off), qwc = ab_u32(c, d, off + 4), bones = ab_u32(c, d, off + 8),
             skel = ab_u32(c, d, off + 12);
    if (blocks < 1 || qwc != blocks * 0x82 || bones > 0xFF || skel != 0x40 + 16 * qwc)
        ab_fail(c, "the library model at +%#zx is not a block model", off);
    return skel + 0x50 * (size_t)bones;
}

static size_t model_off(ab_ctx *c, ab_view lib, uint32_t m) { return ab_u32(c, lib, 4 + 4 * (size_t)m) & ~3u; }

/* library[lo:hi] (both inside the file) */
static const uint8_t *lib_at(ab_ctx *c, ab_view lib, size_t lo, size_t hi)
{
    if (lo > hi || hi > lib.n)
        ab_fail(c, "a library span leaves chunk27/f01_id37.bin");
    return lib.p + lo;
}

/* the region whose address is exactly `a`; fails unless there is exactly one */
static int region_at(ab_ctx *c, const emrs *e, uint32_t a, const char *missing)
{
    int found = -1;
    for (int i = 0; i < e->n; i++)
        if (e->r[i].a == a) {
            if (found >= 0)
                ab_fail(c, "%s", missing);
            found = i;
        }
    if (found < 0)
        ab_fail(c, "%s", missing);
    return found;
}

static int has_region_at(const emrs *e, uint32_t a)
{
    for (int i = 0; i < e->n; i++)
        if (e->r[i].a == a)
            return 1;
    return 0;
}

/* a region's bytes are the library's at its address */
static int is_library_bytes(ab_view lib, uint32_t base, const rgn *r)
{
    if (r->a < base || (uint64_t)(r->a - base) + r->n > lib.n)
        return 0;
    return !memcmp(r->p, lib.p + (r->a - base), r->n);
}

/* the read-only span at `start` (exactly one region there, library bytes) grown to `end` */
static void grow_to(ab_ctx *c, emrs *e, ab_view lib, uint32_t base, size_t start, size_t end, int need_flag,
                    const char *missing, const char *differs)
{
    int i = region_at(c, e, base + (uint32_t)start, missing);
    rgn *r = &e->r[i];
    if (r->w || (need_flag && r->f != 1) || !is_library_bytes(lib, base, r))
        ab_fail(c, "%s", differs);
    if (start + r->n < end) {
        r->p = lib_at(c, lib, start, end);
        r->n = end - start;
    }
}

/* every model in `models` lies whole, with the file's bytes, in one region */
static void delivered(ab_ctx *c, const emrs *e, ab_view lib, uint32_t base, uint32_t model, const char *what)
{
    size_t off = model_off(c, lib, model), size = model_size(c, lib, off);
    uint32_t a = base + (uint32_t)off;
    const uint8_t *want = lib_at(c, lib, off, off + size);
    for (int i = 0; i < e->n; i++) {
        const rgn *r = &e->r[i];
        if (r->a <= a && (uint64_t)a + size <= (uint64_t)r->a + r->n && !memcmp(r->p + (a - r->a), want, size))
            return;
    }
    ab_fail(c, "%s %#x is not delivered exactly", what, model);
}

static void write_emrs(ab_ctx *c, ab_view v) { ab_write(c, EMRS, v.p, v.n); }

/* ---- the static rosters (export_area11_roster.walk_roster) ---- */

typedef struct { const char *file; uint32_t size, id; const char *sha; } overlay_pin;

static ab_view area_overlay(ab_ctx *c, const overlay_pin *pin)
{
    ab_view ov = ab_extract(c, pin->file);
    if (ov.n != pin->size || memcmp(ov.p, "MWo3", 4) || ab_rd_u32(ov.p + 4) != pin->id ||
        ab_rd_u32(ov.p + 8) != 0x823500u)
        ab_fail(c, "%s: not the original overlay (MWo3 id %u at 0x823500)", pin->file, pin->id);
    if (pin->sha && strcmp(ab_sha256_hex(c, ov.p, ov.n), pin->sha))
        ab_fail(c, "%s: not the pinned overlay", pin->file);
    return ov;
}

/* export_area01_common.static_reader: the ELF's load segment file part and the overlay */
static const uint8_t *rd(ab_ctx *c, ab_view ov, uint32_t a, uint32_t n)
{
    if (a >= 0x100000u && (uint64_t)a + n <= 0x100000u + 0x175B00u)
        return ab_elf_va(c, a, n);
    if (a >= 0x823500u && (uint64_t)a + n <= 0x823500u + ov.n)
        return ov.p + (a - 0x823500u);
    ab_fail(c, "address %#x outside the ELF and the area overlay", a);
}

typedef struct { uint32_t callback; uint8_t kind, item, model; } roster_row;

/* the rows (callback, +2/+6 kind, +3/+7 item, +4/+8 model) of the placement table (0x28-byte
   records, callback at +0x24) and the deferred groups (0x2C-byte records, callback at +0x28) */
static int roster_rows(ab_ctx *c, ab_view ov, int area, int sub, roster_row **out)
{
    const uint32_t DEF = 0x2C, PL = 0x28;
    roster_row *rows = NULL;
    int n = 0, cap = 0;
#define ROW(cb, k, it, m)                                                                        \
    do {                                                                                         \
        if (n == cap) {                                                                          \
            cap = cap ? cap * 2 : 64;                                                            \
            rows = ab_realloc(c, rows, sizeof *rows * (size_t)cap);                              \
        }                                                                                        \
        rows[n++] = (roster_row){cb, k, it, m};                                                  \
    } while (0)
    uint32_t pa = 0, np = 0;
    uint32_t table = ab_rd_u32(rd(c, ov, 0x24D7C0u + 4 * (uint32_t)area, 4));
    if (table) {
        pa = ab_rd_u32(rd(c, ov, table + 4 * (uint32_t)sub, 4));
        if (!pa)
            ab_fail(c, "placement pointer is 0 (the original would read address 0)");
        while ((int16_t)ab_rd_u16(rd(c, ov, pa + PL * np, 2)) != 0xFF) {
            const uint8_t *r = rd(c, ov, pa + PL * np, PL);
            ROW(ab_rd_u32(r + 0x24), r[2], r[3], r[4]);
            if (++np > 0x10000)
                ab_fail(c, "unterminated placement table");
        }
    }
    uint32_t registry = ab_rd_u32(rd(c, ov, 0x24D820u + 4 * (uint32_t)area, 4));
    if (registry) {
        uint32_t q = ab_rd_u32(rd(c, ov, registry + 4 * (uint32_t)sub, 4));
        if (!q)
            ab_fail(c, "D_0024D820 list pointer is 0 (the original would read address 0)");
        int groups = 0;
        for (;;) {
            uint32_t item = ab_rd_u32(rd(c, ov, q, 4));
            if (!item)
                ab_fail(c, "empty first item (the original would walk address 0)");
            uint32_t k = 0;
            while ((int16_t)ab_rd_u16(rd(c, ov, item + DEF * k, 2)) != -1) {
                const uint8_t *r = rd(c, ov, item + DEF * k, DEF);
                ROW(ab_rd_u32(r + 0x28), r[6], r[7], r[8]);
                if (++k > 0x10000)
                    ab_fail(c, "unterminated deferred group");
            }
            groups++;
            q += 4;
            if (!ab_rd_u32(rd(c, ov, q, 4)))
                break;
            if (groups >= 64)
                ab_fail(c, "too many deferred groups");
        }
    }
#undef ROW
    *out = rows;
    return n;
}

/* export_area02_library.library_pickup: 0015AFA0 unless (+3 & 15) == 1; 00219550 unless class 0 /
   item 0x28 */
static int library_pickup(const roster_row *r)
{
    return (r->callback == 0x15AFA0u && (r->kind & 15) != 1) ||
           (r->callback == 0x219550u && !(r->kind == 0 && r->item == 0x28));
}

/* the census: the area's library pickup models (over `subs`) must be exactly `want` (a 256-bit
   set); the 001C4960 owners' models are added to `owners` */
static void census(ab_ctx *c, const overlay_pin *pin, int area, const int *subs, int nsubs, const char *want,
                   uint8_t set[256], uint8_t owners[256])
{
    ab_view ov = area_overlay(c, pin);
    uint8_t got[256] = {0};
    for (int s = 0; s < nsubs; s++) {
        roster_row *rows;
        int n = roster_rows(c, ov, area, subs[s], &rows);
        for (int i = 0; i < n; i++) {
            if (library_pickup(&rows[i]))
                got[rows[i].model] = 1;
            if (owners && rows[i].callback == 0x1C4960u)
                owners[rows[i].model] = 1;
        }
    }
    uint8_t expect[256] = {0};
    for (const char *p = want; *p; p++)
        expect[(uint8_t)*p] = 1;
    if (memcmp(got, expect, sizeof got))
        ab_fail(c, "area %#x pickup model census changed", area);
    for (int i = 0; i < 256; i++)
        set[i] |= got[i];
}

/* the pinned overlays' SHA-256 (the exporters' OVERLAY_SHA256: hashes, not disc data) */
#define AREA00_SHA256 "86fb5d594ca8963d13404933cfd7bd2fbe2268b2468a83aa399fd2c1558b8784"
#define AREA02_SHA256 "10740d88df2a328c7e966a94525e9ddc1dbbb35f4d6b08aa46e629dbf6587f93"
#define AREA04_SHA256 "49cd7be912804c00bf11241ee3cf020690677fac2451d990fb30687b5d15f771"
static const overlay_pin AREA00 = {"OVERLAY/AREA00.BIN", 0x9F80, 1, AREA00_SHA256};
static const overlay_pin AREA02 = {"OVERLAY/AREA02.BIN", 0x5D80, 3, AREA02_SHA256};
static const overlay_pin AREA04 = {"OVERLAY/AREA04.BIN", 0x9400, 5, AREA04_SHA256};
/* export_mid_library reads these through export_area01_common.read_overlay (size, id, arena) */
static const overlay_pin AREA06 = {"OVERLAY/AREA06.BIN", 0x5A00, 6, NULL};
static const overlay_pin AREA22 = {"OVERLAY/AREA22.BIN", 0x900, 0x13, NULL};

/* ---- coat_face ---- */

void step_coat_face(ab_ctx *c)
{
    static const struct { uint32_t row; const char *file; } ROWS[] = {
        {0x19, "chunk03/f17_id19.bin"}, {0x1A, "chunk03/f18_id1a.bin"}, {0x1B, "chunk03/f19_id1b.bin"}};
    emrs e;
    emrs_parse(c, ab_read_out(c, EMRS), &e);
    int added = 0;
    for (int k = 0; k < 3; k++) {
        uint32_t a = emrs_word(&e, ROWS[k].row);
        ab_view face = ab_extract(c, ROWS[k].file);
        if (face.n != 0x4C800)
            ab_fail(c, "%s: %#zx bytes", ROWS[k].file, face.n);
        uint64_t end = (uint64_t)a + face.n;
        int present = 0;
        for (int i = 0; i < e.n; i++)
            if (e.r[i].a <= a && end <= (uint64_t)e.r[i].a + e.r[i].n)
                present = 1;
        if (present)
            continue;
        for (int i = 0; i < e.n; i++)
            if (e.r[i].a < end && a < (uint64_t)e.r[i].a + e.r[i].n)
                ab_fail(c, "row %#x overlaps the region at %#x", ROWS[k].row, e.r[i].a);
        int merged = 0;
        for (int i = 0; i < e.n && !merged; i++) {
            rgn *r = &e.r[i];
            if ((uint64_t)r->a + r->n == a && !r->w && !r->f) {
                uint8_t *p = ab_alloc(c, r->n + face.n);
                memcpy(p, r->p, r->n);
                memcpy(p + r->n, face.p, face.n);
                r->p = p;
                r->n += face.n;
                merged = 1;
            }
        }
        if (!merged) {
            if (e.n == 16)
                ab_fail(c, "%d regions: the provider holds 16", e.n + 1);
            e.r[e.n++] = (rgn){a, 0, 0, face.p, face.n};
        }
        added = 1;
    }
    if (!added)
        return;
    write_emrs(c, emrs_build(c, &e));
}

/* ---- cable_scene ---- */

void step_cable_scene(ab_ctx *c)
{
    const size_t BANK = 0x60000;
    const uint32_t EV_LO = 0x26AB98, EV_HI = 0x26ADB0;
    const char *src = "chunk15/f12_id44.bin";
    ab_view d = ab_extract(c, src);
    if (ab_u32(c, d, BANK) != 4)
        ab_fail(c, "bank 0x97: expected four clips (the camera, the player and the two actors)");
    const uint8_t *window = ab_elf_va(c, EV_LO, EV_HI - EV_LO);
    size_t nwords = (EV_HI - EV_LO) / 4;
    for (size_t i = 0; i < nwords; i++) {
        float w = ab_rd_f32(window + 4 * i);
        if (w != w || w == 1.0f / 0.0f || w == -1.0f / 0.0f)
            ab_fail(c, "the event window is not finite words ending with 0.0");
    }
    if (ab_rd_f32(window + 4 * (nwords - 1)) != 0.0f)
        ab_fail(c, "the event window is not finite words ending with 0.0");
    /* export_opening_camera.export(source, BANK, camera.emcc) */
    uint32_t count = ab_u32(c, d, BANK), first = ab_u32(c, d, BANK + 4) & ~3u, second = ab_u32(c, d, BANK + 8) & ~3u;
    if (count < 2 || first < 4 + count * 4 || second <= first + 16)
        ab_fail(c, "invalid camera/animation bank directory");
    size_t start = BANK + first, end = BANK + second;
    if (end > d.n || (end - start - 16) % 32)
        ab_fail(c, "invalid camera track extent");
    float duration = ab_rd_f32(d.p + start);
    size_t samples = (end - start - 16) / 32;
    if ((double)duration != (double)samples - 1)
        ab_fail(c, "camera track must include one lookahead sample");
    ab_view payload = ab_sub(c, d, start + 16, end - start - 16);
    /* extend_models: the region holding model 0x47's file grown down to D_0028A490[0x50] */
    emrs e;
    emrs_parse(c, ab_read_out(c, EMRS), &e);
    uint32_t lo = emrs_word(&e, 0x50);
    ab_restab t;
    ab_restab_build(c, &t, 11, 0, -1);
    static const uint32_t IDX[] = {0x50, 0x5A, 0x47};
    for (int k = 0; k < 3; k++)
        if (t.words[IDX[k]] != emrs_word(&e, IDX[k]))
            ab_fail(c, "D_0028A490[%#x] differs from the disc model", IDX[k]);
    uint32_t m47 = emrs_word(&e, 0x47);
    int host = -1, hosts = 0;
    for (int i = 0; i < e.n; i++)
        if (e.r[i].a <= m47 && m47 < (uint64_t)e.r[i].a + e.r[i].n) {
            host = i;
            hosts++;
        }
    if (hosts != 1 || e.r[host].w || e.r[host].f)
        ab_fail(c, "no single read-only region holds model 0x47");
    rgn *r = &e.r[host];
    uint32_t rend = r->a + (uint32_t)r->n;
    if (r->a > lo) {
        uint32_t m5a = emrs_word(&e, 0x5A);
        if ((uint64_t)r->a > (uint64_t)m5a + ab_rd_u32(ab_restab_resident(c, &t, m5a, 16).p + 12))
            ab_fail(c, "model 0x5A does not reach the region");
        ab_view below = ab_restab_resident(c, &t, lo, r->a - lo);
        ab_view same = ab_restab_resident(c, &t, r->a, r->n);
        if (memcmp(same.p, r->p, r->n))
            ab_fail(c, "the region differs from the resident bytes");
        uint8_t *p = ab_alloc(c, below.n + r->n);
        memcpy(p, below.p, below.n);
        memcpy(p + below.n, r->p, r->n);
        r->a = lo;
        r->p = p;
        r->n += below.n;
    } else if (r->a != lo || memcmp(ab_restab_resident(c, &t, lo, rend - lo).p, r->p, r->n))
        ab_fail(c, "the extended region differs from the resident bytes");
    for (int k = 0; k < 2; k++) {
        uint32_t a = emrs_word(&e, IDX[k]);
        if (a < lo || (uint64_t)(a - lo) + 16 > r->n)
            ab_fail(c, "model %#x leaves the region", IDX[k]);
        uint32_t size = ab_rd_u32(r->p + (a - lo) + 12);
        if ((uint64_t)a + size > rend)
            ab_fail(c, "model %#x leaves the region", IDX[k]);
    }
    for (int i = 0; i < e.n; i++)
        if (i != host && e.r[i].a < rend && lo < (uint64_t)e.r[i].a + e.r[i].n)
            ab_fail(c, "the extended region overlaps the region at %#x", e.r[i].a);
    ab_buf cam;
    ab_buf_init(&cam, c);
    ab_put(&cam, "EMCC", 4);
    ab_put_u32(&cam, 1);
    ab_put_u32(&cam, (uint32_t)samples);
    ab_put_f32(&cam, duration);
    ab_put(&cam, payload.p, payload.n);
    ab_write_buf(c, "scene_snow/cable_scene/camera.emcc", &cam);
    ab_json *info = ab_j_obj(c);
    ab_j_set(info, "source", ab_j_str(c, ab_fmt(c, "../extermination-decomp/extract/%s", src)));
    ab_j_set(info, "source_sha256", ab_j_str(c, ab_sha256_hex(c, d.p, d.n)));
    ab_j_set(info, "bank_offset", ab_j_int(c, (int64_t)BANK));
    ab_j_set(info, "camera_offset", ab_j_int(c, (int64_t)start));
    ab_j_set(info, "duration", ab_j_num(c, duration));
    ab_j_set(info, "samples", ab_j_int(c, (int64_t)samples));
    ab_j_set(info, "sample_sha256", ab_j_str(c, ab_sha256_hex(c, payload.p, payload.n)));
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, info, 2, 0);
    ab_put_u8(&j, '\n');
    ab_write_buf(c, "scene_snow/cable_scene/camera.json", &j);
    /* the region count is unchanged: the header is written as it was */
    write_emrs(c, emrs_build(c, &e));
    ab_buf fx;
    ab_buf_init(&fx, c);
    ab_put(&fx, "EMFX", 4);
    ab_put_u32(&fx, 1);
    ab_put_u32(&fx, (uint32_t)nwords);
    ab_put(&fx, window, EV_HI - EV_LO);
    ab_write_buf(c, "scene_snow/cable_scene/events.emfx", &fx);
}

/* ---- area00_library ---- */

void step_area00_library(ab_ctx *c)
{
    static const uint32_t SPANS[][2] = {{0x4D, 0x4F}, {0x58, 0x59}};
    ab_view prev = ab_read_out(c, EMRS), lib = library(c);
    emrs e, before;
    emrs_parse(c, prev, &e);
    before = e;
    uint32_t base = emrs_word(&e, GLOBAL);
    size_t table_size = 4 + 4 * (size_t)ab_u32(c, lib, 0);
    int ok = 0;
    for (int i = 0; i < e.n; i++)
        if (e.r[i].a == base && e.r[i].n == table_size && table_size <= lib.n && !memcmp(e.r[i].p, lib.p, table_size))
            ok = 1;
    if (!ok)
        ab_fail(c, "Retained library table differs from disc");
    for (int s = 0; s < 2; s++) {
        size_t start = model_off(c, lib, SPANS[s][0]), end_at = model_off(c, lib, SPANS[s][1]);
        size_t end = end_at + model_size(c, lib, end_at);
        uint32_t a = base + (uint32_t)start;
        int i = -1, hits = 0;
        for (int k = 0; k < e.n; k++)
            if (e.r[k].a <= a && a < (uint64_t)e.r[k].a + e.r[k].n) {
                i = k;
                hits++;
            }
        if (hits != 1)
            ab_fail(c, "Expected retained pickup span is missing");
        rgn *r = &e.r[i];
        if (r->w || r->f != 1 || !is_library_bytes(lib, base, r))
            ab_fail(c, "Existing pickup span differs from disc or has unexpected flags");
        size_t lo = r->a - base, hi = end > lo + r->n ? end : lo + r->n;
        r->p = lib_at(c, lib, lo, hi);
        r->n = hi - lo;
    }
    ab_view out = emrs_build(c, &e);
    for (int i = 0; i < before.n; i++)
        if (before.r[i].a != e.r[i].a || before.r[i].w != e.r[i].w || before.r[i].f != e.r[i].f ||
            e.r[i].n < before.r[i].n || memcmp(e.r[i].p, before.r[i].p, before.r[i].n))
            ab_fail(c, "Export changed existing bytes or flags");
    uint8_t models[256] = {0};
    static const int subs[] = {0, 1};
    census(c, &AREA00, 0, subs, 2, "\x4D\x4F\x58\x59\x72", models, NULL);
    for (int m = 0; m < 256; m++)
        if (models[m])
            delivered(c, &e, lib, base, (uint32_t)m, "Required pickup model");
    write_emrs(c, out);
}

/* ---- area02_library ---- */

void step_area02_library(ab_ctx *c)
{
    const uint32_t FIRST = 0x57, NEXT = 0x58, SPAN_FIRST = 0x67, SPAN_LAST = 0x7A, TAIL = 0x7D;
    ab_view lib = library(c);
    emrs e;
    emrs_parse(c, ab_read_out(c, EMRS), &e);
    uint32_t base = emrs_word(&e, GLOBAL);
    size_t first = model_off(c, lib, FIRST), nxt = model_off(c, lib, NEXT);
    if (!(first < first + model_size(c, lib, first) && first + model_size(c, lib, first) <= nxt) || nxt - first > 0x10000)
        ab_fail(c, "model 0x57 does not lie right before 0x58");
    size_t span = model_off(c, lib, SPAN_FIRST), tail = model_off(c, lib, TAIL);
    size_t tail_end = tail + model_size(c, lib, tail);
    for (uint32_t m = SPAN_LAST; m < TAIL; m++)
        if (model_off(c, lib, m) > model_off(c, lib, m + 1))
            ab_fail(c, "models 0x7A..0x7D are not in file order");
    grow_to(c, &e, lib, base, span, tail_end, 0, "the equipment span 0x67.. is missing (run export_roger_banks.py)",
            "the equipment span differs from disc or is writable");
    if (!has_region_at(&e, base + (uint32_t)first)) {
        int i = region_at(c, &e, base + (uint32_t)nxt,
                          "the retained span starting at model 0x58 is missing (run export_area00_library.py)");
        rgn *r = &e.r[i];
        if (r->w || r->f != 1 || !is_library_bytes(lib, base, r))
            ab_fail(c, "the 0x58 span differs from disc or has unexpected flags");
        r->p = lib_at(c, lib, first, nxt + r->n);
        r->n = nxt + r->n - first;
        r->a = base + (uint32_t)first;
    }
    ab_view out = emrs_build(c, &e);
    uint8_t models[256] = {0}, owners[256] = {0};
    static const int subs[] = {0, 1};
    census(c, &AREA02, 2, subs, 2, "\x4D\x4F\x57\x58\x72", models, owners);
    for (int m = 0; m < 256; m++)
        if (owners[m] != (m == 0x7D))
            ab_fail(c, "AREA02 001C4960 model census changed");
    models[0x7D] = 1;
    for (int m = 0; m < 256; m++)
        if (models[m])
            delivered(c, &e, lib, base, (uint32_t)m, "pickup model");
    write_emrs(c, out);
}

/* ---- area04_library ---- */

void step_area04_library(ab_ctx *c)
{
    const uint32_t PREVIOUS = 0x40, MODEL = 0x41, SPAN_START = 0x57, SCRIPT_MODEL = 0x5D, SPAN_FIRST = 0x53;
    ab_view lib = library(c);
    emrs e;
    emrs_parse(c, ab_read_out(c, EMRS), &e);
    uint32_t base = emrs_word(&e, GLOBAL);
    size_t prev = model_off(c, lib, PREVIOUS), model = model_off(c, lib, MODEL);
    size_t end = model + model_size(c, lib, model);
    if (!(prev < model) || model - prev > 0x10000)
        ab_fail(c, "model 0x41 does not follow 0x40");
    grow_to(c, &e, lib, base, prev, end, 0,
            "the retained span starting at model 0x40 is missing (run export_roger_banks.py)",
            "the 0x40 span differs from disc or is writable");
    size_t start = model_off(c, lib, SPAN_START), script = model_off(c, lib, SCRIPT_MODEL);
    size_t script_end = script + model_size(c, lib, script);
    for (uint32_t m = SPAN_START; m < SCRIPT_MODEL; m++)
        if (model_off(c, lib, m) > model_off(c, lib, m + 1))
            ab_fail(c, "models 0x57..0x5D are not in file order");
    if (script_end - start > 0x20000)
        ab_fail(c, "models 0x57..0x5D are not in file order");
    grow_to(c, &e, lib, base, start, script_end, 0,
            "the retained span starting at model 0x57 is missing (run export_area02_library.py)",
            "the 0x57 span differs from disc or is writable");
    int k = region_at(c, &e, base + (uint32_t)start, "the 0x57 span");
    size_t first = model_off(c, lib, SPAN_FIRST);
    for (uint32_t m = SPAN_FIRST; m < SPAN_START; m++)
        if (model_off(c, lib, m) > model_off(c, lib, m + 1))
            ab_fail(c, "models 0x53..0x57 are not in file order");
    if (start - first > 0x10000)
        ab_fail(c, "models 0x53..0x57 are not in file order");
    rgn *r = &e.r[k];
    r->p = lib_at(c, lib, first, start + r->n);
    r->n = start + r->n - first;
    r->a = base + (uint32_t)first;
    /* the door bank's region grows over the bank D_0028A490[0x3A] (chunk27/f03_id3a.bin) */
    uint32_t door = emrs_word(&e, DOOR_BANK), bank = emrs_word(&e, 0x3A);
    ab_view extra = ab_extract(c, "chunk27/f03_id3a.bin");
    int d = region_at(c, &e, door, "the door bank region is missing");
    rgn *dr = &e.r[d];
    if (bank < door)
        ab_fail(c, "the door bank region does not end where the 0x3A bank starts");
    if (dr->n == bank - door) {
        uint8_t *p = ab_alloc(c, dr->n + extra.n);
        memcpy(p, dr->p, dr->n);
        memcpy(p + dr->n, extra.p, extra.n);
        dr->p = p;
        dr->n += extra.n;
    } else if (bank - door > dr->n || dr->n - (bank - door) != extra.n || memcmp(dr->p + (bank - door), extra.p, extra.n))
        ab_fail(c, "the door bank region does not end where the 0x3A bank starts");
    ab_view out = emrs_build(c, &e);
    uint8_t models[256] = {0}, owners[256] = {0};
    static const int subs[] = {0};
    census(c, &AREA04, 4, subs, 1, "\x41\x4D\x4E\x4F\x57\x58\x6C\x72", models, owners);
    for (int m = 0; m < 256; m++)
        if (owners[m] != (m == 0x7D))
            ab_fail(c, "AREA04 001C4960 model census changed");
    models[0x7D] = 1;
    for (int m = 0; m < 256; m++)
        if (models[m])
            delivered(c, &e, lib, base, (uint32_t)m, "library model");
    delivered(c, &e, lib, base, SPAN_FIRST, "library model");
    delivered(c, &e, lib, base, SCRIPT_MODEL, "library model");
    write_emrs(c, out);
}

/* ---- mid_library ---- */

static void file_order(ab_ctx *c, ab_view lib, uint32_t lo, uint32_t hi, const char *msg)
{
    for (uint32_t m = lo; m < hi; m++)
        if (model_off(c, lib, m) > model_off(c, lib, m + 1))
            ab_fail(c, "%s", msg);
}

void step_mid_library(ab_ctx *c)
{
    const uint32_t SPAN = 0x40, LAST = 0x41, BREAK_FIRST = 0x1F, BREAK_TAIL = 0x29, SHOT_FIRST = 0x06,
                   COMPANION = 0x04, A13_FIRST = 0x53, A13_LAST = 0x5F, HATCH_FIRST = 0x4D, HATCH_LAST = 0x51;
    ab_view lib = library(c);
    emrs e;
    emrs_parse(c, ab_read_out(c, EMRS), &e);
    uint32_t base = emrs_word(&e, GLOBAL);
    size_t span = model_off(c, lib, SPAN), last = model_off(c, lib, LAST);
    size_t end = last + model_size(c, lib, last);
    if (!(span < last) || (int64_t)last - (int64_t)(span + model_size(c, lib, span)) > 0x100)
        ab_fail(c, "model 0x41 does not follow 0x40");
    grow_to(c, &e, lib, base, span, end, 0, "the span starting at model 0x40 is missing (run export_roger_banks.py)",
            "the 0x40 span differs from disc or is writable");
    file_order(c, lib, BREAK_FIRST, BREAK_TAIL, "models 0x1F..0x29 are not in file order");
    size_t first = model_off(c, lib, BREAK_FIRST), husk = model_off(c, lib, BREAK_TAIL);
    grow_to(c, &e, lib, base, first, husk + model_size(c, lib, husk), 0,
            "the break span starting at model 0x1F is missing (run export_roger_banks.py)",
            "the 0x1F span differs from disc or is writable");
    size_t lo = model_off(c, lib, COMPANION), shot = model_off(c, lib, SHOT_FIRST);
    file_order(c, lib, COMPANION, SHOT_FIRST, "models 0x04..0x06 are not in file order");
    if (lo + model_size(c, lib, lo) > shot)
        ab_fail(c, "models 0x04..0x06 are not in file order");
    if (!has_region_at(&e, base + (uint32_t)lo)) {
        int i = region_at(c, &e, base + (uint32_t)shot,
                          "the shot span starting at model 0x06 is missing (run export_roger_banks.py)");
        rgn *r = &e.r[i];
        if (r->w || !is_library_bytes(lib, base, r))
            ab_fail(c, "the 0x06 span differs from disc or is writable");
        r->p = lib_at(c, lib, lo, shot + r->n);
        r->n = shot + r->n - lo;
        r->a = base + (uint32_t)lo;
    }
    file_order(c, lib, A13_FIRST, A13_LAST, "models 0x53..0x5F are not in file order");
    size_t a13 = model_off(c, lib, A13_LAST);
    grow_to(c, &e, lib, base, model_off(c, lib, A13_FIRST), a13 + model_size(c, lib, a13), 0,
            "the span starting at model 0x53 is missing (run export_area02_library.py)",
            "the 0x53 span differs from disc or is writable");
    file_order(c, lib, HATCH_FIRST, HATCH_LAST, "models 0x4D..0x51 are not in file order");
    size_t hatch = model_off(c, lib, HATCH_LAST);
    grow_to(c, &e, lib, base, model_off(c, lib, HATCH_FIRST), hatch + model_size(c, lib, hatch), 0,
            "the span starting at model 0x4D is missing (run export_area02_library.py)",
            "the 0x4D span differs from disc or is writable");
    ab_view out = emrs_build(c, &e);
    uint8_t models[256] = {0};
    static const int subs[] = {0};
    census(c, &AREA22, 0x16, subs, 1, "\x41\x72", models, NULL);
    census(c, &AREA06, 6, subs, 1, "\x4D\x4F\x57\x58\x6C\x72", models, NULL);
    for (int m = 0; m < 256; m++)
        if (models[m])
            delivered(c, &e, lib, base, (uint32_t)m, "pickup model");
    delivered(c, &e, lib, base, BREAK_TAIL, "the crate husk");
    delivered(c, &e, lib, base, COMPANION, "the companion model");
    uint32_t npc = base + (uint32_t)a13;
    int has = 0;
    for (int i = 0; i < e.n; i++)
        if (e.r[i].a <= npc && npc < (uint64_t)e.r[i].a + e.r[i].n)
            has = 1;
    if (!has)
        ab_fail(c, "AREA13's model 0x5F is not delivered");
    write_emrs(c, out);
}

/* ---- boss_library ---- */

void step_boss_library(ab_ctx *c)
{
    static const uint32_t MODELS[] = {0x1A, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E};
    ab_view lib = library(c);
    emrs e;
    emrs_parse(c, ab_read_out(c, EMRS), &e);
    uint32_t base = emrs_word(&e, GLOBAL);
    for (size_t k = 0; k < sizeof MODELS / sizeof *MODELS; k++) {
        size_t off = model_off(c, lib, MODELS[k]);
        size_t end = off + model_size(c, lib, off);
        uint64_t a = (uint64_t)base + off;
        int inside = 0;
        for (int i = 0; i < e.n; i++)
            if (e.r[i].a <= a && base + end <= (uint64_t)e.r[i].a + e.r[i].n)
                inside = 1;
        if (inside)
            continue;
        int i = -1, hits = 0;
        for (int q = 0; q < e.n; q++)
            if (e.r[q].a < a && a <= (uint64_t)e.r[q].a + e.r[q].n + 0x1000 && !e.r[q].w) {
                i = q;
                hits++;
            }
        if (hits != 1)
            ab_fail(c, "no retained span ends before model %#x", MODELS[k]);
        rgn *r = &e.r[i];
        if (!is_library_bytes(lib, base, r))
            ab_fail(c, "the retained span differs from the library file");
        size_t start = r->a - base;
        r->p = lib_at(c, lib, start, end);
        r->n = end - start;
    }
    write_emrs(c, emrs_build(c, &e));
}

/* ---- later_library ---- */

static int cmp_rgn(const void *x, const void *y)
{
    const rgn *a = x, *b = y;
    return a->a < b->a ? -1 : a->a > b->a;
}

void step_later_library(ab_ctx *c)
{
    ab_view lib = library(c);
    emrs e, before;
    emrs_parse(c, ab_read_out(c, EMRS), &e);
    before = e;
    uint32_t base = emrs_word(&e, GLOBAL);
    uint64_t end = (uint64_t)base + lib.n;
    rgn inside[16], outside[16];
    int ni = 0, no = 0;
    for (int i = 0; i < e.n; i++) {
        if (base <= e.r[i].a && e.r[i].a < end)
            inside[ni++] = e.r[i];
        else
            outside[no++] = e.r[i];
    }
    if (!ni)
        ab_fail(c, "no region inside the library");
    qsort(inside, (size_t)ni, sizeof *inside, cmp_rgn);
    for (int i = 0; i < ni; i++)
        if (!is_library_bytes(lib, base, &inside[i]))
            ab_fail(c, "the region at %#x differs from the disc's library", inside[i].a);
    rgn result[64];
    int nr = 0;
    result[nr++] = inside[0];
    uint64_t cursor = (uint64_t)inside[0].a + inside[0].n;
    for (int i = 1; i < ni; i++) {
        rgn r = inside[i];
        if (r.a > cursor) {
            size_t lo = (size_t)(cursor - base);
            if (r.f == 1 && !r.w) {
                size_t hi = r.a - base + r.n;
                result[nr++] = (rgn){(uint32_t)cursor, 0, 1, lib_at(c, lib, lo, hi), hi - lo};
                cursor = (uint64_t)r.a + r.n;
                continue;
            }
            result[nr++] = (rgn){(uint32_t)cursor, 0, 1, lib_at(c, lib, lo, r.a - base), r.a - base - lo};
        }
        result[nr++] = r;
        cursor = (uint64_t)r.a + r.n;
    }
    if (cursor < end) {
        size_t lo = (size_t)(cursor - base);
        result[nr++] = (rgn){(uint32_t)cursor, 0, 1, lib_at(c, lib, lo, lib.n), lib.n - lo};
    }
    rgn merged[64];
    int nm = 0;
    for (int i = 0; i < nr; i++) {
        rgn r = result[i];
        if (nm && merged[nm - 1].w == 0 && merged[nm - 1].f == 1 && r.w == 0 && r.f == 1 &&
            (uint64_t)merged[nm - 1].a + merged[nm - 1].n == r.a) {
            rgn *m = &merged[nm - 1];
            /* adjacent library spans: their bytes are the library's, contiguous */
            m->p = lib_at(c, lib, m->a - base, r.a - base + r.n);
            m->n += r.n;
        } else
            merged[nm++] = r;
    }
    if (no + nm > 16)
        ab_fail(c, "%d regions: the provider holds 16", no + nm);
    e.n = 0;
    for (int i = 0; i < no; i++)
        e.r[e.n++] = outside[i];
    for (int i = 0; i < nm; i++)
        e.r[e.n++] = merged[i];
    ab_view out = emrs_build(c, &e);
    /* verify: every earlier region's bytes unchanged; the library spans contiguous to the end */
    for (int i = 0; i < before.n; i++) {
        const rgn *b = &before.r[i];
        uint64_t covered = 0;
        for (int k = 0; k < e.n; k++) {
            const rgn *r = &e.r[k];
            uint64_t lo = b->a > r->a ? b->a : r->a;
            uint64_t hi = (uint64_t)b->a + b->n < (uint64_t)r->a + r->n ? (uint64_t)b->a + b->n : (uint64_t)r->a + r->n;
            if (lo >= hi)
                continue;
            if (memcmp(b->p + (lo - b->a), r->p + (lo - r->a), (size_t)(hi - lo)))
                ab_fail(c, "the bytes of the region at %#x changed", b->a);
            covered += hi - lo;
        }
        if (covered != b->n)
            ab_fail(c, "the bytes of the region at %#x changed", b->a);
    }
    rgn spans[16];
    int ns = 0;
    for (int k = 0; k < e.n; k++)
        if (base <= e.r[k].a && e.r[k].a < end)
            spans[ns++] = e.r[k];
    qsort(spans, (size_t)ns, sizeof *spans, cmp_rgn);
    uint64_t at = spans[0].a;
    for (int k = 0; k < ns; k++) {
        if (spans[k].a != at)
            ab_fail(c, "a gap at %#llx", (unsigned long long)at);
        at = (uint64_t)spans[k].a + spans[k].n;
    }
    if (at != end)
        ab_fail(c, "the regions end at %#llx", (unsigned long long)at);
    write_emrs(c, out);
}
