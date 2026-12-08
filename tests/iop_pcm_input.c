/* The movie sound's whole path in the port against the ORIGINAL's core 1 input on the fork
 * (tools/test_iop_pcm_input_reference.py; docs/IOP_STREAM.md "The PCM input path").
 *
 * Runs the IOP backend (em_iop_stream: the driver's PCM input commands 0x46..0x4F, its channel-1
 * callback 0x580 and record mixer 0x3030, the Auto DMA's double buffer) and the EE side's
 * translated movie functions (em_stream_lanes_original: 00206210, 00206520, 00206320, the feed
 * 002065D0 with its SIF DMA 00206970 and the demultiplexer callback's bookkeeping 002063B0 /
 * 00206470) over a script of the capture's events, each at its tap sample:
 *   kind 0 a driver tick (0x328, 0x20C8, 0x23B8) at that sample;
 *   kind 1 an RPC 0x64 exchange (the queued commands to the driver, the status to the EE);
 *   kind 2 one command the capture's next exchange carries that the movie functions do not
 *          make (001157F0: w0..w3);
 *   kind 3 00206210 (the set-up), kind 4 00206520 (the key-on; w0 = D_0081011C),
 *   kind 5 00206320 (the stop), kind 6 one feed-loop pass (the stand-in demultiplexer, as
 *          em_frontend.c's movie_feed, then 002065D0), kind 7 the end;
 *   kind 8 one field on the backend's own clock (em_iop_stream_field: the exchange, then the
 *          field's ticks and samples, as the live port runs it; the sample is not used);
 *   kind 9 the EE's copy of the status words 96 and 97 (the records' offsets) to the log as
 *          "status w0 <word 96> <word 97>".
 * The SFX driver's commands (outside the stream subset) are taken and ignored: not modelled
 * here.
 * Arguments: script, the movie's PCM (interleaved PCM16, the decoder's frames), the output file
 * (core 1's input, int16 L R per sample from 0), the change log (text). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/em_iop_stream.h"
#include "game/em_stream_lanes_original.h"

enum { MOVIE_OBJECT = 0x002DF800, MOVIE_RING = 0x006FE540, MOVIE_RING_SIZE = 0x20000, CHUNK = 4096 };

static struct {
    EmIopStream *iop;
} ctx;
static EmStreamLanes L;
static EmStreamLanesGlobals G;
static EmStreamLanesData D;
static EmMovieSoundObject obj;
static uint8_t ring[MOVIE_RING_SIZE];
static const int16_t *pcm;
static long pcm_frames, pcm_at;
static int header;

static int w_flush(void *x, int32_t a0) { (void)x; (void)a0; return 0; }
static int w_setdma(void *x, const uint32_t d[4], int32_t n, int32_t *id)
{
    (void)x;
    if (n != 1 || d[3] || d[0] < MOVIE_RING || d[2] > MOVIE_RING_SIZE || d[0] - MOVIE_RING > MOVIE_RING_SIZE - d[2])
        return -1;
    return em_iop_stream_sif_set_dma(ctx.iop, ring + (d[0] - MOVIE_RING), d[1], d[2], id);
}
static int w_dmastat(void *x, int32_t id, int32_t *stat) { (void)x; return em_iop_stream_sif_dma_stat(ctx.iop, id, stat); }

/* 00203E60 for one packet: 002063B0's spans, 00203F40's whole-or-nothing copy, 00206470. */
static int packet(const uint8_t *data, uint32_t n, uint32_t *taken)
{
    int32_t sp[4];
    uint32_t r = 0;
    em_stream_lanes_002063B0(&obj, MOVIE_OBJECT, sp);
    if ((uint32_t)sp[1] + (uint32_t)sp[3] >= n) {
        const uint32_t first = n < (uint32_t)sp[1] ? n : (uint32_t)sp[1];
        const uint32_t at[2] = {(uint32_t)sp[0], (uint32_t)sp[2]}, len[2] = {first, n - first};
        for (int k = 0; k < 2; ++k) {
            if (!len[k]) continue;
            if (len[k] <= 0x28u && at[k] >= MOVIE_OBJECT + 4u && at[k] - (MOVIE_OBJECT + 4u) <= 0x28u - len[k]) continue;
            if (!data || at[k] < MOVIE_RING || at[k] - MOVIE_RING > MOVIE_RING_SIZE - len[k]) return -1;
            memcpy(ring + (at[k] - MOVIE_RING), data + (k ? first : 0), len[k]);
        }
        r = n;
    }
    *taken = r;
    return em_stream_lanes_00206470(&L, &obj, r);
}

static long fed, sent;

static int feed(void)
{
    uint32_t taken;
    if (!header) {
        if (packet(NULL, 0x28, &taken)) return -1;
        header = taken == 0x28;
    }
    while (header) {
        int32_t sp[4];
        uint8_t block[0x400];
        em_stream_lanes_002063B0(&obj, MOVIE_OBJECT, sp);
        if ((uint32_t)sp[1] + (uint32_t)sp[3] < 0x400 || pcm_at + 256 > pcm_frames) break;
        for (int k = 0; k < 256; ++k) {
            const uint16_t l = (uint16_t)pcm[2 * (pcm_at + k)], r = (uint16_t)pcm[2 * (pcm_at + k) + 1];
            block[2 * k] = (uint8_t)l;
            block[2 * k + 1] = (uint8_t)(l >> 8);
            block[0x200 + 2 * k] = (uint8_t)r;
            block[0x200 + 2 * k + 1] = (uint8_t)(r >> 8);
        }
        if (packet(block, sizeof block, &taken) || taken != sizeof block) return -1;
        pcm_at += 256;
        fed += 256;
    }
    int32_t done;
    if (em_stream_lanes_002065D0(&L, &obj, &done)) return -1;
    sent += done;
    return 0;
}

static FILE *out, *log_file;

static void ignore(void *x, const uint32_t c[4]) { (void)x; (void)c; }

/* Takes the rendered frames' input and register changes. */
static void drain(void)
{
    static int32_t bus[CHUNK][2][2][2];
    static int16_t input[CHUNK][2];
    EmIopEvolChange changes[64];
    uint64_t done;
    em_iop_stream_clock(ctx.iop, NULL, NULL, &done);
    static uint64_t taken;
    while (taken < done) {
        const int n = done - taken < CHUNK ? (int)(done - taken) : CHUNK;
        const int k = em_iop_stream_mix_bus_input(ctx.iop, bus, input, n, 48000, changes, 64);
        for (int i = 0; i < k; ++i)
            fprintf(log_file, "change %llu %u %u %x %x\n", (unsigned long long)(taken + changes[i].frame),
                    changes[i].kind, changes[i].core, changes[i].left, changes[i].right);
        fwrite(input, sizeof input[0], (size_t)n, out);
        taken += (uint64_t)n;
    }
}

static void *slurp(const char *path, long *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot read %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    fseek(f, 0, SEEK_SET);
    void *data = malloc((size_t)*size);
    if (!data || fread(data, 1, (size_t)*size, f) != (size_t)*size) exit(2);
    fclose(f);
    return data;
}

typedef struct {
    uint64_t sample;
    uint32_t kind;
    uint32_t w[5];
} Event;

int main(int argc, char **argv)
{
    if (argc != 5) {
        fprintf(stderr, "usage: script pcm out changes\n");
        return 2;
    }
    long script_bytes, pcm_bytes;
    const Event *ev = slurp(argv[1], &script_bytes);
    pcm = slurp(argv[2], &pcm_bytes);
    pcm_frames = pcm_bytes / 4;
    out = fopen(argv[3], "wb");
    log_file = fopen(argv[4], "w");
    if (!out || !log_file) return 2;
    ctx.iop = em_iop_stream_create();
    uint32_t buffers[5];
    if (!ctx.iop || em_iop_stream_boot_buffers(ctx.iop, buffers)) return 3;
    G.d281880 = em_iop_stream_ee_status(ctx.iop) + 48;
    em_iop_stream_set_forward(ctx.iop, ignore, NULL);
    EmStreamLanesWorkers w;
    memset(&w, 0, sizeof w);
    w.ctx = &ctx;
    em_iop_stream_lane_workers(ctx.iop, &w);
    w.w_0010BAA0 = w_flush;
    w.w_0010BBE0 = w_setdma;
    w.w_0010BBC0 = w_dmastat;
    em_stream_lanes_bind(&L, &D, &G, &w);
    fprintf(log_file, "buffer %x\n", buffers[2]);
    const long n = script_bytes / (long)sizeof(Event);
    int rc = 0;
    for (long i = 0; i < n && !rc; ++i) {
        const Event *e = &ev[i];
        int32_t r;
        if (e->kind != 8 && e->kind != 9 && em_iop_stream_render_to_sample(ctx.iop, e->sample)) rc = 10;
        else switch (e->kind) {
        case 0: rc = em_iop_stream_tick_now(ctx.iop) ? 11 : 0; drain(); break;
        case 1: rc = em_iop_stream_exchange_now(ctx.iop) ? 12 : 0; break;
        case 2: rc = w.w_001157F0(w.ctx, (int32_t)e->w[0], (int32_t)e->w[1], (int32_t)e->w[2], (int32_t)e->w[3]) < 0
                     ? 13 : 0; break;
        case 3: rc = em_stream_lanes_00206210(&L, &obj, MOVIE_RING, MOVIE_RING_SIZE, 0x6000, (int32_t)buffers[2], &r)
                     || r != 1 ? 14 : 0; break;
        case 4: rc = em_stream_lanes_00206520(&L, &obj, (uint8_t)e->w[0]) ? 15 : 0;
                fprintf(log_file, "keyon ready %d\n", em_stream_lanes_00206500(&obj)); break;
        case 5: rc = em_stream_lanes_00206320(&L, &obj) ? 16 : 0; break;
        case 6: rc = feed() ? 17 : 0; break;
        case 7: drain(); i = n; break;
        case 8: rc = em_iop_stream_field(ctx.iop) ? 19 : 0; drain(); break;
        case 9: fprintf(log_file, "status %u %d %d\n", e->w[0], em_iop_stream_ee_status(ctx.iop)[96],
                        em_iop_stream_ee_status(ctx.iop)[97]); break;
        default: rc = 18;
        }
        if (rc) {
            fprintf(stderr, "event %ld (kind %u at %llu): failed %d (lanes %08X code %d; iop %08X code %d)\n", i,
                    e->kind, (unsigned long long)e->sample, rc, (unsigned)L.fault.address, (int)L.fault.code,
                    (unsigned)em_iop_stream_fault(ctx.iop)->address, (int)em_iop_stream_fault(ctx.iop)->code);
        }
    }
    EmIopAdmaState a;
    em_iop_stream_adma_state(ctx.iop, &a);
    fprintf(log_file, "adma on %u requests %llu callbacks %llu fed %ld sent %ld\n", a.on,
            (unsigned long long)a.requests, (unsigned long long)a.callbacks, fed, sent);
    fclose(out);
    fclose(log_file);
    em_iop_stream_destroy(ctx.iop);
    return rc;
}
