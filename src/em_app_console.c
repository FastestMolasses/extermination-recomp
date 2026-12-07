/* em_app_console.c — the application shell (em_app.h) for platforms without
 * a setup window yet (Linux; iOS, whose bundle carries its data: docs/IOS.md).
 * Messages go to stderr; nothing is built here.
 */
#include "em_app.h"

#include "em_data_root.h"

#include <stdio.h>

int em_app_setup_headless(const char *disc)
{
    (void)disc;
    fprintf(stderr, "setup: this platform has no built-in setup yet: in a checkout run "
                    "python3 tools/setup_assets.py --disc <your disc image>\n");
    return 1;
}

int em_app_ensure_data(void)
{
    if (em_data_root_kind() == EM_DATA_ROOT_CHECKOUT) return 0;
    EmAssetsCheck c;
    if (em_data_root_check(NULL, 1, &c) == EM_ASSETS_OK) return 0;
    char what[512];
    fprintf(stderr, "data: %s %s\n", em_data_root_path(), em_data_root_status_text(&c, what, sizeof what));
    return em_app_setup_headless(NULL) == 0 ? 0 : -1;
}

int em_app_rebuild_requested(void)
{
    return 0;
}

int em_app_relaunch_for_rebuild(void)
{
    fprintf(stderr, "setup: rebuilding the game data needs the setup, which this platform does not have yet\n");
    return 1;
}

void em_app_report_running(void)
{
}

void em_app_report_stop(const char *reason)
{
    (void)reason;
}
