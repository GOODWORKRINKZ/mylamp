#pragma once

namespace lamp::network {

// True while the lamp is a client of somebody's network, so a request to the internet makes
// sense at all. Behind its own access point there is nobody to ask.
bool hasInternetLink();

}  // namespace lamp::network
