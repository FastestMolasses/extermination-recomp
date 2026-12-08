/* em_spu2_live.h — the SPU2 core stage in the live output (the Original profile's sound;
 * docs/SPU2_OUTPUT.md "The stage in the Original output"; FINISH_LINE.md section 33).
 *
 * The audio thread's mixer (em_bgm.c) takes each producer's 48 kHz frames as per-core integer
 * sums and runs them through em_spu2_core, the stage proven against the fork's captures:
 *   - the SFX voices (em_sfx_mix_bus): voices 0..23 core 0, 24..47 core 1, dry, and wet as the
 *     SFX driver's EON names them;
 *   - the IOP backend (em_stream_live_mix_bus): the stream voices on core 0, dry only; the
 *     movies' PCM as core 1's sound data input (the driver's records mixed by its channel-1
 *     callback, the Auto DMA's double buffer; docs/IOP_STREAM.md "The PCM input path"); and
 *     the register writes the driver makes, at the frame the backend rendered them: EVOL (0x16,
 *     0x15), MVOL (0x28), BVOL (0x46 / 0x47) and MMIX (0x4E);
 *   - the startup sounds (em_startup_audio_mix_bus): core 0, dry and wet.
 * The other registers are the ones the captures show for gameplay, the title and the movies:
 * ATTR's effect write on, both effects in mode 4 (assets/spu2/effects.emrv), AVOL 0x7FFF; MMIX
 * starts at 0xFFCC on both cores, BVOL at 0 and both masters at 0x3FFF. The output is core 1's,
 * each sample x / 32768.
 *
 * EmSettings.sound_dry_mix (EM_SOUND_DRY_MIX=1) keeps the dry mix the port played before
 * 2026-12-07, a comparison switch. */
#ifndef EM_SPU2_LIVE_H
#define EM_SPU2_LIVE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The game thread, before the device starts: the stage, its effect settings (a missing or bad
 * asset leaves the effects off, with a message once). 0, or -1 when the stage is not used (the
 * dry-mix switch). */
int em_spu2_live_init(void);
/* The audio thread: 1 when the stage renders this device's output (initialized, 48000 Hz). */
int em_spu2_live_active(int device_rate);
/* The audio thread: `frames` output frames from every producer through the stage into out
 * (interleaved stereo, overwritten). */
void em_spu2_live_render(float *out, int frames, int device_rate);
/* The stage's state (the effect memory, the registers): host output, which the New Game switch
 * test leaves out (tools/test_new_game_switch.py). */
const void *em_spu2_live_host_state(size_t *size);

#ifdef __cplusplus
}
#endif

#endif /* EM_SPU2_LIVE_H */
