/* ab_audio.c - see ab_audio.h. */
#include "ab_audio.h"

static const int COEFS[5][2] = { { 0, 0 }, { 60, 0 }, { 115, -52 }, { 98, -55 }, { 122, -60 } };

ab_view ab_adpcm_decode(ab_ctx *c, ab_view data, size_t start_frame, long n_frames)
{
    size_t nf = n_frames < 0 ? data.n / 16 - start_frame : (size_t)n_frames;
    int16_t *out = ab_alloc(c, nf * 28 * 2 + 2);
    int hist1 = 0, hist2 = 0;
    size_t w = 0;
    for (size_t f = start_frame; f < start_frame + nf; f++) {
        const uint8_t *p = ab_sub(c, data, f * 16, 16).p;
        int shift = p[0] & 0xF, pred = p[0] >> 4;
        if (pred > 4) pred = 0;
        if (shift > 12) shift = 12;
        int c1 = COEFS[pred][0], c2 = COEFS[pred][1];
        for (int i = 0; i < 28; i++) {
            int byte = p[2 + (i >> 1)];
            int nib = (i & 1) == 0 ? byte & 0xF : byte >> 4;
            if (nib > 7) nib -= 16;
            int s = nib * (1 << (12 - shift)) + ((hist1 * c1 + hist2 * c2 + 32) >> 6);
            s = s < -32768 ? -32768 : s > 32767 ? 32767 : s;
            hist2 = hist1;
            hist1 = s;
            out[w++] = (int16_t)s;
        }
    }
    /* host little-endian assumed for the PCM bytes (macOS/Windows/Linux on arm64/x86-64) */
    ab_view v = { (const uint8_t *)out, w * 2 };
    return v;
}

void ab_wav(ab_ctx *c, ab_buf *b, const uint8_t *pcm, size_t n, unsigned rate, unsigned channels)
{
    (void)c;
    ab_put(b, "RIFF", 4);
    ab_put_u32(b, (uint32_t)(36 + n));
    ab_put(b, "WAVEfmt ", 8);
    ab_put_u32(b, 16);
    ab_put_u16(b, 1);
    ab_put_u16(b, channels);
    ab_put_u32(b, rate);
    ab_put_u32(b, rate * channels * 2);
    ab_put_u16(b, channels * 2);
    ab_put_u16(b, 16);
    ab_put(b, "data", 4);
    ab_put_u32(b, (uint32_t)n);
    ab_put(b, pcm, n);
}

ab_view ab_vag_block_at(ab_view data, size_t off)
{
    size_t end = off;
    while (end + 16 <= data.n) {
        end += 16;
        if (data.p[end - 16 + 1] & 1)
            break;
    }
    ab_view v = { data.p + off, end > off ? end - off : 0 };
    return v;
}

int ab_parse_container(ab_view d, ab_container *o)
{
    memset(o, 0, sizeof *o);
    if (d.n < 0x60)
        return 0;
    uint32_t total = ab_rd_u32(d.p), hdr0 = ab_rd_u32(d.p + 4);
    if (!(hdr0 >= 0x20 && hdr0 <= 0x400) || hdr0 + 0x10 > d.n)
        return 0;
    if (memcmp(d.p + hdr0 + 0xC, "SShd", 4))
        return 0;
    uint32_t nbanks = ab_rd_u32(d.p + 0xC), img_off = ab_rd_u32(d.p + 0x10), img_size = ab_rd_u32(d.p + 0x14);
    if ((uint64_t)img_off + img_size != total || nbanks < 1 || nbanks > 16)
        return 0;
    uint64_t base = img_off;
    for (uint32_t i = 0; i < nbanks; i++) {
        const uint8_t *e = d.p + 0x20 + 16 * i;
        uint32_t body_size = ab_rd_u32(e), hd = ab_rd_u32(e + 4), btype = ab_rd_u32(e + 8);
        if ((uint64_t)hd + 0x10 > d.n || memcmp(d.p + hd + 0xC, "SShd", 4))
            return 0;
        o->banks[i].hd = hd;
        o->banks[i].body_base = (uint32_t)base;
        o->banks[i].body_size = body_size;
        o->banks[i].type = btype;
        base += body_size;
    }
    if (base != total)
        return 0;
    o->total = total;
    o->img_off = img_off;
    o->img_size = img_size;
    o->nbanks = (int)nbanks;
    return 1;
}

long ab_script_offset(ab_ctx *c, ab_view d, uint32_t hd, int group, int index)
{
    uint32_t reg = ab_u32(c, d, hd + 0x1C);
    if (reg == 0xFFFFFFFF)
        return -1;
    uint32_t base = hd + reg;
    int ngroups = ab_u16(c, d, base);
    if (group < 0 || group > ngroups)
        return -1;
    uint16_t goff = ab_u16(c, d, base + 2 + 2 * (uint32_t)group);
    if (goff == 0xFFFF)
        return -1;
    uint32_t gb = base + goff;
    int cnt = ab_u16(c, d, gb);
    if (index < 0 || index > cnt)
        return -1;
    uint16_t so = ab_u16(c, d, gb + 2 + 2 * (uint32_t)index);
    return so == 0xFFFF ? -1 : (long)(base + so);
}

const uint8_t *ab_elf_va(ab_ctx *c, uint32_t vaddr, size_t n)
{
    ab_view e = ab_elf(c);
    uint32_t phoff = ab_u32(c, e, 0x1C);
    unsigned phentsize = ab_u16(c, e, 0x2A), phnum = ab_u16(c, e, 0x2C);
    for (unsigned i = 0; i < phnum; i++) {
        size_t ph = phoff + (size_t)i * phentsize;
        uint32_t type = ab_u32(c, e, ph), off = ab_u32(c, e, ph + 4), va = ab_u32(c, e, ph + 8);
        uint32_t filesz = ab_u32(c, e, ph + 16);
        if (type == 1 && filesz && va <= vaddr && vaddr < va + filesz)
            return ab_sub(c, e, off + (vaddr - va), n).p;
    }
    ab_fail(c, "vaddr 0x%x not in any LOAD segment of the boot ELF", vaddr);
}

uint32_t ab_elf_u32(ab_ctx *c, uint32_t vaddr) { return ab_rd_u32(ab_elf_va(c, vaddr, 4)); }
uint16_t ab_elf_u16(ab_ctx *c, uint32_t vaddr) { return ab_rd_u16(ab_elf_va(c, vaddr, 2)); }

void ab_music_cue_row(ab_ctx *c, int cue, uint32_t row[4])
{
    for (int i = 0; i < 68; i++) {
        uint32_t sect = ab_elf_u32(c, 0x25DD30 + 16 * (uint32_t)i), off = ab_elf_u32(c, 0x25DD30 + 16 * (uint32_t)i + 4);
        if (off != sect * 2048u)
            ab_fail(c, "cue %d: start_byte 0x%x != start_sector*2048 - wrong ELF?", i, off);
    }
    if (cue < 0 || cue >= 68)
        ab_fail(c, "cue %d outside the music cue table", cue);
    for (int k = 0; k < 4; k++)
        row[k] = ab_elf_u32(c, 0x25DD30 + 16 * (uint32_t)cue + 4 * (uint32_t)k);
}

void ab_music_stream(ab_ctx *c, int cue, ab_stream *s)
{
    uint32_t row[4];
    ab_music_cue_row(c, cue, row);
    s->sector = row[0];
    s->start = row[1];
    s->size = row[2];
    s->loop = row[3];
    ab_view music = ab_disc_file(c, "STREAM/MUSIC.DAT");
    s->comp = ab_sub(c, music, s->start, s->size);
    size_t blk = 64 * 16, nblk = (s->size + blk - 1) / blk;
    ab_buf l, r;
    ab_buf_init(&l, c);
    ab_buf_init(&r, c);
    for (size_t k = 0; k < nblk; k++) {
        size_t at = k * blk, n = s->size - at < blk ? s->size - at : blk;
        ab_put(k % 2 ? &r : &l, s->comp.p + at, n);
    }
    if (l.n != r.n)
        ab_fail(c, "unequal original stereo channels");
    ab_view lv = { l.p, l.n }, rv = { r.p, r.n };
    ab_view lp = ab_adpcm_decode(c, lv, 0, -1), rp = ab_adpcm_decode(c, rv, 0, -1);
    size_t n = lp.n < rp.n ? lp.n : rp.n;
    n -= n % 2;
    uint8_t *pcm = ab_alloc(c, 2 * n + 1);
    for (size_t k = 0; k < n / 2; k++) {
        memcpy(pcm + 4 * k, lp.p + 2 * k, 2);
        memcpy(pcm + 4 * k + 2, rp.p + 2 * k, 2);
    }
    s->pcm.p = pcm;
    s->pcm.n = 2 * n;
}
