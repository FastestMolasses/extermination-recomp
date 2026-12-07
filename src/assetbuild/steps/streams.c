/* streams / streams_final: the stream cue tables and every used sector extent of MUSIC.DAT and
 * VOICE.DAT (tools/export_streams.py): streams/streams.emst and its report streams.json. */
#include "../ab.h"
#include "../ab_audio.h"
#include "spawn.h"

#define SECTOR 2048u
#define MUSIC_ROWS 68
#define VOICE_ROWS 179
#define MUSIC_TABLE 0x25DD30u
#define VOICE_TABLE 0x25E170u
#define STREAM_TABLE 0x26EC60u
#define HEADER 0xA8

static const int SEL_AREAS[] = { 11, 1, 0, 2, 4, 0x16, 6, 0x0D, 0x0F, 3, 0x13, 8, 7, 0x0E, 0x11, 0x10, 0x14, 0x15, 0x12 };
static const int SPAWN_AREAS[] = { 1, 4, 6, 0x0D, 0x0F, 3, 0x13, 0x16, 8, 7, 0x0E, 0x11, 0x10, 0x14, 0x15, 0x12 };
static const struct { int table; const char *area; } MESSAGE_TABLES[] = {
    { 2, "AREA01" }, { 1, "AREA00" }, { 3, "AREA02" }, { 5, "AREA04" }, { 7, "AREA06" }, { 14, "AREA13" },
    { 0x10, "AREA15" }, { 4, "AREA03" }, { 0x14, "AREA19" }, { 9, "AREA08" }, { 8, "AREA07" }, { 0x0F, "AREA14" },
    { 0x12, "AREA17" }, { 0x11, "AREA16" }, { 0x15, "AREA20" }, { 0x16, "AREA21" },
};
static const struct { int cue; const char *why; } MUSIC_EXTRA[] = {
    { 25, "001FAE70 AREA11 selection (captured D_00282178[0] = 25)" },
    { 0x18, "001FAE70 override cue (D_008104E4 == 1)" },
    { 0x1B, "game over 001FA790(0, 0x1B)" },
    { 13, "AREA01 sub-0 spawn selection (also captured at the AREA11 exit)" },
    { 22, "AREA01 sub-1 spawn selection (spawn music word 0x9600)" },
    { 20, "AREA01 overlay 00826BA0, script 0082BAD0 completion: 001FB0B0(20)" },
    { 0x13, "AREA02 overlay 0x823980 (switch [31]), script 0x826780 completion: 001FA790(0, 0x13)" },
    { 0xF, "AREA04 overlay 0x823B90 (the director [1]), after the arrival script 0x8275A0: 001FB0B0(0xF)" },
    { 9, "AREA07 overlay 0x823C20, AREA08 0x824870, the second terminal: 001FB0B0(9)" },
    { 0x11, "AREA08 overlay 0x824460, script 0x825AA0 op09: 001FA790(0, 0x11)" },
    { 0x12, "AREA13 overlay 0x824520 ([44] step 3), +5 3: 001FA790(0, 0x12)" },
    { 0xB, "AREA17 overlay 0x823BA0 ([30]): 001FB0B0(0xB) at the arrival script 0x826A20's end or its skip" },
    { 0x15, "AREA06 overlay 0x825E20 (sub 1 entry 3, out of AREA16: g67), after its script 0x8276C0: 001FB0B0(0x15)" },
    { 0xC, "AREA21 overlay 0x826310 ([43] / [44], +3 0), at the end of script 0x82B5E0: 001FB0B0(0xC) "
           "(g77: the Origin fight's start)" },
};

typedef struct { const char *why[512]; } cuemap;   /* cue -> first reason (setdefault) */

static void setdefault(cuemap *m, int cue, const char *why)
{
    if (cue >= 0 && cue < 512 && !m->why[cue])
        m->why[cue] = why;
}

static int32_t s32(ab_ctx *c, uint32_t a) { return (int32_t)ab_elf_u32(c, a); }

static void cue_list(ab_ctx *c, cuemap *music, cuemap *voice)
{
    int index, terminated = 0;
    for (index = 0; index < 512; index++) {
        uint32_t a = STREAM_TABLE + 16 * (uint32_t)index;
        int32_t area = s32(c, a), trigger = s32(c, a + 8), cue = s32(c, a + 12);
        if (area == -1) {
            terminated = 1;
            break;
        }
        for (size_t k = 0; k < sizeof SEL_AREAS / sizeof SEL_AREAS[0]; k++)
            if (SEL_AREAS[k] == area) {
                setdefault(music, cue, ab_fmt(c, "D_0026EC60 row %d: area %d, trigger 0x%x", index, area, (unsigned)trigger));
                break;
            }
    }
    if (!terminated)
        ab_fail(c, "D_0026EC60 has no terminator");
    for (size_t k = 0; k < sizeof MUSIC_EXTRA / sizeof MUSIC_EXTRA[0]; k++)
        setdefault(music, MUSIC_EXTRA[k].cue, MUSIC_EXTRA[k].why);
    spawn_t s;
    spawn_walk(c, &s);
    for (size_t k = 0; k < sizeof SPAWN_AREAS / sizeof SPAWN_AREAS[0]; k++) {
        int area = SPAWN_AREAS[k];
        if (!s.have[area])
            ab_fail(c, "spawn area 0x%x missing", area);
        for (int room = 0; room < s.nrooms[area]; room++) {
            uint32_t entries = s.rooms[area][room], end = 0;
            for (int i = 0; i < s.nstarts; i++)
                if (s.starts[i] > entries) {
                    end = s.starts[i];
                    break;
                }
            if (!end)
                end = s.floor < 0x24D650u ? s.floor : 0x24D650u;
            for (uint32_t entry = 0; entry < (end - entries) / 0x30; entry++) {
                uint32_t word = ab_elf_u32(c, entries + 0x30 * entry + 0x1C);
                int cue = (int)((word >> 8) & 0x7F);
                if (cue)
                    setdefault(music, cue, ab_fmt(c, "spawn record area 0x%x room %d entry %u: word +0x1C 0x%x "
                                                     "(001B0250 -> D_008106C8; 001FAE70)", area, room, entry, word));
            }
        }
    }
    for (int cue = 143; cue < 152; cue++)
        setdefault(voice, cue, "director / Roger voiced lines (docs/STREAM_LANES.md item 6)");
    setdefault(voice, 1, "line 0x13: Roger's talk after the encounter (script 0x828810, BRANCH br_14); "
                         "its area-11 message record's voice word (docs/MESSAGE_SERVICE.md)");
    uint32_t pointers[24], starts[24 + 2 + 23];
    int ns = 0;
    for (int i = 0; i < 24; i++) {
        pointers[i] = ab_elf_u32(c, 0x264DD0 + 4 * (uint32_t)i);
        if (pointers[i])
            starts[ns++] = pointers[i];
    }
    for (int i = 0; i < 2; i++)
        starts[ns++] = ab_elf_u32(c, 0x275848 + 4 * (uint32_t)i);
    for (int i = 0; i < 23; i++)
        starts[ns++] = ab_elf_u32(c, 0x264E40 + 4 * (uint32_t)i);
    int row0_empty = s32(c, VOICE_TABLE) == 0 && s32(c, VOICE_TABLE + 4) == 0 && s32(c, VOICE_TABLE + 8) == 0 &&
                     s32(c, VOICE_TABLE + 12) == 0;
    for (size_t k = 0; k < sizeof MESSAGE_TABLES / sizeof MESSAGE_TABLES[0]; k++) {
        uint32_t begin = pointers[MESSAGE_TABLES[k].table], end = 0xFFFFFFFF;
        for (int i = 0; i < ns; i++)
            if (starts[i] > begin && starts[i] < end)
                end = starts[i];
        if (!begin || (end - begin) % 8)
            ab_fail(c, "%s message table is not whole eight-byte records", MESSAGE_TABLES[k].area);
        for (uint32_t off = 0; off < end - begin; off += 8) {
            int cue = (int16_t)ab_elf_u16(c, begin + off + 2);
            if (cue == -1)
                continue;
            if (cue == 0 && row0_empty)
                continue;
            if (!(cue > 0 && cue < VOICE_ROWS))
                ab_fail(c, "%s message record %u: invalid voice cue %d", MESSAGE_TABLES[k].area, off / 8, cue);
            setdefault(voice, cue, ab_fmt(c, "%s message record %u at 0x%x: 001FD580/001FD6A0 voice halfword +2",
                                          MESSAGE_TABLES[k].area, off / 8, begin + off));
        }
    }
}

typedef struct { uint32_t lo, hi; } span_t;

static int span_cmp(const void *a, const void *b)
{
    const span_t *x = a, *y = b;
    if (x->lo != y->lo) return x->lo < y->lo ? -1 : 1;
    return x->hi < y->hi ? -1 : x->hi > y->hi;
}

static int extents_for(ab_ctx *c, uint32_t table, const cuemap *cues, int file_index, uint32_t file_sectors, span_t *out)
{
    span_t spans[512];
    int n = 0;
    for (int cue = 0; cue < 512; cue++) {
        if (!cues->why[cue])
            continue;
        uint32_t rows = file_index ? VOICE_ROWS : MUSIC_ROWS;
        if ((uint32_t)cue >= rows)
            ab_fail(c, "cue %d outside the table of file %d", cue, file_index);
        int32_t sector = s32(c, table + 16 * (uint32_t)cue), start = s32(c, table + 16 * (uint32_t)cue + 4);
        int32_t size = s32(c, table + 16 * (uint32_t)cue + 8);
        if (cue == 0 || size <= 0 || (int64_t)start != (int64_t)sector * SECTOR)
            ab_fail(c, "unsupported row for cue %d in file %d", cue, file_index);
        uint32_t count = ((uint32_t)size + SECTOR - 1) / SECTOR;
        if ((uint32_t)sector + count > file_sectors)
            ab_fail(c, "cue %d runs past the end of file %d", cue, file_index);
        spans[n].lo = (uint32_t)sector;
        spans[n++].hi = (uint32_t)sector + count;
    }
    qsort(spans, (size_t)n, sizeof *spans, span_cmp);
    int m = 0;
    for (int i = 0; i < n; i++) {
        if (m && spans[i].lo <= out[m - 1].hi) {
            if (spans[i].hi > out[m - 1].hi)
                out[m - 1].hi = spans[i].hi;
        } else
            out[m++] = spans[i];
    }
    return m;
}

static ab_json *cue_json(ab_ctx *c, const cuemap *m)
{
    ab_json *o = ab_j_obj(c);
    for (int cue = 0; cue < 512; cue++)
        if (m->why[cue])
            ab_j_set(o, ab_fmt(c, "%d", cue), ab_j_str(c, m->why[cue]));
    return o;
}

void step_streams(ab_ctx *c)
{
    static const char *paths[2] = { "STREAM/MUSIC.DAT", "STREAM/VOICE.DAT" };
    char search[2][33];
    for (int i = 0; i < 2; i++) {
        const uint8_t *s = ab_elf_va(c, i ? 0x26EBD0 : 0x26EBB0, 32);
        size_t k = 0;
        while (k < 32 && s[k])
            k++;
        memcpy(search[i], s, k);
        search[i][k] = 0;
        if (search[i][0] != '\\' || k >= 32)
            ab_fail(c, "unexpected search name %s", search[i]);
    }
    uint32_t lsn[2], size[2];
    char idpath[2][64];
    for (int i = 0; i < 2; i++) {
        if (!ab_disc_entry(c, paths[i], &lsn[i], &size[i], idpath[i], sizeof idpath[i]))
            ab_fail(c, "%s not found on the disc", paths[i]);
        if (size[i] % SECTOR)
            ab_fail(c, "%s: size %u is not whole sectors", idpath[i], size[i]);
        if (strcmp(idpath[i], search[i]))
            ab_fail(c, "directory path %s does not match the ELF name %s", idpath[i], search[i]);
    }
    cuemap *music = ab_alloc(c, sizeof *music), *voice = ab_alloc(c, sizeof *voice);
    cue_list(c, music, voice);
    span_t ext[2][512];
    int next[2];
    next[0] = extents_for(c, MUSIC_TABLE, music, 0, size[0] / SECTOR, ext[0]);
    next[1] = extents_for(c, VOICE_TABLE, voice, 1, size[1] / SECTOR, ext[1]);
    int nall = next[0] + next[1];
    const uint8_t *rows = ab_elf_va(c, MUSIC_TABLE, 16 * MUSIC_ROWS);
    const uint8_t *vrows = ab_elf_va(c, VOICE_TABLE, 16 * VOICE_ROWS);
    size_t table_end = HEADER + 16 * (MUSIC_ROWS + VOICE_ROWS) + 16 * (size_t)nall;
    ab_buf hdr, recs;
    ab_buf_init(&hdr, c);
    ab_buf_init(&recs, c);
    ab_put(&hdr, "EMST", 4);
    ab_put_u32(&hdr, 1);
    ab_put_u32(&hdr, lsn[0]);
    ab_put_u32(&hdr, lsn[1]);
    ab_put_u32(&hdr, size[0] / SECTOR);
    ab_put_u32(&hdr, size[1] / SECTOR);
    ab_put_u32(&hdr, MUSIC_ROWS);
    ab_put_u32(&hdr, VOICE_ROWS);
    ab_put_u32(&hdr, (uint32_t)nall);
    ab_put_u32(&hdr, 0);
    for (int i = 0; i < 2; i++) {
        char pad[32] = { 0 };
        memcpy(pad, search[i], strlen(search[i]));
        ab_put(&hdr, pad, 32);
    }
    for (int i = 0; i < 2; i++) {
        char pad[32] = { 0 };
        memcpy(pad, idpath[i], strlen(idpath[i]) < 32 ? strlen(idpath[i]) : 32);
        ab_put(&hdr, pad, 32);
    }
    if (hdr.n != HEADER)
        ab_fail(c, "stream header size");
    ab_put(&hdr, rows, 16 * MUSIC_ROWS);
    ab_put(&hdr, vrows, 16 * VOICE_ROWS);
    ab_view *parts = ab_alloc(c, sizeof(ab_view) * ((size_t)nall + 2));
    ab_json *rext = ab_j_arr(c);
    uint64_t offset = table_end;
    int np = 2;
    for (int f = 0; f < 2; f++) {
        ab_view file = ab_disc_file(c, paths[f]);
        for (int i = 0; i < next[f]; i++) {
            uint32_t lo = ext[f][i].lo, hi = ext[f][i].hi;
            ab_view data = ab_sub(c, file, (size_t)lo * SECTOR, (size_t)(hi - lo) * SECTOR);
            ab_put_u32(&recs, lsn[f] + lo);
            ab_put_u32(&recs, hi - lo);
            ab_put_u32(&recs, (uint32_t)offset);
            ab_put_u32(&recs, (uint32_t)f);
            ab_json *e = ab_j_obj(c);
            ab_j_set(e, "file", ab_j_int(c, f));
            ab_j_set(e, "lsn", ab_j_int(c, lsn[f] + lo));
            ab_j_set(e, "sectors", ab_j_int(c, hi - lo));
            ab_j_set(e, "offset", ab_j_int(c, (int64_t)offset));
            ab_j_set(e, "sha256", ab_j_str(c, ab_sha256_hex(c, data.p, data.n)));
            ab_j_push(rext, e);
            parts[np++] = data;
            offset += data.n;
        }
    }
    parts[0].p = hdr.p;
    parts[0].n = hdr.n;
    parts[1].p = recs.p;
    parts[1].n = recs.n;
    ab_writev(c, "streams/streams.emst", parts, np);
    /* the report's sha256 is over the whole blob: hash the parts in order */
    size_t total = (size_t)offset;
    uint8_t *all = ab_alloc(c, total);
    size_t at = 0;
    for (int i = 0; i < np; i++) {
        memcpy(all + at, parts[i].p, parts[i].n);
        at += parts[i].n;
    }
    ab_json *r = ab_j_obj(c);
    ab_j_set(r, "format", ab_j_str(c, "EMST 1"));
    ab_j_set(r, "music_lsn", ab_j_int(c, lsn[0]));
    ab_j_set(r, "voice_lsn", ab_j_int(c, lsn[1]));
    ab_json *pa = ab_j_arr(c), *se = ab_j_arr(c);
    for (int i = 0; i < 2; i++) {
        ab_j_push(pa, ab_j_str(c, idpath[i]));
        ab_j_push(se, ab_j_str(c, search[i]));
    }
    ab_j_set(r, "paths", pa);
    ab_j_set(r, "search", se);
    ab_j_set(r, "music_cues", cue_json(c, music));
    ab_j_set(r, "voice_cues", cue_json(c, voice));
    ab_j_set(r, "extents", rext);
    ab_j_set(r, "bytes", ab_j_int(c, (int64_t)total));
    ab_j_set(r, "sha256", ab_j_str(c, ab_sha256_hex(c, all, total)));
    ab_buf j;
    ab_buf_init(&j, c);
    ab_json_dump(&j, r, 2, 0);
    ab_put_u8(&j, '\n');
    ab_write_buf(c, "streams/streams.json", &j);
}
