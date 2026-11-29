#include "power_policy.h"
#include "device_power.h"
#include "wifi_station.h"
pearl_power_action pearl_power_decide(const pearl_power_input *in) {
  if (!in) return PEARL_POWER_ACTIVE;
  device_power_input policy = {
    .now=in->now, .last_activity=in->last_activity, .paused_since=in->paused_since,
    .screen_timeout=in->screen_timeout, .idle_timeout=in->idle_timeout,
    .playing=in->playing, .screen_asleep=in->screen_asleep,
    .inhibit_sleep=in->network, .busy=in->busy, .usb_connected=in->usb_connected||in->wall_suspected,
    .button_released=in->button_released, .deep_supported=in->deep_supported
  };
  return (pearl_power_action)device_power_decide(&policy);
}
bool pearl_usb_host_guard(bool connected, bool seen, uint32_t now,
                          uint32_t last_seen, uint32_t grace_ms) {
  return device_usb_host_guard(connected, seen, now, last_seen, grace_ms);
}
bool pearl_plug_observe(pearl_plug_state *state, unsigned mv, bool usb_host,
                        bool screen_asleep, bool playing) {
  // The measured wall supply raised cell voltage by 72–76 mV.
  enum { RISE_MV=50, FALL_MV=45, HOLD_MARGIN_MV=35, CONFIRMATIONS=3 };
  if (mv<2500 || mv>4350) {
    *state=(pearl_plug_state){0};
    return false;
  }

  unsigned previous=state->previous_mv;
  bool load_changed=state->screen_asleep!=screen_asleep || state->playing!=playing;
  state->screen_asleep=screen_asleep;
  state->playing=playing;
  state->previous_mv=mv;
  if (load_changed) state->settle=2;
  if (!previous || state->settle) {
    if (state->settle) state->settle--;
    state->confirmations=0;
    return state->hold_floor!=0;
  }
  if (state->hold_floor) {
    if (mv<state->hold_floor || previous>=mv+FALL_MV) state->hold_floor=0;
    return state->hold_floor!=0;
  }
  if (usb_host) {
    state->confirmations=0;
    return false;
  }
  if (mv>=previous+RISE_MV) {
    state->candidate_floor=previous+HOLD_MARGIN_MV;
    state->confirmations=1;
  } else if (state->confirmations) {
    if (mv<state->candidate_floor) state->confirmations=0;
    else if (++state->confirmations==CONFIRMATIONS) {
      state->hold_floor=state->candidate_floor;
      state->confirmations=0;
    }
  }
  return state->hold_floor!=0;
}

unsigned pearl_wifi_retry_delay(unsigned attempt) {
  return wifi_station_retry_delay_ms(attempt, WIFI_STATION_RETRY_READER)/1000;
}
