/* ab_audio.h - SPU2 ADPCM and the SShd sound-bank container (the decomp's tools/audio_export.py),
 * plus the boot ELF by virtual address. ADPCM per Sony's SPU2 manual (the "VAG" block format:
 * 16-byte frames, shift/predictor byte, flag byte, 28 4-bit samples). */
#ifndef AB_AUDIO_H
#define AB_AUDIO_H
#include "ab.h"

/* decode n_frames (or all when < 0) 16-byte frames from start_frame to mono PCM16; the prediction
   rounds, (s1 f0 + s2 f1 + 32) >> 6 (tools/spu2_adpcm.py; docs/SPU2_OUTPUT.md "Voice path") */
ab_view ab_adpcm_decode(ab_ctx *c, ab_view data, size_t start_frame, long n_frames);
/* a RIFF WAVE file as Python's wave module writes it (PCM16) */
void ab_wav(ab_ctx *c, ab_buf *out, const uint8_t *pcm, size_t n, unsigned rate, unsigned channels);
/* frames from off up to and including the first with the end flag (vag_block_at) */
ab_view ab_vag_block_at(ab_view data, size_t off);

typedef struct { uint32_t hd, body_base, body_size, type; } ab_bank;
typedef struct { uint32_t total, img_off, img_size; int nbanks; ab_bank banks[16]; } ab_container;
int ab_parse_container(ab_view data, ab_container *out);   /* 1 on success */

/* parse_script_offsets: the script offset of (group, index), or -1 */
long ab_script_offset(ab_ctx *c, ab_view data, uint32_t hd, int group, int index);

/* the boot ELF read by virtual address through its PT_LOAD segments */
const uint8_t *ab_elf_va(ab_ctx *c, uint32_t vaddr, size_t n);
uint32_t ab_elf_u32(ab_ctx *c, uint32_t vaddr);
uint16_t ab_elf_u16(ab_ctx *c, uint32_t vaddr);

#endif

/* A MUSIC.DAT stream cue (audio_export.read_cue_table(stereo=True), D_0025DD30, 68 rows; every
   row checked): the compressed bytes and the 48 kHz stereo PCM16 its 64-frame L/R blocks decode
   to (deinterleave + decode_adpcm + interleave_pcm). Fails if the two channels differ in size. */
typedef struct { uint32_t sector, start, size, loop; ab_view comp, pcm; } ab_stream;
void ab_music_cue_row(ab_ctx *c, int cue, uint32_t row[4]);
void ab_music_stream(ab_ctx *c, int cue, ab_stream *s);
