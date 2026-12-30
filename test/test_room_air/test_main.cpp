#include <unity.h>

#include "AppConfig.h"
#include "FrameBuffer.h"
#include "MatrixLayout.h"
#include "sensors/RoomAir.h"

namespace {

using lamp::sensors::Air;
using lamp::sensors::Warmth;

constexpr uint32_t kSampleMs = 5000;
constexpr uint32_t kMinuteMs = 60UL * 1000UL;

void shine(Warmth& warmth, float watts, uint32_t minutes) {
  for (uint32_t elapsed = 0; elapsed < minutes * kMinuteMs; elapsed += kSampleMs) {
    warmth.add(watts, kSampleMs);
  }
}

float watts_of(lamp::Rgb color, uint8_t brightness) {
  const lamp::MatrixLayout layout;
  lamp::FrameBuffer frame(layout);
  frame.fill(color);
  return lamp::sensors::wattsOf(frame, brightness);
}

void test_a_brighter_picture_takes_more() {
  const float dark = watts_of({0, 0, 0}, 255);
  TEST_ASSERT_GREATER_THAN_FLOAT(0.0f, dark);  // A dark strip is not a cold one.
  const float white = watts_of({255, 255, 255}, 255);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.21f * lamp::config::kPixelCount, white - dark);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, (white - dark) / 4.0f, watts_of({255, 255, 255}, 64) - dark);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, (white - dark) / 4.0f, watts_of({64, 64, 64}, 255) - dark);
}

void test_a_lamp_just_switched_on_is_cold_and_warms_up_slowly() {
  Warmth warmth;
  TEST_ASSERT_EQUAL_FLOAT(0.0f, warmth.watts());
  shine(warmth, 6.0f, 1);
  TEST_ASSERT_LESS_THAN_FLOAT(0.5f, warmth.watts());
  shine(warmth, 6.0f, 19);
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 6.0f * 0.632f, warmth.watts());
  shine(warmth, 6.0f, 100);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 6.0f, warmth.watts());
}

void test_a_restarted_lamp_is_still_warm() {
  Warmth warmth(true);
  warmth.add(6.0f, 0);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, warmth.watts());
  warmth.add(6.0f, kSampleMs);
  TEST_ASSERT_EQUAL_FLOAT(6.0f, warmth.watts());
  // While little is known, the picture on the screen does not outweigh the ones before it.
  warmth.add(0.0f, kSampleMs);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 3.0f, warmth.watts());
}

void test_warmth_follows_the_picture() {
  Warmth warmth;
  shine(warmth, 6.0f, 120);
  shine(warmth, 3.0f, 20);
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 3.0f + 3.0f * 0.368f, warmth.watts());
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
  RUN_TEST(test_a_restarted_lamp_is_still_warm);
  RUN_TEST(test_warmth_follows_the_picture);
  RUN_TEST(test_the_room_is_cooler_and_damper_than_the_lamp);
  RUN_TEST(test_nothing_to_take_off_changes_nothing);
  RUN_TEST(test_air_never_holds_more_water_than_it_can);
  return UNITY_END();
}
