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
 * progress, errors). 0: start the game. 1: the player quit. -1: no data and
 * no way to make it here (the message is on stderr). */
int em_app_ensure_data(void);

/* Setup without a window (macOS): EM_SETUP_DISC=<image> builds the data
 * from that image into the data root, printing progress, then exits; for
 * scripted installs and the headless test of the flow. 0 ok, nonzero failed.
 * Called by em_app_ensure_data when EM_SETUP_DISC is set. */
int em_app_setup_headless(const char *disc);

/* The game stopped on its own (a fail-stop, or a file it could not open)
 * with `reason` (may be NULL). Outside a checkout and a headless run this
 * tells the player what happened and where the log is. */
void em_app_report_stop(const char *reason);

#ifdef __cplusplus
}
#endif

#endif /* EM_APP_H */
