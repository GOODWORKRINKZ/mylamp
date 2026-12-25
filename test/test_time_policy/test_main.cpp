#include <unity.h>

#include "time/TimePlanner.h"

namespace {

void test_online_enables_ntp_sync() {
  const lamp::time::ClockSettings clock;
  const lamp::time::PlannedTimeState state = lamp::time::TimePlanner().plan(clock, true, false);

  TEST_ASSERT_TRUE(state.ntpSyncEnabled);
  TEST_ASSERT_TRUE(state.clockOverlayVisible);
  TEST_ASSERT_FALSE(state.usingCachedTime);
  TEST_ASSERT_EQUAL_STRING("Clock: NTP", state.statusLine.c_str());
}

void test_offline_can_show_cached_time() {
  const lamp::time::ClockSettings clock;
  const lamp::time::PlannedTimeState state = lamp::time::TimePlanner().plan(clock, false, true);

  TEST_ASSERT_FALSE(state.ntpSyncEnabled);
  TEST_ASSERT_TRUE(state.clockOverlayVisible);
  TEST_ASSERT_TRUE(state.usingCachedTime);
  TEST_ASSERT_EQUAL_STRING("Clock: cached", state.statusLine.c_str());
}

void test_offline_hides_clock_without_cached_time() {
  const lamp::time::ClockSettings clock;
  const lamp::time::PlannedTimeState state = lamp::time::TimePlanner().plan(clock, false, false);

  TEST_ASSERT_FALSE(state.ntpSyncEnabled);
  TEST_ASSERT_FALSE(state.clockOverlayVisible);
  TEST_ASSERT_FALSE(state.usingCachedTime);
  TEST_ASSERT_EQUAL_STRING("Clock: unavailable", state.statusLine.c_str());
}

void test_offline_hides_cached_time_when_told_to() {
  lamp::time::ClockSettings clock;
  clock.showCachedTimeWhenOffline = false;
  const lamp::time::PlannedTimeState state = lamp::time::TimePlanner().plan(clock, false, true);

  TEST_ASSERT_FALSE(state.clockOverlayVisible);
  TEST_ASSERT_EQUAL_STRING("Clock: unavailable", state.statusLine.c_str());
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_online_enables_ntp_sync);
  RUN_TEST(test_offline_can_show_cached_time);
  RUN_TEST(test_offline_hides_clock_without_cached_time);
  RUN_TEST(test_offline_hides_cached_time_when_told_to);
  return UNITY_END();
}
