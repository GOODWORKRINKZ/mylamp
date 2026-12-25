#pragma once

#include "sensors/II2cBus.h"

namespace lamp::sensors {

// The bus on the pins of the lamp.
class WireBus : public II2cBus {
 public:
  bool write(uint8_t address, const uint8_t* bytes, size_t count) override;
  bool read(uint8_t address, uint8_t* bytes, size_t count) override;

 private:
  void beginIfNeeded();

  bool begun_ = false;
};

}  // namespace lamp::sensors
