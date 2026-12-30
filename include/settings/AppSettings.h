#pragma once

#include <stdint.h>

#include <string>

#include "AppConfig.h"
#include "network/NetworkSettings.h"

namespace lamp::settings {

struct ClockSettings {
  std::string timezone = config::kTimeZone;  // one of those isKnownTimezone() accepts
};

struct UpdateSettings {
  std::string channel = "stable";
};

struct DisplaySettings {
  // Global LED brightness, 1..config::kMaxBrightness.
  uint8_t brightness = config::kDefaultBrightness;
};

struct ThermometerSettings {
  // By how much a lamp with a dark picture warms the sensor inside it, see sensors/RoomAir.h.
  float warmthAtRestC = config::kWarmthAtRestC;
};

struct AppSettings {
  network::NetworkSettings network;
  ClockSettings clock;
  UpdateSettings update;
  DisplaySettings display;
  ThermometerSettings thermometer;

  AppSettings() {
    network.accessPointName = config::kAccessPointPrefix;
  }
};

/// Clamps a requested brightness into the range the hardware/power budget allows.
inline uint8_t normalizeBrightness(long value) {
  if (value < 1) return 1;
  if (value > config::kMaxBrightness) return config::kMaxBrightness;
  return static_cast<uint8_t>(value);
}

}  // namespace lamp::settings
