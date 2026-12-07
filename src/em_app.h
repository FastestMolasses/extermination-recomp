/* em_app.h — the application shell around the game: first-launch setup,
 * quitting, and telling the player when the game stopped.
 *
 * main.c calls these around the engine; nothing here is game logic and none
 * of it runs in a checkout (EM_DATA_ROOT_CHECKOUT) or a headless run, so
 * `make run`, the tests and the captures behave exactly as before.
 *
 * Implementations: src/platform/mac/em_app_mac.m (Cocoa: the setup window,
 * the menu bar, alerts) and src/em_app_console.c (Linux, iOS, and any
 * platform without a shell yet: messages on stderr).
 */
#ifndef EM_APP_H
#define EM_APP_H

#ifdef __cplusplus
extern "C" {
#endif

/* After em_data_root_enter: make sure the data root holds this version's
 * game data. In a USER / EXPLICIT root whose data is missing, incomplete or
 * outdated this runs the first-launch setup (choose the disc image, build,
 * progress, errors); with EM_SETUP_REBUILD=1 it runs the setup even when the
 * data checks out (cancelling it then starts the game with the data there). 0: start the game. 1: the player quit. -1: no data and
 * no way to make it here (the message is on stderr). */
int em_app_ensure_data(void);

/* Setup without a window (macOS): EM_SETUP_DISC=<image> builds the data
 * from that image into the data root, printing progress, then exits; for
 * scripted installs and the headless test of the flow. 0 ok, nonzero failed.
 * Called by em_app_ensure_data when EM_SETUP_DISC is set. */
int em_app_setup_headless(const char *disc);

/* "Rebuild Game Data…" (the app menu, macOS): the player asked to make the
 * game data again from the disc image (a damaged install, a new version of
 * the builder). The game quits through its normal path (a save in progress
 * finishes first); then main calls em_app_relaunch_for_rebuild, which starts
 * the app again with EM_SETUP_REBUILD=1 so the setup runs even though the
 * data checks out. EM_APP_REBUILD_ON_EXIT=1 acts as if the item was chosen
 * (a developer switch, for the headless test). */
int em_app_rebuild_requested(void);
/* Replaces the process with a new start of the app; returns only on failure
 * (nonzero, the reason on stderr). */
int em_app_relaunch_for_rebuild(void);

/* Another running copy holds the data folder (EM_DATA_ROOT_BUSY): bring
 * that copy to the front, or say so when it cannot be found. Nothing in a
 * headless run. */
void em_app_report_running(void);

/* The game stopped on its own (a fail-stop, or a file it could not open)
 * with `reason` (may be NULL). Outside a checkout and a headless run this
 * tells the player what happened and where the log is. */
void em_app_report_stop(const char *reason);

#ifdef __cplusplus
}
#endif

#endif /* EM_APP_H */
