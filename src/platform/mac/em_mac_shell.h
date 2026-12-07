/* em_mac_shell.h — the macOS application shell shared by the game window
 * (em_platform_mac.m) and the first-launch setup (em_app_mac.m): the menu bar
 * and the quit path. docs/MACOS_APP.md "The app".
 */
#ifndef EM_MAC_SHELL_H
#define EM_MAC_SHELL_H

#ifdef __cplusplus
extern "C" {
#endif

/* NSApp, its activation policy and the menu bar (application menu with
 * About / Hide / Quit, the Window menu with Full Screen). Idempotent. */
void em_mac_shell_install(int visible);

/* Quit (the menu's Quit, Cmd-Q). The handler decides (the setup window
 * stops its modal loop; the game asks for confirmation outside a checkout).
 * NULL restores the default: em_mac_shell_request_quit. */
void em_mac_shell_set_quit_handler(void (*handler)(void));

/* The game loop's quit request, read (and cleared) by em_window_poll. */
void em_mac_shell_request_quit(void);
int  em_mac_shell_take_quit(void);

/* A disc image handed to the app by Finder (dropped on its icon, or Open
 * With): the handler gets its path. NULL ignores them (the game running). */
void em_mac_shell_set_open_handler(void (*handler)(const char *path));

/* "Rebuild Game Data…" in the application menu (present outside a checkout):
 * enabled while a handler is set (the game running), which decides. */
void em_mac_shell_set_rebuild_handler(void (*handler)(void));

/* "Quit Extermination? ..." — 1 when the player chose Quit. */
int em_mac_shell_confirm_quit(const char *detail);

#ifdef __cplusplus
}
#endif

#endif /* EM_MAC_SHELL_H */
