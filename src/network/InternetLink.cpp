#include "network/InternetLink.h"

#include <WiFi.h>

namespace lamp::network {

bool hasInternetLink() {
  return WiFi.status() == WL_CONNECTED;
}

}  // namespace lamp::network
