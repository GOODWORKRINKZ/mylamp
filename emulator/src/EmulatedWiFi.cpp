#include <Arduino.h>

#include "NetworkCard.h"
#include "network/ArduinoWiFiAdapter.h"
#include "network/InternetLink.h"

// Replaces src/network/ArduinoWiFiAdapter.cpp and InternetLink.cpp: whatever network the lamp
// raises or joins, it ends up on the one network card there is.

namespace lamp::network {

namespace {

// What Wi-Fi takes from the heap on the real chip, so that memory is as tight here.
constexpr size_t kRadioBytes = 56 * 1024;

std::atomic<bool> g_stationWanted{false};

// Two firmwares that an update has to survive: EMULATOR_FALLS crashes at start, EMULATOR_DEAF
// never gets on the network.
void switchRadioOn() {
#if EMULATOR_FALLS
  abort();
#elif !EMULATOR_DEAF
  static void* const radio = malloc(kRadioBytes);
  (void)radio;
  emulator::plugInNetworkCard();
#endif
}

}  // namespace

bool ArduinoWiFiAdapter::startAccessPoint(const std::string&) {
  switchRadioOn();
  return !emulator::networkCardAddress().empty();
}

void ArduinoWiFiAdapter::stopAccessPoint() {}

std::string ArduinoWiFiAdapter::accessPointAddress() const {
  return emulator::networkCardAddress();
}

int ArduinoWiFiAdapter::accessPointGuests() const {
  return 0;
}

void ArduinoWiFiAdapter::beginStation(const std::string&, const std::string&) {
  switchRadioOn();
  g_stationWanted = true;
}

void ArduinoWiFiAdapter::stopStation() {
  g_stationWanted = false;
}

bool ArduinoWiFiAdapter::stationConnected() const {
  return hasInternetLink();
}

std::string ArduinoWiFiAdapter::stationAddress() const {
  return emulator::networkCardAddress();
}

JoinProblem ArduinoWiFiAdapter::stationProblem() const {
  return JoinProblem::kNone;
}

bool hasInternetLink() {
  return g_stationWanted && !emulator::networkCardAddress().empty();
}

}  // namespace lamp::network
