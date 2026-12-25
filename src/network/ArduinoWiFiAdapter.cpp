#include "network/ArduinoWiFiAdapter.h"

#include <WiFi.h>

#include "AppConfig.h"

namespace lamp::network {

namespace {

std::string toText(const IPAddress& address) {
  return address.toString().c_str();
}

}  // namespace

bool ArduinoWiFiAdapter::startAccessPoint(const std::string& name) {
  prepareRadio();
  return WiFi.softAP(name.c_str(), config::kAccessPointPassword);
}

void ArduinoWiFiAdapter::stopAccessPoint() {
  WiFi.enableAP(false);
}

std::string ArduinoWiFiAdapter::accessPointAddress() const {
  return toText(WiFi.softAPIP());
}

int ArduinoWiFiAdapter::accessPointGuests() const {
  return WiFi.softAPgetStationNum();
}

void ArduinoWiFiAdapter::beginStation(const std::string& ssid, const std::string& password) {
  prepareRadio();
  WiFi.setAutoReconnect(true);
  WiFi.enableSTA(true);
  WiFi.disconnect();
  joined_ = false;
  lastRefusal_ = 0;
  WiFi.begin(ssid.c_str(), password.c_str());
}

void ArduinoWiFiAdapter::stopStation() {
  joined_ = false;
  if ((WiFi.getMode() & WIFI_MODE_STA) == 0) {
    return;
  }
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
}

bool ArduinoWiFiAdapter::stationConnected() const {
  return joined_ && WiFi.status() == WL_CONNECTED;
}

std::string ArduinoWiFiAdapter::stationAddress() const {
  return toText(WiFi.localIP());
}

JoinProblem ArduinoWiFiAdapter::stationProblem() const {
  switch (static_cast<uint8_t>(lastRefusal_)) {
    case WIFI_REASON_NO_AP_FOUND:
      return JoinProblem::kNetworkNotFound;
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_AUTH_FAIL:
      return JoinProblem::kPasswordRejected;
    default:
      return JoinProblem::kNone;
  }
}

void ArduinoWiFiAdapter::prepareRadio() {
  if (radioPrepared_) {
    return;
  }
  radioPrepared_ = true;
  // The settings are kept by the lamp itself; the core would write its own copy to flash.
  WiFi.persistent(false);
  WiFi.setHostname(config::kHostName);
  // A dozing radio hears a request only at the next beacon: every answer waits for it.
  WiFi.setSleep(false);
  // Of several access points with one name take the strongest, not the first one heard.
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  listenToRadio();
}

void ArduinoWiFiAdapter::listenToRadio() {
  WiFi.onEvent(
      [this](arduino_event_id_t, arduino_event_info_t) {
        lastRefusal_ = 0;
        joined_ = true;
      },
      ARDUINO_EVENT_WIFI_STA_GOT_IP);
  WiFi.onEvent(
      [this](arduino_event_id_t, arduino_event_info_t info) {
        joined_ = false;
        const uint8_t reason = info.wifi_sta_disconnected.reason;
        if (reason != WIFI_REASON_ASSOC_LEAVE) {  // That is the lamp itself hanging up.
          lastRefusal_ = reason;
        }
      },
      ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
}

}  // namespace lamp::network
