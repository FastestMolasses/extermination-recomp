/* startup_audio: the five startup cues (tools/export_startup_audio.py): every note, delta, SPU
 * pitch register, stereo volume and ADSR/effect flag of the A0 scripts, and their one-shot
 * samples as WAV. */
#include "../ab.h"
#include "../ab_audio.h"

static const int CUES[5] = { 5, 0x5DC, 0x5DD, 0x5DE, 0x5DF };

typedef struct { int note, velocity, program; long wait; } event_t;

static int scripts(ab_ctx *c, ab_view d, size_t pos, event_t *ev, int max)
{
    int n = 0;
    long wait = 0;
    size_t limit = d.n < pos + 4096 ? d.n : pos + 4096;
    while (pos < limit) {
        if (pos + 3 <= d.n && d.p[pos] == 0xFF && d.p[pos + 1] == 0x2F && d.p[pos + 2] == 0)
            return n;
        if (d.p[pos] != 0xA0 || pos + 4 >= limit)
            ab_fail(c, "unsupported startup script opcode at 0x%zx", pos);
        if (n == max)
            ab_fail(c, "too many startup notes");
        ev[n].note = d.p[pos + 1];
        ev[n].velocity = d.p[pos + 2];
        ev[n].program = d.p[pos + 3];
        ev[n].wait = wait;
        n++;
        pos += 4;
        long delta = 0;
        int k;
        for (k = 0; k < 5; k++) {
            if (pos >= limit)
                ab_fail(c, "truncated script delta");
            int b = d.p[pos++];
            delta = (delta << 7) | (b & 127);
            if (!(b & 128))
                break;
        }
        if (k == 5)
            ab_fail(c, "oversized script delta");
        wait += delta;
    }
    ab_fail(c, "startup script lacks end marker");
}

void step_startup_audio(ab_ctx *c)
{
    ab_view d = ab_extract(c, "chunk00/f05_id05.bin");
    ab_container con;
    if (!ab_parse_container(d, &con))
        ab_fail(c, "invalid global SShd container");
    char *sample_keys[64];
    int nsamples = 0;
    ab_json *samples = ab_j_arr(c), *cues = ab_j_arr(c);
    ab_buf man;
    ab_buf_init(&man, c);
    ab_buf lines;
    ab_buf_init(&lines, c);
    for (int ci = 0; ci < 5; ci++) {
        int cue = CUES[ci];
        uint32_t table = cue < 0x5DC ? 0x25ECA0 : 0x261570;
        int index = cue < 0x5DC ? cue : cue - 0x5DC;
        const int8_t *rec = (const int8_t *)ab_elf_va(c, table + (uint32_t)index * 4, 4);
        int group = rec[0], bi = rec[1], sg = rec[2], si = rec[3];
        /* groups[group][bi]: the bi-th bank (in order) whose type is group */
        int row = -1, seen = 0;
        for (int i = 0; i < con.nbanks; i++)
            if ((int64_t)con.banks[i].type == group && seen++ == bi) {
                row = i;
                break;
            }
        if (row < 0 || bi < 0)
            ab_fail(c, "cue 0x%x: no bank %d of type %d", cue, bi, group);
        const ab_bank *bank = &con.banks[row];
        uint32_t hd = bank->hd;
        long pos = ab_script_offset(c, d, hd, sg, si);
        if (pos < 0)
            ab_fail(c, "cue 0x%x: no script %d/%d", cue, sg, si);
        uint32_t defaults = hd + ab_u32(c, d, hd + 0x20);
        const uint8_t *channel = ab_sub(c, d, defaults + 0x10, 16).p;
        for (int slot = 0; slot < 48; slot++) {
            const uint8_t *other = ab_sub(c, d, defaults + 0x10 + 16 * (size_t)slot, 16).p;
            static const int js[4] = { 3, 4, 12, 14 };
            for (int j = 0; j < 4; j++)
                if (other[js[j]] != channel[js[j]])
                    ab_fail(c, "track-dependent bank defaults need runtime support");
        }
        ab_json *result = ab_j_obj(c);
        ab_j_set(result, "id", ab_j_int(c, cue));
        ab_json *record = ab_j_arr(c);
        ab_j_push(record, ab_j_int(c, group));
        ab_j_push(record, ab_j_int(c, bi));
        ab_j_push(record, ab_j_int(c, sg));
        ab_j_push(record, ab_j_int(c, si));
        ab_j_set(result, "record", record);
        ab_j_set(result, "bank", ab_j_int(c, row));
        ab_json *events = ab_j_arr(c);
        event_t ev[256];
        int nev = scripts(c, d, (size_t)pos, ev, 256);
        ab_buf cl;
        ab_buf_init(&cl, c);
        for (int e = 0; e < nev; e++) {
            uint32_t region = hd + ab_u32(c, d, hd + 0x24);
            if (ev[e].program > ab_u16(c, d, region))
                ab_fail(c, "invalid program index");
            uint32_t program = region + ab_u16(c, d, region + 2 + (uint32_t)ev[e].program * 2);
            int note = ev[e].note;
            const uint8_t *ph = ab_sub(c, d, program, 8).p;
            if (ph[0] != 255 || !(ph[6] <= note && note <= ph[7]))
                ab_fail(c, "startup cue needs unsupported program mapping");
            uint32_t tone = program + 8 + 16 * (uint32_t)(note - ph[6]);
            const uint8_t *t = ab_sub(c, d, tone, 16).p;
            int center = t[2], fine = (int8_t)t[3];
            int distance = note > center ? note - center : center - note;
            int octave = distance / 12, semitone = distance % 12;
            int idx = (note >= center ? semitone : 12 - semitone) * 16 + fine + 0xD0;
            int64_t pitch = ab_elf_u16(c, 0x241D70 + 2 * (uint32_t)idx);
            pitch = note >= center ? pitch << octave : pitch >> (octave + 1);
            pitch = pitch * 44100 / 48000;
            int64_t pan = ab_elf_u16(c, 0x242630 + 2 * (uint32_t)(t[12] >> 2));
            int64_t velocity = d.p[hd + ab_u32(c, d, hd + 0x14) + (uint32_t)ev[e].velocity + 2];
            int64_t gain = ((int64_t)channel[14] * channel[3] * t[11] * velocity * ph[1] * d.p[defaults]) >> 27;
            int64_t left = (((gain * (pan >> 8) * 4096) >> 19) & 65535) >> 1;
            int64_t right = (((gain * (pan & 255) * 4096) >> 19) & 65535) >> 1;
            if (t[10] || (t[15] & 0x22))
                ab_fail(c, "startup tone needs sweep/modulation/noise support");
            ab_view raw = ab_vag_block_at(d, bank->body_base + ((uint32_t)ab_rd_u16(t + 4) << 3));
            if (!raw.n || (raw.p[raw.n - 15] & 3) != 1)
                ab_fail(c, "startup tone is not a finite one-shot");
            char *key = ab_sha256_hex(c, raw.p, raw.n);
            int sid = -1;
            for (int s = 0; s < nsamples; s++)
                if (!strcmp(sample_keys[s], key))
                    sid = s;
            if (sid < 0) {
                sid = nsamples;
                sample_keys[nsamples++] = key;
                char *name = ab_fmt(c, "sample_%02d.wav", sid);
                ab_view pcm = ab_adpcm_decode(c, raw, 0, -1);
                ab_buf w;
                ab_buf_init(&w, c);
                ab_wav(c, &w, pcm.p, pcm.n, 48000, 1);
                ab_write_buf(c, ab_fmt(c, "startup_audio/%s", name), &w);
                ab_json *s = ab_j_obj(c);
                ab_j_set(s, "id", ab_j_int(c, sid));
                ab_j_set(s, "file", ab_j_str(c, name));
                ab_j_set(s, "adpcm_sha256", ab_j_str(c, key));
                ab_j_push(samples, s);
            }
            unsigned adsr1 = ab_rd_u16(t + 6), adsr2 = ab_rd_u16(t + 8);
            ab_json *ej = ab_j_obj(c);
            ab_j_set(ej, "note", ab_j_int(c, note));
            ab_j_set(ej, "velocity", ab_j_int(c, ev[e].velocity));
            ab_j_set(ej, "program", ab_j_int(c, ev[e].program));
            ab_j_set(ej, "wait", ab_j_int(c, ev[e].wait));
            ab_j_set(ej, "sample", ab_j_int(c, sid));
            ab_j_set(ej, "pitch", ab_j_int(c, pitch));
            ab_j_set(ej, "left", ab_j_int(c, left));
            ab_j_set(ej, "right", ab_j_int(c, right));
            ab_j_set(ej, "adsr1", ab_j_int(c, adsr1));
            ab_j_set(ej, "adsr2", ab_j_int(c, adsr2));
            ab_j_set(ej, "flags", ab_j_int(c, t[15]));
            ab_j_set(ej, "tick", ab_j_int(c, (ev[e].wait + 7) / 8));
            ab_j_push(events, ej);
            ab_printf(&cl, "event %ld %d %lld %lld %lld %u %u %u\n", ev[e].wait, sid, (long long)pitch,
                      (long long)left, (long long)right, adsr1, adsr2, t[15]);
        }
        ab_j_set(result, "events", events);
        ab_j_push(cues, result);
        ab_printf(&lines, "cue %d %d\n", cue, nev);
        ab_put(&lines, cl.p, cl.n);
    }
    ab_printf(&man, "EMSA 1\nsamples %d\n", nsamples);
    for (int s = 0; s < nsamples; s++)
        ab_printf(&man, "sample %d sample_%02d.wav\n", s, s);
    ab_printf(&man, "cues %d\n", 5);
    ab_put(&man, lines.p, lines.n);
    ab_write_buf(c, "startup_audio/startup_audio.txt", &man);
    ab_json *rep = ab_j_obj(c);
    ab_j_set(rep, "source", ab_j_str(c, "extract/chunk00/f05_id05.bin"));
    ab_j_set(rep, "source_sha256", ab_j_str(c, ab_sha256_hex(c, d.p, d.n)));
    ab_j_set(rep, "sequencer", ab_j_str(c, "001152D8: 0x1E0000 / 60 per VBlank, delta << 12"));
    ab_j_set(rep, "pitch", ab_j_str(c, "00115850/00117918, D_00241D70, bend 64, integer 44100/48000"));
    ab_j_set(rep, "volume", ab_j_str(c, "001179E0/00117BA0, D_00242630, stereo, track gains 4096"));
    ab_j_set(rep, "renderer_limit", ab_j_str(c, "Native PCM rendering is dry linear interpolation; SPU2 ADSR, "
                                                "Gaussian interpolation and effects remain unimplemented."));
    ab_j_set(rep, "samples", samples);
    ab_j_set(rep, "cues", cues);
    ab_buf b;
    ab_buf_init(&b, c);
    ab_json_dump(&b, rep, 2, 0);
    ab_put_u8(&b, '\n');
    ab_write_buf(c, "startup_audio/provenance.json", &b);
}
