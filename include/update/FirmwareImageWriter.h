#pragma once

#include <mbedtls/sha256.h>

#include <functional>

#include "update/IFirmwareWriter.h"

namespace lamp::update {

// IFirmwareWriter on top of the Arduino `Update` object.
class FirmwareImageWriter final : public IFirmwareWriter {
 public:
  // Called after every written piece; `total` is 0 while the size is not known.
  using ProgressCallback = std::function<void(size_t written, size_t total)>;

  FirmwareImageWriter() = default;
  FirmwareImageWriter(const FirmwareImageWriter&) = delete;
  FirmwareImageWriter& operator=(const FirmwareImageWriter&) = delete;
  ~FirmwareImageWriter() override;

  void setProgressCallback(ProgressCallback callback);

  bool begin(size_t expectedSize, std::string& error) override;
  bool write(const uint8_t* data, size_t length, std::string& error) override;
  bool finish(const std::string& expectedSha256, std::string& error) override;
  void abort() override;

 private:
  bool fail(const char* code, std::string& error);

  ProgressCallback onProgress_;
  mbedtls_sha256_context sha256_;
  size_t expectedSize_ = 0;
  size_t written_ = 0;
  bool writing_ = false;
};

}  // namespace lamp::update
