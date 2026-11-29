#pragma once
#include <stdbool.h>
// LVGL owner/lock required. Show chord progress or a brief instruction after release.
void pearl_power_hint_update(bool held, unsigned percent);
void pearl_power_hint_plus_limit(void);
void pearl_power_hint_hide(void);
// Boot wake gate: same presentation, with no library/audio initialization.
void pearl_power_hint_wake(bool held, unsigned percent);
void pearl_power_hint_volume(int direction, int level);
void pearl_power_hint_volume_hide(void);
