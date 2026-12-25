#pragma once

#include <string>

namespace lamp::emulator {

// The way out of the emulated chip: QEMU has no Wi-Fi, but gives the ESP32-C3 a network card.
// Calling it again changes nothing.
void plugInNetworkCard();

// Empty until the network has given the card an address.
std::string networkCardAddress();

}  // namespace lamp::emulator
