#pragma once
#include <stdbool.h>
#include <stdint.h>

static inline bool pearl_speed_valid(int percent) {
    return percent == 75 || percent == 125 || percent == 175 ||
           (percent >= 80 && percent <= 200 && percent % 10 == 0);
}

static inline int pearl_speed_step(int percent, int direction) {
    if (direction < 0) return percent <= 80 ? 75 : (percent - 1) / 10 * 10;
    if (percent >= 200) return 200;
    return percent < 80 ? 80 : (percent / 10 + 1) * 10;
}

/* I2S uses a fixed 48 kHz sink. Bookmarks and chapters use source time. */
static inline uint64_t pearl_speed_source_ms(uint64_t output_frames, unsigned percent) {
    return output_frames * percent / (48 * 100);
}
