#include <unity.h>

#include <string>

#include "AppConfig.h"
#include "sensors/RoomAir.h"
#include "settings/AppSettings.h"
#include "web/ThermometerJson.h"

namespace {

using lamp::web::ThermometerReading;

// The lamp as main.cpp builds it: 7 W for a long time, 36.4 degrees at the sensor.
ThermometerReading read(const lamp::settings::AppSettings& settings) {
  ThermometerReading reading;
  reading.available = true;
  reading.inside.temperatureC = 36.4f;
  reading.inside.humidityPercent = 20.8f;
  reading.watts = 7.0f;
  reading.room =
      lamp::sensors::airInRoom(reading.inside, settings.thermometer.degreesPerWatt * reading.watts);
  return reading;
}

std::string refuse(const std::string& actual, const ThermometerReading& reading) {
  lamp::settings::AppSettings settings;
  std::string error;
  TEST_ASSERT_FALSE(lamp::web::applyActualTemperature(actual, reading, settings, error));
  TEST_ASSERT_EQUAL_FLOAT(lamp::config::kDegreesPerWatt, settings.thermometer.degreesPerWatt);
  return error;
}

void test_after_the_lesson_the_lamp_shows_what_the_thermometer_does() {
  lamp::settings::AppSettings settings;
  std::string error;
  TEST_ASSERT_TRUE(lamp::web::applyActualTemperature("22.4", read(settings), settings, error));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.0f, settings.thermometer.degreesPerWatt);
  TEST_ASSERT_EQUAL_STRING(
      "{\"temperatureC\":22.4,\"humidityPercent\":46.67,\"rawC\":36.4,\"rawHumidityPercent\":20.8,"
      "\"offsetC\":-14}",
      lamp::web::buildThermometerJson(read(settings)).c_str());
}

void test_a_lesson_holds_for_another_brightness() {
  lamp::settings::AppSettings settings;
  std::string error;
  TEST_ASSERT_TRUE(lamp::web::applyActualTemperature("22.4", read(settings), settings, error));
  ThermometerReading dim;
  dim.inside.temperatureC = 28.4f;
  dim.watts = 3.0f;
  const lamp::sensors::Air room =
      lamp::sensors::airInRoom(dim.inside, settings.thermometer.degreesPerWatt * dim.watts);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 22.4f, room.temperatureC);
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
  ThermometerReading cold = read({});
  cold.watts = 0.4f;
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
  RUN_TEST(test_a_lesson_holds_for_another_brightness);
  RUN_TEST(test_what_is_no_temperature_of_a_room_is_refused);
  RUN_TEST(test_an_impossible_difference_is_refused);
  RUN_TEST(test_a_cold_lamp_and_a_missing_sensor_teach_nothing);
  return UNITY_END();
}
