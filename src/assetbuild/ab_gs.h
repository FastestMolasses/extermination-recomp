/* ab_gs.h - GS local-memory addressing (Sony GS User's Manual, "Local memory" chapter: the
 * PSMCT32 / PSMT8 / PSMT4 page, block and column arrangements) and the texture-upload packet
 * scans the decomp's tools/extract_textures.py uses. */
#ifndef AB_GS_H
#define AB_GS_H
#include <stdint.h>
#include <stddef.h>

uint32_t ab_gs_psmct32_word(int x, int y, int ppr);   /* word address */
uint32_t ab_gs_psmt8_byte(int x, int y, int ppr);     /* byte address */
uint32_t ab_gs_psmt4_nibble(int x, int y, int ppr);   /* nibble address */
/* extract_textures.first_trxreg: first TRXREG (0x52) write at a 16-byte step from start;
   returns 1 and the width/height, or 0 */
int ab_gs_first_trxreg(const uint8_t *d, size_t n, size_t start, int *w, int *h);
/* extract_textures.find_image_block: first IMAGE GIF tag whose NLOOP*16 == nbytes; the payload
   offset, or -1 */
long ab_gs_find_image_block(const uint8_t *d, size_t n, size_t nbytes, size_t start);

/* a 256-entry PSMCT32 CSM1 CLUT at block cbp as linear RGBA (gs_vram.csm1_unswizzle_clut over
   read_clut_at: the PSMCT32 16x16 arrangement, then entries 8..15 / 16..23 of every 32 exchanged) */
void ab_gs_clut256(const uint8_t *lm, uint32_t cbp, uint8_t out[1024]);

#endif
