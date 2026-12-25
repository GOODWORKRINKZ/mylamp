#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>

namespace lamp::update {

// Puts a firmware image into the slot the lamp is not running from. Every method that fails
// leaves the running firmware selected and explains itself with a code for the web interface.
class IFirmwareWriter {
 public:
  virtual ~IFirmwareWriter() = default;

  // `expectedSize` 0 means the size is not known beforehand.
  virtual bool begin(size_t expectedSize, std::string& error) = 0;
  virtual bool write(const uint8_t* data, size_t length, std::string& error) = 0;
  // Checks what was written and makes it the image to boot next. An empty `expectedSha256`
  // leaves the check to the hash inside the image itself.
  virtual bool finish(const std::string& expectedSha256, std::string& error) = 0;
  virtual void abort() = 0;
};

}  // namespace lamp::update
