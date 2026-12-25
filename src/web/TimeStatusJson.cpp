#include "web/TimeStatusJson.h"

#include "web/JsonText.h"

namespace lamp::web {

std::string buildTimeStatusJson(const TimeStatusSnapshot& snapshot) {
  std::string json = "{";
  json += "\"currentTime\":\"" + escapeJson(snapshot.currentTime) + "\",";
  json += "\"timezone\":\"" + escapeJson(snapshot.timezone) + "\",";
  json += "\"syncStatus\":\"" + escapeJson(snapshot.syncStatus) + "\",";
  json += "\"ntpServer\":\"" + escapeJson(snapshot.ntpServer) + "\",";
  json += "\"epoch\":" + std::to_string(snapshot.epoch);
  json += "}";
  return json;
}

}  // namespace lamp::web
