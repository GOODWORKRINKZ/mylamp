#pragma once

#include "update/FirmwareImageInspector.h"
#include "update/IFirmwareUpload.h"
#include "update/IFirmwareWriter.h"

namespace lamp::update {

// Puts a file somebody picked by hand into the spare slot. Nothing but the person vouches for
// it, so the file is inspected on the way: the slot is not touched before the header is seen to
// be right, and the image is not selected for boot unless it was built for this hardware.
class FirmwareUploadSession final : public IFirmwareUpload {
 public:
  explicit FirmwareUploadSession(IFirmwareWriter& writer) : writer_(writer) {}

  bool begin(size_t fileSize, std::string& error) override;
  bool write(const uint8_t* data, size_t length, std::string& error) override;
  bool finish(std::string& error) override;
  void abort() override;

 private:
  enum class Stage { kIdle, kHeader, kBody };

  bool fail(const char* code, std::string& error);

  IFirmwareWriter& writer_;
  FirmwareImageInspector inspector_;
  Stage stage_ = Stage::kIdle;
  size_t fileSize_ = 0;
  // The beginning of the file, held back until the whole header has arrived.
  uint8_t held_[FirmwareImageInspector::kHeaderLength];
  size_t heldLength_ = 0;
};

}  // namespace lamp::update
