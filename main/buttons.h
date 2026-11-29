#pragma once
#include "device_input.h"

enum { PEARL_BUTTON_HOLD_MS = 1800 };

typedef struct {
    device_button minus, plus;
    uint32_t last_repeat;
} pearl_buttons;

typedef struct {
    int volume_delta;
    bool plus_hold_started, plus_hold_released, minus_hold_released;
} pearl_button_action;

pearl_button_action pearl_buttons_update(pearl_buttons *buttons, bool minus, bool plus, uint32_t now);
