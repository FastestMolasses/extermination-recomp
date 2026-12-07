/* em_data_install.h — make the game data in the data root from the player's
 * disc image (the first-launch setup's work, with or without a window).
 *
 *   1. em_disc_check: the image is Extermination (USA, SCUS-97112);
 *   2. free space for the data (EM_DATA_INSTALL_SPACE);
 *   3. em_assets_build(disc, <root>/assets.building, ...) — the native
 *      builder (src/assetbuild/), or its stub until that lands;
 *   4. the required files are there (em_data_root_check);
 *   5. the stamp (em_data_root_write_stamp), then assets.building replaces
 *      assets/ (renames: an old assets/ stays usable until the new one is
 *      complete, and is removed after).
 * Plain C, POSIX. The progress callback runs on the calling thread.
 */
#ifndef EM_DATA_INSTALL_H
#define EM_DATA_INSTALL_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The installed data's size is about 1.2 GB (413 files, 2026-12-07); the
 * check asks for more so that a full disk fails before the build starts. */
#define EM_DATA_INSTALL_SPACE (2ull * 1000 * 1000 * 1000)

typedef void (*EmInstallProgress)(int done, int total, const char *step, void *ud);

/* 0 on success. -1 with a player-facing reason in err on failure. */
int em_data_install(const char *disc, EmInstallProgress progress, void *ud, char *err, size_t errcap);

/* The builder in use: "stub (tools/setup_assets.py)" or "native". */
const char *em_data_install_builder(void);

#ifdef __cplusplus
}
#endif

#endif /* EM_DATA_INSTALL_H */
