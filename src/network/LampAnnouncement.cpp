#include "network/LampAnnouncement.h"

#include <ESPmDNS.h>

#include "AppConfig.h"

namespace lamp::network {

void LampAnnouncement::announce() {
  if (announced_) {
    return;
  }
  announced_ = MDNS.begin(config::kHostName) && MDNS.addService("http", "tcp", 80);
}

}  // namespace lamp::network
