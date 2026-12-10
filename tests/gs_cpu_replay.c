/* gs_cpu_replay - dumped frames through the CPU GS model's scalar loops and
 * its four-pixel blocks (em_gs_raster.c section 9c, docs/PERFORMANCE.md L1 /
 * P25). Replays frame streams dumped by EM_GS_STREAM_DIR (em_gs_world.c;
 * disc-derived, under build/ only): each frame is parsed, then drawn from
 * the same memory image three ways (every primitive through the generic
 * path; the loops a pixel at a time; the loops four pixels at a time), and
 * each result must equal the memory the live game had after the frame,
 * byte for byte. It prints each form's CPU time for the draw (the best of
 * `loops` runs) and the ns per drawn pixel.
 *
 *   build/gs_cpu_replay [--loops N] <frame.gsstream>...
 *
 * Exit 0 when every frame is identical in every form. */
/* (the model as em_gs_gpu_pack.c compiles it into itself: one copy linked) */
#include "gs/gpu/em_gs_gpu_model.h"
#include "gs/em_gs_simd.h"
#include "gs/gpu/em_gs_gpu_pack.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    char magic[8];
    uint32_t version, gs_bytes, env_bytes, clear_bytes, height, list, workers, op_bytes;
    uint64_t seq, op_count, gif_bytes, frame, pixels, prims;
    double ns, cpu_sum_ns, cpu_max_ns, parse_ns;
} Head;

#ifdef EM_GS_CLASS_TIMING
extern uint64_t em_gs_class_ns[19], em_gs_class_px[19], em_gs_class_n[19];
static uint64_t class_sum[3][3][19];
#endif

static double cpu_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

int main(int argc, char **argv)
{
    int loops = 3, a = 1;
    if (a + 1 < argc && !strcmp(argv[a], "--loops")) { loops = atoi(argv[a + 1]); a += 2; }
    if (a >= argc) {
        fprintf(stderr, "usage: gs_cpu_replay [--loops N] <frame.gsstream>...\n");
        return 2;
    }
    static const int forms[3] = {EM_GS_SPEC_OFF_LOOPS, EM_GS_SPEC_OFF_BLOCKS, 0};
    /* EM_REPLAY_FORMS: the forms drawn, a set of bits (1 generic, 2 loops, 4 blocks; all by default) */
    const char *fe = getenv("EM_REPLAY_FORMS");
    const int form_set = fe && atoi(fe) > 0 ? atoi(fe) & 7 : 7;
    uint8_t *mem_parse = malloc(EM_GS_MEM_BYTES), *mem = malloc(EM_GS_MEM_BYTES);
    EmGsList *l = em_gs_list_create();
    EmGs ref;
    em_gs_init(&ref, mem);
    int bad = 0, frames = 0;
    double sum[3] = {0, 0, 0};
    uint64_t pixels = 0, block_pixels = 0, zfails = 0;
    for (; a < argc; a++) {
        FILE *f = fopen(argv[a], "rb");
        if (!f) { fprintf(stderr, "%s: cannot open\n", argv[a]); bad++; continue; }
        fseek(f, 0, SEEK_END);
        const long len = ftell(f);
        fseek(f, 0, SEEK_SET);
        uint8_t *p = malloc((size_t)len + 1);
        const size_t got = fread(p, 1, (size_t)len, f);
        fclose(f);
        Head h;
        if (got != (size_t)len || (size_t)len < sizeof h) { fprintf(stderr, "%s: short\n", argv[a]); bad++; free(p); continue; }
        memcpy(&h, p, sizeof h);
        if (memcmp(h.magic, "EMGSSTRM", 8) || h.version != 1 || h.gs_bytes != sizeof(EmGs) || h.op_bytes != sizeof(EmGsGpuOp)) {
            fprintf(stderr, "%s: not a frame stream of this build\n", argv[a]);
            bad++; free(p); continue;
        }
        const uint8_t *blob = p + sizeof h, *env = blob + h.gs_bytes, *clear = env + h.env_bytes;
        const uint8_t *opb = clear + h.clear_bytes, *gif = opb + h.op_count * sizeof(EmGsGpuOp);
        const uint8_t *before = gif + h.gif_bytes, *after = before + EM_GS_MEM_BYTES;
        if ((size_t)(after + EM_GS_MEM_BYTES - p) != (size_t)len) { fprintf(stderr, "%s: size\n", argv[a]); bad++; free(p); continue; }
        EmGsGpuOp *ops = malloc((size_t)h.op_count * sizeof *ops + 1);
        memcpy(ops, opb, (size_t)h.op_count * sizeof *ops);
        memcpy(mem_parse, before, EM_GS_MEM_BYTES);
        em_gs_list_clear(l);
        EmGs parser;
        memcpy(&parser, blob, sizeof parser);
        parser.mem = mem_parse;
        parser.pend = NULL; parser.pend_n = parser.pend_cap = 0;
        parser.setup_cache = NULL; parser.setup_valid = 0;
        parser.swz = NULL; parser.tc = NULL; parser.spec_log = NULL; parser.spec_log_cap = 0; parser.tee = NULL;
        parser.draw_hook = NULL; parser.draw_hook_ctx = NULL;
        parser.tc_off = 1;
        parser.list = l;
        const int pf = em_gs_gpu_replay_parse(&parser, env, h.env_bytes, clear, h.clear_bytes, ops, h.op_count, gif);
        parser.list = NULL;
        const uint32_t ns = em_gs_list_spans(l);
        if (pf < 0 || parser.refused_prims) {
            printf("%s: parse failed (%s)\n", argv[a], parser.reason);
            bad++; free(ops); free(p); continue;
        }
        double best[3] = {1e30, 1e30, 1e30};
        int ok[3] = {1, 1, 1};
        uint64_t px = 0;
        for (int r = 0; r < loops; r++)
            for (int m = 0; m < 3; m++) {
                if (!(form_set >> m & 1)) { best[m] = 0; continue; }
                ref.spec_off = forms[m];
                /* (the textures decoded outside the timed draw) */
                memcpy(mem, before, EM_GS_MEM_BYTES);
                em_gs_memory_written(&ref, 0, 16384);
                em_gs_list_draw(&ref, l, 0, ns, NULL, NULL);
                memcpy(mem, before, EM_GS_MEM_BYTES);
                const uint64_t d0 = ref.drawn_pixels, b0 = em_gs_block_pixels(), z0 = ref.pix.zfail;
#ifdef EM_GS_CLASS_TIMING
                memset(em_gs_class_ns, 0, sizeof em_gs_class_ns);
                memset(em_gs_class_px, 0, sizeof em_gs_class_px);
                memset(em_gs_class_n, 0, sizeof em_gs_class_n);
#endif
                const double c0 = cpu_ns();
                em_gs_list_draw(&ref, l, 0, ns, NULL, NULL);
                const double dt = cpu_ns() - c0;
#ifdef EM_GS_CLASS_TIMING
                if (r == loops - 1)
                    for (int q = 0; q < 19; q++) {
                        class_sum[m][0][q] += em_gs_class_ns[q];
                        class_sum[m][1][q] += em_gs_class_px[q];
                        class_sum[m][2][q] += em_gs_class_n[q];
                    }
#endif
                if (dt < best[m]) best[m] = dt;
                px = ref.drawn_pixels - d0;
                if (m == 2 && r == 0) {
                    block_pixels += em_gs_block_pixels() - b0;
                    zfails += ref.pix.zfail - z0;
                }
                if (memcmp(mem, after, EM_GS_MEM_BYTES) != 0) ok[m] = 0;
            }
        const char *name = strrchr(argv[a], '/') ? strrchr(argv[a], '/') + 1 : argv[a];
        printf("%-18s pixels %8llu | generic %6.2f ms, loops %6.2f, blocks %6.2f | %s\n", name, (unsigned long long)px,
               best[0] / 1e6, best[1] / 1e6, best[2] / 1e6,
               ok[0] && ok[1] && ok[2] ? "identical" : !ok[0] ? "DIFFERENT (generic path != live)"
               : !ok[1] ? "DIFFERENT (loops != live)" : "DIFFERENT (blocks != live)");
        if (!(ok[0] && ok[1] && ok[2])) bad++;
        frames++;
        pixels += px;
        for (int m = 0; m < 3; m++) sum[m] += best[m];
        free(ops);
        free(p);
    }
    em_gs_release(&ref);
    em_gs_list_destroy(l);
    free(mem_parse);
    free(mem);
    if (frames && pixels)
        printf("%d frames, %llu pixels (%llu in blocks; %llu more failed the Z test): generic %.2f ms a frame (%.2f ns a pixel), loops %.2f (%.2f), "
               "blocks %.2f (%.2f); %d different%s\n", frames, (unsigned long long)pixels, (unsigned long long)block_pixels,
               (unsigned long long)zfails,
               sum[0] / 1e6 / frames, sum[0] / (double)pixels, sum[1] / 1e6 / frames, sum[1] / (double)pixels,
               sum[2] / 1e6 / frames, sum[2] / (double)pixels, bad, EM_GS_SIMD ? "" : " (no vector layer on this host)");
#ifdef EM_GS_CLASS_TIMING
    /* per loop (the last run of each frame): the loops a pixel at a time against four */
    static const char *const kind[3] = {"sprite", "textured tri", "untextured tri"}, *const zm[3] = {"Z off", "GEQUAL", "GREATER"};
    printf("%-36s %9s %11s | %8s %8s | %8s %8s\n", "loop", "prims", "pixels", "loops ms", "ns/px", "blocks ms", "ns/px");
    for (int q = 0; q < 19; q++) {
        if (!class_sum[1][2][q]) continue;
        char nm[64];
        if (q) snprintf(nm, sizeof nm, "%s, %s%s", kind[(q - 1) / 6], zm[((q - 1) % 6) / 2], (q - 1) % 2 ? ", blend" : "");
        else snprintf(nm, sizeof nm, "generic path");
        const double px = (double)class_sum[1][1][q];
        printf("%-36s %9llu %11llu | %8.2f %8.2f | %8.2f %8.2f\n", nm, (unsigned long long)class_sum[1][2][q],
               (unsigned long long)class_sum[1][1][q], (double)class_sum[1][0][q] / 1e6 / frames,
               px ? (double)class_sum[1][0][q] / px : 0.0, (double)class_sum[2][0][q] / 1e6 / frames,
               px ? (double)class_sum[2][0][q] / px : 0.0);
    }
#endif
    return bad ? 1 : 0;
}
