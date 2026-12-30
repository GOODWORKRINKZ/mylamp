#include "web/ThermometerJson.h"

#include <cstdlib>

#include "web/JsonText.h"

namespace lamp::web {

namespace {

constexpr float kColdestRoomC = -30.0f;
constexpr float kWarmestRoomC = 60.0f;
// A lamp switched on a minute ago has not warmed anything yet, and there is nothing to learn from.
// Half of its warmth takes a quarter of an hour.
constexpr float kLeastSettled = 0.5f;
// The sensor may be a bit wrong by itself, so the least is not zero.
constexpr float kLeastWarmthAtRestC = -3.0f;
constexpr float kMostWarmthAtRestC = 25.0f;

std::string describe(const ThermometerReading& reading, float value) {
  return reading.available ? formatDecimal(value) : "null";
}

}  // namespace

std::string buildThermometerJson(const ThermometerReading& reading) {
  const float offsetC = reading.room.temperatureC - reading.inside.temperatureC;
  return "{\"temperatureC\":" + describe(reading, reading.room.temperatureC) +
         ",\"humidityPercent\":" + describe(reading, reading.room.humidityPercent) +
         ",\"rawC\":" + describe(reading, reading.inside.temperatureC) +
         ",\"rawHumidityPercent\":" + describe(reading, reading.inside.humidityPercent) +
         ",\"offsetC\":" + describe(reading, offsetC) + "}";
}

bool applyActualTemperature(const std::string& actualC, const ThermometerReading& reading,
                            settings::AppSettings& settings, std::string& error) {
  char* end = nullptr;
  const float actual = std::strtof(actualC.c_str(), &end);
  // Written so that NaN is refused too.
  const bool isRoom = actual >= kColdestRoomC && actual <= kWarmestRoomC;
  if (actualC.empty() || *end != '\0' || !isRoom) {
    error = "invalid-temperature";
    return false;
  }
  if (!reading.available) {
    error = "no-sensor";
    return false;
  }
  if (reading.warmth.settled() < kLeastSettled) {
    error = "not-warm-yet";
    return false;
  }
  // What the light gives is known; the rest of the difference is the warmth at rest.
  const float ofLightC = reading.warmth.warmerByC(0.0f);
  const float atRestC =
      (reading.inside.temperatureC - actual - ofLightC) / reading.warmth.settled();
  if (atRestC < kLeastWarmthAtRestC || atRestC > kMostWarmthAtRestC) {
    error = "too-far";
    return false;
  }
  settings.thermometer.warmthAtRestC = atRestC;
  return true;
}

}  // namespace lamp::web
