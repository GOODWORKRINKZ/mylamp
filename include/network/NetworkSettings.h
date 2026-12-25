#pragma once

#include <string>

namespace lamp::network {

enum class NetworkMode {
  kAccessPoint,
  kClient,
};

struct NetworkSettings {
  NetworkMode preferredMode = NetworkMode::kAccessPoint;
  std::string accessPointName;
  std::string clientSsid;
  std::string clientPassword;
};

}  // namespace lamp::network
