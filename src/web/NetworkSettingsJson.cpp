#include "web/NetworkSettingsJson.h"

#include "AppConfig.h"
#include "web/JsonText.h"

namespace lamp::web {

namespace {

// Limits of Wi-Fi itself, in bytes: a Russian letter takes two of them.
constexpr size_t kMaxNetworkNameBytes = 32;
constexpr size_t kMinPasswordBytes = 8;
constexpr size_t kMaxPasswordBytes = 64;

const char* networkModeToString(lamp::network::NetworkMode mode) {
  return mode == lamp::network::NetworkMode::kClient ? "client" : "ap";
}

const char* findHomeNetworkProblem(const std::string& ssid, const std::string& password) {
  if (ssid.empty()) {
    return "network-name-required";
  }
  if (ssid.size() > kMaxNetworkNameBytes) {
    return "network-name-too-long";
  }
  if (!password.empty() && password.size() < kMinPasswordBytes) {
    return "password-too-short";
  }
  if (password.size() > kMaxPasswordBytes) {
    return "password-too-long";
  }
  return "";
}

}  // namespace

std::string buildNetworkSettingsJson(const settings::AppSettings& settings) {
  std::string json = "{";
  json += "\"mode\":\"" + std::string(networkModeToString(settings.network.preferredMode)) + "\",";
  json += "\"accessPointName\":\"" + escapeJson(settings.network.accessPointName) + "\",";
  json += "\"clientSsid\":\"" + escapeJson(settings.network.clientSsid) + "\",";
  json += "\"clientPasswordSaved\":";
  json += settings.network.clientPassword.empty() ? "false" : "true";
  json += "}";
  return json;
}

bool applyNetworkSettingsUpdate(const std::string& mode, const std::string& accessPointName,
                                const std::string& clientSsid,
                                const std::string& clientPassword,
                                settings::AppSettings& settings, std::string& error) {
  const bool client = mode == "client";
  if (!client && mode != "ap") {
    error = "invalid-mode";
    return false;
  }
  if (accessPointName.size() > kMaxNetworkNameBytes) {
    error = "network-name-too-long";
    return false;
  }
  if (client) {
    error = findHomeNetworkProblem(clientSsid, clientPassword);
    if (!error.empty()) {
      return false;
    }
  }

  settings.network.accessPointName =
      accessPointName.empty() ? lamp::config::kAccessPointPrefix : accessPointName;
  if (!client) {
    // The home network stays remembered for the way back.
    settings.network.preferredMode = lamp::network::NetworkMode::kAccessPoint;
    return true;
  }

  settings.network.preferredMode = lamp::network::NetworkMode::kClient;
  // The page cannot show the saved password: left empty for the same network, it stays.
  if (!clientPassword.empty() || clientSsid != settings.network.clientSsid) {
    settings.network.clientPassword = clientPassword;
  }
  settings.network.clientSsid = clientSsid;
  return true;
}

}  // namespace lamp::web
