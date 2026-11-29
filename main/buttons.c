#include "buttons.h"

enum { DEBOUNCE_MS = 35, REPEAT_START_MS = 420, REPEAT_STEP_MS = 140, HARDWARE_POWER_HINT_MS = 650 };

pearl_button_action pearl_buttons_update(pearl_buttons *b, bool minus, bool plus, uint32_t now)
{
    pearl_button_action action = {0};
    bool minus_was_held = b->minus.fired, plus_was_held = b->plus.fired;
    bool repeat_start = device_button_update(&b->minus, minus, now, DEBOUNCE_MS, REPEAT_START_MS);
    // GPIO48 also drives the board's independent three-second power switch.
    // Reserve + for taps and never encourage a prolonged press for volume.
    action.plus_hold_started = device_button_update(&b->plus, plus, now, DEBOUNCE_MS, HARDWARE_POWER_HINT_MS);
    action.plus_hold_released = plus_was_held && !b->plus.fired;
    action.minus_hold_released = minus_was_held && !b->minus.fired && !plus_was_held && !plus && !b->plus.pressed;
    if (plus || b->plus.pressed || action.plus_hold_released) return action;

    if (b->plus.tapped) action.volume_delta = 2;
    else if (b->minus.tapped) action.volume_delta = -2;
    else if (minus && b->minus.fired && (repeat_start || now - b->last_repeat >= REPEAT_STEP_MS)) {
        action.volume_delta = -2;
        b->last_repeat = now;
    }
    return action;
}
