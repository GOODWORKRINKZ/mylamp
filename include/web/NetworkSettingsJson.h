#pragma once

#include <string>

#include "settings/AppSettings.h"

namespace lamp::web {

// The password itself is never sent out, only whether there is one.
std::string buildNetworkSettingsJson(const settings::AppSettings& settings);

// Either takes the whole update over into `settings` or leaves them as they were and puts a
// code into `error`: invalid-mode | network-name-required | network-name-too-long |
// password-too-short | password-too-long.
bool applyNetworkSettingsUpdate(const std::string& mode, const std::string& accessPointName,
                                const std::string& clientSsid,
                                const std::string& clientPassword,
                                settings::AppSettings& settings, std::string& error);

}  // namespace lamp::web
