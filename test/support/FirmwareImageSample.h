#pragma once

#include <stdint.h>

#include <string>
#include <vector>

#include "update/FirmwareImageInspector.h"

namespace lamp::test {

constexpr size_t kChipIdOffset = 12;
constexpr size_t kDescriptorOffset = 32;

// The outside of an ESP32-C3 application image: headers, then something, then `strings`.
inline std::vector<uint8_t> buildFirmwareImage(const std::string& strings, size_t size) {
  std::vector<uint8_t> image(size, 0x5A);
  image[0] = 0xE9;
  image[kChipIdOffset] = 5;
  image[kChipIdOffset + 1] = 0;
  image[kDescriptorOffset] = 0x32;
  image[kDescriptorOffset + 1] = 0x54;
  image[kDescriptorOffset + 2] = 0xCD;
  image[kDescriptorOffset + 3] = 0xAB;
  const size_t offset = size - strings.size() - 16;
  for (size_t index = 0; index < strings.size(); ++index) {
    image[offset + index] = static_cast<uint8_t>(strings[index]);
  }
  return image;
}

inline std::vector<uint8_t> buildFirmwareImage() {
  return buildFirmwareImage(lamp::update::FirmwareImageInspector::hardwareMark(), 5000);
}

}  // namespace lamp::test
