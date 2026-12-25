#include "web/TimeStatusJson.h"

#include "web/JsonText.h"

namespace lamp::web {

namespace {

std::string momentText(int64_t epoch) {
  return std::to_string(static_cast<unsigned long>(epoch));
}

}  // namespace

std::string buildTimeStatusJson(const TimeStatusSnapshot& snapshot) {
  std::string json = "{";
  json += "\"currentTime\":\"" + escapeJson(snapshot.currentTime) + "\",";
  json += "\"timezone\":\"" + escapeJson(snapshot.timezone) + "\",";
  json += "\"epoch\":" + momentText(snapshot.epoch) + ",";
  json += "\"syncStatus\":\"" + escapeJson(snapshot.syncStatus) + "\",";
  json += "\"syncedAt\":" + momentText(snapshot.syncedAt);
  json += "}";
  return json;
}

}  // namespace lamp::web
