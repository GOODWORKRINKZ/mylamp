#include "web/TimeSettingsJson.h"

#include "time/LocalTime.h"
#include "web/JsonText.h"

namespace lamp::web {

std::string buildTimeSettingsJson(const settings::AppSettings& settings) {
  return std::string("{\"timezone\":\"") + escapeJson(settings.clock.timezone) + "\"}";
}

bool applyTimeSettingsUpdate(const std::string& timezone, settings::AppSettings& settings) {
  if (!time::isKnownTimezone(timezone)) {
    return false;
  }

  settings.clock.timezone = timezone;
  return true;
}

}  // namespace lamp::web