/* em_disc_check.h — is this file the player's Extermination disc image?
 *
 * The first-launch setup (docs/MACOS_APP.md) checks the image the player
 * chooses before the asset builder runs, so a wrong file gets a clear answer
 * at once: not a disc image, a raw .bin, another PlayStation 2 game (with its
 * product code and region), or a modified Extermination. The rule is the one
 * tools/setup_assets.py applies: an ISO9660 image whose boot program
 * SCUS_971.12 has the pinned SHA-1 (the USA release, SCUS-97112).
 *
 * Reads the volume descriptor, the root directory, SYSTEM.CNF and the boot
 * program (1.5 MB); never writes. Plain C, no OS calls beyond stdio.
 */
#ifndef EM_DISC_CHECK_H
#define EM_DISC_CHECK_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EM_DISC_BOOT_NAME  "SCUS_971.12"
#define EM_DISC_BOOT_SHA1  "2cca045edce7db2af2c865bd80b46f79661608f0"

typedef enum {
    EM_DISC_OK = 0,
    EM_DISC_UNREADABLE,    /* cannot open / read the file */
    EM_DISC_RAW_IMAGE,     /* 2352-byte raw sectors (.bin): convert to .iso */
    EM_DISC_NOT_ISO,       /* no ISO9660 volume descriptor */
    EM_DISC_NOT_PS2,       /* ISO9660, but no SYSTEM.CNF boot line */
    EM_DISC_OTHER_GAME,    /* a PS2 disc whose boot program is another product */
    EM_DISC_MODIFIED,      /* Extermination's boot program, not the pinned bytes */
} EmDiscStatus;

typedef struct {
    EmDiscStatus status;
    char product[16];      /* "SCUS-97112" from SYSTEM.CNF's BOOT2, "" when none */
    char region[48];       /* from the product prefix, "" when unknown */
    char video[8];         /* SYSTEM.CNF VMODE ("NTSC" / "PAL"), "" when absent */
    char sha1[41];         /* the boot program's SHA-1 when read */
    char message[512];     /* player-facing, one paragraph */
} EmDiscInfo;

/* Check `path`. `elf_override` (a developer aid, NULL normally): take the
 * boot program's bytes from this file instead of the image, as
 * tools/setup_assets.py --elf does for a rebuilt image. Returns info->status. */
EmDiscStatus em_disc_check(const char *path, const char *elf_override, EmDiscInfo *info);

/* SHA-1 of a buffer as 40 lowercase hex digits (+ NUL). */
void em_disc_sha1_hex(const uint8_t *data, size_t len, char out[41]);

#ifdef __cplusplus
}
#endif

#endif /* EM_DISC_CHECK_H */
