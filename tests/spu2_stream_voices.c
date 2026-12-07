/* The stream backend's voices (em_iop_stream spu_sample_bus, the live stream producer's SPU2 side)
 * against the ORIGINAL's core 0 voice sum on the fork (tools/test_spu2_stream_voices_reference.py,
 * docs/SPU2_OUTPUT.md "Core 0's stream voices").
 *
 * Arguments: the SPU2 memory at the window's start (2 MB), the commands file (lines "sample
 * command voice a b", each applied before the tap sample it takes effect in: 1 VOL a/b, 3 ADSR
 * a/b, 5 SSA a (bytes), 6 PITCH a, 0xA key on, 0xB key off, 0x20 a DMA'd span: b bytes at SPU2
 * byte address a, read next from the spans file), the spans file, the stage columns (16 int32
 * per tap sample, as tests/spu2_core_gameplay.c; core 0's voices_dry first).
 *
 * The backend's voices render one 48 kHz frame per tap sample (spu_sample_bus), and the frame must
 * equal the fork's core 0 voices_dry on every sample. The backend's static functions are
 * reached by including its source. */
#include "game/em_iop_stream.c"

enum { COLUMNS = 16 };

int main(int argc, char **argv)
{
    if (argc != 5) {
        fprintf(stderr, "usage: ram commands spans columns\n");
        return 2;
    }
    EmIopStream *s = em_iop_stream_create();
    FILE *f = fopen(argv[1], "rb");
    if (!s || !f || fread(s->spu_ram, 1, EM_SPU_RAM_SIZE, f) != EM_SPU_RAM_SIZE) return 2;
    fclose(f);

    f = fopen(argv[4], "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f) / (COLUMNS * 4);
    fseek(f, 0, SEEK_SET);
    int32_t *cols = malloc((size_t)n * COLUMNS * 4);
    if (!cols || fread(cols, COLUMNS * 4, (size_t)n, f) != (size_t)n) return 2;
    fclose(f);

    FILE *commands = fopen(argv[2], "r"), *spans = fopen(argv[3], "rb");
    if (!commands || !spans) return 2;
    long at;
    int command, voice;
    unsigned a, b;
    int have = fscanf(commands, "%ld %d %d %u %u", &at, &command, &voice, &a, &b) == 5;
    long differ = 0, first = -1, sounding = 0;
    for (long i = 0; i < n; ++i) {
        while (have && at <= i) {
            if (voice < 0 || voice >= EM_IOP_VOICES) return 2;
            EmIopSpuVoice *p = &s->spu[voice];
            switch (command) {
            case 1: p->vol[0] = (uint16_t)a; p->vol[1] = (uint16_t)b; break;
            case 3: p->adsr1 = (uint16_t)a; p->adsr2 = (uint16_t)b; break;
            case 5: p->ssa = a; break;
            case 6: p->pitch = (uint16_t)a; break;
            case 0xA: spu_key_on(s, p); break;
            case 0xB: if (p->on) em_sfx_envelope_key_off(&p->env); break;
            case 0x20:
                if (a > EM_SPU_RAM_SIZE || b > EM_SPU_RAM_SIZE - a ||
                    fread(s->spu_ram + a, 1, b, spans) != b) return 2;
                break;
            default: return 2;
            }
            have = fscanf(commands, "%ld %d %d %u %u", &at, &command, &voice, &a, &b) == 5;
        }
        float l, r;
        int32_t sum[2][2];
        spu_sample_bus(s, sum);
        l = (float)(sum[0][0] + sum[1][0]) / 32768.0f;
        r = (float)(sum[0][1] + sum[1][1]) / 32768.0f;
        const int32_t *row = cols + COLUMNS * i;
        if (row[0] || row[1]) sounding++;
        if (l * 32768.0f != (float)row[0] || r * 32768.0f != (float)row[1]) {
            if (first < 0) {
                first = i;
                fprintf(stderr, "first difference at %ld: port %d %d, original %d %d\n", i,
                        (int)(l * 32768.0f), (int)(r * 32768.0f), row[0], row[1]);
            }
            differ++;
        }
    }
    printf("voices: %ld of %ld samples differ (first %ld); %ld sounding\n", differ, n, first, sounding);
    free(cols);
    fclose(commands);
    fclose(spans);
    em_iop_stream_destroy(s);
    return 0;
}
