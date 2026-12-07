/* movie_*: losslessly remux a PSS movie into a QuickTime file (tools/export_movie.py).
 *
 * The MPEG-2 video access units are copied verbatim; the Sony private-stream PCM16 channel
 * blocks are interleaved without resampling; both tracks keep the original presentation
 * timestamps. movie_intro is /MOVIE/E900.PSS -> startup/intro.mov; movie_eNNN is
 * /MOVIE/ENNN.PSS -> movies/ennn.mov. */
#include "../ab.h"

#include <ctype.h>

typedef struct { size_t off; int64_t pts, dts; int has_dts; } ptime;

static int64_t timestamp(ab_ctx *c, const uint8_t *d)
{
    if (!(d[0] & 1) || !(d[2] & 1) || !(d[4] & 1))
        ab_fail(c, "invalid PES timestamp");
    return (int64_t)((d[0] >> 1) & 7) << 30 | (int64_t)d[1] << 22 | (int64_t)(d[2] >> 1) << 15 |
           (int64_t)d[3] << 7 | (int64_t)(d[4] >> 1);
}

/* QuickTime atoms are built into one big-endian buffer; begin() leaves the size to patch. */
static size_t begin(ab_buf *b, const char *kind)
{
    size_t at = b->n;
    ab_put_u32be(b, 0);
    ab_put(b, kind, 4);
    return at;
}
static void end(ab_buf *b, size_t at) { ab_set_u32be(b, at, (uint32_t)(b->n - at)); }
static size_t begin_full(ab_buf *b, const char *kind, uint32_t flags)
{
    size_t at = begin(b, kind);
    ab_put_u32be(b, flags);
    return at;
}

static void matrix(ab_buf *b)
{
    static const uint32_t m[9] = { 0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000 };
    for (int i = 0; i < 9; i++)
        ab_put_u32be(b, m[i]);
}

typedef struct {
    int width, height;
    int64_t tick, first_pts, first_dts, duration;
    size_t nframes;
    uint32_t *sizes;
    int64_t *offsets;
    uint32_t *sync;
    size_t nsync;
    const uint8_t *config;
    size_t config_n;
} vinfo;

static void track(ab_buf *b, uint32_t track_id, uint32_t timescale, uint32_t duration, uint32_t movie_duration,
                  uint32_t media_start, const ab_buf *entry, const uint32_t *sizes, size_t count,
                  uint32_t fixed_size, uint32_t tick, uint32_t offset, int width, int height,
                  const int64_t *composition, const uint32_t *sync, size_t nsync)
{
    int video = width != 0;
    size_t trak = begin(b, "trak");
    size_t a = begin_full(b, "tkhd", 3);
    ab_put_u32be(b, 0); ab_put_u32be(b, 0); ab_put_u32be(b, track_id); ab_put_u32be(b, 0);
    ab_put_u32be(b, movie_duration);
    ab_put_zero(b, 8);
    ab_put_u16be(b, 0); ab_put_u16be(b, 0); ab_put_u16be(b, video ? 0 : 0x100); ab_put_u16be(b, 0);
    matrix(b);
    ab_put_u32be(b, (uint32_t)width << 16); ab_put_u32be(b, (uint32_t)height << 16);
    end(b, a);
    size_t edts = begin(b, "edts");
    a = begin_full(b, "elst", 0);
    ab_put_u32be(b, 1); ab_put_u32be(b, movie_duration); ab_put_u32be(b, media_start);
    ab_put_u16be(b, 1); ab_put_u16be(b, 0);
    end(b, a);
    end(b, edts);
    size_t mdia = begin(b, "mdia");
    a = begin_full(b, "mdhd", 0);
    ab_put_u32be(b, 0); ab_put_u32be(b, 0); ab_put_u32be(b, timescale); ab_put_u32be(b, duration);
    ab_put_u16be(b, 0); ab_put_u16be(b, 0);
    end(b, a);
    a = begin_full(b, "hdlr", 0);
    ab_put_u32be(b, 0);
    ab_put(b, video ? "vide" : "soun", 4);
    ab_put_zero(b, 12);
    ab_put(b, video ? "Video" : "Audio", 6);   /* with its NUL */
    end(b, a);
    size_t minf = begin(b, "minf");
    if (video) {
        a = begin_full(b, "vmhd", 1);
        ab_put_zero(b, 8);
    } else {
        a = begin_full(b, "smhd", 0);
        ab_put_zero(b, 4);
    }
    end(b, a);
    size_t dinf = begin(b, "dinf");
    a = begin_full(b, "dref", 0);
    ab_put_u32be(b, 1);
    size_t u = begin_full(b, "url ", 1);
    end(b, u);
    end(b, a);
    end(b, dinf);
    size_t stbl = begin(b, "stbl");
    a = begin_full(b, "stsd", 0);
    ab_put_u32be(b, 1);
    ab_put(b, entry->p, entry->n);
    end(b, a);
    a = begin_full(b, "stts", 0);
    ab_put_u32be(b, 1); ab_put_u32be(b, (uint32_t)count); ab_put_u32be(b, tick);
    end(b, a);
    a = begin_full(b, "stsc", 0);
    ab_put_u32be(b, 1); ab_put_u32be(b, 1); ab_put_u32be(b, (uint32_t)count); ab_put_u32be(b, 1);
    end(b, a);
    a = begin_full(b, "stsz", 0);
    if (sizes) {
        ab_put_u32be(b, 0);
        ab_put_u32be(b, (uint32_t)count);
        for (size_t i = 0; i < count; i++)
            ab_put_u32be(b, sizes[i]);
    } else {
        ab_put_u32be(b, fixed_size);
        ab_put_u32be(b, (uint32_t)count);
    }
    end(b, a);
    a = begin_full(b, "stco", 0);
    ab_put_u32be(b, 1); ab_put_u32be(b, offset);
    end(b, a);
    if (composition) {
        a = begin_full(b, "ctts", 0);
        size_t at = b->n;
        uint32_t npairs = 0;
        ab_put_u32be(b, 0);
        for (size_t i = 0; i < count;) {
            size_t j = i;
            while (j < count && composition[j] == composition[i])
                j++;
            ab_put_u32be(b, (uint32_t)(j - i));
            ab_put_u32be(b, (uint32_t)composition[i]);
            npairs++;
            i = j;
        }
        ab_set_u32be(b, at, npairs);
        end(b, a);
    }
    if (sync) {
        a = begin_full(b, "stss", 0);
        ab_put_u32be(b, (uint32_t)nsync);
        for (size_t i = 0; i < nsync; i++)
            ab_put_u32be(b, sync[i]);
        end(b, a);
    }
    end(b, stbl);
    end(b, minf);
    end(b, mdia);
    end(b, trak);
}

static vinfo video_samples(ab_ctx *c, const uint8_t *v, size_t vn, const ptime *times, size_t ntimes)
{
    size_t cap = 1024, np = 0;
    size_t *pictures = ab_alloc(c, cap * sizeof *pictures), *starts = ab_alloc(c, cap * sizeof *starts);
    int *refs = ab_alloc(c, cap * sizeof *refs);
    long *groups = ab_alloc(c, cap * sizeof *groups);
    uint32_t *sync = ab_alloc(c, cap * sizeof *sync);
    size_t nsync = 0;
    long group = -1;
    int have_prefix = 0, have_seq = 0;
    size_t prefix = 0, seq = 0;
    for (size_t i = 0; i + 4 <= vn;) {
        if (!(v[i] == 0 && v[i + 1] == 0 && v[i + 2] == 1)) {
            i++;
            continue;
        }
        size_t pos = i;
        int kind = v[i + 3];
        i += 4;
        if (kind == 0xB3 || kind == 0xB8) {
            if (!have_prefix) { prefix = pos; have_prefix = 1; }
            if (kind == 0xB3 && !have_seq) { seq = pos; have_seq = 1; }
            if (kind == 0xB8) group++;
        } else if (kind == 0) {
            if (pos + 6 > vn)
                ab_fail(c, "truncated MPEG picture header");
            unsigned header = (unsigned)v[pos + 4] << 8 | v[pos + 5];
            if (np == cap) {
                cap *= 2;
                pictures = ab_realloc(c, pictures, cap * sizeof *pictures);
                starts = ab_realloc(c, starts, cap * sizeof *starts);
                refs = ab_realloc(c, refs, cap * sizeof *refs);
                groups = ab_realloc(c, groups, cap * sizeof *groups);
                sync = ab_realloc(c, sync, cap * sizeof *sync);
            }
            pictures[np] = pos;
            starts[np] = have_prefix ? prefix : pos;
            refs[np] = (int)(header >> 6);
            groups[np] = group;
            np++;
            if (((header >> 3) & 7) == 1)
                sync[nsync++] = (uint32_t)np;
            have_prefix = 0;
        }
    }
    if (!have_seq || !np || starts[0] != 0)
        ab_fail(c, "video must start with an MPEG sequence header");
    vinfo in;
    memset(&in, 0, sizeof in);
    unsigned dims = (unsigned)v[seq + 4] << 16 | (unsigned)v[seq + 5] << 8 | v[seq + 6];
    in.width = (int)(dims >> 12);
    in.height = (int)(dims & 0xFFF);
    static const int rates[9][2] = { { 0, 0 }, { 24000, 1001 }, { 24, 1 }, { 25, 1 }, { 30000, 1001 },
                                     { 30, 1 }, { 50, 1 }, { 60000, 1001 }, { 60, 1 } };
    int rc = v[seq + 7] & 15;
    if (rc < 1 || rc > 8)
        ab_fail(c, "unknown MPEG frame rate");
    int64_t num = rates[rc][0], den = rates[rc][1];
    if ((90000 * den) % num)
        ab_fail(c, "frame period is not an integer in the PSS 90-kHz clock");
    int64_t tick = 90000 * den / num;
    in.tick = tick;
    int64_t *pts = ab_alloc(c, np * sizeof *pts), *dts = ab_alloc(c, np * sizeof *dts);
    uint8_t *has_pts = ab_alloc(c, np), *has_dts = ab_alloc(c, np);
    /* bases per GOP: groups run -1.. so offset by one */
    long ngroups = group + 2;
    int64_t *bases = ab_alloc(c, (size_t)ngroups * sizeof *bases);
    uint8_t *has_base = ab_alloc(c, (size_t)ngroups);
    for (size_t t = 0; t < ntimes; t++) {
        size_t lo = 0, hi = np;   /* bisect_left */
        while (lo < hi) {
            size_t mid = (lo + hi) / 2;
            if (pictures[mid] < times[t].off) lo = mid + 1; else hi = mid;
        }
        size_t index = lo;
        if (index >= np || has_pts[index])
            ab_fail(c, "ambiguous PES timestamp-to-picture association");
        pts[index] = times[t].pts;
        has_pts[index] = 1;
        if (times[t].has_dts) {
            dts[index] = times[t].dts;
            has_dts[index] = 1;
        }
        int64_t base = times[t].pts - refs[index] * tick;
        long g = groups[index] + 1;
        if (has_base[g] && bases[g] != base)
            ab_fail(c, "variable MPEG timing requires explicit handling");
        bases[g] = base;
        has_base[g] = 1;
    }
    for (size_t i = 0; i < np; i++)
        if (!has_pts[i]) {
            long g = groups[i] + 1;
            if (!has_base[g])
                ab_fail(c, "GOP has no timestamp anchor");
            pts[i] = bases[g] + refs[i] * tick;
        }
    size_t anchor = np;
    for (size_t i = 0; i < np; i++)
        if (has_dts[i]) { anchor = i; break; }
    if (anchor == np)
        ab_fail(c, "MPEG stream has no decode timestamp anchor");
    int64_t first_dts = dts[anchor] - (int64_t)anchor * tick;
    for (size_t i = 0; i < np; i++)
        if (has_dts[i] && dts[i] != first_dts + (int64_t)i * tick)
            ab_fail(c, "nonuniform decode timing");
    in.offsets = ab_alloc(c, np * sizeof *in.offsets);
    int64_t minpts = pts[0], maxpts = pts[0];
    for (size_t i = 0; i < np; i++) {
        in.offsets[i] = pts[i] - first_dts - (int64_t)i * tick;
        if (in.offsets[i] < 0)
            ab_fail(c, "negative composition offsets unsupported");
        if (pts[i] < minpts) minpts = pts[i];
        if (pts[i] > maxpts) maxpts = pts[i];
    }
    size_t config_end = pictures[0];
    for (size_t i = 0; i + 4 <= vn;) {
        if (v[i] == 0 && v[i + 1] == 0 && v[i + 2] == 1 && (v[i + 3] == 0 || v[i + 3] == 0xB8)) {
            if (i > seq) {
                config_end = i;
                break;
            }
            i += 4;
        } else
            i++;
    }
    in.sizes = ab_alloc(c, np * sizeof *in.sizes);
    for (size_t i = 0; i < np; i++)
        in.sizes[i] = (uint32_t)((i + 1 < np ? starts[i + 1] : vn) - starts[i]);
    in.nframes = np;
    in.sync = sync;
    in.nsync = nsync;
    in.first_pts = minpts;
    in.first_dts = first_dts;
    in.duration = maxpts + tick - minpts;
    in.config = v + seq;
    in.config_n = config_end - seq;
    return in;
}

void step_movie(ab_ctx *c)
{
    const char *name = ab_step_name(c);   /* movie_intro or movie_<lower-case disc name> */
    char disc[64], out[64];
    if (!strcmp(name, "movie_intro")) {
        snprintf(disc, sizeof disc, "MOVIE/E900.PSS");
        snprintf(out, sizeof out, "startup/intro.mov");
    } else {
        const char *m = name + 6;
        char up[32];
        size_t k = 0;
        for (; m[k] && k < sizeof up - 1; k++)
            up[k] = (char)toupper((unsigned char)m[k]);
        up[k] = 0;
        snprintf(disc, sizeof disc, "MOVIE/%s.PSS", up);
        snprintf(out, sizeof out, "movies/%s.mov", m);
    }
    ab_view d = ab_disc_file(c, disc);
    const uint8_t *data = d.p;
    size_t n = d.n;
    /* demux */
    ab_buf video, audio;
    ab_buf_init(&video, c);
    ab_buf_init(&audio, c);
    ab_buf_reserve(&video, n);
    size_t tcap = 4096, nt = 0;
    ptime *times = ab_alloc(c, tcap * sizeof *times);
    int have_apts = 0;
    int64_t audio_pts = 0;
    size_t pos = 0;
    while (pos < n) {
        if (n - pos < 4)
            ab_fail(c, "truncated program-stream start code");
        if (!(data[pos] == 0 && data[pos + 1] == 0 && data[pos + 2] == 1))
            ab_fail(c, "expected program-stream start code at 0x%zx", pos);
        int sid = data[pos + 3];
        if (sid == 0xB9)
            break;
        if (sid == 0xBA) {
            if (n < pos + 14 || (data[pos + 4] & 0xC0) != 0x40)
                ab_fail(c, "only MPEG-2 program-stream pack headers are supported");
            pos += 14 + (data[pos + 13] & 7);
            continue;
        }
        if (n < pos + 6)
            ab_fail(c, "truncated PES header");
        size_t size = (size_t)data[pos + 4] << 8 | data[pos + 5];
        size_t endp = pos + 6 + size;
        if (endp > n)
            ab_fail(c, "truncated PES packet");
        if (sid == 0xE0 || sid == 0xBD) {
            if (size < 3 || (data[pos + 6] & 0xC0) != 0x80)
                ab_fail(c, "invalid MPEG-2 PES header");
            size_t body = pos + 9 + data[pos + 8];
            if (body > endp)
                ab_fail(c, "PES optional header exceeds packet");
            int flags = data[pos + 7] >> 6;
            int has_pts = (flags & 2) != 0, has_dts = flags == 3;
            int64_t pts = has_pts ? timestamp(c, data + pos + 9) : 0;
            int64_t dts = has_dts ? timestamp(c, data + pos + 14) : 0;
            if (sid == 0xE0) {
                if (has_pts) {
                    if (nt == tcap) {
                        tcap *= 2;
                        times = ab_realloc(c, times, tcap * sizeof *times);
                    }
                    times[nt].off = video.n;
                    times[nt].pts = pts;
                    times[nt].dts = dts;
                    times[nt].has_dts = has_dts;
                    nt++;
                }
                ab_put(&video, data + body, endp - body);
            } else {
                if (endp - body < 4 || memcmp(data + body, "\xff\xa0\0\0", 4))
                    ab_fail(c, "unsupported PSS private audio substream");
                if (!have_apts && has_pts) {
                    audio_pts = pts;
                    have_apts = 1;
                }
                ab_put(&audio, data + body + 4, endp - body - 4);
            }
        }
        pos = endp;
    }
    if (!video.n || !nt || !audio.n || !have_apts)
        ab_fail(c, "movie must contain timestamped MPEG-2 video and PSS PCM audio");
    vinfo in = video_samples(c, video.p, video.n, times, nt);
    /* PCM: Sony SShd/SSbd stereo PCM16 in channel blocks -> interleaved frames */
    if (audio.n < 40)
        ab_fail(c, "truncated Sony audio header");
    const uint8_t *a = audio.p;
    uint32_t hlen = ab_rd_u32(a + 4), codec = ab_rd_u32(a + 8), rate = ab_rd_u32(a + 12);
    uint32_t channels = ab_rd_u32(a + 16), block = ab_rd_u32(a + 20), size = ab_rd_u32(a + 36);
    if (memcmp(a, "SShd", 4) || hlen != 24 || codec != 1 || channels != 2 || memcmp(a + 32, "SSbd", 4))
        ab_fail(c, "unsupported Sony audio format (requires stereo PCM16)");
    if (!rate || !block || block % 2 || size != audio.n - 40 || size % (2 * block))
        ab_fail(c, "invalid Sony PCM size or channel-block alignment");
    const uint8_t *raw = a + 40;
    uint8_t *pcm = ab_alloc(c, size ? size : 1);
    for (size_t start = 0; start < size; start += 2 * (size_t)block)
        for (size_t k = 0; k < block / 2; k++) {
            memcpy(pcm + start + 4 * k, raw + start + 2 * k, 2);
            memcpy(pcm + start + 4 * k + 2, raw + start + block + 2 * k, 2);
        }
    if (audio_pts != in.first_pts)
        ab_fail(c, "audio/video start mismatch requires a separate edit offset");
    /* sample entries */
    ab_buf ventry, aentry, head, moov;
    ab_buf_init(&ventry, c);
    ab_buf_init(&aentry, c);
    ab_buf_init(&head, c);
    ab_buf_init(&moov, c);
    size_t at = begin(&ventry, "m2v1");
    ab_put_zero(&ventry, 6);
    ab_put_u16be(&ventry, 1);
    ab_put_zero(&ventry, 16);
    ab_put_u16be(&ventry, (unsigned)in.width);
    ab_put_u16be(&ventry, (unsigned)in.height);
    ab_put_u32be(&ventry, 0x480000); ab_put_u32be(&ventry, 0x480000); ab_put_u32be(&ventry, 0);
    ab_put_u16be(&ventry, 1);
    ab_put_zero(&ventry, 32);
    ab_put_u16be(&ventry, 24);
    ab_put_u16be(&ventry, 0xFFFF);
    size_t g = begin(&ventry, "glbl");
    ab_put(&ventry, in.config, in.config_n);
    end(&ventry, g);
    end(&ventry, at);
    at = begin(&aentry, "sowt");
    ab_put_zero(&aentry, 6);
    ab_put_u16be(&aentry, 1);
    ab_put_zero(&aentry, 8);
    ab_put_u16be(&aentry, channels); ab_put_u16be(&aentry, 16); ab_put_u16be(&aentry, 0); ab_put_u16be(&aentry, 0);
    ab_put_u32be(&aentry, rate << 16);
    end(&aentry, at);
    at = begin(&head, "ftyp");
    ab_put(&head, "qt  ", 4);
    ab_put_u32be(&head, 0);
    ab_put(&head, "qt  ", 4);
    end(&head, at);
    uint32_t video_offset = (uint32_t)head.n + 8;
    uint32_t audio_offset = video_offset + (uint32_t)video.n;
    ab_put_u32be(&head, (uint32_t)(8 + video.n + size));
    ab_put(&head, "mdat", 4);
    uint64_t audio_duration = size / (channels * 2);
    uint64_t audio_movie_duration = (audio_duration * 90000 + rate - 1) / rate;
    int64_t duration = in.duration > (int64_t)audio_movie_duration ? in.duration : (int64_t)audio_movie_duration;
    size_t mv = begin(&moov, "moov");
    at = begin_full(&moov, "mvhd", 0);
    ab_put_u32be(&moov, 0); ab_put_u32be(&moov, 0); ab_put_u32be(&moov, 90000);
    ab_put_u32be(&moov, (uint32_t)duration); ab_put_u32be(&moov, 0x10000);
    ab_put_u16be(&moov, 0x100);
    ab_put_zero(&moov, 10);
    matrix(&moov);
    ab_put_zero(&moov, 24);
    ab_put_u32be(&moov, 3);
    end(&moov, at);
    track(&moov, 1, 90000, (uint32_t)(in.nframes * (uint64_t)in.tick), (uint32_t)in.duration,
          (uint32_t)(in.first_pts - in.first_dts), &ventry, in.sizes, in.nframes, 0, (uint32_t)in.tick,
          video_offset, in.width, in.height, in.offsets, in.sync, in.nsync);
    track(&moov, 2, rate, (uint32_t)audio_duration, (uint32_t)audio_movie_duration, 0, &aentry, NULL,
          (size_t)audio_duration, channels * 2, 1, audio_offset, 0, 0, NULL, NULL, 0);
    end(&moov, mv);
    ab_view parts[4] = { { head.p, head.n }, { video.p, video.n }, { pcm, size }, { moov.p, moov.n } };
    ab_writev(c, out, parts, 4);
}
