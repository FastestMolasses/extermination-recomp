/* ab_sfx.c - the native SFX registry: tools/export_sfx_registry.py's resolver, EMSR v2 writer and
 * JSON report, and tools/sfx_disc_rule.py's container and binding rule (ab_sfx.h). */
#include "ab_sfx.h"
#include "ab_restab.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- the descriptor's container ------------------------------------------------------------------ */

#define FAIL(...) return ab_fmt(c, __VA_ARGS__)

static const char *block_load(ab_ctx *c, int area, int sub, ab_sfx_block *b)
{
    memset(b, 0, sizeof *b);
    const uint8_t *sector = ab_index_descriptor(c, area + 4).p;
    if (ab_rd_u32(sector) != (uint32_t)(area + 4))
        FAIL("INDEX.IDX sector word %u is not the area descriptor %d", ab_rd_u32(sector), area + 4);
    const uint8_t *desc = sector;
    uint32_t room = 0x100;
    snprintf(b->chunk, sizeof b->chunk, "chunk%02d", area + 4);
    b->top0c = ab_rd_u16(sector + 0x0C);
    uint32_t nested = ab_rd_u32(sector + 0x18);
    if (nested) {
        if (nested <= (uint32_t)sub || sub < 0 || 0x100 + 0x70 * (sub + 1) > 0x800)
            FAIL("sub %d outside the nested count %u", sub, nested);
        desc = sector + 0x100 + 0x70 * sub;
        room = 0x70;
        b->nested = 1;
        snprintf(b->chunk, sizeof b->chunk, "chunk%02d.n%d", area + 4, sub);
    }
    unsigned first = ab_rd_u16(desc + 0x0C), count = ab_rd_u16(desc + 0x0E);
    b->desc0c = first;
    b->resident = ab_rd_u32(desc + 0x14);
    b->block_size = ab_rd_u32(desc + 8);
    b->nsec = (int)(first + count);
    uint32_t nfiles = ab_rd_u32(desc + 0x1C), list = 0x20 + 8 * (uint32_t)b->nsec;
    if ((uint64_t)list + 4ull * nfiles > room)
        FAIL("%s: the descriptor's lists run past its %u bytes", b->chunk, room);
    b->sec_off = ab_alloc(c, sizeof(uint32_t) * ((size_t)b->nsec + 1));
    b->sec_size = ab_alloc(c, sizeof(uint32_t) * ((size_t)b->nsec + 1));
    for (int k = 0; k < b->nsec; k++) {
        b->sec_off[k] = ab_rd_u32(desc + 0x20 + 8 * k);
        b->sec_size[k] = ab_rd_u32(desc + 0x24 + 8 * k);
    }
    b->nfiles = (int)nfiles;
    b->files = ab_alloc(c, sizeof(char *) * (nfiles + 1));
    b->file_off = ab_alloc(c, sizeof(uint32_t) * (nfiles + 1));
    b->file_span = ab_alloc(c, sizeof(int64_t) * (nfiles + 1));
    for (uint32_t i = 0; i < nfiles; i++) {
        uint32_t w = ab_rd_u32(desc + list + 4 * i);
        b->file_off[i] = w & 0xFFFFFF;
        b->files[i] = ab_fmt(c, "%s/f%02u_id%02x.bin", b->chunk, i, w >> 24);
    }
    for (uint32_t i = 0; i < nfiles; i++) {
        int64_t end = i + 1 < nfiles ? (int64_t)b->file_off[i + 1] : (int64_t)b->block_size;
        b->file_span[i] = end - (int64_t)b->file_off[i];
        if (!ab_extract_has(c, b->files[i]))
            FAIL("extract/%s: missing (the descriptor names file %u)", b->files[i], i);
        if ((int64_t)ab_extract(c, b->files[i]).n < b->file_span[i])
            FAIL("extract/%s: shorter than its descriptor span", b->files[i]);
    }
    if (b->nsec < 1 || b->sec_off[0] != 0)
        FAIL("%s: section 0 is not at the block start", b->chunk);
    /* block_bytes(files, 0, section 0's size) */
    uint32_t hi = b->sec_size[0];
    uint8_t *out = ab_alloc(c, (size_t)hi + 1);
    size_t got = 0;
    for (int i = 0; i < b->nfiles; i++) {
        int64_t off = b->file_off[i], a = off > 0 ? off : 0, e = off + b->file_span[i];
        if (e > hi) e = hi;
        if (a < e) {
            if ((int64_t)got != a)
                FAIL("block bytes 0x0..0x%x have a gap before %s", hi, b->files[i]);
            ab_view f = ab_extract(c, b->files[i]);
            memcpy(out + got, f.p + (a - off), (size_t)(e - a));
            got += (size_t)(e - a);
        }
    }
    if (got != hi)
        FAIL("block bytes 0x0..0x%x not covered by the file list", hi);
    ab_view all = { out, hi };
    if (!ab_parse_container(all, &b->parsed) || b->parsed.total > hi)
        FAIL("%s: section 0 is not an SShd container", b->chunk);
    b->data = (ab_view){ out, b->parsed.total };
    return NULL;
}
#undef FAIL

void ab_sfx_block_read(ab_ctx *c, int area, int sub, ab_sfx_block *b)
{
    const char *err = block_load(c, area, sub, b);
    if (err)
        ab_fail(c, "%s", err);
}

const char *ab_sfx_block_try(ab_ctx *c, int area, int sub, ab_sfx_block *b) { return block_load(c, area, sub, b); }

ab_sfx_cont *ab_sfx_cont_of(ab_ctx *c, const char *name, ab_view data)
{
    ab_sfx_cont *k = ab_alloc(c, sizeof *k);
    k->name = name;
    k->data = data;
    if (!ab_parse_container(data, &k->parsed))
        ab_fail(c, "%s: not an SShd container", name);
    return k;
}

ab_sfx_cont *ab_sfx_extract_cont(ab_ctx *c, const char *extract_name)
{
    return ab_sfx_cont_of(c, extract_name, ab_extract(c, extract_name));
}

static void bank_init(ab_sfx_bank *bk, const ab_sfx_cont *k, int row)
{
    bk->cont = k;
    bk->row = row;
    bk->hd = k->parsed.banks[row].hd;
    bk->body = k->parsed.banks[row].body_base;
}

void ab_sfx_rule_bind(ab_ctx *c, ab_sfx_scope *s, const ab_sfx_cont *global, const ab_sfx_cont *area)
{
    memset(s->groups, 0, sizeof s->groups);
    memset(s->ngroup, 0, sizeof s->ngroup);
    for (int pass = 0; pass < 2; pass++) {
        const ab_sfx_cont *k = pass ? area : global;
        for (int row = 0; row < k->parsed.nbanks; row++) {
            uint32_t t = k->parsed.banks[row].type;
            if (pass ? (t != 2 && t != 4) : t != 1)
                continue;
            if (s->ngroup[t] >= AB_SFX_SLOTS)
                ab_fail(c, "group %u: more than %d banks", t, AB_SFX_SLOTS);
            bank_init(&s->groups[t][s->ngroup[t]++], k, row);
        }
    }
}

ab_json *ab_sfx_facts_scope(ab_ctx *c, int area, int sub)
{
    ab_json *scopes = ab_j_get(ab_data_json(c, "tools/sfx_disc_facts.json"), "scopes");
    ab_json *f = scopes ? ab_j_get(scopes, ab_fmt(c, "%d.%d", area, sub)) : NULL;
    if (!f)
        ab_fail(c, "sfx_disc_facts.json has no scope (%d, %d)", area, sub);
    return f;
}

void ab_sfx_facts_refused(ab_ctx *c, ab_sfx_scope *s)
{
    ab_json *r = ab_j_get(ab_sfx_facts_scope(c, s->area, s->sub), "refused");
    s->nrefused = 0;
    for (size_t i = 0; r && i < ab_j_len(r); i++) {
        if (s->nrefused >= 8)
            ab_fail(c, "too many refused slots");
        int g, k;
        if (sscanf(ab_j_key(r, i), "%d.%d", &g, &k) != 2)
            ab_fail(c, "bad refused slot %s", ab_j_key(r, i));
        ab_json *v = ab_j_at(r, i);
        s->refused_g[s->nrefused] = g;
        s->refused_i[s->nrefused] = k;
        s->refused_handle[s->nrefused] = (int)ab_j_as_int(ab_j_at(v, 0));
        s->refused_why[s->nrefused] = ab_j_as_str(ab_j_at(v, 1));
        s->nrefused++;
    }
}

/* ---- the resolver ---------------------------------------------------------------------------------- */

enum { ST_AUDIBLE = 1, ST_ABSENT = 2, ST_UNSUPPORTED = 3 };
enum { OP_KEY_ON = 1, OP_KEY_OFF, OP_PORTAMENTO, OP_END, OP_VOLUME, OP_PAN, OP_JUMP };
#define OP_MAX 64
#define PAN_COUNT 64
#define LADDER_COUNT 0x240
#define PITCH_LADDER 0x00241D70u
#define PAN_TABLE 0x00242630u
#define SEQ_TICK (0x1E0000 / 60)

static const char *const REASONS[] = { "", "script", "looping sample", "sweep volume", "modulation", "noise",
                                       "sustained key-off", "unbound bank", "track defaults", "pitch range",
                                       "no voice" };

static int reason_code(const char *r)
{
    for (int i = 1; i < (int)(sizeof REASONS / sizeof REASONS[0]); i++)
        if (!strcmp(REASONS[i], r))
            return i;
    return 0;
}

typedef struct {
    const char *name;
    uint32_t offset;
    const uint8_t *adpcm;
    size_t adpcm_n;
    int16_t *pcm, *body;
    size_t npcm, nbody;
    long loop_start;     /* -1: none */
} sample;

typedef struct {
    sample *v;
    int n, cap;
    int *slot;           /* hash -> index + 1 */
    int nslot;
} samples;

static uint32_t skey(const char *name, uint32_t off)
{
    uint32_t h = 2166136261u;
    for (const char *p = name; *p; p++)
        h = (h ^ (uint8_t)*p) * 16777619u;
    return (h ^ off) * 16777619u;
}

static int sample_find(samples *S, const char *name, uint32_t off)
{
    for (uint32_t h = skey(name, off) & (uint32_t)(S->nslot - 1);; h = (h + 1) & (uint32_t)(S->nslot - 1)) {
        int i = S->slot[h];
        if (!i)
            return -1 - (int)h;
        if (S->v[i - 1].offset == off && !strcmp(S->v[i - 1].name, name))
            return i - 1;
    }
}

enum { K_VOICE, K_END, K_JUMP, K_PORT, K_VOL, K_PAN, K_KEYOFF, K_NOVOICE };

typedef struct {
    int k, op, tick, note, velocity, prog, length, depth;
    long at;
    uint32_t program, tone_at;
    int center, fine, range, alloc, priority, pitch, pan, pan_level, level;
    int64_t scalar, product;
    int adsr1, adsr2, flags, sustained, tone_sample, sample, loops, left, right, slide, pan_slide;
} sop;

typedef struct {
    int id, scope[2], state;
    int has_record, record[4];
    uint32_t record_address;
    const char *note, *reason, *detail;
    const char *bank_name;
    int bank_row;
    uint32_t bank_header;
    long script_offset;
    sop *ops;
    int nops_all;
} entry;

typedef struct {
    ab_ctx *c;
    const char *reason, *detail;
} unsup;

/* the bank's bytes, bounds-checked as struct.unpack_from is */
static unsigned bu8(ab_ctx *c, const ab_sfx_bank *b, int64_t at)
{
    if (at < 0 || (uint64_t)at >= b->cont->data.n)
        ab_fail(c, "%s: read at 0x%llx past the container", b->cont->name, (long long)at);
    return b->cont->data.p[at];
}
static unsigned bu16(ab_ctx *c, const ab_sfx_bank *b, int64_t at) { return bu8(c, b, at) | bu8(c, b, at + 1) << 8; }
static uint32_t bu32(ab_ctx *c, const ab_sfx_bank *b, int64_t at) { return bu16(c, b, at) | (uint32_t)bu16(c, b, at + 2) << 16; }

/* 00119EA0's script-table walk; -1 when it returns -1 */
static int64_t bank_script(ab_ctx *c, const ab_sfx_bank *b, int group, int index)
{
    if (bu32(c, b, b->hd + 0x20) == 0xFFFFFFFFu)
        return -1;
    int64_t table = (int64_t)b->hd + bu32(c, b, b->hd + 0x1C);
    if ((int)bu16(c, b, table) < group)
        return -1;
    unsigned x = bu16(c, b, table + 2 * group + 2);
    if (x == 0xFFFF)
        return -1;
    int select = (int)(x >> 1);
    if ((int)bu16(c, b, table + 2 * select) < index)
        return -1;
    return table + bu16(c, b, table + 2 * (index + select) + 2);
}

/* 001FB9F0's record selection; 0 = -1. *global set for the global tables */
static uint32_t sound_record(ab_ctx *c, int id, int area, int sub, int *global)
{
    id &= 0x7FFF;
    if (id < 0x3E8) {
        *global = 1;
        return 0x25ECA0 + 4 * (uint32_t)id;
    }
    if (id < 0x5DC || (0x7D0 <= id && id < 0x9C4)) {
        *global = 0;
        uint32_t remaps = id < 0x5DC ? 0x264A70 : 0x264AD0, records = id < 0x5DC ? 0x264B30 : 0x264B90;
        int first = id < 0x5DC ? 0x3E8 : 0x7D0;
        uint32_t t = ab_elf_u32(c, remaps + 4 * (uint32_t)area);
        if (!t) return 0;
        t = ab_elf_u32(c, t + 4 * (uint32_t)sub);
        if (!t) return 0;
        unsigned remap = *ab_elf_va(c, t + (uint32_t)(id - first), 1);
        if (remap == 0xFF) return 0;
        t = ab_elf_u32(c, records + 4 * (uint32_t)area);
        if (!t) return 0;
        t = ab_elf_u32(c, t + 4 * (uint32_t)sub);
        if (!t) return 0;
        return t + 4 * remap;
    }
    *global = 1;
    if (id < 0x7D0)
        return 0x261570 + 4 * (uint32_t)(id - 0x5DC);
    return 0;
}

typedef struct {
    int k, tick, note, vel, prog, length, depth;
    long at, target;
} sev;

/* 001152D8's event loop over one trigger script (export_sfx_registry.script_events) */
static int script_events(unsup *u, const ab_sfx_bank *bk, long position, sev **out, int *nout)
{
    ab_ctx *c = u->c;
    const uint8_t *data = bk->cont->data.p;
    long len = (long)bk->cont->data.n, start = position, end = position + 0x1000 < len ? position + 0x1000 : len;
    int cap = 16, n = 0, running = -1, tick = 0;
    int64_t acc = 0;
    sev *ev = ab_alloc(c, sizeof *ev * (size_t)cap);
    long *first_at = ab_alloc(c, sizeof(long) * 0x1001);
    int64_t *first_acc = ab_alloc(c, sizeof(int64_t) * 0x1001);
    int nfirst = 0;
#define D(i) ((i) < len ? (int)data[i] : (ab_fail(c, "%s: script read past the container", bk->cont->name), 0))
    while (position < end) {
        long at = position;
        int seen = 0;
        for (int i = 0; i < nfirst; i++)
            if (first_at[i] == at) { seen = 1; break; }
        if (!seen && nfirst < 0x1001) {
            first_at[nfirst] = at;
            first_acc[nfirst++] = acc;
        }
        if (D(position) & 0x80) {
            running = D(position);
            position++;
        }
        if (running < 0) { u->reason = "script"; u->detail = "no status"; return 1; }
        if (n + 1 >= cap) {
            cap *= 2;
            ev = ab_realloc(c, ev, sizeof *ev * (size_t)cap);
        }
        sev *e = &ev[n];
        memset(e, 0, sizeof *e);
        e->tick = tick;
        e->at = -1;
        if (running == 0xFF) {
            if (!(position + 1 < len && data[position] == 0x2F && data[position + 1] == 0x00)) {
                u->reason = "script";
                u->detail = ab_fmt(c, "unsupported meta 0x%02X", D(position));
                return 1;
            }
            e->k = K_END;
            n++;
            *out = ev;
            *nout = n;
            return 0;
        }
        if ((running & 0xF0) == 0xA0) {
            if (position + 3 > len) ab_fail(c, "%s: script read past the container", bk->cont->name);
            e->k = K_VOICE;
            e->note = data[position];
            e->vel = data[position + 1];
            e->prog = data[position + 2];
            position += 3;
        } else if ((running & 0xF0) == 0xB0 && D(position) == 0x60) {
            if (position + 4 > len) ab_fail(c, "%s: script read past the container", bk->cont->name);
            int low = data[position + 1], high = data[position + 2], count = data[position + 3];
            if (count) { u->reason = "script"; u->detail = "a counted B0 60 loop"; return 1; }
            long target = start + (high << 8 | low);
            int hit = 0;
            for (int i = 0; i < n; i++)
                if (ev[i].at == target) { hit = 1; break; }
            if (!hit) { u->reason = "script"; u->detail = "a B0 60 target that is no event"; return 1; }
            int64_t facc = 0;
            for (int i = 0; i < nfirst; i++)
                if (first_at[i] == target) { facc = first_acc[i]; break; }
            if (facc) { u->reason = "script"; u->detail = "a B0 60 target off the tick grid"; return 1; }
            e->k = K_JUMP;
            e->at = at;
            e->target = target;
            n++;
            *out = ev;
            *nout = n;
            return 0;
        } else if ((running & 0xF0) == 0xB0 && (D(position) == 0x41 || D(position) == 0x07 || D(position) == 0x0A)) {
            if (position + 5 > len) ab_fail(c, "%s: script read past the container", bk->cont->name);
            int ctl = data[position];
            e->k = ctl == 0x41 ? K_PORT : ctl == 0x07 ? K_VOL : K_PAN;
            e->length = data[position + 1];
            e->depth = data[position + 2];
            e->prog = data[position + 3];
            e->note = data[position + 4];
            position += 5;
        } else if ((running & 0xF0) == 0xB0) {
            u->reason = "script";
            u->detail = ab_fmt(c, "unsupported controller 0x%02X", D(position));
            return 1;
        } else {
            u->reason = "script";
            u->detail = ab_fmt(c, "unsupported status 0x%02X", running);
            return 1;
        }
        e->at = at;
        n++;
        int64_t delta = 0;
        for (;;) {
            int byte = D(position);
            position++;
            delta = delta << 7 | (byte & 0x7F);
            if (!(byte & 0x80))
                break;
        }
        acc += delta << 12;
        while (acc > 0) {
            acc -= SEQ_TICK;
            tick++;
        }
    }
#undef D
    u->reason = "script";
    u->detail = "truncated";
    return 1;
}

static const int COEFS[5][2] = { {0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60} };

static void decode_blocks(const uint8_t *raw, size_t first, size_t count, int *h1, int *h2, int16_t *out)
{
    int hist1 = *h1, hist2 = *h2;
    size_t w = 0;
    for (size_t block = first; block < first + count; block++) {
        const uint8_t *f = raw + block * 16;
        int shift = f[0] & 0xF, pred = f[0] >> 4;
        int c1 = COEFS[pred][0], c2 = COEFS[pred][1];
        for (int i = 0; i < 28; i++) {
            int nib = f[2 + (i >> 1)] >> (4 * (i & 1)) & 0xF;
            if (nib > 7) nib -= 16;
            int v = (nib << (12 - shift)) + ((hist1 * c1 + hist2 * c2 + 32) >> 6);
            if (v < -32768) v = -32768;
            if (v > 32767) v = 32767;
            hist2 = hist1;
            hist1 = v;
            out[w++] = (int16_t)v;
        }
    }
    *h1 = hist1;
    *h2 = hist2;
}

/* sample_blocks + sample_pcm; 0 or 1 (unsupported) */
static int load_sample(unsup *u, const ab_sfx_bank *bk, uint32_t tone_sample, sample *s, uint32_t *offset_out)
{
    ab_ctx *c = u->c;
    const uint8_t *data = bk->cont->data.p;
    size_t len = bk->cont->data.n;
    size_t start = (size_t)bk->body + ((size_t)tone_sample << 3), end = start;
    long loop_start = -1;
    for (;;) {
        if (end + 16 > len)
            ab_fail(c, "%s: sample lacks an end flag", bk->cont->name);
        int flags = data[end + 1];
        if (flags & 4)
            loop_start = (long)((end - start) / 16);
        end += 16;
        if (flags & 1) {
            if (flags & 2) {
                if (loop_start < 0) { u->reason = "looping sample"; u->detail = "repeat without loop start"; return 1; }
            } else
                loop_start = -1;
            break;
        }
    }
    *offset_out = (uint32_t)start;
    if (!s)
        return 0;
    const uint8_t *raw = data + start;
    size_t blocks = (end - start) / 16;
    for (size_t b = 0; b < blocks; b++)
        if ((raw[b * 16] & 0xF) > 12 || raw[b * 16] >> 4 > 4) {
            u->reason = "script";
            u->detail = "ADPCM shift/filter outside 0..12/0..4";
            return 1;
        }
    s->adpcm = raw;
    s->adpcm_n = end - start;
    s->npcm = blocks * 28;
    s->pcm = ab_alloc(c, sizeof(int16_t) * (s->npcm + 1));
    int h1 = 0, h2 = 0;
    decode_blocks(raw, 0, blocks, &h1, &h2, s->pcm);
    s->loop_start = -1;
    if (loop_start >= 0) {
        size_t nb = blocks - (size_t)loop_start;
        s->nbody = nb * 28;
        s->body = ab_alloc(c, sizeof(int16_t) * (s->nbody + 1));
        int16_t *again = ab_alloc(c, sizeof(int16_t) * (s->nbody + 1));
        decode_blocks(raw, (size_t)loop_start, nb, &h1, &h2, s->body);
        decode_blocks(raw, (size_t)loop_start, nb, &h1, &h2, again);
        if (memcmp(again, s->body, sizeof(int16_t) * s->nbody)) {
            u->reason = "looping sample";
            u->detail = "loop body does not settle";
            return 1;
        }
        s->loop_start = loop_start * 28;
    }
    return 0;
}

static int32_t s32(int64_t v) { return (int32_t)(uint32_t)(uint64_t)v; }

/* audio_export.a0_pitch: 00117918's ladder at bend 0x40, then * 44100 / 48000 (C division) */
static int a0_pitch(ab_ctx *c, int center, int note, int fine)
{
    int64_t ladder;
    const int base = 0xD0;
    if (center <= note) {
        int d = note - center, index = (d % 12) * 16 + fine + base;
        ladder = s32((int64_t)ab_elf_u16(c, PITCH_LADDER + 2 * (uint32_t)index) << (d / 12));
    } else {
        int d = center - note, index = (12 - d % 12) * 16 + fine + base;
        ladder = ab_elf_u16(c, PITCH_LADDER + 2 * (uint32_t)index) >> (d / 12 + 1);
    }
    int64_t product = s32(ladder * 44100);
    int64_t q = (product < 0 ? -product : product) / 48000;
    return (int)(product < 0 ? -q : q);
}

static int volume_word(int64_t scalar, int byte)
{
    int64_t v = (scalar * byte * 0x1000) >> 19;
    return (int)((uint16_t)(uint64_t)v >> 1);
}

static const ab_sfx_scope *find_scope(const ab_sfx_scope *s, int n, int area, int sub)
{
    for (int i = 0; i < n; i++)
        if (s[i].area == area && s[i].sub == sub)
            return &s[i];
    return NULL;
}

static void resolve(ab_ctx *c, const ab_sfx_scope *scopes, int nscopes, int id, int area, int sub,
                    samples *S, entry *e)
{
    memset(e, 0, sizeof *e);
    e->id = id;
    int global = 0;
    uint32_t record = sound_record(c, id, area, sub, &global);
    e->scope[0] = area;
    e->scope[1] = sub;
    if (!record) {
        e->state = ST_ABSENT;
        e->note = "001FB9F0 returns -1 (remap FF / null table)";
        return;
    }
    const uint8_t *r = ab_elf_va(c, record, 4);
    int group = (int8_t)r[0], bank_index = (int8_t)r[1], sgroup = (int8_t)r[2], sindex = (int8_t)r[3];
    if (global && group == 1)
        e->scope[0] = e->scope[1] = -1;
    e->has_record = 1;
    e->record[0] = group;
    e->record[1] = bank_index;
    e->record[2] = sgroup;
    e->record[3] = sindex;
    e->record_address = record;
    unsup u = { c, NULL, NULL };
    const ab_sfx_scope *b = find_scope(scopes, nscopes, area, sub);
    if (!b)
        ab_fail(c, "scope (%d, %d) is not bound", area, sub);
    int nb = group >= 0 && group < AB_SFX_GROUPS ? b->ngroup[group] : 0;
    if (!(0 <= bank_index && bank_index < nb)) {
        for (int i = 0; i < b->nrefused; i++)
            if (b->refused_g[i] == group && b->refused_i[i] == bank_index) {
                e->state = ST_ABSENT;
                e->note = ab_fmt(c, "00119EA0 returns -1 (%s)", b->refused_why[i]);
                return;
            }
        u.reason = "unbound bank";
        u.detail = ab_fmt(c, "group %d bank %d", group, bank_index);
        goto unsupported;
    }
    const ab_sfx_bank *bank = &b->groups[group][bank_index];
    int64_t position = bank_script(c, bank, sgroup, sindex);
    if (position < 0) {
        e->state = ST_ABSENT;
        e->note = "00119EA0 returns -1 (no script)";
        return;
    }
    sev *ev;
    int nev;
    if (script_events(&u, bank, (long)position, &ev, &nev))
        goto unsupported;
    uint32_t hd = bank->hd;
    int64_t state = (int64_t)hd + bu32(c, bank, hd + 0x20);
    int64_t programs = (int64_t)hd + bu32(c, bank, hd + 0x24);
    int64_t velocities = (int64_t)hd + bu32(c, bank, hd + 0x14);
    unsigned master = bu8(c, bank, state);
    static const int J[3] = { 3, 0xC, 0xE };
    for (int t = 0; t < 48; t++)
        for (int j = 0; j < 3; j++)
            if (bu8(c, bank, state + 0x10 + 16 * t + J[j]) != bu8(c, bank, state + 0x10 + J[j])) {
                u.reason = "track defaults";
                u.detail = "";
                goto unsupported;
            }
    unsigned ch3 = bu8(c, bank, state + 0x10 + 3), ch14 = bu8(c, bank, state + 0x10 + 14);
    sop *out = ab_alloc(c, sizeof *out * (size_t)(nev + 1));
    int nout = 0;
    long loop = ev[nev - 1].k == K_JUMP ? ev[nev - 1].target : -2;
    int loop_row = -1;
    for (int i = 0; i < nev; i++) {
        sev *x = &ev[i];
        if (x->at == loop || (loop == -2 && x->k == K_END))
            loop_row = nout;
        sop *o = &out[nout];
        memset(o, 0, sizeof *o);
        o->tick = x->tick;
        o->at = x->at;
        if (x->k == K_JUMP) {
            int cnt = 0;
            for (int k = 0; k < (loop_row < 0 ? nout : loop_row); k++)
                cnt += out[k].op != 0;
            o->k = K_JUMP;
            o->op = OP_JUMP;
            o->length = cnt;
            nout++;
            continue;
        }
        if (x->k == K_END) {
            o->k = K_END;
            o->op = OP_END;
            nout++;
            continue;
        }
        if (x->k == K_PORT || x->k == K_VOL || x->k == K_PAN) {
            o->k = x->k;
            o->op = x->k == K_PORT ? OP_PORTAMENTO : x->k == K_VOL ? OP_VOLUME : OP_PAN;
            o->note = x->note;
            o->prog = x->prog;
            o->length = x->length;
            o->depth = x->depth;
            nout++;
            continue;
        }
        if (x->vel == 0) {
            o->k = K_KEYOFF;
            o->op = OP_KEY_OFF;
            o->note = x->note;
            o->prog = x->prog;
            nout++;
            continue;
        }
        int64_t program = programs + bu16(c, bank, state + 0x312 + 2 * x->prog);
        if (program != programs + bu16(c, bank, programs + 2 + 2 * x->prog))
            ab_fail(c, "%s: program table and state table disagree", bank->cont->name);
        int slot = x->note - (int)bu8(c, bank, program + 6);
        if (slot < 0) {
            o->k = K_NOVOICE;
            o->note = x->note;
            nout++;
            continue;
        }
        int64_t tone_at = program + 8 + 16 * slot;
        uint8_t tone[16];
        for (int k = 0; k < 16; k++)
            tone[k] = (uint8_t)bu8(c, bank, tone_at + k);
        int flags = tone[15];
        if (tone[10]) { u.reason = "sweep volume"; u.detail = ab_fmt(c, "tone +0x0A %d", tone[10]); goto unsupported; }
        if (flags & 0x20) { u.reason = "modulation"; u.detail = ab_fmt(c, "tone flags 0x%x", flags); goto unsupported; }
        if (flags & 0x02) { u.reason = "noise"; u.detail = ab_fmt(c, "tone flags 0x%x", flags); goto unsupported; }
        int fine = (int8_t)tone[3];
        int pitch = a0_pitch(c, tone[2], x->note, fine);
        if (!(0 < pitch && pitch <= 0x3FFF)) { u.reason = "pitch range"; u.detail = ab_fmt(c, "%d", pitch); goto unsupported; }
        int velocity = (int)bu8(c, bank, velocities + x->vel + 2);
        int64_t product = (int64_t)ch14 * ch3 * tone[11] * bu8(c, bank, program + 1) * master;
        int64_t scalar = (product * velocity) >> 27;
        int pan = ab_elf_u16(c, PAN_TABLE + 2 * (uint32_t)(tone[12] >> 2));
        int tone_sample = tone[4] | tone[5] << 8;
        uint32_t offset;
        if (load_sample(&u, bank, (uint32_t)tone_sample, NULL, &offset))
            goto unsupported;
        int si = sample_find(S, bank->cont->name, offset);
        int looped;
        if (si < 0) {
            sample tmp;
            memset(&tmp, 0, sizeof tmp);
            if (load_sample(&u, bank, (uint32_t)tone_sample, &tmp, &offset))
                goto unsupported;
            tmp.name = bank->cont->name;
            tmp.offset = offset;
            if (S->n == S->cap) {
                S->cap = S->cap ? S->cap * 2 : 256;
                S->v = ab_realloc(c, S->v, sizeof(sample) * (size_t)S->cap);
            }
            if ((S->n + 1) * 2 > S->nslot)
                ab_fail(c, "sample table full");
            S->v[S->n] = tmp;
            S->slot[-1 - si] = ++S->n;
            si = S->n - 1;
        }
        looped = S->v[si].loop_start >= 0;
        o->k = K_VOICE;
        o->op = OP_KEY_ON;
        o->note = x->note;
        o->velocity = x->vel;
        o->prog = x->prog;
        o->program = (uint32_t)program;
        o->tone_at = (uint32_t)tone_at;
        o->center = tone[2];
        o->fine = fine;
        o->range = tone[13];
        o->alloc = tone[0];
        o->priority = tone[1];
        o->pitch = pitch;
        o->scalar = scalar;
        o->pan = pan;
        o->pan_level = tone[12];
        o->level = velocity;
        o->product = product;
        o->adsr1 = tone[6] | tone[7] << 8;
        o->adsr2 = tone[8] | tone[9] << 8;
        o->flags = flags;
        o->sustained = flags & 1;
        o->tone_sample = tone_sample;
        o->sample = si;
        o->loops = looped;
        o->left = volume_word(scalar, pan >> 8);
        o->right = volume_word(scalar, pan & 0xFF);
        nout++;
    }
    {
        int keyons = 0, slide = 0, pan_slide = 0, nops = 0;
        for (int i = 0; i < nout; i++) {
            keyons += out[i].op == OP_KEY_ON;
            slide |= out[i].op == OP_VOLUME;
            pan_slide |= out[i].op == OP_PAN;
            nops += out[i].op != 0;
        }
        if (!keyons) { u.reason = "no voice"; u.detail = ""; goto unsupported; }
        for (int i = 0; i < nout; i++)
            if (out[i].op == OP_KEY_ON) {
                out[i].slide = slide;
                out[i].pan_slide = pan_slide;
            }
        if (nops > OP_MAX) { u.reason = "script"; u.detail = ab_fmt(c, "more than %d operations", OP_MAX); goto unsupported; }
    }
    e->state = ST_AUDIBLE;
    e->bank_name = bank->cont->name;
    e->bank_row = bank->row;
    e->bank_header = hd;
    e->script_offset = (long)position;
    e->ops = out;
    e->nops_all = nout;
    return;
unsupported:
    e->state = ST_UNSUPPORTED;
    e->reason = u.reason;
    e->detail = u.detail;
}

/* ---- json.dumps(indent=1), streamed ---------------------------------------------------------------- */

typedef struct {
    ab_buf *b;
    int depth;
    int first[16];
} jw;

static void jw_item(jw *w)
{
    if (!w->first[w->depth])
        ab_put_u8(w->b, ',');
    w->first[w->depth] = 0;
    ab_put_u8(w->b, '\n');
    for (int i = 0; i < w->depth; i++)
        ab_put_u8(w->b, ' ');
}

static void jw_str_raw(jw *w, const char *s)
{
    ab_put_u8(w->b, '"');
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p == '"' || *p == '\\') {
            ab_put_u8(w->b, '\\');
            ab_put_u8(w->b, *p);
        } else if (*p == '\n')
            ab_puts(w->b, "\\n");
        else if (*p < 0x20 || *p >= 0x7F)
            ab_printf(w->b, "\\u%04x", *p);
        else
            ab_put_u8(w->b, *p);
    }
    ab_put_u8(w->b, '"');
}

static void jw_key(jw *w, const char *k)
{
    jw_item(w);
    jw_str_raw(w, k);
    ab_puts(w->b, ": ");
}

static void jw_open(jw *w, char ch)
{
    ab_put_u8(w->b, (uint8_t)ch);
    w->first[++w->depth] = 1;
}

static void jw_close(jw *w, char ch)
{
    int empty = w->first[w->depth];
    w->depth--;
    if (!empty) {
        ab_put_u8(w->b, '\n');
        for (int i = 0; i < w->depth; i++)
            ab_put_u8(w->b, ' ');
    }
    ab_put_u8(w->b, (uint8_t)ch);
}

static void kint(jw *w, const char *k, int64_t v) { jw_key(w, k); ab_printf(w->b, "%lld", (long long)v); }
static void kstr(jw *w, const char *k, const char *v) { jw_key(w, k); jw_str_raw(w, v); }
static void kbool(jw *w, const char *k, int v) { jw_key(w, k); ab_puts(w->b, v ? "true" : "false"); }
static void kscope(jw *w, const char *k, const int *s)
{
    jw_key(w, k);
    jw_open(w, '[');
    for (int i = 0; i < 2; i++) { jw_item(w); ab_printf(w->b, "%d", s[i]); }
    jw_close(w, ']');
}

static void write_op(jw *w, const sop *o)
{
    static const char *const KIND[] = { "voice", "end", "jump", "portamento", "volume", "pan", "key-off",
                                        "no voice (note below program)" };
    jw_item(w);
    jw_open(w, '{');
    kstr(w, "kind", KIND[o->k]);
    switch (o->k) {
    case K_JUMP:
        kint(w, "op", o->op); kint(w, "tick", o->tick); kint(w, "length", o->length);
        break;
    case K_END:
        kint(w, "op", o->op); kint(w, "tick", o->tick);
        break;
    case K_PORT: case K_VOL: case K_PAN:
        kint(w, "tick", o->tick); kint(w, "note", o->note); kint(w, "prog", o->prog);
        kint(w, "length", o->length); kint(w, "depth", o->depth); kint(w, "at", o->at); kint(w, "op", o->op);
        break;
    case K_KEYOFF:
        kint(w, "op", o->op); kint(w, "tick", o->tick); kint(w, "note", o->note); kint(w, "prog", o->prog);
        break;
    case K_NOVOICE:
        kint(w, "tick", o->tick); kint(w, "note", o->note);
        break;
    default:
        kint(w, "op", o->op); kint(w, "tick", o->tick); kint(w, "note", o->note);
        kint(w, "velocity", o->velocity); kint(w, "prog", o->prog); kint(w, "program_offset", o->program);
        kint(w, "tone_offset", o->tone_at); kint(w, "center", o->center); kint(w, "fine", o->fine);
        kint(w, "range", o->range); kint(w, "alloc", o->alloc); kint(w, "priority", o->priority);
        kint(w, "pitch", o->pitch); kint(w, "scalar", o->scalar); kint(w, "pan", o->pan);
        kint(w, "pan_level", o->pan_level); kint(w, "level", o->level); kint(w, "product", o->product);
        kint(w, "adsr1", o->adsr1); kint(w, "adsr2", o->adsr2); kint(w, "flags", o->flags);
        kbool(w, "reverb", o->flags & 0x80); kbool(w, "sustained", o->sustained);
        kint(w, "tone_sample", o->tone_sample); kint(w, "sample", o->sample); kbool(w, "loops", o->loops);
        jw_key(w, "unit_words");
        jw_open(w, '[');
        jw_item(w); ab_printf(w->b, "%d", o->left);
        jw_item(w); ab_printf(w->b, "%d", o->right);
        jw_close(w, ']');
        kbool(w, "slide", o->slide); kbool(w, "pan_slide", o->pan_slide);
    }
    jw_close(w, '}');
}

static void write_entry(jw *w, const entry *e)
{
    jw_item(w);
    jw_open(w, '{');
    kint(w, "id", e->id);
    if (!e->has_record) {
        kint(w, "state", e->state);
        kscope(w, "scope", e->scope);
        kstr(w, "note", e->note);
        jw_close(w, '}');
        return;
    }
    kscope(w, "scope", e->scope);
    jw_key(w, "record");
    jw_open(w, '[');
    for (int i = 0; i < 4; i++) { jw_item(w); ab_printf(w->b, "%d", e->record[i]); }
    jw_close(w, ']');
    kint(w, "record_address", e->record_address);
    kint(w, "state", e->state);
    if (e->state == ST_ABSENT)
        kstr(w, "note", e->note);
    else if (e->state == ST_UNSUPPORTED) {
        kstr(w, "reason", e->reason);
        kstr(w, "detail", e->detail);
    } else {
        kstr(w, "bank", ab_fmt(w->b->c, "%s#row%d", e->bank_name, e->bank_row));
        kint(w, "bank_header", e->bank_header);
        kint(w, "bank_handle_group", e->record[0]);
        kint(w, "script_offset", e->script_offset);
        jw_key(w, "events");
        jw_open(w, '[');
        for (int i = 0; i < e->nops_all; i++)
            write_op(w, &e->ops[i]);
        jw_close(w, ']');
    }
    jw_close(w, '}');
}

/* ---- the export -------------------------------------------------------------------------------------- */

static int entry_cmp(const void *a, const void *b)
{
    const entry *x = a, *y = b;
    if (x->scope[0] != y->scope[0]) return x->scope[0] < y->scope[0] ? -1 : 1;
    if (x->scope[1] != y->scope[1]) return x->scope[1] < y->scope[1] ? -1 : 1;
    return (x->id > y->id) - (x->id < y->id);
}

static int has_global(const entry *v, int n, int id)
{
    for (int i = 0; i < n; i++)
        if (v[i].id == id && v[i].scope[0] == -1 && v[i].scope[1] == -1)
            return 1;
    return 0;
}

static void put_le16s(ab_buf *b, const int16_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++)
        ab_put_u16(b, (uint16_t)p[i]);
}

void ab_sfx_export(ab_ctx *c, const char *dir, const ab_sfx_scope *scopes, int nscopes,
                   const ab_sfx_scene *scenes, int nscenes, const ab_sfx_census *census,
                   const char *census_note, ab_sfx_result *res)
{
    samples S;
    memset(&S, 0, sizeof S);
    S.nslot = 1 << 16;
    S.slot = ab_alloc(c, sizeof(int) * (size_t)S.nslot);
    int cap = 1024, n = 0;
    entry *E = ab_alloc(c, sizeof *E * (size_t)cap);
    /* the global entries seen, by id (a global entry is exported once) */
    uint8_t *gseen = ab_alloc(c, 0x8000);
    for (int s = 0; s < nscenes; s++)
        for (int k = 0; k < scenes[s].n; k++) {
            if (n == cap) {
                cap *= 2;
                E = ab_realloc(c, E, sizeof *E * (size_t)cap);
            }
            resolve(c, scopes, nscopes, scenes[s].ids[k], scenes[s].area, scenes[s].sub, &S, &E[n]);
            if (E[n].scope[0] == -1 && E[n].scope[1] == -1) {
                int id = E[n].id & 0x7FFF;
                if (gseen[id] && has_global(E, n, E[n].id))
                    continue;
                gseen[id] = 1;
            }
            n++;
        }
    /* the AREA11 revisit: 0x44E in (11, 0) */
    if (find_scope(scopes, nscopes, 11, 0)) {
        int present = 0;
        for (int i = 0; i < n; i++)
            if (E[i].id == 0x44E && ((E[i].scope[0] == -1 && E[i].scope[1] == -1) ||
                                     (E[i].scope[0] == 11 && E[i].scope[1] == 0)))
                present = 1;
        if (!present) {
            if (n == cap)
                E = ab_realloc(c, E, sizeof *E * (size_t)++cap);
            resolve(c, scopes, nscopes, 0x44E, 11, 0, &S, &E[n++]);
        }
        /* GLOBAL_IDS: every global id (0..0x3E7, 0x5DC..0x7CF) whose record names group 1, once,
           through (11, 0)'s binding, after every other entry */
        for (int id = 0; id < 0x7D0; id++) {
            if (id == 0x3E8)
                id = 0x5DC;
            int global = 0;
            uint32_t record = sound_record(c, id, 11, 0, &global);
            if (!record || (int8_t)ab_elf_va(c, record, 1)[0] != 1 || has_global(E, n, id))
                continue;
            if (n == cap) {
                cap *= 2;
                E = ab_realloc(c, E, sizeof *E * (size_t)cap);
            }
            resolve(c, scopes, nscopes, id, 11, 0, &S, &E[n++]);
        }
    }
    qsort(E, (size_t)n, sizeof *E, entry_cmp);

    int any_pan = 0;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < E[i].nops_all; k++)
            any_pan |= E[i].ops[k].op == OP_PAN;
    ab_buf blob;
    ab_buf_init(&blob, c);
    ab_put(&blob, "EMSR", 4);
    ab_put_u32(&blob, 2);
    ab_put_u32(&blob, (uint32_t)S.n);
    ab_put_u32(&blob, (uint32_t)n);
    ab_put_u32(&blob, LADDER_COUNT);
    ab_put_u32(&blob, any_pan ? PAN_COUNT : 0);
    for (uint32_t i = 0; i < LADDER_COUNT; i++)
        ab_put_u16(&blob, ab_elf_u16(c, PITCH_LADDER + 2 * i));
    if (any_pan)
        for (uint32_t i = 0; i < PAN_COUNT; i++)
            ab_put_u16(&blob, ab_elf_u16(c, PAN_TABLE + 2 * i));
    for (int i = 0; i < n; i++) {
        const entry *e = &E[i];
        int nops = 0;
        for (int k = 0; k < e->nops_all; k++)
            nops += e->ops[k].op != 0;
        ab_put_u32(&blob, (uint32_t)e->id);
        ab_put_i16(&blob, e->scope[0]);
        ab_put_i16(&blob, e->scope[1]);
        ab_put_u8(&blob, (unsigned)e->state);
        ab_put_u8(&blob, (unsigned)nops);
        ab_put_u16(&blob, e->reason ? (unsigned)reason_code(e->reason) : 0);
        ab_put_u16(&blob, e->state == ST_AUDIBLE ? (unsigned)((e->record[0] << 8 | e->record[1]) & 0xFFFF) : 0);
        ab_put_u16(&blob, 0);
        for (int k = 0; k < e->nops_all; k++) {
            const sop *o = &e->ops[k];
            if (!o->op)
                continue;
            int length = o->length, depth = o->depth;
            uint32_t tail = 0;
            if (o->op == OP_KEY_ON && o->slide) {
                if (!(0 < o->product && o->product < (1ll << 40) && ((o->product * o->level) >> 27) == o->scalar))
                    ab_fail(c, "sound 0x%x: slide product out of range", e->id);
                length = o->level;
                depth = (int)(o->product >> 32);
                tail = (uint32_t)(o->product & 0xFFFFFFFF);
            }
            if (o->tick > 0xFFFF || o->scalar < 0 || o->scalar > 0xFFFFFFFFll)
                ab_fail(c, "sound 0x%x: an operation field out of range", e->id);
            ab_put_u16(&blob, (unsigned)o->tick);
            ab_put_u8(&blob, (unsigned)o->op);
            ab_put_u8(&blob, (unsigned)o->note);
            ab_put_u8(&blob, (unsigned)o->prog);
            ab_put_u8(&blob, (unsigned)o->flags);
            ab_put_u16(&blob, (unsigned)o->sample);
            ab_put_u16(&blob, (unsigned)o->pitch);
            ab_put_u16(&blob, (unsigned)o->pan);
            ab_put_u32(&blob, (uint32_t)o->scalar);
            ab_put_u16(&blob, (unsigned)o->adsr1);
            ab_put_u16(&blob, (unsigned)o->adsr2);
            ab_put_u8(&blob, (unsigned)o->center);
            ab_put_u8(&blob, (unsigned)(uint8_t)(int8_t)o->fine);
            ab_put_u8(&blob, (unsigned)o->range);
            ab_put_u8(&blob, (unsigned)o->alloc);
            ab_put_u8(&blob, (unsigned)o->priority);
            ab_put_u8(&blob, (unsigned)length);
            ab_put_u8(&blob, (unsigned)depth);
            ab_put_u8(&blob, o->pan_slide ? (unsigned)o->pan_level : 0);
            ab_put_u32(&blob, tail);
        }
    }
    for (int i = 0; i < S.n; i++) {
        const sample *s = &S.v[i];
        ab_put_u32(&blob, (uint32_t)s->npcm);
        ab_put_u32(&blob, s->loop_start < 0 ? 0xFFFFFFFFu : (uint32_t)s->loop_start);
        put_le16s(&blob, s->pcm, s->npcm);
        if (s->loop_start >= 0) {
            if (s->nbody != s->npcm - (size_t)s->loop_start)
                ab_fail(c, "sample %d: loop body length", i);
            put_le16s(&blob, s->body, s->nbody);
        }
    }
    ab_write_buf(c, ab_fmt(c, "%s/sfx_registry.emsr", dir), &blob);
    char *sha = ab_sha256_hex(c, blob.p, blob.n);

    /* the report */
    ab_buf rb;
    ab_buf_init(&rb, c);
    jw w;
    memset(&w, 0, sizeof w);
    w.b = &rb;
    jw_open(&w, '{');
    kstr(&w, "elf_sha256", "ee052236783e7d3e865754d3ff9fee71290addeb7d146c86caa7ff2724d1e17a");  /* the pinned boot ELF's sha256 */
    kstr(&w, "format", "EMSR v2 (see docs/SFX_PITCH.md)");
    kstr(&w, "sequencer_tick", ab_fmt(c, "%d (0x1E0000/60), 8 delta units per tick", SEQ_TICK));
    jw_key(&w, "bindings");
    jw_open(&w, '{');
    for (int i = 0; i < nscopes; i++)
        kstr(&w, ab_fmt(c, "%d.%d", scopes[i].area, scopes[i].sub), scopes[i].binding);
    jw_close(&w, '}');
    jw_key(&w, "refused_slots");
    jw_open(&w, '{');
    for (int i = 0; i < nscopes; i++) {
        if (!scopes[i].nrefused)
            continue;
        jw_key(&w, ab_fmt(c, "%d.%d", scopes[i].area, scopes[i].sub));
        jw_open(&w, '{');
        for (int k = 0; k < scopes[i].nrefused; k++)
            kstr(&w, ab_fmt(c, "%d.%d", scopes[i].refused_g[k], scopes[i].refused_i[k]), scopes[i].refused_why[k]);
        jw_close(&w, '}');
    }
    jw_close(&w, '}');
    jw_key(&w, "ladder");
    jw_open(&w, '{');
    kint(&w, "address", PITCH_LADDER);
    kint(&w, "count", LADDER_COUNT);
    jw_close(&w, '}');
    jw_key(&w, "samples");
    jw_open(&w, '[');
    for (int i = 0; i < S.n; i++) {
        const sample *s = &S.v[i];
        jw_item(&w);
        jw_open(&w, '{');
        kint(&w, "index", i);
        kstr(&w, "container", s->name);
        kint(&w, "offset", s->offset);
        kint(&w, "adpcm_bytes", (int64_t)s->adpcm_n);
        kstr(&w, "adpcm_sha256", ab_sha256_hex(c, s->adpcm, s->adpcm_n));
        kint(&w, "source_frames", (int64_t)s->npcm);
        jw_key(&w, "loop_start");
        if (s->loop_start < 0)
            ab_puts(&rb, "null");
        else
            ab_printf(&rb, "%ld", s->loop_start);
        jw_close(&w, '}');
    }
    jw_close(&w, ']');
    jw_key(&w, "entries");
    jw_open(&w, '[');
    for (int i = 0; i < n; i++)
        write_entry(&w, &E[i]);
    jw_close(&w, ']');
    jw_key(&w, "census");
    jw_open(&w, '{');
    if (!census) {
        int sc[2] = { scenes[0].area, scenes[0].sub };
        kscope(&w, "scope", sc);
        kstr(&w, "note", census_note);
    } else {
        int sc[2] = { census->area, census->sub };
        kscope(&w, "scope", sc);
        kint(&w, "ids", census->n);
        /* exported: the entries of the census scope or global, the last one per id */
        int *row = ab_alloc(c, sizeof(int) * 0x8000);
        for (int i = 0; i < 0x8000; i++)
            row[i] = -1;
        for (int i = 0; i < n; i++)
            if ((E[i].scope[0] == -1 && E[i].scope[1] == -1) ||
                (E[i].scope[0] == census->area && E[i].scope[1] == census->sub))
                row[E[i].id & 0x7FFF] = i;
        uint8_t *preset = ab_alloc(c, (size_t)census->n + 1);
        for (int k = 0; k < census->n; k++) {
            int id = census->ids[k], in_scope = 0, anywhere = 0;
            for (int p = 0; p < census->npresets; p++)
                for (int q = 0; q < census->presets[p].n; q++)
                    if (census->presets[p].ids[q] == id) {
                        anywhere = 1;
                        if (census->presets[p].area == census->area && census->presets[p].sub == census->sub)
                            in_scope = 1;
                    }
            int r = row[id & 0x7FFF];
            if (r < 0)
                ab_fail(c, "census id 0x%x was not exported", id);
            preset[k] = (uint8_t)(in_scope || (anywhere && E[r].scope[0] == -1 && E[r].scope[1] == -1));
        }
        jw_key(&w, "added");
        jw_open(&w, '[');
        for (int k = 0; k < census->n; k++)
            if (!preset[k]) { jw_item(&w); ab_printf(&rb, "%d", census->ids[k]); }
        jw_close(&w, ']');
        jw_key(&w, "rows");
        jw_open(&w, '[');
        for (int k = 0; k < census->n; k++) {
            const entry *e = &E[row[census->ids[k] & 0x7FFF]];
            jw_item(&w);
            jw_open(&w, '{');
            kint(&w, "id", census->ids[k]);
            kbool(&w, "preset", preset[k]);
            kint(&w, "state", e->state);
            kscope(&w, "scope", e->scope);
            jw_key(&w, "reason");
            if (e->reason)
                jw_str_raw(&w, e->reason);
            else
                ab_puts(&rb, "null");
            jw_close(&w, '}');
        }
        jw_close(&w, ']');
    }
    jw_close(&w, '}');
    kstr(&w, "registry_sha256", sha);
    jw_key(&w, "boundaries");
    jw_open(&w, '[');
    static const char *const B[] = { "SPU2 ADSR stepping is a documented-semantics hardware model",
                                     "reverb routing (all SFX tracks set the effect mask) is dry",
                                     "linear interpolation, not SPU2 Gaussian",
                                     "sequencer tick converted at the NTSC field rate 60000/1001" };
    for (int i = 0; i < 4; i++) { jw_item(&w); jw_str_raw(&w, B[i]); }
    jw_close(&w, ']');
    jw_close(&w, '}');
    ab_put_u8(&rb, '\n');
    ab_write_buf(c, ab_fmt(c, "%s/sfx_registry.json", dir), &rb);

    if (res) {
        memset(res, 0, sizeof *res);
        res->registry_sha256 = sha;
        res->nsamples = S.n;
        for (int i = 0; i < n; i++) {
            res->counts[E[i].state]++;
            if (E[i].state != ST_UNSUPPORTED)
                continue;
            int k = 0;
            while (k < res->nreasons && strcmp(res->reason[k], E[i].reason))
                k++;
            if (k == res->nreasons) {
                if (k >= 16)
                    ab_fail(c, "too many unsupported reasons");
                res->reason[res->nreasons++] = E[i].reason;
            }
            res->reason_n[k]++;
        }
    }
}
