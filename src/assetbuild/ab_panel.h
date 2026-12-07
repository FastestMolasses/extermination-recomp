/* ab_panel.h - the status panel's page files: BATTERY (the port's tools/export_panel.py
 * battery_emba) and the ITEM root (tools/export_item_root.py item_root_emir, its drawers 0020F170 /
 * 0020F2A0 run on the EE interpreter), with the decomp's export_ui.pack_shelf / parse_outer. */
#ifndef AB_PANEL_H
#define AB_PANEL_H
#include "ab.h"
#include "ab_tex.h"

/* res: GS memory with the page's module uploaded (the residency probes of it) */
void ab_battery_emba(ab_ctx *c, const ab_residency *res, ab_buf *out);
void ab_item_root_emir(ab_ctx *c, const ab_residency *res, ab_buf *out);
/* the analog-trail commands' float positions, x and y each, in command order; the count */
int ab_item_root_trails(ab_ctx *c, double *xy, int cap);
/* status_hub_atlas.emha: res is the first level's world (no page open) */
void ab_status_hub_emha(ab_ctx *c, const ab_residency *res, ab_buf *out);

#endif
