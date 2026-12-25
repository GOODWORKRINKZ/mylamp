#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>

namespace lamp::update {

// Receives a firmware file piece by piece from the web interface. After a failure the upload is
// over: the rest of the file has to be ignored by the caller.
class IFirmwareUpload {
 public:
  virtual ~IFirmwareUpload() = default;

  virtual bool begin(size_t fileSize, std::string& error) = 0;
  virtual bool write(const uint8_t* data, size_t length, std::string& error) = 0;
  // True means the uploaded firmware starts at the next restart.
  virtual bool finish(std::string& error) = 0;
  virtual void abort() = 0;
};

}  // namespace lamp::update
