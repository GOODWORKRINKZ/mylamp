#include "web/ThermometerJson.h"

#include <cstdlib>

#include "web/JsonText.h"

namespace lamp::web {

namespace {

constexpr float kColdestRoomC = -30.0f;
constexpr float kWarmestRoomC = 60.0f;
// A lamp switched on a minute ago has not warmed anything yet, and there is nothing to learn from.
constexpr float kLeastWatts = 1.0f;
// The sensor may be a bit wrong by itself, so the least is not zero.
constexpr float kLeastDegreesPerWatt = -1.0f;
constexpr float kMostDegreesPerWatt = 8.0f;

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
  if (reading.watts < kLeastWatts) {
    error = "not-warm-yet";
    return false;
  }
  const float degreesPerWatt = (reading.inside.temperatureC - actual) / reading.watts;
  if (degreesPerWatt < kLeastDegreesPerWatt || degreesPerWatt > kMostDegreesPerWatt) {
    error = "too-far";
    return false;
  }
  settings.thermometer.degreesPerWatt = degreesPerWatt;
  return true;
}

}  // namespace lamp::web
