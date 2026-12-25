#pragma once

#include <stdint.h>

#include <atomic>
#include <string>

#include "network/IWiFiAdapter.h"

namespace lamp::network {

class ArduinoWiFiAdapter : public IWiFiAdapter {
 public:
  bool startAccessPoint(const std::string& name) override;
  void stopAccessPoint() override;
  std::string accessPointAddress() const override;
  int accessPointGuests() const override;

  void beginStation(const std::string& ssid, const std::string& password) override;
  void stopStation() override;
  bool stationConnected() const override;
  std::string stationAddress() const override;
  JoinProblem stationProblem() const override;

 private:
  void prepareRadio();
  void listenToRadio();

  bool radioPrepared_ = false;
  // Both are written by the task that delivers Wi-Fi events.
  std::atomic<bool> joined_{false};
  std::atomic<uint8_t> lastRefusal_{0};  // wifi_err_reason_t; 0 stands for "none"
};

}  // namespace lamp::network
