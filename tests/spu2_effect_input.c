/* The effect input downsampler (em_spu2_reverb.c filter_down) against the bounds the original's
 * effect memory puts on each step's input (tools/spu2_effect_input.py, docs/SPU2_OUTPUT.md
 * "Step 3: the input path"). Arguments: the wet bus (int16 L/R pairs from the voices' key-on
 * sample on, tests/spu2_voice_capture.c EM_SPU2_BUS_OUT) and the targets (int32 rows: the bus
 * frame of the step, the channel, the lowest and highest input the reflections allow). The
 * step's input is vLIN (-32768) x the downsampled bus = minus the filter's output. Prints how
 * many steps the filter's output lies inside its bounds. The reverb's source is included to
 * reach its static filter. */
#include <stdio.h>
#include <stdlib.h>

#include "game/em_spu2_reverb.c"

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    FILE *fb = fopen(argv[1], "rb"), *ft = fopen(argv[2], "rb");
    if (!fb || !ft) return 2;
    static int16_t bus[2 * 200000];
    const size_t frames = fread(bus, 4, 200000, fb);
    int32_t row[4];
    long n = 0, exact = 0;
    while (fread(row, sizeof row, 1, ft) == 1) {
        int16_t history[EM_SPU2_REVERB_FIR_TAPS];
        for (int j = 0; j < EM_SPU2_REVERB_FIR_TAPS; ++j) {
            const long f = (long)row[0] - j;
            history[EM_SPU2_REVERB_FIR_TAPS - 1 - j] = f >= 0 && (size_t)f < frames ? bus[2 * f + row[1]] : 0;
        }
        const int lin = -filter_down(history, EM_SPU2_REVERB_FIR_TAPS - 1);
        exact += lin >= row[2] && lin <= row[3];
        n++;
    }
    printf("downsampler: %ld of %ld steps inside the original's bounds\n", exact, n);
    return 0;
}
