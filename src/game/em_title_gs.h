/* em_title_gs - the title screen through the Original profile's GS model
 * (docs/STARTUP.md "The title in the GS field"; docs/FINISH_LINE.md
 * section 78).
 *
 * The original draws the title menu in 001AC480 sub-states 2, 3 and 4 with
 * 001AC7F0: 001ABF90's four 256 x 256 background sprites (00207D00(1, 0),
 * then 00207E40 bottom left, bottom right, top left, top right, each 128
 * field lines high), then 00207D00(1, 0) and the three 256 x 128 menu
 * sprites whose TEX0 words the cursor byte +0xF selects. The packets go into
 * the frame's slot 1 (the same builders as the status pages',
 * em_status_gs_page); 001AC070's tail 001D2830(3, 1) selects the black clear;
 * the transition fade 001AEE70 appends its REF after them; step V kicks the
 * list and the GS model draws it whole (em_sgp_kick). The textures are the
 * title's screen module 1 upload (chunk01's PSMCT32 transfer, blocks
 * 0x2A00..0x2FFF), which the port sends to the GS model when 001AC480 sub 0
 * requests the module (001FF080(0, 1)); the logos' modules 0x28 and 0x29
 * are sent at their requests too, as the original's GS receives them.
 *
 * Data: assets/startup/screen_modules.emsb (the decomp's
 * tools/export_startup.py and the native startup_screens step: EMSB v1, per
 * module the GS blocks its upload writes). Prefix em_title_gs_. */
#ifndef EM_TITLE_GS_H
#define EM_TITLE_GS_H

#include <stdint.h>

#define EM_TITLE_GS_MODULES_PATH "assets/startup/screen_modules.emsb"

struct EmGfx;

/* Loads the screen modules' blocks once. 0, or -1 (missing or malformed:
 * reported once; an install from before the file existed). */
int em_title_gs_load(const char *path);
/* 001FF080(0, module)'s GS upload: the module's blocks onto the GS model's
 * local memory (em_gfx_gs_upload; nothing without the GS frame). 1 sent,
 * 0 the file holds no such module or there is no GS model, -1 a fault
 * (reported). */
int em_title_gs_module(struct EmGfx *gfx, unsigned module);
/* 1 once module 1 (the title's textures) reached the GS model. */
int em_title_gs_ready(void);
/* 001AC7F0's draws for the cursor byte +0xF (0..2), into the frame's slot 1
 * (em_sgp_00207D00 / em_sgp_00207E40, after em_sgp_title_claim). 1, or 0
 * (a cursor the original has no textures for, or a builder refused:
 * reported). */
int em_title_gs_001AC7F0(unsigned cursor);
void em_title_gs_free(void);

#endif
