#pragma once

#include <string>

#include "sensors/RoomAir.h"
#include "settings/AppSettings.h"

namespace lamp::web {

struct ThermometerReading {
  bool available = false;
  sensors::Air inside;  // at the sensor, warmed by the lamp
  sensors::Air room;    // what the lamp shows
  float watts = 0.0f;   // see sensors::Warmth
};

std::string buildThermometerJson(const ThermometerReading& reading);

// `actualC` is what a thermometer in the room says; from it the lamp learns how much it warms its
// own sensor. False: not learned, and `error` says why.
bool applyActualTemperature(const std::string& actualC, const ThermometerReading& reading,
                            settings::AppSettings& settings, std::string& error);

}  // namespace lamp::web
