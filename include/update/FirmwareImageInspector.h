#pragma once

#include <stddef.h>
#include <stdint.h>

namespace lamp::update {

// Looks at a firmware image as it streams by and tells whether this lamp can run it: that it is
// an ESP32-C3 application at all, and that it was built for the same hardware. A "-full.bin" or
// "-update.bin" of a release is refused: those start at another flash offset.
class FirmwareImageInspector {
 public:
  FirmwareImageInspector();

  void reset();
  void feed(const uint8_t* data, size_t length);

  // True once enough bytes have gone by for headerError() to be final.
  bool headerComplete() const;
  // nullptr when the header belongs to an application this chip can boot.
  const char* headerError() const;

  // Whether the image carries hardwareMark(). Images built before the mark existed do not.
  bool hardwareMarkFound() const { return markFound_; }

  // "mylamp-hardware=<type>;" - every image contains it, because this very code refers to it.
  static const char* hardwareMark();

  static constexpr size_t kHeaderLength = 36;

 private:
  static constexpr size_t kMaxMarkLength = 64;

  uint8_t header_[kHeaderLength];
  size_t headerLength_ = 0;
  // Knuth-Morris-Pratt: how much of the mark is matched so far, and where to resume from.
  uint8_t resumeAt_[kMaxMarkLength];
  size_t matched_ = 0;
  bool markFound_ = false;
};

}  // namespace lamp::update
