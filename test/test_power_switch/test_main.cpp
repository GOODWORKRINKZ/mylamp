#include <unity.h>

#include "effects/PowerSwitch.h"

using lamp::effects::PowerSwitch;

namespace {

constexpr uint8_t kBrightness = 96;
constexpr uint32_t kMinute = 60UL * 1000UL;

uint8_t shineAt(PowerSwitch& power, uint32_t nowMs) {
  power.tick(nowMs);
  return power.dimmed(kBrightness);
}

void test_the_lamp_starts_switched_on() {
  PowerSwitch power;
  TEST_ASSERT_TRUE(power.isOn());
  TEST_ASSERT_EQUAL_UINT8(kBrightness, shineAt(power, 0));
}

void test_it_goes_out_and_comes_back_smoothly() {
  PowerSwitch power;
  power.turnOff(1000);
  TEST_ASSERT_FALSE(power.isOn());

  uint8_t previous = shineAt(power, 1000);
  TEST_ASSERT_EQUAL_UINT8(kBrightness, previous);
  for (uint32_t passed = 50; passed < PowerSwitch::kFadeMs; passed += 50) {
    const uint8_t now = shineAt(power, 1000 + passed);
    TEST_ASSERT_TRUE(now <= previous);
    TEST_ASSERT_TRUE(now > 0);
    TEST_ASSERT_FALSE(power.isDark());
    previous = now;
  }
  TEST_ASSERT_EQUAL_UINT8(0, shineAt(power, 1000 + PowerSwitch::kFadeMs));
  TEST_ASSERT_TRUE(power.isDark());

  power.turnOn(60000);
  TEST_ASSERT_TRUE(shineAt(power, 60000 + PowerSwitch::kFadeMs / 2) < kBrightness / 2);
  TEST_ASSERT_FALSE(power.isDark());
  TEST_ASSERT_EQUAL_UINT8(kBrightness, shineAt(power, 60000 + PowerSwitch::kFadeMs));
}

void test_a_change_of_mind_goes_on_from_the_same_light() {
  PowerSwitch power;
  power.turnOff(0);
  const uint8_t halfway = shineAt(power, PowerSwitch::kFadeMs / 2);
  power.turnOn(PowerSwitch::kFadeMs / 2);
  TEST_ASSERT_EQUAL_UINT8(halfway, shineAt(power, PowerSwitch::kFadeMs / 2));
}

void test_the_timer_lets_the_light_go_out_over_the_last_minute() {
  PowerSwitch power;
  power.turnOffIn(30 * kMinute, 5000);
  TEST_ASSERT_EQUAL_UINT32(30 * kMinute, power.leftMs(5000));
  TEST_ASSERT_EQUAL_UINT8(kBrightness, shineAt(power, 5000 + 29 * kMinute - 1));

  power.tick(5000 + 29 * kMinute);
  const uint8_t late = shineAt(power, 5000 + 29 * kMinute + kMinute / 2);
  TEST_ASSERT_TRUE(late > 0 && late < kBrightness / 2);
  TEST_ASSERT_TRUE(power.isOn());

  TEST_ASSERT_EQUAL_UINT8(0, shineAt(power, 5000 + 30 * kMinute));
  TEST_ASSERT_FALSE(power.isOn());
  TEST_ASSERT_TRUE(power.isDark());
  TEST_ASSERT_EQUAL_UINT32(0, power.leftMs(5000 + 30 * kMinute));
}

void test_a_short_timer_shines_for_its_first_half() {
  PowerSwitch power;
  power.turnOffIn(kMinute, 0);
  TEST_ASSERT_EQUAL_UINT8(kBrightness, shineAt(power, kMinute / 2 - 1));
  power.tick(kMinute / 2);
  TEST_ASSERT_TRUE(shineAt(power, kMinute * 3 / 4) < kBrightness);
}

void test_a_timer_on_a_dark_lamp_lights_it() {
  PowerSwitch power;
  power.turnOff(0);
  power.tick(PowerSwitch::kFadeMs);
  power.turnOffIn(10 * kMinute, 10000);
  TEST_ASSERT_TRUE(power.isOn());
  TEST_ASSERT_EQUAL_UINT8(kBrightness, shineAt(power, 10000 + PowerSwitch::kFadeMs));
}

void test_calling_the_timer_off_brings_the_full_light_back() {
  PowerSwitch power;
  power.turnOffIn(2 * kMinute, 0);
  power.tick(kMinute);
  power.tick(kMinute + kMinute / 2);
  power.turnOffIn(0, kMinute + kMinute / 2);
  TEST_ASSERT_EQUAL_UINT32(0, power.leftMs(kMinute + kMinute / 2));
  TEST_ASSERT_EQUAL_UINT8(kBrightness, shineAt(power, 10 * kMinute));
  TEST_ASSERT_TRUE(power.isOn());
}

void test_without_a_timer_there_is_nothing_to_call_off() {
  PowerSwitch power;
  power.turnOff(0);
  power.tick(PowerSwitch::kFadeMs);
  power.turnOffIn(0, 5000);
  TEST_ASSERT_FALSE(power.isOn());
  TEST_ASSERT_EQUAL_UINT8(0, shineAt(power, 9000));
}

void test_the_clock_of_the_lamp_may_run_over() {
  PowerSwitch power;
  const uint32_t late = 0xFFFFFFFFUL - 100;
  power.turnOffIn(kMinute, late);
  TEST_ASSERT_EQUAL_UINT8(kBrightness, shineAt(power, late + 200));
  power.tick(late + kMinute / 2);
  TEST_ASSERT_EQUAL_UINT8(0, shineAt(power, late + kMinute));
}

void test_the_dimmest_light_does_not_vanish_before_its_time() {
  PowerSwitch power;
  power.turnOff(0);
  power.tick(PowerSwitch::kFadeMs - 10);
  TEST_ASSERT_EQUAL_UINT8(1, power.dimmed(1));
  TEST_ASSERT_EQUAL_UINT8(1, power.dimmed(32));
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_lamp_starts_switched_on);
  RUN_TEST(test_it_goes_out_and_comes_back_smoothly);
  RUN_TEST(test_a_change_of_mind_goes_on_from_the_same_light);
  RUN_TEST(test_the_timer_lets_the_light_go_out_over_the_last_minute);
  RUN_TEST(test_a_short_timer_shines_for_its_first_half);
  RUN_TEST(test_a_timer_on_a_dark_lamp_lights_it);
  RUN_TEST(test_calling_the_timer_off_brings_the_full_light_back);
  RUN_TEST(test_without_a_timer_there_is_nothing_to_call_off);
  RUN_TEST(test_the_clock_of_the_lamp_may_run_over);
  RUN_TEST(test_the_dimmest_light_does_not_vanish_before_its_time);
  return UNITY_END();
}
