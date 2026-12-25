#pragma once

#include <string>

namespace lamp::network {

// Why the home network did not let the lamp in, as far as the radio can tell.
enum class JoinProblem {
  kNone,
  kNetworkNotFound,
  kPasswordRejected,
};

// The radio. No call here waits for a network: what came of it is asked later.
class IWiFiAdapter {
 public:
  virtual ~IWiFiAdapter() = default;

  // Calling it again with another name renames the network that is already on the air.
  virtual bool startAccessPoint(const std::string& name) = 0;
  virtual void stopAccessPoint() = 0;
  virtual std::string accessPointAddress() const = 0;
  virtual int accessPointGuests() const = 0;

  virtual void beginStation(const std::string& ssid, const std::string& password) = 0;
  virtual void stopStation() = 0;
  virtual bool stationConnected() const = 0;
  virtual std::string stationAddress() const = 0;
  // Since the last beginStation, or since the lamp was last connected.
  virtual JoinProblem stationProblem() const = 0;
};

}  // namespace lamp::network
