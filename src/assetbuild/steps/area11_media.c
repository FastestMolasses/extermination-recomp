/* area11_roster (tools/export_area11_roster.py) and roger_media (tools/export_roger_media.py). */
#include "../ab.h"
#include "../ab_audio.h"

#define ARENA 0x823500u
#define OVSIZE 0x7800u
#define ELF_VADDR 0x100000u
#define ELF_FILESZ 0x175B00u

/* read over the ELF load segment's file part and the AREA11 overlay */
static const uint8_t *rd(ab_ctx *c, ab_view ov, uint32_t a, uint32_t n)
{
    if (a >= ELF_VADDR && (uint64_t)a + n <= ELF_VADDR + ELF_FILESZ)
        return ab_elf_va(c, a, n);
    if (a >= ARENA && (uint64_t)a + n <= ARENA + OVSIZE)
        return ov.p + (a - ARENA);
    ab_fail(c, "address 0x%x outside the ELF and the AREA11 overlay", a);
}

static ab_view area11(ab_ctx *c)
{
    ab_view o = ab_extract(c, "OVERLAY/AREA11.BIN");
    if (o.n != OVSIZE || memcmp(o.p, "MWo3", 4) || ab_rd_u32(o.p + 8) != ARENA)
        ab_fail(c, "Not the original SCUS-97112 AREA11 overlay");
    return o;
}

void step_area11_roster(ab_ctx *c)
{
    const int AREA = 0x0B, SUB = 0;
    const uint32_t D_0024D820 = 0x24D820, D_0024D7C0 = 0x24D7C0, DEF = 0x2C, PL = 0x28;
    ab_view ov = area11(c);
    uint32_t gaddr[64], gcount[64];
    int ng = 0;
    uint32_t registry = ab_rd_u32(rd(c, ov, D_0024D820 + 4 * AREA, 4));
    if (registry) {
        uint32_t q = ab_rd_u32(rd(c, ov, registry + 4 * SUB, 4));
        if (!q)
            ab_fail(c, "D_0024D820 list pointer is 0");
        for (;;) {
            uint32_t item = ab_rd_u32(rd(c, ov, q, 4));
            if (!item)
                ab_fail(c, "empty first item");
            uint32_t n = 0;
            while ((int16_t)ab_rd_u16(rd(c, ov, item + DEF * n, 2)) != -1) {
                rd(c, ov, item + DEF * n, DEF);
                n++;
                if (n > 0x10000)
                    ab_fail(c, "unterminated deferred group");
            }
            gaddr[ng] = item;
            gcount[ng++] = n;
            q += 4;
            if (!ab_rd_u32(rd(c, ov, q, 4)))
                break;
            if (ng >= 64)
                ab_fail(c, "too many deferred groups");
        }
    }
    uint32_t paddr = 0, np = 0;
    uint32_t table = ab_rd_u32(rd(c, ov, D_0024D7C0 + 4 * AREA, 4));
    if (table) {
        paddr = ab_rd_u32(rd(c, ov, table + 4 * SUB, 4));
        if (!paddr)
            ab_fail(c, "placement pointer is 0");
        while ((int16_t)ab_rd_u16(rd(c, ov, paddr + PL * np, 2)) != 0xFF) {
            rd(c, ov, paddr + PL * np, PL);
            np++;
            if (np > 0x10000)
                ab_fail(c, "unterminated placement table");
        }
    }
    ab_buf b;
    ab_buf_init(&b, c);
    ab_put(&b, "EMRO", 4);
    ab_put_u32(&b, 1);
    ab_put_u8(&b, (unsigned)AREA);
    ab_put_u8(&b, (unsigned)SUB);
    ab_put_u16(&b, (unsigned)ng);
    ab_put_u32(&b, np);
    ab_put_u32(&b, paddr);
    ab_put_u32(&b, 0);
    for (int i = 0; i < ng; i++) {
        ab_put_u32(&b, gaddr[i]);
        ab_put_u32(&b, gcount[i]);
    }
    for (int i = 0; i < ng; i++)
        ab_put(&b, rd(c, ov, gaddr[i], DEF * gcount[i]), DEF * gcount[i]);
    ab_put(&b, rd(c, ov, paddr, PL * np), PL * np);
    ab_write_buf(c, "scene_snow/roster.emro", &b);
}

void step_roger_media(ab_ctx *c)
{
    ab_view ov = ab_extract(c, "OVERLAY/AREA11.BIN");
    const uint8_t *fr = ab_sub(c, ov, 0x828410 - ARENA, 64).p, *ms = ab_sub(c, ov, 0x828490 - ARENA, 64).p;
    uint32_t frame[16], message[16];
    for (int i = 0; i < 16; i++) {
        frame[i] = ab_rd_u32(fr + 4 * i);
        message[i] = ab_rd_u32(ms + 4 * i);
    }
    /* frame[:3] == (7, 0, 12), message[:3] == (12, 0, 1), both [5:8] == (0, 0, 0) */
    if (frame[0] != 7 || frame[1] != 0 || frame[2] != 12 || frame[5] || frame[6] || frame[7] ||
        message[0] != 12 || message[1] != 0 || message[2] != 1 || message[5] || message[6] || message[7])
        ab_fail(c, "original encounter command parameters changed");
    int stream = -1;
    ab_json *rows = ab_j_arr(c);
    for (int index = 0; index < 512; index++) {
        uint32_t address = 0x26EC60 + (uint32_t)index * 16;
        int32_t row[4];
        for (int k = 0; k < 4; k++)
            row[k] = (int32_t)ab_elf_u32(c, address + 4 * (uint32_t)k);
        if (row[0] == -1)
            break;
        if (row[0] == 11) {
            ab_json *r = ab_j_obj(c);
            ab_j_set(r, "address", ab_j_int(c, address));
            ab_j_set(r, "area", ab_j_int(c, row[0]));
            ab_j_set(r, "reserved", ab_j_int(c, row[1]));
            ab_j_set(r, "message", ab_j_int(c, row[2]));
            ab_j_set(r, "cue", ab_j_int(c, row[3]));
            ab_j_push(rows, r);
            if ((uint32_t)row[2] == frame[6]) {
                if (stream >= 0)
                    ab_fail(c, "ambiguous Roger stream mapping");
                stream = row[3];
            }
        }
    }
    if (stream < 0)
        ab_fail(c, "Roger stream is absent from the original area table");
    /* the area-11 timing table D_00264DD0[12], from line 0 to the first terminal record */
    uint32_t timing = ab_elf_u32(c, 0x264DD0 + 12 * 4);
    ab_json *records = ab_j_arr(c);
    long callbacks = 0;
    int terminal_seen = 0;
    for (int index = 0; index < 162; index++) {
        const uint8_t *r = ab_elf_va(c, timing + (uint32_t)index * 8, 8);
        unsigned duration = ab_rd_u16(r);
        int voice = (int16_t)ab_rd_u16(r + 2), speaker = r[4], terminal = r[5];
        unsigned reserved = ab_rd_u16(r + 6);
        if (voice != -1 || !(speaker == 0 || speaker == 1 || speaker == 255) || !(terminal == 0 || terminal == 1) || reserved)
            ab_fail(c, "unsupported original Roger message record");
        ab_json *o = ab_j_obj(c);
        ab_j_set(o, "line", ab_j_int(c, index));
        ab_j_set(o, "duration", ab_j_int(c, duration));
        ab_j_set(o, "voice", ab_j_int(c, voice));
        ab_j_set(o, "speaker", ab_j_int(c, speaker));
        ab_j_set(o, "terminal", ab_j_int(c, terminal));
        ab_j_push(records, o);
        callbacks += duration + 1;
        if (terminal) {
            terminal_seen = 1;
            break;
        }
    }
    if (!terminal_seen)
        ab_fail(c, "unterminated original Roger message sequence");
    ab_json *streams = ab_j_arr(c);
    static const char *names[2] = { "encounter", "encounter_resume" };
    int cues[2] = { stream, 25 };
    for (int s = 0; s < 2; s++) {
        uint32_t row[4];
        ab_music_cue_row(c, cues[s], row);
        uint32_t sector = row[0], start = row[1], size = row[2], loop = row[3];
        if (loop != (uint32_t)s || start != sector * 2048 || size % 2048 ||
            (uint64_t)start + size > ab_disc_file(c, "STREAM/MUSIC.DAT").n)
            ab_fail(c, "unsupported %s stream boundaries", names[s]);
        ab_stream st;
        ab_music_stream(c, cues[s], &st);
        ab_view comp = st.comp;
        const uint8_t *pcm = st.pcm.p;
        size_t n = st.pcm.n / 2;
        /* decoded for the report's hashes; the game plays the streams from the stream pack, and
         * the WAVs are no longer written (docs/PERFORMANCE.md P38) */
        ab_json *o = ab_j_obj(c);
        ab_j_set(o, "name", ab_j_str(c, names[s]));
        ab_j_set(o, "cue", ab_j_int(c, cues[s]));
        ab_j_set(o, "loop", ab_j_int(c, loop));
        ab_j_set(o, "source_start", ab_j_int(c, start));
        ab_j_set(o, "source_size", ab_j_int(c, size));
        ab_j_set(o, "source_sector", ab_j_int(c, sector));
        ab_j_set(o, "rate", ab_j_int(c, 48000));
        ab_j_set(o, "channels", ab_j_int(c, 2));
        ab_j_set(o, "pcm_frames", ab_j_int(c, (int64_t)(2 * n / 4)));
        ab_j_set(o, "source_sha256", ab_j_str(c, ab_sha256_hex(c, comp.p, comp.n)));
        ab_j_set(o, "pcm_sha256", ab_j_str(c, ab_sha256_hex(c, pcm, 2 * n)));
        ab_j_push(streams, o);
    }
    ab_view elf = ab_elf(c);
    ab_json *rep = ab_j_obj(c);
    ab_j_set(rep, "program", ab_j_int(c, 0x8283D0));
    ab_j_set(rep, "frame_command", ab_j_int(c, 0x828410));
    ab_j_set(rep, "message_command", ab_j_int(c, 0x828490));
    ab_j_set(rep, "area", ab_j_int(c, 11));
    ab_j_set(rep, "stream_key", ab_j_int(c, frame[6]));
    ab_j_set(rep, "first_message", ab_j_int(c, message[5]));
    ab_j_set(rep, "delay", ab_j_int(c, message[6]));
    ab_j_set(rep, "area_stream_rows", rows);
    ab_j_set(rep, "streams", streams);
    ab_j_set(rep, "timing_address", ab_j_int(c, timing));
    ab_j_set(rep, "draw_callbacks", ab_j_int(c, callbacks));
    ab_j_set(rep, "records", records);
    ab_j_set(rep, "elf_sha256", ab_j_str(c, ab_sha256_hex(c, elf.p, elf.n)));
    ab_json *bnd = ab_j_arr(c);
    ab_j_push(bnd, ab_j_str(c, "ADPCM source bytes are exact; hardware SPU2 interpolation and mixing are not claimed."));
    ab_j_push(bnd, ab_j_str(c, "Resume cue25 is the captured AREA11 no-override route, not a universal BGM rule."));
    ab_j_push(bnd, ab_j_str(c, "No camera fade track is borrowed from the opening."));
    ab_j_set(rep, "boundaries", bnd);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, rep, 2, 0);
    ab_put_u8(&b, '\n');
    ab_write_buf(c, "scene_snow/roger/media.json", &b);
}
