#include "live/LiveRequestJson.h"

#include <ArduinoJson.h>

#include <utility>

#include "web/JsonText.h"

namespace lamp::live {

namespace {

constexpr size_t kStructureBytes = 512;  // the texts themselves stay outside of the document

}  // namespace

bool parseLiveRequestJson(std::string json, LiveRequest& request) {
  DynamicJsonDocument document(kStructureBytes);
  if (json.empty() || deserializeJson(document, &json[0]) != DeserializationError::Ok) {
    return false;
  }

  JsonObjectConst root = document.as<JsonObjectConst>();
  if (!root["source"].is<const char*>()) {
    return false;
  }

  LiveRequest parsed;
  parsed.source = root["source"].as<const char*>();
  if (parsed.source.empty()) {
    return false;
  }

  if (root.containsKey("presetName")) {
    if (!root["presetName"].is<const char*>()) {
      return false;
    }
    parsed.presetName = root["presetName"].as<const char*>();
  }
  parsed.continues = root["continues"] | false;

  request = std::move(parsed);
  return true;
}

std::string buildDiagnosticResponseJson(bool ok, const std::vector<Diagnostic>& diagnostics) {
  std::string json = "{";
  json += std::string("\"ok\":") + (ok ? "true" : "false") + ",";
  json += "\"errors\":[";

  for (size_t index = 0; index < diagnostics.size(); ++index) {
    const Diagnostic& diagnostic = diagnostics[index];
    json += "{";
    json += "\"line\":" + std::to_string(diagnostic.line) + ",";
    json += "\"column\":" + std::to_string(diagnostic.column) + ",";
    json += "\"message\":\"" + web::escapeJson(diagnostic.message) + "\"";
    json += "}";
    if (index + 1 < diagnostics.size()) {
      json += ",";
    }
  }

  json += "]}";
  return json;
}

}  // namespace lamp::live
