/* gs_gpu_replay - the GPU GS model's demo and proof (docs/GS_GPU_DESIGN.md
 * section 18). Replays frame streams dumped by EM_GS_STREAM_DIR
 * (em_gs_world.c; disc-derived, under build/ only): each frame is parsed
 * and drawn by the CPU model (which must give the memory the live game
 * had), then packed and drawn by the Metal tile kernel from the same
 * memory, and the two 4 MiB local memories are compared byte for byte.
 *
 *   build/gs_gpu_replay [--bisect] [--loops N] [--threads N] <metallib> <frame.gsstream>...
 * (--threads: the pack's fill threads, em_gs_gpu_pack.h; the same bytes for every count)
 *
 * Exit 0 when every frame is identical. Headless (no window). */
#import <Foundation/Foundation.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include "gs/gpu/em_gs_gpu.h"

typedef struct {
    char magic[8];
    uint32_t version, gs_bytes, env_bytes, clear_bytes, height, list, workers, op_bytes;
    uint64_t seq, op_count, gif_bytes, frame, pixels, prims;
    double ns, cpu_sum_ns, cpu_max_ns, parse_ns;
} Head;

static double wall_ns(void) { return (double)clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
static double cpu_ns(void) { return (double)clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID); }

static long first_diff(const uint8_t *a, const uint8_t *b)
{
    for (size_t i = 0; i < EM_GS_MEM_BYTES; i += 4)
        if (memcmp(a + i, b + i, 4) != 0) return (long)(i / 4);
    return -1;
}
static uint32_t diff_words(const uint8_t *a, const uint8_t *b)
{
    uint32_t n = 0;
    for (size_t i = 0; i < EM_GS_MEM_BYTES; i += 4) n += memcmp(a + i, b + i, 4) != 0;
    return n;
}

static void parser_from(EmGs *gs, const uint8_t *blob, uint8_t *mem, EmGsList *l)
{
    memcpy(gs, blob, sizeof *gs);
    gs->mem = mem;
    gs->pend = NULL; gs->pend_n = gs->pend_cap = 0;
    gs->setup_cache = NULL; gs->setup_valid = 0;
    gs->swz = NULL; gs->tc = NULL; gs->spec_log = NULL; gs->spec_log_cap = 0; gs->tee = NULL;
    gs->draw_hook = NULL; gs->draw_hook_ctx = NULL;
    gs->tc_off = 1;
    gs->list = l;
}

int main(int argc, char **argv)
{
    int bisect = 0, loops = 5, a = 1, threads = 1;
    unsigned long long tri[3] = {0, 0, 0};
    for (; a < argc && argv[a][0] == '-'; a++) {
        if (!strcmp(argv[a], "--bisect")) bisect = 1;
        else if (!strcmp(argv[a], "--loops") && a + 1 < argc) loops = atoi(argv[++a]);
        else if (!strcmp(argv[a], "--threads") && a + 1 < argc) threads = atoi(argv[++a]);
    }
    if (argc - a < 2) {
        fprintf(stderr, "usage: gs_gpu_replay [--bisect] [--loops N] [--threads N] <metallib> <frame.gsstream>...\n");
        return 2;
    }
    if (sizeof(GPrim) % 8 || sizeof(GRow) != 56 || sizeof(GState) % 8 || sizeof(GDisp) != 24) {
        fprintf(stderr, "record layout\n");
        return 2;
    }
    char err[256] = "";
    EmGsGpu *gpu = em_gs_gpu_create(argv[a], err, sizeof err);
    if (!gpu) { fprintf(stderr, "gs_gpu_replay: %s\n", err); return 2; }
    uint8_t *mem_parse = malloc(EM_GS_MEM_BYTES), *mem_cpu = malloc(EM_GS_MEM_BYTES);
    EmGsGpuPack pk;
    memset(&pk, 0, sizeof pk);
    pk.threads = (uint32_t)(threads > 0 ? threads : 1);
    pk.end_span = UINT32_MAX;
    EmGsList *l = em_gs_list_create();
    EmGs ref;                               /* the CPU model drawing whole frames (its decoded texture cache kept) */
    em_gs_init(&ref, mem_cpu);
    int bad = 0, frames = 0;
    double sum[8] = {0};
    printf("%-22s %6s %5s %5s | %7s %7s %7s | %6s %6s %6s %6s %6s | %s\n", "frame", "prims", "spans", "disp",
           "liveCPU", "cpuDraw", "parse", "pack", "upload", "encode", "gpuBsy", "wall", "result");
    for (++a; a < argc; a++) {
        @autoreleasepool {
            NSData *file = [NSData dataWithContentsOfFile:@(argv[a])];
            const uint8_t *p = file.bytes;
            Head h;
            if (file.length < sizeof h) { fprintf(stderr, "%s: short\n", argv[a]); bad++; continue; }
            memcpy(&h, p, sizeof h);
            if (memcmp(h.magic, "EMGSSTRM", 8) || h.version != 1 || h.gs_bytes != sizeof(EmGs) ||
                h.op_bytes != sizeof(EmGsGpuOp)) {
                fprintf(stderr, "%s: not a frame stream of this build\n", argv[a]); bad++; continue;
            }
            const uint8_t *blob = p + sizeof h, *env = blob + h.gs_bytes, *clear = env + h.env_bytes;
            const uint8_t *opb = clear + h.clear_bytes, *gif = opb + h.op_count * sizeof(EmGsGpuOp);
            const uint8_t *before = gif + h.gif_bytes, *after = before + EM_GS_MEM_BYTES;
            if ((size_t)(after + EM_GS_MEM_BYTES - p) != file.length) { fprintf(stderr, "%s: size\n", argv[a]); bad++; continue; }
            EmGsGpuOp *ops = malloc((size_t)h.op_count * sizeof *ops + 1);
            memcpy(ops, opb, (size_t)h.op_count * sizeof *ops);
            const char *name = strrchr(argv[a], '/') ? strrchr(argv[a], '/') - 8 : argv[a];
            if (name < argv[a]) name = argv[a];
            /* parse */
            memcpy(mem_parse, before, EM_GS_MEM_BYTES);
            em_gs_list_clear(l);
            EmGs parser;
            parser_from(&parser, blob, mem_parse, l);
            double c0 = cpu_ns();
            const int pf = em_gs_gpu_replay_parse(&parser, env, h.env_bytes, clear, h.clear_bytes, ops, h.op_count, gif);
            const double parse = cpu_ns() - c0;
            parser.list = NULL;
            const uint32_t ns = em_gs_list_spans(l);
            if (pf < 0 || parser.refused_prims) { printf("%-22s parse failed (%s)\n", name, parser.reason); bad++; free(ops); continue; }
            /* the CPU model: the best of `loops` draws (the first decodes the textures) */
            double cpu_draw = 1e30;
            for (int r = 0; r < loops + 1; r++) {
                memcpy(mem_cpu, before, EM_GS_MEM_BYTES);
                em_gs_memory_written(&ref, 0, 16384);
                if (r) {   /* (decode again outside the timed draw) */
                    em_gs_list_draw(&ref, l, 0, ns, NULL, NULL);
                    memcpy(mem_cpu, before, EM_GS_MEM_BYTES);
                }
                c0 = cpu_ns();
                em_gs_list_draw(&ref, l, 0, ns, NULL, NULL);
                const double d = cpu_ns() - c0;
                if (d < cpu_draw) cpu_draw = d;
            }
            const int live_ok = memcmp(mem_cpu, after, EM_GS_MEM_BYTES) == 0;
            /* the GPU model */
            EmGs cpu;
            em_gs_init(&cpu, em_gs_gpu_memory(gpu));
            cpu.tc_off = 1;
            EmGsGpuTimes t, best;
            double pack = 1e30, wall = 1e30, pcpu = 1e30;
            memset(&best, 0, sizeof best);
            int rc = 0;
            for (int r = 0; r < loops + 1 && rc == 0; r++) {
                memcpy(em_gs_gpu_memory(gpu), before, EM_GS_MEM_BYTES);
                cpu.list_clut = 0;
                const double w0 = wall_ns(), p0 = cpu_ns();
                rc = em_gs_gpu_pack(&pk, l);
                const double w1 = wall_ns();
                if (rc == 0) rc = em_gs_gpu_draw(gpu, &pk, l, &cpu, UINT32_MAX, UINT32_MAX, &t);
                const double w2 = wall_ns(), p1 = cpu_ns();
                if (w2 - w0 < wall) { wall = w2 - w0; best = t; pack = w1 - w0; pcpu = p1 - p0; }
            }
            if (rc < 0) { printf("%-22s GPU draw failed\n", name); bad++; em_gs_release(&cpu); free(ops); continue; }
            const long fd = first_diff(em_gs_gpu_memory(gpu), mem_cpu);
            char res[256];
            if (fd < 0) snprintf(res, sizeof res, "identical%s", live_ok ? "" : " (CPU replay != live)");
            else snprintf(res, sizeof res, "DIFFERENT: %u words, first word 0x%lx (block %ld) gpu %08x cpu %08x%s",
                          diff_words(em_gs_gpu_memory(gpu), mem_cpu), fd, fd / 64,
                          *(uint32_t *)(em_gs_gpu_memory(gpu) + fd * 4), *(uint32_t *)(mem_cpu + fd * 4),
                          live_ok ? "" : " (CPU replay != live)");
            if (fd >= 0 || !live_ok) bad++;
            printf("%-22s %6u %5u %5u | %7.2f %7.2f %7.2f | %6.2f %6.2f %6.2f %6.2f %6.2f | %s", name, pk.nprims, ns,
                   pk.dispatches, h.cpu_sum_ns / 1e6, cpu_draw / 1e6, parse / 1e6, pack / 1e6, best.upload_ns / 1e6,
                   best.encode_ns / 1e6, best.gpu_ns / 1e6, wall / 1e6, res);
            printf(" [tile entries %u in %u tiles]", pk.ntile_list, pk.ntile_off - pk.dispatches);
            printf(" [fill %.2f ms; stq %.2f MiB; triangles untextured %u affine %u stepped %u]", pk.fill_ns / 1e6,
                   (double)pk.nstq * 4.0 / 1048576.0, pk.tri_mode[0], pk.tri_mode[1], pk.tri_mode[2]);
            tri[0] += pk.tri_mode[0]; tri[1] += pk.tri_mode[1]; tri[2] += pk.tri_mode[2];
            printf(" [cpu-spans %u/%u prims %u: kind %u frame %u z %u tex %u alias %u feedback %u stq %u; cmdbufs %u; "
                   "host-cpu %.2f ms; buffers %.2f MiB]\n", pk.cpu_spans, pk.cpu_spans + pk.gpu_spans, pk.cpu_prims,
                   pk.why[0], pk.why[1], pk.why[2], pk.why[3], pk.why[4], pk.why[5], pk.why[6], best.command_buffers,
                   pcpu / 1e6, (double)best.buffer_bytes / 1048576.0);
            frames++;
            sum[0] += h.cpu_sum_ns; sum[1] += cpu_draw; sum[2] += parse; sum[3] += pack; sum[4] += best.gpu_ns;
            sum[5] += wall; sum[6] += pcpu; sum[7] += best.cpu_steps_ns;
            if (fd >= 0 && bisect) {
                /* the first step, then the first primitive, whose draw differs */
                uint32_t lo = 0, hi = pk.nsteps;         /* steps [0, lo) equal; [0, hi) differ */
                while (hi - lo > 1) {
                    const uint32_t mid = (lo + hi) / 2;
                    memcpy(em_gs_gpu_memory(gpu), before, EM_GS_MEM_BYTES);
                    memcpy(mem_cpu, before, EM_GS_MEM_BYTES);
                    cpu.list_clut = 0; ref.list_clut = 0;
                    em_gs_memory_written(&ref, 0, 16384);
                    em_gs_gpu_draw(gpu, &pk, l, &cpu, mid, UINT32_MAX, &t);
                    em_gs_gpu_cpu_draw(&ref, l, 0, pk.steps[mid - 1].s1, UINT32_MAX);
                    if (first_diff(em_gs_gpu_memory(gpu), mem_cpu) < 0) lo = mid; else hi = mid;
                }
                const EmGsGpuStep *st = &pk.steps[hi - 1];
                printf("    bisect: step %u (%s, spans %u..%u, prims %u..%u)\n", hi - 1, st->gpu ? "GPU" : "CPU", st->s0,
                       st->s1, st->p0, st->p1);
                if (st->gpu) {
                    uint32_t pl = st->p0, ph = st->p1;   /* prims below pl equal; below ph differ */
                    while (ph - pl > 1) {
                        const uint32_t mid = (pl + ph) / 2;
                        memcpy(em_gs_gpu_memory(gpu), before, EM_GS_MEM_BYTES);
                        memcpy(mem_cpu, before, EM_GS_MEM_BYTES);
                        cpu.list_clut = 0; ref.list_clut = 0;
                        em_gs_memory_written(&ref, 0, 16384);
                        em_gs_gpu_draw(gpu, &pk, l, &cpu, hi, mid, &t);
                        em_gs_gpu_cpu_draw(&ref, l, 0, st->s1, pk.src[mid]);
                        if (first_diff(em_gs_gpu_memory(gpu), mem_cpu) < 0) pl = mid; else ph = mid;
                    }
                    const GPrim *g = &pk.prims[ph - 1];
                    const GState *s = &pk.states[g->state];
                    memcpy(em_gs_gpu_memory(gpu), before, EM_GS_MEM_BYTES);
                    memcpy(mem_cpu, before, EM_GS_MEM_BYTES);
                    cpu.list_clut = 0; ref.list_clut = 0;
                    em_gs_memory_written(&ref, 0, 16384);
                    em_gs_gpu_draw(gpu, &pk, l, &cpu, hi, ph, &t);
                    em_gs_gpu_cpu_draw(&ref, l, 0, st->s1, pk.src[ph - 1] + 1);
                    const long w = first_diff(em_gs_gpu_memory(gpu), mem_cpu);
                    printf("    bisect: packed primitive %u (list %u): kind %u box %d..%d x %d..%d flags 0x%x tests 0x%x "
                           "tpsm 0x%x cpsm 0x%x tw %u th %u fbp 0x%x fbw %u zbp 0x%x; %u words differ, first 0x%lx "
                           "gpu %08x cpu %08x\n", ph - 1, pk.src[ph - 1], g->kind, g->x0, g->x1, g->y0, g->y1, s->flags,
                           s->tests, s->tpsm, s->cpsm, s->tw, s->th, s->fbp, s->fbw, s->zbp,
                           diff_words(em_gs_gpu_memory(gpu), mem_cpu), w,
                           w >= 0 ? *(uint32_t *)(em_gs_gpu_memory(gpu) + w * 4) : 0u,
                           w >= 0 ? *(uint32_t *)(mem_cpu + w * 4) : 0u);
                }
            }
            em_gs_release(&cpu);
            free(ops);
        }
    }
    if (frames) {
        struct rusage ru;
        getrusage(RUSAGE_SELF, &ru);
        printf("\n%d frames, mean ms a frame: live CPU model (all workers) %.2f | replay CPU model draw (1 thread) %.2f, "
               "parse %.2f | GPU path: pack %.2f, GPU busy %.2f, wall %.2f, host CPU (pack + encode + driver + CPU spans) "
               "%.2f, of it CPU spans %.2f\npeak resident %.1f MiB\n", frames, sum[0] / frames / 1e6,
               sum[1] / frames / 1e6, sum[2] / frames / 1e6, sum[3] / frames / 1e6, sum[4] / frames / 1e6,
               sum[5] / frames / 1e6, sum[6] / frames / 1e6, sum[7] / frames / 1e6, (double)ru.ru_maxrss / 1048576.0);
    }
    printf("triangles on the kernel: untextured %llu, affine rule %llu, stepped S, T, Q %llu\n", tri[0], tri[1], tri[2]);
    printf("%s: %d of %d frames not identical\n", bad ? "FAIL" : "PASS", bad, frames + (bad > frames ? bad - frames : 0));
    em_gs_release(&ref);
    em_gs_list_destroy(l);
    em_gs_gpu_pack_free(&pk);
    em_gs_gpu_destroy(gpu);
    return bad ? 1 : 0;
}
