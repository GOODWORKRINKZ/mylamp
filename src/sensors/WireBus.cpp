#include "sensors/WireBus.h"

#include <Arduino.h>
#include <Wire.h>

#include "AppConfig.h"

namespace lamp::sensors {

void WireBus::beginIfNeeded() {
  if (begun_) {
    return;
  }
  begun_ = true;
  Wire.begin(lamp::config::kI2cSdaPin, lamp::config::kI2cSclPin);
  Wire.setTimeOut(lamp::config::kI2cTimeoutMs);
}

bool WireBus::write(uint8_t address, const uint8_t* bytes, size_t count) {
  beginIfNeeded();
  Wire.beginTransmission(address);
  Wire.write(bytes, count);
  return Wire.endTransmission() == 0;
}

bool WireBus::read(uint8_t address, uint8_t* bytes, size_t count) {
  beginIfNeeded();
  return Wire.requestFrom(address, count) == count && Wire.readBytes(bytes, count) == count;
}

}  // namespace lamp::sensors
