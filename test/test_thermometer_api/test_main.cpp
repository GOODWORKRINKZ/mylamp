#include <unity.h>

#include <string>

#include "AppConfig.h"
#include "sensors/RoomAir.h"
#include "settings/AppSettings.h"
#include "web/ThermometerJson.h"

namespace {

using lamp::web::ThermometerReading;

constexpr uint32_t kMinuteMs = 60UL * 1000UL;

// The lamp as main.cpp builds it, when it has shown `lightWatts` since it was switched on.
ThermometerReading read(const lamp::settings::AppSettings& settings, float lightWatts,
                        uint32_t minutes, float insideC) {
  ThermometerReading reading;
  reading.available = true;
  reading.inside.temperatureC = insideC;
  reading.inside.humidityPercent = 20.8f;
  for (uint32_t minute = 0; minute < minutes; ++minute) {
    reading.warmth.add(lightWatts, kMinuteMs);
  }
  reading.room = lamp::sensors::airInRoom(
      reading.inside, reading.warmth.warmerByC(settings.thermometer.warmthAtRestC));
  return reading;
}

ThermometerReading read(const lamp::settings::AppSettings& settings) {
  return read(settings, 6.0f, 240, 36.4f);
}

std::string refuse(const std::string& actual, const ThermometerReading& reading) {
  lamp::settings::AppSettings settings;
  std::string error;
  TEST_ASSERT_FALSE(lamp::web::applyActualTemperature(actual, reading, settings, error));
  TEST_ASSERT_EQUAL_FLOAT(lamp::config::kWarmthAtRestC, settings.thermometer.warmthAtRestC);
  return error;
}

void test_after_the_lesson_the_lamp_shows_what_the_thermometer_does() {
  lamp::settings::AppSettings settings;
  std::string error;
  TEST_ASSERT_TRUE(lamp::web::applyActualTemperature("22.4", read(settings), settings, error));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 11.0f, settings.thermometer.warmthAtRestC);
  TEST_ASSERT_EQUAL_STRING(
      "{\"temperatureC\":22.4,\"humidityPercent\":46.67,\"rawC\":36.4,\"rawHumidityPercent\":20.8,"
      "\"offsetC\":-14}",
      lamp::web::buildThermometerJson(read(settings)).c_str());
}

void test_a_lesson_holds_for_another_picture() {
  lamp::settings::AppSettings settings;
  std::string error;
  TEST_ASSERT_TRUE(lamp::web::applyActualTemperature("22.4", read(settings), settings, error));
  const ThermometerReading dark = read(settings, 0.0f, 240, 33.4f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 22.4f, dark.room.temperatureC);
  const ThermometerReading bright = read(settings, 10.0f, 240, 38.4f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 22.4f, bright.room.temperatureC);
}

void test_a_lamp_not_quite_warm_teaches_the_same() {
  // Twenty minutes after it was switched on, in steps of a minute: 1 - 0.95^20.
  constexpr float kGained = 0.6415f;
  const ThermometerReading reading = read({}, 6.0f, 20, 22.4f + kGained * 14.0f);
  lamp::settings::AppSettings settings;
  std::string error;
  TEST_ASSERT_TRUE(lamp::web::applyActualTemperature("22.4", reading, settings, error));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 11.0f, settings.thermometer.warmthAtRestC);
}

void test_what_is_no_temperature_of_a_room_is_refused() {
  const ThermometerReading reading = read({});
  for (const char* actual : {"", "warm", "22,5", "22 C", "nan", "-31", "61", "1e9"}) {
    TEST_ASSERT_EQUAL_STRING_MESSAGE("invalid-temperature", refuse(actual, reading).c_str(), actual);
  }
}

void test_an_impossible_difference_is_refused() {
  TEST_ASSERT_EQUAL_STRING("too-far", refuse("-25", read({})).c_str());
  TEST_ASSERT_EQUAL_STRING("too-far", refuse("50", read({})).c_str());
}

void test_a_cold_lamp_and_a_missing_sensor_teach_nothing() {
  const ThermometerReading cold = read({}, 6.0f, 5, 25.5f);
  TEST_ASSERT_EQUAL_STRING("not-warm-yet", refuse("22", cold).c_str());

  const ThermometerReading missing;
  TEST_ASSERT_EQUAL_STRING("no-sensor", refuse("22", missing).c_str());
  TEST_ASSERT_EQUAL_STRING(
      "{\"temperatureC\":null,\"humidityPercent\":null,\"rawC\":null,\"rawHumidityPercent\":null,"
      "\"offsetC\":null}",
      lamp::web::buildThermometerJson(missing).c_str());
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_after_the_lesson_the_lamp_shows_what_the_thermometer_does);
  RUN_TEST(test_a_lesson_holds_for_another_picture);
  RUN_TEST(test_a_lamp_not_quite_warm_teaches_the_same);
  RUN_TEST(test_what_is_no_temperature_of_a_room_is_refused);
  RUN_TEST(test_an_impossible_difference_is_refused);
  RUN_TEST(test_a_cold_lamp_and_a_missing_sensor_teach_nothing);
  return UNITY_END();
}
