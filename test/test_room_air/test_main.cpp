#include <unity.h>

#include <algorithm>

#include "AppConfig.h"
#include "FrameBuffer.h"
#include "MatrixLayout.h"
#include "WatchedLamp.h"
#include "sensors/RoomAir.h"

namespace {

using lamp::sensors::Air;
using lamp::sensors::Warmth;

constexpr uint32_t kSampleMs = 5000;
constexpr uint32_t kMinuteMs = 60UL * 1000UL;
constexpr float kAtRestC = 10.0f;
constexpr float kOfSixWattsC = 6.0f * lamp::config::kDegreesPerLightWatt;

void shine(Warmth& warmth, float watts, uint32_t minutes) {
  for (uint32_t elapsed = 0; elapsed < minutes * kMinuteMs; elapsed += kSampleMs) {
    warmth.add(watts, kSampleMs);
  }
}

float light_watts_of(lamp::Rgb color, uint8_t brightness) {
  const lamp::MatrixLayout layout;
  lamp::FrameBuffer frame(layout);
  frame.fill(color);
  return lamp::sensors::lightWattsOf(frame, brightness);
}

void test_a_brighter_picture_takes_more() {
  TEST_ASSERT_EQUAL_FLOAT(0.0f, light_watts_of({0, 0, 0}, 255));
  const float white = light_watts_of({255, 255, 255}, 255);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.21f * lamp::config::kPixelCount, white);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, white / 4.0f, light_watts_of({255, 255, 255}, 64));
  TEST_ASSERT_FLOAT_WITHIN(0.5f, white / 4.0f, light_watts_of({64, 64, 64}, 255));
}

void test_a_lamp_just_switched_on_is_cold_and_warms_up_slowly() {
  Warmth warmth;
  TEST_ASSERT_EQUAL_FLOAT(0.0f, warmth.settled());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, warmth.warmerByC(kAtRestC));
  shine(warmth, 6.0f, 1);
  TEST_ASSERT_LESS_THAN_FLOAT(1.0f, warmth.warmerByC(kAtRestC));
  shine(warmth, 6.0f, 19);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.632f, warmth.settled());
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 0.632f * (kAtRestC + kOfSixWattsC), warmth.warmerByC(kAtRestC));
  shine(warmth, 6.0f, 100);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, kAtRestC + kOfSixWattsC, warmth.warmerByC(kAtRestC));
}

void test_a_dark_lamp_is_warm_too() {
  Warmth warmth;
  shine(warmth, 0.0f, 120);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, kAtRestC, warmth.warmerByC(kAtRestC));
}

void test_a_restarted_lamp_is_still_warm() {
  Warmth warmth(true);
  warmth.add(6.0f, 0);
  TEST_ASSERT_EQUAL_FLOAT(kAtRestC, warmth.warmerByC(kAtRestC));
  warmth.add(6.0f, kSampleMs);
  TEST_ASSERT_EQUAL_FLOAT(kAtRestC + kOfSixWattsC, warmth.warmerByC(kAtRestC));
  // While little is known, the picture on the screen does not outweigh the ones before it.
  warmth.add(0.0f, kSampleMs);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, kAtRestC + kOfSixWattsC / 2.0f, warmth.warmerByC(kAtRestC));
}

void test_warmth_follows_the_picture() {
  Warmth warmth;
  shine(warmth, 6.0f, 120);
  shine(warmth, 0.0f, 20);
  TEST_ASSERT_FLOAT_WITHIN(0.1f, kAtRestC + 0.368f * kOfSixWattsC, warmth.warmerByC(kAtRestC));
}

void test_the_room_of_a_real_lamp_stays_put_while_its_pictures_change() {
  // What the lamp was showing before the first minute is not known, so its room is not trusted
  // until that has worn off.
  constexpr uint16_t kForgottenAfterSeconds = 40 * 60;
  Warmth warmth(true);
  uint16_t previous = 0;
  float coldest = 100.0f;
  float warmest = -100.0f;
  for (const WatchedMinute& minute : kWatchedLamp) {
    warmth.add(minute.lightCentiW / 100.0f, (minute.second - previous) * 1000UL);
    previous = minute.second;
    if (minute.second < kForgottenAfterSeconds) {
      continue;
    }
    const float room = minute.insideCentiC / 100.0f - warmth.warmerByC(kAtRestC);
    coldest = std::min(coldest, room);
    warmest = std::max(warmest, room);
  }
  // The sensor itself went up and down by 1.1 degrees.
  TEST_ASSERT_LESS_THAN_FLOAT(0.6f, warmest - coldest);
}

void test_the_room_is_cooler_and_damper_than_the_lamp() {
  Air inside;
  inside.temperatureC = 36.45f;
  inside.humidityPercent = 20.8f;
  const Air room = lamp::sensors::airInRoom(inside, 14.45f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 22.0f, room.temperatureC);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 47.9f, room.humidityPercent);
}

void test_nothing_to_take_off_changes_nothing() {
  Air inside;
  inside.temperatureC = 23.5f;
  inside.humidityPercent = 41.0f;
  const Air room = lamp::sensors::airInRoom(inside, 0.0f);
  TEST_ASSERT_EQUAL_FLOAT(23.5f, room.temperatureC);
  TEST_ASSERT_EQUAL_FLOAT(41.0f, room.humidityPercent);
}

void test_air_never_holds_more_water_than_it_can() {
  Air inside;
  inside.temperatureC = 40.0f;
  inside.humidityPercent = 90.0f;
  TEST_ASSERT_EQUAL_FLOAT(100.0f, lamp::sensors::airInRoom(inside, 20.0f).humidityPercent);
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_a_brighter_picture_takes_more);
  RUN_TEST(test_a_lamp_just_switched_on_is_cold_and_warms_up_slowly);
  RUN_TEST(test_a_dark_lamp_is_warm_too);
  RUN_TEST(test_a_restarted_lamp_is_still_warm);
  RUN_TEST(test_warmth_follows_the_picture);
  RUN_TEST(test_the_room_of_a_real_lamp_stays_put_while_its_pictures_change);
  RUN_TEST(test_the_room_is_cooler_and_damper_than_the_lamp);
  RUN_TEST(test_nothing_to_take_off_changes_nothing);
  RUN_TEST(test_air_never_holds_more_water_than_it_can);
  return UNITY_END();
}
