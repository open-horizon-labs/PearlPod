#pragma once
#include <stdbool.h>
// LVGL owner/lock required.
void pearl_power_hint_shutdown(void);
void pearl_power_hint_shutdown_help(void);
void pearl_power_hint_hide(void);
void pearl_power_hint_wake(bool held, unsigned percent);
void pearl_power_hint_volume(int direction, int level);
void pearl_power_hint_volume_hide(void);
