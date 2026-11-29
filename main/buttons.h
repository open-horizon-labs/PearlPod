#pragma once
#include "device_input.h"

enum { PEARL_BUTTON_HOLD_MS = 1800, PEARL_SHUTDOWN_HOLD_MS = 2000 };

typedef struct {
    device_button minus, plus;
    uint32_t chord_at, repeat_at;
    int repeat_direction;
    bool chord_active, chord_consumed;
} pearl_buttons;

typedef struct {
    int volume_delta;
    unsigned progress;
    bool chord_active, shutdown, show_help, release_plus;
} pearl_button_action;

pearl_button_action pearl_buttons_update(pearl_buttons *buttons, bool minus, bool plus, uint32_t now);
