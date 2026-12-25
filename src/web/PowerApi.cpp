#include "web/PowerApi.h"

#include <cstdlib>

namespace lamp::web {

namespace {

bool parseMinutes(const std::string& text, uint32_t& minutes) {
  if (text.empty() || text.size() > 4 || text.find_first_not_of("0123456789") != std::string::npos) {
    return false;
  }
  minutes = static_cast<uint32_t>(std::strtoul(text.c_str(), nullptr, 10));
  return minutes <= kMaxOffInMinutes;
}

}  // namespace

PowerRequest parsePowerRequest(const std::string& on, const std::string& offInMinutes) {
  PowerRequest request;
  if (!offInMinutes.empty()) {
    if (parseMinutes(offInMinutes, request.minutes)) {
      request.kind = PowerRequest::Kind::kOffIn;
    }
    return request;
  }
  if (on == "1" || on == "true") {
    request.kind = PowerRequest::Kind::kOn;
  } else if (on == "0" || on == "false") {
    request.kind = PowerRequest::Kind::kOff;
  } else if (on == "toggle") {
    request.kind = PowerRequest::Kind::kToggle;
  }
  return request;
}

std::string buildPowerJson(const PowerStatus& status) {
  std::string json = status.on ? "{\"on\":true" : "{\"on\":false";
  json += ",\"offInSeconds\":";
  json += std::to_string(static_cast<unsigned long>(status.offInSeconds));
  json += "}";
  return json;
}

}  // namespace lamp::web
