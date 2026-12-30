#include "settings/AppSettingsPersistence.h"

#include <cmath>
#include <cstdlib>
#include <string>

#include "time/LocalTime.h"

namespace lamp::settings {

namespace {

constexpr char kNetworkModeKey[] = "network.mode";
constexpr char kNetworkApNameKey[] = "network.apName";
constexpr char kNetworkClientSsidKey[] = "network.clSsid";
constexpr char kNetworkClientPasswordKey[] = "network.clPass";
constexpr char kClockTimezoneKey[] = "clock.timezone";
constexpr char kUpdateChannelKey[] = "update.channel";
constexpr char kDisplayBrightnessKey[] = "display.bright";
// Thousandths of a degree per watt.
constexpr char kThermometerKey[] = "sensor.mKPerW";

}  // namespace

AppSettings AppSettingsPersistence::load(const ISettingsBackend& backend) const {
  AppSettings settings;

  std::string stringValue;

  if (backend.getString(kNetworkModeKey, stringValue)) {
    settings.network.preferredMode = networkModeFromString(stringValue);
  }
  if (backend.getString(kNetworkApNameKey, stringValue)) {
    settings.network.accessPointName = stringValue;
  }
  if (backend.getString(kNetworkClientSsidKey, stringValue)) {
    settings.network.clientSsid = stringValue;
  }
  if (backend.getString(kNetworkClientPasswordKey, stringValue)) {
    settings.network.clientPassword = stringValue;
  }
  if (backend.getString(kClockTimezoneKey, stringValue)) {
    settings.clock.timezone = normalizeTimezone(stringValue);
  }
  if (backend.getString(kUpdateChannelKey, stringValue)) {
    settings.update.channel = normalizeUpdateChannel(stringValue);
  }
  if (backend.getString(kDisplayBrightnessKey, stringValue) && !stringValue.empty()) {
    settings.display.brightness = normalizeBrightness(std::strtol(stringValue.c_str(), nullptr, 10));
  }
  if (backend.getString(kThermometerKey, stringValue) && !stringValue.empty()) {
    settings.thermometer.degreesPerWatt = std::strtol(stringValue.c_str(), nullptr, 10) / 1000.0f;
  }

  return settings;
}

void AppSettingsPersistence::save(const AppSettings& settings, ISettingsBackend& backend) const {
  backend.putString(kNetworkModeKey, networkModeToString(settings.network.preferredMode));
  backend.putString(kNetworkApNameKey, settings.network.accessPointName);
  backend.putString(kNetworkClientSsidKey, settings.network.clientSsid);
  backend.putString(kNetworkClientPasswordKey, settings.network.clientPassword);
  backend.putString(kClockTimezoneKey, normalizeTimezone(settings.clock.timezone));
  backend.putString(kUpdateChannelKey, normalizeUpdateChannel(settings.update.channel));
  backend.putString(kDisplayBrightnessKey, std::to_string(normalizeBrightness(settings.display.brightness)));
  backend.putString(kThermometerKey,
                    std::to_string(std::lround(settings.thermometer.degreesPerWatt * 1000.0f)));
}

const char* AppSettingsPersistence::networkModeToString(network::NetworkMode mode) {
  return mode == network::NetworkMode::kClient ? "client" : "ap";
}

network::NetworkMode AppSettingsPersistence::networkModeFromString(const std::string& value) {
  return value == "client" ? network::NetworkMode::kClient : network::NetworkMode::kAccessPoint;
}

std::string AppSettingsPersistence::normalizeTimezone(const std::string& value) {
  return time::isKnownTimezone(value) ? value : config::kTimeZone;
}

std::string AppSettingsPersistence::normalizeUpdateChannel(const std::string& value) {
  return value == "dev" ? "dev" : "stable";
}

}  // namespace lamp::settings
