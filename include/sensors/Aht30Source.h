#pragma once

#include <stddef.h>
#include <stdint.h>

#include "sensors/II2cBus.h"
#include "sensors/ISensorSource.h"

namespace lamp::sensors {

// Reads an AHT30, or an AHT20, without waiting for it. A measurement takes 80 ms, longer than
// two frames, so every call takes what the previous call asked for and asks for the next one:
// calls have to be at least kMeasuringMs apart.
class Aht30Source : public ISensorSource {
 public:
  static constexpr uint32_t kMeasuringMs = 100;

  explicit Aht30Source(II2cBus& bus);

  SensorSample read() override;

 private:
  SensorSample takeResult();
  bool startMeasuring();

  II2cBus& bus_;
  bool measuring_ = false;
};

// CRC-8 of the sensor: polynomial 0x31, starts with 0xFF.
uint8_t aht30Checksum(const uint8_t* bytes, size_t count);

}  // namespace lamp::sensors
