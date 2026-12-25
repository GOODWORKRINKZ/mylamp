#pragma once

#include <string>

#include "network/NetworkSettings.h"
#include "network/WiFiSupervisor.h"

namespace lamp::network {

// What the lamp tells the outside world about its network.
struct NetworkReport {
  std::string mode;         // client | ap
  std::string statusLine;   // one line for people
  std::string link;         // access-point | connecting | online | fallback
  std::string address;      // where the lamp answers; empty while it does not
  std::string problem;      // "" | network-not-found | password-rejected
  std::string homeNetwork;  // the network to be a client of; empty in access point mode
  std::string ownNetwork;   // the lamp's own network while it is on the air
};

NetworkReport buildNetworkReport(const WiFiState& state, const NetworkSettings& settings);

}  // namespace lamp::network
