/* spu2_effects (tools/export_spu2_effects.py): spu2/effects.emrv and effects.json, the SPU2 reverb
 * configurations the original sound driver writes. SNDN2DRV.IRX and LIBSD.IRX from the disc are
 * loaded, relocated and linked as the IOP loader does (ab_iop.c), then the driver's command
 * dispatcher (module offset 0x634) runs on the IOP interpreter with the SPU2 register page
 * (0x1F900000, the public SPU2 register map) modelled: once with the six configuration commands
 * of the EE's 001FB210, then per core and effect mode 0..9 the same end / mode / return-volume
 * commands. As the oracle checks, the run may read IOP RAM only inside the two modules and an
 * eight-byte stack residue (pinned to the captured values), never reach an unlinked import, and
 * must give the same records with the modules loaded elsewhere. */
#include "../ab.h"
#include "../ab_iop.h"
#include <stdio.h>
#include <string.h>

#define IOP_STACK 0x1FF000u
#define RESIDUE 0x1FEFB4u
#define LIBSD_BASE 0x51C30u
#define DRIVER_BASE 0x56330u
#define RECORD_SIZE 124
#define HEADER_SIZE 96

/* 001FB210's six calls (the decomp's src/func_001FB210.c): command 0x14 sets the work-area end,
   0x15 the effect mode, 0x16 the return volumes, per core */
static const uint32_t INIT[6][4] = {{0x14, 0, 0x1FFFFF, 0}, {0x15, 0, 4, 0}, {0x16, 0, 0, 0},
                                    {0x14, 1, 0x19FFFF, 0}, {0x15, 1, 4, 0}, {0x16, 1, 0, 0}};
/* the reference capture's IOP RAM digest the asset header carries (the disc path's value) */
static const char REFERENCE_IOP_SHA256[] = "c0234367f695b527caf8eb98e8f44cc7a2a61c774fec5a026480e815be271766";

/* driver offsets of the LIBSD import stubs the oracle answers itself */
enum { SET_PARAM = 0x314C, GET_PARAM = 0x3154, SET_SWITCH = 0x315C, SET_ADDR = 0x3164, GET_ADDR = 0x316C,
       VOICE_TRANS = 0x317C, TRANS_STATUS = 0x318C, MEMCPY = 0x326C, MEMSET = 0x3274, ZERO = 0x3174 };

typedef struct {
    ab_ctx *c;
    const uint8_t *iop;     /* the image the run starts from (and fetches code from) */
    uint32_t base;          /* the driver's load address */
    uint8_t *fetched, *live_in;
} oracle;

typedef struct { uint32_t kind; } stub_ud;

static void stub(ab_iop_cpu *cpu, void *ud)
{
    uint32_t kind = ((stub_ud *)ud)->kind, a0 = cpu->r[4], a1 = cpu->r[5], a2 = cpu->r[6];
    cpu->r[2] = 0;
    if (kind == VOICE_TRANS) {     /* the oracle reads its size and data (to log a hash) */
        uint32_t size = ab_iop_load(cpu, cpu->r[29] + 0x10, 4);
        for (uint32_t i = 0; i < size; i++)
            ab_iop_load(cpu, a2 + i, 1);
    } else if (kind == TRANS_STATUS) {
        cpu->r[2] = 1;
    } else if (kind == MEMCPY) {
        for (uint32_t i = 0; i < a2; i++)
            ab_iop_save(cpu, a0 + i, ab_iop_load(cpu, a1 + i, 1), 1);
        cpu->r[2] = a0;
    } else if (kind == MEMSET) {
        for (uint32_t i = 0; i < a2; i++)
            ab_iop_save(cpu, a0 + i, a1 & 0xFF, 1);
        cpu->r[2] = a0;
    }
    /* get_param / get_addr answer the oracle's all-zero scripts; the others only log */
}

/* one execute(): a fresh copy of the image, the commands in order; the register page and the
   offsets written */
static void execute(oracle *o, const uint32_t (*cmds)[4], int n, uint8_t regs[0x800], uint8_t written[0x800])
{
    ab_ctx *c = o->c;
    uint8_t *ram = ab_alloc(c, AB_IOP_RAM);
    memcpy(ram, o->iop, AB_IOP_RAM);
    ab_iop_cpu cpu;
    ab_iop_cpu_init(c, &cpu, ram, o->iop, IOP_STACK);
    memset(regs, 0, 0x800);
    memset(written, 0, 0x800);
    cpu.mmio_base = 0x1F900000u;
    cpu.mmio = regs;
    cpu.mmio_written = written;
    cpu.fetched = o->fetched;
    cpu.live_in = o->live_in;
    cpu.written = ab_alloc(c, AB_IOP_RAM);
    static stub_ud kinds[] = {{GET_PARAM}, {SET_SWITCH}, {GET_ADDR}, {VOICE_TRANS}, {TRANS_STATUS}, {MEMCPY},
                              {MEMSET}, {ZERO}};
    for (size_t k = 0; k < sizeof kinds / sizeof kinds[0]; k++)
        ab_iop_hook_set(&cpu, o->base + kinds[k].kind, stub, &kinds[k]);
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < 4; k++) {
            uint32_t a = (o->base + 0x34B0 + 4 * (uint32_t)k) & (AB_IOP_RAM - 1);
            memcpy(ram + a, &cmds[i][k], 4);
            cpu.written[a] = cpu.written[a + 1] = cpu.written[a + 2] = cpu.written[a + 3] = 1;
        }
        uint32_t args[3] = {o->base + 0x34B0, 16, 0};
        ab_iop_call(&cpu, o->base + 0x634, args, 3);
    }
}

/* zlib's CRC-32 (the reflected 0xEDB88320 polynomial) */
static uint32_t crc32_of(const uint8_t *p, size_t n)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        crc ^= p[i];
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

static uint32_t half(const uint8_t *regs, uint32_t off) { return (uint32_t)regs[off] | (uint32_t)regs[off + 1] << 8; }
static uint32_t addr(const uint8_t *regs, uint32_t off) { return half(regs, off) << 16 | half(regs, off + 2); }

static ab_json *written_map(ab_ctx *c, const uint8_t *regs, const uint8_t *written)
{
    ab_json *m = ab_j_obj(c);
    for (uint32_t x = 0; x < 0x800; x += 2)
        if (written[x])
            ab_j_set(m, ab_fmt(c, "%03x", x), ab_j_int(c, half(regs, x)));
    return m;
}

typedef struct { ab_buf binary; ab_json *rows, *initial; uint8_t sig[32]; } results;

/* records(): the 20 effect records, their JSON rows and the initial register map */
static void records(oracle *o, results *out)
{
    ab_ctx *c = o->c;
    uint8_t regs[0x800], written[0x800];
    ab_buf sig;
    ab_buf_init(&sig, c);
    execute(o, INIT, 6, regs, written);
    out->initial = written_map(c, regs, written);
    ab_put(&sig, regs, 0x800);
    ab_put(&sig, written, 0x800);
    ab_buf_init(&out->binary, c);
    out->rows = ab_j_arr(c);
    for (uint32_t core = 0; core < 2; core++)
        for (uint32_t mode = 0; mode < 10; mode++) {
            uint32_t cmds[3][4] = {{0x14, core, INIT[core * 3][2], 0}, {0x15, core, mode, 0},
                                   {0x16, core, INIT[core * 3 + 2][2], INIT[core * 3 + 2][3]}};
            execute(o, (const uint32_t(*)[4])cmds, 3, regs, written);
            ab_put(&sig, regs, 0x800);
            ab_put(&sig, written, 0x800);
            uint32_t a = 0x2E0 + 0x400 * core, p = 0x760 + core * 40;
            uint32_t start = addr(regs, a), end = INIT[core * 3][2] / 2;
            static const uint32_t AOFF[22] = {4, 8, 0xC, 0x10, 0x24, 0x28, 0x2C, 0x30, 0x44, 0x48, 0x14,
                                              0x1C, 0x34, 0x3C, 0x18, 0x20, 0x38, 0x40, 0x4C, 0x54, 0x50, 0x58};
            static const uint32_t COFF[10] = {0x24, 0x26, 0x14, 0x1E, 0x16, 0x18, 0x1A, 0x1C, 0x20, 0x22};
            uint32_t addresses[22];
            int16_t coef[10];
            for (int i = 0; i < 22; i++) {
                addresses[i] = addr(regs, a + AOFF[i]);
                if (addresses[i] >= 0x100000)
                    ab_fail(c, "spu2 effects: core %u mode %u address %#x", core, mode, addresses[i]);
            }
            for (int i = 0; i < 10; i++)
                coef[i] = (int16_t)half(regs, p + COFF[i]);
            if (!(start <= end && end < 0x100000))
                ab_fail(c, "spu2 effects: core %u mode %u work area %#x..%#x", core, mode, start, end);
            for (uint32_t x = a + 4; x < a + 0x5C; x++)
                if (!written[x])
                    ab_fail(c, "effect configuration had unwritten fields");
            for (uint32_t x = 0x774 + core * 40; x < 0x788 + core * 40; x++)
                if (!written[x])
                    ab_fail(c, "effect configuration had unwritten fields");
            ab_put_u32(&out->binary, core);
            ab_put_u32(&out->binary, mode);
            ab_put_u32(&out->binary, start);
            ab_put_u32(&out->binary, end);
            for (int i = 0; i < 22; i++)
                ab_put_u32(&out->binary, addresses[i]);
            for (int i = 0; i < 10; i++)
                ab_put_u16(&out->binary, (uint16_t)coef[i]);
            ab_json *row = ab_j_obj(c), *aj = ab_j_arr(c), *cj = ab_j_arr(c);
            for (int i = 0; i < 22; i++)
                ab_j_push(aj, ab_j_int(c, addresses[i]));
            for (int i = 0; i < 10; i++)
                ab_j_push(cj, ab_j_int(c, coef[i]));
            ab_j_set(row, "core", ab_j_int(c, core));
            ab_j_set(row, "mode", ab_j_int(c, mode));
            ab_j_set(row, "start", ab_j_int(c, start));
            ab_j_set(row, "end", ab_j_int(c, end));
            ab_j_set(row, "addresses", aj);
            ab_j_set(row, "coefficients", cj);
            ab_j_set(row, "written_registers", written_map(c, regs, written));
            ab_j_push(out->rows, row);
        }
    ab_put(&sig, out->binary.p, out->binary.n);
    ab_sha256(sig.p, sig.n, out->sig);
}

/* sound_image() with the residue pinned */
static void disc_image(ab_ctx *c, ab_iop_image *im, const ab_irx *libsd, const ab_irx *drv, uint32_t lb, uint32_t db)
{
    ab_iop_image_init(c, im);
    ab_iop_load_module(c, im, libsd, lb);
    ab_iop_load_module(c, im, drv, db);
    ab_iop_link(c, im);
    uint32_t residue[2] = {0x00000000, 0x000191F0};
    memcpy(im->ram + RESIDUE, residue, 8);
}

/* DriverOracle: the driver found by its dispatcher's first words, every unrelocated word checked */
static uint32_t find_driver(ab_ctx *c, const ab_iop_image *im, const ab_irx *drv)
{
    const uint8_t *text = drv->raw.p + drv->text_off, *key = text + 0x634;
    long hit = -1;
    for (uint32_t i = 0; i + 0x18 <= AB_IOP_RAM; i++)
        if (!memcmp(im->ram + i, key, 0x18)) {
            if (hit >= 0)
                ab_fail(c, "driver not found in IOP RAM (twice)");
            hit = (long)i;
        }
    if (hit < 0x634)
        ab_fail(c, "driver not found in IOP RAM");
    uint32_t base = (uint32_t)hit - 0x634;
    uint8_t *skip = ab_alloc(c, drv->text_len + 8);
    for (uint32_t s = 0, n = ab_u16(c, drv->raw, 48); s < n; s++) {
        uint32_t table = ab_u32(c, drv->raw, 32), stride = ab_u16(c, drv->raw, 46);
        size_t h = table + (size_t)s * stride;
        uint32_t type = ab_u32(c, drv->raw, h + 4), info = ab_u32(c, drv->raw, h + 28);
        uint32_t off = ab_u32(c, drv->raw, h + 16), size = ab_u32(c, drv->raw, h + 20);
        uint32_t target_off = ab_u32(c, drv->raw, table + (size_t)info * stride + 16);
        if (type != 9 || target_off != drv->text_off)
            continue;
        for (uint32_t k = 0; k + 8 <= size; k += 8) {
            uint32_t at = ab_u32(c, drv->raw, off + k);
            if (at < drv->text_len)
                skip[at] = 1;
        }
    }
    for (uint32_t i = 0x3130; i + 4 < drv->text_len; i += 4)
        if (ab_rd_u32(text + i) == 0x03E00008u && (ab_rd_u32(text + i + 4) & 0xFFFF0000u) == 0x24000000u)
            skip[i] = 1;
    for (uint32_t i = 0x3130; i + 8 < drv->text_len; i += 4)
        if (ab_rd_u32(text + i) == 0x41E00000u)
            skip[i + 4] = skip[i + 8] = 1;
    for (uint32_t i = 0; i + 4 <= drv->text_len; i += 4)
        if (!skip[i] && memcmp(text + i, im->ram + base + i, 4))
            ab_fail(c, "driver word differs at %#x", i);
    return base;
}

void step_spu2_effects(ab_ctx *c)
{
    ab_view irx_raw = ab_disc_file(c, "IRX/SNDN2DRV.IRX"), libsd_raw = ab_disc_file(c, "IRX/LIBSD.IRX");
    ab_irx drv, libsd;
    ab_irx_parse(c, &libsd, libsd_raw, "LIBSD");
    ab_irx_parse(c, &drv, irx_raw, "SNDN2DRV");
    ab_iop_image im;
    disc_image(c, &im, &libsd, &drv, LIBSD_BASE, DRIVER_BASE);
    oracle o = {c, im.ram, find_driver(c, &im, &drv), ab_alloc(c, AB_IOP_RAM), ab_alloc(c, AB_IOP_RAM)};
    results res;
    records(&o, &res);
    /* the footprint: outside the modules only the residue; no unlinked import reached */
    for (uint32_t x = 0; x < AB_IOP_RAM; x++) {
        if (!o.fetched[x] && !o.live_in[x])
            continue;
        int inside = 0;
        for (int m = 0; m < im.nmod; m++)
            inside |= x >= im.mod[m].base && x < im.mod[m].base + im.mod[m].memsz;
        if (!inside && !(x >= RESIDUE && x < RESIDUE + 8))
            ab_fail(c, "the effect path read IOP RAM outside LIBSD, SNDN2DRV and the residue (%#x)", x);
    }
    for (uint32_t x = RESIDUE; x < RESIDUE + 8; x++)
        if (!o.live_in[x])
            ab_fail(c, "the effect path no longer reads the pinned stack residue");
    for (int k = 0; k < im.nunresolved; k++)
        for (uint32_t i = 0; i < 8; i++)
            if (o.fetched[im.unresolved[k] + i])
                ab_fail(c, "the effect path reached an unlinked import");
    /* the same records with the modules loaded elsewhere */
    ab_iop_image moved;
    disc_image(c, &moved, &libsd, &drv, 0x1A0000, 0x100010);
    oracle o2 = {c, moved.ram, find_driver(c, &moved, &drv), ab_alloc(c, AB_IOP_RAM), ab_alloc(c, AB_IOP_RAM)};
    results res2;
    records(&o2, &res2);
    if (memcmp(res.sig, res2.sig, 32))
        ab_fail(c, "effect records depend on the module load addresses");

    uint8_t digest[32], ref[32];
    ab_sha256(irx_raw.p, irx_raw.n, digest);
    for (int i = 0; i < 32; i++) {
        unsigned v;
        sscanf(REFERENCE_IOP_SHA256 + 2 * i, "%2x", &v);
        ref[i] = (uint8_t)v;
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMRV", 4);
    uint32_t head[7] = {1, HEADER_SIZE, RECORD_SIZE, 20, INIT[1][2], INIT[4][2], 0};
    for (int i = 0; i < 7; i++)
        ab_put_u32(&b, head[i]);
    ab_put(&b, digest, 32);
    ab_put(&b, ref, 32);
    ab_put(&b, res.binary.p, res.binary.n);
    if (b.n != HEADER_SIZE + 20 * RECORD_SIZE)
        ab_fail(c, "spu2 effects: %zu bytes", b.n);
    ab_set_u32(&b, 28, crc32_of(b.p + HEADER_SIZE, b.n - HEADER_SIZE));
    ab_write_buf(c, "spu2/effects.emrv", &b);

    ab_json *j = ab_j_obj(c), *modes = ab_j_arr(c), *vols = ab_j_arr(c);
    ab_j_push(modes, ab_j_int(c, INIT[1][2]));
    ab_j_push(modes, ab_j_int(c, INIT[4][2]));
    for (int core = 0; core < 2; core++)
        ab_j_push(vols, ab_j_push(ab_j_push(ab_j_arr(c), ab_j_int(c, INIT[core * 3 + 2][2])),
                                  ab_j_int(c, INIT[core * 3 + 2][3])));
    ab_j_set(j, "schema", ab_j_str(c, "EMRV1"));
    ab_j_set(j, "driver_sha256", ab_j_str(c, ab_hex(c, digest, 32)));
    ab_j_set(j, "iop_sha256", ab_j_str(c, REFERENCE_IOP_SHA256));
    ab_j_set(j, "asset_sha256", ab_j_str(c, ab_sha256_hex(c, b.p, b.n)));
    ab_j_set(j, "method", ab_j_str(c, "original SNDN2DRV dispatcher and LIBSD, loaded from the disc"));
    ab_j_set(j, "register_map", ab_j_str(c, "https://ps2dev.github.io/ps2sdk/spu2regs_8h.html"));
    ab_j_set(j, "source_init", ab_j_str(c, "Extermination/src/func_001FB210.c"));
    ab_j_set(j, "initial_modes", modes);
    ab_j_set(j, "initial_return_volumes", vols);
    ab_j_set(j, "initial_written_registers", res.initial);
    ab_json *unknown = ab_j_arr(c), *notes = ab_j_arr(c);
    ab_j_push(unknown, ab_j_str(c, "core master initialization"));
    ab_j_push(unknown, ab_j_str(c, "MMIX initialization"));
    ab_j_push(unknown, ab_j_str(c, "dynamic sequence mode changes"));
    ab_j_push(notes, ab_j_str(c, "Offsets are normalized 16-bit sample positions."));
    ab_j_push(notes, ab_j_str(c, "The work-area clear DMA is stubbed; no delay RAM is exported."));
    ab_j_push(notes, ab_j_str(c, "The raw page contains only registers written by the original calls."));
    ab_j_set(j, "unknown", unknown);
    ab_j_set(j, "notes", notes);
    ab_j_set(j, "rows", res.rows);
    ab_buf jb;
    ab_buf_init(&jb, c);
    ab_json_dump(&jb, j, 2, 0);
    ab_put(&jb, "\n", 1);
    ab_write_buf(c, "spu2/effects.json", &jb);
}

/* check:iop - the driver's dispatcher on the IOP interpreter for 400 command sequences beyond the
 * recipe's (random effect-area ends, modes 0..9 and return volumes on both cores, one to six
 * commands, the modules at the capture's bases and elsewhere): each case's commands and the SHA-256
 * of the register page and its written mask, as checks/iop.json (tools/assetbuild/
 * check_foundations.py replays them on the Python interpreter, export_spu2_effects.execute). */
void check_iop(ab_ctx *c)
{
    ab_view irx_raw = ab_disc_file(c, "IRX/SNDN2DRV.IRX"), libsd_raw = ab_disc_file(c, "IRX/LIBSD.IRX");
    ab_irx drv, libsd;
    ab_irx_parse(c, &libsd, libsd_raw, "LIBSD");
    ab_irx_parse(c, &drv, irx_raw, "SNDN2DRV");
    ab_iop_image im[2];
    disc_image(c, &im[0], &libsd, &drv, LIBSD_BASE, DRIVER_BASE);
    disc_image(c, &im[1], &libsd, &drv, 0x1A0000, 0x100010);
    oracle o[2];
    for (int k = 0; k < 2; k++) {
        o[k] = (oracle){c, im[k].ram, find_driver(c, &im[k], &drv), ab_alloc(c, AB_IOP_RAM),
                        ab_alloc(c, AB_IOP_RAM)};
    }
    uint64_t rng = 0x5EED0F10Bull;
    ab_json *out = ab_j_obj(c);
    uint8_t regs[0x800], written[0x800];
    for (int i = 0; i < 400; i++) {
        uint32_t cmds[6][4];
        rng = rng * 6364136223846793005ull + 1442695040888963407ull;
        int n = 1 + (int)((rng >> 33) % 6), which = i & 1;
        ab_json *cj = ab_j_arr(c);
        for (int k = 0; k < n; k++) {
            rng = rng * 6364136223846793005ull + 1442695040888963407ull;
            uint32_t r = (uint32_t)(rng >> 32), kind = 0x14 + r % 3, core = (r >> 2) & 1;
            rng = rng * 6364136223846793005ull + 1442695040888963407ull;
            uint32_t v = (uint32_t)(rng >> 32);
            cmds[k][0] = kind;
            cmds[k][1] = core;
            cmds[k][2] = kind == 0x14 ? (v & 0x1FFFFF) | 1 : kind == 0x15 ? v % 10 : v & 0xFFFF;
            cmds[k][3] = kind == 0x16 ? v >> 16 : 0;
            ab_json *one = ab_j_arr(c);
            for (int x = 0; x < 4; x++)
                ab_j_push(one, ab_j_uint(c, cmds[k][x]));
            ab_j_push(cj, one);
        }
        execute(&o[which], (const uint32_t(*)[4])cmds, n, regs, written);
        uint8_t both[0x1000];
        memcpy(both, regs, 0x800);
        memcpy(both + 0x800, written, 0x800);
        ab_json *row = ab_j_obj(c);
        ab_j_set(row, "moved", ab_j_int(c, which));
        ab_j_set(row, "commands", cj);
        ab_j_set(row, "sha256", ab_j_str(c, ab_sha256_hex(c, both, sizeof both)));
        ab_j_set(out, ab_fmt(c, "%d", i), row);
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, out, 1, 0);
    ab_write_buf(c, "checks/iop.json", &b);
}
