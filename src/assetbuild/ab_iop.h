/* ab_iop.h - IOP modules from the disc and a bounded IOP interpreter (the port's
 * tools/iop_disc_image.py Irx / Image / sound_image and tools/test_iop_stream_reference.py Cpu in its
 * IOP form). IRX layout: an ELF of type 0xFF80 with one loadable segment at 0, relocated by its REL
 * sections (MIPS R_MIPS_32 / 26 / HI16 / LO16), imports and exports as 0x41E00000 / 0x41C00000
 * tables in .text. */
#ifndef AB_IOP_H
#define AB_IOP_H
#include "ab.h"

#define AB_IOP_RAM 0x200000u
#define AB_IOP_RETURN 0x0BADF00Cu

typedef struct {
    const char *name;
    ab_view raw;
    const uint8_t *segment;
    uint32_t filesz, memsz, text_size;
    uint32_t text_off, text_len;        /* the .text section in the file */
    uint32_t rodata_end;
    uint32_t base;
} ab_irx;

typedef struct {
    uint8_t *ram;                       /* AB_IOP_RAM */
    ab_irx mod[4];
    int nmod;
    uint32_t unresolved[256];           /* stub addresses of imports no loaded module exports */
    int nunresolved;
} ab_iop_image;

void ab_irx_parse(ab_ctx *c, ab_irx *m, ab_view raw, const char *name);
void ab_iop_image_init(ab_ctx *c, ab_iop_image *im);
void ab_iop_load_module(ab_ctx *c, ab_iop_image *im, const ab_irx *m, uint32_t base);
void ab_iop_link(ab_ctx *c, ab_iop_image *im);

typedef struct ab_iop_cpu ab_iop_cpu;
typedef void (*ab_iop_hook)(ab_iop_cpu *cpu, void *ud);
struct ab_iop_cpu {
    ab_ctx *c;
    uint8_t *ram;                       /* the run's private copy */
    const uint8_t *code;                /* instruction words are fetched from here */
    uint32_t r[32], hi, lo, stack;
    struct { uint32_t pc; ab_iop_hook fn; void *ud; } hooks[32];
    int nhooks;
    /* MMIO: when set, addresses with (a & 0x1FFFF800) == mmio_base are this 0x800-byte page */
    uint32_t mmio_base;
    uint8_t *mmio, *mmio_written;
    /* footprint: the RAM bytes a run fetches or reads before writing them */
    uint8_t *fetched, *live_in, *written;
};

void ab_iop_cpu_init(ab_ctx *c, ab_iop_cpu *cpu, uint8_t *ram, const uint8_t *code, uint32_t stack);
void ab_iop_hook_set(ab_iop_cpu *cpu, uint32_t pc, ab_iop_hook fn, void *ud);
uint32_t ab_iop_call(ab_iop_cpu *cpu, uint32_t entry, const uint32_t *args, int nargs);
uint32_t ab_iop_load(ab_iop_cpu *cpu, uint32_t a, int n);
void ab_iop_save(ab_iop_cpu *cpu, uint32_t a, uint32_t v, int n);

#endif
