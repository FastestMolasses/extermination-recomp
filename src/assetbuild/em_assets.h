/* em_assets.h - the native asset builder: the game's files from the player's own disc image.
 *
 * One entry point for the app's first-launch setup screen. It reads only the disc image it is
 * given (an ISO9660 image of Extermination, USA, SCUS-97112, whose boot ELF is the pinned
 * original), needs no Python, no emulator and no decomp checkout, and writes the files the game
 * opens into out_dir (the folder the port calls `assets/`). Each step is a faithful C port of one
 * step of tools/asset_recipe.json; the per-step state and proof is docs/NATIVE_ASSETS.md.
 *
 * Clean-room, zero third-party dependencies (C11 + the C library + POSIX/Win32 file mapping).
 */
#ifndef EM_ASSETS_H
#define EM_ASSETS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Progress: called before each step (done = steps finished so far, step = its recipe name) and
 * once at the end (done == total, step == NULL). May be NULL. */
typedef void (*em_assets_progress_fn)(int done, int total, const char *step, void *ud);

/* Build every asset from the disc image at disc_path into out_dir (created if missing).
 * Returns EM_ASSETS_BUILD_OK (0) when every file was made. On failure returns a nonzero code and
 * em_assets_error() says why in one human-readable sentence (which step, what went wrong).
 * Not reentrant: one build at a time per process. */
int em_assets_build(const char *disc_path, const char *out_dir,
                    em_assets_progress_fn progress, void *ud);

/* The last build's error message ("" after a success). Valid until the next build. */
const char *em_assets_error(void);

enum {
    EM_ASSETS_BUILD_OK = 0,
    EM_ASSETS_BUILD_ERR_DISC = 1,       /* not an ISO9660 image, unreadable, or not SCUS-97112 */
    EM_ASSETS_BUILD_ERR_STEP = 2,       /* a step failed (the error names it) */
    EM_ASSETS_BUILD_ERR_OUTPUT = 3,     /* out_dir could not be written */
    EM_ASSETS_BUILD_INCOMPLETE = 4      /* every native step ran, but some steps have no native port yet */
};

/* ---- Tool options (the CLI and the proof scripts; the app needs none of this) ---------------- */

typedef struct em_assets_opts {
    const char *disc_path;
    const char *out_dir;
    const char *elf_path;      /* use this boot ELF instead of the disc's (a rebuilt test image);
                                  it must still be the pinned original */
    const char *const *only;   /* NULL-terminated list of step names to run, or NULL for all */
    const char *log_path;      /* if set, a TSV of every file each step wrote (step, path, size) */
    const char *ref_dir;       /* testing one step: earlier steps' files missing from out_dir are
                                  read from here (a finished assets/ tree), never written */
    em_assets_progress_fn progress;
    void *ud;
    int keep_going;            /* run every step even after a failure */
} em_assets_opts;

int em_assets_build_ex(const em_assets_opts *opts);

/* The recipe: step count, each step's name, and whether it has a native port. */
int em_assets_step_count(void);
const char *em_assets_step_name(int i);
int em_assets_step_native(int i);

#ifdef __cplusplus
}
#endif

#endif
