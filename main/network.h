#pragma once
#include <stdbool.h>
#define PEARL_WIFI_SCAN_LIMIT WIFI_STATION_SCAN_LIMIT
#include "wifi_config.h"
typedef wifi_station_ap pearl_wifi_ap;
#include "wifi_provisioning.h"
typedef device_wifi_state pearl_network_state;
#ifdef PEARL_UI_HOST
static inline pearl_network_state pearl_network_snapshot(void) {
  return (pearl_network_state){.message = "WiFi is off"};
}
static unsigned host_wifi_setup_requests;
static inline void pearl_network_setup(void) { host_wifi_setup_requests++; }
static inline void pearl_network_connect(void) {}
static inline void pearl_network_off(void) {}
#else
void pearl_network_init(void);
bool pearl_network_enabled(void);
bool pearl_network_connected(void);
device_wifi_profiles_state pearl_network_profiles(void);
pearl_network_state pearl_network_snapshot(void);
void pearl_network_setup(void);
void pearl_network_connect(void);
void pearl_network_scan(void);
void pearl_network_off(void);
bool pearl_network_shutdown(void);
#endif
