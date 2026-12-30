#include "web/StatusJsonBuilder.h"

#include "AppConfig.h"
#include "web/JsonText.h"

namespace lamp::web {

namespace {

// Every value is written with a leading comma; buildStatusJson drops the very first one, so
// a field can be added or removed without minding which one is the last.
void appendRaw(std::string& json, const char* key, const std::string& value) {
  json += ",\"";
  json += key;
  json += "\":";
  json += value;
}

void appendText(std::string& json, const char* key, const std::string& value) {
  appendRaw(json, key, "\"" + escapeJson(value) + "\"");
}

void appendBool(std::string& json, const char* key, bool value) {
  appendRaw(json, key, value ? "true" : "false");
}

void appendCount(std::string& json, const char* key, uint32_t value) {
  appendRaw(json, key, std::to_string(static_cast<unsigned long>(value)));
}

void appendReading(std::string& json, const char* key, bool available, float value) {
  appendRaw(json, key, available ? formatDecimal(value) : "null");
}

}  // namespace

std::string buildStatusJson(const StatusSnapshot& snapshot) {
  std::string fields;
  fields.reserve(1024);
  appendText(fields, "version", snapshot.version);
  appendText(fields, "channel", snapshot.channel);
  appendText(fields, "board", snapshot.board);
  appendText(fields, "hardwareType", snapshot.hardwareType);
  appendText(fields, "product", lamp::config::kProductName);
  appendCount(fields, "canvasWidth", lamp::config::kLogicalHeight);
  appendCount(fields, "canvasHeight", lamp::config::kLogicalWidth);
  appendBool(fields, "canvasIsRound", lamp::config::kCanvasIsRound);
  if (!snapshot.guest.empty()) {
    appendRaw(fields, "guest", snapshot.guest);
  }
  appendText(fields, "updateChannel", snapshot.updateChannel);
  appendText(fields, "updateState", snapshot.updateState);
  appendText(fields, "availableVersion", snapshot.availableVersion);
  appendText(fields, "updateError", snapshot.updateError);
  appendRaw(fields, "power", buildPowerJson(snapshot.power));
  appendText(fields, "networkMode", snapshot.network.mode);
  appendText(fields, "networkStatus", snapshot.network.statusLine);
  appendText(fields, "networkLink", snapshot.network.link);
  appendText(fields, "networkAddress", snapshot.network.address);
  appendText(fields, "networkProblem", snapshot.network.problem);
  appendText(fields, "homeNetwork", snapshot.network.homeNetwork);
  appendText(fields, "ownNetwork", snapshot.network.ownNetwork);
  appendText(fields, "syncStatus", snapshot.syncStatus);
  appendText(fields, "currentTime", snapshot.currentTime);
  appendText(fields, "sensorStatus", snapshot.sensorStatus);
  appendReading(fields, "temperatureC", snapshot.sensorAvailable, snapshot.temperatureC);
  appendReading(fields, "temperatureOffsetC", snapshot.sensorAvailable, snapshot.temperatureOffsetC);
  appendReading(fields, "humidityPercent", snapshot.sensorAvailable, snapshot.humidityPercent);
  appendText(fields, "activeEffect", snapshot.activeEffect);
  appendText(fields, "activePresetId", snapshot.activePresetId);
  appendText(fields, "activePresetName", snapshot.activePresetName);
  appendBool(fields, "autoplayEnabled", snapshot.autoplayEnabled);
  appendText(fields, "activePlaylistId", snapshot.activePlaylistId);
  appendBool(fields, "streaming", snapshot.streaming);
  appendText(fields, "liveErrorSummary", snapshot.liveErrorSummary);
  appendCount(fields, "fps", snapshot.fps);
  appendCount(fields, "loopUs", snapshot.loopUs);
  appendCount(fields, "minFrameTimeUs", snapshot.frameTimeMinUs);
  appendCount(fields, "maxFrameTimeUs", snapshot.frameTimeMaxUs);
  appendCount(fields, "avgFrameTimeUs", snapshot.frameTimeAvgUs);
  appendCount(fields, "uptimeSeconds", snapshot.uptimeSeconds);
  appendText(fields, "resetReason", snapshot.resetReason);
  appendCount(fields, "freeHeapBytes", snapshot.freeHeapBytes);
  appendCount(fields, "minFreeHeapBytes", snapshot.minFreeHeapBytes);
  appendCount(fields, "largestFreeBlockBytes", snapshot.largestFreeBlockBytes);
  appendRaw(fields, "wifiRssiDbm",
            snapshot.wifiRssiAvailable ? std::to_string(snapshot.wifiRssiDbm) : "null");

  fields[0] = '{';
  fields += '}';
  return fields;
}

}  // namespace lamp::web
