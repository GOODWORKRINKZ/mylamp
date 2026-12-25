#include <string.h>

#include "sensors/Aht30Source.h"
#include "sensors/WireBus.h"

// Replaces src/sensors/WireBus.cpp: an AHT30 that always measures 23.4 C and 41 %.

namespace lamp::sensors {

bool WireBus::write(uint8_t, const uint8_t*, size_t) {
  return true;
}

bool WireBus::read(uint8_t, uint8_t* bytes, size_t count) {
  uint8_t answer[7] = {0x18, 0x68, 0xF5, 0xC5, 0xDF, 0x3B, 0};
  answer[6] = aht30Checksum(answer, 6);
  memcpy(bytes, answer, count < sizeof(answer) ? count : sizeof(answer));
  return true;
}

}  // namespace lamp::sensors
