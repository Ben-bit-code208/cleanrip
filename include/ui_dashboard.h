#ifndef UI_DASHBOARD_H
#define UI_DASHBOARD_H

#include <gccore.h>

typedef enum {
    UI_ACTION_NONE = 0,
    UI_ACTION_DUMP_WUD,
    UI_ACTION_DUMP_WUX,
    UI_ACTION_EXTRACT_KEY,
    UI_ACTION_RESUME,
    UI_ACTION_VERIFY,
    UI_ACTION_DIAGNOSTICS,
    UI_ACTION_BACK
} ui_action_t;

void ui_dashboard_init(void);
ui_action_t ui_dashboard_show(const char *iosver, const char *ahb, const char *drive_chip, const char *disc_type, const char *storage_line);
void ui_show_status(const char *title, const char *line1, const char *line2, const char *line3);
int  ui_confirm(const char *title, const char *question);
void ui_draw_dump_screen(int pct, double speed_mbs, double eta_sec, u64 written, u64 total, u64 bad, u64 retries, const char *fmt, const char *msg);

#endif
