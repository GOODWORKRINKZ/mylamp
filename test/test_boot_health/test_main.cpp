#include <unity.h>

#include "update/BootHealth.h"

namespace {

using lamp::update::BootHealth;
using lamp::update::BootVerdict;

void assertVerdict(BootVerdict expected, BootVerdict actual) {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), static_cast<int>(actual));
}

void test_firmware_installed_by_cable_is_never_judged() {
  BootHealth health(false);
  assertVerdict(BootVerdict::kNone, health.observe(BootHealth::kProvingTimeMs, true));
  assertVerdict(BootVerdict::kNone, health.observe(BootHealth::kPatienceMs, false));
}

void test_reachable_firmware_is_kept_once_after_the_proving_time() {
  BootHealth health(true);
  assertVerdict(BootVerdict::kNone, health.observe(1000, true));
  assertVerdict(BootVerdict::kNone, health.observe(BootHealth::kProvingTimeMs - 1, true));
  assertVerdict(BootVerdict::kKeep, health.observe(BootHealth::kProvingTimeMs, true));
  assertVerdict(BootVerdict::kNone, health.observe(BootHealth::kProvingTimeMs + 1, true));
  assertVerdict(BootVerdict::kNone, health.observe(BootHealth::kPatienceMs + 1, false));
}

void test_unreachable_firmware_is_dropped_only_when_patience_ends() {
  BootHealth health(true);
  assertVerdict(BootVerdict::kNone, health.observe(BootHealth::kProvingTimeMs, false));
  assertVerdict(BootVerdict::kNone, health.observe(BootHealth::kPatienceMs - 1, false));
  assertVerdict(BootVerdict::kRollBack, health.observe(BootHealth::kPatienceMs, false));
  assertVerdict(BootVerdict::kNone, health.observe(BootHealth::kPatienceMs + 1, false));
}

void test_network_that_comes_back_late_saves_the_firmware() {
  BootHealth health(true);
  assertVerdict(BootVerdict::kNone, health.observe(BootHealth::kPatienceMs - 1, false));
  assertVerdict(BootVerdict::kKeep, health.observe(BootHealth::kPatienceMs, true));
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_firmware_installed_by_cable_is_never_judged);
  RUN_TEST(test_reachable_firmware_is_kept_once_after_the_proving_time);
  RUN_TEST(test_unreachable_firmware_is_dropped_only_when_patience_ends);
  RUN_TEST(test_network_that_comes_back_late_saves_the_firmware);
  return UNITY_END();
}
