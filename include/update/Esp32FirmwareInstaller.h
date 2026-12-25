#pragma once

#include "update/IFirmwareInstaller.h"
#include "update/IFirmwareWriter.h"

namespace lamp::update {

// Downloads a release file from GitHub straight into the spare slot.
class Esp32FirmwareInstaller final : public IFirmwareInstaller {
 public:
  explicit Esp32FirmwareInstaller(IFirmwareWriter& writer) : writer_(writer) {}

  bool install(const FirmwareReleaseInfo& release, std::string& error) override;

 private:
  IFirmwareWriter& writer_;
};

}  // namespace lamp::update
