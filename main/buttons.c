#include "buttons.h"

enum { DEBOUNCE_MS = 35, REPEAT_START_MS = 420, REPEAT_STEP_MS = 140, PLUS_HOLD_LIMIT_MS = 900 };

pearl_button_action pearl_buttons_update(pearl_buttons *b, bool minus, bool plus, uint32_t now)
{
    pearl_button_action action = {0};
    device_button_update(&b->minus, minus, now, DEBOUNCE_MS, REPEAT_START_MS);
    device_button_update(&b->plus, plus, now, DEBOUNCE_MS, REPEAT_START_MS);

    // The board's independent power switch cuts the regulator after a long + hold.
    // Stop repeating and leave enough time to release it. A chord must start early.
    bool plus_limit = plus && b->plus.pressed && now - b->plus.pressed_at >= PLUS_HOLD_LIMIT_MS;
    if (!b->chord_consumed && !plus_limit && minus && plus && b->minus.pressed && b->plus.pressed) {
        b->chord_consumed = b->chord_active = true;
        b->chord_at = now;
        b->repeat_direction = 0;
    }
    if (b->chord_consumed) {
        if (!minus || !plus) {
            action.show_help = b->chord_active;
            b->chord_active = false;
        }
        if (!minus && !plus && !b->minus.pressed && !b->plus.pressed)
            b->chord_consumed = false;
        if (b->chord_active) {
            uint32_t elapsed = now - b->chord_at;
            action.chord_active = true;
            action.shutdown = elapsed >= PEARL_SHUTDOWN_HOLD_MS;
            action.progress = action.shutdown ? 100 : elapsed * 100 / PEARL_SHUTDOWN_HOLD_MS;
            if (action.shutdown) b->chord_active = false;
        }
        return action;
    }
    if (plus_limit) {
        action.release_plus = true;
        return action;
    }
    // Give an incoming second button priority even while it is debouncing.
    if (minus && plus) return action;

    if (b->repeat_direction && !(b->repeat_direction < 0 ? b->minus.pressed : b->plus.pressed)) {
        b->repeat_direction = 0;
        action.show_help = true;
    }

    int held_direction = minus && b->minus.fired ? -1 : plus && b->plus.fired ? 1 : 0;
    if (held_direction && held_direction != b->repeat_direction) {
        b->repeat_direction = held_direction;
        b->repeat_at = now - REPEAT_STEP_MS;
    }
    if (b->repeat_direction && (b->repeat_direction < 0 ? minus : plus) &&
        now - b->repeat_at >= REPEAT_STEP_MS) {
        action.volume_delta = b->repeat_direction * 2;
        b->repeat_at = now;
    } else if (b->minus.tapped || b->plus.tapped) {
        action.volume_delta = b->minus.tapped ? -2 : 2;
    }
    return action;
}
