#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef enum {
  PEARL_POWER_ACTIVE,
  PEARL_POWER_SCREEN_SLEEP,
  PEARL_POWER_DEEP_SLEEP
} pearl_power_action;
typedef struct {
  uint32_t now, last_activity, paused_since, screen_timeout, idle_timeout;
  bool playing, screen_asleep, network, busy, usb_connected, button_released,
      deep_supported, wall_suspected;
} pearl_power_input;
pearl_power_action pearl_power_decide(const pearl_power_input *in);
bool pearl_usb_host_guard(bool connected, bool seen, uint32_t now,
                          uint32_t last_seen, uint32_t grace_ms);
typedef struct {
  unsigned previous_mv, candidate_floor, hold_floor, confirmations, settle;
  bool screen_asleep, playing;
} pearl_plug_state;
// Observe once per second. USB data hosts have a separate, direct guard.
bool pearl_plug_observe(pearl_plug_state *state, unsigned mv, bool usb_host,
                        bool screen_asleep, bool playing);
unsigned pearl_wifi_retry_delay(unsigned attempt);
