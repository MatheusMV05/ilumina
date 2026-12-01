// Testes nativos (rodam no PC): pio test -e native
#include <unity.h>

#include "HubProtocol.h"

void setUp() {}
void tearDown() {}

void test_not_watched_before_first_watch() { TEST_ASSERT_FALSE(HubProtocol::isWatched(0, false, 5000)); }
void test_watched_inside_window() { TEST_ASSERT_TRUE(HubProtocol::isWatched(1000, true, 30999)); }
void test_not_watched_after_window() { TEST_ASSERT_FALSE(HubProtocol::isWatched(1000, true, 31001)); }
void test_window_survives_millis_wrap() { TEST_ASSERT_TRUE(HubProtocol::isWatched(0xFFFFF000u, true, 0x00001000u)); }

void test_intervals() {
  TEST_ASSERT_EQUAL_UINT32(1000, HubProtocol::stateIntervalMs(true));
  TEST_ASSERT_EQUAL_UINT32(300000, HubProtocol::stateIntervalMs(false));
  TEST_ASSERT_EQUAL_UINT32(5000, HubProtocol::streetIntervalMs(true));
  TEST_ASSERT_EQUAL_UINT32(600000, HubProtocol::streetIntervalMs(false));
}

void test_device_id_from_mac() {
  const uint8_t mac[6] = {0x24, 0x6F, 0x28, 0xAB, 0x0C, 0x9E};
  char id[16];
  HubProtocol::formatDeviceId(mac, id, sizeof(id));
  TEST_ASSERT_EQUAL_STRING("poste-ab0c9e", id);
}

void test_fallback_tries_every_network_in_turn() {
  TEST_ASSERT_EQUAL_UINT8(1, HubProtocol::nextNetwork(0, 2));
  TEST_ASSERT_EQUAL_UINT8(0, HubProtocol::nextNetwork(1, 2));
  TEST_ASSERT_EQUAL_UINT8(0, HubProtocol::nextNetwork(0, 1));
  TEST_ASSERT_EQUAL_UINT8(0, HubProtocol::nextNetwork(0, 0));
}

void test_connects_with_clock_or_after_ntp_deadline() {
  TEST_ASSERT_TRUE(HubProtocol::mayConnect(true, 1000, 1001));
  TEST_ASSERT_FALSE(HubProtocol::mayConnect(false, 1000, 60999));
  TEST_ASSERT_TRUE(HubProtocol::mayConnect(false, 1000, 61000));
  TEST_ASSERT_FALSE(HubProtocol::mayConnect(false, 0xFFFFF000u, 0x00001000u));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_not_watched_before_first_watch);
  RUN_TEST(test_watched_inside_window);
  RUN_TEST(test_not_watched_after_window);
  RUN_TEST(test_window_survives_millis_wrap);
  RUN_TEST(test_intervals);
  RUN_TEST(test_device_id_from_mac);
  RUN_TEST(test_fallback_tries_every_network_in_turn);
  RUN_TEST(test_connects_with_clock_or_after_ntp_deadline);
  return UNITY_END();
}
