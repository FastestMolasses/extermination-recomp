/* ab_iop.c - see ab_iop.h. The instruction set is the MIPS I subset the IOP modules' executed code
 * uses; anything else fails the run, as the oracle's interpreter does. Loads must not feed the next
 * instruction (the load-delay slot): the oracle refuses that hazard too. */
#include "ab_iop.h"
#include <string.h>

#define IMPORT_MAGIC 0x41E00000u
#define EXPORT_MAGIC 0x41C00000u
#define JR_RA 0x03E00008u

static uint32_t vu32(ab_ctx *c, ab_view v, size_t at) { return ab_u32(c, v, at); }
static int32_t sx16(uint32_t v) { return (int16_t)(v & 0xFFFF); }

typedef struct { uint32_t name, type, flags, addr, offset, size, link, info, align, entsize; } shdr;

static shdr section(ab_ctx *c, ab_view raw, uint32_t i)
{
    uint32_t table = vu32(c, raw, 32), stride = ab_u16(c, raw, 46);
    shdr h;
    uint32_t *w = &h.name;
    for (int k = 0; k < 10; k++)
        w[k] = vu32(c, raw, table + (size_t)i * stride + 4 * (size_t)k);
    return h;
}

static uint32_t nsections(ab_ctx *c, ab_view raw) { return ab_u16(c, raw, 48); }

static int section_named(ab_ctx *c, ab_view raw, const char *want, shdr *out)
{
    shdr names = section(c, raw, ab_u16(c, raw, 50));
    for (uint32_t i = 0; i < nsections(c, raw); i++) {
        shdr h = section(c, raw, i);
        ab_view s = ab_sub(c, raw, names.offset + h.name, 1);
        size_t n = strlen(want);
        if (h.name + n < names.size && !memcmp(ab_sub(c, raw, names.offset + h.name, n + 1).p, want, n + 1)) {
            *out = h;
            return 1;
        }
        (void)s;
    }
    return 0;
}

void ab_irx_parse(ab_ctx *c, ab_irx *m, ab_view raw, const char *name)
{
    memset(m, 0, sizeof *m);
    if (raw.n < 52 || memcmp(raw.p, "\x7f" "ELF", 4) || ab_u16(c, raw, 16) != 0xFF80)
        ab_fail(c, "%s: not an IRX module", name);
    m->name = name;
    m->raw = raw;
    uint32_t ph = vu32(c, raw, 28), nph = ab_u16(c, raw, 44), found = 0;
    for (uint32_t i = 0; i < nph; i++) {
        size_t p = ph + 32 * (size_t)i;
        if (vu32(c, raw, p) != 1)
            continue;
        if (found++ || vu32(c, raw, p + 8) != 0)
            ab_fail(c, "%s: expected one segment at 0", name);
        uint32_t off = vu32(c, raw, p + 4);
        m->filesz = vu32(c, raw, p + 16);
        m->memsz = vu32(c, raw, p + 20);
        m->segment = ab_sub(c, raw, off, m->filesz).p;
    }
    if (!found || m->memsz < m->filesz)
        ab_fail(c, "%s: expected one segment at 0", name);
    shdr text, rodata;
    if (!section_named(c, raw, ".text", &text) || !section_named(c, raw, ".rodata", &rodata))
        ab_fail(c, "%s: no .text / .rodata", name);
    m->text_size = text.size;
    m->text_off = text.offset;
    m->text_len = text.size;
    m->rodata_end = rodata.addr + rodata.size;
    if (m->text_size > m->filesz)
        ab_fail(c, "%s: .text outside the segment", name);
}

/* Irx.relocated(base) */
static void relocate(ab_ctx *c, const ab_irx *m, uint32_t base, uint8_t *seg)
{
    memset(seg, 0, m->memsz);
    memcpy(seg, m->segment, m->filesz);
    uint8_t *orig = ab_alloc(c, m->memsz + 4);
    memcpy(orig, seg, m->memsz);
    for (uint32_t s = 0; s < nsections(c, m->raw); s++) {
        shdr h = section(c, m->raw, s);
        if (h.type != 9)
            continue;
        shdr target = section(c, m->raw, h.info);
        if (target.addr != 0 && target.addr >= m->memsz)
            ab_fail(c, "%s: relocation target outside the segment", m->name);
        ab_view rel = ab_sub(c, m->raw, h.offset, h.size);
        size_t n = rel.n / 8;
        for (size_t k = 0; k < n; k++) {
            uint32_t off = ab_rd_u32(rel.p + 8 * k), kind = ab_rd_u32(rel.p + 8 * k + 4) & 0xFF;
            if (off + 4 > m->memsz)
                ab_fail(c, "%s: relocation at %#x outside the segment", m->name, off);
            uint32_t word = ab_rd_u32(seg + off);
            if (kind == 2) {
                word += base;
            } else if (kind == 4) {
                word = (word & 0xFC000000u) | ((((word & 0x3FFFFFF) << 2) + base) >> 2 & 0x3FFFFFF);
            } else if (kind == 5) {
                size_t j = k + 1;
                while (j < n && (ab_rd_u32(rel.p + 8 * j + 4) & 0xFF) != 6)
                    j++;
                if (j == n)
                    ab_fail(c, "%s: HI16 without a LO16", m->name);
                uint32_t lo = ab_rd_u32(rel.p + 8 * j);
                if (lo + 4 > m->memsz)
                    ab_fail(c, "%s: LO16 outside the segment", m->name);
                int64_t value = ((int64_t)(ab_rd_u32(orig + off) & 0xFFFF) << 16) + sx16(ab_rd_u32(orig + lo)) + base;
                word = (word & 0xFFFF0000u) | (uint32_t)(((value - sx16((uint32_t)value)) >> 16) & 0xFFFF);
            } else if (kind == 6) {
                word = (word & 0xFFFF0000u) | ((word + base) & 0xFFFF);
            } else {
                ab_fail(c, "%s: relocation type %u", m->name, kind);
            }
            memcpy(seg + off, &(uint32_t){word}, 4);
        }
    }
}

void ab_iop_image_init(ab_ctx *c, ab_iop_image *im)
{
    memset(im, 0, sizeof *im);
    im->ram = ab_alloc(c, AB_IOP_RAM);
}

void ab_iop_load_module(ab_ctx *c, ab_iop_image *im, const ab_irx *m, uint32_t base)
{
    if (base % 16 || base + m->memsz > AB_IOP_RAM || im->nmod == 4)
        ab_fail(c, "%s: cannot load at %#x", m->name, base);
    for (int i = 0; i < im->nmod; i++)
        if (!(base + m->memsz <= im->mod[i].base || im->mod[i].base + im->mod[i].memsz <= base))
            ab_fail(c, "modules overlap");
    relocate(c, m, base, im->ram + base);
    im->mod[im->nmod] = *m;
    im->mod[im->nmod++].base = base;
}

/* Irx.tables: the import / export table offsets in .text */
static int tables(const ab_irx *m, uint32_t magic, uint32_t *out, int cap)
{
    int n = 0;
    for (uint32_t i = 0; i + 20 < m->text_size; i += 4)
        if (ab_rd_u32(m->segment + i) == magic && n < cap)
            out[n++] = i;
    return n;
}

void ab_iop_link(ab_ctx *c, ab_iop_image *im)
{
    struct { char lib[9]; const uint8_t *seg; uint32_t base, at; } ex[4];
    int nex = 0;
    for (int i = 0; i < im->nmod; i++) {
        uint32_t t[8];
        int n = tables(&im->mod[i], EXPORT_MAGIC, t, 8);
        if (!n)
            continue;
        if (n != 1)
            ab_fail(c, "%s: %d export tables", im->mod[i].name, n);
        memset(ex[nex].lib, 0, 9);
        memcpy(ex[nex].lib, im->mod[i].segment + t[0] + 12, 8);
        ex[nex].seg = im->ram + im->mod[i].base;
        ex[nex].base = im->mod[i].base;
        ex[nex].at = t[0] + 20;
        for (uint32_t k = ex[nex].at; ab_rd_u32(ex[nex].seg + k); k += 4) {
            uint32_t e = ab_rd_u32(ex[nex].seg + k);
            if (e < ex[nex].base || e >= ex[nex].base + im->mod[i].text_size)
                ab_fail(c, "%s: export outside .text", ex[nex].lib);
        }
        nex++;
    }
    im->nunresolved = 0;
    for (int i = 0; i < im->nmod; i++) {
        const ab_irx *m = &im->mod[i];
        uint32_t t[32];
        int n = tables(m, IMPORT_MAGIC, t, 32);
        for (int k = 0; k < n; k++) {
            char lib[9] = {0};
            memcpy(lib, m->segment + t[k] + 12, 8);
            int e = -1;
            for (int x = 0; x < nex; x++)
                if (!strcmp(ex[x].lib, lib))
                    e = x;
            for (uint32_t s = t[k] + 20; ab_rd_u32(m->segment + s) || ab_rd_u32(m->segment + s + 4); s += 8) {
                uint32_t w1 = ab_rd_u32(m->segment + s + 4);
                if (ab_rd_u32(m->segment + s) != JR_RA || w1 >> 16 != 0x2400)
                    ab_fail(c, "%s: malformed %s stub", m->name, lib);
                if (e >= 0) {
                    uint32_t slot = w1 & 0xFFFF, entry = ab_rd_u32(ex[e].seg + ex[e].at + 4 * slot);
                    uint32_t j = 0x08000000u | (entry >> 2 & 0x3FFFFFF);
                    memcpy(im->ram + m->base + s, &j, 4);
                } else {
                    if (im->nunresolved == 256)
                        ab_fail(c, "too many unresolved imports");
                    im->unresolved[im->nunresolved++] = m->base + s;
                }
            }
        }
    }
}

/* ---- the interpreter ---- */

void ab_iop_cpu_init(ab_ctx *c, ab_iop_cpu *cpu, uint8_t *ram, const uint8_t *code, uint32_t stack)
{
    memset(cpu, 0, sizeof *cpu);
    cpu->c = c;
    cpu->ram = ram;
    cpu->code = code;
    cpu->stack = stack;
}

void ab_iop_hook_set(ab_iop_cpu *cpu, uint32_t pc, ab_iop_hook fn, void *ud)
{
    for (int i = 0; i < cpu->nhooks; i++)
        if (cpu->hooks[i].pc == pc) {
            cpu->hooks[i].fn = fn;
            cpu->hooks[i].ud = ud;
            return;
        }
    if (cpu->nhooks == 32)
        ab_fail(cpu->c, "IOP: too many hooks");
    cpu->hooks[cpu->nhooks].pc = pc;
    cpu->hooks[cpu->nhooks].fn = fn;
    cpu->hooks[cpu->nhooks++].ud = ud;
}

static int hook_index(const ab_iop_cpu *cpu, uint32_t pc)
{
    for (int i = 0; i < cpu->nhooks; i++)
        if (cpu->hooks[i].pc == pc && cpu->hooks[i].fn)
            return i;
    return -1;
}

static int is_mmio(const ab_iop_cpu *cpu, uint32_t a)
{
    return cpu->mmio && (a & 0x1FFFF800u) == cpu->mmio_base;
}

uint32_t ab_iop_load(ab_iop_cpu *cpu, uint32_t a, int n)
{
    if (is_mmio(cpu, a)) {
        uint32_t off = a & 0x7FF, v = 0;
        if (off + (uint32_t)n > 0x800)
            ab_fail(cpu->c, "IOP: MMIO read past the register page");
        for (int i = 0; i < n; i++)
            v |= (uint32_t)cpu->mmio[off + i] << (8 * i);
        return v;
    }
    a &= AB_IOP_RAM - 1;
    if (a + (uint32_t)n > AB_IOP_RAM)
        ab_fail(cpu->c, "IOP: read past RAM");
    uint32_t v = 0;
    for (int i = 0; i < n; i++) {
        if (cpu->live_in && !cpu->written[a + i])
            cpu->live_in[a + i] = 1;
        v |= (uint32_t)cpu->ram[a + i] << (8 * i);
    }
    return v;
}

void ab_iop_save(ab_iop_cpu *cpu, uint32_t a, uint32_t v, int n)
{
    if (is_mmio(cpu, a)) {
        uint32_t off = a & 0x7FF;
        if (off + (uint32_t)n > 0x800)
            ab_fail(cpu->c, "IOP: MMIO write past the register page");
        for (int i = 0; i < n; i++) {
            cpu->mmio[off + i] = (uint8_t)(v >> (8 * i));
            cpu->mmio_written[off + i] = 1;
        }
        return;
    }
    a &= AB_IOP_RAM - 1;
    if (a + (uint32_t)n > AB_IOP_RAM)
        ab_fail(cpu->c, "IOP: write past RAM");
    for (int i = 0; i < n; i++) {
        if (cpu->written)
            cpu->written[a + i] = 1;
        cpu->ram[a + i] = (uint8_t)(v >> (8 * i));
    }
}

static uint32_t fetch(ab_iop_cpu *cpu, uint32_t pc)
{
    pc &= AB_IOP_RAM - 1;
    if (pc + 4 > AB_IOP_RAM)
        ab_fail(cpu->c, "IOP: fetch past RAM");
    if (cpu->fetched)
        memset(cpu->fetched + pc, 1, 4);
    return ab_rd_u32(cpu->code + pc);
}

/* the registers an instruction reads (reads_of) as a bit mask */
static uint32_t reads_of(uint32_t w)
{
    uint32_t op = w >> 26, rs = 1u << (w >> 21 & 31), rt = 1u << (w >> 16 & 31), fn = w & 63;
    if (!w)
        return 0;
    if (op == 0) {
        if (fn == 0 || fn == 2 || fn == 3)
            return rt;
        if (fn == 8 || fn == 9)
            return rs;
        if (fn == 16 || fn == 18)
            return 0;
        return rs | rt;
    }
    if (op == 2 || op == 3 || op == 15)
        return 0;
    if (op == 4 || op == 5 || op == 20 || op == 21 || op >= 40)
        return rs | rt;
    return rs;
}

static int is_load(uint32_t op) { return op == 32 || op == 33 || op == 35 || op == 36 || op == 37; }

static void step(ab_iop_cpu *cpu, uint32_t w)
{
    uint32_t *r = cpu->r;
    uint32_t op = w >> 26, rs = w >> 21 & 31, rt = w >> 16 & 31, rd = w >> 11 & 31, sa = w >> 6 & 31, fn = w & 63;
    int32_t imm = sx16(w);
    uint32_t a = r[rs], b = r[rt], ea = a + (uint32_t)imm;
    if (op == 0) {
        switch (fn) {
        case 0: r[rd] = b << sa; break;
        case 2: r[rd] = b >> sa; break;
        case 3: r[rd] = (uint32_t)((int32_t)b >> sa); break;
        case 4: r[rd] = b << (a & 31); break;
        case 6: r[rd] = b >> (a & 31); break;
        case 7: r[rd] = (uint32_t)((int32_t)b >> (a & 31)); break;
        case 13: ab_fail(cpu->c, "IOP: break %#x", w >> 6 & 0xFFFFF);
        case 16: r[rd] = cpu->hi; break;
        case 18: r[rd] = cpu->lo; break;
        case 24: case 25: {
            uint64_t p = fn == 24 ? (uint64_t)((int64_t)(int32_t)a * (int32_t)b) : (uint64_t)a * b;
            cpu->lo = (uint32_t)p;
            cpu->hi = (uint32_t)(p >> 32);
            break;
        }
        case 26:
            if (b != 0 && !(a == 0x80000000u && b == 0xFFFFFFFFu)) {
                int32_t n = (int32_t)a, d = (int32_t)b;
                cpu->lo = (uint32_t)(n / d);       /* C truncates toward zero, as the oracle */
                cpu->hi = (uint32_t)(n % d);
            }
            break;
        case 27:
            if (b) {
                cpu->lo = a / b;
                cpu->hi = a % b;
            }
            break;
        case 32: case 33: r[rd] = a + b; break;
        case 34: case 35: r[rd] = a - b; break;
        case 36: r[rd] = a & b; break;
        case 37: r[rd] = a | b; break;
        case 38: r[rd] = a ^ b; break;
        case 39: r[rd] = ~(a | b); break;
        case 42: r[rd] = (int32_t)a < (int32_t)b; break;
        case 43: r[rd] = a < b; break;
        default: ab_fail(cpu->c, "IOP: SPECIAL function %u (%#x)", fn, w);
        }
    } else {
        switch (op) {
        case 8: case 9: r[rt] = a + (uint32_t)imm; break;
        case 10: r[rt] = (int32_t)a < imm; break;
        case 11: r[rt] = a < (uint32_t)imm; break;
        case 12: r[rt] = a & (w & 0xFFFF); break;
        case 13: r[rt] = a | (w & 0xFFFF); break;
        case 14: r[rt] = a ^ (w & 0xFFFF); break;
        case 15: r[rt] = (w & 0xFFFF) << 16; break;
        case 32: r[rt] = (uint32_t)(int8_t)ab_iop_load(cpu, ea, 1); break;
        case 33: r[rt] = (uint32_t)(int16_t)ab_iop_load(cpu, ea, 2); break;
        case 35: r[rt] = ab_iop_load(cpu, ea, 4); break;
        case 36: r[rt] = ab_iop_load(cpu, ea, 1); break;
        case 37: r[rt] = ab_iop_load(cpu, ea, 2); break;
        case 40: ab_iop_save(cpu, ea, b & 0xFF, 1); break;
        case 41: ab_iop_save(cpu, ea, b & 0xFFFF, 2); break;
        case 43: ab_iop_save(cpu, ea, b, 4); break;
        default: ab_fail(cpu->c, "IOP: opcode %u (%#x)", op, w);
        }
    }
    r[0] = 0;
}

uint32_t ab_iop_call(ab_iop_cpu *cpu, uint32_t entry, const uint32_t *args, int nargs)
{
    uint32_t *r = cpu->r;
    memset(r, 0, sizeof cpu->r);
    r[29] = cpu->stack;
    r[31] = AB_IOP_RETURN;
    for (int i = 0; i < nargs; i++)
        r[4 + i] = args[i];
    uint32_t pc = entry;
    long steps = 0;
    while (pc != AB_IOP_RETURN) {
        if (++steps > 2000000)
            ab_fail(cpu->c, "IOP: %#x did not return", entry);
        int h = hook_index(cpu, pc);
        if (h >= 0) {
            cpu->hooks[h].fn(cpu, cpu->hooks[h].ud);
            pc = r[31];
            continue;
        }
        uint32_t w = fetch(cpu, pc), op = w >> 26, rs = w >> 21 & 31, rt = w >> 16 & 31;
        int32_t imm = sx16(w);
        if (op == 2 || op == 3 || (op == 0 && ((w & 63) == 8 || (w & 63) == 9))) {
            uint32_t dest;
            int link;
            if (op == 2 || op == 3) {
                dest = (pc & 0xF0000000u) | (w & 0x3FFFFFF) << 2;
                link = op == 3;
            } else {
                dest = r[rs];
                link = (w & 63) == 9;
            }
            if (link)
                r[op == 3 ? 31 : (w >> 11 & 31)] = pc + 8;
            r[0] = 0;
            step(cpu, fetch(cpu, pc + 4));
            int hd = hook_index(cpu, dest);
            if (hd >= 0) {
                cpu->hooks[hd].fn(cpu, cpu->hooks[hd].ud);
                pc = link ? pc + 8 : r[31];
            } else {
                pc = dest;
            }
            continue;
        }
        int taken = -1, likely = 0;
        if (op == 4 || op == 5 || op == 20 || op == 21) {
            taken = (r[rs] == r[rt]) == (op == 4 || op == 20);
            likely = op >= 20;
        } else if (op == 6 || op == 7 || op == 22 || op == 23) {
            int32_t v = (int32_t)r[rs];
            taken = (op == 6 || op == 22) ? v <= 0 : v > 0;
            likely = op >= 22;
        } else if (op == 1) {
            if (rt > 3)
                ab_fail(cpu->c, "IOP: REGIMM %#x", w);
            int32_t v = (int32_t)r[rs];
            taken = (rt == 0 || rt == 2) ? v < 0 : v >= 0;
            likely = rt >= 2;
        }
        if (taken < 0) {
            step(cpu, w);
            if (is_load(op) && rt && (reads_of(fetch(cpu, pc + 4)) >> rt & 1))
                ab_fail(cpu->c, "IOP: load delay hazard at %#x", pc);
            pc += 4;
            continue;
        }
        if (taken) {
            step(cpu, fetch(cpu, pc + 4));
            pc = pc + 4 + (uint32_t)(imm * 4);
        } else if (likely) {
            pc += 8;
        } else {
            step(cpu, fetch(cpu, pc + 4));
            pc += 8;
        }
    }
    return r[2];
}
