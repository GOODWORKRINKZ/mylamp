#include "update/FirmwareImageInspector.h"

namespace lamp::update {

namespace {

constexpr char kHardwareMark[] = "mylamp-hardware=" APP_HARDWARE_TYPE ";";
constexpr size_t kMarkLength = sizeof(kHardwareMark) - 1U;

// Layout of an ESP-IDF application image: a 24-byte image header, an 8-byte header of the first
// segment, then the application descriptor, which a bootloader image does not have.
constexpr uint8_t kImageMagic = 0xE9;
constexpr size_t kChipIdOffset = 12;
constexpr uint32_t kChipIdEsp32C3 = 5;
constexpr size_t kDescriptorOffset = 32;
constexpr uint32_t kDescriptorMagic = 0xABCD5432UL;

uint32_t readLittleEndian(const uint8_t* bytes, size_t count) {
  uint32_t value = 0;
  for (size_t index = 0; index < count; ++index) {
    value |= static_cast<uint32_t>(bytes[index]) << (8U * index);
  }
  return value;
}

}  // namespace

FirmwareImageInspector::FirmwareImageInspector() {
  static_assert(kMarkLength <= kMaxMarkLength, "the hardware mark does not fit its table");
  static_assert(kDescriptorOffset + 4U == kHeaderLength, "the header ends with the magic word");

  resumeAt_[0] = 0;
  size_t prefix = 0;
  for (size_t index = 1; index < kMarkLength; ++index) {
    while (prefix > 0 && kHardwareMark[index] != kHardwareMark[prefix]) {
      prefix = resumeAt_[prefix - 1];
    }
    if (kHardwareMark[index] == kHardwareMark[prefix]) {
      ++prefix;
    }
    resumeAt_[index] = static_cast<uint8_t>(prefix);
  }
}

void FirmwareImageInspector::reset() {
  headerLength_ = 0;
  matched_ = 0;
  markFound_ = false;
}

void FirmwareImageInspector::feed(const uint8_t* data, size_t length) {
  for (size_t index = 0; index < length && headerLength_ < kHeaderLength; ++index) {
    header_[headerLength_++] = data[index];
  }

  for (size_t index = 0; index < length && !markFound_; ++index) {
    const char symbol = static_cast<char>(data[index]);
    while (matched_ > 0 && symbol != kHardwareMark[matched_]) {
      matched_ = resumeAt_[matched_ - 1];
    }
    if (symbol == kHardwareMark[matched_]) {
      ++matched_;
    }
    markFound_ = matched_ == kMarkLength;
  }
}

bool FirmwareImageInspector::headerComplete() const {
  return headerLength_ == kHeaderLength;
}

const char* FirmwareImageInspector::headerError() const {
  if (!headerComplete() || header_[0] != kImageMagic) {
    return "firmware-bad-header";
  }
  if (readLittleEndian(header_ + kChipIdOffset, 2) != kChipIdEsp32C3) {
    return "firmware-other-chip";
  }
  if (readLittleEndian(header_ + kDescriptorOffset, 4) != kDescriptorMagic) {
    return "firmware-bad-header";
  }
  return nullptr;
}

const char* FirmwareImageInspector::hardwareMark() {
  return kHardwareMark;
}

}  // namespace lamp::update
