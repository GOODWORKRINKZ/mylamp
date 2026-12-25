#pragma once

#include <stdint.h>

#include <string>

#include "network/IWiFiAdapter.h"
#include "network/NetworkSettings.h"

namespace lamp::network {

enum class WiFiLink {
  kAccessPoint,  // the lamp's own network, because the settings ask for it
  kConnecting,   // on the way into the home network
  kOnline,       // in the home network
  kFallback,     // the home network is out of reach: own network, and a new try now and then
};

struct WiFiState {
  WiFiLink link = WiFiLink::kAccessPoint;
  std::string address;  // where the lamp answers; empty while it does not
  JoinProblem problem = JoinProblem::kNone;
  bool ownNetworkUp = false;
};

bool operator==(const WiFiState& left, const WiFiState& right);
bool operator!=(const WiFiState& left, const WiFiState& right);

// Keeps the lamp reachable without ever holding up the picture: joins the home network, raises
// the lamp's own one when that fails, and goes back home when the home network returns.
class WiFiSupervisor {
 public:
  // Finding the network, showing the password and getting an address.
  static constexpr uint32_t kAttemptMs = 20UL * 1000UL;
  // A restarting router is given this long before the lamp raises a network of its own.
  static constexpr uint32_t kOutagePatienceMs = 120UL * 1000UL;
  static constexpr uint32_t kRetryPauseMs = 30UL * 1000UL;
  // There is one radio: while it looks for the home network, the guests of the lamp's own
  // network lose the connection for a second or two.
  static constexpr uint32_t kRetryPauseWithGuestsMs = 5UL * 60UL * 1000UL;
  // The page that asked for the home network learns from the lamp how it went.
  static constexpr uint32_t kFarewellMs = 60UL * 1000UL;
  static constexpr uint32_t kOwnNetworkRetryMs = 5UL * 1000UL;

  explicit WiFiSupervisor(IWiFiAdapter& adapter) : adapter_(adapter) {}

  // The same settings again mean "try once more"; a working connection is left alone.
  void configure(const NetworkSettings& settings, uint32_t nowMs);
  // Returns true when the state differs from what the previous call left.
  bool tick(uint32_t nowMs);
  const WiFiState& state() const { return state_; }

 private:
  bool wantsHomeNetwork() const;
  void raiseOwnNetwork(uint32_t nowMs);
  void keepOwnNetwork(uint32_t nowMs);
  void stayInHomeNetwork(uint32_t nowMs);
  void seekHomeNetwork(uint32_t nowMs);
  void fallBack(uint32_t nowMs);
  void beginAttempt(uint32_t nowMs);
  void pauseAttempts(uint32_t nowMs);
  void refreshAddress();

  IWiFiAdapter& adapter_;
  NetworkSettings settings_;
  WiFiState state_;
  WiFiState reported_;
  bool attemptRunning_ = false;
  uint32_t attemptStartedMs_ = 0;
  uint32_t pauseStartedMs_ = 0;
  uint32_t offlineSinceMs_ = 0;
  uint32_t patienceMs_ = kAttemptMs;
  uint32_t onlineSinceMs_ = 0;
  uint32_t ownNetworkTriedMs_ = 0;
};

}  // namespace lamp::network
