#pragma once

#include <stddef.h>
#include <stdint.h>

namespace lamp::sensors {

class II2cBus {
 public:
  virtual ~II2cBus() = default;

  // False: nobody answered, or not everything got through.
  virtual bool write(uint8_t address, const uint8_t* bytes, size_t count) = 0;
  virtual bool read(uint8_t address, uint8_t* bytes, size_t count) = 0;
};

}  // namespace lamp::sensors
