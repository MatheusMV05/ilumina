#include "HubProtocol.h"

#include <stdio.h>

namespace HubProtocol {

bool isWatched(uint32_t lastWatchMs, bool everWatched, uint32_t nowMs) {
  return everWatched && nowMs - lastWatchMs <= WATCH_WINDOW_MS;
}

uint32_t stateIntervalMs(bool watched) { return watched ? 1000 : 300000; }

uint32_t streetIntervalMs(bool watched) { return watched ? 5000 : 600000; }

void formatDeviceId(const uint8_t mac[6], char *out, size_t size) {
  snprintf(out, size, "poste-%02x%02x%02x", mac[3], mac[4], mac[5]);
}

uint8_t nextNetwork(uint8_t current, uint8_t count) {
  return count == 0 ? 0 : (current + 1) % count;
}

bool mayConnect(bool clockSynced, uint32_t wifiUpSinceMs, uint32_t nowMs) {
  return clockSynced || nowMs - wifiUpSinceMs >= NTP_DEADLINE_MS;
}

}  // namespace HubProtocol
